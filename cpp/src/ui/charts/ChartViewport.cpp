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

#include "ui/charts/ChartViewport.hpp"

#include <algorithm>
#include <cmath>

namespace nanovna {
namespace {

double clampSpan(double span, double min_span, double max_span)
{
    if (!std::isfinite(span) || span < min_span) {
        return min_span;
    }
    if (span > max_span) {
        return max_span;
    }
    return span;
}

}  // namespace

ChartViewport::ChartViewport()
{
    home_ = sanitizedBounds(home_);
    bounds_ = home_;
}

void ChartViewport::setPlotRect(PlotRect rect)
{
    plot_ = rect;
    if (plot_.width < 1.0) {
        plot_.width = 1.0;
    }
    if (plot_.height < 1.0) {
        plot_.height = 1.0;
    }
}

void ChartViewport::setHomeBounds(DataBounds bounds)
{
    home_ = sanitizedBounds(bounds);
    if (auto_x_ || auto_y_) {
        DataBounds next = bounds_;
        if (auto_x_) {
            next.x_min = home_.x_min;
            next.x_max = home_.x_max;
        }
        if (auto_y_) {
            next.y_min = home_.y_min;
            next.y_max = home_.y_max;
        }
        applyBounds(next);
    }
}

void ChartViewport::setDataBounds(DataBounds bounds)
{
    auto_x_ = false;
    auto_y_ = false;
    applyBounds(bounds);
}

void ChartViewport::setXBounds(double x_min, double x_max)
{
    auto_x_ = false;
    DataBounds next = bounds_;
    next.x_min = x_min;
    next.x_max = x_max;
    applyBounds(next);
}

void ChartViewport::setYBounds(double y_min, double y_max)
{
    auto_y_ = false;
    DataBounds next = bounds_;
    next.y_min = y_min;
    next.y_max = y_max;
    applyBounds(next);
}

void ChartViewport::setAutoRange(bool auto_x, bool auto_y)
{
    auto_x_ = auto_x;
    auto_y_ = auto_y;
    if (auto_x_ || auto_y_) {
        setHomeBounds(home_);
    }
}

void ChartViewport::setRightYHome(double y_min, double y_max)
{
    DataBounds bounds;
    bounds.x_min = 0.0;
    bounds.x_max = 1.0;
    bounds.y_min = y_min;
    bounds.y_max = y_max;
    bounds = sanitizedBounds(bounds);
    right_y_home_min_ = bounds.y_min;
    right_y_home_max_ = bounds.y_max;
    if (auto_right_y_) {
        right_y_min_ = right_y_home_min_;
        right_y_max_ = right_y_home_max_;
    }
}

void ChartViewport::setRightYBounds(double y_min, double y_max)
{
    applyRightYBounds(y_min, y_max);
}

void ChartViewport::setAutoRangeRightY(bool auto_right_y)
{
    auto_right_y_ = auto_right_y;
    if (auto_right_y_) {
        right_y_min_ = right_y_home_min_;
        right_y_max_ = right_y_home_max_;
    }
}

void ChartViewport::setAxisScale(AxisScale x_scale, AxisScale y_scale)
{
    x_scale_ = x_scale;
    y_scale_ = y_scale;
}

void ChartViewport::setMinSpan(double min_x_span, double min_y_span)
{
    min_x_span_ = std::max(min_x_span, kMinPositiveSpan);
    min_y_span_ = std::max(min_y_span, kMinPositiveSpan);
}

void ChartViewport::setMaxSpan(double max_x_span, double max_y_span)
{
    max_x_span_ = std::max(max_x_span, min_x_span_);
    max_y_span_ = std::max(max_y_span, min_y_span_);
}

void ChartViewport::setFrequencyAxisLimits(bool enabled)
{
    // Frequency axes accept 0 Hz, negative limits, and sub-hertz spans so a
    // user can pull a sweep away from the Y axis. Keep the same tiny floor
    // used by distance axes; do not clamp the span to 1 Hz.
    static_cast<void>(enabled);
    if (min_x_span_ <= 1.0) {
        min_x_span_ = 1e-12;
    }
}

void ChartViewport::resetForUnitChange()
{
    auto_x_ = true;
    auto_y_ = true;
    auto_right_y_ = true;
    bounds_ = home_;
    right_y_min_ = right_y_home_min_;
    right_y_max_ = right_y_home_max_;
}

double ChartViewport::mapXToUnit(double x) const
{
    if (x_scale_ == AxisScale::Logarithmic && bounds_.x_min > 0.0 && bounds_.x_max > 0.0 && x > 0.0) {
        const double log_min = std::log(bounds_.x_min);
        const double log_span = std::log(bounds_.x_max) - log_min;
        if (std::abs(log_span) < kMinPositiveSpan) {
            return 0.5;
        }
        return (std::log(x) - log_min) / log_span;
    }
    const double span = bounds_.xSpan();
    return span == 0.0 ? 0.5 : (x - bounds_.x_min) / span;
}

double ChartViewport::mapYToUnit(double y) const
{
    if (y_scale_ == AxisScale::Logarithmic && bounds_.y_min > 0.0 && bounds_.y_max > 0.0 && y > 0.0) {
        const double log_min = std::log(bounds_.y_min);
        const double log_span = std::log(bounds_.y_max) - log_min;
        if (std::abs(log_span) < kMinPositiveSpan) {
            return 0.5;
        }
        return (std::log(y) - log_min) / log_span;
    }
    const double span = bounds_.ySpan();
    return span == 0.0 ? 0.5 : (y - bounds_.y_min) / span;
}

double ChartViewport::mapUnitToX(double unit) const
{
    if (x_scale_ == AxisScale::Logarithmic && bounds_.x_min > 0.0 && bounds_.x_max > 0.0) {
        const double log_min = std::log(bounds_.x_min);
        const double log_span = std::log(bounds_.x_max) - log_min;
        return std::exp(log_min + unit * log_span);
    }
    return bounds_.x_min + unit * bounds_.xSpan();
}

double ChartViewport::mapUnitToY(double unit) const
{
    if (y_scale_ == AxisScale::Logarithmic && bounds_.y_min > 0.0 && bounds_.y_max > 0.0) {
        const double log_min = std::log(bounds_.y_min);
        const double log_span = std::log(bounds_.y_max) - log_min;
        return std::exp(log_min + unit * log_span);
    }
    return bounds_.y_min + unit * bounds_.ySpan();
}

PixelPoint ChartViewport::dataToPixel(double x, double y) const
{
    const double ux = mapXToUnit(x);
    const double uy = mapYToUnit(y);
    return PixelPoint{plot_.x + ux * plot_.width, plot_.y + (1.0 - uy) * plot_.height};
}

PixelPoint ChartViewport::dataToPixelRightY(double x, double y) const
{
    const double ux = mapXToUnit(x);
    const double span = right_y_max_ - right_y_min_;
    const double uy = span == 0.0 ? 0.5 : (y - right_y_min_) / span;
    return PixelPoint{plot_.x + ux * plot_.width, plot_.y + (1.0 - uy) * plot_.height};
}

ChartPoint ChartViewport::pixelToData(double pixel_x, double pixel_y) const
{
    const double ux = (pixel_x - plot_.x) / plot_.width;
    const double uy = 1.0 - (pixel_y - plot_.y) / plot_.height;
    ChartPoint point;
    point.x = mapUnitToX(ux);
    point.y = mapUnitToY(uy);
    return point;
}

bool ChartViewport::containsPixel(double pixel_x, double pixel_y) const
{
    return pixel_x >= plot_.x && pixel_x <= plot_.x + plot_.width && pixel_y >= plot_.y
        && pixel_y <= plot_.y + plot_.height;
}

void ChartViewport::applyRightYBounds(double y_min, double y_max)
{
    DataBounds bounds;
    bounds.x_min = 0.0;
    bounds.x_max = 1.0;
    bounds.y_min = y_min;
    bounds.y_max = y_max;
    bounds = sanitizedBounds(bounds);
    const double min_y = min_y_span_ > 0.0 ? min_y_span_ : 1e-12;
    const double max_y = max_y_span_ > min_y ? max_y_span_ : 1e18;
    const double requested_y_span = bounds.ySpan();
    const double y_span = clampSpan(requested_y_span, min_y, max_y);
    if (y_span == requested_y_span) {
        right_y_min_ = bounds.y_min;
        right_y_max_ = bounds.y_max;
    } else {
        const double y_mid = 0.5 * (bounds.y_min + bounds.y_max);
        right_y_min_ = y_mid - 0.5 * y_span;
        right_y_max_ = right_y_min_ + y_span;
    }
    auto_right_y_ = false;
}

double ChartViewport::pixelToRightY(double pixel_y) const
{
    const double uy = 1.0 - (pixel_y - plot_.y) / plot_.height;
    const double span = right_y_max_ - right_y_min_;
    return span == 0.0 ? right_y_min_ : right_y_min_ + uy * span;
}

void ChartViewport::applyBounds(DataBounds bounds)
{
    bounds = sanitizedBounds(bounds);
    const double min_x = min_x_span_ > 0.0 ? min_x_span_ : 1e-12;
    const double min_y = min_y_span_ > 0.0 ? min_y_span_ : 1e-12;
    const double max_x = max_x_span_ > min_x ? max_x_span_ : 1e18;
    const double max_y = max_y_span_ > min_y ? max_y_span_ : 1e18;
    const double requested_x_span = bounds.xSpan();
    const double requested_y_span = bounds.ySpan();
    const double x_span = clampSpan(requested_x_span, min_x, max_x);
    const double y_span = clampSpan(requested_y_span, min_y, max_y);
    // Keep the committed edges when the span is already valid. Rebuilding
    // min/max from the midpoint loses low-order bits when the two edges
    // differ by many orders of magnitude, for example 0.005 Hz to 40 MHz.
    if (x_span == requested_x_span) {
        bounds_.x_min = bounds.x_min;
        bounds_.x_max = bounds.x_max;
    } else {
        const double x_mid = 0.5 * (bounds.x_min + bounds.x_max);
        // Keep the max edge derived from the min edge so compilers cannot rewrite
        // x_mid ± 0.5 * span into a contracted FMA with the wrong operands.
        bounds_.x_min = x_mid - 0.5 * x_span;
        bounds_.x_max = bounds_.x_min + x_span;
    }
    if (y_span == requested_y_span) {
        bounds_.y_min = bounds.y_min;
        bounds_.y_max = bounds.y_max;
    } else {
        const double y_mid = 0.5 * (bounds.y_min + bounds.y_max);
        bounds_.y_min = y_mid - 0.5 * y_span;
        bounds_.y_max = bounds_.y_min + y_span;
    }
}

void ChartViewport::zoomAroundCursor(double pixel_x, double pixel_y, double factor)
{
    if (!std::isfinite(factor) || factor <= 0.0) {
        return;
    }
    const ChartPoint cursor = pixelToData(pixel_x, pixel_y);
    DataBounds next = bounds_;
    const double ux = mapXToUnit(cursor.x);
    const double uy = mapYToUnit(cursor.y);
    const double new_x_span = clampSpan(bounds_.xSpan() * factor, min_x_span_, max_x_span_);
    const double new_y_span = clampSpan(bounds_.ySpan() * factor, min_y_span_, max_y_span_);
    next.x_min = cursor.x - ux * new_x_span;
    next.x_max = next.x_min + new_x_span;
    next.y_min = cursor.y - uy * new_y_span;
    next.y_max = next.y_min + new_y_span;
    auto_x_ = false;
    auto_y_ = false;
    applyBounds(next);
}

void ChartViewport::panPixels(double delta_x, double delta_y)
{
    const ChartPoint origin = pixelToData(plot_.x, plot_.y + plot_.height);
    const ChartPoint shifted =
        pixelToData(plot_.x - delta_x, plot_.y + plot_.height - delta_y);
    DataBounds next = bounds_;
    next.x_min += shifted.x - origin.x;
    next.x_max += shifted.x - origin.x;
    next.y_min += shifted.y - origin.y;
    next.y_max += shifted.y - origin.y;
    auto_x_ = false;
    auto_y_ = false;
    applyBounds(next);
}

void ChartViewport::zoomToBox(double pixel_x1, double pixel_y1, double pixel_x2, double pixel_y2)
{
    const ChartPoint a = pixelToData(pixel_x1, pixel_y1);
    const ChartPoint b = pixelToData(pixel_x2, pixel_y2);
    DataBounds next;
    next.x_min = std::min(a.x, b.x);
    next.x_max = std::max(a.x, b.x);
    next.y_min = std::min(a.y, b.y);
    next.y_max = std::max(a.y, b.y);
    auto_x_ = false;
    auto_y_ = false;
    applyBounds(next);
}

void ChartViewport::zoomRightYAroundPixel(double pixel_y, double factor)
{
    if (!std::isfinite(factor) || factor <= 0.0) {
        return;
    }
    const double uy = 1.0 - (pixel_y - plot_.y) / plot_.height;
    const double cursor = pixelToRightY(pixel_y);
    const double span = right_y_max_ - right_y_min_;
    const double new_span = clampSpan(span * factor, min_y_span_, max_y_span_);
    const double next_min = cursor - uy * new_span;
    applyRightYBounds(next_min, next_min + new_span);
}

void ChartViewport::panRightYPixels(double delta_y)
{
    const double origin = pixelToRightY(plot_.y + plot_.height);
    const double shifted = pixelToRightY(plot_.y + plot_.height - delta_y);
    const double delta = shifted - origin;
    applyRightYBounds(right_y_min_ + delta, right_y_max_ + delta);
}

void ChartViewport::zoomRightYToBox(double pixel_y1, double pixel_y2)
{
    const double a = pixelToRightY(pixel_y1);
    const double b = pixelToRightY(pixel_y2);
    applyRightYBounds(std::min(a, b), std::max(a, b));
}

void ChartViewport::reset()
{
    auto_x_ = true;
    auto_y_ = true;
    auto_right_y_ = true;
    bounds_ = home_;
    right_y_min_ = right_y_home_min_;
    right_y_max_ = right_y_home_max_;
}

double wheelZoomFactor(double angle_delta_y, double zoom_base)
{
    if (!std::isfinite(angle_delta_y) || angle_delta_y == 0.0 || !std::isfinite(zoom_base)
        || zoom_base <= 0.0) {
        return 1.0;
    }
    return std::pow(zoom_base, angle_delta_y / 120.0);
}

}  // namespace nanovna
