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
#include <vector>

namespace nanovna {

enum class TdrWindow {
    Hanning,
    Blackman,
    Kaiser0,
    Kaiser6,
    Kaiser13,
    Kaiser100,
};

enum class TdrFormat {
    MagZLowpass,
    S11Lowpass,
    VswrLowpass,
    ReflLowpass,
    ReflBandpass,
};

struct TdrResult {
    QString window_name;
    QString format_name;
    double velocity_factor = 0.66;
    int fft_points = 256;
    double step_size_hz = 0.0;
    double window_correction = 0.0;
    std::vector<Complex> s11_lowpass_hermitian;
    std::vector<double> window_coefficients;
    std::vector<Complex> windowed_s11;
    std::vector<Complex> windowed_s11_padded;
    std::vector<Complex> ifft;
    std::vector<double> ifft_magnitude;
    std::vector<double> step_response;
    std::vector<Complex> step_response_raw;
    std::vector<double> distance_axis_m;
    int index_peak = 0;
    double cable_length_m = 0.0;
};

[[nodiscard]] TdrWindow tdrWindowFromName(const QString &name);
[[nodiscard]] TdrFormat tdrFormatFromName(const QString &name);
[[nodiscard]] QString tdrWindowName(TdrWindow window);
[[nodiscard]] std::vector<double> tdrWindowCoefficients(TdrWindow window, int length);
[[nodiscard]] double tdrWindowCorrection(TdrWindow window, int length);
[[nodiscard]] double kaiserCorrection(int length, double beta);
[[nodiscard]] int numpyArgmaxComplex(const std::vector<Complex> &values);

[[nodiscard]] TdrResult computeTdrLowpass(const std::vector<Datapoint> &s11,
                                          double velocity_factor,
                                          TdrWindow window,
                                          int fft_points,
                                          TdrFormat format);
[[nodiscard]] TdrResult computeTdrBandpass(const std::vector<Datapoint> &s11,
                                           double velocity_factor,
                                           TdrWindow window,
                                           int fft_points,
                                           TdrFormat format);

}  // namespace nanovna
