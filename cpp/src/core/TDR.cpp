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

#include "core/TDR.hpp"

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
#include <pocketfft_hdronly.h>
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace nanovna {
namespace {

std::vector<Complex> fftShift(const std::vector<Complex> &in)
{
    const auto n = in.size();
    std::vector<Complex> out(n);
    if (n == 0) {
        return out;
    }
    const auto shift = n / 2;
    for (std::size_t i = 0; i < n; ++i) {
        out[i] = in[(i + n - shift) % n];
    }
    return out;
}

std::vector<Complex> ifftShift(const std::vector<Complex> &in)
{
    const auto n = in.size();
    std::vector<Complex> out(n);
    if (n == 0) {
        return out;
    }
    const auto shift = n / 2;
    for (std::size_t i = 0; i < n; ++i) {
        out[i] = in[(i + shift) % n];
    }
    return out;
}

std::vector<Complex> inverseFft(const std::vector<Complex> &in)
{
    std::vector<Complex> out(in.size());
    if (in.empty()) {
        return out;
    }
    const pocketfft::shape_t shape{in.size()};
    const pocketfft::stride_t stride{static_cast<std::ptrdiff_t>(sizeof(Complex))};
    const pocketfft::shape_t axes{0};
    pocketfft::c2c(shape, stride, stride, axes, pocketfft::BACKWARD, in.data(),
                   out.data(), 1.0 / static_cast<double>(in.size()));
    return out;
}

std::vector<Complex> convolveFull(const std::vector<Complex> &a,
                                  const std::vector<Complex> &b)
{
    if (a.empty() || b.empty()) {
        return {};
    }
    std::vector<Complex> out(a.size() + b.size() - 1);
    for (std::size_t i = 0; i < a.size(); ++i) {
        for (std::size_t j = 0; j < b.size(); ++j) {
            out[i + j] += a[i] * b[j];
        }
    }
    return out;
}

double kaiserBeta(TdrWindow window)
{
    switch (window) {
    case TdrWindow::Kaiser0:
        return 0.0;
    case TdrWindow::Kaiser6:
        return 6.0;
    case TdrWindow::Kaiser13:
        return 13.0;
    case TdrWindow::Kaiser100:
        return 100.0;
    default:
        return 0.0;
    }
}

}  // namespace

TdrWindow tdrWindowFromName(const QString &name)
{
    if (name.startsWith(QStringLiteral("Hanning"))) {
        return TdrWindow::Hanning;
    }
    if (name.startsWith(QStringLiteral("Blackman"))) {
        return TdrWindow::Blackman;
    }
    if (name.startsWith(QStringLiteral("Minimal"))) {
        return TdrWindow::Kaiser0;
    }
    if (name.startsWith(QStringLiteral("Normal"))) {
        return TdrWindow::Kaiser6;
    }
    if (name.startsWith(QStringLiteral("Strong"))) {
        return TdrWindow::Kaiser13;
    }
    if (name.startsWith(QStringLiteral("Maximal"))) {
        return TdrWindow::Kaiser100;
    }
    throw std::invalid_argument("unknown TDR window");
}

TdrFormat tdrFormatFromName(const QString &name)
{
    if (name == QLatin1String("|Z| (lowpass)")) {
        return TdrFormat::MagZLowpass;
    }
    if (name == QLatin1String("S11 (lowpass)")) {
        return TdrFormat::S11Lowpass;
    }
    if (name == QLatin1String("VSWR (lowpass)")) {
        return TdrFormat::VswrLowpass;
    }
    if (name == QLatin1String("Refl (lowpass)")) {
        return TdrFormat::ReflLowpass;
    }
    if (name == QLatin1String("Refl (bandpass)")) {
        return TdrFormat::ReflBandpass;
    }
    throw std::invalid_argument("unknown TDR format");
}

QString tdrWindowName(TdrWindow window)
{
    switch (window) {
    case TdrWindow::Hanning:
        return QStringLiteral("Hanning");
    case TdrWindow::Blackman:
        return QStringLiteral("Blackman");
    case TdrWindow::Kaiser0:
        return QStringLiteral("Minimal (Kaiser, β=0)");
    case TdrWindow::Kaiser6:
        return QStringLiteral("Normal  (Kaiser, β=6)");
    case TdrWindow::Kaiser13:
        return QStringLiteral("Strong  (Kaiser, β=13)");
    case TdrWindow::Kaiser100:
        return QStringLiteral("Maximal (Kaiser, β=100)");
    }
    return {};
}

std::vector<double> tdrWindowCoefficients(TdrWindow window, int length)
{
    std::vector<double> w(static_cast<std::size_t>(length), 1.0);
    if (length <= 1) {
        return w;
    }
    const double m = static_cast<double>(length - 1);
    if (window == TdrWindow::Hanning) {
        for (int n = 0; n < length; ++n) {
            w[static_cast<std::size_t>(n)] =
                0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * n / m);
        }
        return w;
    }
    if (window == TdrWindow::Blackman) {
        for (int n = 0; n < length; ++n) {
            const double x = 2.0 * std::numbers::pi * n / m;
            w[static_cast<std::size_t>(n)] =
                0.42 - 0.5 * std::cos(x) + 0.08 * std::cos(2.0 * x);
        }
        return w;
    }
    const double beta = kaiserBeta(window);
    const double alpha = m / 2.0;
    const double i0_beta = std::cyl_bessel_i(0.0, beta);
    for (int n = 0; n < length; ++n) {
        const double r = (static_cast<double>(n) - alpha) / alpha;
        w[static_cast<std::size_t>(n)] =
            std::cyl_bessel_i(0.0, beta * std::sqrt(std::max(0.0, 1.0 - r * r))) / i0_beta;
    }
    return w;
}

double kaiserCorrection(int length, double beta)
{
    const auto window = tdrWindowCoefficients(
        beta == 0.0 ? TdrWindow::Kaiser0
                    : (beta == 6.0 ? TdrWindow::Kaiser6
                                   : (beta == 13.0 ? TdrWindow::Kaiser13
                                                   : TdrWindow::Kaiser100)),
        length);
    double sum = 0.0;
    if (beta != 0.0 && beta != 6.0 && beta != 13.0 && beta != 100.0) {
        const auto custom = [&]() {
            std::vector<double> w(static_cast<std::size_t>(length), 1.0);
            if (length <= 1) {
                return w;
            }
            const double m = static_cast<double>(length - 1);
            const double alpha = m / 2.0;
            const double i0_beta = std::cyl_bessel_i(0.0, beta);
            for (int n = 0; n < length; ++n) {
                const double r = (static_cast<double>(n) - alpha) / alpha;
                w[static_cast<std::size_t>(n)] =
                    std::cyl_bessel_i(0.0, beta * std::sqrt(std::max(0.0, 1.0 - r * r)))
                    / i0_beta;
            }
            return w;
        }();
        for (double v : custom) {
            sum += v;
        }
        return sum;
    }
    for (double v : window) {
        sum += v;
    }
    return sum;
}

double tdrWindowCorrection(TdrWindow window, int length)
{
    if (window == TdrWindow::Hanning) {
        return static_cast<double>(length) / 2.0;
    }
    if (window == TdrWindow::Blackman) {
        return static_cast<double>(length) / (1.0 / 0.42);
    }
    return kaiserCorrection(length, kaiserBeta(window));
}

int numpyArgmaxComplex(const std::vector<Complex> &values)
{
    if (values.empty()) {
        return 0;
    }
    int best = 0;
    for (int i = 1; i < static_cast<int>(values.size()); ++i) {
        const Complex &a = values[static_cast<std::size_t>(best)];
        const Complex &b = values[static_cast<std::size_t>(i)];
        if (b.real() > a.real() || (b.real() == a.real() && b.imag() > a.imag())) {
            best = i;
        }
    }
    return best;
}

TdrResult computeTdrLowpass(const std::vector<Datapoint> &s11,
                            double velocity_factor,
                            TdrWindow window,
                            int fft_points,
                            TdrFormat format)
{
    if (s11.size() < 2) {
        throw std::invalid_argument("TDR requires at least two S11 points");
    }
    TdrResult result;
    result.window_name = tdrWindowName(window);
    result.velocity_factor = velocity_factor;
    result.fft_points = fft_points;
    result.step_size_hz =
        static_cast<double>(s11[1].freq_hz - s11[0].freq_hz);
    if (result.step_size_hz == 0.0) {
        throw std::invalid_argument("Cannot compute cable length at 0 span");
    }

    std::vector<Complex> spectrum;
    spectrum.reserve(s11.size());
    for (const Datapoint &dp : s11) {
        spectrum.push_back(dp.z());
    }
    std::vector<Complex> hermitian = spectrum;
    for (std::size_t i = spectrum.size() - 1; i > 0; --i) {
        hermitian.push_back(std::conj(spectrum[i]));
    }
    result.s11_lowpass_hermitian = fftShift(hermitian);

    result.window_coefficients =
        tdrWindowCoefficients(window, static_cast<int>(result.s11_lowpass_hermitian.size()));
    result.window_correction =
        tdrWindowCorrection(window, static_cast<int>(result.s11_lowpass_hermitian.size()));
    result.windowed_s11.resize(result.s11_lowpass_hermitian.size());
    for (std::size_t i = 0; i < result.windowed_s11.size(); ++i) {
        result.windowed_s11[i] =
            result.s11_lowpass_hermitian[i] * result.window_coefficients[i];
    }

    const int pad_points =
        (fft_points - static_cast<int>(result.windowed_s11.size())) / 2;
    std::vector<Complex> padded(
        static_cast<std::size_t>(pad_points + 1), Complex{});
    padded.insert(padded.end(), result.windowed_s11.begin(), result.windowed_s11.end());
    padded.insert(padded.end(), static_cast<std::size_t>(pad_points), Complex{});
    result.windowed_s11_padded = ifftShift(padded);

    result.ifft = inverseFft(result.windowed_s11_padded);
    result.ifft_magnitude.resize(result.ifft.size());
    for (std::size_t i = 0; i < result.ifft.size(); ++i) {
        result.ifft_magnitude[i] = std::abs(result.ifft[i]);
    }

    std::vector<Complex> step(static_cast<std::size_t>(fft_points), Complex{1.0, 0.0});
    std::vector<Complex> step_response = convolveFull(result.ifft, step);
    std::vector<Complex> reversed = result.ifft;
    std::reverse(reversed.begin(), reversed.end());
    const std::vector<Complex> step_response_rev = convolveFull(reversed, step);
    for (std::size_t i = 0; i < step_response.size(); ++i) {
        step_response[i] += step_response_rev[i];
    }
    result.step_response_raw.assign(
        step_response.begin(),
        step_response.begin() + std::min(step_response.size(),
                                         static_cast<std::size_t>(fft_points)));

    std::vector<Complex> step_z(step_response.size());
    for (std::size_t i = 0; i < step_response.size(); ++i) {
        step_z[i] = 50.0 * (Complex{1.0, 0.0} + step_response[i])
            / (Complex{1.0, 0.0} - step_response[i]);
    }

    if (format == TdrFormat::ReflLowpass) {
        result.format_name = QStringLiteral("Refl (lowpass)");
        result.step_response.resize(result.ifft.size());
        for (std::size_t i = 0; i < result.ifft.size(); ++i) {
            result.step_response[i] =
                (result.ifft[i] * static_cast<double>(fft_points) / result.window_correction)
                    .real();
        }
    } else if (format == TdrFormat::S11Lowpass) {
        result.format_name = QStringLiteral("S11 (lowpass)");
        result.step_response.resize(step_z.size());
        for (std::size_t i = 0; i < step_z.size(); ++i) {
            const Complex gamma = (step_z[i] - 50.0) / (step_z[i] + 50.0);
            result.step_response[i] = 20.0 * std::log10(std::abs(gamma));
        }
    } else if (format == TdrFormat::VswrLowpass) {
        result.format_name = QStringLiteral("VSWR (lowpass)");
        result.step_response.resize(step_z.size());
        for (std::size_t i = 0; i < step_z.size(); ++i) {
            const double gamma = std::abs((step_z[i] - 50.0) / (step_z[i] + 50.0));
            result.step_response[i] = std::abs((1.0 + gamma) / (1.0 - gamma));
        }
    } else {
        result.format_name = QStringLiteral("|Z| (lowpass)");
        result.step_response.resize(step_z.size());
        for (std::size_t i = 0; i < step_z.size(); ++i) {
            result.step_response[i] = std::abs(step_z[i]);
        }
    }

    result.distance_axis_m.resize(static_cast<std::size_t>(fft_points));
    for (int i = 0; i < fft_points; ++i) {
        const double t = (fft_points == 1)
            ? 0.0
            : (static_cast<double>(i) / static_cast<double>(fft_points - 1))
                / result.step_size_hz;
        result.distance_axis_m[static_cast<std::size_t>(i)] =
            t * velocity_factor * kSpeedOfLight;
    }

    result.index_peak = numpyArgmaxComplex(result.ifft);
    const double raw_len =
        result.distance_axis_m[static_cast<std::size_t>(result.index_peak)] / 2.0;
    result.cable_length_m = std::nearbyint(raw_len * 1000.0) / 1000.0;
    return result;
}

}  // namespace nanovna
