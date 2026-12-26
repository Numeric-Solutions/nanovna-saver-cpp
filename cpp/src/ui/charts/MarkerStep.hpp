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

#include "core/RFTools.hpp"
#include "ui/charts/MarkerModel.hpp"

#include <cstdint>
#include <vector>

namespace nanovna {

inline constexpr int kMarkerStepFinePercent = 1;
inline constexpr int kMarkerStepCoarsePercent = 5;

struct SweepFrequencySpan {
    bool valid = false;
    std::int64_t min_hz = 0;
    std::int64_t max_hz = 0;
};

[[nodiscard]] SweepFrequencySpan sweepFrequencySpan(const std::vector<Datapoint> &sweep,
                                                    std::int64_t fallback_min_hz,
                                                    std::int64_t fallback_max_hz);
[[nodiscard]] std::int64_t markerStepHz(std::int64_t min_freq_hz, std::int64_t max_freq_hz,
                                        int percent);
[[nodiscard]] std::int64_t clampMarkerFrequency(std::int64_t freq_hz, std::int64_t min_freq_hz,
                                                std::int64_t max_freq_hz);
[[nodiscard]] std::int64_t stepMarkerFrequency(std::int64_t freq_hz, std::int64_t min_freq_hz,
                                               std::int64_t max_freq_hz, int percent, int direction);
[[nodiscard]] int defaultActiveMarkerId(const MarkerModel &markers);
bool stepActiveMarker(MarkerModel *markers, int active_id, std::int64_t min_freq_hz,
                      std::int64_t max_freq_hz, int percent, int direction);
bool stepEnabledMarkers(MarkerModel *markers, std::int64_t min_freq_hz, std::int64_t max_freq_hz,
                        int percent, int direction);

}  // namespace nanovna
