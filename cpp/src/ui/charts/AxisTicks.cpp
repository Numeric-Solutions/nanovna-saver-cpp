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
    return text + suffix;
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
    const double raw_step = span / static_cast<double>(count);
    const double step = nice125Step(raw_step);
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

}  // namespace nanovna
