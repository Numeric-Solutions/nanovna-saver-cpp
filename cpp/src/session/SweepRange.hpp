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

#pragma once

#include <QString>
#include <cstdint>

namespace nanovna {

struct SweepRange {
    std::int64_t start_hz = 3600000;
    std::int64_t stop_hz = 30000000;

    [[nodiscard]] std::int64_t centerHz() const noexcept;
    [[nodiscard]] std::int64_t spanHz() const noexcept;

    [[nodiscard]] static SweepRange fromStartStop(std::int64_t start_hz, std::int64_t stop_hz);
    [[nodiscard]] static SweepRange fromCenterSpan(std::int64_t center_hz, std::int64_t span_hz);
    [[nodiscard]] static SweepRange clampToDevice(SweepRange range, std::int64_t min_hz,
                                                  std::int64_t max_hz);
};

struct SweepRangeParse {
    bool ok = false;
    SweepRange range{};
    QString error;
};

[[nodiscard]] SweepRangeParse parseStartStopText(const QString &start_text, const QString &stop_text,
                                                 std::int64_t min_hz = 1,
                                                 std::int64_t max_hz = 0);
[[nodiscard]] SweepRangeParse parseCenterSpanText(const QString &center_text, const QString &span_text,
                                                  std::int64_t min_hz = 1,
                                                  std::int64_t max_hz = 0);

}  // namespace nanovna
