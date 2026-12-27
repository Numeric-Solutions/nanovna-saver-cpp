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

#include "ui/charts/ChartTypes.hpp"

#include <cmath>
#include <numbers>

namespace nanovna {

QString chartKindName(ChartKind kind)
{
    switch (kind) {
    case ChartKind::Smith:
        return QStringLiteral("Smith");
    case ChartKind::LogMagS11:
        return QStringLiteral("S11 LogMag");
    case ChartKind::LogMagS21:
        return QStringLiteral("S21 LogMag");
    case ChartKind::Swr:
        return QStringLiteral("SWR");
    case ChartKind::PhaseS11:
        return QStringLiteral("S11 Phase");
    case ChartKind::PhaseS21:
        return QStringLiteral("S21 Phase");
    case ChartKind::GroupDelayS11:
        return QStringLiteral("S11 Group Delay");
    case ChartKind::GroupDelayS21:
        return QStringLiteral("S21 Group Delay");
    case ChartKind::Tdr:
        return QStringLiteral("TDR");
    case ChartKind::RealImagS11:
        return QStringLiteral("S11 Real / Imag");
    case ChartKind::RealImagS21:
        return QStringLiteral("S21 Real / Imag");
    }
    return QStringLiteral("Chart");
}

QString chartKindPlotTypeName(ChartKind kind)
{
    switch (kind) {
    case ChartKind::Smith:
        return QStringLiteral("Smith");
    case ChartKind::LogMagS11:
        return QStringLiteral("S11 LogMag");
    case ChartKind::LogMagS21:
        return QStringLiteral("S21 LogMag");
    case ChartKind::Swr:
        return QStringLiteral("S11 SWR");
    case ChartKind::PhaseS11:
        return QStringLiteral("S11 Phase");
    case ChartKind::PhaseS21:
        return QStringLiteral("S21 Phase");
    case ChartKind::GroupDelayS11:
        return QStringLiteral("S11 Group Delay");
    case ChartKind::GroupDelayS21:
        return QStringLiteral("S21 Group Delay");
    case ChartKind::Tdr:
        return QStringLiteral("TDR");
    case ChartKind::RealImagS11:
        return QStringLiteral("S11 Real / Imag");
    case ChartKind::RealImagS21:
        return QStringLiteral("S21 Real / Imag");
    }
    return QStringLiteral("Chart");
}

double clampFinite(double value, double fallback)
{
    return std::isfinite(value) ? value : fallback;
}

DataBounds sanitizedBounds(DataBounds bounds)
{
    bounds.x_min = clampFinite(bounds.x_min, 0.0);
    bounds.x_max = clampFinite(bounds.x_max, 1.0);
    bounds.y_min = clampFinite(bounds.y_min, 0.0);
    bounds.y_max = clampFinite(bounds.y_max, 1.0);
    if (bounds.x_max < bounds.x_min) {
        const double tmp = bounds.x_min;
        bounds.x_min = bounds.x_max;
        bounds.x_max = tmp;
    }
    if (bounds.y_max < bounds.y_min) {
        const double tmp = bounds.y_min;
        bounds.y_min = bounds.y_max;
        bounds.y_max = tmp;
    }
    if (bounds.xSpan() < kMinPositiveSpan) {
        const double mid = 0.5 * (bounds.x_min + bounds.x_max);
        bounds.x_min = mid - 0.5;
        bounds.x_max = bounds.x_min + 1.0;
    }
    if (bounds.ySpan() < kMinPositiveSpan) {
        const double mid = 0.5 * (bounds.y_min + bounds.y_max);
        bounds.y_min = mid - 0.5;
        bounds.y_max = bounds.y_min + 1.0;
    }
    return bounds;
}

std::vector<double> unwrapPhaseRad(const std::vector<Datapoint> &data)
{
    std::vector<double> out;
    out.reserve(data.size());
    if (data.empty()) {
        return out;
    }
    double offset = 0.0;
    double prev = data.front().phase();
    out.push_back(prev);
    for (std::size_t i = 1; i < data.size(); ++i) {
        const double phase = data[i].phase();
        const double delta = phase - prev;
        if (delta > std::numbers::pi) {
            offset -= 2.0 * std::numbers::pi;
        } else if (delta < -std::numbers::pi) {
            offset += 2.0 * std::numbers::pi;
        }
        prev = phase;
        out.push_back(phase + offset);
    }
    return out;
}

}  // namespace nanovna
