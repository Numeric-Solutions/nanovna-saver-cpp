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

#include "session/SweepRange.hpp"

#include <algorithm>

namespace nanovna {

std::int64_t SweepRange::centerHz() const noexcept
{
    return start_hz + (stop_hz - start_hz) / 2;
}

std::int64_t SweepRange::spanHz() const noexcept
{
    return stop_hz - start_hz;
}

SweepRange SweepRange::fromStartStop(std::int64_t start_hz, std::int64_t stop_hz)
{
    SweepRange range;
    range.start_hz = std::max(start_hz, std::int64_t{1});
    range.stop_hz = std::max(stop_hz, range.start_hz);
    return range;
}

SweepRange SweepRange::fromCenterSpan(std::int64_t center_hz, std::int64_t span_hz)
{
    const std::int64_t span = std::max(span_hz, std::int64_t{0});
    const std::int64_t half = span / 2;
    std::int64_t start = center_hz - half;
    if (start < 1) {
        start = 1;
    }
    return fromStartStop(start, start + span);
}

SweepRange SweepRange::clampToDevice(SweepRange range, std::int64_t min_hz, std::int64_t max_hz)
{
    const std::int64_t lo = std::max(min_hz, std::int64_t{1});
    const std::int64_t hi = std::max(max_hz, lo);
    range.start_hz = std::clamp(range.start_hz, lo, hi);
    range.stop_hz = std::clamp(range.stop_hz, range.start_hz, hi);
    return range;
}

}  // namespace nanovna
