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

#include "core/SITools.hpp"

#include <QChar>
#include <QStringList>

#include <charconv>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>

namespace nanovna {
namespace {

const QStringList kPrefixes = {
    QStringLiteral("q"), QStringLiteral("r"), QStringLiteral("y"), QStringLiteral("z"),
    QStringLiteral("a"), QStringLiteral("f"), QStringLiteral("p"), QStringLiteral("n"),
    QStringLiteral("µ"), QStringLiteral("m"), QStringLiteral(""),  QStringLiteral("k"),
    QStringLiteral("M"), QStringLiteral("G"), QStringLiteral("T"), QStringLiteral("P"),
    QStringLiteral("E"), QStringLiteral("Z"), QStringLiteral("Y"), QStringLiteral("R"),
    QStringLiteral("Q"),
};

int prefixIndex(const QString &token)
{
    return static_cast<int>(kPrefixes.indexOf(token));
}

QString formatFixed(double value, int decimals, bool always_signed)
{
    char buf[128];
    const auto result =
        std::to_chars(buf, buf + sizeof(buf), value, std::chars_format::fixed, decimals);
    if (result.ec != std::errc{}) {
        return QString::number(value, 'g', 12);
    }
    QString text = QString::fromLatin1(buf, static_cast<int>(result.ptr - buf));
    if (always_signed && value >= 0.0 && !text.startsWith(QLatin1Char('+'))) {
        text.prepend(QLatin1Char('+'));
    }
    return text;
}

}  // namespace

double roundCeil(double value, int digits)
{
    const double factor = std::pow(10.0, -digits);
    return factor * std::ceil(value / factor);
}

double roundFloor(double value, int digits)
{
    const double factor = std::pow(10.0, -digits);
    return factor * std::floor(value / factor);
}

double logFloor125(double x)
{
    const double log_base = std::pow(10.0, std::floor(std::log10(x)));
    const double log_factor = x / log_base;
    if (log_factor >= 5.0) {
        return 5.0 * log_base;
    }
    return log_factor >= 2.0 ? 2.0 * log_base : log_base;
}

Value::Value(double value, QString unit, Format fmt)
    : value_(value)
    , unit_(std::move(unit))
    , fmt_(std::move(fmt))
{
    validateFormat();
}

Value::Value(const QString &text, QString unit, Format fmt)
    : unit_(std::move(unit))
    , fmt_(std::move(fmt))
{
    validateFormat();
    value_ = std::numeric_limits<double>::quiet_NaN();
    if (text.toLower() != QLatin1String("nan")) {
        parse(text);
    }
}

void Value::validateFormat() const
{
    if (fmt_.max_nr_digits < 1 || fmt_.max_nr_digits > 30) {
        throw std::invalid_argument("max_nr_digits out of range");
    }
    if (fmt_.min_offset < -10 || fmt_.max_offset > 10
        || fmt_.min_offset > fmt_.max_offset) {
        throw std::invalid_argument("offset out of range");
    }
    if (!(fmt_.parse_clamp_min < fmt_.parse_clamp_max)) {
        throw std::invalid_argument("parse clamp range invalid");
    }
    if (!(fmt_.printable_min < fmt_.printable_max)) {
        throw std::invalid_argument("printable range invalid");
    }
}

QString Value::toString() const
{
    const Format &fmt = fmt_;
    if (std::isnan(value_)) {
        return QStringLiteral("-") + fmt.space_str + unit_;
    }
    if (fmt.assume_infinity
        && std::abs(value_) >= std::pow(10.0, (fmt.max_offset + 1) * 3)) {
        return (value_ < 0.0 ? QStringLiteral("-") : QString())
            + QString(QChar(0x221E)) + fmt.space_str + unit_;
    }
    if (value_ < fmt.printable_min) {
        return fmt.unprintable_under + unit_;
    }
    if (value_ > fmt.printable_max) {
        return fmt.unprintable_over + unit_;
    }

    int offset = 0;
    if (value_ != 0.0) {
        const double logv = std::log10(std::abs(value_));
        const int raw = static_cast<int>(std::floor(logv / 3.0));
        offset = clampValue(raw, fmt.min_offset, fmt.max_offset);
    }

    const double real = value_ / std::pow(10.0, offset * 3);
    int decimals = 0;
    if (fmt.max_nr_digits >= 3) {
        int max_digits = fmt.max_nr_digits;
        if (!fmt.fix_decimals && std::abs(real) < 10.0) {
            ++max_digits;
        }
        if (!fmt.fix_decimals && std::abs(real) < 100.0) {
            ++max_digits;
        }
        decimals = max_digits - 3;
    }

    QString result = formatFixed(real, decimals, fmt.allways_signed);
    if (result.toDouble() == 0.0) {
        offset = 0;
    }
    if (fmt.allow_strip && result.contains(QLatin1Char('.'))) {
        while (result.endsWith(QLatin1Char('0'))) {
            result.chop(1);
        }
        if (result.endsWith(QLatin1Char('.'))) {
            result.chop(1);
        }
    }
    return result + fmt.space_str + kPrefixes.at(offset + 10) + unit_;
}

std::int64_t Value::toInt() const
{
    return static_cast<std::int64_t>(std::nearbyint(value_));
}

Value &Value::parse(const QString &text)
{
    QString value = text;
    value.remove(QLatin1Char(' '));

    if (!unit_.isEmpty()
        && (value.endsWith(unit_)
            || (fmt_.parse_sloppy_unit
                && value.endsWith(unit_, Qt::CaseInsensitive)))) {
        value.chop(unit_.size());
    }

    if (value.isEmpty()) {
        throw std::invalid_argument("empty SI value");
    }

    double factor = 1.0;
    if (fmt_.parse_sloppy_kilo) {
        const QChar last = value.back();
        if (last == QLatin1Char('K') || last == QLatin1Char('m')
            || last == QLatin1Char('g')) {
            value.chop(1);
            if (last == QLatin1Char('K')) {
                value.append(QLatin1Char('k'));
            } else if (last == QLatin1Char('m')) {
                value.append(QLatin1Char('M'));
            } else {
                value.append(QLatin1Char('G'));
            }
        }
    }

    const QString last = value.right(1);
    const int idx = prefixIndex(last);
    if (idx >= 0 && last != QStringLiteral("")) {
        factor = std::pow(10.0, (idx - 10) * 3);
        value.chop(1);
    }

    const QString inf = QString(QChar(0x221E));
    if (fmt_.assume_infinity && value == inf) {
        value_ = std::numeric_limits<double>::infinity();
    } else if (fmt_.assume_infinity && value == (QStringLiteral("-") + inf)) {
        value_ = -std::numeric_limits<double>::infinity();
    } else {
        bool ok = false;
        const double parsed = value.toDouble(&ok);
        if (!ok) {
            throw std::invalid_argument("invalid SI value");
        }
        value_ = clampValue(parsed * factor, fmt_.parse_clamp_min, fmt_.parse_clamp_max);
    }
    return *this;
}

}  // namespace nanovna
