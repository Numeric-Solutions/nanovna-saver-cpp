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

namespace nanovna {

inline constexpr int kMinorTicksPerMajorMin = 1;
inline constexpr int kMinorTicksPerMajorMax = 9;
inline constexpr int kMinorTicksPerMajorDefault = 4;
inline constexpr double kAxisFontSizePtMin = 7.0;
inline constexpr double kAxisFontSizePtMax = 18.0;
inline constexpr double kAxisFontSizePtDefault = 10.0;

struct AxisStyleSettings {
    bool showHorizontalGrid = true;
    bool showVerticalGrid = true;
    bool showMinorTicksX = true;
    bool showMinorTicksY = true;
    int minorTicksPerMajor = kMinorTicksPerMajorDefault;
    double axisFontSizePt = kAxisFontSizePtDefault;

    bool operator==(const AxisStyleSettings &) const = default;
};

struct ChartAxisRange {
    bool autoRangeX = true;
    double xMin = 0.0;
    double xMax = 1.0;
    bool autoRangeY = true;
    double yMin = 0.0;
    double yMax = 1.0;
    bool autoRangeRightY = true;
    double rightYMin = 0.0;
    double rightYMax = 1.0;
    bool hasRightY = false;

    bool operator==(const ChartAxisRange &) const = default;
};

[[nodiscard]] AxisStyleSettings defaultAxisStyleSettings();
[[nodiscard]] int clampMinorTicksPerMajor(int value);
[[nodiscard]] double clampAxisFontSizePt(double value);
[[nodiscard]] AxisStyleSettings sanitizeAxisStyleSettings(AxisStyleSettings settings);
[[nodiscard]] ChartAxisRange sanitizeChartAxisRange(ChartAxisRange range);

// Keep live values on axes that were not edited, and restore only the edited
// axes from the dialog-open snapshot.
[[nodiscard]] inline ChartAxisRange restoreEditedChartAxes(ChartAxisRange live, const ChartAxisRange &original,
                                                           bool restore_x, bool restore_y, bool restore_right_y)
{
    if (restore_x) {
        live.autoRangeX = original.autoRangeX;
        live.xMin = original.xMin;
        live.xMax = original.xMax;
    }
    if (restore_y) {
        live.autoRangeY = original.autoRangeY;
        live.yMin = original.yMin;
        live.yMax = original.yMax;
    }
    if (restore_right_y) {
        live.autoRangeRightY = original.autoRangeRightY;
        live.rightYMin = original.rightYMin;
        live.rightYMax = original.rightYMax;
    }
    return live;
}

}  // namespace nanovna
