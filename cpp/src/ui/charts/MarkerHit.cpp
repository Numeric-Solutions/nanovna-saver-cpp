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

#include "ui/charts/MarkerHit.hpp"

#include "ui/charts/MarkerModel.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace nanovna {

MarkerHit hitTestVisibleMarkers(const std::vector<MarkerAnchorSample> &samples, double pixel_x,
                                double pixel_y, double radius_px)
{
    MarkerHit hit;
    if (!std::isfinite(pixel_x) || !std::isfinite(pixel_y) || !std::isfinite(radius_px) || radius_px < 0.0) {
        return hit;
    }
    double best = std::numeric_limits<double>::infinity();
    for (const MarkerAnchorSample &sample : samples) {
        if (!sample.visible || !sample.drawable) {
            continue;
        }
        if (!std::isfinite(sample.pixel.x) || !std::isfinite(sample.pixel.y)) {
            continue;
        }
        const double dist = std::hypot(sample.pixel.x - pixel_x, sample.pixel.y - pixel_y);
        if (dist <= radius_px && dist <= best) {
            best = dist;
            hit.valid = true;
            hit.id = sample.id;
            hit.pixel_x = sample.pixel.x;
            hit.pixel_y = sample.pixel.y;
            hit.pixel_distance = dist;
        }
    }
    return hit;
}

MarkerTraceSlot resolveVisibleMarkerSlot(MarkerTraceSlot requested, bool primary_visible,
                                         bool secondary_visible, bool tertiary_visible)
{
    const MarkerTraceSlot slot = sanitizeMarkerTraceSlot(requested);
    if (slot == MarkerTraceSlot::Tertiary && tertiary_visible) {
        return MarkerTraceSlot::Tertiary;
    }
    if (slot == MarkerTraceSlot::Secondary && secondary_visible) {
        return MarkerTraceSlot::Secondary;
    }
    if (primary_visible) {
        return MarkerTraceSlot::Primary;
    }
    if (secondary_visible) {
        return MarkerTraceSlot::Secondary;
    }
    if (tertiary_visible) {
        return MarkerTraceSlot::Tertiary;
    }
    return slot;
}

MarkerTraceSlot nearestTraceSlot(const std::vector<TraceSlotSample> &traces, double pixel_y,
                                 MarkerTraceSlot current, double hysteresis_px)
{
    MarkerTraceSlot best_slot = sanitizeMarkerTraceSlot(current);
    double best = std::numeric_limits<double>::infinity();
    double current_dist = std::numeric_limits<double>::infinity();
    bool have_visible = false;
    for (const TraceSlotSample &trace : traces) {
        if (!trace.visible || !std::isfinite(trace.pixel_y)) {
            continue;
        }
        have_visible = true;
        const double dist = std::abs(trace.pixel_y - pixel_y);
        if (trace.slot == current) {
            current_dist = dist;
        }
        if (dist < best) {
            best = dist;
            best_slot = trace.slot;
        }
    }
    if (!have_visible) {
        return sanitizeMarkerTraceSlot(current);
    }
    if (std::isfinite(current_dist) && best_slot != current
        && current_dist <= best + std::max(0.0, hysteresis_px)) {
        return sanitizeMarkerTraceSlot(current);
    }
    return best_slot;
}

bool rubberBandExceedsThreshold(double x1, double y1, double x2, double y2, double threshold_px)
{
    if (!std::isfinite(x1) || !std::isfinite(y1) || !std::isfinite(x2) || !std::isfinite(y2)
        || !std::isfinite(threshold_px)) {
        return false;
    }
    return std::abs(x2 - x1) >= threshold_px && std::abs(y2 - y1) >= threshold_px;
}

std::int64_t snapFrequencyHz(const std::vector<Datapoint> &data, double freq_hz)
{
    if (data.empty() || !std::isfinite(freq_hz)) {
        return 0;
    }
    const auto rounded = static_cast<std::int64_t>(std::llround(freq_hz));
    const int index = MarkerModel::nearestIndex(data, rounded);
    if (index < 0 || static_cast<std::size_t>(index) >= data.size()) {
        return data.front().freq_hz;
    }
    return data[static_cast<std::size_t>(index)].freq_hz;
}

}  // namespace nanovna
