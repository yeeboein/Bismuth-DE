// SPDX-License-Identifier: GPL-3.0-or-later
#include "config.h"
#include "kdestore.h"
#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJSValue>
#include <QProcess>
#include <QCryptographicHash>
#include <QLockFile>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <cmath>

using namespace Qt::StringLiterals;

static QJsonDocument readJson(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()) : QJsonDocument();
}

static void writeJson(const QString &path, const QJsonDocument &doc)
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(doc.toJson()) < 0 || !f.commit())
        qWarning("Bismuth could not save %s", qPrintable(path));
}

Config::Config(const QString &dir, QObject *parent, bool kde)
    : QQmlPropertyMap(this, parent)
    , m_dir(dir.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/bismuth"_s : dir)
    , m_kde(kde)
{
    QDir().mkpath(m_dir);
    readSchema();

    // The shell and the settings app are separate programs: each notices what the other writes.
    m_reload.setSingleShot(true);
    m_reload.setInterval(30);
    connect(&m_reload, &QTimer::timeout, this, &Config::reload);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_reload, qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_reload, qOverload<>(&QTimer::start));
    m_watcher.addPath(m_dir);
    reload();
}

void Config::readSchema()
{
    m_distro = Distro::load(m_dir);
    const auto builtIn = readJson(u":/bismuth/schema.json"_s).array();
    Q_ASSERT(!builtIn.isEmpty());
    const auto add = [this](QJsonObject e) {
        const QString key = e[u"key"].toString();
        if (m_entries.contains(key)) {
            qWarning("There are two settings called %s; keeping the first", qPrintable(key));
            return;
        }
        if (KdeStore::has(e) && !m_kde)
            return;
        if (m_distro.hidden.contains(key) || m_distro.hiddenPages.contains(e[u"page"].toString()))
            e[u"hidden"_s] = true;
        m_entries.insert(key, e);
        m_schema.append(e);
    };
    for (const auto &v : builtIn)
        add(v.toObject());
    for (const auto &v : std::as_const(m_distro.settings))
        add(v.toObject());
    // The system's defaults take the place of Bismuth's, so "back to the default" means the system's.
    for (int i = 0; i < m_schema.size(); ++i) {
        QJsonObject e = m_schema[i].toObject();
        const QString key = e[u"key"].toString();
        if (!m_distro.defaults.contains(key))
            continue;
        if (KdeStore::has(e)) {
            qWarning("The default for %s belongs in %s in /etc/xdg", qPrintable(key), qPrintable(KdeStore::path(e).section(u'/', -1)));
            continue;
        }
        const QVariant v = clean(key, m_distro.defaults.value(key).toVariant());
        if (!v.isValid()) {
            qWarning("The system's default for %s makes no sense; ignoring it", qPrintable(key));
            continue;
        }
        e[u"default"_s] = QJsonValue::fromVariant(v);
        m_schema[i] = e;
        m_entries[key] = e;
    }
}

QVariantMap Config::distro() const
{
    return {{u"about"_s, m_distro.about.toVariantMap()}, {u"looks"_s, m_distro.looks.toVariantList()}, {u"pages"_s, m_distro.pages.toVariantList()},
            {u"hiddenPages"_s, QStringList(m_distro.hiddenPages.begin(), m_distro.hiddenPages.end())}, {u"settingsApp"_s, m_distro.settingsApp}};
}

bool Config::isChanged(const QString &key) const
{
    return KdeStore::has(m_entries.value(key)) ? QJsonValue::fromVariant(value(key)) != m_entries.value(key).value(u"default") : m_user.contains(key);
}

// Programs save by putting a new file in the place of the old one, which ends the watch on it. So: again, every time.
void Config::watch()
{
    QStringList want{file()};
    if (m_kde)
        for (const auto &e : std::as_const(m_entries))
            if (KdeStore::has(e) && !want.contains(KdeStore::path(e)))
                want << KdeStore::path(e);
    const auto have = m_watcher.files();
    for (const auto &f : std::as_const(want))
        if (!have.contains(f) && QFile::exists(f))
            m_watcher.addPath(f);
}

void Config::reload()
{
    watch();
    const auto doc = readJson(file());
    if (!doc.isObject() && QFileInfo(file()).size() > 0) {
        qWarning("%s is not valid JSON; keeping the settings from before", qPrintable(file()));
        if (count() > 0)
            return;
    }
    apply(doc.object(), m_kde);
    loadHistory();
    if (m_kde)
        Q_EMIT kdeChanged();
}

QVariant Config::defaultOf(const QString &key) const
{
    return m_entries.value(key).value(u"default").toVariant();
}

QVariant Config::clean(const QString &key, const QVariant &input) const
{
    const auto it = m_entries.constFind(key);
    if (it == m_entries.constEnd())
        return {};
    const QString type = it->value(u"type").toString();
    QVariant value = input;
    if (value.canConvert<QJSValue>() && value.metaType() == QMetaType::fromType<QJSValue>())
        value = value.value<QJSValue>().toVariant();

    if (type == u"bool") {
        const QString s = value.toString().toLower();
        if (s == u"true" || s == u"on" || s == u"yes" || s == u"1")
            return true;
        if (s == u"false" || s == u"off" || s == u"no" || s == u"0")
            return false;
        return {};
    }
    if (type == u"int") {
        bool ok = false;
        const double d = value.toDouble(&ok);
        if (!ok || !std::isfinite(d))
            return {};
        return int(std::lround(std::clamp(d, it->value(u"min").toDouble(), it->value(u"max").toDouble())));
    }
    if (type == u"color") {
        if (it->value(u"optional").toBool() && value.toString().isEmpty())
            return QString();   // follow the look
        const QColor c = value.metaType() == QMetaType::fromType<QColor>() ? value.value<QColor>() : QColor::fromString(value.toString());
        return c.isValid() ? QVariant(c.name()) : QVariant();
    }
    if (type == u"choice")
        return it->value(u"options").toArray().contains(value.toString()) ? QVariant(value.toString()) : QVariant();
    if (type == u"list") {
        if (value.metaType() == QMetaType::fromType<QString>()) {
            QStringList l = value.toString().split(u',', Qt::SkipEmptyParts);
            for (auto &s : l)
                s = s.trimmed();
            return l;
        }
        return value.canConvert<QStringList>() ? QVariant(value.toStringList()) : QVariant();
    }
    if (type == u"json") {
        if (value.metaType() == QMetaType::fromType<QString>())
            value = QJsonDocument::fromJson(value.toString().toUtf8()).toVariant();
        return QJsonValue::fromVariant(value).isArray() ? value : QVariant();
    }
    return value.toString();
}

void Config::apply(const QJsonObject &user, bool kdeToo)
{
    m_user = {};
    QStringList changedKeys;
    KdeStore store;
    for (const auto &[key, entry] : m_entries.asKeyValueRange()) {
        QVariant v;
        if (KdeStore::has(entry)) {
            if (!kdeToo)
                continue;
            if (!m_distro.locked.contains(key))
                v = store.read(entry);
            if (v.isValid())
                v = clean(key, v);
        } else if (m_distro.locked.contains(key)) {
            // the system decides
        } else if (user.contains(key)) {
            v = clean(key, user.value(key).toVariant());
            if (v.isValid())
                m_user.insert(key, user.value(key));
            else
                qWarning("Ignoring a bad value for %s", qPrintable(key));
        }
        if (!v.isValid())
            v = clean(key, entry.value(u"default").toVariant());
        if (!contains(key) || QJsonValue::fromVariant(value(key)) != QJsonValue::fromVariant(v)) {
            insert(key, v);
            changedKeys << key;
        }
    }
    if (!changedKeys.isEmpty())
        Q_EMIT changed(changedKeys);
}

void Config::write(const QJsonObject &values)
{
    QJsonObject user = m_user;
    QList<QJsonObject> kde, distro;
    for (auto it = values.begin(); it != values.end(); ++it) {
        const QJsonObject e = m_entries.value(it.key());
        if (e.contains(u"onChange"))
            distro << e;
        if (KdeStore::has(e)) {
            KdeStore::write(e, it.value());
            kde << e;
        } else if (it.value().isNull() || it.value() == m_entries.value(it.key()).value(u"default"))
            user.remove(it.key());
        else
            user.insert(it.key(), it.value());
    }
    apply(user, !kde.isEmpty());
    save();
    if (!kde.isEmpty()) {
        QVariantMap now;
        for (const auto &e : std::as_const(kde))
            now.insert(e[u"key"].toString(), value(e[u"key"].toString()));
        KdeStore::tell(kde, now);
        watch();
    }
    // A distribution's setting can run a command: ["tool", "%v"], or a line for the shell, where the value is $1.
    for (const auto &e : std::as_const(distro)) {
        const QVariant v = value(e[u"key"].toString());
        const QString text = v.metaType() == QMetaType::fromType<QStringList>() ? v.toStringList().join(u',') : v.toString();
        QStringList run = e[u"onChange"].isArray() ? e[u"onChange"].toVariant().toStringList() : QStringList{u"sh"_s, u"-c"_s, e[u"onChange"].toString(), u"sh"_s, text};
        if (e[u"onChange"].isArray())
            run.replaceInStrings(u"%v"_s, text);
        if (!run.isEmpty() && !QProcess::startDetached(run.first(), run.mid(1)))
            qWarning("Could not run %s for %s", qPrintable(run.first()), qPrintable(e[u"key"].toString()));
    }
}

void Config::save()
{
    writeJson(file(), QJsonDocument(m_user));
}

// The shell, the settings app and bismuth-ctl all change the same file. Each takes its turn, and starts from what the last one
// left: the note that a file changed can come too late, and would then bring back old values.
Config::Turn::Turn(Config *c)
    : m_c(c)
{
    if (c->m_turns++)
        return;
    QDir().mkpath(c->m_dir);
    // Not in the settings folder itself, because that one is watched.
    const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    c->m_lock = std::make_unique<QLockFile>((runtime.isEmpty() ? QDir::tempPath() : runtime) + u"/bismuth-settings-%1.lock"_s.arg(QString::fromLatin1(QCryptographicHash::hash(c->m_dir.toUtf8(), QCryptographicHash::Sha1).toHex().first(12))));
    c->m_lock->setStaleLockTime(5000);
    c->m_lock->tryLock(1000);   // still go on without it: a change that waits for ever is worse
    const auto doc = readJson(c->file());
    if (doc.isObject() && doc.object() != c->m_user)
        c->apply(doc.object(), c->m_kde);
    c->loadHistory();
}

Config::Turn::~Turn()
{
    if (!--m_c->m_turns)
        m_c->m_lock.reset();
}

bool Config::set(const QString &key, const QVariant &value)
{
    return setMany({{key, value}}, m_entries.value(key).value(u"label").toString());
}

bool Config::setMany(const QVariantMap &values, const QString &label)
{
    const Turn turn(this);
    QJsonObject before, after;
    for (const auto &[key, raw] : values.asKeyValueRange()) {
        const QVariant v = clean(key, raw);
        if (!v.isValid() || (isLocked(key) && values.size() == 1))
            return false;
        if (isLocked(key))
            continue;   // part of a whole look: use the rest of it
        const auto now = QJsonValue::fromVariant(value(key));
        const auto next = QJsonValue::fromVariant(v);
        if (now == next)
            continue;
        const QJsonObject e = m_entries.value(key);
        before.insert(key, KdeStore::has(e) ? (KdeStore().chosen(e) ? now : QJsonValue()) : m_user.contains(key) ? m_user.value(key) : QJsonValue());
        after.insert(key, next);
    }
    if (after.isEmpty())
        return true;

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    // Dragging a slider makes many changes; they undo as one.
    QJsonObject last = m_history.isEmpty() ? QJsonObject() : m_history.last().toObject();
    if (!last.isEmpty() && last[u"after"].toObject().keys() == after.keys() && now - last[u"time"].toInteger() < 1500) {
        last[u"after"] = after;
        last[u"time"] = now;
        m_history.replace(m_history.size() - 1, last);
    } else {
        m_history.append(QJsonObject{{u"id"_s, last[u"id"].toInt() + 1}, {u"time"_s, now}, {u"label"_s, label}, {u"before"_s, before}, {u"after"_s, after}});
        while (m_history.size() > 200)
            m_history.removeFirst();
    }
    m_redo = {};
    write(after);
    saveHistory();
    return true;
}

void Config::reset(const QString &key)
{
    const Turn turn(this);
    if (isChanged(key))
        set(key, defaultOf(key));
}

QVariantList Config::history() const
{
    QVariantList out;
    for (auto i = m_history.size(); i-- > 0;)
        out << m_history.at(i).toVariant();
    return out;
}

bool Config::undo(int id)
{
    const Turn turn(this);
    for (auto i = m_history.size(); i-- > 0;) {
        const QJsonObject h = m_history.at(i).toObject();
        if (id != -1 && h[u"id"].toInt() != id)
            continue;
        m_history.removeAt(i);
        m_redo.append(h);
        write(h[u"before"].toObject());
        saveHistory();
        return true;
    }
    return false;
}

bool Config::redo()
{
    const Turn turn(this);
    if (m_redo.isEmpty())
        return false;
    const QJsonObject h = m_redo.last().toObject();
    m_redo.removeLast();
    m_history.append(h);
    write(h[u"after"].toObject());
    saveHistory();
    return true;
}

void Config::loadHistory()
{
    const auto o = readJson(m_dir + u"/history.json"_s).object();
    if (m_history == o[u"done"].toArray() && m_redo == o[u"undone"].toArray())
        return;
    m_history = o[u"done"].toArray();
    m_redo = o[u"undone"].toArray();
    Q_EMIT historyChanged();
}

void Config::saveHistory()
{
    writeJson(m_dir + u"/history.json"_s, QJsonDocument(QJsonObject{{u"done"_s, m_history}, {u"undone"_s, m_redo}}));
    Q_EMIT historyChanged();
}

QVariantList Config::search(const QString &text) const
{
    const QStringList words = text.toLower().split(u' ', Qt::SkipEmptyParts);
    if (words.isEmpty())
        return {};
    QList<std::pair<int, QVariant>> hits;
    for (const auto &v : m_schema) {
        const QJsonObject e = v.toObject();
        if (e[u"hidden"].toBool())
            continue;
        const QString label = e[u"label"].toString().toLower();
        const QString rest = u' ' + (e[u"page"].toString() + u' ' + e[u"group"].toString() + u' ' + e[u"keywords"].toString() + u' ' + e[u"help"].toString()).toLower();
        int score = 0;
        for (const QString &w : words) {
            const int s = label.startsWith(w) ? 10 : label.contains(u' ' + w) ? 7 : rest.contains(u' ' + w) ? 3 : label.contains(w) ? 1 : 0;
            if (!s) {
                score = 0;
                break;
            }
            score += s;
        }
        if (score)
            hits.append({score, e.toVariantMap()});
    }
    std::stable_sort(hits.begin(), hits.end(), [](auto &a, auto &b) { return a.first > b.first; });
    QVariantList out;
    for (const auto &h : hits)
        out << h.second;
    return out;
}

// QML may write "Config.dockSize = 50"; that goes through the same checks and history.
QVariant Config::updateValue(const QString &key, const QVariant &input)
{
    set(key, input);
    return value(key);
}
