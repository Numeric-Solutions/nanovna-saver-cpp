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

#include "ui/charts/AxisTicks.hpp"

#include "core/Formatting.hpp"
#include "core/SITools.hpp"

#include "ui/charts/AxisStyle.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <system_error>

namespace nanovna {
namespace {

int decimalsForStep(double step)
{
    if (!(step > 0.0) || !std::isfinite(step)) {
        return 0;
    }
    const double log_step = std::log10(step);
    if (log_step >= 0.0) {
        return 0;
    }
    const int decimals = static_cast<int>(std::ceil(-log_step - 1e-12));
    return std::clamp(decimals, 0, 12);
}

}  // namespace

double nice125Step(double raw_step)
{
    if (!std::isfinite(raw_step) || raw_step <= 0.0) {
        return 1.0;
    }
    const double exponent = std::floor(std::log10(raw_step));
    const double base = std::pow(10.0, exponent);
    const double fraction = raw_step / base;
    double nice = 1.0;
    if (fraction <= 1.0) {
        nice = 1.0;
    } else if (fraction <= 2.0) {
        nice = 2.0;
    } else if (fraction <= 5.0) {
        nice = 5.0;
    } else {
        nice = 10.0;
    }
    return nice * base;
}

QString formatLinearTick(double value, double step)
{
    const int decimals = decimalsForStep(step);
    char buf[128];
    const auto result =
        std::to_chars(buf, buf + sizeof(buf), value, std::chars_format::fixed, decimals);
    if (result.ec != std::errc{}) {
        return QString::number(value, 'g', 12);
    }
    QString text = QString::fromLatin1(buf, static_cast<int>(result.ptr - buf));
    if (text.contains(QLatin1Char('.'))) {
        while (text.endsWith(QLatin1Char('0'))) {
            text.chop(1);
        }
        if (text.endsWith(QLatin1Char('.'))) {
            text.chop(1);
        }
    }
    if (value < 0.0 && !text.startsWith(QLatin1Char('-'))) {
        text.prepend(QLatin1Char('-'));
    }
    return text;
}

QString formatFrequencyTick(double freq_hz, double step_hz)
{
    if (!std::isfinite(freq_hz)) {
        return {};
    }
    if (!(step_hz > 0.0) || !std::isfinite(step_hz)) {
        return formatFrequencyChart2(freq_hz);
    }

    const double magnitude = std::max(std::abs(freq_hz), step_hz);
    double scale = 1.0;
    QString suffix;
    if (magnitude >= 1.0e9) {
        scale = 1.0e9;
        suffix = QStringLiteral("G");
    } else if (magnitude >= 1.0e6) {
        scale = 1.0e6;
        suffix = QStringLiteral("M");
    } else if (magnitude >= 1.0e3) {
        scale = 1.0e3;
        suffix = QStringLiteral("k");
    }

    const double scaled = freq_hz / scale;
    const double step_scaled = step_hz / scale;
    int decimals = 0;
    if (step_scaled > 0.0 && step_scaled < 1.0) {
        decimals = static_cast<int>(std::ceil(-std::log10(step_scaled) - 1e-12));
    }
    decimals = std::clamp(decimals, 0, 6);

    char buf[128];
    const auto result =
        std::to_chars(buf, buf + sizeof(buf), scaled, std::chars_format::fixed, decimals);
    if (result.ec != std::errc{}) {
        return formatFrequencyChart2(freq_hz);
    }
    QString text = QString::fromLatin1(buf, static_cast<int>(result.ptr - buf));
    if (text.contains(QLatin1Char('.'))) {
        while (text.endsWith(QLatin1Char('0'))) {
            text.chop(1);
        }
        if (text.endsWith(QLatin1Char('.'))) {
            text.chop(1);
        }
    }
    if (freq_hz < 0.0 && !text.startsWith(QLatin1Char('-'))) {
        text.prepend(QLatin1Char('-'));
    }
    return text + suffix;
}

double niceTickStep(double min_value, double max_value, int target_count)
{
    if (!std::isfinite(min_value) || !std::isfinite(max_value)) {
        return 1.0;
    }
    if (max_value < min_value) {
        std::swap(min_value, max_value);
    }
    const double span = max_value - min_value;
    if (span < kMinPositiveSpan) {
        return 1.0;
    }
    const int count = std::max(target_count, 2);
    return nice125Step(span / static_cast<double>(count));
}

std::vector<AxisTick> generateNiceTicks(double min_value, double max_value, int target_count,
                                        TickKind kind)
{
    std::vector<AxisTick> ticks;
    if (!std::isfinite(min_value) || !std::isfinite(max_value)) {
        return ticks;
    }
    if (max_value < min_value) {
        std::swap(min_value, max_value);
    }
    const double span = max_value - min_value;
    if (span < kMinPositiveSpan) {
        AxisTick tick;
        tick.value = min_value;
        tick.label = kind == TickKind::FrequencyHz ? formatFrequencyTick(min_value, span)
                                                   : formatLinearTick(min_value, 1.0);
        ticks.push_back(tick);
        return ticks;
    }

    const int count = std::max(target_count, 2);
    const double step = niceTickStep(min_value, max_value, target_count);
    const double first = std::ceil((min_value / step) - 1e-12) * step;
    const int max_ticks = count * 4 + 4;
    for (int i = 0; i < max_ticks; ++i) {
        const double value = first + static_cast<double>(i) * step;
        if (value > max_value + step * 1e-9) {
            break;
        }
        if (value + step * 1e-9 < min_value) {
            continue;
        }
        AxisTick tick;
        tick.value = value;
        tick.label = kind == TickKind::FrequencyHz ? formatFrequencyTick(value, step)
                                                   : formatLinearTick(value, step);
        ticks.push_back(tick);
    }
    if (ticks.empty()) {
        AxisTick lo;
        lo.value = min_value;
        lo.label = kind == TickKind::FrequencyHz ? formatFrequencyTick(min_value, step)
                                                 : formatLinearTick(min_value, step);
        AxisTick hi;
        hi.value = max_value;
        hi.label = kind == TickKind::FrequencyHz ? formatFrequencyTick(max_value, step)
                                                 : formatLinearTick(max_value, step);
        ticks.push_back(lo);
        ticks.push_back(hi);
    }
    return ticks;
}

std::vector<double> generateMinorTicks(double min_value, double max_value,
                                       const std::vector<AxisTick> &major_ticks,
                                       int minor_ticks_per_major, double major_step)
{
    std::vector<double> minors;
    if (!std::isfinite(min_value) || !std::isfinite(max_value)) {
        return minors;
    }
    if (max_value < min_value) {
        std::swap(min_value, max_value);
    }
    const double span = max_value - min_value;
    if (!(span >= kMinPositiveSpan)) {
        return minors;
    }

    const int count = clampMinorTicksPerMajor(minor_ticks_per_major);
    std::vector<double> majors;
    majors.reserve(major_ticks.size());
    for (const AxisTick &tick : major_ticks) {
        if (!std::isfinite(tick.value)) {
            continue;
        }
        if (tick.value + span * 1e-12 < min_value || tick.value - span * 1e-12 > max_value) {
            continue;
        }
        majors.push_back(tick.value);
    }
    std::sort(majors.begin(), majors.end());
    majors.erase(std::unique(majors.begin(), majors.end(),
                             [span](double a, double b) { return std::abs(a - b) <= span * 1e-12; }),
                 majors.end());
    if (!(major_step > kMinPositiveSpan) || !std::isfinite(major_step)) {
        if (majors.size() >= 2) {
            major_step = majors[1] - majors[0];
            for (std::size_t i = 2; i < majors.size(); ++i) {
                const double interval = majors[i] - majors[i - 1];
                if (interval > kMinPositiveSpan && interval < major_step) {
                    major_step = interval;
                }
            }
        } else {
            major_step = niceTickStep(min_value, max_value, 5);
            if (majors.empty()) {
                majors.push_back(min_value);
            }
        }
    } else if (majors.empty()) {
        majors.push_back(min_value);
    }
    if (!(major_step > kMinPositiveSpan) || !std::isfinite(major_step)) {
        return minors;
    }

    const int divisions = count + 1;
    const double minor_step = major_step / static_cast<double>(divisions);
    if (!(minor_step > kMinPositiveSpan) || !std::isfinite(minor_step)) {
        return minors;
    }

    const double origin = majors.front();
    const int first_index =
        static_cast<int>(std::ceil((min_value - origin) / minor_step - 1e-12));
    const int last_index =
        static_cast<int>(std::floor((max_value - origin) / minor_step + 1e-12));
    const int max_steps = std::max(8, (last_index - first_index) + 4);
    int emitted = 0;
    for (int i = first_index; i <= last_index && emitted < max_steps * divisions; ++i) {
        if (i % divisions == 0) {
            continue;
        }
        const double value = origin + static_cast<double>(i) * minor_step;
        if (!std::isfinite(value)) {
            continue;
        }
        if (value <= min_value + span * 1e-12 || value >= max_value - span * 1e-12) {
            continue;
        }
        bool on_major = false;
        for (const double major : majors) {
            if (std::abs(value - major) <= span * 1e-12) {
                on_major = true;
                break;
            }
        }
        if (on_major) {
            continue;
        }
        minors.push_back(value);
        ++emitted;
    }
    return minors;
}

}  // namespace nanovna
