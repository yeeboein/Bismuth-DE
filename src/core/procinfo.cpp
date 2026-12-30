// SPDX-License-Identifier: GPL-3.0-or-later
#include "procinfo.h"
#include <QDir>
#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QSet>

using namespace Qt::StringLiterals;

static QByteArray slurp(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

static QString proc(qint64 pid, const char *what)
{
    return u"/proc/%1/%2"_s.arg(pid).arg(QLatin1StringView(what));
}

// Fields after "(name)": 0 state, 1 parent, 2 group, 3 session, 4 tty, 5 foreground group
static QList<QByteArray> stat(qint64 pid)
{
    const QByteArray s = slurp(proc(pid, "stat"));
    return s.mid(s.lastIndexOf(')') + 2).split(' ');
}

QStringList ProcInfo::commandLine(qint64 pid)
{
    QStringList out;
    const auto parts = slurp(proc(pid, "cmdline")).split('\0');
    for (const auto &p : parts)
        out << QString::fromLocal8Bit(p);
    while (!out.isEmpty() && out.last().isEmpty())
        out.removeLast();
    return out;
}

QString ProcInfo::cwd(qint64 pid)
{
    return QFile::symLinkTarget(proc(pid, "cwd"));
}

QList<qint64> ProcInfo::descendants(qint64 root)
{
    QMultiHash<qint64, qint64> children;
    const auto entries = QDir(u"/proc"_s).entryList(QDir::Dirs);
    for (const auto &e : entries) {
        bool ok;
        const qint64 pid = e.toLongLong(&ok);
        if (ok)
            children.insert(stat(pid).value(1).toLongLong(), pid);
    }
    QList<qint64> out{root};
    for (qsizetype i = 0; i < out.size(); ++i)
        out << children.values(out[i]);
    out.removeFirst();
    return out;
}

// "node /usr/bin/npm run dev" is what the kernel sees; "npm run dev" is what was typed
static QStringList asTyped(const QStringList &command)
{
    static const QRegularExpression runner(u"/(npm|npx|pnpm|yarn)(-cli)?(\\.c?js)?$"_s);
    if (command.size() > 1 && command[0].endsWith(u"node"_s))
        if (const auto m = runner.match(command[1]); m.hasMatch())
            return QStringList{m.captured(1)} + command.mid(2);
    return command;
}

ProcInfo::Terminal ProcInfo::terminal(qint64 pid)
{
    static const QSet<QString> shells = {u"bash"_s, u"zsh"_s, u"fish"_s, u"sh"_s, u"dash"_s, u"nu"_s};
    auto kids = descendants(pid);
    std::sort(kids.begin(), kids.end());
    kids.removeIf([](qint64 k) { return stat(k).value(4).toInt() == 0; });   // no terminal of its own: a helper
    for (qint64 k : std::as_const(kids)) {
        const auto line = commandLine(k);
        if (line.isEmpty())
            continue;
        if (!shells.contains(line[0].section(u'/', -1).remove(u'-')))
            return {cwd(k), asTyped(line)};   // "konsole -e npm run dev": there is no shell
        const auto st = stat(k);
        const qint64 front = st.value(5).toLongLong();
        if (front > 0 && front != st.value(2).toLongLong())
            return {cwd(front), asTyped(commandLine(front))};
        // "bash -c 'npm run dev; exec bash'" runs it without a group of its own
        for (qint64 c : descendants(k)) {
            const auto inner = commandLine(c);
            if (!inner.isEmpty() && !shells.contains(inner[0].section(u'/', -1)))
                return {cwd(c), asTyped(inner)};
        }
        return {cwd(k), {}};
    }
    return {};
}

QList<int> ProcInfo::listeningPorts(qint64 pid)
{
    QHash<QByteArray, int> listening;
    for (const char *file : {"net/tcp", "net/tcp6"}) {
        const auto lines = slurp(proc(pid, file)).split('\n');
        for (const auto &l : lines) {
            const auto f = l.simplified().split(' ');
            if (f.value(3) == "0A")
                listening.insert(f.value(9), f.value(1).split(':').value(1).toInt(nullptr, 16));
        }
    }
    QSet<int> ports;
    auto all = descendants(pid);
    all << pid;
    for (qint64 p : std::as_const(all)) {
        const QDir fds(proc(p, "fd"));
        const auto links = fds.entryList(QDir::System | QDir::Files);
        for (const auto &fd : links) {
            const QByteArray t = QFile::symLinkTarget(fds.filePath(fd)).toLatin1();
            const auto a = t.indexOf("socket:[");
            if (a >= 0)
                if (const int port = listening.value(t.mid(a + 8).chopped(1)))
                    ports << port;
        }
    }
    QList<int> out(ports.begin(), ports.end());
    std::sort(out.begin(), out.end());
    return out;
}

bool ProcInfo::isServer(const QStringList &c)
{
    if (c.isEmpty())
        return false;
    QStringList words = c;
    words[0] = words[0].section(u'/', -1);
    for (int i = 1; i < words.size() && i < 2; ++i)
        words[i] = words[i].section(u'/', -1);
    static const QRegularExpression re(
        u"^("
        "(npm|pnpm|yarn|bun|deno)( run| task)? (dev|start|serve|watch|preview)\\b|"
        "(npx |bunx |node )?(vite|next|astro|nuxt|webpack|parcel|nodemon|expo|ng)( dev| serve| start| watch)?( |$)|"
        "cargo (watch|run|leptos)\\b|go run |air$|"
        "python[\\d.]* (manage\\.py runserver|-m http\\.server|-m flask|-m uvicorn)|(flask|uvicorn|gunicorn|django-admin|mkdocs|jupyter|streamlit)\\b|"
        "(bin/)?rails (s|server)\\b|php (artisan serve|-S)|hugo serve|jekyll serve|mix phx\\.server|"
        "docker[ -]compose up|make (dev|serve|watch|run)\\b|just (dev|serve|watch|run)\\b|"
        "(n?vim|hx|helix|nano|emacs|micro|htop|btop|lazygit)\\b"
        ")"_s);
    return re.match(words.join(u' ')).hasMatch();
}
