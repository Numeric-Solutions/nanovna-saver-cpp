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
#include <limits>

namespace nanovna {

template <typename T>
T clampValue(T value, T rmin, T rmax)
{
    return value < rmin ? rmin : (value < rmax ? value : rmax);
}

[[nodiscard]] double roundCeil(double value, int digits = 0);
[[nodiscard]] double roundFloor(double value, int digits = 0);
[[nodiscard]] double logFloor125(double x);

struct Format {
    int max_nr_digits = 6;
    bool fix_decimals = false;
    QString space_str{};
    bool assume_infinity = true;
    int min_offset = -10;
    int max_offset = 10;
    bool allow_strip = false;
    bool allways_signed = false;
    double printable_min = -std::numeric_limits<double>::infinity();
    double printable_max = std::numeric_limits<double>::infinity();
    QString unprintable_under{};
    QString unprintable_over{};
    bool parse_sloppy_unit = false;
    bool parse_sloppy_kilo = false;
    double parse_clamp_min = -std::numeric_limits<double>::infinity();
    double parse_clamp_max = std::numeric_limits<double>::infinity();
};

inline const Format kDefaultFormat{};

class Value {
public:
    Value() = default;
    Value(double value, QString unit = {}, Format fmt = kDefaultFormat);
    explicit Value(const QString &text, QString unit = {}, Format fmt = kDefaultFormat);

    [[nodiscard]] QString toString() const;
    [[nodiscard]] double toDouble() const noexcept { return value_; }
    [[nodiscard]] std::int64_t toInt() const;
    [[nodiscard]] double value() const noexcept { return value_; }
    void setValue(double value) noexcept { value_ = value; }
    Value &parse(const QString &text);
    [[nodiscard]] const QString &unit() const noexcept { return unit_; }
    [[nodiscard]] const Format &format() const noexcept { return fmt_; }

private:
    void validateFormat() const;

    double value_ = 0.0;
    QString unit_;
    Format fmt_ = kDefaultFormat;
};

}  // namespace nanovna
