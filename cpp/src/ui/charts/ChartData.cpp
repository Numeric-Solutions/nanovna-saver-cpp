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

#include "ui/charts/ChartData.hpp"

#include "core/RFTools.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace nanovna {

std::vector<ChartPoint> logMagSeries(const std::vector<Datapoint> &data, LogMagUnit unit,
                                     bool inverted)
{
    std::vector<ChartPoint> series;
    series.reserve(data.size());
    for (const Datapoint &point : data) {
        ChartPoint sample;
        sample.x = static_cast<double>(point.freq_hz);
        sample.freq_hz = point.freq_hz;
        if (unit == LogMagUnit::Linear) {
            sample.y = std::abs(point.z());
        } else {
            sample.y = inverted ? -point.gain() : point.gain();
        }
        series.push_back(sample);
    }
    return series;
}

std::vector<ChartPoint> swrSeries(const std::vector<Datapoint> &data, double clamp_max)
{
    std::vector<ChartPoint> series;
    series.reserve(data.size());
    const double limit = clamp_max > 1.0 ? clamp_max : kSwrDisplayClamp;
    for (const Datapoint &point : data) {
        ChartPoint sample;
        sample.x = static_cast<double>(point.freq_hz);
        sample.freq_hz = point.freq_hz;
        double vswr = point.vswr();
        if (!std::isfinite(vswr) || vswr > limit) {
            vswr = limit;
        }
        if (vswr < 1.0) {
            vswr = 1.0;
        }
        sample.y = vswr;
        series.push_back(sample);
    }
    return series;
}

std::vector<ChartPoint> phaseSeries(const std::vector<Datapoint> &data, bool unwrap, PhaseUnit unit)
{
    std::vector<ChartPoint> series;
    series.reserve(data.size());
    const std::vector<double> unwrapped = unwrap ? unwrapPhaseRad(data) : std::vector<double>{};
    const double scale = unit == PhaseUnit::Degrees ? (180.0 / std::numbers::pi) : 1.0;
    for (std::size_t i = 0; i < data.size(); ++i) {
        ChartPoint sample;
        sample.x = static_cast<double>(data[i].freq_hz);
        sample.freq_hz = data[i].freq_hz;
        const double phase = unwrap ? unwrapped[i] : data[i].phase();
        sample.y = phase * scale;
        series.push_back(sample);
    }
    return series;
}

std::vector<ChartPoint> realSeries(const std::vector<Datapoint> &data)
{
    std::vector<ChartPoint> series;
    series.reserve(data.size());
    for (const Datapoint &point : data) {
        ChartPoint sample;
        sample.x = static_cast<double>(point.freq_hz);
        sample.freq_hz = point.freq_hz;
        sample.y = std::isfinite(point.re) ? point.re : std::numeric_limits<double>::quiet_NaN();
        series.push_back(sample);
    }
    return series;
}

std::vector<ChartPoint> imagSeries(const std::vector<Datapoint> &data)
{
    std::vector<ChartPoint> series;
    series.reserve(data.size());
    for (const Datapoint &point : data) {
        ChartPoint sample;
        sample.x = static_cast<double>(point.freq_hz);
        sample.freq_hz = point.freq_hz;
        sample.y = std::isfinite(point.im) ? point.im : std::numeric_limits<double>::quiet_NaN();
        series.push_back(sample);
    }
    return series;
}

double groupDelayScale(GroupDelayUnit unit)
{
    switch (unit) {
    case GroupDelayUnit::Seconds:
        return 1.0;
    case GroupDelayUnit::Nanoseconds:
        return 1e9;
    case GroupDelayUnit::Picoseconds:
        return 1e12;
    }
    return 1.0;
}

std::vector<ChartPoint> groupDelaySeries(const std::vector<Datapoint> &data, bool reflective,
                                         GroupDelayUnit unit)
{
    std::vector<ChartPoint> series;
    series.reserve(data.size());
    const double scale = groupDelayScale(unit);
    if (data.size() <= 1) {
        for (const Datapoint &point : data) {
            ChartPoint sample;
            sample.x = static_cast<double>(point.freq_hz);
            sample.freq_hz = point.freq_hz;
            sample.y = 0.0;
            series.push_back(sample);
        }
        return series;
    }
    const std::vector<double> unwrapped = unwrapPhaseRad(data);
    const int last = static_cast<int>(data.size()) - 1;
    for (int i = 0; i <= last; ++i) {
        const int idx0 = i == 0 ? 0 : i - 1;
        const int idx1 = i == last ? last : i + 1;
        const double delta_phase =
            unwrapped[static_cast<std::size_t>(idx1)] - unwrapped[static_cast<std::size_t>(idx0)];
        const double delta_freq = static_cast<double>(data[static_cast<std::size_t>(idx1)].freq_hz
                                                      - data[static_cast<std::size_t>(idx0)].freq_hz);
        double delay_s = 0.0;
        if (delta_freq != 0.0) {
            delay_s = -delta_phase / (2.0 * std::numbers::pi) / delta_freq;
        }
        if (!reflective) {
            delay_s *= 0.5;
        }
        ChartPoint sample;
        sample.x = static_cast<double>(data[static_cast<std::size_t>(i)].freq_hz);
        sample.freq_hz = data[static_cast<std::size_t>(i)].freq_hz;
        sample.y = delay_s * scale;
        series.push_back(sample);
    }
    return series;
}

double tdrXFromMeters(double length_m, double velocity_factor, TdrXUnit unit)
{
    switch (unit) {
    case TdrXUnit::Meters:
        return length_m;
    case TdrXUnit::Feet:
        return length_m * kFeetPerMeter;
    case TdrXUnit::Nanoseconds: {
        const double vf = velocity_factor > 0.0 ? velocity_factor : 1.0;
        return (length_m / (vf * kSpeedOfLight)) * 1e9;
    }
    }
    return length_m;
}

std::vector<ChartPoint> tdrSeries(const TdrResult &tdr, TdrXUnit x_unit, TdrYUnit y_unit)
{
    std::vector<ChartPoint> series;
    if (tdr.distance_axis_m.empty()) {
        return series;
    }
    const std::size_t half = std::max<std::size_t>(1, tdr.distance_axis_m.size() / 2);
    const std::size_t count = std::min(half, tdr.distance_axis_m.size());
    series.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        ChartPoint sample;
        const double length_m = tdr.distance_axis_m[i] / 2.0;
        sample.x = tdrXFromMeters(length_m, tdr.velocity_factor, x_unit);
        sample.freq_hz = 0;
        if (y_unit == TdrYUnit::ReflectionGamma) {
            if (i < tdr.ifft.size() && tdr.window_correction != 0.0) {
                sample.y = (tdr.ifft[i] * static_cast<double>(tdr.fft_points) / tdr.window_correction)
                               .real();
            } else {
                sample.y = std::numeric_limits<double>::quiet_NaN();
            }
        } else if (i < tdr.step_response.size()) {
            sample.y = tdr.step_response[i];
        } else {
            sample.y = std::numeric_limits<double>::quiet_NaN();
        }
        series.push_back(sample);
    }
    return series;
}

int tdrFftPoints(std::size_t sweep_size, int requested_points)
{
    int fft_points = requested_points >= 16384 ? 16384 : 4096;
    if (sweep_size >= 2) {
        const int needed = static_cast<int>(2 * sweep_size - 1);
        while (fft_points < needed) {
            fft_points *= 2;
        }
    }
    return fft_points;
}

DataBounds seriesBounds(const std::vector<ChartPoint> &series, double pad_fraction, double min_y_span)
{
    DataBounds bounds;
    if (series.empty()) {
        return sanitizedBounds(bounds);
    }
    bounds.x_min = series.front().x;
    bounds.x_max = series.front().x;
    bounds.y_min = std::numeric_limits<double>::infinity();
    bounds.y_max = -std::numeric_limits<double>::infinity();
    bool any_y = false;
    for (const ChartPoint &point : series) {
        bounds.x_min = std::min(bounds.x_min, point.x);
        bounds.x_max = std::max(bounds.x_max, point.x);
        if (!std::isfinite(point.y)) {
            continue;
        }
        bounds.y_min = std::min(bounds.y_min, point.y);
        bounds.y_max = std::max(bounds.y_max, point.y);
        any_y = true;
    }
    if (!any_y) {
        bounds.y_min = -1.0;
        bounds.y_max = 1.0;
    }
    const double pad = std::isfinite(pad_fraction) && pad_fraction > 0.0 ? pad_fraction : 0.0;
    const double x_span = bounds.xSpan();
    if (pad > 0.0 && std::isfinite(x_span) && x_span > 0.0) {
        const double x_pad = x_span * pad;
        if (std::isfinite(x_pad)) {
            bounds.x_min -= x_pad;
            bounds.x_max += x_pad;
        }
    }
    const double y_pad = std::max(bounds.ySpan() * pad_fraction, 1e-9);
    bounds.y_min -= y_pad;
    bounds.y_max += y_pad;
    if (min_y_span > 0.0 && bounds.ySpan() < min_y_span) {
        const double mid = 0.5 * (bounds.y_min + bounds.y_max);
        bounds.y_min = mid - 0.5 * min_y_span;
        bounds.y_max = bounds.y_min + min_y_span;
    }
    return sanitizedBounds(bounds);
}

}  // namespace nanovna
