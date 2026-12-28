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

#pragma once

#include "ui/charts/ChartTheme.hpp"
#include "ui/charts/MarkerStyle.hpp"

#include <QColor>
#include <QString>
#include <array>
#include <vector>

namespace nanovna {

inline constexpr int kGnomeHigColumns = 9;
inline constexpr int kGnomeHigRows = 5;
inline constexpr int kGnomeHigSwatchCount = kGnomeHigColumns * kGnomeHigRows;
inline constexpr int kColorPaletteColumns = kGnomeHigColumns;
inline constexpr int kColorPaletteRows = kGnomeHigRows;
inline constexpr int kColorPaletteSwatchCount = kGnomeHigSwatchCount;
inline constexpr int kColorPaletteCount = 4;
inline constexpr int kDaqTracePaletteCount = 4;

enum class ColorPaletteId {
    ClassicMaterial,
    GnomeHig,
    Scientific,
    LabOscilloscope,
};

inline constexpr ColorPaletteId kDefaultColorPalette = ColorPaletteId::ClassicMaterial;

inline constexpr double kTraceLineWidthMin = 0.5;
inline constexpr double kTraceLineWidthMax = 6.0;
inline constexpr double kTraceLineWidthDefault = 2.0;
inline constexpr double kTraceMarkerSizeMin = 0.5;
inline constexpr double kTraceMarkerSizeMax = 12.0;
inline constexpr double kTraceMarkerSizeDefault = 5.0;

enum class LineStyle {
    Solid,
    Dashed,
    Dotted,
    None,
};

enum class PointMarkerShape {
    None,
    Point,
    Circle,
    Square,
    Triangle,
    Cross,
    Diamond,
    FilledCircle,
};

enum class TraceDrawMode {
    LinesBetweenPoints,
    Dots,
    Markers,
    LinesAndMarkers,
};

enum class TraceQuickEditField {
    Hidden,
    DrawMode,
    LineStyle,
    LineWidth,
    MarkerShape,
    MarkerSize,
    Color,
};

enum class TraceStyleSlot {
    Primary,
    Overlay,
    Tertiary,
    Reference,
};

struct TraceStyleListEntry {
    QString name;
    TraceStyleSlot slot = TraceStyleSlot::Primary;
};

struct TraceStyle {
    QColor lineColor = QColor(0x99, 0xc1, 0xf1);
    double lineWidth = kTraceLineWidthDefault;
    LineStyle lineStyle = LineStyle::Solid;
    bool connected = true;
    PointMarkerShape markerShape = PointMarkerShape::None;
    double markerSize = kTraceMarkerSizeDefault;
    QColor markerColor = QColor(0x99, 0xc1, 0xf1);
    bool markerUsesLineColor = true;
    bool hidden = false;

    [[nodiscard]] QColor resolvedMarkerColor() const;
    [[nodiscard]] bool operator==(const TraceStyle &other) const;
    [[nodiscard]] bool operator!=(const TraceStyle &other) const { return !(*this == other); }
};

struct TraceStyleSet {
    TraceStyle primary;
    TraceStyle reference;
    TraceStyle overlay;
    TraceStyle tertiary;

    [[nodiscard]] bool operator==(const TraceStyleSet &other) const;
    [[nodiscard]] bool operator!=(const TraceStyleSet &other) const { return !(*this == other); }
};

[[nodiscard]] TraceStyle &traceStyleForSlot(TraceStyleSet &styles, TraceStyleSlot slot);
[[nodiscard]] const TraceStyle &traceStyleForSlot(const TraceStyleSet &styles, TraceStyleSlot slot);
void setTraceStyleForSlot(TraceStyleSet &styles, TraceStyleSlot slot, const TraceStyle &style);
[[nodiscard]] std::vector<TraceStyleListEntry> globalTraceStyleEntries(bool include_reference = true);
[[nodiscard]] QColor resolvedVisibleTraceColor(const TraceStyle &style);
[[nodiscard]] QColor matchedMarkerTraceColor(const TraceStyleSet &styles, MarkerTraceSlot slot);

[[nodiscard]] QString lineStyleName(LineStyle style);
[[nodiscard]] LineStyle lineStyleFromName(const QString &name, bool *ok = nullptr);
[[nodiscard]] QString pointMarkerShapeName(PointMarkerShape shape);
[[nodiscard]] QString pointMarkerShapeUiName(PointMarkerShape shape);
[[nodiscard]] PointMarkerShape pointMarkerShapeFromName(const QString &name, bool *ok = nullptr);
[[nodiscard]] bool pointMarkerShapeIsPlotMarker(PointMarkerShape shape) noexcept;
[[nodiscard]] TraceDrawMode traceDrawMode(const TraceStyle &style) noexcept;
[[nodiscard]] TraceStyle applyTraceDrawMode(TraceStyle style, TraceDrawMode mode);
[[nodiscard]] QString traceDrawModeName(TraceDrawMode mode);
void applyTraceQuickEdit(TraceStyle &target, TraceQuickEditField field, const TraceStyle &patch);
[[nodiscard]] bool traceStyleHasVisibleGeometry(const TraceStyle &style) noexcept;

[[nodiscard]] double clampTraceLineWidth(double width) noexcept;
[[nodiscard]] double clampTraceMarkerSize(double size) noexcept;
[[nodiscard]] TraceStyle sanitizeTraceStyle(TraceStyle style, const TraceStyle &fallback);

[[nodiscard]] QString colorPaletteName(ColorPaletteId id);
[[nodiscard]] QString colorPaletteKey(ColorPaletteId id);
[[nodiscard]] ColorPaletteId colorPaletteFromKey(const QString &key, bool *ok = nullptr);
[[nodiscard]] ColorPaletteId sanitizeColorPalette(ColorPaletteId id) noexcept;
[[nodiscard]] std::array<ColorPaletteId, kColorPaletteCount> colorPaletteIds() noexcept;

[[nodiscard]] QColor colorPaletteSwatch(ColorPaletteId id, int column, int row);
[[nodiscard]] const std::array<QColor, kColorPaletteSwatchCount> &colorPalette(ColorPaletteId id);
[[nodiscard]] QString colorPaletteSwatchName(ColorPaletteId id, int column, int row);
[[nodiscard]] bool colorPaletteContains(ColorPaletteId id, const QColor &color);

[[nodiscard]] QColor gnomeHigSwatch(int column, int row);
[[nodiscard]] const std::array<QColor, kGnomeHigSwatchCount> &gnomeHigPalette();
[[nodiscard]] QString gnomeHigSwatchName(int column, int row);
[[nodiscard]] bool gnomeHigContains(const QColor &color);

[[nodiscard]] QColor daqPrimaryColor(ChartThemeMode mode, int index);
[[nodiscard]] QColor daqSecondaryColor(ChartThemeMode mode, int index);

[[nodiscard]] TraceStyle defaultPrimaryTraceStyle(ChartThemeMode mode);
[[nodiscard]] TraceStyle defaultReferenceTraceStyle(ChartThemeMode mode);
[[nodiscard]] TraceStyle defaultOverlayTraceStyle(ChartThemeMode mode);
[[nodiscard]] TraceStyle defaultTertiaryTraceStyle(ChartThemeMode mode);
[[nodiscard]] TraceStyleSet defaultTraceStyles(ChartThemeMode mode);

[[nodiscard]] QString colorToHex(const QColor &color);
[[nodiscard]] QColor colorFromHex(const QString &text, const QColor &fallback);

// Pixel-space dash lengths for a given line style and width. Empty means a
// continuous stroke (Solid) or no stroke (None).
[[nodiscard]] std::vector<double> lineDashPattern(LineStyle style, double line_width);

}  // namespace nanovna
