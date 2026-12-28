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

#include "core/Calibration.hpp"

#include <QString>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace nanovna {

enum class SweepMode {
    Single = 0,
    Continuous = 1,
    Average = 2,
};

enum class AverageCombineMode {
    Mean = 0,
    TrimmedMean = 1,
    Median = 2,
};

inline constexpr int kAverageCountMin = 1;
inline constexpr int kAverageCountMax = 64;
inline constexpr int kTrimmedAverageMin = 3;
inline constexpr int kMedianAverageMin = 3;
inline constexpr int kMedianAverageMax = 63;
inline constexpr int kTruncateCountMin = 0;
inline constexpr int kTruncateCountMax = 32;

[[nodiscard]] bool isValidAverageCombineMode(int value) noexcept;
[[nodiscard]] AverageCombineMode averageCombineModeFromInt(int value) noexcept;
[[nodiscard]] int averageCountMin(AverageCombineMode mode) noexcept;
[[nodiscard]] int averageCountMax(AverageCombineMode mode) noexcept;
[[nodiscard]] int averageCountStep(AverageCombineMode mode) noexcept;
[[nodiscard]] int snapAverageCount(AverageCombineMode mode, int count) noexcept;
[[nodiscard]] int snapTruncateCount(AverageCombineMode mode, int averages, int truncates) noexcept;
[[nodiscard]] int snapDatapointCount(int points, const std::vector<int> &valid_datapoints) noexcept;

struct SweepProperties {
    QString name;
    SweepMode mode = SweepMode::Single;
    int averages = 3;
    int truncates = 0;
    AverageCombineMode combine_mode = AverageCombineMode::Mean;
    bool logarithmic = false;
};

class SweepSettings
{
public:
    SweepSettings(std::int64_t start_hz = 3600000, std::int64_t end_hz = 30000000, int points = 101,
                  int segments = 1, SweepProperties properties = {});

    [[nodiscard]] std::int64_t startHz() const noexcept { return start_hz_; }
    [[nodiscard]] std::int64_t endHz() const noexcept { return end_hz_; }
    [[nodiscard]] int points() const noexcept { return points_; }
    [[nodiscard]] int segments() const noexcept { return segments_; }
    [[nodiscard]] const SweepProperties &properties() const noexcept { return properties_; }
    [[nodiscard]] std::int64_t spanHz() const noexcept { return end_hz_ - start_hz_; }
    [[nodiscard]] std::int64_t stepSizeHz() const;

    void setPoints(int points);
    void update(std::int64_t start_hz, std::int64_t end_hz, int segments, int points);
    void setName(const QString &name);
    void setMode(SweepMode mode);
    void setAverages(int amount, int truncates);
    void setCombineMode(AverageCombineMode mode);
    void setLogarithmic(bool logarithmic);
    void setCalibration(std::shared_ptr<Calibration> calibration);
    void setOffsetDelayS(double delay_s) noexcept { offset_delay_s_ = delay_s; }

    [[nodiscard]] std::shared_ptr<Calibration> calibration() const { return calibration_; }
    [[nodiscard]] double offsetDelayS() const noexcept { return offset_delay_s_; }

    [[nodiscard]] std::pair<std::int64_t, std::int64_t> indexRange(int index) const;
    [[nodiscard]] std::vector<std::int64_t> frequencies() const;
    [[nodiscard]] SweepSettings copy() const;

    [[nodiscard]] bool operator==(const SweepSettings &other) const;

private:
    void check() const;
    [[nodiscard]] double expFactor(int index) const;

    std::int64_t start_hz_ = 3600000;
    std::int64_t end_hz_ = 30000000;
    int points_ = 101;
    int segments_ = 1;
    SweepProperties properties_{};
    std::shared_ptr<Calibration> calibration_;
    double offset_delay_s_ = 0.0;
};

}  // namespace nanovna
