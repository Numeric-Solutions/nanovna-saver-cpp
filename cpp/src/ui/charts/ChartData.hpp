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

#include "core/TDR.hpp"
#include "ui/charts/ChartTypes.hpp"

#include <cstddef>
#include <vector>

namespace nanovna {

inline constexpr double kSwrDisplayClamp = 25.0;

[[nodiscard]] std::vector<ChartPoint> logMagSeries(const std::vector<Datapoint> &data,
                                                   LogMagUnit unit, bool inverted = false);
[[nodiscard]] std::vector<ChartPoint> swrSeries(const std::vector<Datapoint> &data,
                                                double clamp_max = kSwrDisplayClamp);
[[nodiscard]] std::vector<ChartPoint> phaseSeries(const std::vector<Datapoint> &data, bool unwrap,
                                                  PhaseUnit unit);
[[nodiscard]] std::vector<ChartPoint> groupDelaySeries(const std::vector<Datapoint> &data,
                                                       bool reflective, GroupDelayUnit unit);
[[nodiscard]] std::vector<ChartPoint> realSeries(const std::vector<Datapoint> &data);
[[nodiscard]] std::vector<ChartPoint> imagSeries(const std::vector<Datapoint> &data);
[[nodiscard]] std::vector<ChartPoint> tdrSeries(const TdrResult &tdr, TdrXUnit x_unit,
                                                TdrYUnit y_unit);
[[nodiscard]] DataBounds seriesBounds(const std::vector<ChartPoint> &series, double pad_fraction = 0.05,
                                      double min_y_span = 0.0);
[[nodiscard]] int tdrFftPoints(std::size_t sweep_size, int requested_points = 4096);
[[nodiscard]] double groupDelayScale(GroupDelayUnit unit);
[[nodiscard]] double tdrXFromMeters(double length_m, double velocity_factor, TdrXUnit unit);

}  // namespace nanovna
