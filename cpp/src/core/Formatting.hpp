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
#include "core/SITools.hpp"

#include <QString>
#include <cstdint>
#include <optional>

namespace nanovna {

[[nodiscard]] QString formatFrequency(double freq_hz);
[[nodiscard]] QString formatFrequencyInputs(double freq_hz);
[[nodiscard]] QString formatFrequencyShort(double freq_hz);
[[nodiscard]] QString formatFrequencyChart(double freq_hz);
[[nodiscard]] QString formatFrequencyChart2(double freq_hz);
[[nodiscard]] QString formatFrequencySpace(double freq_hz, const Format &fmt = Format{.space_str = QStringLiteral(" ")});
[[nodiscard]] QString formatFrequencySweep(double freq_hz);
[[nodiscard]] QString formatGain(double val, bool invert = false);
[[nodiscard]] QString formatQFactor(double val, bool allow_negative = false);
[[nodiscard]] QString formatVswr(double val);
[[nodiscard]] QString formatMagnitude(double val);
[[nodiscard]] QString formatResistance(double val, bool allow_negative = false);
[[nodiscard]] QString formatCapacitance(double val, bool allow_negative = true);
[[nodiscard]] QString formatInductance(double val, bool allow_negative = true);
[[nodiscard]] QString formatGroupDelay(double val);
[[nodiscard]] QString formatPhase(double val_rad);
[[nodiscard]] QString formatComplexAdm(Complex z, bool allow_negative = false);
[[nodiscard]] QString formatComplexImp(Complex z, bool allow_negative = false);
[[nodiscard]] QString formatWavelength(double length_m);
[[nodiscard]] QString formatYAxis(double val, const QString &unit = {});
[[nodiscard]] QString frequencyPrefixHint(const QString &text);
[[nodiscard]] std::optional<double> parseFrequencyHz(const QString &freq);
[[nodiscard]] std::int64_t parseFrequency(const QString &freq);
[[nodiscard]] double parseValue(const QString &val, const QString &unit = {},
                                const Format &fmt = Format{.parse_sloppy_unit = true,
                                                           .parse_sloppy_kilo = true});

}  // namespace nanovna
