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

#include "ui/charts/ChartTypes.hpp"

namespace nanovna {

enum class AxisRegion {
    None,
    XAxisLower,
    XAxisMiddle,
    XAxisUpper,
    YAxisLower,
    YAxisMiddle,
    YAxisUpper,
    YRightAxisLower,
    YRightAxisMiddle,
    YRightAxisUpper,
};

enum class AxisDragZone {
    Lower,
    Middle,
    Upper,
};

struct AxisLimits {
    double min = 0.0;
    double max = 1.0;
};

[[nodiscard]] bool axisRegionIsX(AxisRegion region) noexcept;
[[nodiscard]] bool axisRegionIsY(AxisRegion region) noexcept;
[[nodiscard]] bool axisRegionIsYLeft(AxisRegion region) noexcept;
[[nodiscard]] bool axisRegionIsYRight(AxisRegion region) noexcept;
[[nodiscard]] AxisDragZone axisRegionZone(AxisRegion region) noexcept;

// Hit-test the JMP 3-zone axes around a Cartesian plot rectangle.
// X-axis: y >= plotBottom and plotLeft <= x <= plotRight, split into equal thirds.
// Left Y-axis: x <= plotLeft and plotTop <= y <= plotBottom, split into equal thirds
//         (Lower = bottom third, Upper = top third).
// Right Y-axis (when right_y_active): x >= plotRight and plotTop <= y <= plotBottom.
// Points inside the plot or outside the widget return None.
[[nodiscard]] AxisRegion hitTestAxisRegion(double x, double y, double plot_left, double plot_top,
                                           double plot_width, double plot_height, double widget_width,
                                           double widget_height, bool right_y_active = false);

// pixel_delta is movement toward increasing data (X: +dx, Y: -dy).
// SAS JMP data-pull: every zone moves the data with the cursor.
// Middle pans while preserving span.
// Lower keeps max anchored: +pixel_delta lowers min (data follows right/up);
// -pixel_delta raises min. Upper keeps min anchored: -pixel_delta raises max
// (data follows left/down); +pixel_delta lowers max.
[[nodiscard]] AxisLimits applyAxisZoneDrag(double min0, double max0, AxisDragZone zone,
                                           double pixel_delta, double axis_pixel_length,
                                           double min_span = kMinPositiveSpan,
                                           double max_span = 1.0e18);

}  // namespace nanovna
