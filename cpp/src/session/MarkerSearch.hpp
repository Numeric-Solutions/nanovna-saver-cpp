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

#include <QString>
#include <cstdint>
#include <optional>
#include <vector>

namespace nanovna {

enum class MarkerPeakKind {
    MinS11,
    MaxS21,
    MinSwr,
};

struct MarkerReadout {
    bool valid = false;
    std::int64_t freq_hz = 0;
    double s11_gain_db = 0.0;
    double s11_phase_rad = 0.0;
    double vswr = 0.0;
    Complex impedance{};
    double s21_gain_db = 0.0;
    double s21_phase_rad = 0.0;
    bool has_s21 = false;
};

[[nodiscard]] std::optional<std::int64_t> findPeakFrequency(const std::vector<Datapoint> &s11,
                                                            const std::vector<Datapoint> &s21,
                                                            MarkerPeakKind kind);
[[nodiscard]] MarkerReadout markerReadout(const std::vector<Datapoint> &s11,
                                          const std::vector<Datapoint> &s21, std::int64_t freq_hz);
[[nodiscard]] QString formatMarkerReadout(const QString &name, const MarkerReadout &readout);
[[nodiscard]] QString formatMarkerDelta(const MarkerDelta &s11_delta, const MarkerDelta &s21_delta);

}  // namespace nanovna
