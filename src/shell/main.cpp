// SPDX-License-Identifier: GPL-3.0-or-later
#include "applier.h"
#include "bismuth.h"
#include "projects.h"
#include "shell.h"
#include "system.h"
#include <cstdlib>
#ifdef __GLIBC__
#include <malloc.h>
#endif
#include <QAction>
#include <QApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDir>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
#ifdef __GLIBC__
    mallopt(M_ARENA_MAX, 2);   // one per thread would hold on to a lot of memory
#endif
    // Layer-shell panels exist on Wayland only.
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "wayland");
    // The shell draws its own controls; loading a widget style would cost memory for nothing.
    qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
    QQuickWindow::setDefaultAlphaBuffer(true);

    QApplication app(argc, argv);
    app.setApplicationName(u"bismuth-shell"_s);
    app.setApplicationVersion(QStringLiteral(BISMUTH_VERSION));
    app.setDesktopFileName(u"org.bismuth.shell"_s);
    app.setQuitOnLastWindowClosed(false);

    auto bus = QDBusConnection::sessionBus();
    if (!bus.registerService(u"org.bismuth.Shell"_s)) {
        qCritical("Bismuth's shell is already running.");
        return 0;   // not a failure: systemd must not start it again and again
    }

    Shell shell;
    bus.registerObject(u"/Shell"_s, &shell, QDBusConnection::ExportScriptableSlots);
    bus.registerObject(u"/Projects"_s, Bismuth::projects(), QDBusConnection::ExportAllSlots);
    bus.registerObject(u"/System"_s, u"org.bismuth.System"_s, Bismuth::system(), QDBusConnection::ExportAllSlots);
    // KDE's volume, brightness and keyboard services look for this name to show their popups.
    OsdService osd(Bismuth::system());
    bus.registerObject(u"/org/kde/osdService"_s, &osd, QDBusConnection::ExportAllSlots);
    if (!bus.registerService(u"org.kde.plasmashell"_s))
        qWarning("plasmashell is running too, so volume popups will come from it.");
    shell.registerShortcuts();

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(u"Shell"_s, &shell);
    // Your own copy of any part of the shell wins over the installed one.
    const QString own = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/bismuth/shell/shell.qml"_s;
    const QString main = qEnvironmentVariable("BISMUTH_QML", QFile::exists(own) ? own : QStringLiteral(BISMUTH_DATADIR "/shell/shell.qml"));
    engine.load(QUrl::fromLocalFile(main));
    if (engine.rootObjects().isEmpty() && main == own) {
        qWarning("Your own shell.qml doesn't load; using the installed one.");
        engine.load(QUrl::fromLocalFile(QStringLiteral(BISMUTH_DATADIR "/shell/shell.qml")));
    }
    if (engine.rootObjects().isEmpty())
        return 1;
    if (!qEnvironmentVariableIsSet("BISMUTH_NO_APPLY"))
        Bismuth::applier()->applyNow();
    else
        qInfo("Leaving KDE's settings alone (BISMUTH_NO_APPLY).");
    return app.exec();
}
