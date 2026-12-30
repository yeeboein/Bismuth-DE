// SPDX-License-Identifier: GPL-3.0-or-later
#include "config.h"
#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJSValue>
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

Config::Config(const QString &dir, QObject *parent)
    : QQmlPropertyMap(this, parent)
    , m_dir(dir.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/bismuth"_s : dir)
{
    QDir().mkpath(m_dir);
    m_schema = readJson(u":/bismuth/schema.json"_s).array();
    Q_ASSERT(!m_schema.isEmpty());
    for (const auto &v : std::as_const(m_schema))
        m_entries.insert(v[u"key"].toString(), v.toObject());

    // The shell and the settings app are separate programs: each notices what the other writes.
    m_reload.setSingleShot(true);
    m_reload.setInterval(30);
    connect(&m_reload, &QTimer::timeout, this, &Config::reload);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_reload, qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_reload, qOverload<>(&QTimer::start));
    m_watcher.addPath(m_dir);
    reload();
}

void Config::reload()
{
    if (QFile::exists(file()) && !m_watcher.files().contains(file()))
        m_watcher.addPath(file());
    const auto doc = readJson(file());
    if (!doc.isObject() && QFileInfo(file()).size() > 0) {
        qWarning("%s is not valid JSON; keeping the settings from before", qPrintable(file()));
        if (count() > 0)
            return;
    }
    apply(doc.object());
    loadHistory();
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

void Config::apply(const QJsonObject &user)
{
    m_user = {};
    QStringList changedKeys;
    for (const auto &[key, entry] : m_entries.asKeyValueRange()) {
        QVariant v;
        if (user.contains(key)) {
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
    for (auto it = values.begin(); it != values.end(); ++it) {
        if (it.value().isNull() || it.value() == m_entries.value(it.key()).value(u"default"))
            user.remove(it.key());
        else
            user.insert(it.key(), it.value());
    }
    apply(user);
    save();
}

void Config::save()
{
    writeJson(file(), QJsonDocument(m_user));
}

bool Config::set(const QString &key, const QVariant &value)
{
    return setMany({{key, value}}, m_entries.value(key).value(u"label").toString());
}

bool Config::setMany(const QVariantMap &values, const QString &label)
{
    QJsonObject before, after;
    for (const auto &[key, raw] : values.asKeyValueRange()) {
        const QVariant v = clean(key, raw);
        if (!v.isValid())
            return false;
        const auto now = QJsonValue::fromVariant(value(key));
        const auto next = QJsonValue::fromVariant(v);
        if (now == next)
            continue;
        before.insert(key, m_user.contains(key) ? m_user.value(key) : QJsonValue());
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
    if (m_user.contains(key))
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
