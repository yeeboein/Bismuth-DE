// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QString>

// The sums and unit conversions Spotlight answers. Both return an empty string when the text isn't one.
namespace Maths
{
QString calc(const QString &text);
QString convert(const QString &text);   // "10 km in miles" -> "10 km = 6.21371 miles"
}
