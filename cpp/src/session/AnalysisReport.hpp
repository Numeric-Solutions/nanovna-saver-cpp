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

#include <QString>
#include <cstdint>
#include <vector>

namespace nanovna {

enum class AnalysisKind {
    PeakSearch,
    BandPass,
    BandStop,
    LowPass,
    HighPass,
    Vswr,
    Resonance,
    CableLoss,
};

[[nodiscard]] QString analysisKindName(AnalysisKind kind);
[[nodiscard]] QString runAnalysis(AnalysisKind kind, const std::vector<Datapoint> &s11,
                                  const std::vector<Datapoint> &s21, std::int64_t marker_freq_hz);

}  // namespace nanovna
