// SPDX-License-Identifier: GPL-3.0-or-later
#include "look.h"
#include "config.h"
#include "wallpaper.h"
#include <KConfig>
#include <KConfigGroup>
#include <QFile>
#include <QFont>
#include <QImageReader>
#include <QJsonArray>
#include <QThread>
#include <QTime>
#include <algorithm>
#include <cmath>
#include <numeric>
#include <span>

using namespace Qt::StringLiterals;

Look::Look(Config *config, QObject *parent)
    : QObject(parent)
    , m_config(config)
{
    detectSlow();
    update();
    connect(config, &Config::changed, this, &Look::update);
    connect(config, &Config::kdeChanged, this, [this] { if (!ownTheme()) update(); });
    m_clock.setInterval(60000);
    connect(&m_clock, &QTimer::timeout, this, &Look::update);
}

bool Look::kdeLayout() const { return m_config->value(u"layout"_s) == u"kde"_s; }

QVariantMap Look::layoutSettings(const QString &layout) const
{
    const QString lock = m_config->value(u"lockStyle"_s).toString();
    QVariantMap v{{u"layout"_s, layout}};
    // KDE's lock screen comes with KDE's layout, unless you made your own.
    if (layout == u"kde" && lock != u"custom")
        v[u"lockStyle"_s] = u"kde"_s;
    else if (layout == u"dock" && lock == u"kde")
        v[u"lockStyle"_s] = m_config->defaultOf(u"lockStyle"_s);
    return v;
}

bool Look::own(const char *key) const
{
    const QString v = m_config->value(QLatin1StringView(key)).toString();
    return v == u"bismuth" || (v == u"auto" && !kdeLayout());
}

// With KDE's colours, Spotlight and Settings wear whatever the System Settings say.
void Look::readKde()
{
    KConfig cfg(u"kdeglobals"_s, KConfig::CascadeConfig);
    const auto get = [&](const char *group, const char *key, const char *fallback) { return KConfigGroup(&cfg, QLatin1StringView(group)).readEntry(key, QColor(QLatin1StringView(fallback))); };
    const QColor bg = get("Colors:Window", "BackgroundNormal", "#eff0f1"), text = get("Colors:Window", "ForegroundNormal", "#232629");
    const QColor accent = get("General", "AccentColor", get("Colors:Selection", "BackgroundNormal", "#3daee9").name().toLatin1().constData());
    m_dark = bg.lightnessF() < 0.5;
    const auto mix = [&](double t) { return QColor::fromRgbF(bg.redF() + (text.redF() - bg.redF()) * t, bg.greenF() + (text.greenF() - bg.greenF()) * t, bg.blueF() + (text.blueF() - bg.blueF()) * t); };
    m_colors = palette(accent, m_dark, {{u"bg"_s, bg}, {u"text"_s, text}, {u"surface"_s, get("Colors:View", "BackgroundNormal", "#ffffff")},
                                        {u"raised"_s, mix(0.07)}, {u"hover"_s, mix(0.14)}, {u"line"_s, mix(0.2)}, {u"soft"_s, mix(0.68)},
                                        {u"good"_s, get("Colors:Window", "ForegroundPositive", "#27ae60")}, {u"warn"_s, get("Colors:Window", "ForegroundNeutral", "#f67400")},
                                        {u"bad"_s, get("Colors:Window", "ForegroundNegative", "#da4453")}});
    QFont font;
    font.fromString(KConfigGroup(&cfg, u"General"_s).readEntry("font", u"Noto Sans,10"_s));
    m_font = {font.family(), std::max(6, font.pointSize())};
}

void Look::update()
{
    if (!ownTheme()) {
        m_clock.stop();
        readKde();
        Q_EMIT changed();
        return;
    }
    m_font = {m_config->value(u"fontFamily"_s).toString(), m_config->value(u"fontSize"_s).toInt()};
    const QString scheme = m_config->value(u"scheme"_s).toString();
    const int hour = QTime::currentTime().hour();
    m_dark = scheme == u"auto" ? (hour < 7 || hour >= 19) : scheme == u"dark";
    if ((scheme == u"auto") != m_clock.isActive())
        scheme == u"auto" ? m_clock.start() : m_clock.stop();
    QHash<QString, QColor> own;
    for (const char *name : {"bg", "surface", "raised", "hover", "line", "text", "soft", "onAccent", "good", "warn", "bad"}) {
        const QString n = QLatin1StringView(name);
        if (const QColor c(m_config->value(u"color"_s + n.at(0).toUpper() + n.mid(1)).toString()); c.isValid())
            own.insert(n, c);
    }
    m_colors = palette(QColor(m_config->value(u"accent"_s).toString()), m_dark, own);
    Q_EMIT changed();
}

static double luminance(const QColor &c)
{
    auto f = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * f(c.redF()) + 0.7152 * f(c.greenF()) + 0.0722 * f(c.blueF());
}

static double contrast(const QColor &a, const QColor &b)
{
    const double x = luminance(a), y = luminance(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

QVariantMap Look::palette(const QColor &accent, bool dark, const QHash<QString, QColor> &own)
{
    const double h = std::max(0.f, accent.hslHueF());
    const double tint = std::min(1.0, accent.hslSaturationF() * 1.2);   // a grey accent gives grey surfaces
    auto grey = [&](double s, double l) { return QColor::fromHslF(h, s * tint, l); };
    // Accent-coloured text must stay readable on the background, whatever accent was picked.
    const QColor bg = own.value(u"bg"_s, dark ? grey(0.16, 0.085) : grey(0.24, 0.945));
    if (own.contains(u"bg"_s))
        dark = bg.lightnessF() < 0.5;
    QColor accentText = accent;
    for (int i = 0; i < 40 && contrast(accentText, bg) < 4.6; ++i) {
        const double l = std::clamp(accentText.lightnessF() + (dark ? 0.02 : -0.02), 0.0, 1.0);
        accentText = QColor::fromHslF(h, accent.hslSaturationF(), l);
    }
    const QColor ink = QColor::fromHslF(h, 0.3 * tint, 0.07);
    QVariantMap out{
        {u"bg"_s, bg},
        {u"surface"_s, dark ? grey(0.15, 0.125) : grey(0.3, 0.985)},
        {u"raised"_s, dark ? grey(0.14, 0.185) : grey(0.2, 0.895)},
        {u"hover"_s, dark ? grey(0.13, 0.245) : grey(0.2, 0.845)},
        {u"line"_s, dark ? grey(0.12, 0.27) : grey(0.16, 0.80)},
        {u"text"_s, dark ? grey(0.12, 0.93) : grey(0.25, 0.12)},
        {u"soft"_s, dark ? grey(0.09, 0.68) : grey(0.13, 0.36)},
        {u"accent"_s, accent},
        {u"accentText"_s, accentText},
        {u"onAccent"_s, contrast(accent, Qt::white) > contrast(accent, ink) ? QColor(Qt::white) : ink},
        {u"good"_s, QColor(dark ? u"#7fc98d"_s : u"#1f7a3a"_s)},
        {u"warn"_s, QColor(dark ? u"#e8c069"_s : u"#8a5a00"_s)},
        {u"bad"_s, QColor(dark ? u"#f08a8d"_s : u"#b3261e"_s)},
    };
    for (const auto &[name, c] : own.asKeyValueRange())
        out[name] = c;
    return out;
}

// ---- slow computers ---------------------------------------------------------------------------------------------
void Look::detectSlow()
{
    if (qEnvironmentVariableIsSet("BISMUTH_ASSUME_FAST"))
        return;
    qint64 kb = 0;
    if (QFile f(u"/proc/meminfo"_s); f.open(QIODevice::ReadOnly))
        kb = f.readLine().simplified().split(' ').value(1).toLongLong();
    if (kb > 0 && kb < 3'000'000)
        m_slowReason = tr("less than 3 GB of memory");
    else if (QThread::idealThreadCount() < 2)
        m_slowReason = tr("a single processor core");
    else if (!QFile::exists(u"/dev/dri"_s) || qEnvironmentVariable("LIBGL_ALWAYS_SOFTWARE") == u"1")
        m_slowReason = tr("no graphics acceleration");
}

void Look::reportSlowFrames(double ms)
{
    if (slow() || qEnvironmentVariableIsSet("BISMUTH_ASSUME_FAST"))
        return;
    m_slowReason = tr("animations took %1 ms a frame").arg(std::lround(ms));
    Q_EMIT changed();
}

bool Look::animate() const
{
    const QString a = m_config->value(u"animations"_s).toString();
    return a == u"on" || (a == u"auto" && !slow());
}

int Look::duration() const
{
    return animate() ? m_config->value(u"animSpeed"_s).toInt() : 0;
}

QString Look::wallpaper() const
{
    const QString own = m_config->value(u"wallpaperFile"_s).toString();
    if (m_config->value(u"wallpaperStyle"_s).toString() == u"picture" && QFile::exists(own))
        return own;
    return Wallpaper::cached(m_config->value(u"wallpaperStyle"_s).toString(), QColor(m_config->value(u"accent"_s).toString()), m_dark);
}

QString Look::dominantColor(const QString &picture) const
{
    QImageReader r(picture);
    r.setScaledSize({48, 48});
    const QImage img = r.read();
    // Vivid pixels vote for their hue; the winner's average is the accent.
    std::array<double, 24> votes{};
    std::array<std::array<double, 3>, 24> sum{};
    for (int y = 0; y < img.height(); ++y) {
        for (int x = 0; x < img.width(); ++x) {
            const QColor c = img.pixelColor(x, y);
            if (c.hslHue() < 0)
                continue;
            const double w = c.hslSaturationF() * (1 - std::abs(c.lightnessF() - 0.55) * 1.6);
            if (w <= 0.05)
                continue;
            const int b = std::min(23, int(c.hslHueF() * 24));
            votes[b] += w;
            sum[b][0] += w * c.redF();
            sum[b][1] += w * c.greenF();
            sum[b][2] += w * c.blueF();
        }
    }
    const auto best = std::max_element(votes.begin(), votes.end()) - votes.begin();
    if (votes[best] < 1)
        return {};
    const QColor c = QColor::fromRgbF(sum[best][0] / votes[best], sum[best][1] / votes[best], sum[best][2] / votes[best]);
    return QColor::fromHslF(std::max(0.f, c.hslHueF()), std::clamp(c.hslSaturationF(), 0.4f, 0.8f), std::clamp(c.lightnessF(), 0.5f, 0.65f)).name();
}

// ---- look codes -------------------------------------------------------------------------------------------------
// A version, then each setting as a few bits in this order, then a checksum, written in Crockford base 32 (no I L O U).
// Never reorder or resize these: old codes must keep working. Add to the end and raise the version instead.
namespace
{
struct Field {
    const char *key;
    int bits;
    int from = -1;   // what 0 means, where the smallest value has changed since
};
// Version 1 had a pill at the top of the screen. Its fields are still read, and then dropped.
constexpr Field version1[] = {
    {"accent", 24}, {"scheme", 2}, {"cornerRadius", 6}, {"panelOpacity", 4, 40}, {"blur", 1}, {"fontFamily", 4},
    {"fontSize", 4, 8}, {"animations", 2}, {"animSpeed", 5}, {"wallpaperStyle", 3}, {"dockSize", 6}, {"dockZoom", 5},
    {"dockGap", 5}, {"dockSpacing", 5}, {"dockPosition", 2}, {"dockIndicator", 2}, {nullptr, 4}, {nullptr, 5},
    {nullptr, 2}, {"lockStyle", 3}, {"titleButtons", 1}, {"titleHeight", 4, 22},
};
constexpr Field version2[] = {
    {"accent", 24}, {"scheme", 2}, {"cornerRadius", 6}, {"panelOpacity", 5}, {"blur", 1}, {"borderWidth", 3}, {"fontFamily", 4},
    {"fontSize", 4}, {"animations", 2}, {"animSpeed", 5}, {"wallpaperStyle", 3}, {"dockSize", 6}, {"dockZoom", 5},
    {"dockGap", 5}, {"dockSpacing", 5}, {"dockPosition", 2}, {"dockIndicator", 2}, {"dockStyle", 1}, {"dockAlign", 2},
    {"statusEnabled", 1}, {"lockStyle", 3}, {"winBorder", 4}, {"winCorner", 6}, {"titleBar", 2}, {"titleButtons", 2},
    {"titleHeight", 5}, {"titleAlign", 2}, {"buttonStyle", 2}, {"tilingGap", 6},
};
std::span<const Field> fieldsOf(quint32 version)
{
    if (version == 1)
        return version1;
    return version == 2 ? std::span<const Field>(version2) : std::span<const Field>();
}
// Position in this list is what the code stores. Only add to the end.
const QStringList fonts = {u"Inter"_s, u"Noto Sans"_s, u"Cantarell"_s, u"Ubuntu"_s, u"Roboto"_s, u"IBM Plex Sans"_s, u"Fira Sans"_s,
                           u"Source Sans 3"_s, u"Open Sans"_s, u"Lato"_s, u"JetBrains Mono"_s, u"Atkinson Hyperlegible"_s, u"Nunito"_s, u"DejaVu Sans"_s};
constexpr quint32 codeVersion = 2;
const QString digits = u"0123456789ABCDEFGHJKMNPQRSTVWXYZ"_s;

int checksum(const QList<bool> &bits)
{
    int c = 0x5b;
    for (bool b : bits)
        c = ((c << 1) ^ ((((c >> 7) & 1) != int(b)) ? 0x1d : 0)) & 0xff;   // CRC-8
    return c;
}

void push(QList<bool> &bits, quint32 v, int n)
{
    while (n--)
        bits << ((v >> n) & 1);
}
}

QString Look::code() const
{
    QList<bool> bits;
    push(bits, codeVersion, 4);
    for (const Field &f : version2) {
        const QString key = QString::fromLatin1(f.key);
        const QVariantMap e = m_config->entry(key);
        const QVariant v = m_config->value(key);
        const QString type = e[u"type"_s].toString();
        quint32 n = 0;
        if (type == u"color")
            n = QColor(v.toString()).rgb() & 0xffffff;
        else if (type == u"bool")
            n = v.toBool();
        else if (type == u"choice")
            n = std::max<qsizetype>(0, e[u"options"_s].toStringList().indexOf(v.toString()));
        else if (type == u"font")
            n = fonts.contains(v.toString()) ? fonts.indexOf(v.toString()) : 15;   // 15: a font not on the list, left out
        else
            n = (v.toInt() - e[u"min"_s].toInt()) / e[u"step"_s].toInt();
        push(bits, std::min(n, (1u << f.bits) - 1), f.bits);
    }
    while ((bits.size() + 8) % 5)
        bits << false;
    push(bits, checksum(bits), 8);
    QString out = u"BI"_s;
    for (int i = 0; i < bits.size(); i += 5) {
        if (i % 20 == 0)
            out += u'-';
        int v = 0;
        for (int j = 0; j < 5; ++j)
            v = v * 2 + bits[i + j];
        out += digits[v];
    }
    return out;
}

QVariantMap Look::decode(const QString &input) const
{
    QString s = input.toUpper().remove(u'-').simplified().remove(u' ');
    if (!s.startsWith(u"BI"))
        return {};
    s = s.mid(2).replace(u'O', u'0').replace(u'I', u'1').replace(u'L', u'1');
    QList<bool> bits;
    for (QChar c : std::as_const(s)) {
        const auto v = digits.indexOf(c);
        if (v < 0)
            return {};
        push(bits, quint32(v), 5);
    }
    quint32 version = 0;
    for (int i = 0; i < 4 && i < bits.size(); ++i)
        version = version * 2 + bits[i];
    const auto fields = fieldsOf(version);
    if (fields.empty())
        return {};
    int total = 4 + 8;
    for (const Field &f : fields)
        total += f.bits;
    if (bits.size() != (total + 4) / 5 * 5)
        return {};
    int pos = 0;
    auto take = [&](int n) {
        quint32 v = 0;
        while (n--)
            v = v * 2 + bits[pos++];
        return v;
    };
    const auto body = bits.first(bits.size() - 8);
    pos = int(body.size());
    if (take(8) != quint32(checksum(body)))
        return {};
    pos = 4;
    QVariantMap out;
    for (const Field &f : fields) {
        if (!f.key) {
            take(f.bits);
            continue;
        }
        const QString key = QString::fromLatin1(f.key);
        const QVariantMap e = m_config->entry(key);
        const QString type = e[u"type"_s].toString();
        const quint32 n = take(f.bits);
        if (type == u"color")
            out[key] = QColor::fromRgb(n).name();
        else if (type == u"bool")
            out[key] = n != 0;
        else if (type == u"choice") {
            const QStringList o = e[u"options"_s].toStringList();
            if (n >= quint32(o.size()))
                return {};
            out[key] = o[n];
        } else if (type == u"font") {
            if (n < quint32(fonts.size()))
                out[key] = fonts[n];
        } else {
            const int v = (f.from >= 0 ? f.from : e[u"min"_s].toInt()) + int(n) * e[u"step"_s].toInt();
            if (v > e[u"max"_s].toInt())
                return {};
            out[key] = v;
        }
    }
    return out;
}

bool Look::useCode(const QString &code)
{
    const QVariantMap v = decode(code);
    return !v.isEmpty() && m_config->setMany(v, tr("Look from a code"));
}
