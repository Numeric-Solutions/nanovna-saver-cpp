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

#include "ui/charts/ChartTypes.hpp"

namespace nanovna {

class ChartViewport
{
public:
    ChartViewport();

    void setPlotRect(PlotRect rect);
    void setHomeBounds(DataBounds bounds);
    void setDataBounds(DataBounds bounds);
    void setXBounds(double x_min, double x_max);
    void setYBounds(double y_min, double y_max);
    void setAutoRange(bool auto_x, bool auto_y);
    void setRightYHome(double y_min, double y_max);
    void setRightYBounds(double y_min, double y_max);
    void setAutoRangeRightY(bool auto_right_y);
    void setAxisScale(AxisScale x_scale, AxisScale y_scale);
    void setMinSpan(double min_x_span, double min_y_span);
    void setMaxSpan(double max_x_span, double max_y_span);
    void setFrequencyAxisLimits(bool enabled);
    void resetForUnitChange();

    [[nodiscard]] PlotRect plotRect() const noexcept { return plot_; }
    [[nodiscard]] DataBounds dataBounds() const noexcept { return bounds_; }
    [[nodiscard]] DataBounds homeBounds() const noexcept { return home_; }
    [[nodiscard]] double xMin() const noexcept { return bounds_.x_min; }
    [[nodiscard]] double xMax() const noexcept { return bounds_.x_max; }
    [[nodiscard]] double yMin() const noexcept { return bounds_.y_min; }
    [[nodiscard]] double yMax() const noexcept { return bounds_.y_max; }
    [[nodiscard]] double xSpan() const noexcept { return bounds_.x_max - bounds_.x_min; }
    [[nodiscard]] double ySpan() const noexcept { return bounds_.y_max - bounds_.y_min; }
    [[nodiscard]] bool autoRangeX() const noexcept { return auto_x_; }
    [[nodiscard]] bool autoRangeY() const noexcept { return auto_y_; }
    [[nodiscard]] bool autoRangeRightY() const noexcept { return auto_right_y_; }
    [[nodiscard]] double rightYMin() const noexcept { return right_y_min_; }
    [[nodiscard]] double rightYMax() const noexcept { return right_y_max_; }
    [[nodiscard]] AxisScale xScale() const noexcept { return x_scale_; }
    [[nodiscard]] AxisScale yScale() const noexcept { return y_scale_; }

    [[nodiscard]] PixelPoint dataToPixel(double x, double y) const;
    [[nodiscard]] PixelPoint dataToPixelRightY(double x, double y) const;
    [[nodiscard]] ChartPoint pixelToData(double pixel_x, double pixel_y) const;
    [[nodiscard]] bool containsPixel(double pixel_x, double pixel_y) const;

    void zoomAroundCursor(double pixel_x, double pixel_y, double factor);
    void panPixels(double delta_x, double delta_y);
    void zoomToBox(double pixel_x1, double pixel_y1, double pixel_x2, double pixel_y2);
    void zoomRightYAroundPixel(double pixel_y, double factor);
    void panRightYPixels(double delta_y);
    void zoomRightYToBox(double pixel_y1, double pixel_y2);
    [[nodiscard]] double pixelToRightY(double pixel_y) const;
    void reset();

private:
    void applyBounds(DataBounds bounds);
    void applyRightYBounds(double y_min, double y_max);
    [[nodiscard]] double mapXToUnit(double x) const;
    [[nodiscard]] double mapYToUnit(double y) const;
    [[nodiscard]] double mapUnitToX(double unit) const;
    [[nodiscard]] double mapUnitToY(double unit) const;

    PlotRect plot_{};
    DataBounds home_{};
    DataBounds bounds_{};
    bool auto_x_ = true;
    bool auto_y_ = true;
    bool auto_right_y_ = true;
    double right_y_home_min_ = 0.0;
    double right_y_home_max_ = 1.0;
    double right_y_min_ = 0.0;
    double right_y_max_ = 1.0;
    AxisScale x_scale_ = AxisScale::Linear;
    AxisScale y_scale_ = AxisScale::Linear;
    double min_x_span_ = 1e-12;
    double min_y_span_ = 1e-12;
    double max_x_span_ = 1e18;
    double max_y_span_ = 1e18;
};

[[nodiscard]] double wheelZoomFactor(double angle_delta_y, double zoom_base = 0.9);

}  // namespace nanovna
