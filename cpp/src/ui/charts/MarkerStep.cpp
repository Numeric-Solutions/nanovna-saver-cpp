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

#include "ui/charts/MarkerStep.hpp"

#include <algorithm>
#include <limits>

namespace nanovna {
namespace {

std::int64_t percentOfSpan(std::int64_t span_hz, int percent)
{
    if (span_hz <= 0 || percent <= 0) {
        return 0;
    }
    const auto pct = static_cast<std::int64_t>(percent);
    const std::int64_t whole = span_hz / 100;
    const std::int64_t remain = span_hz % 100;
    if (whole > 0 && pct > (std::numeric_limits<std::int64_t>::max() / whole)) {
        return std::numeric_limits<std::int64_t>::max();
    }
    const std::int64_t stepped = whole * pct + (remain * pct) / 100;
    return stepped < 1 ? 1 : stepped;
}

}  // namespace

SweepFrequencySpan sweepFrequencySpan(const std::vector<Datapoint> &sweep,
                                      std::int64_t fallback_min_hz, std::int64_t fallback_max_hz)
{
    SweepFrequencySpan span;
    if (!sweep.empty()) {
        span.min_hz = sweep.front().freq_hz;
        span.max_hz = sweep.front().freq_hz;
        for (const Datapoint &point : sweep) {
            span.min_hz = std::min(span.min_hz, point.freq_hz);
            span.max_hz = std::max(span.max_hz, point.freq_hz);
        }
        span.valid = span.max_hz >= span.min_hz && span.min_hz > 0;
        return span;
    }
    if (fallback_min_hz > 0 && fallback_max_hz >= fallback_min_hz) {
        span.valid = true;
        span.min_hz = fallback_min_hz;
        span.max_hz = fallback_max_hz;
    }
    return span;
}

std::int64_t markerStepHz(std::int64_t min_freq_hz, std::int64_t max_freq_hz, int percent)
{
    if (min_freq_hz <= 0 || max_freq_hz < min_freq_hz) {
        return 0;
    }
    return percentOfSpan(max_freq_hz - min_freq_hz, percent);
}

std::int64_t clampMarkerFrequency(std::int64_t freq_hz, std::int64_t min_freq_hz,
                                  std::int64_t max_freq_hz)
{
    if (min_freq_hz <= 0 || max_freq_hz < min_freq_hz) {
        return freq_hz;
    }
    if (freq_hz < min_freq_hz) {
        return min_freq_hz;
    }
    if (freq_hz > max_freq_hz) {
        return max_freq_hz;
    }
    return freq_hz;
}

std::int64_t stepMarkerFrequency(std::int64_t freq_hz, std::int64_t min_freq_hz,
                                 std::int64_t max_freq_hz, int percent, int direction)
{
    const std::int64_t step = markerStepHz(min_freq_hz, max_freq_hz, percent);
    if (step <= 0 || direction == 0) {
        return freq_hz;
    }
    std::int64_t next = freq_hz;
    if (direction > 0) {
        if (freq_hz > std::numeric_limits<std::int64_t>::max() - step) {
            next = std::numeric_limits<std::int64_t>::max();
        } else {
            next = freq_hz + step;
        }
    } else if (freq_hz < std::numeric_limits<std::int64_t>::min() + step) {
        next = std::numeric_limits<std::int64_t>::min();
    } else {
        next = freq_hz - step;
    }
    return clampMarkerFrequency(next, min_freq_hz, max_freq_hz);
}

int defaultActiveMarkerId(const MarkerModel &markers)
{
    const auto &list = markers.markers();
    if (list.empty()) {
        return 0;
    }
    for (const ChartMarker &marker : list) {
        if (marker.visible) {
            return marker.id;
        }
    }
    return list.front().id;
}

bool stepActiveMarker(MarkerModel *markers, int active_id, std::int64_t min_freq_hz,
                      std::int64_t max_freq_hz, int percent, int direction)
{
    if (markers == nullptr) {
        return false;
    }
    const auto marker = markers->marker(active_id);
    if (!marker.has_value()) {
        return false;
    }
    const std::int64_t next =
        stepMarkerFrequency(marker->freq_hz, min_freq_hz, max_freq_hz, percent, direction);
    if (next == marker->freq_hz) {
        return false;
    }
    markers->setFrequency(active_id, next);
    return true;
}

bool stepEnabledMarkers(MarkerModel *markers, std::int64_t min_freq_hz, std::int64_t max_freq_hz,
                        int percent, int direction)
{
    if (markers == nullptr) {
        return false;
    }
    bool changed = false;
    const auto snapshot = markers->markers();
    for (const ChartMarker &marker : snapshot) {
        if (!marker.visible) {
            continue;
        }
        const std::int64_t next =
            stepMarkerFrequency(marker.freq_hz, min_freq_hz, max_freq_hz, percent, direction);
        if (next != marker.freq_hz) {
            markers->setFrequency(marker.id, next);
            changed = true;
        }
    }
    return changed;
}

}  // namespace nanovna
