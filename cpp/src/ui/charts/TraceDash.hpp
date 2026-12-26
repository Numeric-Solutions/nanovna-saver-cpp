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
#include "ui/charts/TraceStyle.hpp"

#include <vector>

namespace nanovna {

struct DashSegment {
    PixelPoint start;
    PixelPoint end;
};

struct ClippedSegment {
    PixelPoint start;
    PixelPoint end;
    double skipped_before = 0.0;
    double skipped_after = 0.0;
    double full_length = 0.0;
    bool visible = false;
};

[[nodiscard]] ClippedSegment clipSegmentToRect(PixelPoint a, PixelPoint b, const PlotRect &rect,
                                               double margin);

// Builds visible dash segments after clipping each polyline edge to the plot
// rect. Dash phase is advanced across skipped off-screen length so the pattern
// does not restart at the clip boundary. Extreme zoom coordinates stay O(visible).
[[nodiscard]] std::vector<DashSegment> generateClippedDashes(const std::vector<PixelPoint> &pixels,
                                                            const std::vector<char> &valid,
                                                            const PlotRect &plot, LineStyle style,
                                                            double line_width);

[[nodiscard]] bool cartesianTraceNeedsFallbackDot(int finite_points, const TraceStyle &style);

void retargetTraceStyleColors(TraceStyle &style, const TraceStyle &from_defaults,
                              const TraceStyle &to_defaults);
void retargetTraceStyleSetColors(TraceStyleSet &styles, ChartThemeMode from_mode,
                                 ChartThemeMode to_mode);

}  // namespace nanovna
