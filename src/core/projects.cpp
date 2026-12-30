// SPDX-License-Identifier: GPL-3.0-or-later
#include "projects.h"
#include "config.h"
#include "launcher.h"
#include "procinfo.h"
#include <KService>
#include <KShell>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSet>
#include <QTcpSocket>
#include <QTemporaryFile>
#include <QTimer>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace
{
const QSet<QString> terminals = {u"org.kde.konsole"_s, u"org.kde.yakuake"_s, u"kitty"_s, u"alacritty"_s, u"foot"_s, u"org.wezfurlong.wezterm"_s, u"com.mitchellh.ghostty"_s, u"xterm"_s};

QString kindOf(const QString &app)
{
    if (terminals.contains(app.toLower()))
        return u"terminal"_s;
    const auto s = KService::serviceByDesktopName(app);
    const QStringList cats = s ? s->categories() : QStringList();
    if (cats.contains(u"TerminalEmulator"_s))
        return u"terminal"_s;
    if (cats.contains(u"WebBrowser"_s))
        return u"browser"_s;
    if (cats.contains(u"IDE"_s) || cats.contains(u"TextEditor"_s) || app == u"org.kde.kate")
        return u"editor"_s;
    return u"app"_s;
}

// Lets a script inside KWin use a string safely.
QString js(const QString &s)
{
    return QString::fromUtf8(QJsonDocument(QJsonArray{s}).toJson(QJsonDocument::Compact)).mid(1).chopped(1);
}

// Shared by save and close: describe the ordinary windows on one workspace.
const QString describe = uR"(
function describe(desktop) {
    const out = [];
    for (const w of workspace.stackingOrder) {
        if (!w.normalWindow || w.skipTaskbar || w.onAllDesktops || !w.desktops.includes(desktop)) continue;
        const a = workspace.clientArea(KWin.MaximizeArea, w.output, desktop), g = w.frameGeometry;
        const max = Math.abs(g.width - a.width) < 3 && Math.abs(g.height - a.height) < 3;
        out.push({ app: String(w.desktopFileName || w.resourceClass), pid: w.pid, title: w.caption, minimized: w.minimized, maximized: max,
                   rect: [(g.x - a.x) / a.width, (g.y - a.y) / a.height, g.width / a.width, g.height / a.height] });
    }
    return out;
}
function tell(what, data) { callDBus('org.bismuth.Shell', '/Projects', 'org.bismuth.Projects', 'report', what, JSON.stringify(data)); }
)"_s;
}

Projects::Projects(Config *config, QObject *parent)
    : QObject(parent)
    , m_config(config)
{
    QDir().mkpath(config->dir() + u"/projects"_s);
}

QString Projects::folder() const
{
    return KShell::tildeExpand(m_config->value(u"projectFolder"_s).toString());
}

QString Projects::idFor(const QString &name)
{
    static const QRegularExpression odd(u"[^a-z0-9._-]+"_s);
    QString id = name.toLower().replace(odd, u"-"_s);
    while (id.startsWith(u'.') || id.startsWith(u'-'))
        id.remove(0, 1);
    return id.isEmpty() ? u"project"_s : id;
}

QString Projects::file(const QString &id) const
{
    return m_config->dir() + u"/projects/"_s + idFor(id) + u".json"_s;
}

QJsonObject Projects::read(const QString &id) const
{
    QFile f(file(id));
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}

void Projects::write(const QString &id, const QJsonObject &p)
{
    QSaveFile f(file(id));
    if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(p).toJson()) < 0 || !f.commit())
        Q_EMIT message(tr("Could not save the project"));
    Q_EMIT changed();
}

QVariantList Projects::list() const
{
    QVariantList out;
    QSet<QString> dirs;
    const auto saved = QDir(m_config->dir() + u"/projects"_s).entryInfoList({u"*.json"_s}, QDir::Files);
    for (const auto &fi : saved) {
        QVariantMap p = get(fi.completeBaseName());
        dirs << p[u"dir"_s].toString();
        out << p;
    }
    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) { return a.toMap()[u"used"_s].toDouble() > b.toMap()[u"used"_s].toDouble(); });
    const auto folders = QDir(folder()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Time);
    for (const auto &fi : folders)
        if (!dirs.contains(fi.filePath()))
            out << get(fi.fileName());
    return out;
}

QVariantMap Projects::get(const QString &id) const
{
    QJsonObject p = read(id);
    const bool saved = !p.isEmpty();
    if (!saved) {
        const QDir d(folder());
        // The folder's own spelling, which the id has lost.
        const auto all = d.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const auto &n : all)
            if (n == id || idFor(n) == id)
                p = {{u"name"_s, n}, {u"dir"_s, d.filePath(n)}};
        if (p.isEmpty())
            return {};
    }
    p[u"id"] = idFor(p[u"name"].toString());
    p[u"saved"] = saved;
    p[u"open"] = m_open.contains(p[u"id"].toString());
    return p.toVariantMap();
}

void Projects::update(const QString &id, const QVariantMap &project)
{
    QJsonObject p = QJsonObject::fromVariantMap(project);
    p.remove(u"id"_s);
    p.remove(u"open"_s);
    p.remove(u"saved"_s);
    write(id, p);
}

void Projects::remove(const QString &id)
{
    QFile::remove(file(id));
    Q_EMIT changed();
}

QStringList Projects::serverCommands(const QString &dir)
{
    const QDir d(dir);
    if (d.exists(u"package.json"_s)) {
        QFile f(d.filePath(u"package.json"_s));
        const auto scripts = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll())[u"scripts"].toObject() : QJsonObject();
        const QString tool = d.exists(u"pnpm-lock.yaml"_s) ? u"pnpm"_s : d.exists(u"yarn.lock"_s) ? u"yarn"_s : d.exists(u"bun.lock"_s) || d.exists(u"bun.lockb"_s) ? u"bun"_s : u"npm"_s;
        for (const auto &s : {u"dev"_s, u"start"_s, u"serve"_s})
            if (scripts.contains(s))
                return {tool + u" run "_s + s};
    }
    if (d.exists(u"manage.py"_s))
        return {u"python manage.py runserver"_s};
    if (d.exists(u"compose.yaml"_s) || d.exists(u"docker-compose.yml"_s))
        return {u"docker compose up"_s};
    if (d.exists(u"Cargo.toml"_s))
        return {u"cargo run"_s};
    return {};
}

// ---- making new ones --------------------------------------------------------------------------------------------
void Projects::create(const QString &name, const QString &kind)
{
    const QString dir = folder() + u'/' + name;
    if (QFileInfo::exists(dir)) {
        Q_EMIT message(tr("There is already a project called %1").arg(name));
        open(idFor(name));
        return;
    }
    QDir().mkpath(dir);
    auto put = [&](const QString &path, const QString &text) {
        QDir().mkpath(QFileInfo(dir + u'/' + path).path());
        QFile f(dir + u'/' + path);
        if (f.open(QIODevice::WriteOnly))
            f.write(QString(text).replace(u"@NAME@"_s, name).toUtf8());
    };
    QString ignore;
    if (kind == u"python") {
        put(u"main.py"_s, u"def main() -> None:\n    print(\"Hello from @NAME@!\")\n\n\nif __name__ == \"__main__\":\n    main()\n"_s);
        put(u"requirements.txt"_s, {});
        ignore = u".venv/\n__pycache__/\n*.pyc\n"_s;
    } else if (kind == u"web") {
        put(u"index.html"_s, u"<!doctype html>\n<html lang=\"en\">\n<head>\n  <meta charset=\"utf-8\">\n  <meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n  <title>@NAME@</title>\n  <link rel=\"stylesheet\" href=\"style.css\">\n</head>\n<body>\n  <h1>@NAME@</h1>\n  <script src=\"main.js\"></script>\n</body>\n</html>\n"_s);
        put(u"style.css"_s, u"body {\n  font-family: system-ui, sans-serif;\n  max-width: 40rem;\n  margin: 4rem auto;\n}\n"_s);
        put(u"main.js"_s, u"console.log(\"Hello from @NAME@\");\n"_s);
    } else if (kind == u"node") {
        put(u"package.json"_s, u"{\n  \"name\": \"@NAME@\",\n  \"version\": \"0.1.0\",\n  \"private\": true,\n  \"type\": \"module\",\n  \"scripts\": {\n    \"dev\": \"node --watch index.js\",\n    \"start\": \"node index.js\"\n  }\n}\n"_s.replace(u"@NAME@"_s, name.toLower()));
        put(u"index.js"_s, u"import { createServer } from \"node:http\";\n\ncreateServer((req, res) => res.end(\"Hello from @NAME@\\n\")).listen(3000, () => console.log(\"http://localhost:3000\"));\n"_s);
        ignore = u"node_modules/\n.env\n"_s;
    } else if (kind == u"rust") {
        put(u"Cargo.toml"_s, u"[package]\nname = \"@NAME@\"\nversion = \"0.1.0\"\nedition = \"2021\"\n"_s);
        put(u"src/main.rs"_s, u"fn main() {\n    println!(\"Hello from @NAME@!\");\n}\n"_s);
        ignore = u"target/\n"_s;
    } else if (kind == u"go") {
        put(u"go.mod"_s, u"module @NAME@\n\ngo 1.22\n"_s);
        put(u"main.go"_s, u"package main\n\nimport \"fmt\"\n\nfunc main() {\n\tfmt.Println(\"Hello from @NAME@!\")\n}\n"_s);
    } else if (kind == u"cpp") {
        put(u"CMakeLists.txt"_s, u"cmake_minimum_required(VERSION 3.20)\nproject(app CXX)\nset(CMAKE_CXX_STANDARD 20)\nadd_executable(app main.cpp)\n"_s);
        put(u"main.cpp"_s, u"#include <iostream>\n\nint main()\n{\n    std::cout << \"Hello from @NAME@!\\n\";\n}\n"_s);
        ignore = u"build/\n"_s;
    }
    put(u"README.md"_s, u"# @NAME@\n"_s);
    if (!ignore.isEmpty())
        put(u".gitignore"_s, ignore);
    QProcess::startDetached(u"git"_s, {u"-C"_s, dir, u"init"_s, u"-q"_s});
    open(idFor(name));
}

void Projects::clone(const QString &repo)
{
    const QString name = repo.section(u'/', 1);
    if (QFileInfo::exists(folder() + u'/' + name)) {
        open(idFor(name));
        return;
    }
    QDir().mkpath(folder());
    auto *git = new QProcess(this);
    git->setWorkingDirectory(folder());
    git->setProcessEnvironment([] { auto e = QProcessEnvironment::systemEnvironment(); e.insert(u"GIT_TERMINAL_PROMPT"_s, u"0"_s); return e; }());
    Q_EMIT message(tr("Cloning %1").arg(repo));
    connect(git, &QProcess::finished, this, [this, git, name, repo](int code) {
        git->deleteLater();
        if (code == 0)
            open(idFor(name));
        else
            Q_EMIT message(tr("Could not clone %1: %2").arg(repo, QString::fromLocal8Bit(git->readAllStandardError()).trimmed().section(u'\n', -1)));
    });
    git->start(u"git"_s, {u"clone"_s, u"--"_s, u"https://github.com/"_s + repo, name});
}

// ---- talking to KWin --------------------------------------------------------------------------------------------
void Projects::kwin(const QString &script)
{
    static int serial = 0;
    const QString name = u"bismuth-once-%1-%2"_s.arg(QCoreApplication::applicationPid()).arg(++serial);
    const QString path = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + u'/' + name + u".js"_s;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return;
    f.write((describe + script).toUtf8());
    f.close();
    auto bus = QDBusConnection::sessionBus();
    auto load = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Scripting"_s, u"org.kde.kwin.Scripting"_s, u"loadScript"_s);
    load << path << name;
    auto *w = new QDBusPendingCallWatcher(bus.asyncCall(load), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [w, path, name, bus]() mutable {
        w->deleteLater();
        const QDBusPendingReply<int> id = *w;
        if (id.isError() || id.value() < 0) {
            qWarning("KWin did not take the script: %s", qPrintable(id.error().message()));
            QFile::remove(path);
            return;
        }
        bus.asyncCall(QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Scripting/Script%1"_s.arg(id.value()), u"org.kde.kwin.Script"_s, u"run"_s));
        QTimer::singleShot(30000, [path, name, bus] {
            auto unload = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Scripting"_s, u"org.kde.kwin.Scripting"_s, u"unloadScript"_s);
            unload << name;
            bus.asyncCall(unload);
            QFile::remove(path);
        });
    });
}

void Projects::report(const QString &what, const QString &text)
{
    // Only KWin has any business calling this.
    if (calledFromDBus() && connection().interface()->serviceOwner(u"org.kde.KWin"_s) != QDBusContext::message().service())
        return;
    const QJsonObject o = QJsonDocument::fromJson(text.toUtf8()).object();
    const QString id = o[u"id"].toString();
    if (what == u"found") {   // still there, from before the shell restarted
        m_open[id] = o[u"desktop"].toString();
        if (!m_opened.contains(id))
            m_opened[id] = QDateTime::currentDateTime();
        m_current = id;
        Q_EMIT changed();
    } else if (what == u"opened") {
        m_open[id] = o[u"desktop"].toString();
        m_opened[id] = QDateTime::currentDateTime();
        m_current = id;
        launch(id, o[u"desktop"].toString());
        Q_EMIT changed();
    } else if (what == u"saved") {
        QJsonObject p = QJsonObject::fromVariantMap(get(id));
        for (const auto &k : {u"id"_s, u"open"_s, u"saved"_s})
            p.remove(k);
        if (p[u"name"].toString().isEmpty())
            p[u"name"] = o[u"name"].toString();
        const QJsonArray before = p[u"windows"].toArray();
        QJsonArray windows;
        QString dir = p[u"dir"].toString();
        const auto raw = o[u"windows"].toArray();
        for (const auto &v : raw) {
            QJsonObject w = windowFor(v.toObject(), dir);
            if (w[u"app"].toString().startsWith(u"org.bismuth"_s))
                continue;
            if (dir.isEmpty() && w[u"kind"].toString() == u"terminal")
                dir = w[u"dir"].toString();
            // Keep what was set by hand for this window before.
            for (const auto &old : before) {
                const auto b = old.toObject();
                if (b[u"app"] == w[u"app"] && b[u"command"] == w[u"command"]) {
                    w[u"allowed"] = b[u"allowed"];
                    if (w[u"urls"].toArray().isEmpty())
                        w[u"urls"] = b[u"urls"];
                    break;
                }
            }
            windows << w;
        }
        // A browser says nothing about its pages, but the dev server next to it says which one matters.
        QJsonArray ports;
        for (const auto &w : std::as_const(windows))
            for (const auto &port : w[u"ports"].toArray())
                ports << u"http://localhost:%1"_s.arg(port.toInt());
        for (auto i = 0; i < windows.size(); ++i) {
            QJsonObject w = windows[i].toObject();
            if (w[u"kind"].toString() == u"browser" && w[u"urls"].toArray().isEmpty() && !ports.isEmpty()) {
                w[u"urls"] = ports;
                windows[i] = w;
            }
        }
        // Leaving a workspace whose windows are all closed must not wipe the layout.
        if (!windows.isEmpty() || !o[u"auto"].toBool())
            p[u"windows"] = windows;
        p[u"dir"] = dir;
        p[u"used"] = double(QDateTime::currentSecsSinceEpoch());
        write(id, p);
        if (!m_open.contains(id)) {
            m_open[id] = o[u"desktop"].toString();
            Q_EMIT changed();
        }
        if (!o[u"auto"].toBool())
            Q_EMIT message(tr("Saved %1").arg(p[u"name"].toString()));
    } else if (what == u"closed") {
        m_open.remove(id);
        m_opened.remove(id);
        Q_EMIT changed();
    } else if (what == u"desktop") {
        // You moved to another workspace: remember how the one you left looked.
        const QString left = m_current;
        m_current = m_open.key(o[u"desktop"].toString());
        const auto gone = m_open.key(o[u"removed"].toString());
        if (!gone.isEmpty())
            m_open.remove(gone);
        if (!left.isEmpty() && left != m_current && left != gone && m_config->value(u"projectAutosave"_s).toBool()
            && m_opened.value(left).secsTo(QDateTime::currentDateTime()) > 60)
            kwin(u"{ const d = workspace.desktops.find(d => String(d.id) === %1); if (d) tell('saved', { id: %2, auto: true, desktop: String(d.id), windows: describe(d) }); }"_s
                     .arg(js(m_open.value(left)), js(left)));
        Q_EMIT changed();
    }
}

QJsonObject Projects::windowFor(const QJsonObject &w, const QString &projectDir)
{
    const QString app = w[u"app"].toString();
    const qint64 pid = w[u"pid"].toInteger();
    const QString kind = kindOf(app);
    QJsonObject out{{u"app"_s, app}, {u"kind"_s, kind}, {u"title"_s, w[u"title"]}, {u"rect"_s, w[u"rect"]}, {u"maximized"_s, w[u"maximized"]}, {u"minimized"_s, w[u"minimized"]}};
    if (kind == u"terminal") {
        const auto t = ProcInfo::terminal(pid);
        out[u"dir"] = t.cwd.isEmpty() ? projectDir : t.cwd;
        if (!t.command.isEmpty()) {
            out[u"command"] = KShell::joinArgs(t.command);
            out[u"allowed"] = ProcInfo::isServer(t.command);   // anything else waits for a yes in Settings
            QJsonArray ports;
            const auto open = ProcInfo::listeningPorts(pid);
            for (int p : open)
                ports << p;
            if (!ports.isEmpty())
                out[u"ports"] = ports;
        }
    } else if (kind != u"browser") {
        // Files and folders it was started with.
        const QString cwd = ProcInfo::cwd(pid);
        QJsonArray args;
        const auto line = ProcInfo::commandLine(pid).mid(1);
        for (const auto &a : line) {
            const QString path = a.startsWith(u"file://"_s) ? QUrl(a).toLocalFile() : QDir(cwd).absoluteFilePath(a);
            if (!a.startsWith(u'-') && !a.isEmpty() && QFileInfo::exists(path))
                args << path;
        }
        if (args.isEmpty() && kind == u"editor" && !projectDir.isEmpty())
            args << projectDir;
        out[u"args"] = args;
    }
    return out;
}

// ---- opening ----------------------------------------------------------------------------------------------------
void Projects::open(const QString &asked)
{
    const QVariantMap p = get(idFor(asked));
    if (p.isEmpty()) {
        Q_EMIT message(tr("There is no project called %1").arg(asked));
        return;
    }
    const QString id = p[u"id"_s].toString();
    // Go to its workspace if it has one, otherwise use this one if it's empty, otherwise make one.
    kwin(uR"({
        const id = %1, name = %2, known = %3;
        let d = workspace.desktops.find(d => String(d.id) === known) || workspace.desktops.find(d => d.name === name);
        if (d) {
            workspace.currentDesktop = d;
            // Everything in it was closed, or the shell doesn't remember it: start what is missing.
            tell(describe(d).length ? 'found' : 'opened', { id: id, desktop: String(d.id) });
        } else {
            const here = workspace.currentDesktop;
            const used = describe(here).length > 0;
            if (used || workspace.desktops.length === 1) {
                workspace.createDesktop(workspace.desktops.length, name);
                d = workspace.desktops[workspace.desktops.length - 1];
            } else {
                d = here;
                d.name = name;
            }
            workspace.currentDesktop = d;
            tell('opened', { id: id, desktop: String(d.id) });
        }
    })"_s.arg(js(id), js(p[u"name"_s].toString()), js(m_open.value(id))));
}

void Projects::launch(const QString &id, const QString &desktop)
{
    QJsonObject p = QJsonObject::fromVariantMap(get(id));
    QJsonArray windows = p[u"windows"].toArray();
    const QString dir = p[u"dir"].toString();
    if (windows.isEmpty()) {
        // First time: an editor on the left, a terminal on the right, and the dev server if there is an obvious one.
        const auto editor = preferredEditor();
        if (!editor.isEmpty())
            windows << QJsonObject{{u"app"_s, editor}, {u"kind"_s, u"editor"_s}, {u"args"_s, QJsonArray{dir}}, {u"rect"_s, QJsonArray{0, 0, 0.6, 1}}};
        windows << QJsonObject{{u"app"_s, u"org.kde.konsole"_s}, {u"kind"_s, u"terminal"_s}, {u"dir"_s, dir}, {u"rect"_s, QJsonArray{0.6, 0, 0.4, 1}}};
    }
    const auto until = QDateTime::currentDateTime().addSecs(60);
    for (const auto &v : std::as_const(windows)) {
        const QJsonObject w = v.toObject();
        m_expected.append({w, desktop, until, {}});
        start(w, p);
    }
    p.remove(u"id"_s);
    p.remove(u"open"_s);
    p.remove(u"saved"_s);
    p[u"used"] = double(QDateTime::currentSecsSinceEpoch());
    write(id, p);
}

// Try the address until something answers, then carry on. Gives up quietly after half a minute.
static void whenUp(const QUrl &url, int tries, const std::function<void()> &then)
{
    auto *s = new QTcpSocket(qApp);
    auto again = [s, url, tries, then] {
        s->deleteLater();
        if (tries > 0)
            QTimer::singleShot(500, qApp, [=] { whenUp(url, tries - 1, then); });
        else
            then();
    };
    QObject::connect(s, &QTcpSocket::connected, qApp, [s, then] {
        s->deleteLater();
        then();
    });
    QObject::connect(s, &QTcpSocket::errorOccurred, qApp, again);
    s->connectToHost(url.host(), quint16(url.port(80)));
}

void Projects::start(const QJsonObject &w, const QJsonObject &project)
{
    const QString kind = w[u"kind"].toString(), app = w[u"app"].toString();
    QString dir = w[u"dir"].toString(project[u"dir"].toString());
    if (!QFileInfo(dir).isDir())
        dir = project[u"dir"].toString();
    if (kind == u"terminal") {
        const bool run = w[u"allowed"].toBool() && m_config->value(u"projectServers"_s).toBool();
        const QString command = w[u"command"].toString();
        // A command you haven't allowed is shown, not run.
        const QString line = command.isEmpty() ? QString() : run ? command + u"\nexec \"${SHELL:-bash}\""_s : u"printf '%s\\n' "_s + KShell::quoteArg(tr("Last time this was running: %1").arg(command)) + u"\nexec \"${SHELL:-bash}\""_s;
        const auto s = KService::serviceByDesktopName(app);
        QString exe = s ? KShell::splitArgs(s->exec()).value(0) : app;
        QStringList cmd{exe};
        if (app == u"org.kde.konsole")
            cmd << u"--separate"_s << u"--workdir"_s << dir;
        if (!line.isEmpty())
            cmd << u"-e"_s << u"bash"_s << u"-c"_s << line;
        m_expected.last().command = cmd.mid(1);
        Launcher::run(cmd, dir);
        return;
    }
    if (kind == u"browser") {
        QStringList urls;
        for (const auto &u : w[u"urls"].toArray())
            urls << u.toString();
        const QUrl first(urls.value(0));
        auto go = [app, urls] { Launcher::app(app, urls); };
        if (first.host() == u"localhost" || first.host() == u"127.0.0.1")
            whenUp(first, 60, go);
        else
            go();
        return;
    }
    // Editors like to put everything in the window they already have, which belongs to another project.
    static const QHash<QString, QString> fresh = {{u"org.kde.kate"_s, u"--startanon"_s}, {u"code"_s, u"-n"_s}, {u"codium"_s, u"-n"_s}, {u"vscodium"_s, u"-n"_s},
        {u"com.visualstudio.code"_s, u"-n"_s}, {u"dev.zed.Zed"_s, u"-n"_s}, {u"cursor"_s, u"-n"_s}};
    const auto service = KService::serviceByDesktopName(app);
    if (kind == u"editor" && fresh.contains(app) && service) {
        // "env X=1 code %F" keeps everything before the file placeholder
        QStringList cmd = KShell::splitArgs(service->exec());
        cmd.removeIf([](const QString &a) { return a.size() == 2 && a[0] == u'%'; });
        cmd << fresh[app];
        for (const auto &a : w[u"args"].toArray())
            cmd << a.toString();
        m_expected.last().command = cmd.mid(1);
        Launcher::run(cmd, dir);
        return;
    }
    QStringList urls;
    for (const auto &a : w[u"args"].toArray())
        urls << QUrl::fromLocalFile(a.toString()).toString();
    if (!Launcher::app(app, urls, dir))
        Q_EMIT message(tr("%1 isn't installed any more").arg(app));
}

QString Projects::preferredEditor()
{
    for (const auto &e : {u"codium"_s, u"vscodium"_s, u"code"_s, u"com.visualstudio.code"_s, u"dev.zed.Zed"_s, u"org.kde.kate"_s, u"org.gnome.TextEditor"_s})
        if (KService::serviceByDesktopName(e))
            return e;
    return {};
}

QString Projects::claim(const QString &app, int pid)
{
    const auto now = QDateTime::currentDateTime();
    m_expected.removeIf([&](const Expected &e) { return e.until < now; });
    const auto command = ProcInfo::commandLine(pid).mid(1);
    qsizetype found = -1;
    for (qsizetype i = 0; i < m_expected.size(); ++i) {
        if (m_expected[i].window[u"app"].toString().compare(app, Qt::CaseInsensitive) != 0)
            continue;
        const bool exact = !m_expected[i].command.isEmpty() && m_expected[i].command == command;
        if (found < 0 || exact)
            found = i;
        if (exact)
            break;
    }
    if (found >= 0) {
        const Expected e = m_expected.takeAt(found);
        return QString::fromUtf8(QJsonDocument(QJsonObject{{u"desktop"_s, e.desktop}, {u"rect"_s, e.window[u"rect"]}, {u"maximized"_s, e.window[u"maximized"]}, {u"minimized"_s, e.window[u"minimized"]}}).toJson(QJsonDocument::Compact));
    }
    return {};
}

void Projects::save(const QString &name)
{
    const QString id = name.isEmpty() ? m_current : idFor(name);
    if (id.isEmpty()) {
        Q_EMIT message(tr("Give the project a name first"));
        return;
    }
    m_current = id;
    const QString shown = name.isEmpty() ? get(id)[u"name"_s].toString() : name;
    kwin(u"{ const d = workspace.currentDesktop; d.name = %2; tell('saved', { id: %1, name: %2, desktop: String(d.id), windows: describe(d) }); }"_s.arg(js(id), js(shown)));
}

void Projects::close(const QString &id)
{
    if (!m_open.contains(id))
        return;
    const bool keep = m_config->value(u"projectAutosave"_s).toBool();
    // Apps with unsaved work ask first; their workspace stays until they are gone.
    kwin(uR"({
        const d = workspace.desktops.find(d => String(d.id) === %1);
        if (d) {
            if (%3) tell('saved', { id: %2, auto: true, desktop: String(d.id), windows: describe(d) });
            const mine = workspace.stackingOrder.filter(w => w.normalWindow && !w.onAllDesktops && w.desktops.includes(d));
            let left = mine.length;
            const done = () => {
                if (left > 0) return;
                tell('closed', { id: %2 });
                if (workspace.desktops.length > 1) workspace.removeDesktop(d);
            };
            for (const w of mine) { w.closed.connect(() => { left--; done(); }); w.closeWindow(); }
            done();
        }
    })"_s.arg(js(m_open.value(id)), js(id), keep ? u"true"_s : u"false"_s));
}
