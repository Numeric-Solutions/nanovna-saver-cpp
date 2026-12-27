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

#include "ui/charts/TraceStyle.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace nanovna {
namespace {

constexpr std::array<const char *, kGnomeHigColumns> kHueNames{
    "Blue", "Green", "Yellow", "Orange", "Red", "Purple", "Brown", "Light Gray", "Dark Gray",
};

constexpr std::array<const char *, kGnomeHigRows> kShadeNames{
    "1", "2", "3", "4", "5",
};

// GNOME HIG / Adwaita 9×5 palette, light shade to dark shade in each column.
constexpr std::array<std::array<unsigned, 3>, kGnomeHigSwatchCount> kGnomeRgb{{
    // Blue
    {0x99, 0xc1, 0xf1},
    {0x62, 0xa0, 0xea},
    {0x35, 0x84, 0xe4},
    {0x1c, 0x71, 0xd8},
    {0x1a, 0x5f, 0xb4},
    // Green
    {0x8f, 0xf0, 0xa4},
    {0x57, 0xe3, 0x89},
    {0x33, 0xd1, 0x7a},
    {0x2e, 0xc2, 0x7e},
    {0x26, 0xa2, 0x69},
    // Yellow
    {0xf9, 0xf0, 0x6b},
    {0xf8, 0xe4, 0x5c},
    {0xf6, 0xd3, 0x2d},
    {0xf5, 0xc2, 0x11},
    {0xe5, 0xa5, 0x0a},
    // Orange
    {0xff, 0xbe, 0x6f},
    {0xff, 0xa3, 0x48},
    {0xff, 0x78, 0x00},
    {0xe6, 0x61, 0x00},
    {0xc6, 0x46, 0x00},
    // Red
    {0xf6, 0x61, 0x51},
    {0xed, 0x33, 0x3b},
    {0xe0, 0x1b, 0x24},
    {0xc0, 0x1c, 0x28},
    {0xa5, 0x1d, 0x2d},
    // Purple
    {0xdc, 0x8a, 0xdd},
    {0xc0, 0x61, 0xcb},
    {0x91, 0x41, 0xac},
    {0x81, 0x3d, 0x9c},
    {0x61, 0x35, 0x83},
    // Brown
    {0xcd, 0xab, 0x8f},
    {0xb5, 0x83, 0x5a},
    {0x98, 0x6a, 0x44},
    {0x86, 0x5e, 0x3c},
    {0x63, 0x45, 0x2c},
    // Light Grays
    {0xff, 0xff, 0xff},
    {0xf6, 0xf5, 0xf4},
    {0xde, 0xdd, 0xda},
    {0xc0, 0xbf, 0xbc},
    {0x9a, 0x99, 0x96},
    // Dark Grays
    {0x77, 0x76, 0x7b},
    {0x5e, 0x5c, 0x64},
    {0x3d, 0x38, 0x46},
    {0x24, 0x1f, 0x31},
    {0x00, 0x00, 0x00},
}};

QColor rgb(unsigned r, unsigned g, unsigned b)
{
    return QColor(static_cast<int>(r), static_cast<int>(g), static_cast<int>(b));
}

const std::array<QColor, kGnomeHigSwatchCount> &paletteStorage()
{
    static const std::array<QColor, kGnomeHigSwatchCount> palette = []() {
        std::array<QColor, kGnomeHigSwatchCount> colors{};
        for (int i = 0; i < kGnomeHigSwatchCount; ++i) {
            const auto &entry = kGnomeRgb[static_cast<std::size_t>(i)];
            colors[static_cast<std::size_t>(i)] = rgb(entry[0], entry[1], entry[2]);
        }
        return colors;
    }();
    return palette;
}

bool colorsEqual(const QColor &a, const QColor &b)
{
    return a.rgba() == b.rgba();
}

}  // namespace

QColor TraceStyle::resolvedMarkerColor() const
{
    if (markerUsesLineColor || !markerColor.isValid()) {
        return lineColor;
    }
    return markerColor;
}

bool TraceStyle::operator==(const TraceStyle &other) const
{
    return colorsEqual(lineColor, other.lineColor) && lineWidth == other.lineWidth
        && lineStyle == other.lineStyle && connected == other.connected
        && markerShape == other.markerShape && markerSize == other.markerSize
        && colorsEqual(markerColor, other.markerColor)
        && markerUsesLineColor == other.markerUsesLineColor && hidden == other.hidden;
}

bool TraceStyleSet::operator==(const TraceStyleSet &other) const
{
    return primary == other.primary && reference == other.reference && overlay == other.overlay
        && tertiary == other.tertiary;
}

TraceStyle &traceStyleForSlot(TraceStyleSet &styles, TraceStyleSlot slot)
{
    switch (slot) {
    case TraceStyleSlot::Overlay:
        return styles.overlay;
    case TraceStyleSlot::Tertiary:
        return styles.tertiary;
    case TraceStyleSlot::Reference:
        return styles.reference;
    case TraceStyleSlot::Primary:
        break;
    }
    return styles.primary;
}

const TraceStyle &traceStyleForSlot(const TraceStyleSet &styles, TraceStyleSlot slot)
{
    switch (slot) {
    case TraceStyleSlot::Overlay:
        return styles.overlay;
    case TraceStyleSlot::Tertiary:
        return styles.tertiary;
    case TraceStyleSlot::Reference:
        return styles.reference;
    case TraceStyleSlot::Primary:
        break;
    }
    return styles.primary;
}

void setTraceStyleForSlot(TraceStyleSet &styles, TraceStyleSlot slot, const TraceStyle &style)
{
    traceStyleForSlot(styles, slot) = style;
}

std::vector<TraceStyleListEntry> globalTraceStyleEntries()
{
    return {
        {QStringLiteral("Primary Trace"), TraceStyleSlot::Primary},
        {QStringLiteral("Secondary / Overlay Trace"), TraceStyleSlot::Overlay},
        {QStringLiteral("3rd Trace (Overlay on Re/Im)"), TraceStyleSlot::Tertiary},
        {QStringLiteral("Reference Trace"), TraceStyleSlot::Reference},
    };
}

QString lineStyleName(LineStyle style)
{
    switch (style) {
    case LineStyle::Solid:
        return QStringLiteral("Solid");
    case LineStyle::Dashed:
        return QStringLiteral("Dashed");
    case LineStyle::Dotted:
        return QStringLiteral("Dotted");
    case LineStyle::None:
        return QStringLiteral("None");
    }
    return QStringLiteral("Solid");
}

LineStyle lineStyleFromName(const QString &name, bool *ok)
{
    const QString trimmed = name.trimmed();
    if (trimmed.compare(QLatin1String("Solid"), Qt::CaseInsensitive) == 0
        || trimmed == QLatin1String("0")) {
        if (ok != nullptr) {
            *ok = true;
        }
        return LineStyle::Solid;
    }
    if (trimmed.compare(QLatin1String("Dashed"), Qt::CaseInsensitive) == 0
        || trimmed == QLatin1String("1")) {
        if (ok != nullptr) {
            *ok = true;
        }
        return LineStyle::Dashed;
    }
    if (trimmed.compare(QLatin1String("Dotted"), Qt::CaseInsensitive) == 0
        || trimmed == QLatin1String("2")) {
        if (ok != nullptr) {
            *ok = true;
        }
        return LineStyle::Dotted;
    }
    if (trimmed.compare(QLatin1String("None"), Qt::CaseInsensitive) == 0
        || trimmed == QLatin1String("3")) {
        if (ok != nullptr) {
            *ok = true;
        }
        return LineStyle::None;
    }
    if (ok != nullptr) {
        *ok = false;
    }
    return LineStyle::Solid;
}

QString pointMarkerShapeName(PointMarkerShape shape)
{
    switch (shape) {
    case PointMarkerShape::None:
        return QStringLiteral("None");
    case PointMarkerShape::Point:
        return QStringLiteral("Point");
    case PointMarkerShape::Circle:
        return QStringLiteral("Circle");
    case PointMarkerShape::Square:
        return QStringLiteral("Square");
    case PointMarkerShape::Triangle:
        return QStringLiteral("Triangle");
    case PointMarkerShape::Cross:
        return QStringLiteral("Cross");
    case PointMarkerShape::Diamond:
        return QStringLiteral("Diamond");
    }
    return QStringLiteral("None");
}

PointMarkerShape pointMarkerShapeFromName(const QString &name, bool *ok)
{
    const QString trimmed = name.trimmed();
    const std::pair<const char *, PointMarkerShape> entries[] = {
        {"None", PointMarkerShape::None},
        {"Point", PointMarkerShape::Point},
        {"Circle", PointMarkerShape::Circle},
        {"Square", PointMarkerShape::Square},
        {"Triangle", PointMarkerShape::Triangle},
        {"Cross", PointMarkerShape::Cross},
        {"Diamond", PointMarkerShape::Diamond},
    };
    for (int i = 0; i < 7; ++i) {
        if (trimmed.compare(QLatin1String(entries[i].first), Qt::CaseInsensitive) == 0
            || trimmed == QString::number(i)) {
            if (ok != nullptr) {
                *ok = true;
            }
            return entries[i].second;
        }
    }
    if (ok != nullptr) {
        *ok = false;
    }
    return PointMarkerShape::None;
}

double clampTraceLineWidth(double width) noexcept
{
    if (!std::isfinite(width)) {
        return kTraceLineWidthDefault;
    }
    return std::clamp(width, kTraceLineWidthMin, kTraceLineWidthMax);
}

double clampTraceMarkerSize(double size) noexcept
{
    if (!std::isfinite(size)) {
        return kTraceMarkerSizeDefault;
    }
    return std::clamp(size, kTraceMarkerSizeMin, kTraceMarkerSizeMax);
}

TraceStyle sanitizeTraceStyle(TraceStyle style, const TraceStyle &fallback)
{
    if (!style.lineColor.isValid() || style.lineColor.alpha() == 0) {
        style.lineColor = fallback.lineColor;
    }
    if (!std::isfinite(style.lineWidth)) {
        style.lineWidth = fallback.lineWidth;
    }
    style.lineWidth = clampTraceLineWidth(style.lineWidth);
    if (static_cast<int>(style.lineStyle) < static_cast<int>(LineStyle::Solid)
        || static_cast<int>(style.lineStyle) > static_cast<int>(LineStyle::None)) {
        style.lineStyle = fallback.lineStyle;
    }
    if (static_cast<int>(style.markerShape) < static_cast<int>(PointMarkerShape::None)
        || static_cast<int>(style.markerShape) > static_cast<int>(PointMarkerShape::Diamond)) {
        style.markerShape = fallback.markerShape;
    }
    if (!std::isfinite(style.markerSize)) {
        style.markerSize = fallback.markerSize;
    }
    style.markerSize = clampTraceMarkerSize(style.markerSize);
    if (!style.markerColor.isValid() || style.markerColor.alpha() == 0) {
        style.markerColor = fallback.markerColor.isValid() ? fallback.markerColor : style.lineColor;
    }
    return style;
}

QColor gnomeHigSwatch(int column, int row)
{
    if (column < 0 || column >= kGnomeHigColumns || row < 0 || row >= kGnomeHigRows) {
        return {};
    }
    const int index = column * kGnomeHigRows + row;
    return paletteStorage()[static_cast<std::size_t>(index)];
}

const std::array<QColor, kGnomeHigSwatchCount> &gnomeHigPalette()
{
    return paletteStorage();
}

QString gnomeHigSwatchName(int column, int row)
{
    if (column < 0 || column >= kGnomeHigColumns || row < 0 || row >= kGnomeHigRows) {
        return {};
    }
    return QStringLiteral("%1 %2")
        .arg(QLatin1String(kHueNames[static_cast<std::size_t>(column)]),
             QLatin1String(kShadeNames[static_cast<std::size_t>(row)]));
}

bool gnomeHigContains(const QColor &color)
{
    if (!color.isValid()) {
        return false;
    }
    for (const QColor &swatch : paletteStorage()) {
        if (swatch.rgb() == color.rgb()) {
            return true;
        }
    }
    return false;
}

QColor daqPrimaryColor(ChartThemeMode mode, int index)
{
    const int i = ((index % kDaqTracePaletteCount) + kDaqTracePaletteCount) % kDaqTracePaletteCount;
    if (mode == ChartThemeMode::Light) {
        // Darker GNOME pair for contrast on white backgrounds.
        switch (i) {
        case 0:
            return QColor(0x1a, 0x5f, 0xb4);
        case 1:
            return QColor(0x26, 0xa2, 0x69);
        case 2:
            return QColor(0xa5, 0x1d, 0x2d);
        default:
            return QColor(0xe5, 0xa5, 0x0a);
        }
    }
    switch (i) {
    case 0:
        return QColor(0xf8, 0xe4, 0x5c);
    case 1:
        return QColor(0x99, 0xc1, 0xf1);
    case 2:
        return QColor(0x57, 0xe3, 0x89);
    default:
        return QColor(0xf6, 0x61, 0x51);
    }
}

QColor daqSecondaryColor(ChartThemeMode mode, int index)
{
    const int i = ((index % kDaqTracePaletteCount) + kDaqTracePaletteCount) % kDaqTracePaletteCount;
    if (mode == ChartThemeMode::Light) {
        // Muted / lighter companion colors for reference traces on white.
        switch (i) {
        case 0:
            return QColor(0x62, 0xa0, 0xea);
        case 1:
            return QColor(0x8f, 0xf0, 0xa4);
        case 2:
            return QColor(0xf6, 0x61, 0x51);
        default:
            return QColor(0xf8, 0xe4, 0x5c);
        }
    }
    switch (i) {
    case 0:
        return QColor(0xe5, 0xa5, 0x0a);
    case 1:
        return QColor(0x1a, 0x5f, 0xb4);
    case 2:
        return QColor(0x26, 0xa2, 0x69);
    default:
        return QColor(0xa5, 0x1d, 0x2d);
    }
}

TraceStyle defaultPrimaryTraceStyle(ChartThemeMode mode)
{
    TraceStyle style;
    style.lineColor = mode == ChartThemeMode::Light ? QColor(0x1a, 0x5f, 0xb4)
                                                    : QColor(0x99, 0xc1, 0xf1);
    style.lineWidth = kTraceLineWidthDefault;
    style.lineStyle = LineStyle::Solid;
    style.connected = true;
    style.markerShape = PointMarkerShape::None;
    style.markerSize = kTraceMarkerSizeDefault;
    style.markerColor = style.lineColor;
    style.markerUsesLineColor = true;
    style.hidden = false;
    return style;
}

TraceStyle defaultReferenceTraceStyle(ChartThemeMode mode)
{
    TraceStyle style;
    style.lineColor = mode == ChartThemeMode::Light ? QColor(0xe5, 0xa5, 0x0a)
                                                    : QColor(0xf8, 0xe4, 0x5c);
    style.lineWidth = 1.8;
    style.lineStyle = LineStyle::Solid;
    style.connected = true;
    style.markerShape = PointMarkerShape::None;
    style.markerSize = kTraceMarkerSizeDefault;
    style.markerColor = style.lineColor;
    style.markerUsesLineColor = true;
    style.hidden = false;
    return style;
}

TraceStyle defaultOverlayTraceStyle(ChartThemeMode mode)
{
    TraceStyle style;
    // Contrasting DAQ_2.0 overlay colors: gold on dark, dark red on light.
    style.lineColor = mode == ChartThemeMode::Light ? QColor(0xa5, 0x1d, 0x2d) : QColor(0xe5, 0xa5, 0x0a);
    style.lineWidth = kTraceLineWidthDefault;
    style.lineStyle = LineStyle::Solid;
    style.connected = true;
    style.markerShape = PointMarkerShape::None;
    style.markerSize = kTraceMarkerSizeDefault;
    style.markerColor = style.lineColor;
    style.markerUsesLineColor = true;
    style.hidden = false;
    return style;
}

TraceStyle defaultTertiaryTraceStyle(ChartThemeMode mode)
{
    TraceStyle style;
    // DAQ_2.0 muted green for the 3rd overlay on Real / Imag charts.
    style.lineColor = mode == ChartThemeMode::Light ? QColor(0x26, 0xa2, 0x69) : QColor(0x57, 0xe3, 0x89);
    style.lineWidth = kTraceLineWidthDefault;
    style.lineStyle = LineStyle::Solid;
    style.connected = true;
    style.markerShape = PointMarkerShape::None;
    style.markerSize = kTraceMarkerSizeDefault;
    style.markerColor = style.lineColor;
    style.markerUsesLineColor = true;
    style.hidden = false;
    return style;
}

TraceStyleSet defaultTraceStyles(ChartThemeMode mode)
{
    TraceStyleSet styles;
    styles.primary = defaultPrimaryTraceStyle(mode);
    styles.reference = defaultReferenceTraceStyle(mode);
    styles.overlay = defaultOverlayTraceStyle(mode);
    styles.tertiary = defaultTertiaryTraceStyle(mode);
    return styles;
}

QString colorToHex(const QColor &color)
{
    if (!color.isValid()) {
        return {};
    }
    return color.name(QColor::HexRgb);
}

QColor colorFromHex(const QString &text, const QColor &fallback)
{
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        return fallback;
    }
    const QColor parsed(trimmed);
    if (!parsed.isValid()) {
        return fallback;
    }
    return parsed;
}

std::vector<double> lineDashPattern(LineStyle style, double line_width)
{
    const double width = clampTraceLineWidth(line_width);
    switch (style) {
    case LineStyle::Dashed:
        return {std::max(6.0, width * 4.0), std::max(4.0, width * 2.5)};
    case LineStyle::Dotted:
        return {std::max(1.5, width), std::max(3.0, width * 2.0)};
    case LineStyle::Solid:
    case LineStyle::None:
        return {};
    }
    return {};
}

}  // namespace nanovna
