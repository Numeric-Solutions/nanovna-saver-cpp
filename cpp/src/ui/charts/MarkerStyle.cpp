// NanoVNASaver
//
// Qt 6 / C++ port of NanoVNA-Saver
// Copyright (C) 2019, 2020 Rune B. Broberg
// Copyright (C) 2020ff NanoVNA-Saver Authors
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.

#include "ui/charts/MarkerStyle.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace nanovna {

bool MarkerVisualStyle::operator==(const MarkerVisualStyle &other) const
{
    return color.rgba() == other.color.rgba() && shape == other.shape && size == other.size
        && colorCustomized == other.colorCustomized && matchLineColor == other.matchLineColor;
}

QString markerShapeName(MarkerShape shape)
{
    switch (shape) {
    case MarkerShape::Triangle:
        return QStringLiteral("Triangle");
    case MarkerShape::InvertedTriangle:
        return QStringLiteral("InvertedTriangle");
    case MarkerShape::Circle:
        return QStringLiteral("Circle");
    case MarkerShape::Square:
        return QStringLiteral("Square");
    case MarkerShape::Diamond:
        return QStringLiteral("Diamond");
    case MarkerShape::Cross:
        return QStringLiteral("Cross");
    }
    return QStringLiteral("Triangle");
}

MarkerShape markerShapeFromName(const QString &name, bool *ok)
{
    const QString trimmed = name.trimmed();
    const std::pair<const char *, MarkerShape> entries[] = {
        {"Triangle", MarkerShape::Triangle},
        {"InvertedTriangle", MarkerShape::InvertedTriangle},
        {"Inverted Triangle", MarkerShape::InvertedTriangle},
        {"Circle", MarkerShape::Circle},
        {"Square", MarkerShape::Square},
        {"Diamond", MarkerShape::Diamond},
        {"Cross", MarkerShape::Cross},
    };
    for (const auto &entry : entries) {
        if (trimmed.compare(QLatin1String(entry.first), Qt::CaseInsensitive) == 0) {
            if (ok != nullptr) {
                *ok = true;
            }
            return entry.second;
        }
    }
    bool int_ok = false;
    const int value = trimmed.toInt(&int_ok);
    if (int_ok && value >= static_cast<int>(MarkerShape::Triangle)
        && value <= static_cast<int>(MarkerShape::Cross)) {
        if (ok != nullptr) {
            *ok = true;
        }
        return static_cast<MarkerShape>(value);
    }
    if (ok != nullptr) {
        *ok = false;
    }
    return MarkerShape::Triangle;
}

QString markerTraceSlotName(MarkerTraceSlot slot)
{
    switch (slot) {
    case MarkerTraceSlot::Primary:
        return QStringLiteral("Primary");
    case MarkerTraceSlot::Secondary:
        return QStringLiteral("Secondary");
    case MarkerTraceSlot::Tertiary:
        return QStringLiteral("Tertiary");
    }
    return QStringLiteral("Primary");
}

MarkerTraceSlot markerTraceSlotFromName(const QString &name, bool *ok)
{
    const QString trimmed = name.trimmed();
    if (trimmed.compare(QLatin1String("Primary"), Qt::CaseInsensitive) == 0
        || trimmed == QLatin1String("0")) {
        if (ok != nullptr) {
            *ok = true;
        }
        return MarkerTraceSlot::Primary;
    }
    if (trimmed.compare(QLatin1String("Secondary"), Qt::CaseInsensitive) == 0
        || trimmed == QLatin1String("1")) {
        if (ok != nullptr) {
            *ok = true;
        }
        return MarkerTraceSlot::Secondary;
    }
    if (trimmed.compare(QLatin1String("Tertiary"), Qt::CaseInsensitive) == 0
        || trimmed == QLatin1String("2")) {
        if (ok != nullptr) {
            *ok = true;
        }
        return MarkerTraceSlot::Tertiary;
    }
    if (ok != nullptr) {
        *ok = false;
    }
    return MarkerTraceSlot::Primary;
}

double clampFrequencyMarkerSize(double size) noexcept
{
    if (!std::isfinite(size)) {
        return kFrequencyMarkerSizeDefault;
    }
    return std::clamp(size, kFrequencyMarkerSizeMin, kFrequencyMarkerSizeMax);
}

MarkerVisualStyle sanitizeMarkerVisualStyle(MarkerVisualStyle style, const MarkerVisualStyle &fallback)
{
    if (!style.color.isValid() || style.color.alpha() == 0) {
        style.color = fallback.color;
    }
    if (static_cast<int>(style.shape) < static_cast<int>(MarkerShape::Triangle)
        || static_cast<int>(style.shape) > static_cast<int>(MarkerShape::Cross)) {
        style.shape = fallback.shape;
    }
    if (!std::isfinite(style.size)) {
        style.size = fallback.size;
    }
    style.size = clampFrequencyMarkerSize(style.size);
    return style;
}

MarkerTraceSlot sanitizeMarkerTraceSlot(MarkerTraceSlot slot) noexcept
{
    if (static_cast<int>(slot) < static_cast<int>(MarkerTraceSlot::Primary)
        || static_cast<int>(slot) > static_cast<int>(MarkerTraceSlot::Tertiary)) {
        return MarkerTraceSlot::Primary;
    }
    return slot;
}

QColor defaultFrequencyMarkerColor(ChartThemeMode mode, int index)
{
    const int i = ((index % kFrequencyMarkerPaletteCount) + kFrequencyMarkerPaletteCount)
        % kFrequencyMarkerPaletteCount;
    if (mode == ChartThemeMode::Light) {
        switch (i) {
        case 0:
            return QColor(0xe5, 0xa5, 0x0a);
        case 1:
            return QColor(0x1a, 0x5f, 0xb4);
        case 2:
            return QColor(0x26, 0xa2, 0x69);
        case 3:
            return QColor(0xa5, 0x1d, 0x2d);
        case 4:
            return QColor(0xc6, 0x46, 0x00);
        default:
            return QColor(0x61, 0x35, 0x83);
        }
    }
    switch (i) {
    case 0:
        return QColor(0xf8, 0xe4, 0x5c);
    case 1:
        return QColor(0x99, 0xc1, 0xf1);
    case 2:
        return QColor(0x57, 0xe3, 0x89);
    case 3:
        return QColor(0xf6, 0x61, 0x51);
    case 4:
        return QColor(0xff, 0xa3, 0x48);
    default:
        return QColor(0xdc, 0x8a, 0xdd);
    }
}

MarkerVisualStyle defaultMarkerVisualStyle(ChartThemeMode mode, int index)
{
    MarkerVisualStyle style;
    style.color = defaultFrequencyMarkerColor(mode, index);
    style.shape = MarkerShape::Triangle;
    style.size = kFrequencyMarkerSizeDefault;
    style.colorCustomized = false;
    style.matchLineColor = false;
    return style;
}

void retargetMarkerVisualStyleColors(MarkerVisualStyle &style, int index, ChartThemeMode from_mode,
                                     ChartThemeMode to_mode)
{
    if (from_mode == to_mode || style.colorCustomized) {
        return;
    }
    const QColor from = defaultFrequencyMarkerColor(from_mode, index);
    if (style.color.rgb() == from.rgb()) {
        style.color = defaultFrequencyMarkerColor(to_mode, index);
    }
}

}  // namespace nanovna
