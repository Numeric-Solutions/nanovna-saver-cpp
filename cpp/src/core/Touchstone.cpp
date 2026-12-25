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

#include "core/Touchstone.hpp"

#include <QByteArray>
#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTextStream>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>

namespace nanovna {
namespace {

int fieldIndex(const QString &name)
{
    if (name == QLatin1String("11")) {
        return 0;
    }
    if (name == QLatin1String("21")) {
        return 1;
    }
    if (name == QLatin1String("12")) {
        return 2;
    }
    if (name == QLatin1String("22")) {
        return 3;
    }
    throw std::out_of_range("unknown S-parameter name");
}

Complex lerpComplex(const std::vector<Datapoint> &data, std::int64_t freq_hz)
{
    if (data.empty()) {
        return {};
    }
    if (freq_hz <= data.front().freq_hz) {
        return data.front().z();
    }
    if (freq_hz >= data.back().freq_hz) {
        return data.back().z();
    }
    const auto it = std::lower_bound(
        data.begin(), data.end(), freq_hz,
        [](const Datapoint &dp, std::int64_t f) { return dp.freq_hz < f; });
    if (it->freq_hz == freq_hz) {
        return it->z();
    }
    const Datapoint &hi = *it;
    const Datapoint &lo = *(it - 1);
    const double t = static_cast<double>(freq_hz - lo.freq_hz)
        / static_cast<double>(hi.freq_hz - lo.freq_hz);
    return {lo.re + t * (hi.re - lo.re), lo.im + t * (hi.im - lo.im)};
}

QString pythonExp(int exp)
{
    const QChar sign = exp < 0 ? QLatin1Char('-') : QLatin1Char('+');
    const int mag = std::abs(exp);
    return QStringLiteral("e") + sign
        + QStringLiteral("%1").arg(mag, 2, 10, QLatin1Char('0'));
}

double parseFullDouble(const QString &token)
{
    const QByteArray latin1 = token.toLatin1();
    double value = 0.0;
    const char *begin = latin1.constData();
    const char *end = begin + latin1.size();
    const auto result = std::from_chars(begin, end, value);
    if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(value)) {
        throw std::invalid_argument("invalid Touchstone number");
    }
    return value;
}

}  // namespace

QString pythonFloatStr(double value)
{
    if (std::isnan(value)) {
        return QStringLiteral("nan");
    }
    if (std::isinf(value)) {
        return value < 0.0 ? QStringLiteral("-inf") : QStringLiteral("inf");
    }
    if (value == 0.0) {
        return std::signbit(value) ? QStringLiteral("-0.0") : QStringLiteral("0.0");
    }

    char buf[64];
    std::string digits;
    int exp = 0;
    for (int prec = 1; prec <= 17; ++prec) {
        const auto conv = std::to_chars(buf, buf + sizeof(buf), value,
                                        std::chars_format::scientific, prec - 1);
        if (conv.ec != std::errc{}) {
            continue;
        }
        double parsed = 0.0;
        const auto back = std::from_chars(buf, conv.ptr, parsed);
        if (back.ec == std::errc{} && parsed == value) {
            digits.assign(buf, conv.ptr);
            break;
        }
    }
    if (digits.empty()) {
        const auto conv = std::to_chars(buf, buf + sizeof(buf), value,
                                        std::chars_format::scientific, 16);
        if (conv.ec == std::errc{}) {
            digits.assign(buf, conv.ptr);
        }
    }

    const bool negative = digits[0] == '-';
    std::string body = negative ? digits.substr(1) : digits;
    const auto epos = body.find('e');
    std::string mant = body.substr(0, epos);
    exp = std::stoi(body.substr(epos + 1));
    mant.erase(std::remove(mant.begin(), mant.end(), '.'), mant.end());
    while (mant.size() > 1 && mant.back() == '0') {
        mant.pop_back();
    }

    QString out;
    if (negative) {
        out += QLatin1Char('-');
    }
    if (exp < -4 || exp >= 16) {
        out += QLatin1Char(mant[0]);
        if (mant.size() > 1) {
            out += QLatin1Char('.');
            out += QString::fromStdString(mant.substr(1));
        }
        out += pythonExp(exp);
        return out;
    }

    if (exp >= 0) {
        const int int_digits = exp + 1;
        if (static_cast<int>(mant.size()) <= int_digits) {
            out += QString::fromStdString(mant);
            out += QString(int_digits - static_cast<int>(mant.size()), QLatin1Char('0'));
            out += QStringLiteral(".0");
        } else {
            out += QString::fromStdString(mant.substr(0, static_cast<std::size_t>(int_digits)));
            out += QLatin1Char('.');
            out += QString::fromStdString(mant.substr(static_cast<std::size_t>(int_digits)));
        }
        return out;
    }

    out += QStringLiteral("0.");
    out += QString(-exp - 1, QLatin1Char('0'));
    out += QString::fromStdString(mant);
    return out;
}

int TouchstoneOptions::factor() const
{
    if (unit == QLatin1String("ghz")) {
        return 1'000'000'000;
    }
    if (unit == QLatin1String("mhz")) {
        return 1'000'000;
    }
    if (unit == QLatin1String("khz")) {
        return 1'000;
    }
    return 1;
}

QString TouchstoneOptions::toString() const
{
    return QStringLiteral("# %1 %2 %3 R %4")
        .arg(unit, parameter, format)
        .arg(resistance)
        .toUpper();
}

void TouchstoneOptions::parse(const QString &line)
{
    if (!line.startsWith(QLatin1Char('#'))) {
        throw std::invalid_argument("Not an option line");
    }
    bool punit = false;
    bool pparam = false;
    bool pformat = false;
    bool presist = false;
    const QStringList params = line.mid(1).toLower().split(
        QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    for (int i = 0; i < params.size(); ++i) {
        const QString &p = params[i];
        if ((p == QLatin1String("ghz") || p == QLatin1String("mhz")
             || p == QLatin1String("khz") || p == QLatin1String("hz"))
            && !punit) {
            unit = p;
            punit = true;
        } else if (QStringLiteral("syzgh").contains(p) && p.size() == 1 && !pparam) {
            parameter = p;
            pparam = true;
        } else if ((p == QLatin1String("ma") || p == QLatin1String("db")
                    || p == QLatin1String("ri"))
                   && !pformat) {
            format = p;
            pformat = true;
        } else if (p == QLatin1String("r") && !presist) {
            if (i + 1 >= params.size()) {
                throw std::invalid_argument("Illegal option line");
            }
            ++i;
            const double parsed = parseFullDouble(params[i]);
            if (!(parsed > 0.0) || parsed > static_cast<double>(std::numeric_limits<int>::max())) {
                throw std::invalid_argument("Illegal option line");
            }
            resistance = static_cast<int>(parsed);
            presist = true;
        } else {
            throw std::invalid_argument("Illegal option line");
        }
    }
}

Touchstone::Touchstone(QString filename_)
    : filename(std::move(filename_))
{
}

const std::vector<Datapoint> &Touchstone::s(const QString &name) const
{
    return sdata_[static_cast<std::size_t>(fieldIndex(name))];
}

Datapoint Touchstone::sFreq(const QString &name, std::int64_t freq_hz) const
{
    const Complex z = interpolate(name, freq_hz);
    return {freq_hz, z.real(), z.imag()};
}

void Touchstone::swap()
{
    std::swap(sdata_[0], sdata_[3]);
    std::swap(sdata_[1], sdata_[2]);
}

std::int64_t Touchstone::minFreq() const
{
    if (s11().empty()) {
        throw std::out_of_range("Touchstone has no S11 data");
    }
    return s11().front().freq_hz;
}

std::int64_t Touchstone::maxFreq() const
{
    if (s11().empty()) {
        throw std::out_of_range("Touchstone has no S11 data");
    }
    return s11().back().freq_hz;
}

void Touchstone::genInterpolation()
{
}

void Touchstone::genInterpolationS11()
{
}

Complex Touchstone::interpolate(const QString &name, std::int64_t freq_hz) const
{
    return lerpComplex(s(name), freq_hz);
}

void Touchstone::load()
{
    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        throw std::runtime_error("failed to open Touchstone file");
    }
    loads(QString::fromUtf8(file.readAll()));
}

void Touchstone::loads(const QString &text)
{
    loadsOrThrow(text);
}

QString Touchstone::parseComments(const QStringList &lines, int *index)
{
    while (*index < lines.size()) {
        const QString line = lines[*index].trimmed();
        ++(*index);
        if (line.startsWith(QLatin1Char('!'))) {
            comments.append(line);
            continue;
        }
        return line;
    }
    return {};
}

void Touchstone::appendLineData(std::int64_t freq_hz, const QStringList &data)
{
    int field = 0;
    for (int i = 0; i + 1 < data.size(); i += 2) {
        const double a = parseFullDouble(data[i]);
        const double b = parseFullDouble(data[i + 1]);
        Complex z;
        if (opts.format == QLatin1String("ri")) {
            z = {a, b};
        } else if (opts.format == QLatin1String("ma")) {
            z = std::polar(a, b * 3.14159265358979323846 / 180.0);
        } else {
            z = std::polar(std::pow(10.0, a / 20.0),
                           b * 3.14159265358979323846 / 180.0);
        }
        if (field < 4) {
            sdata_[static_cast<std::size_t>(field)].push_back(
                Datapoint{freq_hz, z.real(), z.imag()});
        }
        ++field;
    }
}

void Touchstone::loadsOrThrow(const QString &text)
{
    const QStringList lines = text.split(QLatin1Char('\n'));
    int index = 0;
    const QString opts_line = parseComments(lines, &index);
    opts.parse(opts_line);

    bool need_reorder = false;
    double prev_freq = 0.0;
    int prev_len = 0;
    for (; index < lines.size(); ++index) {
        QString line = lines[index].trimmed();
        if (line.isEmpty()) {
            continue;
        }
        if (line.startsWith(QLatin1Char('!'))) {
            comments.append(line);
            continue;
        }
        const qsizetype bang = line.indexOf(QLatin1Char('!'));
        if (bang >= 0) {
            line = line.left(bang);
        }
        const QStringList parts = line.split(
            QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        if (parts.size() < 3) {
            throw std::invalid_argument("incomplete Touchstone line");
        }
        const double freq_raw = parseFullDouble(parts[0]) * static_cast<double>(opts.factor());
        if (!std::isfinite(freq_raw)
            || freq_raw < static_cast<double>(std::numeric_limits<std::int64_t>::min())
            || freq_raw > static_cast<double>(std::numeric_limits<std::int64_t>::max())) {
            throw std::invalid_argument("Touchstone frequency out of range");
        }
        const auto freq_hz = static_cast<std::int64_t>(std::nearbyint(freq_raw));
        QStringList data = parts.mid(1);
        const int data_len = static_cast<int>(data.size());
        if (data_len % 2 != 0) {
            throw std::invalid_argument("Data values aren't pairs");
        }
        if (static_cast<double>(freq_hz) <= prev_freq) {
            need_reorder = true;
        }
        prev_freq = static_cast<double>(freq_hz);
        if (prev_len == 0) {
            prev_len = data_len;
        } else if (data_len != prev_len) {
            throw std::invalid_argument("Inconsistent number of pairs");
        }
        appendLineData(freq_hz, data);
    }
    if (need_reorder) {
        for (auto &datalist : sdata_) {
            std::stable_sort(datalist.begin(), datalist.end(),
                             [](const Datapoint &a, const Datapoint &b) {
                                 return a.freq_hz < b.freq_hz;
                             });
        }
    }
}

void Touchstone::save(int nr_params)
{
    const QString text = saves(nr_params);
    QSaveFile file(filename);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        throw std::runtime_error("failed to write Touchstone file");
    }
    QTextStream out(&file);
    out << text;
    if (out.status() != QTextStream::Ok) {
        throw std::runtime_error("failed to write Touchstone file");
    }
    out.flush();
    if (!file.commit()) {
        throw std::runtime_error("failed to write Touchstone file");
    }
}

QString Touchstone::saves(int nr_params) const
{
    if (nr_params != 1 && nr_params != 4) {
        throw std::invalid_argument("nr_params must be 1 or 4");
    }
    if (nr_params == 4) {
        if (s21().size() != s11().size() || s12().size() != s11().size()
            || s22().size() != s11().size()) {
            throw std::invalid_argument("saves(4) requires complete 2-port data");
        }
    }
    QString ts = QStringLiteral("# HZ S RI R 50\n");
    for (int i = 0; i < static_cast<int>(s11().size()); ++i) {
        const Datapoint &dp_s11 = s11()[static_cast<std::size_t>(i)];
        ts += QString::number(dp_s11.freq_hz);
        ts += QLatin1Char(' ');
        ts += pythonFloatStr(dp_s11.re);
        ts += QLatin1Char(' ');
        ts += pythonFloatStr(dp_s11.im);
        for (int j = 1; j < nr_params; ++j) {
            if (static_cast<std::size_t>(i) >= sdata_[static_cast<std::size_t>(j)].size()) {
                throw std::invalid_argument("saves port count exceeds available data");
            }
            const Datapoint &dp = sdata_[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)];
            if (dp.freq_hz != dp_s11.freq_hz) {
                throw std::runtime_error("Frequencies of sdata not correlated");
            }
            ts += QLatin1Char(' ');
            ts += pythonFloatStr(dp.re);
            ts += QLatin1Char(' ');
            ts += pythonFloatStr(dp.im);
        }
        ts += QLatin1Char('\n');
    }
    return ts;
}

}  // namespace nanovna
