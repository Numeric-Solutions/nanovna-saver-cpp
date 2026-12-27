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

#include "ui/charts/TraceHit.hpp"

#include "ui/charts/TraceDash.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace nanovna {
namespace {

[[nodiscard]] bool finitePixel(const PixelPoint &pixel)
{
    return std::isfinite(pixel.x) && std::isfinite(pixel.y);
}

[[nodiscard]] double distancePointToSegment(double px, double py, double ax, double ay, double bx,
                                            double by)
{
    const double vx = bx - ax;
    const double vy = by - ay;
    const double length2 = vx * vx + vy * vy;
    if (!(length2 > 0.0) || !std::isfinite(length2)) {
        return std::hypot(px - ax, py - ay);
    }
    double t = ((px - ax) * vx + (py - ay) * vy) / length2;
    t = std::clamp(t, 0.0, 1.0);
    return std::hypot(px - (ax + t * vx), py - (ay + t * vy));
}

}  // namespace

double polylineHitDistancePx(const std::vector<PixelPoint> &pixels, const std::vector<char> &valid,
                             bool connected, double pixel_x, double pixel_y, const PlotRect *clip_plot)
{
    if (pixels.empty() || pixels.size() != valid.size() || !std::isfinite(pixel_x)
        || !std::isfinite(pixel_y)) {
        return std::numeric_limits<double>::infinity();
    }
    double best = std::numeric_limits<double>::infinity();
    PixelPoint previous{};
    bool have_previous = false;
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        if (valid[i] == 0 || !finitePixel(pixels[i])) {
            have_previous = false;
            continue;
        }
        const bool point_visible =
            clip_plot == nullptr
            || (pixels[i].x >= clip_plot->x && pixels[i].x <= clip_plot->x + clip_plot->width
                && pixels[i].y >= clip_plot->y && pixels[i].y <= clip_plot->y + clip_plot->height);
        if (point_visible) {
            best = std::min(best, std::hypot(pixels[i].x - pixel_x, pixels[i].y - pixel_y));
        }
        if (connected && have_previous) {
            if (clip_plot == nullptr) {
                best = std::min(best, distancePointToSegment(pixel_x, pixel_y, previous.x, previous.y,
                                                             pixels[i].x, pixels[i].y));
            } else {
                const ClippedSegment clipped =
                    clipSegmentToRect(previous, pixels[i], *clip_plot, 0.0);
                if (clipped.visible) {
                    best = std::min(best, distancePointToSegment(pixel_x, pixel_y, clipped.start.x,
                                                                 clipped.start.y, clipped.end.x,
                                                                 clipped.end.y));
                }
            }
        }
        previous = pixels[i];
        have_previous = true;
    }
    return best;
}

TraceContextHit hitTestVisibleTraces(const std::vector<TraceHitPolyline> &traces, double pixel_x,
                                     double pixel_y, double radius_px, const PlotRect *clip_plot)
{
    TraceContextHit hit;
    if (!std::isfinite(pixel_x) || !std::isfinite(pixel_y) || !std::isfinite(radius_px)
        || radius_px < 0.0) {
        return hit;
    }
    double best = std::numeric_limits<double>::infinity();
    for (const TraceHitPolyline &trace : traces) {
        if (!trace.visible) {
            continue;
        }
        const double dist = polylineHitDistancePx(trace.pixels, trace.valid, trace.connected, pixel_x,
                                                  pixel_y, clip_plot);
        if (dist <= radius_px && dist <= best) {
            best = dist;
            hit.valid = true;
            hit.slot = trace.slot;
            hit.pixel_distance = dist;
        }
    }
    return hit;
}

}  // namespace nanovna
