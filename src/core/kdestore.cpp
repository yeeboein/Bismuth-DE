// SPDX-License-Identifier: GPL-3.0-or-later
#include "kdestore.h"
#include <KConfigGroup>
#include <QColor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QJsonArray>
#include <QSet>
#include <QStandardPaths>
#include <cmath>

using namespace Qt::StringLiterals;

static QJsonObject store(const QJsonObject &entry) { return entry[u"store"].toObject(); }

static KConfigGroup group(KConfig &cfg, const QJsonObject &s)
{
    const auto names = s[u"group"].isString() ? QJsonArray{s[u"group"]} : s[u"group"].toArray();
    KConfigGroup g(&cfg, names.first().toString());
    for (int i = 1; i < names.size(); ++i)
        g = g.group(names.at(i).toString());
    return g;
}

QString KdeStore::path(const QJsonObject &entry)
{
    const QString file = store(entry)[u"file"].toString();
    return file.startsWith(u'/') ? file : QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u'/' + file;
}

QVariant KdeStore::read(const QJsonObject &entry)
{
    const QJsonObject s = store(entry);
    auto &cfg = m_files[s[u"file"].toString()];
    if (!cfg)
        cfg = std::make_shared<KConfig>(s[u"file"].toString(), KConfig::CascadeConfig);
    const KConfigGroup g = group(*cfg, s);
    const QString key = s[u"key"].toString();
    if (!g.hasKey(key))
        return {};
    if (entry[u"type"].toString() == u"list")
        return g.readEntry(key, QStringList());
    const QString text = g.readEntry(key, QString());
    if (const double scale = s[u"scale"].toDouble(); scale > 0) {
        bool ok = false;
        const double v = text.toDouble(&ok);
        return ok ? QVariant(int(std::lround(v / scale))) : QVariant();
    }
    if (entry[u"type"].toString() == u"color") {   // KConfig writes colours as 12,34,56
        const QColor c = g.readEntry(key, QColor());
        return c.isValid() ? QVariant(c.name()) : QVariant(QString());
    }
    return text;
}

bool KdeStore::chosen(const QJsonObject &entry) const
{
    KConfig own(path(entry), KConfig::SimpleConfig);
    return group(own, store(entry)).hasKey(store(entry)[u"key"].toString());
}

void KdeStore::write(const QJsonObject &entry, const QJsonValue &value)
{
    const QJsonObject s = store(entry);
    KConfig cfg(s[u"file"].toString(), KConfig::CascadeConfig);
    KConfigGroup g = group(cfg, s);
    const QString key = s[u"key"].toString();
    const auto how = KConfig::Persistent | KConfig::Notify;
    if (value.isNull())
        g.revertToDefault(key, how);
    else if (const double scale = s[u"scale"].toDouble(); scale > 0)
        scale < 1 ? g.writeEntry(key, value.toInt() * scale, how) : g.writeEntry(key, int(value.toInt() * scale), how);
    else if (entry[u"type"].toString() == u"color" && !value.toString().isEmpty())
        g.writeEntry(key, QColor(value.toString()), how);
    else if (value.isArray())
        g.writeEntry(key, value.toVariant().toStringList(), how);
    else
        g.writeEntry(key, value.toVariant(), how);
    cfg.sync();
}

static void call(const QString &service, const QString &path, const QString &interface, const QString &method, const QVariantList &args = {})
{
    auto m = QDBusMessage::createMethodCall(service, path, interface, method);
    m.setArguments(args);
    m.setAutoStartService(false);
    QDBusConnection::sessionBus().asyncCall(m);
}

static void notifyKde(int type, int arg)
{
    auto m = QDBusMessage::createSignal(u"/KGlobalSettings"_s, u"org.kde.KGlobalSettings"_s, u"notifyChange"_s);
    m << type << arg;
    QDBusConnection::sessionBus().send(m);
}

void KdeStore::tell(const QList<QJsonObject> &entries, const QVariantMap &values)
{
    QSet<QString> files;
    for (const auto &e : entries) {
        const QJsonObject s = store(e);
        const QString file = s[u"file"].toString(), first = s[u"group"].isString() ? s[u"group"].toString() : s[u"group"].toArray().first().toString();
        QString key = s[u"key"].toString();
        files << file;
        if (file == u"kwinrc" && first == u"Plugins" && key.endsWith(u"Enabled"))
            call(u"org.kde.KWin"_s, u"/Effects"_s, u"org.kde.kwin.Effects"_s, values.value(e[u"key"].toString()).toBool() ? u"loadEffect"_s : u"unloadEffect"_s, {key.chopped(7)});
        else if (file == u"kwinrc" && first.startsWith(u"Effect-"))
            call(u"org.kde.KWin"_s, u"/Effects"_s, u"org.kde.kwin.Effects"_s, u"reconfigureEffect"_s, {first.mid(7)});
    }
    if (files.contains(u"kwinrc"_s))
        call(u"org.kde.KWin"_s, u"/KWin"_s, u"org.kde.KWin"_s, u"reconfigure"_s);
    if (files.contains(u"kdeglobals"_s)) {
        notifyKde(2, 0);   // style
        notifyKde(3, 0);   // mouse
        notifyKde(6, 0);   // toolbars
    }
    if (files.contains(u"kcminputrc"_s))
        notifyKde(5, 0);   // pointer
    if (files.contains(u"powerdevilrc"_s)) {
        call(u"org.kde.Solid.PowerManagement"_s, u"/org/kde/Solid/PowerManagement"_s, u"org.kde.Solid.PowerManagement"_s, u"reparseConfiguration"_s);
        call(u"org.kde.Solid.PowerManagement"_s, u"/org/kde/Solid/PowerManagement"_s, u"org.kde.Solid.PowerManagement"_s, u"refreshStatus"_s);
    }
    if (files.contains(u"kscreenlockerrc"_s))
        call(u"org.freedesktop.ScreenSaver"_s, u"/ScreenSaver"_s, u"org.kde.screensaver"_s, u"configure"_s);
}
