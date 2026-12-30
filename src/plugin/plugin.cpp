// SPDX-License-Identifier: GPL-3.0-or-later
// import org.bismuth: the parts of Bismuth as QML singletons, for the shell, the settings app and lock screens.
#include "applier.h"
#include "bismuth.h"
#include "config.h"
#include "finder.h"
#include "launcher.h"
#include "look.h"
#include "projects.h"
#include "system.h"
#include "tray.h"
#include <QQmlEngine>
#include <QQmlExtensionPlugin>

class BismuthPlugin : public QQmlExtensionPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QQmlExtensionInterface_iid)

    template<auto Get>
    static void single(const char *uri, const char *name)
    {
        using T = std::remove_pointer_t<decltype(Get())>;
        qmlRegisterSingletonType<T>(uri, 1, 0, name, [](QQmlEngine *, QJSEngine *) -> QObject * {
            auto *o = Get();
            QJSEngine::setObjectOwnership(o, QJSEngine::CppOwnership);
            return o;
        });
    }

public:
    void registerTypes(const char *uri) override
    {
        single<&Bismuth::config>(uri, "Config");
        single<&Bismuth::look>(uri, "Look");
        single<&Bismuth::projects>(uri, "Projects");
        single<&Bismuth::finder>(uri, "Finder");
        single<&Bismuth::system>(uri, "System");
        single<&Bismuth::tray>(uri, "Tray");
        single<&Bismuth::launcher>(uri, "Launcher");
        single<&Bismuth::applier>(uri, "Applier");
    }
};
#include "plugin.moc"
