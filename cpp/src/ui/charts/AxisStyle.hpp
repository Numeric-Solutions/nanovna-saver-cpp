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

    bool operator==(const ChartAxisRange &) const = default;
};

struct ChartAxisSettings {
    AxisStyleSettings style{};
    ChartAxisRange range{};

    bool operator==(const ChartAxisSettings &) const = default;
};

[[nodiscard]] AxisStyleSettings defaultAxisStyleSettings();
[[nodiscard]] int clampMinorTicksPerMajor(int value);
[[nodiscard]] double clampAxisFontSizePt(double value);
[[nodiscard]] AxisStyleSettings sanitizeAxisStyleSettings(AxisStyleSettings settings);
[[nodiscard]] ChartAxisRange sanitizeChartAxisRange(ChartAxisRange range);

}  // namespace nanovna
