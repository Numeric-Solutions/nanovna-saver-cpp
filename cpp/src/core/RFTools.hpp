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

#include <complex>
#include <cstdint>
#include <vector>

namespace nanovna {

using Complex = std::complex<double>;

inline constexpr double kSpeedOfLight = 299792458.0;
inline constexpr double kDefaultRefImpedance = 50.0;

struct Datapoint {
    std::int64_t freq_hz = 0;
    double re = 0.0;
    double im = 0.0;

    [[nodiscard]] Complex z() const noexcept { return {re, im}; }
    [[nodiscard]] double phase() const;
    [[nodiscard]] double gain() const;
    [[nodiscard]] double vswr() const;
    [[nodiscard]] double wavelength() const;
    [[nodiscard]] Complex impedance(double ref_impedance = kDefaultRefImpedance) const;
    [[nodiscard]] Complex shuntImpedance(double ref_impedance = kDefaultRefImpedance) const;
    [[nodiscard]] Complex seriesImpedance(double ref_impedance = kDefaultRefImpedance) const;
    [[nodiscard]] double qFactor(double ref_impedance = kDefaultRefImpedance) const;
    [[nodiscard]] double capacitiveEquivalent(double ref_impedance = kDefaultRefImpedance) const;
    [[nodiscard]] double inductiveEquivalent(double ref_impedance = kDefaultRefImpedance) const;
};

[[nodiscard]] Complex gammaToImpedance(Complex gamma,
                                       double ref_impedance = kDefaultRefImpedance);
[[nodiscard]] double groupDelay(const std::vector<Datapoint> &data, int index);
[[nodiscard]] double impedanceToCapacitance(Complex z, double freq_hz);
[[nodiscard]] double impedanceToInductance(Complex z, double freq_hz);
[[nodiscard]] Complex impedanceToNorm(Complex z, double ref_impedance = kDefaultRefImpedance);
[[nodiscard]] Complex normToImpedance(Complex z, double ref_impedance = kDefaultRefImpedance);
[[nodiscard]] Complex parallelToSerial(Complex z);
[[nodiscard]] Complex reflectionCoefficient(Complex z,
                                            double ref_impedance = kDefaultRefImpedance);
[[nodiscard]] Complex serialToParallel(Complex z);
[[nodiscard]] std::vector<Datapoint> corrAttData(const std::vector<Datapoint> &data,
                                                 double att_db);

}  // namespace nanovna
