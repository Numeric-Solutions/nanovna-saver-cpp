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

#include "ui/charts/SmithGridMath.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace nanovna {
namespace {

constexpr double kTiny = 1e-15;

SmithArc clipCircleToUnit(const SmithCircle &circle, Complex open_point, Complex other_point)
{
    SmithArc arc;
    if (!circle.valid) {
        return arc;
    }
    arc.circle = circle;
    arc.start_gamma = other_point;
    arc.end_gamma = open_point;
    arc.start_rad = std::atan2(other_point.imag() - circle.cy, other_point.real() - circle.cx);
    arc.end_rad = std::atan2(open_point.imag() - circle.cy, open_point.real() - circle.cx);
    arc.valid = true;
    return arc;
}

Complex reactanceIntersection(double x)
{
    const double denom = x * x + 1.0;
    return Complex{(x * x - 1.0) / denom, (2.0 * x) / denom};
}

Complex susceptanceIntersection(double b)
{
    const double denom = b * b + 1.0;
    return Complex{(1.0 - b * b) / denom, (-2.0 * b) / denom};
}

}  // namespace

SmithCircle resistanceCircle(double r)
{
    SmithCircle circle;
    if (!std::isfinite(r) || r < 0.0) {
        return circle;
    }
    circle.cx = r / (r + 1.0);
    circle.cy = 0.0;
    circle.radius = 1.0 / (r + 1.0);
    circle.valid = circle.radius > 0.0;
    return circle;
}

SmithCircle reactanceCircle(double x)
{
    SmithCircle circle;
    if (!std::isfinite(x) || std::abs(x) < kTiny) {
        return circle;
    }
    circle.cx = 1.0;
    circle.cy = 1.0 / x;
    circle.radius = 1.0 / std::abs(x);
    circle.valid = true;
    return circle;
}

SmithCircle conductanceCircle(double g)
{
    SmithCircle circle;
    if (!std::isfinite(g) || g < 0.0) {
        return circle;
    }
    circle.cx = -g / (g + 1.0);
    circle.cy = 0.0;
    circle.radius = 1.0 / (g + 1.0);
    circle.valid = circle.radius > 0.0;
    return circle;
}

SmithCircle susceptanceCircle(double b)
{
    SmithCircle circle;
    if (!std::isfinite(b) || std::abs(b) < kTiny) {
        return circle;
    }
    circle.cx = -1.0;
    circle.cy = -1.0 / b;
    circle.radius = 1.0 / std::abs(b);
    circle.valid = true;
    return circle;
}

SmithArc clipReactanceArcToUnitCircle(double x)
{
    if (!std::isfinite(x) || std::abs(x) < kTiny) {
        SmithArc arc;
        arc.start_gamma = Complex{-1.0, 0.0};
        arc.end_gamma = Complex{1.0, 0.0};
        arc.valid = true;
        return arc;
    }
    return clipCircleToUnit(reactanceCircle(x), Complex{1.0, 0.0}, reactanceIntersection(x));
}

SmithArc clipSusceptanceArcToUnitCircle(double b)
{
    if (!std::isfinite(b) || std::abs(b) < kTiny) {
        SmithArc arc;
        arc.start_gamma = Complex{1.0, 0.0};
        arc.end_gamma = Complex{-1.0, 0.0};
        arc.valid = true;
        return arc;
    }
    return clipCircleToUnit(susceptanceCircle(b), Complex{-1.0, 0.0}, susceptanceIntersection(b));
}

double shortestSignedAngle(double start_rad, double end_rad)
{
    double delta = end_rad - start_rad;
    while (delta > std::numbers::pi) {
        delta -= 2.0 * std::numbers::pi;
    }
    while (delta < -std::numbers::pi) {
        delta += 2.0 * std::numbers::pi;
    }
    return delta;
}

std::vector<Complex> sampleSmithArc(const SmithArc &arc, int steps)
{
    std::vector<Complex> samples;
    if (!arc.valid || steps < 1) {
        return samples;
    }
    if (!arc.circle.valid) {
        samples.push_back(arc.start_gamma);
        samples.push_back(arc.end_gamma);
        return samples;
    }
    const double delta = shortestSignedAngle(arc.start_rad, arc.end_rad);
    samples.reserve(static_cast<std::size_t>(steps) + 1);
    for (int i = 0; i <= steps; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(steps);
        const double angle = arc.start_rad + t * delta;
        samples.push_back(Complex{arc.circle.cx + arc.circle.radius * std::cos(angle),
                                  arc.circle.cy + arc.circle.radius * std::sin(angle)});
    }
    return samples;
}

std::vector<double> defaultResistanceGrid()
{
    return {0.0, 0.2, 0.5, 1.0, 2.0, 3.0, 5.0};
}

std::vector<double> defaultReactanceGrid()
{
    return {0.2, 0.5, 1.0, 2.0, 5.0};
}

PixelPoint gammaToPixel(Complex gamma, const SmithView &view)
{
    const double scale = view.radius_px * view.zoom;
    return PixelPoint{view.center_x + (gamma.real() - view.pan_re) * scale,
                      view.center_y - (gamma.imag() - view.pan_im) * scale};
}

Complex pixelToGamma(double pixel_x, double pixel_y, const SmithView &view)
{
    const double scale = view.radius_px * view.zoom;
    if (std::abs(scale) < kTiny) {
        return {};
    }
    return Complex{(pixel_x - view.center_x) / scale + view.pan_re,
                   (view.center_y - pixel_y) / scale + view.pan_im};
}

void smithZoomAroundCursor(SmithView *view, double pixel_x, double pixel_y, double factor)
{
    if (view == nullptr || !std::isfinite(factor) || factor <= 0.0) {
        return;
    }
    const Complex before = pixelToGamma(pixel_x, pixel_y, *view);
    view->zoom = std::clamp(view->zoom / factor, 0.25, 64.0);
    const Complex after = pixelToGamma(pixel_x, pixel_y, *view);
    view->pan_re += before.real() - after.real();
    view->pan_im += before.imag() - after.imag();
}

void smithPanPixels(SmithView *view, double delta_x, double delta_y)
{
    if (view == nullptr) {
        return;
    }
    const double scale = view->radius_px * view->zoom;
    if (std::abs(scale) < kTiny) {
        return;
    }
    view->pan_re -= delta_x / scale;
    view->pan_im += delta_y / scale;
}

void smithReset(SmithView *view)
{
    if (view == nullptr) {
        return;
    }
    view->zoom = 1.0;
    view->pan_re = 0.0;
    view->pan_im = 0.0;
}

}  // namespace nanovna
