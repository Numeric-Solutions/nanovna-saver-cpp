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

#include "hardware/ReplayVNA.h"

#include <QThread>

#include <cmath>

namespace nanovna {

ReplayVNA::ReplayVNA(ReplayOptions options)
    : options_(options)
    , rng_(options.seed)
{
    rebuildSweep();
}

void ReplayVNA::loadTouchstone(const QString &filename)
{
    touchstone_ = Touchstone(filename);
    touchstone_.load();
    if (touchstone_.empty()) {
        throw HardwareError(QStringLiteral("Touchstone file is empty: %1").arg(filename));
    }
    touchstone_.genInterpolation();
    use_touchstone_ = true;
    start_hz_ = touchstone_.minFreq();
    stop_hz_ = touchstone_.maxFreq();
    rebuildSweep();
}

void ReplayVNA::loadTouchstoneText(const QString &text, const QString &filename)
{
    touchstone_ = Touchstone(filename);
    touchstone_.loads(text);
    if (touchstone_.empty()) {
        throw HardwareError(QStringLiteral("Touchstone text is empty"));
    }
    touchstone_.genInterpolation();
    use_touchstone_ = true;
    start_hz_ = touchstone_.minFreq();
    stop_hz_ = touchstone_.maxFreq();
    rebuildSweep();
}

void ReplayVNA::setSynthetic(Complex s11, Complex s21)
{
    options_.synthetic_s11 = s11;
    options_.synthetic_s21 = s21;
    use_touchstone_ = false;
    rebuildSweep();
}

QString ReplayVNA::name() const
{
    return QStringLiteral("ReplayVNA");
}

QString ReplayVNA::version() const
{
    return QStringLiteral("1.0.0");
}

QStringList ReplayVNA::features() const
{
    return {QStringLiteral("Customizable data points"), QStringLiteral("Bandwidth")};
}

std::vector<int> ReplayVNA::validDatapoints() const
{
    return {11, 51, 101, 201, 401};
}

std::int64_t ReplayVNA::sweepMaxFreqHz() const
{
    return 6300000000;
}

std::int64_t ReplayVNA::sweepMinFreqHz() const
{
    return 50000;
}

int ReplayVNA::bandwidth() const
{
    return bandwidth_hz_;
}

void ReplayVNA::setBandwidth(int bandwidth_hz)
{
    bandwidth_hz_ = bandwidth_hz;
}

int ReplayVNA::datapoints() const
{
    return datapoints_;
}

void ReplayVNA::setDatapoints(int points)
{
    if (points < 2 || points > 65535) {
        throw HardwareError(QStringLiteral("datapoints must be between 2 and 65535"));
    }
    datapoints_ = points;
    rebuildSweep();
}

void ReplayVNA::maybeDelay() const
{
    if (options_.delay_ms > 0) {
        QThread::msleep(static_cast<unsigned long>(options_.delay_ms));
    }
}

Complex ReplayVNA::applyNoise(Complex value)
{
    if (options_.noise_sigma <= 0.0) {
        return value;
    }
    std::normal_distribution<double> dist(0.0, options_.noise_sigma);
    return {value.real() + dist(rng_), value.imag() + dist(rng_)};
}

void ReplayVNA::rebuildSweep()
{
    frequencies_.clear();
    s11_.clear();
    s21_.clear();
    frequencies_.reserve(static_cast<std::size_t>(datapoints_));
    s11_.reserve(static_cast<std::size_t>(datapoints_));
    s21_.reserve(static_cast<std::size_t>(datapoints_));
    const double step = datapoints_ > 1
        ? static_cast<double>(stop_hz_ - start_hz_) / static_cast<double>(datapoints_ - 1)
        : 0.0;
    for (int i = 0; i < datapoints_; ++i) {
        const auto freq =
            start_hz_ + static_cast<std::int64_t>(std::llround(step * static_cast<double>(i)));
        frequencies_.push_back(freq);
        Complex s11 = options_.synthetic_s11;
        Complex s21 = options_.synthetic_s21;
        if (use_touchstone_) {
            s11 = touchstone_.sFreq(QStringLiteral("11"), freq).z();
            if (!touchstone_.s21().empty()) {
                s21 = touchstone_.sFreq(QStringLiteral("21"), freq).z();
            } else {
                s21 = {};
            }
        }
        s11_.push_back(s11);
        s21_.push_back(s21);
    }
}

std::vector<Complex> ReplayVNA::readValues(const QString &channel)
{
    if (!connected_) {
        throw HardwareError(QStringLiteral("ReplayVNA is disconnected"));
    }
    maybeDelay();
    sweep_count_.fetch_add(1);
    const std::vector<Complex> &src = channel == QLatin1String("data 1") ? s21_ : s11_;
    std::vector<Complex> out;
    out.reserve(src.size());
    for (const Complex &value : src) {
        out.push_back(applyNoise(value));
    }
    return out;
}

std::vector<std::int64_t> ReplayVNA::readFrequencies()
{
    if (!connected_) {
        throw HardwareError(QStringLiteral("ReplayVNA is disconnected"));
    }
    maybeDelay();
    return frequencies_;
}

void ReplayVNA::setSweep(std::int64_t start_hz, std::int64_t stop_hz)
{
    start_hz_ = start_hz;
    stop_hz_ = stop_hz;
    rebuildSweep();
}

void ReplayVNA::resetSweep(std::int64_t start_hz, std::int64_t stop_hz)
{
    setSweep(start_hz, stop_hz);
}

void ReplayVNA::pause()
{
    paused_ = true;
}

void ReplayVNA::resume()
{
    paused_ = false;
}

void ReplayVNA::reconnect()
{
    connected_ = true;
}

bool ReplayVNA::isValid() const
{
    return connected_;
}

bool ReplayVNA::connected() const
{
    return connected_;
}

void ReplayVNA::setConnected(bool connected)
{
    connected_ = connected;
}

}  // namespace nanovna
