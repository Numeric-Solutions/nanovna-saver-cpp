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

#include "ui/charts/AxisInteraction.hpp"

#include <algorithm>
#include <cmath>

namespace nanovna {
namespace {

constexpr double kAxisDragSensitivity = 2.0;

AxisLimits sanitizedLimits(double min_value, double max_value, double min_span)
{
    AxisLimits limits;
    if (!std::isfinite(min_value) || !std::isfinite(max_value)) {
        limits.min = 0.0;
        limits.max = std::max(1.0, min_span);
        return limits;
    }
    if (max_value < min_value) {
        std::swap(min_value, max_value);
    }
    const double span = max_value - min_value;
    const double floor_span = min_span > 0.0 && std::isfinite(min_span) ? min_span : kMinPositiveSpan;
    if (!(span >= floor_span)) {
        const double mid = 0.5 * (min_value + max_value);
        limits.min = mid - 0.5 * floor_span;
        limits.max = limits.min + floor_span;
        return limits;
    }
    limits.min = min_value;
    limits.max = max_value;
    return limits;
}

double clampSpanValue(double span, double min_span, double max_span)
{
    const double floor_span = min_span > 0.0 && std::isfinite(min_span) ? min_span : kMinPositiveSpan;
    const double ceil_span = max_span > floor_span && std::isfinite(max_span) ? max_span : 1.0e18;
    if (!std::isfinite(span) || span < floor_span) {
        return floor_span;
    }
    if (span > ceil_span) {
        return ceil_span;
    }
    return span;
}

AxisRegion thirdRegion(double t, AxisRegion lower, AxisRegion middle, AxisRegion upper)
{
    if (!(t >= 0.0) || t > 1.0 || !std::isfinite(t)) {
        return AxisRegion::None;
    }
    if (t < 1.0 / 3.0) {
        return lower;
    }
    if (t < 2.0 / 3.0) {
        return middle;
    }
    return upper;
}

}  // namespace

bool axisRegionIsX(AxisRegion region) noexcept
{
    return region == AxisRegion::XAxisLower || region == AxisRegion::XAxisMiddle
        || region == AxisRegion::XAxisUpper;
}

bool axisRegionIsYLeft(AxisRegion region) noexcept
{
    return region == AxisRegion::YAxisLower || region == AxisRegion::YAxisMiddle
        || region == AxisRegion::YAxisUpper;
}

bool axisRegionIsYRight(AxisRegion region) noexcept
{
    return region == AxisRegion::YRightAxisLower || region == AxisRegion::YRightAxisMiddle
        || region == AxisRegion::YRightAxisUpper;
}

bool axisRegionIsY(AxisRegion region) noexcept
{
    return axisRegionIsYLeft(region) || axisRegionIsYRight(region);
}

AxisDragZone axisRegionZone(AxisRegion region) noexcept
{
    switch (region) {
    case AxisRegion::XAxisLower:
    case AxisRegion::YAxisLower:
    case AxisRegion::YRightAxisLower:
        return AxisDragZone::Lower;
    case AxisRegion::XAxisMiddle:
    case AxisRegion::YAxisMiddle:
    case AxisRegion::YRightAxisMiddle:
        return AxisDragZone::Middle;
    case AxisRegion::XAxisUpper:
    case AxisRegion::YAxisUpper:
    case AxisRegion::YRightAxisUpper:
        return AxisDragZone::Upper;
    case AxisRegion::None:
        break;
    }
    return AxisDragZone::Middle;
}

AxisRegion hitTestAxisRegion(double x, double y, double plot_left, double plot_top, double plot_width,
                             double plot_height, double widget_width, double widget_height,
                             bool right_y_active)
{
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(plot_left) || !std::isfinite(plot_top)
        || !std::isfinite(plot_width) || !std::isfinite(plot_height) || !std::isfinite(widget_width)
        || !std::isfinite(widget_height)) {
        return AxisRegion::None;
    }
    if (widget_width <= 0.0 || widget_height <= 0.0 || plot_width <= 0.0 || plot_height <= 0.0) {
        return AxisRegion::None;
    }
    if (x < 0.0 || y < 0.0 || x > widget_width || y > widget_height) {
        return AxisRegion::None;
    }

    const double plot_right = plot_left + plot_width;
    const double plot_bottom = plot_top + plot_height;

    if (y >= plot_bottom && x >= plot_left && x <= plot_right) {
        const double t = (x - plot_left) / plot_width;
        return thirdRegion(t, AxisRegion::XAxisLower, AxisRegion::XAxisMiddle, AxisRegion::XAxisUpper);
    }
    if (x <= plot_left && y >= plot_top && y <= plot_bottom) {
        const double from_top = (y - plot_top) / plot_height;
        if (from_top < 1.0 / 3.0) {
            return AxisRegion::YAxisUpper;
        }
        if (from_top < 2.0 / 3.0) {
            return AxisRegion::YAxisMiddle;
        }
        return AxisRegion::YAxisLower;
    }
    if (right_y_active && x >= plot_right && y >= plot_top && y <= plot_bottom) {
        const double from_top = (y - plot_top) / plot_height;
        if (from_top < 1.0 / 3.0) {
            return AxisRegion::YRightAxisUpper;
        }
        if (from_top < 2.0 / 3.0) {
            return AxisRegion::YRightAxisMiddle;
        }
        return AxisRegion::YRightAxisLower;
    }
    return AxisRegion::None;
}

AxisLimits applyAxisZoneDrag(double min0, double max0, AxisDragZone zone, double pixel_delta,
                             double axis_pixel_length, double min_span, double max_span)
{
    const AxisLimits start = sanitizedLimits(min0, max0, min_span);
    if (!std::isfinite(pixel_delta) || !std::isfinite(axis_pixel_length) || axis_pixel_length <= 0.0) {
        return start;
    }

    const double span0 = start.max - start.min;
    if (zone == AxisDragZone::Middle) {
        const double delta = -pixel_delta / axis_pixel_length * span0;
        if (!std::isfinite(delta)) {
            return start;
        }
        AxisLimits next;
        next.min = start.min + delta;
        next.max = start.max + delta;
        if (!std::isfinite(next.min) || !std::isfinite(next.max) || !(next.max > next.min)) {
            return start;
        }
        return next;
    }

    const double travel = pixel_delta / axis_pixel_length;
    if (!std::isfinite(travel)) {
        return start;
    }
    // Reverse the previous end-zone sign so the grabbed edge follows the cursor:
    // dragging right/up expands the free edge; dragging left/down compresses it.
    const double signed_travel = zone == AxisDragZone::Lower ? travel : -travel;
    double scale = std::exp(kAxisDragSensitivity * signed_travel);
    if (!std::isfinite(scale) || scale <= 0.0) {
        scale = signed_travel > 0.0 ? 1.0e18 : 1.0e-18;
    }
    const double new_span = clampSpanValue(span0 * scale, min_span, max_span);
    AxisLimits next;
    if (zone == AxisDragZone::Lower) {
        next.max = start.max;
        next.min = start.max - new_span;
    } else {
        next.min = start.min;
        next.max = start.min + new_span;
    }
    if (!std::isfinite(next.min) || !std::isfinite(next.max) || !(next.max > next.min)) {
        const double floor_span =
            min_span > 0.0 && std::isfinite(min_span) ? min_span : kMinPositiveSpan;
        if (zone == AxisDragZone::Lower) {
            next.max = start.max;
            next.min = start.max - floor_span;
        } else {
            next.min = start.min;
            next.max = start.min + floor_span;
        }
        if (!std::isfinite(next.min) || !std::isfinite(next.max) || !(next.max > next.min)) {
            return start;
        }
    }
    return next;
}

}  // namespace nanovna
