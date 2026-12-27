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

inline constexpr double kTraceContextHitRadiusPx = 9.0;

struct TraceHitPolyline {
    TraceStyleSlot slot = TraceStyleSlot::Primary;
    bool visible = true;
    bool connected = true;
    std::vector<PixelPoint> pixels;
    std::vector<char> valid;
};

struct TraceContextHit {
    bool valid = false;
    TraceStyleSlot slot = TraceStyleSlot::Primary;
    double pixel_distance = 0.0;
};

[[nodiscard]] double polylineHitDistancePx(const std::vector<PixelPoint> &pixels,
                                           const std::vector<char> &valid, bool connected,
                                           double pixel_x, double pixel_y,
                                           const PlotRect *clip_plot = nullptr);

[[nodiscard]] TraceContextHit hitTestVisibleTraces(const std::vector<TraceHitPolyline> &traces,
                                                   double pixel_x, double pixel_y,
                                                   double radius_px = kTraceContextHitRadiusPx,
                                                   const PlotRect *clip_plot = nullptr);

}  // namespace nanovna
