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
#include "ui/charts/ChartTypes.hpp"
#include "ui/charts/ChartViewport.hpp"
#include "ui/charts/SmithGridMath.hpp"

#include <QString>
#include <vector>

namespace nanovna {

inline constexpr double kTraceSnapThresholdPx = 28.0;

struct HoverHit {
    bool valid = false;
    int index = -1;
    std::int64_t freq_hz = 0;
    double x = 0.0;
    double y = 0.0;
    Datapoint point{};
    Complex gamma{};
    Complex impedance{};
    double vswr = 0.0;
    double return_loss_db = 0.0;
    double pixel_distance = 0.0;
    double pixel_x = 0.0;
    double pixel_y = 0.0;
    QString text;
};

[[nodiscard]] HoverHit nearestCartesianPoint(const std::vector<ChartPoint> &series,
                                             const std::vector<Datapoint> &data,
                                             const ChartViewport &viewport, double pixel_x,
                                             double pixel_y);
[[nodiscard]] HoverHit nearestFrequencyPoint(const std::vector<ChartPoint> &series,
                                             const std::vector<Datapoint> &data,
                                             const ChartViewport &viewport, double pixel_x);
[[nodiscard]] HoverHit nearestSmithPoint(const std::vector<Datapoint> &data, const SmithView &view,
                                         double pixel_x, double pixel_y,
                                         double ref_impedance = kDefaultRefImpedance);
[[nodiscard]] double cartesianTraceDistancePx(const std::vector<ChartPoint> &series,
                                              const ChartViewport &viewport, double pixel_x,
                                              double pixel_y);
[[nodiscard]] double smithTraceDistancePx(const std::vector<Datapoint> &data, const SmithView &view,
                                          double pixel_x, double pixel_y);
[[nodiscard]] HoverHit snapCartesianTrace(const std::vector<ChartPoint> &series,
                                          const std::vector<Datapoint> &data,
                                          const ChartViewport &viewport, double pixel_x,
                                          double pixel_y,
                                          double threshold_px = kTraceSnapThresholdPx);
[[nodiscard]] HoverHit snapSmithTrace(const std::vector<Datapoint> &data, const SmithView &view,
                                      double pixel_x, double pixel_y,
                                      double threshold_px = kTraceSnapThresholdPx,
                                      double ref_impedance = kDefaultRefImpedance);
[[nodiscard]] QString formatHoverReadout(const HoverHit &hit, const QString &y_unit = {});
[[nodiscard]] QString formatSmithReadout(const HoverHit &hit);
[[nodiscard]] QString formatTdrReadout(const HoverHit &hit, TdrXUnit x_unit, const QString &y_unit);

}  // namespace nanovna
