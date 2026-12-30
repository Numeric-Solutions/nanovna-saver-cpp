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

#include "core/Calibration.hpp"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QFileDevice>
#include <QSaveFile>
#include <QTextStream>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <system_error>

namespace nanovna {
namespace {

Complex lerpComplex(const std::vector<std::int64_t> &freqs,
                    const std::vector<Complex> &values,
                    std::int64_t freq_hz)
{
    if (freqs.empty()) {
        return {};
    }
    if (freq_hz <= freqs.front()) {
        return values.front();
    }
    if (freq_hz >= freqs.back()) {
        return values.back();
    }
    const auto it = std::lower_bound(freqs.begin(), freqs.end(), freq_hz);
    const auto idx = static_cast<std::size_t>(it - freqs.begin());
    if (*it == freq_hz) {
        return values[idx];
    }
    const double t = static_cast<double>(freq_hz - freqs[idx - 1])
        / static_cast<double>(freqs[idx] - freqs[idx - 1]);
    const Complex lo = values[idx - 1];
    const Complex hi = values[idx];
    return {lo.real() + t * (hi.real() - lo.real()),
            lo.imag() + t * (hi.imag() - lo.imag())};
}

QString formatRoundTrip(double value)
{
    char buf[64];
    const auto result =
        std::to_chars(buf, buf + sizeof(buf), value, std::chars_format::general, 17);
    if (result.ec != std::errc{}) {
        return QString::number(value, 'g', 17);
    }
    return QString::fromLatin1(buf, static_cast<int>(result.ptr - buf));
}

void appendComplexPair(QString &out, Complex z)
{
    out += QLatin1Char(' ');
    out += formatRoundTrip(z.real());
    out += QLatin1Char(' ');
    out += formatRoundTrip(z.imag());
}

bool parseComplexPair(const QStringList &parts, int index, Complex *out)
{
    if (index + 1 >= parts.size()) {
        return false;
    }
    bool ok_r = false;
    bool ok_i = false;
    const double re = parts[index].toDouble(&ok_r);
    const double im = parts[index + 1].toDouble(&ok_i);
    if (!ok_r || !ok_i) {
        return false;
    }
    *out = {re, im};
    return true;
}

}  // namespace

Datapoint correctDelay(const Datapoint &dp, double delay_s, bool reflect)
{
    const double mult = reflect ? 2.0 : 1.0;
    const Complex corr = dp.z()
        * std::exp(Complex{0.0, 1.0} * 2.0 * std::numbers::pi * static_cast<double>(dp.freq_hz)
                   * delay_s * -1.0 * mult);
    return {dp.freq_hz, corr.real(), corr.imag()};
}

void CalDataSet::clear()
{
    notes.clear();
    data_.clear();
}

CalDataSet &CalDataSet::fromStr(const QString &text)
{
    clear();
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1Char('!'))) {
            notes += line.mid(2) + QLatin1Char('\n');
            continue;
        }
        if (line.startsWith(QLatin1Char('#'))
            && line.contains(QStringLiteral("ShortR"), Qt::CaseInsensitive)) {
            continue;
        }
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        const QStringList parts = line.split(
            QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        if (parts.size() < 7) {
            continue;
        }
        bool ok = false;
        const auto freq = parts[0].toLongLong(&ok);
        if (!ok) {
            continue;
        }
        Complex z;
        if (parseComplexPair(parts, 1, &z)) {
            insert(QStringLiteral("short"), {freq, z.real(), z.imag()});
        }
        if (parseComplexPair(parts, 3, &z)) {
            insert(QStringLiteral("open"), {freq, z.real(), z.imag()});
        }
        if (parseComplexPair(parts, 5, &z)) {
            insert(QStringLiteral("load"), {freq, z.real(), z.imag()});
        }
        if (parts.size() >= 9 && parseComplexPair(parts, 7, &z)) {
            insert(QStringLiteral("through"), {freq, z.real(), z.imag()});
        }
        if (parts.size() >= 13 && parseComplexPair(parts, 9, &z)) {
            insert(QStringLiteral("thrurefl"), {freq, z.real(), z.imag()});
            if (parseComplexPair(parts, 11, &z)) {
                insert(QStringLiteral("isolation"), {freq, z.real(), z.imag()});
            }
        } else if (parts.size() >= 11 && parseComplexPair(parts, 9, &z)) {
            // Short 2-port files store isolation in the thrurefl columns.
            insert(QStringLiteral("isolation"), {freq, z.real(), z.imag()});
        }
    }
    return *this;
}

void CalDataSet::insert(const QString &name, const Datapoint &dp)
{
    CalData &cal = data_[dp.freq_hz];
    cal.freq_hz = dp.freq_hz;
    if (name == QLatin1String("short")) {
        cal.short_m = dp.z();
        cal.has_short = true;
    } else if (name == QLatin1String("open")) {
        cal.open_m = dp.z();
        cal.has_open = true;
    } else if (name == QLatin1String("load")) {
        cal.load_m = dp.z();
        cal.has_load = true;
    } else if (name == QLatin1String("through")) {
        cal.through = dp.z();
        cal.has_through = true;
    } else if (name == QLatin1String("thrurefl")) {
        cal.thrurefl = dp.z();
        cal.has_thrurefl = true;
    } else if (name == QLatin1String("isolation")) {
        cal.isolation = dp.z();
        cal.has_isolation = true;
    } else {
        throw std::out_of_range("unknown calibration field");
    }
}

std::vector<std::int64_t> CalDataSet::frequencies() const
{
    std::vector<std::int64_t> freqs;
    freqs.reserve(data_.size());
    for (const auto &entry : data_) {
        freqs.push_back(entry.first);
    }
    return freqs;
}

std::int64_t CalDataSet::freqMin() const
{
    return data_.empty() ? 0 : data_.begin()->first;
}

std::int64_t CalDataSet::freqMax() const
{
    return data_.empty() ? 0 : data_.rbegin()->first;
}

CalData &CalDataSet::at(std::int64_t freq_hz)
{
    return data_.at(freq_hz);
}

const CalData &CalDataSet::at(std::int64_t freq_hz) const
{
    return data_.at(freq_hz);
}

bool CalDataSet::contains(std::int64_t freq_hz) const
{
    return data_.find(freq_hz) != data_.end();
}

int CalDataSet::sizeOf(const QString &name) const
{
    int count = 0;
    for (const auto &entry : data_) {
        const CalData &cal = entry.second;
        if ((name == QLatin1String("short") && cal.has_short)
            || (name == QLatin1String("open") && cal.has_open)
            || (name == QLatin1String("load") && cal.has_load)
            || (name == QLatin1String("through") && cal.has_through)
            || (name == QLatin1String("thrurefl") && cal.has_thrurefl)
            || (name == QLatin1String("isolation") && cal.has_isolation)) {
            ++count;
        }
    }
    return count;
}

bool CalDataSet::complete1Port() const
{
    if (data_.empty()) {
        return false;
    }
    for (const auto &entry : data_) {
        const CalData &cal = entry.second;
        if (!cal.has_short || !cal.has_open || !cal.has_load) {
            return false;
        }
    }
    return true;
}

bool CalDataSet::complete2Port() const
{
    if (!complete1Port()) {
        return false;
    }
    for (const auto &entry : data_) {
        const CalData &cal = entry.second;
        if (!cal.has_through || !cal.has_thrurefl || !cal.has_isolation) {
            return false;
        }
    }
    return true;
}

QString CalDataSet::toString() const
{
    if (!complete1Port()) {
        return {};
    }
    QString out = QStringLiteral("# Calibration data for NanoVNA-Saver\n");
    const QStringList note_lines = notes.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &note : note_lines) {
        out += QStringLiteral("! ") + note + QLatin1Char('\n');
    }
    out += QStringLiteral("# Hz ShortR ShortI OpenR OpenI LoadR LoadI");
    if (complete2Port()) {
        out += QStringLiteral(
            " ThroughR ThroughI ThrureflR ThrureflI IsolationR IsolationI\n");
    } else {
        out += QLatin1Char('\n');
    }
    for (const auto freq : frequencies()) {
        const CalData &c = data_.at(freq);
        out += QString::number(c.freq_hz);
        appendComplexPair(out, c.short_m);
        appendComplexPair(out, c.open_m);
        appendComplexPair(out, c.load_m);
        if (c.has_through) {
            appendComplexPair(out, c.through);
            appendComplexPair(out, c.thrurefl);
            appendComplexPair(out, c.isolation);
        }
        out += QLatin1Char('\n');
    }
    return out;
}

void Calibration::insert(const QString &name, const std::vector<Datapoint> &data)
{
    for (const Datapoint &dp : data) {
        dataset.insert(name, dp);
    }
}

int Calibration::size() const
{
    return static_cast<int>(dataset.frequencies().size());
}

int Calibration::dataSize(const QString &name) const
{
    return dataset.sizeOf(name);
}

bool Calibration::isValid1Port() const
{
    return dataset.complete1Port();
}

bool Calibration::isValid2Port() const
{
    return dataset.complete2Port();
}

Complex Calibration::gammaShort(std::int64_t freq_hz)
{
    if (cal_element.short_state == QLatin1String("IDEAL")) {
        return kIdealShort;
    }
    if (cal_element.short_state == QLatin1String("FILE")) {
        if (cal_element.short_touchstone.s11().empty()) {
            throw std::runtime_error("short calibration file is empty or failed to load");
        }
        cal_element.short_touchstone.genInterpolationS11();
        const Datapoint dp =
            cal_element.short_touchstone.sFreq(QStringLiteral("11"), freq_hz);
        return dp.z();
    }
    const double f = static_cast<double>(freq_hz);
    const Complex zsp{
        0.0,
        2.0 * std::numbers::pi * f
            * (cal_element.short_l0 + cal_element.short_l1 * f
               + cal_element.short_l2 * f * f + cal_element.short_l3 * f * f * f)};
    return ((zsp / 50.0 - 1.0) / (zsp / 50.0 + 1.0))
        * std::exp(Complex{0.0, -4.0 * std::numbers::pi * f * cal_element.short_length});
}

Complex Calibration::gammaOpen(std::int64_t freq_hz)
{
    if (cal_element.open_state == QLatin1String("IDEAL")) {
        return kIdealOpen;
    }
    if (cal_element.open_state == QLatin1String("FILE")) {
        if (cal_element.open_touchstone.s11().empty()) {
            throw std::runtime_error("open calibration file is empty or failed to load");
        }
        cal_element.open_touchstone.genInterpolationS11();
        const Datapoint dp =
            cal_element.open_touchstone.sFreq(QStringLiteral("11"), freq_hz);
        return dp.z();
    }
    const double f = static_cast<double>(freq_hz);
    const Complex zop{
        0.0,
        2.0 * std::numbers::pi * f
            * (cal_element.open_c0 + cal_element.open_c1 * f + cal_element.open_c2 * f * f
               + cal_element.open_c3 * f * f * f)};
    return ((1.0 - 50.0 * zop) / (1.0 + 50.0 * zop))
        * std::exp(Complex{0.0, -4.0 * std::numbers::pi * f * cal_element.open_length});
}

Complex Calibration::gammaLoad(std::int64_t freq_hz)
{
    if (cal_element.load_state == QLatin1String("IDEAL")) {
        return kIdealLoad;
    }
    if (cal_element.load_state == QLatin1String("FILE")) {
        if (cal_element.load_touchstone.s11().empty()) {
            throw std::runtime_error("load calibration file is empty or failed to load");
        }
        cal_element.load_touchstone.genInterpolationS11();
        const Datapoint dp =
            cal_element.load_touchstone.sFreq(QStringLiteral("11"), freq_hz);
        return dp.z();
    }
    const double f = static_cast<double>(freq_hz);
    Complex zl{cal_element.load_r, 0.0};
    if (cal_element.load_c > 0.0) {
        zl = cal_element.load_r
            / Complex{1.0, 2.0 * cal_element.load_r * std::numbers::pi * f * cal_element.load_c};
    }
    if (cal_element.load_l > 0.0) {
        zl += Complex{0.0, 2.0 * std::numbers::pi * f * cal_element.load_l};
    }
    return ((zl / 50.0 - 1.0) / (zl / 50.0 + 1.0))
        * std::exp(Complex{0.0, -4.0 * std::numbers::pi * f * cal_element.load_length});
}

Complex Calibration::gammaThrough(std::int64_t freq_hz) const
{
    if (cal_element.through_is_ideal) {
        return kIdealThrough;
    }
    return std::exp(Complex{
        0.0, -2.0 * std::numbers::pi * cal_element.through_length * static_cast<double>(freq_hz)});
}

void Calibration::calcPort1(std::int64_t freq_hz, CalData &cal)
{
    const Complex g1 = gammaShort(freq_hz);
    const Complex g2 = gammaOpen(freq_hz);
    const Complex g3 = gammaLoad(freq_hz);
    const Complex gm1 = cal.short_m;
    const Complex gm2 = cal.open_m;
    const Complex gm3 = cal.load_m;

    const Complex denominator = g1 * (g2 - g3) * gm1 + g2 * g3 * gm2 - g2 * g3 * gm3
        - (g2 * gm2 - g3 * gm3) * g1;
    if (denominator.real() == 0.0 && denominator.imag() == 0.0) {
        throw std::runtime_error("calibration denominator is zero");
    }
    cal.e00 = -(((g2 * gm3 - g3 * gm3) * g1 * gm2
                 - (g2 * g3 * gm2 - g2 * g3 * gm3 - (g3 * gm2 - g2 * gm3) * g1) * gm1)
                / denominator);
    cal.e11 = ((g2 - g3) * gm1 - g1 * (gm2 - gm3) + g3 * gm2 - g2 * gm3) / denominator;
    cal.delta_e = -(((g1 * (gm2 - gm3) - g2 * gm2 + g3 * gm3) * gm1
                     + (g2 * gm3 - g3 * gm3) * gm2)
                    / denominator);
}

void Calibration::calcPort2(std::int64_t freq_hz, CalData &cal)
{
    const Complex gt = gammaThrough(freq_hz);
    const Complex gm4 = cal.through;
    const Complex gm5 = cal.thrurefl;
    const Complex gm6 = cal.isolation;
    const Complex gm7 = gm5 - cal.e00;

    cal.e30 = cal.isolation;
    cal.e10e01 = cal.e00 * cal.e11 - cal.delta_e;
    const Complex denom = gm7 * cal.e11 * gt * gt + cal.e10e01 * gt * gt;
    if ((denom.real() == 0.0 && denom.imag() == 0.0)
        || (gt.real() == 0.0 && gt.imag() == 0.0)) {
        throw std::runtime_error("calibration port-2 denominator is zero");
    }
    cal.e22 = gm7 / denom;
    cal.e10e32 = (gm4 - gm6) * (Complex{1.0, 0.0} - cal.e11 * cal.e22 * gt * gt) / gt;
}

void Calibration::calcCorrections()
{
    is_calculated = false;
    if (!isValid1Port()) {
        throw std::invalid_argument(
            "All of short, open and load calibration steps must be completed");
    }
    try {
        for (auto &entry : dataset.data()) {
            calcPort1(entry.first, entry.second);
            if (isValid2Port()) {
                calcPort2(entry.first, entry.second);
            }
        }
        genInterpolation();
        is_calculated = true;
    } catch (...) {
        is_calculated = false;
        throw;
    }
}

void Calibration::genInterpolation()
{
    interp_freqs_ = dataset.frequencies();
    interp_.clear();
    const QStringList names = {QStringLiteral("e00"),     QStringLiteral("e11"),
                               QStringLiteral("delta_e"), QStringLiteral("e10e01"),
                               QStringLiteral("e30"),     QStringLiteral("e22"),
                               QStringLiteral("e10e32")};
    for (const QString &name : names) {
        interp_[name] = {};
        interp_[name].reserve(interp_freqs_.size());
    }
    for (const auto freq : interp_freqs_) {
        const CalData &c = dataset.at(freq);
        interp_[QStringLiteral("e00")].push_back(c.e00);
        interp_[QStringLiteral("e11")].push_back(c.e11);
        interp_[QStringLiteral("delta_e")].push_back(c.delta_e);
        interp_[QStringLiteral("e10e01")].push_back(c.e10e01);
        interp_[QStringLiteral("e30")].push_back(c.e30);
        interp_[QStringLiteral("e22")].push_back(c.e22);
        interp_[QStringLiteral("e10e32")].push_back(c.e10e32);
    }
}

Complex Calibration::interpTerm(const QString &name, std::int64_t freq_hz) const
{
    return lerpComplex(interp_freqs_, interp_.at(name), freq_hz);
}

Datapoint Calibration::correct11(const Datapoint &dp) const
{
    const Complex s11 = (dp.z() - interpTerm(QStringLiteral("e00"), dp.freq_hz))
        / ((dp.z() * interpTerm(QStringLiteral("e11"), dp.freq_hz))
           - interpTerm(QStringLiteral("delta_e"), dp.freq_hz));
    return {dp.freq_hz, s11.real(), s11.imag()};
}

Datapoint Calibration::correct21(const Datapoint &dp, const Datapoint &dp11) const
{
    Complex s21 = (dp.z() - interpTerm(QStringLiteral("e30"), dp.freq_hz))
        / interpTerm(QStringLiteral("e10e32"), dp.freq_hz);
    s21 = s21
        * (interpTerm(QStringLiteral("e10e01"), dp.freq_hz)
           / (interpTerm(QStringLiteral("e11"), dp.freq_hz) * dp11.z()
              - interpTerm(QStringLiteral("delta_e"), dp.freq_hz)));
    return {dp.freq_hz, s21.real(), s21.imag()};
}

void Calibration::save(const QString &filename) const
{
    CalDataSet copy = dataset;
    copy.notes = notes.join(QLatin1Char('\n'));
    if (!isValid1Port()) {
        throw std::invalid_argument("Not a valid calibration");
    }
    QSaveFile file(filename);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        throw std::runtime_error(
            QStringLiteral("failed to write calibration: %1").arg(file.errorString()).toStdString());
    }
    QTextStream out(&file);
    out << copy.toString();
    out.flush();
    if (out.status() != QTextStream::Ok || file.error() != QFileDevice::NoError) {
        const QFileDevice::FileError write_error = file.error();
        QString detail = file.errorString();
        file.cancelWriting();
        if (write_error == QFileDevice::NoError || detail.isEmpty()
            || detail.compare(QStringLiteral("Unknown error"), Qt::CaseInsensitive) == 0) {
            detail = QStringLiteral("not enough disk space or the write was incomplete");
        }
        throw std::runtime_error(
            QStringLiteral("failed to write calibration: %1").arg(detail).toStdString());
    }
    if (!file.commit()) {
        QString detail = file.errorString();
        if (file.error() == QFileDevice::NoError || detail.isEmpty()
            || detail.compare(QStringLiteral("Unknown error"), Qt::CaseInsensitive) == 0) {
            detail = QStringLiteral("not enough disk space or the write was incomplete");
        }
        throw std::runtime_error(
            QStringLiteral("failed to write calibration: %1").arg(detail).toStdString());
    }
}

void Calibration::load(const QString &filename)
{
    source = QFileInfo(filename).fileName();
    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        throw std::runtime_error("failed to read calibration");
    }
    dataset.fromStr(QString::fromUtf8(file.readAll()));
    notes = dataset.notes.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
}

}  // namespace nanovna
