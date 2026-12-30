// SPDX-License-Identifier: GPL-3.0-or-later
#include "distro.h"
#include <KShell>
#include <QDir>
#include <QFile>
#include <QJsonDocument>

using namespace Qt::StringLiterals;

QStringList Distro::folders(const QString &userDir)
{
    const QString own = userDir + u"/distro.d"_s;
    if (qEnvironmentVariableIsSet("BISMUTH_DISTRO_DIRS"))   // for trying things out, and for the tests
        return qEnvironmentVariable("BISMUTH_DISTRO_DIRS").split(u':', Qt::SkipEmptyParts) + QStringList{own};
    return {QStringLiteral(BISMUTH_DATADIR "/distro.d"), u"/etc/bismuth/distro.d"_s, own};
}

static QStringList command(const QJsonValue &v)
{
    return v.isArray() ? v.toVariant().toStringList() : KShell::splitArgs(v.toString());
}

// Fills in what may be left out, so the rest of Bismuth needn't care where a setting came from.
static QJsonObject entry(QJsonObject e, const QString &page, const QString &file)
{
    static const QSet<QString> types{u"bool"_s, u"int"_s, u"color"_s, u"choice"_s, u"font"_s, u"icons"_s, u"cursors"_s, u"file"_s, u"folder"_s, u"text"_s, u"list"_s};
    const QString type = e[u"type"].toString();
    if (e[u"key"].toString().isEmpty() || !types.contains(type)) {
        qWarning("%s: a setting on the page %s needs a key and a known type", qPrintable(file), qPrintable(page));
        return {};
    }
    e[u"page"_s] = page;
    for (const auto &k : {u"group"_s, u"help"_s, u"keywords"_s})
        if (!e.contains(k))
            e[k] = QString();
    if (!e.contains(u"label"))
        e[u"label"_s] = e[u"key"];
    if (type == u"choice" && e[u"optionLabels"].toArray().size() != e[u"options"].toArray().size())
        e[u"optionLabels"_s] = e[u"options"];
    if (type == u"int") {
        if (!e.contains(u"min")) e[u"min"_s] = 0;
        if (!e.contains(u"max")) e[u"max"_s] = 100;
        if (!e.contains(u"step")) e[u"step"_s] = 1;
    }
    if (type == u"color" && e[u"default"].toString().isEmpty())
        e[u"optional"_s] = true;
    if (!e.contains(u"default"))
        e[u"default"_s] = type == u"bool" ? QJsonValue(false) : type == u"int" ? e[u"min"] : type == u"list" ? QJsonValue(QJsonArray()) : type == u"choice" ? e[u"options"].toArray().first() : QJsonValue(QString());
    e[u"distro"_s] = true;
    return e;
}

Distro Distro::load(const QString &userDir)
{
    Distro d;
    const auto dirs = folders(userDir);
    for (const QString &dir : dirs) {
        const auto files = QDir(dir).entryInfoList({u"*.json"_s}, QDir::Files, QDir::Name);
        for (const auto &info : files) {
            QFile f(info.filePath());
            QJsonParseError err;
            const auto doc = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll(), &err) : QJsonDocument();
            if (!doc.isObject()) {
                qWarning("%s: %s", qPrintable(info.filePath()), qPrintable(err.errorString()));
                continue;
            }
            const QJsonObject o = doc.object();
            // Paths in a file may be relative to it.
            const auto here = [&](const QString &p) { return p.isEmpty() || p.startsWith(u'/') || !QFile::exists(info.dir().filePath(p)) ? p : info.dir().filePath(p); };
            const auto about = o[u"about"].toObject();
            for (auto it = about.begin(); it != about.end(); ++it)
                d.about[it.key()] = it.key() == u"logo" ? QJsonValue(here(it.value().toString())) : it.value();
            if (o.contains(u"settingsApp"))
                d.settingsApp = command(o[u"settingsApp"]);
            const auto defaults = o[u"defaults"].toObject();
            for (auto it = defaults.begin(); it != defaults.end(); ++it)
                d.defaults[it.key()] = it.value();
            for (const auto &v : o[u"locked"].toArray())
                d.locked << v.toString();
            for (const auto &v : o[u"hidden"].toArray())
                d.hidden << v.toString();
            for (const auto &v : o[u"hiddenPages"].toArray())
                d.hiddenPages << v.toString();
            for (const auto &v : o[u"looks"].toArray())
                d.looks << v;
            for (const auto &v : o[u"pages"].toArray()) {
                QJsonObject page = v.toObject();
                const QString name = page[u"name"].toString();
                if (name.isEmpty()) {
                    qWarning("%s: a page needs a name", qPrintable(info.filePath()));
                    continue;
                }
                for (const auto &s : page[u"settings"].toArray())
                    if (const auto e = entry(s.toObject(), name, info.filePath()); !e.isEmpty())
                        d.settings << e;
                page.remove(u"settings"_s);
                if (page.contains(u"qml"))
                    page[u"qml"_s] = here(page[u"qml"].toString());
                QJsonArray actions;
                for (const auto &a : page[u"actions"].toArray()) {
                    QJsonObject act = a.toObject();
                    act[u"command"_s] = QJsonArray::fromStringList(command(act[u"command"]));
                    actions << act;
                }
                page[u"actions"_s] = actions;
                d.pages << page;
            }
        }
    }
    return d;
}
