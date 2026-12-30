// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QColor>
#include <QImage>
#include <QString>

// Drawn wallpapers: bismuth crystals in the oxide colours around your accent.
namespace Wallpaper
{
QImage render(const QString &style, const QColor &accent, bool dark, const QSize &size);
// One of the five squares on the boot screen, 1 being the smallest.
QImage bootStep(int step, const QColor &accent);
// Draws it once and keeps the file. Returns its path.
QString cached(const QString &style, const QColor &accent, bool dark);
}
