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

#include "ui/charts/HoverReadout.hpp"

#include "core/Formatting.hpp"
#include "ui/charts/AxisTicks.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace nanovna {
namespace {

void fillRf(HoverHit *hit, const Datapoint &point, double ref_impedance)
{
    hit->point = point;
    hit->freq_hz = point.freq_hz;
    hit->gamma = point.z();
    hit->impedance = point.impedance(ref_impedance);
    hit->vswr = point.vswr();
    const double mag = std::abs(point.z());
    hit->return_loss_db = mag > 0.0 ? -20.0 * std::log10(mag) : std::numeric_limits<double>::infinity();
}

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

template <typename PixelAt>
double polylineDistancePx(std::size_t count, PixelAt pixel_at, double pixel_x, double pixel_y)
{
    double best = std::numeric_limits<double>::infinity();
    PixelPoint previous{};
    bool have_previous = false;
    for (std::size_t i = 0; i < count; ++i) {
        const PixelPoint pixel = pixel_at(i);
        if (!finitePixel(pixel)) {
            have_previous = false;
            continue;
        }
        best = std::min(best, std::hypot(pixel.x - pixel_x, pixel.y - pixel_y));
        if (have_previous) {
            best = std::min(best, distancePointToSegment(pixel_x, pixel_y, previous.x, previous.y,
                                                         pixel.x, pixel.y));
        }
        previous = pixel;
        have_previous = true;
    }
    return best;
}

}  // namespace

HoverHit nearestCartesianPoint(const std::vector<ChartPoint> &series,
                               const std::vector<Datapoint> &data, const ChartViewport &viewport,
                               double pixel_x, double pixel_y)
{
    HoverHit hit;
    double best = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < series.size(); ++i) {
        const PixelPoint pixel = viewport.dataToPixel(series[i].x, series[i].y);
        const double dx = pixel.x - pixel_x;
        const double dy = pixel.y - pixel_y;
        const double dist = std::hypot(dx, dy);
        if (dist < best) {
            best = dist;
            hit.valid = true;
            hit.index = static_cast<int>(i);
            hit.x = series[i].x;
            hit.y = series[i].y;
            hit.pixel_distance = dist;
            hit.pixel_x = pixel.x;
            hit.pixel_y = pixel.y;
            hit.freq_hz = series[i].freq_hz;
            if (i < data.size()) {
                fillRf(&hit, data[i], kDefaultRefImpedance);
            }
        }
    }
    if (hit.valid) {
        hit.text = formatHoverReadout(hit);
    }
    return hit;
}

HoverHit nearestFrequencyPoint(const std::vector<ChartPoint> &series,
                               const std::vector<Datapoint> &data, const ChartViewport &viewport,
                               double pixel_x)
{
    HoverHit hit;
    if (series.empty()) {
        return hit;
    }
    const ChartPoint cursor = viewport.pixelToData(pixel_x, viewport.plotRect().y);
    double best = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < series.size(); ++i) {
        const double dist = std::abs(series[i].x - cursor.x);
        if (dist < best) {
            best = dist;
            hit.valid = true;
            hit.index = static_cast<int>(i);
            hit.x = series[i].x;
            hit.y = series[i].y;
            hit.pixel_distance = dist;
            const PixelPoint pixel = viewport.dataToPixel(series[i].x, series[i].y);
            hit.pixel_x = pixel.x;
            hit.pixel_y = pixel.y;
            hit.freq_hz = series[i].freq_hz;
            if (i < data.size()) {
                fillRf(&hit, data[i], kDefaultRefImpedance);
            }
        }
    }
    if (hit.valid) {
        hit.text = formatHoverReadout(hit);
    }
    return hit;
}

HoverHit nearestSmithPoint(const std::vector<Datapoint> &data, const SmithView &view, double pixel_x,
                           double pixel_y, double ref_impedance)
{
    HoverHit hit;
    double best = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < data.size(); ++i) {
        const PixelPoint pixel = gammaToPixel(data[i].z(), view);
        const double dist = std::hypot(pixel.x - pixel_x, pixel.y - pixel_y);
        if (dist < best) {
            best = dist;
            hit.valid = true;
            hit.index = static_cast<int>(i);
            hit.x = data[i].re;
            hit.y = data[i].im;
            hit.pixel_distance = dist;
            hit.pixel_x = pixel.x;
            hit.pixel_y = pixel.y;
            fillRf(&hit, data[i], ref_impedance);
        }
    }
    if (hit.valid) {
        hit.text = formatSmithReadout(hit);
    }
    return hit;
}

double cartesianTraceDistancePx(const std::vector<ChartPoint> &series, const ChartViewport &viewport,
                                double pixel_x, double pixel_y)
{
    return polylineDistancePx(
        series.size(),
        [&](std::size_t i) { return viewport.dataToPixel(series[i].x, series[i].y); }, pixel_x,
        pixel_y);
}

double smithTraceDistancePx(const std::vector<Datapoint> &data, const SmithView &view, double pixel_x,
                            double pixel_y)
{
    return polylineDistancePx(
        data.size(), [&](std::size_t i) { return gammaToPixel(data[i].z(), view); }, pixel_x, pixel_y);
}

HoverHit snapCartesianTrace(const std::vector<ChartPoint> &series, const std::vector<Datapoint> &data,
                            const ChartViewport &viewport, double pixel_x, double pixel_y,
                            double threshold_px)
{
    HoverHit hit;
    double best = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < series.size(); ++i) {
        if (!std::isfinite(series[i].x) || !std::isfinite(series[i].y)) {
            continue;
        }
        const PixelPoint pixel = viewport.dataToPixel(series[i].x, series[i].y);
        if (!finitePixel(pixel) || !viewport.containsPixel(pixel.x, pixel.y)) {
            continue;
        }
        const double dist = std::hypot(pixel.x - pixel_x, pixel.y - pixel_y);
        if (dist < best) {
            best = dist;
            hit.valid = true;
            hit.index = static_cast<int>(i);
            hit.x = series[i].x;
            hit.y = series[i].y;
            hit.pixel_distance = dist;
            hit.pixel_x = pixel.x;
            hit.pixel_y = pixel.y;
            hit.freq_hz = series[i].freq_hz;
            if (i < data.size()) {
                fillRf(&hit, data[i], kDefaultRefImpedance);
            }
        }
    }
    if (!hit.valid || !std::isfinite(hit.pixel_distance) || hit.pixel_distance > threshold_px) {
        return {};
    }
    hit.text = formatHoverReadout(hit);
    return hit;
}

HoverHit snapSmithTrace(const std::vector<Datapoint> &data, const SmithView &view, double pixel_x,
                        double pixel_y, double threshold_px, double ref_impedance)
{
    HoverHit hit;
    double best = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < data.size(); ++i) {
        const Complex gamma = data[i].z();
        if (!std::isfinite(gamma.real()) || !std::isfinite(gamma.imag()) || std::abs(gamma) > 1.0) {
            continue;
        }
        const PixelPoint pixel = gammaToPixel(gamma, view);
        if (!finitePixel(pixel)) {
            continue;
        }
        const double dist = std::hypot(pixel.x - pixel_x, pixel.y - pixel_y);
        if (dist < best) {
            best = dist;
            hit.valid = true;
            hit.index = static_cast<int>(i);
            hit.x = data[i].re;
            hit.y = data[i].im;
            hit.pixel_distance = dist;
            hit.pixel_x = pixel.x;
            hit.pixel_y = pixel.y;
            fillRf(&hit, data[i], ref_impedance);
        }
    }
    if (!hit.valid || !std::isfinite(hit.pixel_distance) || hit.pixel_distance > threshold_px) {
        return {};
    }
    hit.text = formatSmithReadout(hit);
    return hit;
}

QString formatHoverReadout(const HoverHit &hit, const QString &y_unit)
{
    if (!hit.valid) {
        return {};
    }
    QString text = formatFrequencySpace(static_cast<double>(hit.freq_hz));
    text += QStringLiteral("  ");
    text += formatYAxis(hit.y, y_unit);
    return text;
}

QString formatTdrReadout(const HoverHit &hit, TdrXUnit x_unit, const QString &y_unit)
{
    if (!hit.valid) {
        return {};
    }
    QString text = formatLinearTick(hit.x, 0.001);
    switch (x_unit) {
    case TdrXUnit::Meters:
        text += QStringLiteral(" m");
        break;
    case TdrXUnit::Feet:
        text += QStringLiteral(" ft");
        break;
    case TdrXUnit::Nanoseconds:
        text += QStringLiteral(" ns");
        break;
    }
    text += QStringLiteral("  ");
    if (std::isfinite(hit.y)) {
        text += formatYAxis(hit.y, y_unit);
    } else {
        text += QStringLiteral("—");
        if (!y_unit.isEmpty()) {
            text += QLatin1Char(' ');
            text += y_unit;
        }
    }
    return text;
}

QString formatSmithReadout(const HoverHit &hit)
{
    if (!hit.valid) {
        return {};
    }
    QString text = formatFrequencySpace(static_cast<double>(hit.freq_hz));
    text += QStringLiteral("  Γ ");
    text += formatMagnitude(std::abs(hit.gamma));
    text += QStringLiteral(" ∠ ");
    text += formatPhase(std::arg(hit.gamma));
    text += QStringLiteral("  Z ");
    text += formatComplexImp(hit.impedance, true);
    text += QStringLiteral("  VSWR ");
    text += formatVswr(hit.vswr);
    text += QStringLiteral("  RL ");
    text += formatGain(-hit.return_loss_db);
    return text;
}

}  // namespace nanovna
