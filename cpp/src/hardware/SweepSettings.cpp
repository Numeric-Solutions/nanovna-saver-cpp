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

#include "hardware/SweepSettings.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <stdexcept>

namespace nanovna {

bool isValidAverageCombineMode(int value) noexcept
{
    return value == static_cast<int>(AverageCombineMode::Mean)
        || value == static_cast<int>(AverageCombineMode::TrimmedMean)
        || value == static_cast<int>(AverageCombineMode::Median);
}

AverageCombineMode averageCombineModeFromInt(int value) noexcept
{
    if (!isValidAverageCombineMode(value)) {
        return AverageCombineMode::Mean;
    }
    return static_cast<AverageCombineMode>(value);
}

int averageCountMin(AverageCombineMode mode) noexcept
{
    if (mode == AverageCombineMode::Median) {
        return kMedianAverageMin;
    }
    if (mode == AverageCombineMode::TrimmedMean) {
        return kTrimmedAverageMin;
    }
    return kAverageCountMin;
}

int averageCountMax(AverageCombineMode mode) noexcept
{
    if (mode == AverageCombineMode::Median) {
        return kMedianAverageMax;
    }
    return kAverageCountMax;
}

int averageCountStep(AverageCombineMode mode) noexcept
{
    return mode == AverageCombineMode::Median ? 2 : 1;
}

int snapAverageCount(AverageCombineMode mode, int count) noexcept
{
    const int min_count = averageCountMin(mode);
    const int max_count = averageCountMax(mode);
    int snapped = std::clamp(count, min_count, max_count);
    if (mode == AverageCombineMode::Median && (snapped % 2) == 0) {
        if (snapped - 1 >= min_count) {
            snapped -= 1;
        } else if (snapped + 1 <= max_count) {
            snapped += 1;
        } else {
            snapped = min_count;
        }
    }
    return snapped;
}

int snapDatapointCount(int points, const std::vector<int> &valid_datapoints) noexcept
{
    if (valid_datapoints.empty()) {
        return points;
    }
    int best = valid_datapoints.front();
    int best_delta = std::abs(best - points);
    for (const int candidate : valid_datapoints) {
        const int delta = std::abs(candidate - points);
        if (delta < best_delta) {
            best = candidate;
            best_delta = delta;
        }
    }
    return best;
}

int snapTruncateCount(AverageCombineMode mode, int averages, int truncates) noexcept
{
    if (mode != AverageCombineMode::TrimmedMean) {
        return std::clamp(truncates, kTruncateCountMin, kTruncateCountMax);
    }
    const int max_truncates = std::max(1, averages - 1);
    int snapped = truncates;
    if (snapped < 1) {
        snapped = 1;
    }
    return std::clamp(snapped, 1, std::min(kTruncateCountMax, max_truncates));
}

SweepSettings::SweepSettings(std::int64_t start_hz, std::int64_t end_hz, int points, int segments,
                             SweepProperties properties)
    : start_hz_(start_hz)
    , end_hz_(end_hz)
    , points_(points)
    , segments_(segments)
    , properties_(std::move(properties))
{
    check();
}

std::int64_t SweepSettings::stepSizeHz() const
{
    const std::int64_t denom = static_cast<std::int64_t>(points_) * segments_ - 1;
    if (denom <= 0) {
        return 0;
    }
    return static_cast<std::int64_t>(std::llround(static_cast<double>(spanHz()) / static_cast<double>(denom)));
}

void SweepSettings::setPoints(int points)
{
    points_ = points;
    check();
}

void SweepSettings::update(std::int64_t start_hz, std::int64_t end_hz, int segments, int points)
{
    start_hz_ = std::max(start_hz, std::int64_t{1});
    end_hz_ = std::max(end_hz, start_hz_);
    segments_ = std::max(segments, 1);
    points_ = std::max(points, 1);
    check();
}

void SweepSettings::setName(const QString &name)
{
    properties_.name = name;
}

void SweepSettings::setMode(SweepMode mode)
{
    properties_.mode = mode;
}

void SweepSettings::setAverages(int amount, int truncates)
{
    properties_.averages = amount;
    properties_.truncates = truncates;
}

void SweepSettings::setCombineMode(AverageCombineMode mode)
{
    properties_.combine_mode = averageCombineModeFromInt(static_cast<int>(mode));
}

void SweepSettings::setLogarithmic(bool logarithmic)
{
    properties_.logarithmic = logarithmic;
}

void SweepSettings::setCalibration(std::shared_ptr<Calibration> calibration)
{
    calibration_ = std::move(calibration);
}

double SweepSettings::expFactor(int index) const
{
    const double start = static_cast<double>(start_hz_);
    const double stop = static_cast<double>(start_hz_ + spanHz());
    return std::exp(std::log(stop / start) / static_cast<double>(segments_) * static_cast<double>(index));
}

std::pair<std::int64_t, std::int64_t> SweepSettings::indexRange(int index) const
{
    if (properties_.logarithmic) {
        const auto start = static_cast<std::int64_t>(
            std::llround(static_cast<double>(start_hz_) * expFactor(index)));
        const auto end = static_cast<std::int64_t>(
            std::llround(static_cast<double>(start_hz_) * expFactor(index + 1)));
        return {start, end};
    }
    const std::int64_t start =
        start_hz_ + static_cast<std::int64_t>(index) * points_ * stepSizeHz();
    const std::int64_t end = start + static_cast<std::int64_t>(points_ - 1) * stepSizeHz();
    return {start, end};
}

std::vector<std::int64_t> SweepSettings::frequencies() const
{
    std::vector<std::int64_t> out;
    out.reserve(static_cast<std::size_t>(points_ * segments_));
    for (int i = 0; i < segments_; ++i) {
        const auto [start, stop] = indexRange(i);
        const double step = points_ > 1 ? static_cast<double>(stop - start) / static_cast<double>(points_ - 1)
                                        : 0.0;
        double freq = static_cast<double>(start);
        for (int p = 0; p < points_; ++p) {
            out.push_back(static_cast<std::int64_t>(std::llround(freq)));
            freq += step;
        }
    }
    return out;
}

SweepSettings SweepSettings::copy() const
{
    SweepSettings copy = *this;
    return copy;
}

bool SweepSettings::operator==(const SweepSettings &other) const
{
    return start_hz_ == other.start_hz_ && end_hz_ == other.end_hz_ && points_ == other.points_
        && segments_ == other.segments_ && properties_.name == other.properties_.name
        && properties_.mode == other.properties_.mode
        && properties_.averages == other.properties_.averages
        && properties_.truncates == other.properties_.truncates
        && properties_.combine_mode == other.properties_.combine_mode
        && properties_.logarithmic == other.properties_.logarithmic;
}

void SweepSettings::check() const
{
    if (segments_ < 1 || points_ < 1 || start_hz_ < 1 || end_hz_ < start_hz_ || stepSizeHz() < 0) {
        throw std::invalid_argument("Illegal sweep settings");
    }
}

}  // namespace nanovna
