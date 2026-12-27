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

inline constexpr double kFeetPerMeter = 3.280839895013123;
inline constexpr double kMinPositiveSpan = 1e-15;

struct ChartPoint {
    double x = 0.0;
    double y = 0.0;
    std::int64_t freq_hz = 0;
};

struct PixelPoint {
    double x = 0.0;
    double y = 0.0;
};

struct DataBounds {
    double x_min = 0.0;
    double x_max = 1.0;
    double y_min = 0.0;
    double y_max = 1.0;

    [[nodiscard]] double xSpan() const noexcept { return x_max - x_min; }
    [[nodiscard]] double ySpan() const noexcept { return y_max - y_min; }
};

struct PlotRect {
    double x = 0.0;
    double y = 0.0;
    double width = 1.0;
    double height = 1.0;
};

enum class AxisScale {
    Linear,
    Logarithmic,
};

enum class TickKind {
    Linear,
    FrequencyHz,
};

enum class LogMagUnit {
    Decibel,
    Linear,
};

enum class PhaseUnit {
    Degrees,
    Radians,
};

enum class GroupDelayUnit {
    Seconds,
    Nanoseconds,
    Picoseconds,
};

enum class TdrXUnit {
    Meters,
    Feet,
    Nanoseconds,
};

enum class TdrYUnit {
    ImpedanceOhm,
    ReflectionGamma,
};

enum class ChartKind {
    Smith,
    LogMagS11,
    LogMagS21,
    Swr,
    PhaseS11,
    PhaseS21,
    GroupDelayS11,
    GroupDelayS21,
    Tdr,
    RealImagS11,
    RealImagS21,
};

[[nodiscard]] QString chartKindName(ChartKind kind);
[[nodiscard]] QString chartKindPlotTypeName(ChartKind kind);
[[nodiscard]] double clampFinite(double value, double fallback = 0.0);
[[nodiscard]] DataBounds sanitizedBounds(DataBounds bounds);
[[nodiscard]] std::vector<double> unwrapPhaseRad(const std::vector<Datapoint> &data);

}  // namespace nanovna
