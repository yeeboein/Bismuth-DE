// SPDX-License-Identifier: GPL-3.0-or-later
#include "applier.h"
#include "bismuth.h"
#include "config.h"
#include "look.h"
#include "plasma.h"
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
#include <unistd.h>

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
    const bool kde = Bismuth::look()->kdeLayout() && Plasma::installed();
    if (Bismuth::look()->kdeLayout() && !kde)
        qWarning("The KDE layout needs plasmashell, which isn't installed; showing the dock instead.");
    // KDE's volume, brightness and keyboard services look for this name to show their popups.
    OsdService osd(Bismuth::system());
    if (!kde) {
        bus.registerObject(u"/org/kde/osdService"_s, &osd, QDBusConnection::ExportAllSlots);
        if (!bus.registerService(u"org.kde.plasmashell"_s))
            qWarning("plasmashell is running too, so volume popups will come from it.");
    }
    shell.registerShortcuts(kde);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(u"Shell"_s, &shell);
    engine.rootContext()->setContextProperty(u"KdeLayout"_s, kde);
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

    Plasma plasma;
    if (kde)
        plasma.start();
    // Two shells can't share the notifications, the tray and the popups, and QML lets go of none of them. So a change of
    // layout begins a new process in the place of this one. Windows and apps don't notice.
    constexpr int again = 77;
    QObject::connect(Bismuth::config(), &Config::changed, &app, [](const QStringList &keys) {
        if (keys.contains(u"layout"_s) || keys.contains(u"metaKey"_s))
            QCoreApplication::exit(again);
    });
    const int code = app.exec();
    if (code != again)
        return code;
    plasma.stop();
    Bismuth::applier()->applyNow();
    for (const auto &name : {u"org.kde.plasmashell"_s, u"org.freedesktop.Notifications"_s, u"org.bismuth.Shell"_s})
        bus.unregisterService(name);
    QDBusConnection::disconnectFromBus(QDBusConnection::sessionBus().name());
    const QByteArray self = QFile::encodeName(app.applicationFilePath());
    for (int fd = 3; fd < 1024; ++fd)
        close(fd);
    execv(self.constData(), argv);
    return 1;   // systemd starts it again
}
