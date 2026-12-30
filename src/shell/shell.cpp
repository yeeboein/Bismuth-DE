// SPDX-License-Identifier: GPL-3.0-or-later
#include "shell.h"
#include <KGlobalAccel>
#include <KWindowEffects>
#include <QAction>
#include <QGuiApplication>
#include <QPainterPath>
#include <QPolygon>
#include <QRegion>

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

void Shell::registerShortcuts()
{
    struct S {
        const char *id;
        QString name;
        QList<QKeySequence> keys;
        QString open, action;
    };
    const QList<S> all = {
        {"spotlight", tr("Spotlight"), {QKeySequence(Qt::Key_Meta), QKeySequence(Qt::META | Qt::Key_Space)}, u"spotlight"_s, {}},
        {"control", tr("Control centre"), {QKeySequence(Qt::META | Qt::Key_A)}, u"control"_s, {}},
        {"dock", tr("Move to the dock"), {QKeySequence(Qt::META | Qt::Key_B)}, u"dock"_s, {}},
        {"projects", tr("Projects"), {QKeySequence(Qt::META | Qt::Key_O)}, u"projects"_s, {}},
        {"project-save", tr("Save this workspace as a project"), {QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_O)}, u"saveproject"_s, {}},
        {"clipboard", tr("Clipboard history"), {QKeySequence(Qt::META | Qt::Key_V)}, u"clipboard"_s, {}},
        {"emoji", tr("Emoji"), {QKeySequence(Qt::META | Qt::Key_Period)}, u"emoji"_s, {}},
        {"settings", tr("Bismuth Settings"), {QKeySequence(Qt::META | Qt::Key_I)}, u"settings"_s, {}},
        {"focus", tr("Focus mode"), {QKeySequence(Qt::META | Qt::Key_N)}, {}, u"focus toggle"_s},
    };
    for (const S &s : all) {
        auto *a = new QAction(s.name, this);
        a->setObjectName(QLatin1StringView(s.id));
        a->setProperty("componentName", u"bismuth"_s);
        a->setProperty("componentDisplayName", u"Bismuth"_s);
        KGlobalAccel::self()->setDefaultShortcut(a, s.keys);
        KGlobalAccel::self()->setShortcut(a, s.keys);
        connect(a, &QAction::triggered, this, [this, s] { s.open.isEmpty() ? Q_EMIT actionRequested(s.action) : Q_EMIT openRequested(s.open); });
    }
    for (int i = 1; i <= 9; ++i) {
        auto *a = new QAction(tr("Open dock item %1").arg(i), this);
        a->setObjectName(u"dock-%1"_s.arg(i));
        a->setProperty("componentName", u"bismuth"_s);
        a->setProperty("componentDisplayName", u"Bismuth"_s);
        const QList<QKeySequence> keys{QKeySequence(Qt::META | Qt::Key(Qt::Key_0 + i))};
        KGlobalAccel::self()->setDefaultShortcut(a, keys);
        KGlobalAccel::self()->setShortcut(a, keys);
        connect(a, &QAction::triggered, this, [this, i] { Q_EMIT actionRequested(u"dock %1"_s.arg(i)); });
    }
}

void Shell::log(const QString &text) { qInfo("%s", qPrintable(text)); }

bool Shell::canBlur() const { return KWindowEffects::isEffectAvailable(KWindowEffects::BlurBehind); }
