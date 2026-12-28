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

#include <QColor>
#include <QString>
#include <vector>

namespace nanovna {

inline constexpr double kFrequencyMarkerSizeMin = 4.0;
inline constexpr double kFrequencyMarkerSizeMax = 18.0;
inline constexpr double kFrequencyMarkerSizeDefault = 8.0;
inline constexpr int kFrequencyMarkerPaletteCount = 6;

enum class MarkerShape {
    Triangle,
    InvertedTriangle,
    Circle,
    Square,
    Diamond,
    Cross,
};

enum class MarkerTraceSlot {
    Primary,
    Secondary,
    Tertiary,
};

struct MarkerVisualStyle {
    QColor color = QColor(0xf8, 0xe4, 0x5c);
    MarkerShape shape = MarkerShape::Triangle;
    double size = kFrequencyMarkerSizeDefault;
    bool colorCustomized = false;
    bool matchLineColor = false;

    [[nodiscard]] bool operator==(const MarkerVisualStyle &other) const;
    [[nodiscard]] bool operator!=(const MarkerVisualStyle &other) const { return !(*this == other); }
};

struct MarkerStyleEntry {
    int id = 0;
    MarkerVisualStyle style{};
    MarkerTraceSlot trace_slot = MarkerTraceSlot::Primary;
};

[[nodiscard]] QString markerShapeName(MarkerShape shape);
[[nodiscard]] MarkerShape markerShapeFromName(const QString &name, bool *ok = nullptr);
[[nodiscard]] QString markerTraceSlotName(MarkerTraceSlot slot);
[[nodiscard]] MarkerTraceSlot markerTraceSlotFromName(const QString &name, bool *ok = nullptr);

[[nodiscard]] double clampFrequencyMarkerSize(double size) noexcept;
[[nodiscard]] MarkerVisualStyle sanitizeMarkerVisualStyle(MarkerVisualStyle style,
                                                          const MarkerVisualStyle &fallback);
[[nodiscard]] MarkerTraceSlot sanitizeMarkerTraceSlot(MarkerTraceSlot slot) noexcept;

[[nodiscard]] QColor defaultFrequencyMarkerColor(ChartThemeMode mode, int index);
[[nodiscard]] MarkerVisualStyle defaultMarkerVisualStyle(ChartThemeMode mode, int index);
void retargetMarkerVisualStyleColors(MarkerVisualStyle &style, int index, ChartThemeMode from_mode,
                                     ChartThemeMode to_mode);

}  // namespace nanovna
