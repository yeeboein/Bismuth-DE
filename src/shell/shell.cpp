// SPDX-License-Identifier: GPL-3.0-or-later
#include "shell.h"
#include "keys.h"
#include "bismuth.h"
#include "config.h"
#include <KConfig>
#include <KConfigGroup>
#include <KGlobalAccel>
#include <KWindowEffects>
#include <QAction>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCall>
#include <QGuiApplication>
#include <QPainterPath>
#include <QPolygon>
#include <QRegion>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

Shell::Shell(QObject *parent)
    : QObject(parent)
{
}

void Shell::setInput(QWindow *w, const QVariant &v)
{
    if (!w)
        return;
    if (v.isNull() || !v.isValid()) {
        w->setMask({});
        return;
    }
    QRegion region;
    const auto rects = v.toList();
    for (const auto &r : rects)
        region += r.toRectF().toAlignedRect();
    // An empty mask means "everything", so "nothing" is a pixel out of reach.
    w->setMask(region.isEmpty() ? QRegion(-10, -10, 1, 1) : region);
}

void Shell::setBlur(QWindow *w, const QRectF &area, qreal radius, bool on)
{
    if (!w || !w->handle())
        return;
    QPainterPath p;
    p.addRoundedRect(area.adjusted(1, 1, -1, -1), radius, radius);
    KWindowEffects::enableBlurBehind(w, on && !area.isEmpty(), QRegion(p.toFillPolygon().toPolygon()));
}

// ---- shortcuts ---------------------------------------------------------------------------------------------------
// Bismuth's dock and Plasma's panel want some of the same keys (Super, Super+1 to 9, Super+V), and KDE's shortcut service
// never gives a key to two. So whoever isn't on screen lends its keys: they are noted down, and handed back when the
// layout changes. Keys people chose themselves survive that.
void Shell::registerShortcuts(bool kde)
{
    struct S {
        QString id, name;
        QList<QKeySequence> keys;
        QString open, action;
        bool always;   // also next to Plasma's panel
    };
    const QKeySequence super(Qt::Key_Meta);
    QList<S> all = {
        {u"spotlight"_s, tr("Spotlight"), {super, QKeySequence(Qt::META | Qt::Key_Space)}, u"spotlight"_s, {}, true},
        {u"control"_s, tr("Control centre"), {QKeySequence(Qt::META | Qt::Key_A)}, u"control"_s, {}, false},
        {u"dock"_s, tr("Move to the dock"), {QKeySequence(Qt::META | Qt::Key_B)}, u"dock"_s, {}, false},
        {u"projects"_s, tr("Projects"), {QKeySequence(Qt::META | Qt::Key_O)}, u"projects"_s, {}, true},
        {u"project-save"_s, tr("Save this workspace as a project"), {QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_O)}, u"saveproject"_s, {}, true},
        {u"clipboard"_s, tr("Clipboard history"), {QKeySequence(Qt::META | Qt::Key_V)}, u"clipboard"_s, {}, false},
        {u"emoji"_s, tr("Emoji"), {QKeySequence(Qt::META | Qt::Key_Period)}, u"emoji"_s, {}, false},
        {u"settings"_s, tr("Bismuth Settings"), {QKeySequence(Qt::META | Qt::Key_I)}, u"settings"_s, {}, true},
        {u"focus"_s, tr("Focus mode"), {QKeySequence(Qt::META | Qt::Key_N)}, {}, u"focus toggle"_s, false},
        {u"layout"_s, tr("Change between the dock and KDE layouts"), {QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_K)}, {}, u"layout"_s, true},
    };
    for (int i = 1; i <= 9; ++i)
        all.append({u"dock-%1"_s.arg(i), tr("Open dock item %1").arg(i), {QKeySequence(Qt::META | Qt::Key(Qt::Key_0 + i))}, {}, u"dock %1"_s.arg(i), false});

    // Who gets the Super key by itself.
    const QString choice = Bismuth::config()->value(u"metaKey"_s).toString();
    const bool superIsOurs = !kde || choice == u"spotlight";
    const QString owner = superIsOurs ? u"spotlight"_s : u"launcher"_s;
    Keys ours(u"bismuth"_s), plasmas(u"plasmashell"_s);
    KConfig state(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/bismuth/state"_s, KConfig::SimpleConfig);
    KConfigGroup g(&state, u"Applied"_s);
    const bool superMoved = g.readEntry("super", u"spotlight"_s) != owner;

    if (kde) {
        for (const S &s : std::as_const(all))
            if (!s.always)
                ours.lend(s.id);
        if (!superIsOurs)
            ours.lend(u"spotlight"_s, {super});
        plasmas.giveBack();
        if (superIsOurs)
            plasmas.lendKeys({super});
    } else {
        for (const S &s : std::as_const(all))
            plasmas.lendKeys(s.keys);
        ours.giveBack();
    }
    for (const S &s : std::as_const(all)) {
        if (kde && !s.always)
            continue;
        auto *a = new QAction(s.name, this);
        a->setObjectName(s.id);
        a->setProperty("componentName", u"bismuth"_s);
        a->setProperty("componentDisplayName", u"Bismuth"_s);
        QList<QKeySequence> keys = s.keys;
        if (!superIsOurs)
            keys.removeAll(super);
        KGlobalAccel::self()->setDefaultShortcut(a, keys);
        KGlobalAccel::self()->setShortcut(a, keys);
        if (s.id == u"spotlight" && superMoved && superIsOurs)
            if (auto now = KGlobalAccel::self()->shortcut(a); !now.contains(super))
                KGlobalAccel::self()->setShortcut(a, QList<QKeySequence>{super} + now, KGlobalAccel::NoAutoloading);
        connect(a, &QAction::triggered, this, [this, s] { s.open.isEmpty() ? Q_EMIT actionRequested(s.action) : Q_EMIT openRequested(s.open); });
        m_actions << a;
    }
    g.writeEntry("super", owner);
}

void Shell::plasmaSays(const QString &icon, const QString &text)
{
    auto m = QDBusMessage::createMethodCall(u"org.kde.plasmashell"_s, u"/org/kde/osdService"_s, u"org.kde.osdService"_s, u"showText"_s);
    m << icon << text;
    QDBusConnection::sessionBus().asyncCall(m);
}

void Shell::log(const QString &text) { qInfo("%s", qPrintable(text)); }

bool Shell::canBlur() const { return KWindowEffects::isEffectAvailable(KWindowEffects::BlurBehind); }
