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

constexpr std::array<const char *, kGnomeHigRows> kShadeNames{
    "1", "2", "3", "4", "5",
};

constexpr std::array<const char *, kGnomeHigColumns> kGnomeHueNames{
    "Blue", "Green", "Yellow", "Orange", "Red", "Purple", "Brown", "Light Gray", "Dark Gray",
};

constexpr std::array<const char *, kColorPaletteColumns> kClassicMaterialHueNames{
    "Blue", "Cyan", "Green", "Amber", "Deep Orange", "Red", "Purple", "Teal", "Neutrals",
};

constexpr std::array<const char *, kColorPaletteColumns> kScientificHueNames{
    "Sky Blue", "Cobalt", "Bluish Green", "Yellow", "Orange", "Vermilion", "Reddish Purple",
    "Slate", "Neutrals",
};

constexpr std::array<const char *, kColorPaletteColumns> kLabHueNames{
    "Channel 1", "Channel 2", "Channel 3", "Channel 4", "Sky Blue", "Coral", "Crimson", "Gold",
    "Grays",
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

// Google Material Design 2014 shades 200 / 300 / 400 / 500 / 700.
constexpr std::array<std::array<unsigned, 3>, kColorPaletteSwatchCount> kClassicMaterialRgb{{
    // Blue
    {0x90, 0xca, 0xf9},
    {0x64, 0xb5, 0xf6},
    {0x42, 0xa5, 0xf5},
    {0x21, 0x96, 0xf3},
    {0x19, 0x76, 0xd2},
    // Cyan
    {0x80, 0xde, 0xea},
    {0x4d, 0xd0, 0xe1},
    {0x26, 0xc6, 0xda},
    {0x00, 0xbc, 0xd4},
    {0x00, 0x97, 0xa7},
    // Green
    {0xa5, 0xd6, 0xa7},
    {0x81, 0xc7, 0x84},
    {0x66, 0xbb, 0x6a},
    {0x4c, 0xaf, 0x50},
    {0x38, 0x8e, 0x3c},
    // Amber
    {0xff, 0xe0, 0x82},
    {0xff, 0xd5, 0x4f},
    {0xff, 0xca, 0x28},
    {0xff, 0xc1, 0x07},
    {0xff, 0xa0, 0x00},
    // Deep Orange
    {0xff, 0xab, 0x91},
    {0xff, 0x8a, 0x65},
    {0xff, 0x70, 0x43},
    {0xff, 0x57, 0x22},
    {0xe6, 0x4a, 0x19},
    // Red
    {0xef, 0x9a, 0x9a},
    {0xe5, 0x73, 0x73},
    {0xef, 0x53, 0x50},
    {0xf4, 0x43, 0x36},
    {0xd3, 0x2f, 0x2f},
    // Purple
    {0xce, 0x93, 0xd8},
    {0xba, 0x68, 0xc8},
    {0xab, 0x47, 0xbc},
    {0x9c, 0x27, 0xb0},
    {0x7b, 0x1f, 0xa2},
    // Teal
    {0x80, 0xcb, 0xc4},
    {0x4d, 0xb6, 0xac},
    {0x26, 0xa6, 0x9a},
    {0x00, 0x96, 0x88},
    {0x00, 0x79, 0x6b},
    // Neutrals (Blue Grey + white)
    {0xff, 0xff, 0xff},
    {0xcf, 0xd8, 0xdc},
    {0x90, 0xa4, 0xae},
    {0x54, 0x6e, 0x7a},
    {0x26, 0x32, 0x38},
}};

// Okabe-Ito + Paul Tol publication hues, five lightness stops per column.
constexpr std::array<std::array<unsigned, 3>, kColorPaletteSwatchCount> kScientificRgb{{
    // Sky Blue
    {0xd7, 0xee, 0xf9},
    {0x9f, 0xd4, 0xf0},
    {0x56, 0xb4, 0xe9},
    {0x2a, 0x87, 0xb5},
    {0x0d, 0x54, 0x78},
    // Cobalt / Indigo
    {0xb7, 0xc9, 0xe0},
    {0x7a, 0x9c, 0xc4},
    {0x44, 0x77, 0xaa},
    {0x00, 0x72, 0xb2},
    {0x33, 0x22, 0x88},
    // Bluish Green
    {0xc5, 0xea, 0xdc},
    {0x7d, 0xce, 0xb3},
    {0x00, 0x9e, 0x73},
    {0x11, 0x77, 0x55},
    {0x0a, 0x4d, 0x32},
    // Yellow / Gold
    {0xfb, 0xf6, 0xc4},
    {0xf0, 0xe4, 0x42},
    {0xdd, 0xcc, 0x77},
    {0xc4, 0xb0, 0x3a},
    {0x7a, 0x70, 0x18},
    // Orange
    {0xf8, 0xe0, 0xa8},
    {0xef, 0xc1, 0x5a},
    {0xe6, 0x9f, 0x00},
    {0xb8, 0x7c, 0x00},
    {0x7a, 0x52, 0x00},
    // Vermilion
    {0xf3, 0xc4, 0xae},
    {0xe3, 0x92, 0x6a},
    {0xd5, 0x5e, 0x00},
    {0xa3, 0x47, 0x00},
    {0x6b, 0x2e, 0x00},
    // Reddish Purple
    {0xed, 0xd0, 0xe0},
    {0xd9, 0xa3, 0xc4},
    {0xcc, 0x79, 0xa7},
    {0xaa, 0x44, 0x99},
    {0x88, 0x22, 0x55},
    // Slate / Sand
    {0xee, 0xe6, 0xd3},
    {0xd4, 0xc7, 0xa8},
    {0xb0, 0xa4, 0x8c},
    {0x7d, 0x75, 0x68},
    {0x4e, 0x49, 0x42},
    // Neutrals
    {0xff, 0xff, 0xff},
    {0xd0, 0xd0, 0xd0},
    {0x9a, 0x9a, 0x9a},
    {0x4a, 0x4a, 0x4a},
    {0x00, 0x00, 0x00},
}};

// Classic scope / VNA channel hues, bright phosphor to darker light-theme stops.
constexpr std::array<std::array<unsigned, 3>, kColorPaletteSwatchCount> kLabRgb{{
    // Channel 1 Amber / Yellow
    {0xff, 0xf4, 0xa3},
    {0xff, 0xe1, 0x4a},
    {0xff, 0xd0, 0x00},
    {0xe0, 0xb0, 0x00},
    {0xa3, 0x7d, 0x00},
    // Channel 2 Cyan / Aqua
    {0x9d, 0xff, 0xff},
    {0x4d, 0xff, 0xff},
    {0x00, 0xe5, 0xe5},
    {0x00, 0xb3, 0xb3},
    {0x00, 0x7a, 0x7a},
    // Channel 3 Magenta / Violet
    {0xff, 0xb3, 0xff},
    {0xff, 0x66, 0xff},
    {0xe6, 0x00, 0xe6},
    {0xb3, 0x00, 0xb3},
    {0x7a, 0x00, 0x7a},
    // Channel 4 Lime / Green
    {0xc8, 0xff, 0x8a},
    {0x8c, 0xff, 0x3d},
    {0x39, 0xe6, 0x00},
    {0x2a, 0xaa, 0x00},
    {0x1a, 0x73, 0x00},
    // Sky Blue
    {0xb3, 0xdd, 0xff},
    {0x66, 0xbf, 0xff},
    {0x1a, 0x9f, 0xff},
    {0x00, 0x70, 0xcc},
    {0x00, 0x4a, 0x8a},
    // Coral / Orange
    {0xff, 0xc2, 0xad},
    {0xff, 0x8f, 0x6b},
    {0xff, 0x6a, 0x3d},
    {0xd9, 0x4a, 0x22},
    {0x9a, 0x30, 0x14},
    // Crimson / Red
    {0xff, 0xb0, 0xb0},
    {0xff, 0x5c, 0x5c},
    {0xe6, 0x1a, 0x1a},
    {0xb0, 0x10, 0x10},
    {0x7a, 0x0a, 0x0a},
    // Warm Gold / Tan
    {0xf3, 0xe0, 0xb5},
    {0xe0, 0xc0, 0x7a},
    {0xc4, 0x9a, 0x45},
    {0x8f, 0x6c, 0x28},
    {0x5c, 0x45, 0x16},
    // Grays
    {0xff, 0xff, 0xff},
    {0xc0, 0xc0, 0xc0},
    {0x80, 0x80, 0x80},
    {0x40, 0x40, 0x40},
    {0x00, 0x00, 0x00},
}};

QColor rgb(unsigned r, unsigned g, unsigned b)
{
    return QColor(static_cast<int>(r), static_cast<int>(g), static_cast<int>(b));
}

int paletteIndex(ColorPaletteId id) noexcept
{
    switch (sanitizeColorPalette(id)) {
    case ColorPaletteId::ClassicMaterial:
        return 0;
    case ColorPaletteId::GnomeHig:
        return 1;
    case ColorPaletteId::Scientific:
        return 2;
    case ColorPaletteId::LabOscilloscope:
        return 3;
    }
    return 0;
}

const std::array<std::array<unsigned, 3>, kColorPaletteSwatchCount> &paletteRgb(ColorPaletteId id)
{
    switch (sanitizeColorPalette(id)) {
    case ColorPaletteId::ClassicMaterial:
        return kClassicMaterialRgb;
    case ColorPaletteId::GnomeHig:
        return kGnomeRgb;
    case ColorPaletteId::Scientific:
        return kScientificRgb;
    case ColorPaletteId::LabOscilloscope:
        return kLabRgb;
    }
    return kClassicMaterialRgb;
}

const std::array<const char *, kColorPaletteColumns> &paletteHueNames(ColorPaletteId id)
{
    switch (sanitizeColorPalette(id)) {
    case ColorPaletteId::ClassicMaterial:
        return kClassicMaterialHueNames;
    case ColorPaletteId::GnomeHig:
        return kGnomeHueNames;
    case ColorPaletteId::Scientific:
        return kScientificHueNames;
    case ColorPaletteId::LabOscilloscope:
        return kLabHueNames;
    }
    return kClassicMaterialHueNames;
}

const std::array<QColor, kColorPaletteSwatchCount> &paletteStorage(ColorPaletteId id)
{
    static const std::array<std::array<QColor, kColorPaletteSwatchCount>, kColorPaletteCount> palettes =
        []() {
            std::array<std::array<QColor, kColorPaletteSwatchCount>, kColorPaletteCount> built{};
            const ColorPaletteId ids[kColorPaletteCount] = {
                ColorPaletteId::ClassicMaterial,
                ColorPaletteId::GnomeHig,
                ColorPaletteId::Scientific,
                ColorPaletteId::LabOscilloscope,
            };
            for (int p = 0; p < kColorPaletteCount; ++p) {
                const auto &rgb_table = paletteRgb(ids[p]);
                for (int i = 0; i < kColorPaletteSwatchCount; ++i) {
                    const auto &entry = rgb_table[static_cast<std::size_t>(i)];
                    built[static_cast<std::size_t>(p)][static_cast<std::size_t>(i)] =
                        rgb(entry[0], entry[1], entry[2]);
                }
            }
            return built;
        }();
    return palettes[static_cast<std::size_t>(paletteIndex(id))];
}

bool colorsEqual(const QColor &a, const QColor &b)
{
    return a.rgba() == b.rgba();
}

bool namesMatch(const QString &text, const char *name)
{
    return text.compare(QLatin1String(name), Qt::CaseInsensitive) == 0;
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

std::vector<TraceStyleListEntry> globalTraceStyleEntries(bool include_reference)
{
    std::vector<TraceStyleListEntry> entries{
        {QStringLiteral("Primary Trace"), TraceStyleSlot::Primary},
        {QStringLiteral("Secondary / Overlay Trace"), TraceStyleSlot::Overlay},
        {QStringLiteral("3rd Trace (Overlay on Re/Im)"), TraceStyleSlot::Tertiary},
    };
    if (include_reference) {
        entries.push_back({QStringLiteral("Reference Trace"), TraceStyleSlot::Reference});
    }
    return entries;
}

QColor resolvedVisibleTraceColor(const TraceStyle &style)
{
    const bool draws_line = style.connected && style.lineStyle != LineStyle::None;
    if (draws_line) {
        return style.lineColor;
    }
    return style.resolvedMarkerColor();
}

QColor matchedMarkerTraceColor(const TraceStyleSet &styles, MarkerTraceSlot slot)
{
    switch (sanitizeMarkerTraceSlot(slot)) {
    case MarkerTraceSlot::Secondary:
        return resolvedVisibleTraceColor(styles.overlay);
    case MarkerTraceSlot::Tertiary:
        return resolvedVisibleTraceColor(styles.tertiary);
    case MarkerTraceSlot::Primary:
        break;
    }
    return resolvedVisibleTraceColor(styles.primary);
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
    case PointMarkerShape::FilledCircle:
        return QStringLiteral("FilledCircle");
    }
    return QStringLiteral("None");
}

QString pointMarkerShapeUiName(PointMarkerShape shape)
{
    switch (shape) {
    case PointMarkerShape::None:
        return QStringLiteral("None");
    case PointMarkerShape::Point:
        return QStringLiteral("Point");
    case PointMarkerShape::Circle:
        return QStringLiteral("Open Circle");
    case PointMarkerShape::FilledCircle:
        return QStringLiteral("Filled Circle");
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
        {"Open Circle", PointMarkerShape::Circle},
        {"OpenCircle", PointMarkerShape::Circle},
        {"Square", PointMarkerShape::Square},
        {"Triangle", PointMarkerShape::Triangle},
        {"Cross", PointMarkerShape::Cross},
        {"Diamond", PointMarkerShape::Diamond},
        {"FilledCircle", PointMarkerShape::FilledCircle},
        {"Filled Circle", PointMarkerShape::FilledCircle},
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
    if (int_ok && value >= static_cast<int>(PointMarkerShape::None)
        && value <= static_cast<int>(PointMarkerShape::FilledCircle)) {
        if (ok != nullptr) {
            *ok = true;
        }
        return static_cast<PointMarkerShape>(value);
    }
    if (ok != nullptr) {
        *ok = false;
    }
    return PointMarkerShape::None;
}

bool pointMarkerShapeIsPlotMarker(PointMarkerShape shape) noexcept
{
    return shape != PointMarkerShape::None && shape != PointMarkerShape::Point;
}

TraceDrawMode traceDrawMode(const TraceStyle &style) noexcept
{
    const bool draws_line = style.connected && style.lineStyle != LineStyle::None;
    if (!draws_line) {
        return pointMarkerShapeIsPlotMarker(style.markerShape) ? TraceDrawMode::Markers
                                                               : TraceDrawMode::Dots;
    }
    if (style.markerShape == PointMarkerShape::None) {
        return TraceDrawMode::LinesBetweenPoints;
    }
    return TraceDrawMode::LinesAndMarkers;
}

void applyTraceQuickEdit(TraceStyle &target, TraceQuickEditField field, const TraceStyle &patch)
{
    switch (field) {
    case TraceQuickEditField::Hidden:
        target.hidden = patch.hidden;
        break;
    case TraceQuickEditField::DrawMode:
        target = applyTraceDrawMode(target, traceDrawMode(patch));
        break;
    case TraceQuickEditField::LineStyle:
        target.lineStyle = patch.lineStyle;
        break;
    case TraceQuickEditField::LineWidth:
        target.lineWidth = clampTraceLineWidth(patch.lineWidth);
        break;
    case TraceQuickEditField::MarkerShape:
        target.markerShape = patch.markerShape;
        break;
    case TraceQuickEditField::MarkerSize:
        target.markerSize = clampTraceMarkerSize(patch.markerSize);
        break;
    case TraceQuickEditField::Color:
        target.lineColor = patch.lineColor;
        target.markerColor = patch.markerColor;
        target.markerUsesLineColor = patch.markerUsesLineColor;
        break;
    }
}

bool traceStyleHasVisibleGeometry(const TraceStyle &style) noexcept
{
    if (style.hidden) {
        return false;
    }
    const bool draws_line = style.connected && style.lineStyle != LineStyle::None;
    if (draws_line) {
        return true;
    }
    if (style.markerShape != PointMarkerShape::None) {
        return true;
    }
    // Disconnected traces with marker None still draw fallback dots.
    return !style.connected;
}

TraceStyle applyTraceDrawMode(TraceStyle style, TraceDrawMode mode)
{
    const PointMarkerShape kept_marker = pointMarkerShapeIsPlotMarker(style.markerShape)
                                             ? style.markerShape
                                             : PointMarkerShape::Circle;
    switch (mode) {
    case TraceDrawMode::LinesBetweenPoints:
        style.connected = true;
        style.markerShape = PointMarkerShape::None;
        if (style.lineStyle == LineStyle::None) {
            style.lineStyle = LineStyle::Solid;
        }
        break;
    case TraceDrawMode::Dots:
        style.connected = false;
        style.markerShape = PointMarkerShape::Point;
        break;
    case TraceDrawMode::Markers:
        style.connected = false;
        style.markerShape = kept_marker;
        break;
    case TraceDrawMode::LinesAndMarkers:
        style.connected = true;
        style.markerShape = kept_marker;
        if (style.lineStyle == LineStyle::None) {
            style.lineStyle = LineStyle::Solid;
        }
        break;
    }
    return style;
}

QString traceDrawModeName(TraceDrawMode mode)
{
    switch (mode) {
    case TraceDrawMode::LinesBetweenPoints:
        return QStringLiteral("Lines between points");
    case TraceDrawMode::Dots:
        return QStringLiteral("Dots");
    case TraceDrawMode::Markers:
        return QStringLiteral("Markers");
    case TraceDrawMode::LinesAndMarkers:
        return QStringLiteral("Lines and markers");
    }
    return QStringLiteral("Lines between points");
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
        || static_cast<int>(style.markerShape) > static_cast<int>(PointMarkerShape::FilledCircle)) {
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

QString colorPaletteName(ColorPaletteId id)
{
    switch (sanitizeColorPalette(id)) {
    case ColorPaletteId::ClassicMaterial:
        return QStringLiteral("Classic Material");
    case ColorPaletteId::GnomeHig:
        return QStringLiteral("GNOME HIG");
    case ColorPaletteId::Scientific:
        return QStringLiteral("Scientific (Colorblind-Safe)");
    case ColorPaletteId::LabOscilloscope:
        return QStringLiteral("Lab / Oscilloscope");
    }
    return QStringLiteral("Classic Material");
}

QString colorPaletteKey(ColorPaletteId id)
{
    switch (sanitizeColorPalette(id)) {
    case ColorPaletteId::ClassicMaterial:
        return QStringLiteral("ClassicMaterial");
    case ColorPaletteId::GnomeHig:
        return QStringLiteral("GnomeHig");
    case ColorPaletteId::Scientific:
        return QStringLiteral("Scientific");
    case ColorPaletteId::LabOscilloscope:
        return QStringLiteral("LabOscilloscope");
    }
    return QStringLiteral("ClassicMaterial");
}

ColorPaletteId colorPaletteFromKey(const QString &key, bool *ok)
{
    const QString trimmed = key.trimmed();
    const std::pair<ColorPaletteId, const char *> entries[] = {
        {ColorPaletteId::ClassicMaterial, "ClassicMaterial"},
        {ColorPaletteId::GnomeHig, "GnomeHig"},
        {ColorPaletteId::Scientific, "Scientific"},
        {ColorPaletteId::LabOscilloscope, "LabOscilloscope"},
        {ColorPaletteId::ClassicMaterial, "Classic Material"},
        {ColorPaletteId::GnomeHig, "GNOME HIG"},
        {ColorPaletteId::Scientific, "Scientific (Colorblind-Safe)"},
        {ColorPaletteId::LabOscilloscope, "Lab / Oscilloscope"},
    };
    for (const auto &entry : entries) {
        if (namesMatch(trimmed, entry.second)) {
            if (ok != nullptr) {
                *ok = true;
            }
            return entry.first;
        }
    }
    bool int_ok = false;
    const int value = trimmed.toInt(&int_ok);
    if (int_ok && value >= static_cast<int>(ColorPaletteId::ClassicMaterial)
        && value <= static_cast<int>(ColorPaletteId::LabOscilloscope)) {
        if (ok != nullptr) {
            *ok = true;
        }
        return static_cast<ColorPaletteId>(value);
    }
    if (ok != nullptr) {
        *ok = false;
    }
    return kDefaultColorPalette;
}

ColorPaletteId sanitizeColorPalette(ColorPaletteId id) noexcept
{
    switch (id) {
    case ColorPaletteId::ClassicMaterial:
    case ColorPaletteId::GnomeHig:
    case ColorPaletteId::Scientific:
    case ColorPaletteId::LabOscilloscope:
        return id;
    }
    return kDefaultColorPalette;
}

std::array<ColorPaletteId, kColorPaletteCount> colorPaletteIds() noexcept
{
    return {ColorPaletteId::ClassicMaterial, ColorPaletteId::GnomeHig, ColorPaletteId::Scientific,
            ColorPaletteId::LabOscilloscope};
}

QColor colorPaletteSwatch(ColorPaletteId id, int column, int row)
{
    if (column < 0 || column >= kColorPaletteColumns || row < 0 || row >= kColorPaletteRows) {
        return {};
    }
    const int index = column * kColorPaletteRows + row;
    return paletteStorage(id)[static_cast<std::size_t>(index)];
}

const std::array<QColor, kColorPaletteSwatchCount> &colorPalette(ColorPaletteId id)
{
    return paletteStorage(id);
}

QString colorPaletteSwatchName(ColorPaletteId id, int column, int row)
{
    if (column < 0 || column >= kColorPaletteColumns || row < 0 || row >= kColorPaletteRows) {
        return {};
    }
    return QStringLiteral("%1 %2")
        .arg(QLatin1String(paletteHueNames(id)[static_cast<std::size_t>(column)]),
             QLatin1String(kShadeNames[static_cast<std::size_t>(row)]));
}

bool colorPaletteContains(ColorPaletteId id, const QColor &color)
{
    if (!color.isValid()) {
        return false;
    }
    for (const QColor &swatch : paletteStorage(id)) {
        if (swatch.rgb() == color.rgb()) {
            return true;
        }
    }
    return false;
}

QColor gnomeHigSwatch(int column, int row)
{
    return colorPaletteSwatch(ColorPaletteId::GnomeHig, column, row);
}

const std::array<QColor, kGnomeHigSwatchCount> &gnomeHigPalette()
{
    return colorPalette(ColorPaletteId::GnomeHig);
}

QString gnomeHigSwatchName(int column, int row)
{
    return colorPaletteSwatchName(ColorPaletteId::GnomeHig, column, row);
}

bool gnomeHigContains(const QColor &color)
{
    return colorPaletteContains(ColorPaletteId::GnomeHig, color);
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
