// SPDX-License-Identifier: GPL-3.0-or-later
#include "tray.h"
#include <QFile>
#include <QBuffer>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QImage>
#include <QtEndian>

using namespace Qt::StringLiterals;
static const QString watcher = u"org.kde.StatusNotifierWatcher"_s, itemInterface = u"org.kde.StatusNotifierItem"_s, menuInterface = u"com.canonical.dbusmenu"_s;

static std::pair<QString, QString> split(const QString &id)
{
    const auto i = id.indexOf(u'/');
    return i < 0 ? std::pair(id, u"/StatusNotifierItem"_s) : std::pair(id.left(i), id.mid(i));
}

Tray::Tray(QObject *parent)
    : QObject(parent)
{
    auto bus = QDBusConnection::sessionBus();
    const QString host = u"org.kde.StatusNotifierHost-bismuth-%1"_s.arg(getpid());
    bus.registerService(host);
    bus.connect(watcher, u"/StatusNotifierWatcher"_s, watcher, u"StatusNotifierItemRegistered"_s, this, SLOT(added(QString)));
    bus.connect(watcher, u"/StatusNotifierWatcher"_s, watcher, u"StatusNotifierItemUnregistered"_s, this, SLOT(removed(QString)));
    for (const auto &s : {u"NewIcon"_s, u"NewTitle"_s, u"NewStatus"_s, u"NewAttentionIcon"_s})
        bus.connect({}, {}, itemInterface, s, this, SLOT(refreshSender()));
    auto reg = QDBusMessage::createMethodCall(watcher, u"/StatusNotifierWatcher"_s, watcher, u"RegisterStatusNotifierHost"_s);
    reg << host;
    bus.asyncCall(reg);
    auto get = QDBusMessage::createMethodCall(watcher, u"/StatusNotifierWatcher"_s, u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
    get << watcher << u"RegisteredStatusNotifierItems"_s;
    auto *w = new QDBusPendingCallWatcher(bus.asyncCall(get), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        w->deleteLater();
        const QDBusPendingReply<QDBusVariant> r = *w;
        const auto all = r.value().variant().toStringList();
        for (const auto &s : all)
            fetch(s);
    });
}

void Tray::added(const QString &service) { fetch(service); }

void Tray::removed(const QString &service)
{
    if (m_items.remove(service))
        Q_EMIT changed();
}

void Tray::refreshSender()
{
    const QString who = message().service();
    const auto ids = m_items.keys();
    for (const auto &id : ids) {
        const QString name = split(id).first;
        if (name == who || QDBusConnection::sessionBus().interface()->serviceOwner(name) == who)
            fetch(id);
    }
}

// The biggest of the pictures, as a data: address QML can show.
static QString picture(const QVariant &v)
{
    if (!v.canConvert<QDBusArgument>())
        return {};
    const auto a = v.value<QDBusArgument>();
    if (a.currentSignature() != u"a(iiay)")
        return {};
    QImage best;
    a.beginArray();
    while (!a.atEnd()) {
        int w, h;
        QByteArray data;
        a.beginStructure();
        a >> w >> h >> data;
        a.endStructure();
        if (w <= 0 || h <= 0 || w > 1024 || h > 1024 || data.size() < qsizetype(w) * h * 4 || w < best.width())
            continue;
        QImage img(w, h, QImage::Format_ARGB32);
        for (int y = 0; y < h; ++y)
            qFromBigEndian<quint32>(data.constData() + qsizetype(y) * w * 4, w, img.scanLine(y));
        best = img;
    }
    a.endArray();
    if (best.isNull())
        return {};
    QByteArray png;
    QBuffer b(&png);
    best.save(&b, "PNG");
    return u"data:image/png;base64,"_s + QString::fromLatin1(png.toBase64());
}

void Tray::fetch(const QString &id)
{
    const auto [service, path] = split(id);
    auto call = QDBusMessage::createMethodCall(service, path, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
    call << itemInterface;
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 5000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, id] {
        w->deleteLater();
        const QDBusPendingReply<QVariantMap> r = *w;
        if (r.isError())
            return;
        const QVariantMap p = r.value();
        const bool attention = p[u"Status"_s] == u"NeedsAttention"_s;
        QString icon = attention ? p[u"AttentionIconName"_s].toString() : QString();
        if (icon.isEmpty())
            icon = p[u"IconName"_s].toString();
        const QString pic = icon.isEmpty() ? picture(p[u"IconPixmap"_s]) : QString();
        const QString themed = p[u"IconThemePath"_s].toString();
        if (!icon.isEmpty() && !themed.isEmpty() && QFile::exists(themed + u'/' + icon + u".png"_s))
            icon = u"file://"_s + themed + u'/' + icon + u".png"_s;
        QString title = p[u"Title"_s].toString();
        if (title.isEmpty())
            title = p[u"Id"_s].toString();
        m_items[id] = QVariantMap{{u"id"_s, id}, {u"title"_s, title}, {u"icon"_s, icon.isEmpty() ? pic : icon}, {u"status"_s, p[u"Status"_s]},
                                  {u"isMenu"_s, p[u"ItemIsMenu"_s]}, {u"menu"_s, qvariant_cast<QDBusObjectPath>(p[u"Menu"_s]).path()}};
        Q_EMIT changed();
    });
}

void Tray::activate(const QString &id, bool middle)
{
    if (!middle && m_items[id].toMap()[u"isMenu"_s].toBool())
        return openMenu(id);
    const auto [service, path] = split(id);
    auto call = QDBusMessage::createMethodCall(service, path, itemInterface, middle ? u"SecondaryActivate"_s : u"Activate"_s);
    call << 0 << 0;
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 3000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, id, middle] {
        w->deleteLater();
        if (w->isError() && !middle)   // some only have a menu
            openMenu(id);
    });
}

// com.canonical.dbusmenu: (id, properties, children), flattened with a depth.
static void flatten(const QDBusArgument &a, int depth, QVariantList &out)
{
    int id;
    QVariantMap p;
    a.beginStructure();
    a >> id >> p;
    if (id != 0 && p.value(u"visible"_s, true).toBool())
        out << QVariantMap{{u"id"_s, id}, {u"label"_s, p[u"label"_s].toString().remove(u'_')}, {u"icon"_s, p[u"icon-name"_s]}, {u"separator"_s, p[u"type"_s] == u"separator"_s},
                           {u"enabled"_s, p.value(u"enabled"_s, true)}, {u"checked"_s, p[u"toggle-state"_s].toInt() == 1}, {u"depth"_s, depth}, {u"parent"_s, p[u"children-display"_s] == u"submenu"_s}};
    a.beginArray();
    while (!a.atEnd()) {
        QDBusVariant v;
        a >> v;
        if (depth < 4)
            flatten(v.variant().value<QDBusArgument>(), id == 0 ? 0 : depth + 1, out);
    }
    a.endArray();
    a.endStructure();
}

void Tray::openMenu(const QString &id)
{
    const QString service = split(id).first, menu = m_items[id].toMap()[u"menu"_s].toString();
    if (menu.isEmpty())
        return;
    auto about = QDBusMessage::createMethodCall(service, menu, menuInterface, u"AboutToShow"_s);
    about << 0;
    QDBusConnection::sessionBus().asyncCall(about);
    auto call = QDBusMessage::createMethodCall(service, menu, menuInterface, u"GetLayout"_s);
    call << 0 << -1 << QStringList();
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 3000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, id] {
        w->deleteLater();
        const auto args = w->reply().arguments();
        if (w->isError() || args.size() < 2)
            return;
        QVariantList out;
        flatten(args[1].value<QDBusArgument>(), 0, out);
        Q_EMIT menuReady(id, out);
    });
}

void Tray::clickMenu(const QString &id, int entry)
{
    auto call = QDBusMessage::createMethodCall(split(id).first, m_items[id].toMap()[u"menu"_s].toString(), menuInterface, u"Event"_s);
    call << entry << u"clicked"_s << QVariant::fromValue(QDBusVariant(QString())) << uint(0);
    QDBusConnection::sessionBus().asyncCall(call);
}
