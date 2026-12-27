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

#include "ui/charts/TraceDash.hpp"

#include <algorithm>
#include <cmath>

namespace nanovna {
namespace {

bool clipLiangBarsky(double x0, double y0, double x1, double y1, double xmin, double ymin,
                     double xmax, double ymax, double *cx0, double *cy0, double *cx1, double *cy1,
                     double *t0_out, double *t1_out)
{
    double t0 = 0.0;
    double t1 = 1.0;
    const double dx = x1 - x0;
    const double dy = y1 - y0;
    const auto clip = [&](double p, double q) {
        if (p == 0.0) {
            return q >= 0.0;
        }
        const double r = q / p;
        if (p < 0.0) {
            if (r > t1) {
                return false;
            }
            if (r > t0) {
                t0 = r;
            }
        } else {
            if (r < t0) {
                return false;
            }
            if (r < t1) {
                t1 = r;
            }
        }
        return true;
    };
    if (!clip(-dx, x0 - xmin) || !clip(dx, xmax - x0) || !clip(-dy, y0 - ymin)
        || !clip(dy, ymax - y0)) {
        return false;
    }
    *cx0 = x0 + t0 * dx;
    *cy0 = y0 + t0 * dy;
    *cx1 = x0 + t1 * dx;
    *cy1 = y0 + t1 * dy;
    *t0_out = t0;
    *t1_out = t1;
    return t1 >= t0;
}

void advanceDashPhase(double length, double on, double off, double *remaining, bool *drawing)
{
    if (length <= 0.0 || remaining == nullptr || drawing == nullptr) {
        return;
    }
    if (length < *remaining) {
        *remaining -= length;
        return;
    }
    length -= *remaining;
    *drawing = !*drawing;
    *remaining = *drawing ? on : off;
    const double period = on + off;
    if (period > 1e-12) {
        const double cycles = std::floor(length / period);
        length -= cycles * period;
    }
    if (length < *remaining) {
        *remaining -= length;
        return;
    }
    length -= *remaining;
    *drawing = !*drawing;
    const double next = *drawing ? on : off;
    *remaining = std::max(0.0, next - length);
}

void appendVisibleDashes(std::vector<DashSegment> *out, PixelPoint a, PixelPoint b, double on,
                         double off, double *remaining, bool *drawing)
{
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double length = std::hypot(dx, dy);
    if (length < 1e-12) {
        return;
    }
    double consumed = 0.0;
    while (consumed < length) {
        const double step = std::min(*remaining, length - consumed);
        if (*drawing && step > 1e-12) {
            const double t0 = consumed / length;
            const double t1 = (consumed + step) / length;
            out->push_back(DashSegment{PixelPoint{a.x + dx * t0, a.y + dy * t0},
                                       PixelPoint{a.x + dx * t1, a.y + dy * t1}});
        }
        consumed += step;
        *remaining -= step;
        if (*remaining <= 1e-12) {
            *drawing = !*drawing;
            *remaining = *drawing ? on : off;
        }
    }
}

bool sameRgb(const QColor &a, const QColor &b)
{
    return a.isValid() && b.isValid() && a.rgb() == b.rgb();
}

}  // namespace

ClippedSegment clipSegmentToRect(PixelPoint a, PixelPoint b, const PlotRect &rect, double margin)
{
    ClippedSegment clipped;
    if (!std::isfinite(a.x) || !std::isfinite(a.y) || !std::isfinite(b.x) || !std::isfinite(b.y)) {
        return clipped;
    }
    clipped.full_length = std::hypot(b.x - a.x, b.y - a.y);
    const double pad = std::max(0.0, margin);
    const double xmin = rect.x - pad;
    const double ymin = rect.y - pad;
    const double xmax = rect.x + rect.width + pad;
    const double ymax = rect.y + rect.height + pad;
    double t0 = 0.0;
    double t1 = 1.0;
    if (!clipLiangBarsky(a.x, a.y, b.x, b.y, xmin, ymin, xmax, ymax, &clipped.start.x,
                         &clipped.start.y, &clipped.end.x, &clipped.end.y, &t0, &t1)) {
        clipped.skipped_before = clipped.full_length;
        return clipped;
    }
    clipped.visible = true;
    clipped.skipped_before = t0 * clipped.full_length;
    clipped.skipped_after = (1.0 - t1) * clipped.full_length;
    return clipped;
}

std::vector<DashSegment> generateClippedDashes(const std::vector<PixelPoint> &pixels,
                                               const std::vector<char> &valid, const PlotRect &plot,
                                               LineStyle style, double line_width)
{
    std::vector<DashSegment> dashes;
    if (pixels.empty() || pixels.size() != valid.size()) {
        return dashes;
    }
    const std::vector<double> pattern = lineDashPattern(style, line_width);
    if (pattern.size() < 2) {
        return dashes;
    }
    const double on = pattern[0];
    const double off = pattern[1];
    const double margin = std::max(2.0, clampTraceLineWidth(line_width) + 2.0);
    double remaining = on;
    bool drawing = true;
    bool have_prev = false;
    PixelPoint prev{};
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        if (valid[i] == 0) {
            have_prev = false;
            remaining = on;
            drawing = true;
            continue;
        }
        if (!have_prev) {
            prev = pixels[i];
            have_prev = true;
            continue;
        }
        const ClippedSegment clipped = clipSegmentToRect(prev, pixels[i], plot, margin);
        if (clipped.full_length < 1e-12) {
            prev = pixels[i];
            continue;
        }
        if (!clipped.visible) {
            advanceDashPhase(clipped.full_length, on, off, &remaining, &drawing);
            prev = pixels[i];
            continue;
        }
        advanceDashPhase(clipped.skipped_before, on, off, &remaining, &drawing);
        appendVisibleDashes(&dashes, clipped.start, clipped.end, on, off, &remaining, &drawing);
        advanceDashPhase(clipped.skipped_after, on, off, &remaining, &drawing);
        prev = pixels[i];
    }
    return dashes;
}

bool cartesianTraceNeedsFallbackDot(int finite_points, const TraceStyle &style)
{
    return finite_points == 1 && style.connected && style.lineStyle != LineStyle::None
        && style.markerShape == PointMarkerShape::None;
}

void retargetTraceStyleColors(TraceStyle &style, const TraceStyle &from_defaults,
                              const TraceStyle &to_defaults)
{
    if (sameRgb(style.lineColor, from_defaults.lineColor)) {
        style.lineColor = to_defaults.lineColor;
    }
    if (sameRgb(style.markerColor, from_defaults.markerColor)) {
        style.markerColor = to_defaults.markerColor;
    }
}

void retargetTraceStyleSetColors(TraceStyleSet &styles, ChartThemeMode from_mode,
                                 ChartThemeMode to_mode)
{
    if (from_mode == to_mode) {
        return;
    }
    const TraceStyleSet from = defaultTraceStyles(from_mode);
    const TraceStyleSet to = defaultTraceStyles(to_mode);
    retargetTraceStyleColors(styles.primary, from.primary, to.primary);
    retargetTraceStyleColors(styles.reference, from.reference, to.reference);
    retargetTraceStyleColors(styles.overlay, from.overlay, to.overlay);
    retargetTraceStyleColors(styles.tertiary, from.tertiary, to.tertiary);
}

}  // namespace nanovna
