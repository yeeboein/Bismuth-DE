// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from Devium Spotlight, https://github.com/yeeboein/devium-linux (GPL-3.0).
#include "finder.h"
#include "config.h"
#include "launcher.h"
#include "maths.h"
#include "projects.h"
#include <KApplicationTrader>
#include <KGlobalShortcutInfo>
#include <KConfig>
#include <KConfigGroup>
#include <KPluginMetaData>
#include <KService>
#include <KShell>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonDocument>
#include <QPointer>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace
{
enum Slot { Top, Apps, Windows, Settings, Switches, Keys, FilesSlot, Web };

const QString usageFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + u"/bismuth/usage.json"_s;
}

QString notesFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + u"/Notes.md"_s;
}

struct Site {
    const char16_t *word, *name, *url;
};
constexpr Site sites[] = {
    {u"g", u"Google", u"https://www.google.com/search?q="},
    {u"ddg", u"DuckDuckGo", u"https://duckduckgo.com/?q="},
    {u"yt", u"YouTube", u"https://www.youtube.com/results?search_query="},
    {u"wiki", u"Wikipedia", u"https://en.wikipedia.org/w/index.php?search="},
    {u"gh", u"GitHub", u"https://github.com/search?q="},
    {u"aur", u"the AUR", u"https://aur.archlinux.org/packages?K="},
    {u"arch", u"the Arch Wiki", u"https://wiki.archlinux.org/index.php?search="},
    {u"pkg", u"Arch packages", u"https://archlinux.org/packages/?q="},
    {u"so", u"Stack Overflow", u"https://stackoverflow.com/search?q="},
    {u"maps", u"OpenStreetMap", u"https://www.openstreetmap.org/search?query="},
    {u"r", u"Reddit", u"https://www.reddit.com/search/?q="},
};

struct Switch {
    const char16_t *words, *title, *action;
};
constexpr Switch switchList[] = {
    {u"dark mode night theme", u"Dark mode", u"scheme dark"},
    {u"light mode day theme", u"Light mode", u"scheme light"},
    {u"wifi wi-fi on", u"Turn Wi-Fi on", u"wifi on"},
    {u"wifi wi-fi off", u"Turn Wi-Fi off", u"wifi off"},
    {u"bluetooth on", u"Turn Bluetooth on", u"bluetooth on"},
    {u"bluetooth off", u"Turn Bluetooth off", u"bluetooth off"},
    {u"mute sound volume", u"Mute the sound", u"mute on"},
    {u"unmute sound volume", u"Unmute the sound", u"mute off"},
    {u"focus mode do not disturb on", u"Focus mode on", u"focus on"},
    {u"focus mode do not disturb off", u"Focus mode off", u"focus off"},
    {u"tiling tile windows hyprland toggle on off", u"Tiling on or off for this workspace", u"tiling"},
    {u"lock screen", u"Lock the screen", u"lock"},
    {u"log out logout sign out leave", u"Log out", u"logout"},
    {u"shut down shutdown power off turn off", u"Shut down", u"shutdown"},
    {u"restart reboot", u"Restart", u"reboot"},
    {u"sleep suspend", u"Sleep", u"suspend"},
    {u"undo last setting change", u"Undo the last settings change", u"undo"},
    {u"arrange widgets edit desktop", u"Arrange the desktop widgets", u"widgets"},
    {u"timer countdown", u"Start a 5 minute timer", u"timer 5"},
};

int score(const QString &name, const QString &words, const QString &q)
{
    const QString n = name.toLower();
    if (n == q)
        return 100;
    if (n.startsWith(q))
        return 80;
    const auto parts = n.split(u' ');
    if (std::any_of(parts.begin(), parts.end(), [&](const QString &w) { return w.startsWith(q); }))
        return 60;
    // "vsc" finds Visual Studio Code
    QString initials;
    for (const auto &w : parts)
        if (!w.isEmpty())
            initials += w[0];
    if (q.size() > 1 && initials.startsWith(q))
        return 55;
    return n.contains(q) ? 45 : words.contains(q, Qt::CaseInsensitive) ? 30 : 0;
}

// The words must each start some word of the text.
bool allStart(const QString &words, const QString &text)
{
    const QStringList t = text.toLower().split(QRegularExpression(u"[^\\w-]+"_s), Qt::SkipEmptyParts);
    const auto list = words.toLower().split(u' ', Qt::SkipEmptyParts);
    return !list.isEmpty() && std::all_of(list.begin(), list.end(), [&](const QString &w) {
        return std::any_of(t.begin(), t.end(), [&](const QString &x) { return x.startsWith(w); });
    });
}
}

Finder::Finder(Config *config, Projects *projects, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_projects(projects)
{
    qDBusRegisterMetaType<KGlobalShortcutInfo>();
    qDBusRegisterMetaType<QList<KGlobalShortcutInfo>>();
    QFile f(usageFile());
    if (f.open(QIODevice::ReadOnly))
        m_usage = QJsonDocument::fromJson(f.readAll()).object();
}

QVariantMap Finder::item(const QString &title, const QString &sub, const QString &icon, const QString &tag, const QString &kind, const QVariant &value, int score)
{
    return {{u"title"_s, title}, {u"sub"_s, sub}, {u"icon"_s, icon}, {u"tag"_s, tag}, {u"kind"_s, kind}, {u"value"_s, value}, {u"score"_s, score}};
}

void Finder::setQuery(const QString &query)
{
    if (query == m_query)
        return;
    m_query = query;
    *m_live = ++m_serial;
    Q_EMIT queryChanged();
    m_parts.clear();
    const QString raw = query.trimmed(), q = raw.toLower();
    if (!q.isEmpty()) {
        bool handled = false;
        m_parts[Top] = special(raw, &handled);
        if (!handled) {
            if (m_config->value(u"spotCalc"_s).toBool()) {
                const QString units = Maths::convert(raw), sum = Maths::calc(raw);
                if (!units.isEmpty())
                    m_parts[Top] << item(units, tr("Press Enter to copy"), u"accessories-calculator"_s, tr("Answer"), u"copy"_s, units.section(u" = "_s, 1).section(u' ', 0, 0));
                if (!sum.isEmpty())
                    m_parts[Top] << item(u"= "_s + sum, tr("Press Enter to copy"), u"accessories-calculator"_s, tr("Answer"), u"copy"_s, QString(sum).remove(u','));
            }
            if (m_config->value(u"spotProjects"_s).toBool() && q.size() > 1)
                m_parts[Top] << projectItems(q);
            if (m_config->value(u"spotApps"_s).toBool())
                m_parts[Apps] = apps(q);
            if (m_config->value(u"spotSettings"_s).toBool() && q.size() > 1)
                m_parts[Settings] = settings(q);
            if (q.size() > 2) {
                m_parts[Switches] = switches(q);
                windows(raw);
                keybinds(raw, false);
                if (m_config->value(u"spotFiles"_s).toBool())
                    files(q);
            }
            m_parts[Web] = web(raw);
        }
    }
    publish();
}

void Finder::later(int slot, const Results &r, int serial)
{
    if (serial != m_serial || r.isEmpty())
        return;
    m_parts[slot] = r;
    publish();
}

void Finder::publish()
{
    m_shown.clear();
    for (const auto &part : std::as_const(m_parts))
        m_shown << part;
    Q_EMIT resultsChanged();
}

// ---- words that mean one thing only -----------------------------------------------------------------------------
Finder::Results Finder::special(const QString &raw, bool *handled)
{
    const QString q = raw.toLower();
    const QString first = q.section(u' ', 0, 0), rest = raw.section(u' ', 1).trimmed();
    *handled = true;
    if (q.startsWith(u'>') && m_config->value(u"spotCommands"_s).toBool()) {
        const QString cmd = raw.mid(1).trimmed();
        if (cmd.isEmpty())
            return {};
        return {item(cmd, tr("Run in the terminal"), u"utilities-terminal"_s, tr("Command"), u"terminal"_s, cmd),
                item(cmd, tr("Run without a window"), u"system-run"_s, tr("Command"), u"run"_s, QStringList{u"bash"_s, u"-c"_s, cmd})};
    }
    if ((q.startsWith(u':') || first == u"emoji") && m_config->value(u"spotEmoji"_s).toBool())
        return emoji(first == u"emoji" ? rest : raw.mid(1));
    if (first == u"clip" || first == u"clipboard") {
        clipboard(rest);
        return {};
    }
    if (first == u"note" || first == u"notes")
        return notes(rest);
    if (first == u"proj" || first == u"project" || first == u"projects")
        return projectItems(rest);
    if (first == u"new")
        return templates(rest);
    if (first == u"snip")
        return snippets(rest);
    if (first == u"docs" && !rest.isEmpty()) {
        Results r;
        if (!QStandardPaths::findExecutable(u"zeal"_s).isEmpty())
            r << item(tr("Search the offline docs for “%1”").arg(rest), u"Zeal"_s, u"zeal"_s, tr("Docs"), u"run"_s, QStringList{u"zeal"_s, rest});
        return r << item(tr("Search the web docs for “%1”").arg(rest), u"DevDocs"_s, u"internet-web-browser"_s, tr("Docs"), u"open"_s,
                         QString(u"https://devdocs.io/#q="_s + QString::fromLatin1(QUrl::toPercentEncoding(rest))));
    }
    static const QRegularExpression timer(u"^timer\\s+(\\d+)\\s*(s|sec|m|min|h|hour)?\\w*\\s*(.*)$"_s, QRegularExpression::CaseInsensitiveOption);
    if (const auto m = timer.match(raw); m.hasMatch()) {
        const QString unit = m.captured(2).toLower();
        const double minutes = m.captured(1).toDouble() * (unit.startsWith(u's') ? 1 / 60.0 : unit.startsWith(u'h') ? 60 : 1);
        return {item(tr("Start a timer: %1").arg(raw.mid(6)), tr("It counts down next to the clock"), u"chronometer"_s, tr("Timer"), u"shell"_s,
                     QString(u"timer %1 %2"_s.arg(minutes).arg(m.captured(3))))};
    }
    static const QRegularExpression ask(u"\\b(key ?binds?|key ?bindings?|short ?cuts?|hot ?keys?|keys)\\b|^(how (do|can) (i|you)|how to)\\b"_s);
    if (q.contains(ask)) {
        keybinds(raw, true);
        return {};
    }
    static const QRegularExpression github(u"^(?:clone\\s+)?(?:https?://github\\.com/|git@github\\.com:)([\\w.-]+)/([\\w.-]+?)(?:\\.git)?/?$"_s, QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression clone(u"^clone\\s+([\\w.-]+)/([\\w.-]+)$"_s, QRegularExpression::CaseInsensitiveOption);
    auto m = github.match(raw);
    if (!m.hasMatch())
        m = clone.match(raw);
    *handled = m.hasMatch();
    if (*handled) {
        const QString repo = m.captured(1) + u'/' + m.captured(2);
        return {item(tr("Clone %1 and open it").arg(repo), tr("Into your projects folder, with its own workspace"), u"git"_s, tr("Clone"), u"clone"_s, repo),
                item(tr("Open %1 on GitHub").arg(repo), tr("In your browser"), u"internet-web-browser"_s, tr("Web"), u"open"_s, QString(u"https://github.com/"_s + repo))};
    }
    return {};
}

// ---- apps -------------------------------------------------------------------------------------------------------
Finder::Results Finder::apps(const QString &q) const
{
    Results r;
    const bool usage = m_config->value(u"recentApps"_s).toBool();
    const auto all = KApplicationTrader::query([](const KService::Ptr &s) { return !s->noDisplay(); });
    for (const auto &s : all) {
        int n = score(s->name(), s->genericName() + u' ' + s->keywords().join(u' ') + u' ' + s->desktopEntryName(), q);
        if (!n)
            continue;
        if (usage)
            n += std::min(m_usage[s->storageId()][u"n"].toInt(), 6) * 3;
        r << item(s->name(), s->comment().isEmpty() ? s->genericName() : s->comment(), s->icon(), tr("App"), u"app"_s, s->storageId(), n);
    }
    std::stable_sort(r.begin(), r.end(), [](const QVariant &a, const QVariant &b) { return a.toMap()[u"score"_s].toInt() > b.toMap()[u"score"_s].toInt(); });
    return r.mid(0, 7);
}

QVariantList Finder::allApps() const
{
    Results r;
    const bool usage = m_config->value(u"recentApps"_s).toBool();
    auto all = KApplicationTrader::query([](const KService::Ptr &s) { return !s->noDisplay(); });
    std::sort(all.begin(), all.end(), [&](const auto &a, const auto &b) {
        const int x = usage ? m_usage[a->storageId()][u"n"].toInt() : 0, y = usage ? m_usage[b->storageId()][u"n"].toInt() : 0;
        return x != y ? x > y : a->name().localeAwareCompare(b->name()) < 0;
    });
    for (const auto &s : std::as_const(all))
        r << item(s->name(), s->comment(), s->icon(), tr("App"), u"app"_s, s->storageId());
    return r;
}

QVariantList Finder::recent() const
{
    QList<std::pair<double, QString>> times;
    for (auto it = m_usage.begin(); it != m_usage.end(); ++it)
        times.append({it.value()[u"t"].toDouble(), it.key()});
    std::sort(times.rbegin(), times.rend());
    Results r;
    for (const auto &[t, id] : std::as_const(times)) {
        const auto s = KService::serviceByStorageId(id);
        if (s && r.size() < 8)
            r << item(s->name(), tr("Recent"), s->icon(), tr("App"), u"app"_s, id);
    }
    return r;
}

void Finder::remember(const QString &id)
{
    if (!m_config->value(u"recentApps"_s).toBool())
        return;
    m_usage[id] = QJsonObject{{u"n"_s, m_usage[id][u"n"].toInt() + 1}, {u"t"_s, double(QDateTime::currentSecsSinceEpoch())}};
    QDir().mkpath(QFileInfo(usageFile()).path());
    QSaveFile f(usageFile());
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(m_usage).toJson(QJsonDocument::Compact));
        f.commit();
    }
}

void Finder::forgetUsage()
{
    m_usage = {};
    QFile::remove(usageFile());
}

// ---- settings: Bismuth's own, then every KDE module --------------------------------------------------------------
QVariantList Finder::kdeModules()
{
    static const QVariantList modules = [] {
        QVariantList r;
        QSet<QString> seen;
        // System Settings keeps its groups in small files: id -> { name, parent, weight }
        struct Group { QString name, parent; int weight; };
        QHash<QString, Group> groups;
        const auto dirs = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, u"systemsettings/categories"_s, QStandardPaths::LocateDirectory);
        for (const auto &d : dirs) {
            const auto files = QDir(d).entryInfoList({u"*.desktop"_s});
            for (const auto &f : files) {
                const KConfig cfg(f.filePath(), KConfig::SimpleConfig);
                const KConfigGroup g(&cfg, u"Desktop Entry"_s);
                const QString id = g.readEntry("X-KDE-System-Settings-Category");
                groups.insert(id, {id == u"rootcategory" ? QObject::tr("Overview") : g.readEntry("Name"), g.readEntry("X-KDE-System-Settings-Parent-Category"), g.readEntry("X-KDE-Weight", 100)});
            }
        }
        const auto top = [&](QString id) {
            for (int i = 0; i < 5 && groups.contains(id) && !groups[id].parent.isEmpty(); ++i)
                id = groups[id].parent;
            return groups.value(id, {QObject::tr("Other"), {}, 1000});
        };
        for (const auto &ns : {u"plasma/kcms/systemsettings"_s, u"plasma/kcms/systemsettings_qwidgets"_s}) {
            const auto found = KPluginMetaData::findPlugins(ns);
            for (const auto &m : found) {
                if (seen.contains(m.pluginId()) || m.isHidden())
                    continue;
                seen << m.pluginId();
                const Group g = top(m.value(u"X-KDE-System-Settings-Parent-Category"_s));
                r << QVariantMap{{u"title"_s, m.name()}, {u"sub"_s, m.description()}, {u"icon"_s, m.iconName()}, {u"id"_s, m.pluginId()}, {u"group"_s, g.name}, {u"weight"_s, g.weight},
                                 {u"words"_s, QString(m.value(u"X-KDE-Keywords"_s) + u' ' + m.value(u"X-KDE-System-Settings-Parent-Category"_s))}};
            }
        }
        std::sort(r.begin(), r.end(), [](const QVariant &a, const QVariant &b) { return a.toMap()[u"title"_s].toString().localeAwareCompare(b.toMap()[u"title"_s].toString()) < 0; });
        return r;
    }();
    return modules;
}

Finder::Results Finder::settings(const QString &q) const
{
    Results r;
    const auto own = m_config->search(q);
    for (const auto &v : own.first(std::min<qsizetype>(own.size(), 4))) {
        const auto e = v.toMap();
        r << item(e[u"label"_s].toString(), e[u"page"_s].toString(), u"preferences-desktop"_s, tr("Setting"), u"setting"_s, e[u"key"_s]);
    }
    const auto modules = kdeModules();
    for (const auto &v : modules) {
        const auto m = v.toMap();
        if (r.size() < 8 && allStart(q, m[u"title"_s].toString() + u' ' + m[u"words"_s].toString()))
            r << item(m[u"title"_s].toString(), m[u"sub"_s].toString(), m[u"icon"_s].toString(), tr("Setting"), u"kcm"_s, m[u"id"_s]);
    }
    return r;
}

Finder::Results Finder::switches(const QString &q) const
{
    Results r;
    for (const auto &s : switchList)
        if (r.size() < 4 && allStart(q, QString::fromUtf16(s.words)))
            r << item(QString::fromUtf16(s.title), {}, u"preferences-system"_s, tr("Switch"), u"shell"_s, QString::fromUtf16(s.action));
    return r;
}

// ---- the web ----------------------------------------------------------------------------------------------------
Finder::Results Finder::web(const QString &raw) const
{
    const QString first = raw.section(u' ', 0, 0).toLower(), rest = raw.section(u' ', 1).trimmed();
    const auto search = [](const QString &name, const QString &url, const QString &words) {
        return item(tr("Search %1 for “%2”").arg(name, words), tr("In your browser"), u"internet-web-browser"_s, tr("Web"), u"open"_s,
                    QString(url + QString::fromLatin1(QUrl::toPercentEncoding(words))));
    };
    if (!rest.isEmpty())
        for (const auto &s : sites)
            if (first == QStringView(s.word))
                return {search(QString::fromUtf16(s.name), QString::fromUtf16(s.url), rest)};
    static const QRegularExpression address(u"^(https?://\\S+|localhost(:\\d+)?(/\\S*)?|[\\w-]+(\\.[\\w-]+)*\\.[a-z]{2,}(:\\d+)?(/\\S*)?)$"_s, QRegularExpression::CaseInsensitiveOption);
    if (address.match(raw).hasMatch()) {
        const QString url = raw.startsWith(u"http"_s) ? raw : raw.startsWith(u"localhost"_s) ? u"http://"_s + raw : u"https://"_s + raw;
        return {item(tr("Open %1").arg(raw), tr("In your browser"), u"internet-web-browser"_s, tr("Web"), u"open"_s, url)};
    }
    return raw.size() < 2 ? Results() : Results{search(u"DuckDuckGo"_s, u"https://duckduckgo.com/?q="_s, raw)};
}

// ---- emoji, notes, snippets, projects ---------------------------------------------------------------------------
Finder::Results Finder::emoji(const QString &text) const
{
    if (m_emoji.isEmpty()) {
        QFile f(u":/bismuth/emoji.tsv"_s);
        if (f.open(QIODevice::ReadOnly)) {
            const auto lines = QString::fromUtf8(f.readAll()).split(u'\n', Qt::SkipEmptyParts);
            for (const auto &l : lines)
                m_emoji.append({l.section(u'\t', 0, 0), l.section(u'\t', 1, 1), l.section(u'\t', 2)});
        }
    }
    const QString w = text.trimmed().toLower().remove(u':');
    if (w.isEmpty())
        return {item(tr("Type a word after the colon, like :heart"), {}, u"face-smile"_s, tr("Emoji"), u"none"_s, {})};
    Results best, rest;
    for (const auto &[e, name, tags] : std::as_const(m_emoji)) {
        const bool inName = allStart(w, name);
        if (!inName && !allStart(w, tags))
            continue;
        const auto i = item(name, tr("Press Enter to copy"), u"emoji:"_s + e, tr("Emoji"), u"copy"_s, e);
        // A tag that is exactly the word beats a name that merely starts with it.
        (tags.split(u' ').contains(w) || name.split(u' ').contains(w) ? best : rest) << i;
        if (best.size() >= 24)
            break;
    }
    best << rest;
    return best.isEmpty() ? Results{item(tr("No emoji called that"), tr("Try a simpler word"), u"face-sad"_s, tr("Emoji"), u"none"_s, {})} : best.mid(0, 24);
}

Finder::Results Finder::notes(const QString &text) const
{
    Results r;
    if (!text.isEmpty())
        r << item(tr("Add a note: %1").arg(text), QString(notesFile()).replace(QDir::homePath(), u"~"_s), u"document-edit"_s, tr("Note"), u"note"_s, text);
    QFile f(notesFile());
    if (f.open(QIODevice::ReadOnly)) {
        const auto lines = QString::fromUtf8(f.readAll()).split(u'\n', Qt::SkipEmptyParts);
        for (auto i = lines.size(); i-- > 0 && r.size() < 7;)
            if (lines[i].startsWith(u"- "_s) && (text.isEmpty() || lines[i].contains(text, Qt::CaseInsensitive)))
                r << item(lines[i].mid(2), tr("Press Enter to copy"), u"view-list-text"_s, tr("Note"), u"copy"_s, lines[i].mid(2));
        r << item(tr("Open my notes"), {}, u"document-open"_s, tr("Note"), u"open"_s, notesFile());
    }
    return r.isEmpty() ? Results{item(tr("Type a note after the word note"), tr("Like: note call mum"), u"document-edit"_s, tr("Note"), u"none"_s, {})} : r;
}

Finder::Results Finder::snippets(const QString &word) const
{
    // One file per snippet: the name is what you search for, the contents are what you get.
    const QDir d(m_config->dir() + u"/snippets"_s);
    Results r;
    const auto files = d.entryInfoList(QDir::Files, QDir::Name);
    for (const auto &fi : files) {
        QFile f(fi.filePath());
        if (r.size() >= 12 || !f.open(QIODevice::ReadOnly))
            continue;
        const QString text = QString::fromUtf8(f.read(20000));
        if (word.isEmpty() || fi.completeBaseName().contains(word, Qt::CaseInsensitive) || text.contains(word, Qt::CaseInsensitive))
            r << item(fi.completeBaseName(), text.trimmed().section(u'\n', 0, 0).left(80), u"edit-paste"_s, tr("Snippet"), u"copy"_s, text);
    }
    return r.isEmpty() ? Results{item(tr("No snippets found"), tr("Each text file in %1 is one").arg(QString(d.path()).replace(QDir::homePath(), u"~"_s)), u"edit-paste"_s, tr("Snippet"), u"none"_s, {})} : r;
}

Finder::Results Finder::projectItems(const QString &word) const
{
    Results r;
    const auto all = m_projects->list();
    for (const auto &v : all) {
        const auto p = v.toMap();
        const QString name = p[u"name"_s].toString();
        if (r.size() < 8 && (word.isEmpty() || score(name, {}, word.toLower())))
            r << item(name, p[u"open"_s].toBool() ? tr("Open now") : tr("Opens its workspace the way you left it"), u"folder-development"_s, tr("Project"), u"project"_s, p[u"id"_s]);
    }
    return r;
}

Finder::Results Finder::templates(const QString &text) const
{
    static const QList<std::tuple<QString, QString, QString>> kinds = {
        {u"empty"_s, tr("Empty"), u"blank plain"_s}, {u"python"_s, u"Python"_s, u"py"_s}, {u"web"_s, tr("Web page"), u"html css site"_s},
        {u"node"_s, u"Node.js"_s, u"js javascript npm"_s}, {u"rust"_s, u"Rust"_s, u"rs cargo"_s}, {u"go"_s, u"Go"_s, u"golang"_s}, {u"cpp"_s, u"C++"_s, u"c++"_s},
    };
    const QString want = text.section(u' ', 0, 0).toLower(), name = text.section(u' ', 1).trimmed();
    static const QRegularExpression good(u"^[A-Za-z0-9][A-Za-z0-9._-]*$"_s);
    Results r;
    for (const auto &[id, title, words] : kinds) {
        if (!allStart(want.isEmpty() ? id : want, id + u' ' + title + u' ' + words))
            continue;
        if (name.isEmpty())
            r << item(tr("New %1 project").arg(title), tr("Type a name after it: new %1 my-app").arg(id), u"folder-new"_s, tr("Project"), u"none"_s, {});
        else if (good.match(name).hasMatch())
            r << item(tr("New %1 project: %2").arg(title, name), tr("With Git and its own workspace"), u"folder-new"_s, tr("Project"), u"newproject"_s, QStringList{id, name});
        else
            return {item(tr("Use letters, numbers and - _ . in the name"), tr("No spaces"), u"folder-new"_s, tr("Project"), u"none"_s, {})};
    }
    return r;
}

// ---- things that take a moment ----------------------------------------------------------------------------------
void Finder::clipboard(const QString &word)
{
    const auto call = QDBusMessage::createMethodCall(u"org.kde.klipper"_s, u"/klipper"_s, u"org.kde.klipper.klipper"_s, u"getClipboardHistoryMenu"_s);
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 2000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, word, serial = m_serial] {
        w->deleteLater();
        const QDBusPendingReply<QStringList> reply = *w;
        Results r;
        for (const QString &text : reply.value())
            if (r.size() < 20 && !text.trimmed().isEmpty() && text.contains(word, Qt::CaseInsensitive))
                r << item(text.simplified().left(120), tr("Press Enter to copy again"), u"edit-paste"_s, tr("Clipboard"), u"copy"_s, text);
        if (r.isEmpty())
            r << item(reply.isError() ? tr("Clipboard history isn't running") : tr("Nothing found in the clipboard history"), {}, u"edit-paste"_s, tr("Clipboard"), u"none"_s, {});
        later(Top, r, serial);
    });
}

void Finder::windows(const QString &q)
{
    // KWin finds its own windows; the reply is a(sssida{sv}).
    auto call = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/WindowsRunner"_s, u"org.kde.krunner1"_s, u"Match"_s);
    call << q;
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 1000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, serial = m_serial] {
        w->deleteLater();
        const auto args = w->reply().arguments();
        if (w->isError() || args.isEmpty())
            return;
        const auto a = args.first().value<QDBusArgument>();
        Results r;
        a.beginArray();
        while (!a.atEnd()) {
            QString id, text, icon;
            int type;
            double relevance;
            QVariantMap props;
            a.beginStructure();
            a >> id >> text >> icon >> type >> relevance >> props;
            a.endStructure();
            if (id.contains(u'{') && r.size() < 3)   // a window, not a workspace
                r << item(text, props[u"subtext"_s].toString(), icon, tr("Window"), u"window"_s, id);
        }
        a.endArray();
        later(Windows, r, serial);
    });
}

void Finder::keybinds(const QString &raw, bool full)
{
    static const QRegularExpression filler(u"\\b(a|an|the|to|for|of|my|i|do|you|can|how|what|is|with|and|show|find|press|key ?binds?|key ?bindings?|short ?cuts?|hot ?keys?|keys?)\\b"_s);
    const QString words = raw.toLower().remove(filler).remove(u'?').simplified();
    const int serial = m_serial;
    auto call = QDBusMessage::createMethodCall(u"org.kde.kglobalaccel"_s, u"/kglobalaccel"_s, u"org.kde.KGlobalAccel"_s, u"allComponents"_s);
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 1000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, words, serial, full] {
        w->deleteLater();
        const QDBusPendingReply<QList<QDBusObjectPath>> paths = *w;
        auto found = std::make_shared<Results>();
        auto left = std::make_shared<int>(paths.value().size());
        for (const auto &path : paths.value()) {
            const auto c = QDBusMessage::createMethodCall(u"org.kde.kglobalaccel"_s, path.path(), u"org.kde.kglobalaccel.Component"_s, u"allShortcutInfos"_s);
            auto *w2 = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(c, 1000), this);
            connect(w2, &QDBusPendingCallWatcher::finished, this, [this, w2, words, serial, full, found, left, path = path.path()] {
                w2->deleteLater();
                const QDBusPendingReply<QList<KGlobalShortcutInfo>> infos = *w2;
                for (const auto &i : infos.value()) {
                    QStringList keys;
                    const auto seqs = i.keys();
                    for (const auto &k : seqs)
                        if (!k.isEmpty())
                            keys << k.toString(QKeySequence::NativeText);
                    if (keys.isEmpty() || !(words.isEmpty() ? full : allStart(words, i.friendlyName() + u' ' + i.componentFriendlyName())))
                        continue;
                    *found << item(i.friendlyName(), i.componentFriendlyName(), u"preferences-desktop-keyboard-shortcut"_s, keys.first(), u"shortcut"_s, QStringList{path, i.uniqueName()});
                }
                if (--*left == 0)
                    later(Keys, found->mid(0, full ? 24 : 3), serial);
            });
        }
    });
}

void Finder::files(const QString &q)
{
    QThreadPool::globalInstance()->start([self = QPointer<Finder>(this), live = m_live, q, serial = m_serial] {
        static const QStringList skip = {u"node_modules"_s, u"__pycache__"_s, u"target"_s, u"build"_s, u"dist"_s, u"venv"_s};
        Results r;
        int looked = 0;
        QStringList dirs{QDir::homePath()};   // breadth first: files near the top are the ones people mean
        for (int depth = 0; depth < 7 && !dirs.isEmpty() && r.size() < 8; ++depth) {
            QStringList next;
            for (const auto &dir : std::as_const(dirs)) {
                QDirIterator it(dir, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::NoSymLinks);
                while (it.hasNext() && r.size() < 8) {
                    it.next();
                    if (++looked > 200000 || *live != serial)
                        break;
                    const bool isDir = it.fileInfo().isDir();
                    if (isDir && !skip.contains(it.fileName()))
                        next << it.filePath();
                    if (it.fileName().contains(q, Qt::CaseInsensitive))
                        r << item(it.fileName(), QString(dir).replace(QDir::homePath(), u"~"_s), isDir ? u"folder"_s : u"text-x-generic"_s, isDir ? tr("Folder") : tr("File"), u"open"_s, it.filePath());
                }
            }
            dirs = next;
        }
        QMetaObject::invokeMethod(qApp, [self, r, serial] {
            if (self)
                self->later(FilesSlot, r, serial);
        }, Qt::QueuedConnection);
    });
}

// ---- doing it ---------------------------------------------------------------------------------------------------
QString Finder::activate(const QVariantMap &r)
{
    const QString kind = r[u"kind"_s].toString();
    const QVariant v = r[u"value"_s];
    if (kind == u"app") {
        remember(v.toString());
        Launcher::app(v.toString());
    } else if (kind == u"copy") {
        Launcher::copy(v.toString());
        return tr("Copied");
    } else if (kind == u"open") {
        Launcher::open(v.toString());
    } else if (kind == u"terminal") {
        Launcher::terminal(v.toString());
    } else if (kind == u"run") {
        Launcher::run(v.toStringList());
    } else if (kind == u"setting") {
        Launcher::settings(v.toString());
    } else if (kind == u"kcm") {
        Launcher::kdeSettings(v.toString());
    } else if (kind == u"project") {
        m_projects->open(v.toString());
    } else if (kind == u"newproject") {
        m_projects->create(v.toStringList().value(1), v.toStringList().value(0));
    } else if (kind == u"clone") {
        m_projects->clone(v.toString());
    } else if (kind == u"shell") {
        Q_EMIT shellAction(v.toString());
    } else if (kind == u"note") {
        QFile f(notesFile());
        QDir().mkpath(QFileInfo(f).path());
        if (!f.open(QIODevice::Append))
            return tr("Could not save the note");
        f.write("- " + v.toString().toUtf8() + '\n');
        f.close();
        Q_EMIT noted();
        return tr("Noted");
    } else if (kind == u"window") {
        auto call = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/WindowsRunner"_s, u"org.kde.krunner1"_s, u"Run"_s);
        call << v.toString() << QString();
        QDBusConnection::sessionBus().asyncCall(call);
    } else if (kind == u"shortcut") {
        auto call = QDBusMessage::createMethodCall(u"org.kde.kglobalaccel"_s, v.toStringList().value(0), u"org.kde.kglobalaccel.Component"_s, u"invokeShortcut"_s);
        call << v.toStringList().value(1);
        // Once Spotlight has closed, so that it is about the window you were in.
        QTimer::singleShot(350, this, [call] { QDBusConnection::sessionBus().asyncCall(call); });
    }
    return {};
}
