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

#include <QString>
#include <vector>

namespace nanovna {

struct AxisTick {
    double value = 0.0;
    QString label;
};

[[nodiscard]] double nice125Step(double raw_step);
[[nodiscard]] QString formatLinearTick(double value, double step);
[[nodiscard]] QString formatFrequencyTick(double freq_hz, double step_hz = 0.0);
[[nodiscard]] std::vector<AxisTick> generateNiceTicks(double min_value, double max_value,
                                                      int target_count,
                                                      TickKind kind = TickKind::Linear);
[[nodiscard]] double niceTickStep(double min_value, double max_value, int target_count);
[[nodiscard]] std::vector<double> generateMinorTicks(double min_value, double max_value,
                                                     const std::vector<AxisTick> &major_ticks,
                                                     int minor_ticks_per_major,
                                                     double major_step = 0.0);

}  // namespace nanovna
