// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QVariantList>
#include <QWindow>
class KGlobalAccel;

// What the shell's QML can't do by itself: windows that let clicks through, blur, global shortcuts,
// and org.bismuth.Shell on D-Bus.
class Shell : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bismuth.Shell")
public:
    explicit Shell(QObject *parent = nullptr);

    // Only these rectangles catch the pointer; everything else goes to the window below. [] is nothing, null is all.
    Q_INVOKABLE void setInput(QWindow *window, const QVariant &rects);
    Q_INVOKABLE void setBlur(QWindow *window, const QRectF &area, qreal radius, bool on);
    Q_INVOKABLE void registerShortcuts();
    // Which KWin interfaces and services came up; shown by bismuth-ctl and useful in bug reports.
    Q_INVOKABLE bool canBlur() const;
    Q_INVOKABLE static void log(const QString &text);

public Q_SLOTS:   // D-Bus
    Q_SCRIPTABLE void open(const QString &what) { Q_EMIT openRequested(what); }
    Q_SCRIPTABLE void action(const QString &what) { Q_EMIT actionRequested(what); }

Q_SIGNALS:
    void openRequested(const QString &what);
    void actionRequested(const QString &what);
};
