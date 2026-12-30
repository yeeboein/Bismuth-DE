// SPDX-License-Identifier: GPL-3.0-or-later
#include "wallpaper.h"
#include <QDir>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <cmath>

using namespace Qt::StringLiterals;

namespace
{
// Bismuth's oxide film shifts through neighbouring hues as it thickens; t (0..1) is that thickness.
QColor oxide(const QColor &accent, double t, double light)
{
    const double h = std::max(0.f, accent.hslHueF());
    double hue = h + 0.42 * (t - 0.35);
    hue -= std::floor(hue);
    const double s = accent.hslSaturationF() * (0.75 + 0.25 * std::sin(t * 6));
    return QColor::fromHslF(hue, std::clamp(s, 0.0, 1.0), std::clamp(light, 0.0, 1.0));
}

// A hopper crystal: square steps going down into the middle, seen from above at an angle.
struct Hopper {
    QPainter &p;
    QColor accent;
    bool dark;
    QPointF at;
    double unit;
    double fade;

    QPointF iso(double x, double y, double z) const
    {
        return at + QPointF((x - y) * 0.866 * unit, (x + y) * 0.5 * unit - z * unit);
    }
    void quad(std::initializer_list<QPointF> pts, const QColor &c) const
    {
        QColor k = c;
        k.setAlphaF(fade);
        p.setBrush(k);
        p.setPen(QPen(k, 0.7));   // closes the hairline between neighbours
        p.drawPolygon(QPolygonF(QList<QPointF>(pts)));
    }
    void draw(int steps, double height, double phase) const
    {
        const double L = dark ? 0.40 : 0.72;
        const double half = steps;
        // outside walls, in terraces
        const int bands = std::max(2, int(height * 1.6));
        for (int b = 0; b < bands; ++b) {
            const double z1 = -height * b / bands, z0 = -height * (b + 1) / bands;
            const double t = std::fmod(phase + b * 0.11, 1.0);
            const double sink = 1.0 - 0.75 * b / bands;
            quad({iso(half, -half, z1), iso(half, half, z1), iso(half, half, z0), iso(half, -half, z0)}, oxide(accent, t, L * 0.50 * sink));
            quad({iso(-half, half, z1), iso(half, half, z1), iso(half, half, z0), iso(-half, half, z0)}, oxide(accent, t, L * 0.72 * sink));
        }
        for (int i = 0; i < steps; ++i) {
            const double r = half - i, in = r - 0.62, z = -i * 0.62, zn = z - 0.62;
            const double t = std::fmod(phase + i * 0.085, 1.0);
            const double glow = L * (1.12 - 0.5 * i / steps);
            quad({iso(-r, -r, z), iso(r, -r, z), iso(r, r, z), iso(-r, r, z)}, oxide(accent, t, glow));
            if (in <= 0)
                break;
            // the two inside walls you can see
            quad({iso(-in, -in, z), iso(in, -in, z), iso(in, -in, zn), iso(-in, -in, zn)}, oxide(accent, t + 0.12, glow * 0.62));
            quad({iso(-in, -in, z), iso(-in, in, z), iso(-in, in, zn), iso(-in, -in, zn)}, oxide(accent, t + 0.12, glow * 0.42));
            // the floor, which the next step covers except where the near walls hide it
            QPainterPath hole;
            hole.addPolygon(QPolygonF({iso(-in, -in, z), iso(in, -in, z), iso(in, in, z), iso(-in, in, z)}));
            p.setClipPath(hole, i ? Qt::IntersectClip : Qt::ReplaceClip);
        }
        p.setClipping(false);
    }
};
}

QImage Wallpaper::render(const QString &style, const QColor &accent, bool dark, const QSize &size)
{
    QImage img(size, QImage::Format_RGB32);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    const double w = size.width(), h = size.height(), hue = std::max(0.f, accent.hslHueF()), sat = accent.hslSaturationF();

    QLinearGradient sky(0, 0, w * 0.4, h);
    sky.setColorAt(0, QColor::fromHslF(hue, sat * 0.35, dark ? 0.085 : 0.90));
    sky.setColorAt(1, QColor::fromHslF(std::fmod(hue + 0.06, 1.0), sat * 0.45, dark ? 0.15 : 0.80));
    p.fillRect(img.rect(), sky);
    if (style == u"plain")
        return img;

    QColor light = accent;
    light.setAlphaF(dark ? 0.26 : 0.32);
    QRadialGradient glow(w * 0.70, h * 0.62, w * 0.55);
    glow.setColorAt(0, light);
    light.setAlphaF(0);
    glow.setColorAt(1, light);
    p.fillRect(img.rect(), glow);
    if (style == u"glow")
        return img;

    QRandomGenerator rng(83);   // bismuth's atomic number: the same crystals every time
    auto rnd = [&](double a, double b) { return a + (b - a) * rng.generateDouble(); };
    if (style == u"terraces") {
        const double u = h / 21;
        const QColor calm = QColor::fromHslF(hue, sat * 0.6, accent.lightnessF());   // it fills the screen, so it speaks softly
        for (int row = 0; row < 26; ++row) {
            for (int col = -1; col < 26; ++col) {
                const double x = (col + (row % 2) * 0.5) * u * 0.866 * 8.4, y = row * u * 2.1 - u * 2;
                const double near = std::clamp((x / w) * 0.6 + (y / h) * 0.6 - 0.1, 0.0, 1.0);
                Hopper{p, calm, dark, {x, y}, u, 0.18 + 0.82 * near}.draw(rng.bounded(3, 5), rnd(1.5, 5) * (0.4 + near), rnd(0.12, 0.5));
            }
        }
        p.fillRect(img.rect(), dark ? QColor(0, 0, 0, 95) : QColor(255, 255, 255, 80));
        return img;
    }
    // crystal: one cluster, back to front
    struct C { double x, y, unit; int steps; double tall, phase, fade; };
    const C cluster[] = {
        {0.46, 0.66, 0.015, 6, 14, 0.62, 0.50}, {0.90, 0.36, 0.017, 7, 26, 0.10, 0.60}, {0.985, 0.60, 0.018, 7, 24, 0.48, 0.80},
        {0.585, 0.56, 0.018, 7, 24, 0.30, 0.82}, {0.745, 0.46, 0.0285, 9, 24, 0.02, 1.0},  {0.51, 0.83, 0.0155, 6, 16, 0.80, 0.95},
        {0.915, 0.76, 0.0215, 8, 18, 0.66, 1.0}, {0.63, 0.86, 0.020, 7, 14, 0.45, 1.0},   {0.785, 0.955, 0.0175, 6, 9, 0.22, 1.0},
    };
    for (const C &c : cluster)
        Hopper{p, accent, dark, {c.x * w, c.y * h}, c.unit * h, c.fade}.draw(c.steps, c.tall, c.phase);
    return img;
}

QImage Wallpaper::bootStep(int step, const QColor &accent)
{
    step = std::clamp(step, 1, 5);
    const int size = step * 34 + 10;
    QImage img(size, size / 2 + 6, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(oxide(accent, step / 5.0, 0.58), 6, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    const double w = size / 2.0 - 6, h = w / 2;
    p.translate(img.rect().toRectF().center());
    p.drawPolygon(QPolygonF({QPointF(0, -h), QPointF(w, 0), QPointF(0, h), QPointF(-w, 0)}));
    return img;
}

QString Wallpaper::cached(const QString &style, const QColor &accent, bool dark)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/bismuth"_s;
    const QString name = u"%1-%2-%3-v1.png"_s.arg(style == u"picture" ? u"crystal"_s : style, accent.name().mid(1), dark ? u"dark"_s : u"light"_s);
    const QString path = dir + u'/' + name;
    if (!QFile::exists(path)) {
        QDir d(dir);
        d.mkpath(u"."_s);
        // Trying out accents would otherwise fill the folder.
        const auto old = d.entryInfoList({u"*-v1.png"_s}, QDir::Files, QDir::Time);
        for (qsizetype i = 8; i < old.size(); ++i)
            QFile::remove(old[i].filePath());
        const QString tmp = path + u".part"_s;
        render(style, accent, dark, {2560, 1440}).save(tmp, "PNG", 80);
        QFile::rename(tmp, path);
    }
    return path;
}
