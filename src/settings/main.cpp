// SPDX-License-Identifier: GPL-3.0-or-later
#include <QDBusConnection>
#include <QDBusMessage>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>

using namespace Qt::StringLiterals;

// A second start only takes the first one to the page asked for.
class Pages : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bismuth.Settings")
public:
    using QObject::QObject;
public Q_SLOTS:
    Q_SCRIPTABLE void show(const QString &page) { Q_EMIT asked(page); }
Q_SIGNALS:
    void asked(const QString &page);
};

int main(int argc, char **argv)
{
    QQuickWindow::setDefaultAlphaBuffer(true);
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"bismuth-settings"_s);
    app.setApplicationDisplayName(u"Settings"_s);
    app.setDesktopFileName(u"org.bismuth.settings"_s);
    app.setWindowIcon(QIcon::fromTheme(u"systemsettings"_s));
    const QString page = app.arguments().value(1);

    auto bus = QDBusConnection::sessionBus();
    if (!bus.registerService(u"org.bismuth.Settings"_s)) {
        auto m = QDBusMessage::createMethodCall(u"org.bismuth.Settings"_s, u"/Settings"_s, u"org.bismuth.Settings"_s, u"show"_s);
        m << page;
        bus.call(m);
        return 0;
    }
    Pages pages;
    bus.registerObject(u"/Settings"_s, &pages, QDBusConnection::ExportScriptableSlots);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(u"Pages"_s, &pages);
    engine.rootContext()->setContextProperty(u"startPage"_s, page);
    engine.rootContext()->setContextProperty(u"appVersion"_s, QStringLiteral(BISMUTH_VERSION));
    engine.load(QUrl::fromLocalFile(qEnvironmentVariable("BISMUTH_SETTINGS_QML", QStringLiteral(BISMUTH_DATADIR "/settings/main.qml"))));
    return engine.rootObjects().isEmpty() ? 1 : app.exec();
}
#include "main.moc"
