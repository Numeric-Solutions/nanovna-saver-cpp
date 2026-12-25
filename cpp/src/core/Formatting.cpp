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

#include "core/Formatting.hpp"

#include <QChar>

#include <charconv>
#include <cmath>
#include <stdexcept>
#include <system_error>

namespace nanovna {
namespace {

const Format kFmtFreq{};
const Format kFmtFreqShort{.max_nr_digits = 4};
const Format kFmtFreqSpace{.space_str = QStringLiteral(" ")};
const Format kFmtFreqSweep{.max_nr_digits = 9, .allow_strip = true};
const Format kFmtFreqInputs{.max_nr_digits = 10,
                            .allow_strip = true,
                            .printable_min = 0.0,
                            .unprintable_under = QStringLiteral("- ")};
const Format kFmtQFactor{.max_nr_digits = 4,
                         .assume_infinity = false,
                         .min_offset = 0,
                         .max_offset = 0,
                         .allow_strip = true};
const Format kFmtGroupDelay{.max_nr_digits = 5, .space_str = QStringLiteral(" ")};
const Format kFmtReact{.max_nr_digits = 5,
                       .space_str = QStringLiteral(" "),
                       .allow_strip = true};
const Format kFmtComplex{.max_nr_digits = 3,
                         .allow_strip = true,
                         .printable_min = 0.0,
                         .unprintable_under = QStringLiteral("- ")};
const Format kFmtComplexNeg{.max_nr_digits = 3, .allow_strip = true};
const Format kFmtShort{.max_nr_digits = 4};
const Format kFmtWavelength{.max_nr_digits = 4, .space_str = QStringLiteral(" ")};
const Format kFmtParse{.parse_sloppy_unit = true,
                       .parse_sloppy_kilo = true,
                       .parse_clamp_min = 0.0};
const Format kFmtParseValue{.parse_sloppy_unit = true, .parse_sloppy_kilo = true};

QString formatFixed(double val, int decimals)
{
    char buf[128];
    const auto result =
        std::to_chars(buf, buf + sizeof(buf), val, std::chars_format::fixed, decimals);
    if (result.ec != std::errc{}) {
        return QString::number(val, 'g', 12);
    }
    return QString::fromLatin1(buf, static_cast<int>(result.ptr - buf));
}

}  // namespace

QString formatFrequency(double freq_hz)
{
    return Value(freq_hz, QStringLiteral("Hz"), kFmtFreq).toString();
}

QString formatFrequencyInputs(double freq_hz)
{
    return Value(freq_hz, QStringLiteral("Hz"), kFmtFreqInputs).toString();
}

QString formatFrequencyShort(double freq_hz)
{
    return Value(freq_hz, QStringLiteral("Hz"), kFmtFreqShort).toString();
}

QString formatFrequencyChart(double freq_hz)
{
    return Value(freq_hz, {}, kFmtFreqShort).toString();
}

QString formatFrequencyChart2(double freq_hz)
{
    return Value(freq_hz, {}, kFmtFreq).toString();
}

QString formatFrequencySpace(double freq_hz, const Format &fmt)
{
    return Value(freq_hz, QStringLiteral("Hz"), fmt).toString();
}

QString formatFrequencySweep(double freq_hz)
{
    return Value(freq_hz, QStringLiteral("Hz"), kFmtFreqSweep).toString();
}

QString formatGain(double val, bool invert)
{
    if (invert) {
        val = -val;
    }
    return formatFixed(val, 3) + QStringLiteral(" dB");
}

QString formatQFactor(double val, bool allow_negative)
{
    if ((!allow_negative && val < 0.0) || std::abs(val) > 10000.0) {
        return QString(QChar(0x221E));
    }
    return Value(val, {}, kFmtQFactor).toString();
}

QString formatVswr(double val)
{
    return formatFixed(val, 3);
}

QString formatMagnitude(double val)
{
    return formatFixed(val, 3);
}

QString formatResistance(double val, bool allow_negative)
{
    if (!allow_negative && val < 0.0) {
        return QStringLiteral("- ") + QChar(0x2126);
    }
    return Value(val, QString(QChar(0x2126)), kFmtReact).toString();
}

QString formatCapacitance(double val, bool allow_negative)
{
    if (!allow_negative && val < 0.0) {
        return QStringLiteral("- pF");
    }
    return Value(val, QStringLiteral("F"), kFmtReact).toString();
}

QString formatInductance(double val, bool allow_negative)
{
    if (!allow_negative && val < 0.0) {
        return QStringLiteral("- nH");
    }
    return Value(val, QStringLiteral("H"), kFmtReact).toString();
}

QString formatGroupDelay(double val)
{
    return Value(val, QStringLiteral("s"), kFmtGroupDelay).toString();
}

QString formatPhase(double val_rad)
{
    const double deg = val_rad * 180.0 / 3.14159265358979323846;
    return formatFixed(deg, 2) + QChar(0x00B0);
}

QString formatComplexAdm(Complex z, bool allow_negative)
{
    if (z.real() == 0.0 && z.imag() == 0.0) {
        return QStringLiteral("- S");
    }
    const Complex adm = Complex{1.0, 0.0} / z;
    const Format &fmt_re = allow_negative ? kFmtComplexNeg : kFmtComplex;
    const QString re = Value(adm.real(), {}, fmt_re).toString();
    const QString im = Value(std::abs(adm.imag()), {}, kFmtComplex).toString();
    return re + (adm.imag() < 0.0 ? QStringLiteral("-") : QStringLiteral("+"))
        + QStringLiteral("j") + im + QStringLiteral(" S");
}

QString formatComplexImp(Complex z, bool allow_negative)
{
    const Format &fmt_re = allow_negative ? kFmtComplexNeg : kFmtComplex;
    const QString re = Value(z.real(), {}, fmt_re).toString();
    const QString im = Value(std::abs(z.imag()), {}, kFmtComplex).toString();
    return re + (z.imag() < 0.0 ? QStringLiteral("-") : QStringLiteral("+"))
        + QStringLiteral("j") + im + QLatin1Char(' ') + QChar(0x2126);
}

QString formatWavelength(double length_m)
{
    return Value(length_m, QStringLiteral("m"), kFmtWavelength).toString();
}

QString formatYAxis(double val, const QString &unit)
{
    return Value(val, unit, kFmtShort).toString();
}

std::int64_t parseFrequency(const QString &freq)
{
    try {
        return Value(freq, QStringLiteral("Hz"), kFmtParse).toInt();
    } catch (const std::exception &) {
        return -1;
    }
}

double parseValue(const QString &val, const QString &unit, const Format &fmt)
{
    try {
        QString normalized = val;
        normalized.replace(QLatin1Char(','), QLatin1Char('.'));
        return Value(normalized, unit, fmt).toDouble();
    } catch (const std::exception &) {
        return 0.0;
    }
}

}  // namespace nanovna
