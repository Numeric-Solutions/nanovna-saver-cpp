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

#include "core/RFTools.hpp"

#include "core/SITools.hpp"

#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace nanovna {
namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();

bool isZero(Complex z) noexcept
{
    return z.real() == 0.0 && z.imag() == 0.0;
}

Complex infComplex() noexcept
{
    return {kInf, 0.0};
}

}  // namespace

double Datapoint::phase() const
{
    return std::arg(z());
}

double Datapoint::gain() const
{
    const double mag = std::abs(z());
    return mag > 0.0 ? 20.0 * std::log10(mag) : -kInf;
}

double Datapoint::vswr() const
{
    const double mag = std::abs(z());
    return mag < 1.0 ? (1.0 + mag) / (1.0 - mag) : kInf;
}

double Datapoint::wavelength() const
{
    return freq_hz != 0 ? kSpeedOfLight / static_cast<double>(freq_hz) : kInf;
}

Complex Datapoint::impedance(double ref_impedance) const
{
    return gammaToImpedance(z(), ref_impedance);
}

Complex Datapoint::shuntImpedance(double ref_impedance) const
{
    const Complex denom = Complex{1.0, 0.0} - z();
    if (isZero(denom)) {
        return infComplex();
    }
    return 0.5 * ref_impedance * z() / denom;
}

Complex Datapoint::seriesImpedance(double ref_impedance) const
{
    if (isZero(z())) {
        return infComplex();
    }
    return 2.0 * ref_impedance * (Complex{1.0, 0.0} - z()) / z();
}

double Datapoint::qFactor(double ref_impedance) const
{
    const Complex imp = impedance(ref_impedance);
    return imp.real() == 0.0 ? -1.0 : std::abs(imp.imag() / imp.real());
}

double Datapoint::capacitiveEquivalent(double ref_impedance) const
{
    return impedanceToCapacitance(impedance(ref_impedance),
                                  static_cast<double>(freq_hz));
}

double Datapoint::inductiveEquivalent(double ref_impedance) const
{
    return impedanceToInductance(impedance(ref_impedance),
                                 static_cast<double>(freq_hz));
}

Complex gammaToImpedance(Complex gamma, double ref_impedance)
{
    const Complex denom = gamma - Complex{1.0, 0.0};
    if (isZero(denom)) {
        return infComplex();
    }
    return ((-gamma - Complex{1.0, 0.0}) / denom) * ref_impedance;
}

double groupDelay(const std::vector<Datapoint> &data, int index)
{
    if (data.empty()) {
        return 0.0;
    }
    const int last = static_cast<int>(data.size()) - 1;
    const int idx0 = clampValue(index - 1, 0, last);
    const int idx1 = clampValue(index + 1, 0, last);
    const double delta_angle =
        data[static_cast<std::size_t>(idx1)].phase()
        - data[static_cast<std::size_t>(idx0)].phase();
    const double delta_freq =
        static_cast<double>(data[static_cast<std::size_t>(idx1)].freq_hz
                            - data[static_cast<std::size_t>(idx0)].freq_hz);
    if (delta_freq == 0.0) {
        return 0.0;
    }
    return -delta_angle / (2.0 * std::numbers::pi) / delta_freq;
}

double impedanceToCapacitance(Complex z, double freq_hz)
{
    if (freq_hz == 0.0) {
        return -kInf;
    }
    if (z.imag() == 0.0) {
        return kInf;
    }
    return -(1.0 / (freq_hz * 2.0 * std::numbers::pi * z.imag()));
}

double impedanceToInductance(Complex z, double freq_hz)
{
    if (freq_hz == 0.0) {
        return 0.0;
    }
    return z.imag() * 1.0 / (freq_hz * 2.0 * std::numbers::pi);
}

Complex impedanceToNorm(Complex z, double ref_impedance)
{
    return z / ref_impedance;
}

Complex normToImpedance(Complex z, double ref_impedance)
{
    return z * ref_impedance;
}

Complex parallelToSerial(Complex z)
{
    double z_sq_sum = z.real() * z.real() + z.imag() * z.imag();
    if (z_sq_sum == 0.0) {
        z_sq_sum = 10.0e-30;
    }
    return {z.real() * z.imag() * z.imag() / z_sq_sum,
            z.real() * z.real() * z.imag() / z_sq_sum};
}

Complex reflectionCoefficient(Complex z, double ref_impedance)
{
    const Complex denom = z + ref_impedance;
    if (isZero(denom)) {
        throw std::domain_error("reflection coefficient denominator is zero");
    }
    return (z - ref_impedance) / denom;
}

Complex serialToParallel(Complex z)
{
    const double z_sq_sum = z.real() * z.real() + z.imag() * z.imag();
    if (z.real() == 0.0 && z.imag() == 0.0) {
        return {kInf, kInf};
    }
    if (z.imag() == 0.0) {
        return {z_sq_sum / z.real(), std::copysign(kInf, z_sq_sum)};
    }
    if (z.real() == 0.0) {
        return {std::copysign(kInf, z_sq_sum), z_sq_sum / z.imag()};
    }
    return {z_sq_sum / z.real(), z_sq_sum / z.imag()};
}

std::vector<Datapoint> corrAttData(const std::vector<Datapoint> &data, double att_db)
{
    if (att_db <= 0.0) {
        return data;
    }
    const double att = std::pow(10.0, att_db / 20.0);
    std::vector<Datapoint> corrected;
    corrected.reserve(data.size());
    for (const Datapoint &dp : data) {
        const Complex z = dp.z() * att;
        corrected.push_back(Datapoint{dp.freq_hz, z.real(), z.imag()});
    }
    return corrected;
}

}  // namespace nanovna
