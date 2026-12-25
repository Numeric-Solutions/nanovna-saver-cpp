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

#include <utility>
#include <vector>

namespace nanovna {

[[nodiscard]] std::vector<int> zeroCrossings(const std::vector<double> &data);
[[nodiscard]] std::vector<int> maxima(const std::vector<double> &data, double threshold = 0.0);
[[nodiscard]] std::vector<int> minima(const std::vector<double> &data, double threshold = 0.0);
[[nodiscard]] int centerFromIdx(const std::vector<double> &gains, int idx, double delta = 3.0);
[[nodiscard]] int cutOffLeft(const std::vector<double> &gains, int idx, double peak_gain,
                             double attn = 3.0);
[[nodiscard]] int cutOffRight(const std::vector<double> &gains, int idx, double peak_gain,
                              double attn = 3.0);
[[nodiscard]] std::pair<int, int> dipCutOffs(const std::vector<double> &gains, double peak_gain,
                                             double attn = 3.0);
[[nodiscard]] std::pair<double, double> calculateRolloff(const std::vector<Datapoint> &s21,
                                                         int idx_1, int idx_2);

}  // namespace nanovna
