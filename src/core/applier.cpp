// SPDX-License-Identifier: GPL-3.0-or-later
#include "applier.h"
#include "config.h"
#include "look.h"
#include <KConfig>
#include <KConfigGroup>
#include <KSharedConfig>
#include <QDBusPendingCall>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QProcess>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

static const QStringList touched = {u"kdeglobals"_s, u"kwinrc"_s, u"konsolerc"_s, u"kscreenlockerrc"_s};

static QString configHome()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
}

Applier::Applier(Config *config, Look *look, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_look(look)
{
    m_soon.setSingleShot(true);
    m_soon.setInterval(250);   // a dragged slider applies when it settles
    connect(&m_soon, &QTimer::timeout, this, &Applier::applyNow);
    connect(look, &Look::changed, &m_soon, qOverload<>(&QTimer::start));
}

void Applier::backUp()
{
    const QString dir = m_config->dir() + u"/before-bismuth"_s;
    if (QFile::exists(dir))
        return;
    QDir().mkpath(dir);
    for (const auto &f : touched)
        QFile::copy(configHome() + u'/' + f, dir + u'/' + f);
}

bool Applier::restore(const QString &configDir)
{
    const QString dir = configDir + u"/before-bismuth"_s;
    if (!QFile::exists(dir))
        return false;
    for (const auto &f : touched) {
        const QString now = configHome() + u'/' + f;
        // Keep what is there, in case something else changed it since.
        QFile::remove(now + u".bismuth"_s);
        QFile::rename(now, now + u".bismuth"_s);
        QFile::copy(dir + u'/' + f, now);
    }
    return true;
}

void Applier::applyNow()
{
    backUp();
    colours();
    kwin();
    terminal();
    lockScreen();
}

static void notifyKde(int type, int arg)
{
    auto m = QDBusMessage::createSignal(u"/KGlobalSettings"_s, u"org.kde.KGlobalSettings"_s, u"notifyChange"_s);
    m << type << arg;
    QDBusConnection::sessionBus().send(m);
}

void Applier::colours()
{
    KConfig cfg(u"kdeglobals"_s, KConfig::SimpleConfig);
    const auto c = [this](const char *n) { return m_look->color(QLatin1StringView(n)); };
    const auto mix = [](const QColor &a, const QColor &b, double t) {
        return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t, a.blueF() + (b.blueF() - a.blueF()) * t);
    };
    const auto put = [&](KConfigGroup g, const QColor &bg, const QColor &alt, const QColor &text, const QColor &soft) {
        g.writeEntry("BackgroundNormal", bg);
        g.writeEntry("BackgroundAlternate", alt);
        g.writeEntry("ForegroundNormal", text);
        g.writeEntry("ForegroundInactive", soft);
        g.writeEntry("ForegroundActive", c("accentText"));
        g.writeEntry("ForegroundLink", c("accentText"));
        g.writeEntry("ForegroundVisited", mix(c("accentText"), soft, 0.5));
        g.writeEntry("ForegroundNegative", c("bad"));
        g.writeEntry("ForegroundNeutral", c("warn"));
        g.writeEntry("ForegroundPositive", c("good"));
        g.writeEntry("DecorationFocus", c("accent"));
        g.writeEntry("DecorationHover", c("accent"));
    };
    const auto group = [&](const char *n) { return KConfigGroup(&cfg, QLatin1StringView(n)); };
    put(group("Colors:Window"), c("bg"), c("surface"), c("text"), c("soft"));
    put(group("Colors:View"), c("surface"), mix(c("surface"), c("bg"), 0.5), c("text"), c("soft"));
    put(group("Colors:Button"), c("raised"), c("hover"), c("text"), c("soft"));
    put(group("Colors:Tooltip"), c("raised"), c("surface"), c("text"), c("soft"));
    put(group("Colors:Complementary"), c("bg"), c("surface"), c("text"), c("soft"));
    put(group("Colors:Header"), c("bg"), c("surface"), c("text"), c("soft"));
    put(KConfigGroup(&cfg, u"Colors:Header"_s).group(u"Inactive"_s), c("bg"), c("surface"), c("soft"), c("soft"));
    put(group("Colors:Selection"), c("accent"), mix(c("accent"), c("bg"), 0.3), c("onAccent"), mix(c("onAccent"), c("accent"), 0.3));
    auto wm = group("WM");
    wm.writeEntry("activeBackground", c("bg"));
    wm.writeEntry("activeForeground", c("text"));
    wm.writeEntry("activeBlend", c("text"));
    wm.writeEntry("inactiveBackground", c("bg"));
    wm.writeEntry("inactiveForeground", c("soft"));
    wm.writeEntry("inactiveBlend", c("soft"));

    auto general = group("General");
    general.writeEntry("ColorScheme", "Bismuth");
    general.writeEntry("Name", "Bismuth");
    general.writeEntry("AccentColor", c("accent"));
    general.writeEntry("LastUsedCustomAccentColor", c("accent"));
    const QFont font(m_config->value(u"fontFamily"_s).toString(), m_config->value(u"fontSize"_s).toInt());
    QFont small(font);
    small.setPointSize(std::max(7, font.pointSize() - 2));
    general.writeEntry("font", font.toString());
    general.writeEntry("menuFont", font.toString());
    general.writeEntry("toolBarFont", font.toString());
    general.writeEntry("smallestReadableFont", small.toString());
    wm.writeEntry("activeFont", font.toString());
    const QString mono = m_config->value(u"monoFont"_s).toString();
    mono.isEmpty() ? general.deleteEntry("fixed") : general.writeEntry("fixed", QFont(mono, font.pointSize()).toString());

    // The two Breeze icon sets follow the scheme; anything else you picked stays as it is.
    QString icons = m_config->value(u"iconTheme"_s).toString();
    if (icons == u"breeze" || icons == u"breeze-dark")
        icons = m_look->dark() ? u"breeze-dark"_s : u"breeze"_s;
    group("Icons").writeEntry("Theme", icons);
    // KDE's own factor is relative to about 200 ms
    group("KDE").writeEntry("AnimationDurationFactor", m_look->duration() / 200.0);
    cfg.sync();

    // The same colours as a scheme file, so KDE's own settings can show and choose it.
    const QString schemes = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/color-schemes"_s;
    QDir().mkpath(schemes);
    KConfig scheme(schemes + u"/Bismuth.colors"_s, KConfig::SimpleConfig);
    const auto groups = cfg.groupList();
    for (const auto &g : groups)
        if (g.startsWith(u"Colors:") || g == u"WM") {
            KConfigGroup to(&scheme, g);
            KConfigGroup(&cfg, g).copyTo(&to);
        }
    KConfigGroup(&scheme, u"General"_s).writeEntry("Name", "Bismuth");
    KConfigGroup(&scheme, u"General"_s).writeEntry("ColorScheme", "Bismuth");
    scheme.sync();

    notifyKde(0, 0);   // colours
    notifyKde(1, 0);   // fonts
    notifyKde(3, 0);   // settings
    for (int size = 0; size < 6; ++size) {
        auto m = QDBusMessage::createSignal(u"/KIconLoader"_s, u"org.kde.KIconLoader"_s, u"iconChanged"_s);
        m << size;
        QDBusConnection::sessionBus().send(m);
    }
}

void Applier::kwin()
{
    KConfig cfg(u"kwinrc"_s, KConfig::SimpleConfig);
    KConfigGroup deco(&cfg, u"org.kde.kdecoration2"_s);
    deco.writeEntry("library", "org.bismuth.decoration");
    deco.writeEntry("theme", "Bismuth");
    const bool left = m_config->value(u"titleButtons"_s) == u"left"_s;
    deco.writeEntry("ButtonsOnLeft", left ? "XIA" : "M");
    deco.writeEntry("ButtonsOnRight", left ? "M" : "IAX");
    KConfigGroup plugins(&cfg, u"Plugins"_s);
    plugins.writeEntry("blurEnabled", m_config->value(u"blur"_s).toBool() && !m_look->slow());
    plugins.writeEntry("bismuth-tilingEnabled", true);
    plugins.writeEntry("bismuth-projectsEnabled", true);
    plugins.writeEntry("bismuth-gesturesEnabled", m_config->value(u"gestures"_s).toBool());
    plugins.writeEntry("bismuth-snapassistEnabled", m_config->value(u"snapAssist"_s).toBool());
    KConfigGroup tiling(&cfg, u"Script-bismuth-tiling"_s);
    tiling.writeEntry("gap", m_config->value(u"tilingGap"_s).toInt());
    tiling.writeEntry("layout", m_config->value(u"tilingLayout"_s).toString());
    cfg.sync();
    auto bus = QDBusConnection::sessionBus();
    bus.asyncCall(QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/KWin"_s, u"org.kde.KWin"_s, u"reconfigure"_s));
}

void Applier::terminal()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/konsole"_s;
    QDir().mkpath(dir);
    const bool dark = m_look->dark();
    KConfig cfg(dir + u"/Bismuth.colorscheme"_s, KConfig::SimpleConfig);
    const QColor accent = m_look->color(u"accentText"_s);
    const double s = std::clamp<double>(accent.hslSaturationF(), 0.35, 0.65);
    // Red stays red and green stays green; the accent takes the place of its nearest neighbour, usually blue or cyan.
    const double hues[] = {0.0, 0.99, 0.36, 0.12, 0.59, 0.84, 0.49, 0.0};
    int nearest = 4;
    double best = 1;
    for (int i : {4, 5, 6}) {
        const double d = std::abs(accent.hslHueF() - hues[i]);
        if (std::min(d, 1 - d) < best)
            best = std::min(d, 1 - d), nearest = i;
    }
    for (int i = 0; i < 8; ++i) {
        QColor c = i == 0 ? m_look->color(dark ? u"raised"_s : u"text"_s) : i == 7 ? m_look->color(dark ? u"text"_s : u"hover"_s) : i == nearest ? accent : QColor::fromHslF(hues[i], s, dark ? 0.68 : 0.36);
        KConfigGroup(&cfg, u"Color%1"_s.arg(i)).writeEntry("Color", c);
        KConfigGroup(&cfg, u"Color%1Intense"_s.arg(i)).writeEntry("Color", i == 0 ? m_look->color(u"soft"_s) : dark ? c.lighter(115) : c.darker(115));
    }
    for (const auto &n : {u"Background"_s, u"BackgroundIntense"_s})
        KConfigGroup(&cfg, n).writeEntry("Color", m_look->color(u"bg"_s));
    for (const auto &n : {u"Foreground"_s, u"ForegroundIntense"_s})
        KConfigGroup(&cfg, n).writeEntry("Color", m_look->color(u"text"_s));
    KConfigGroup general(&cfg, u"General"_s);
    general.writeEntry("Description", "Bismuth");
    general.writeEntry("Opacity", 1.0);
    cfg.sync();

    KConfig profile(dir + u"/Bismuth.profile"_s, KConfig::SimpleConfig);
    KConfigGroup(&profile, u"General"_s).writeEntry("Name", "Bismuth");
    KConfigGroup(&profile, u"General"_s).writeEntry("Parent", "FALLBACK/");
    KConfigGroup look(&profile, u"Appearance"_s);
    look.writeEntry("ColorScheme", "Bismuth");
    const QString mono = m_config->value(u"monoFont"_s).toString();
    mono.isEmpty() ? look.deleteEntry("Font") : look.writeEntry("Font", QFont(mono, m_config->value(u"fontSize"_s).toInt()).toString());
    KConfigGroup(&profile, u"Scrolling"_s).writeEntry("ScrollBarPosition", 2);
    KConfigGroup(&profile, u"General"_s).writeEntry("TerminalMargin", 10);
    profile.sync();
    // Only if you never chose a profile of your own.
    KConfig rc(u"konsolerc"_s, KConfig::SimpleConfig);
    KConfigGroup desktop(&rc, u"Desktop Entry"_s);
    if (desktop.readEntry("DefaultProfile").isEmpty()) {
        desktop.writeEntry("DefaultProfile", "Bismuth.profile");
        rc.sync();
    }
}

void Applier::lockScreen()
{
    KConfig cfg(u"kscreenlockerrc"_s, KConfig::SimpleConfig);
    KConfigGroup daemon(&cfg, u"Daemon"_s);
    const int minutes = m_config->value(u"lockAfter"_s).toInt();
    daemon.writeEntry("Autolock", minutes > 0);
    if (minutes > 0)
        daemon.writeEntry("Timeout", minutes);
    const QString own = m_config->value(u"lockWallpaper"_s).toString();
    KConfigGroup greeter(&cfg, u"Greeter"_s);
    greeter.writeEntry("WallpaperPlugin", "org.kde.image");
    greeter.group(u"Wallpaper"_s).group(u"org.kde.image"_s).group(u"General"_s).writeEntry("Image", QFile::exists(own) ? own : m_look->wallpaper());
    cfg.sync();
    QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(u"org.freedesktop.ScreenSaver"_s, u"/ScreenSaver"_s, u"org.kde.screensaver"_s, u"configure"_s));
}

void Applier::applySystem()
{
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p](int code) {
        const QString said = QString::fromLocal8Bit(p->readAllStandardError()).trimmed().section(u'\n', -1);
        Q_EMIT systemDone(code == 0, code == 0 ? tr("The login and boot screens match now") : code == 126 ? tr("Cancelled") : said);
        p->deleteLater();
    });
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            Q_EMIT systemDone(false, tr("pkexec is missing, so Bismuth can't ask for your password"));
            p->deleteLater();
        }
    });
    p->start(u"pkexec"_s, {QStringLiteral(BISMUTH_LIBEXEC "/bismuth-system-look"), m_config->value(u"accent"_s).toString(), m_look->dark() ? u"dark"_s : u"light"_s,
                            m_config->value(u"cornerRadius"_s).toString(), m_config->value(u"fontFamily"_s).toString(), m_look->wallpaper()});
}
