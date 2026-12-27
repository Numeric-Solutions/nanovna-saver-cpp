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
#include "ui/charts/MarkerStyle.hpp"

#include <cstdint>
#include <vector>

namespace nanovna {

inline constexpr double kMarkerHitRadiusPx = 12.0;
inline constexpr double kRubberBandThresholdPx = 6.0;
inline constexpr double kMarkerTraceHysteresisPx = 6.0;
inline constexpr double kMarkerDragThresholdPx = 4.0;

struct MarkerAnchorSample {
    int id = 0;
    bool visible = false;
    bool drawable = false;
    PixelPoint pixel{};
};

struct MarkerHit {
    bool valid = false;
    int id = 0;
    double pixel_x = 0.0;
    double pixel_y = 0.0;
    double pixel_distance = 0.0;
};

struct TraceSlotSample {
    MarkerTraceSlot slot = MarkerTraceSlot::Primary;
    bool visible = false;
    double pixel_y = 0.0;
};

[[nodiscard]] MarkerHit hitTestVisibleMarkers(const std::vector<MarkerAnchorSample> &samples,
                                              double pixel_x, double pixel_y,
                                              double radius_px = kMarkerHitRadiusPx);

[[nodiscard]] MarkerTraceSlot resolveVisibleMarkerSlot(MarkerTraceSlot requested, bool primary_visible,
                                                       bool secondary_visible, bool tertiary_visible);

[[nodiscard]] MarkerTraceSlot nearestTraceSlot(const std::vector<TraceSlotSample> &traces, double pixel_y,
                                               MarkerTraceSlot current,
                                               double hysteresis_px = kMarkerTraceHysteresisPx);

[[nodiscard]] bool rubberBandExceedsThreshold(double x1, double y1, double x2, double y2,
                                              double threshold_px = kRubberBandThresholdPx);

[[nodiscard]] std::int64_t snapFrequencyHz(const std::vector<Datapoint> &data, double freq_hz);

}  // namespace nanovna
