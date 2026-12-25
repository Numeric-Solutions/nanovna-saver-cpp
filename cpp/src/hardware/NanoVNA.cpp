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

#include "hardware/NanoVNA.h"

#include <QByteArray>
#include <QThread>

#include <algorithm>
#include <cmath>
#include <map>

namespace nanovna {
namespace {

const std::map<int, int> kDislordBw = {
    {10, 363},  {33, 117},  {50, 78},   {100, 39}, {200, 19},
    {250, 15},  {333, 11},  {500, 7},   {1000, 3}, {2000, 1},
    {4000, 0},
};

QByteArray commandBytes(const QString &command)
{
    QByteArray bytes = command.toLatin1();
    bytes.append('\r');
    return bytes;
}

}  // namespace

NanoVNA::NanoVNA(ITransport &transport, bool initialize)
    : transport_(transport)
{
    if (initialize && connected()) {
        initializeFromDevice();
    }
}

QString NanoVNA::name() const
{
    return device_name_;
}

QString NanoVNA::version() const
{
    return firmware_version_.toString();
}

QStringList NanoVNA::features() const
{
    return features_;
}

std::vector<int> NanoVNA::validDatapoints() const
{
    return valid_datapoints_;
}

std::int64_t NanoVNA::sweepMaxFreqHz() const
{
    return sweep_max_freq_hz_;
}

std::int64_t NanoVNA::sweepMinFreqHz() const
{
    return sweep_min_freq_hz_;
}

int NanoVNA::bandwidth() const
{
    return bandwidth_hz_;
}

int NanoVNA::datapoints() const
{
    return datapoints_;
}

void NanoVNA::setDatapoints(int points)
{
    if (points < 2 || points > 65535) {
        throw HardwareError(QStringLiteral("datapoints must be between 2 and 65535"));
    }
    datapoints_ = points;
}

bool NanoVNA::connected() const
{
    return transport_.isOpen();
}

bool NanoVNA::isValid() const
{
    return connected() && initialized_;
}

int NanoVNA::maxRetries() const
{
    const double points_factor = static_cast<double>(datapoints_) / 101.0;
    const double bw = bandwidth_hz_ > 0 ? static_cast<double>(bandwidth_hz_) : 1000.0;
    const double retries =
        20.0 + 20.0 * points_factor + std::pow(1000.0 / bw, 1.30) * points_factor;
    return static_cast<int>(std::lround(retries));
}

QStringList NanoVNA::execCommand(const QString &command)
{
    if (!connected()) {
        throw HardwareError(QStringLiteral("VNA is not connected"));
    }
    transport_.drain();
    if (transport_.write(commandBytes(command)) < 0) {
        throw HardwareError(QStringLiteral("failed to write command '%1': %2")
                                .arg(command, transport_.lastError()));
    }

    QStringList lines;
    int retries = 0;
    const int limit = maxRetries();
    while (true) {
        const QByteArray raw = transport_.readLine();
        const QString line = trimAscii(raw);
        if (line.isEmpty()) {
            ++retries;
            if (retries > limit) {
                throw HardwareError(
                    QStringLiteral("timeout waiting for response to '%1'").arg(command));
            }
            QThread::msleep(50);
            continue;
        }
        if (line == command) {
            continue;
        }
        if (line.startsWith(QLatin1String("ch>"))) {
            break;
        }
        lines.append(line);
    }
    return lines;
}

void NanoVNA::readFirmwareVersion()
{
    const QStringList result = execCommand(QStringLiteral("version"));
    if (result.isEmpty()) {
        throw HardwareError(QStringLiteral("empty firmware version response"));
    }
    firmware_version_ = FirmwareVersion::parse(result.front());
}

void NanoVNA::initFeatures()
{
    const QStringList help_lines = execCommand(QStringLiteral("help"));
    const QString help = help_lines.join(QLatin1Char(' '));
    const QStringList tokens = help.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (tokens.contains(QStringLiteral("capture"))) {
        features_.append(QStringLiteral("Screenshots"));
    }
    if (help.contains(QLatin1String("sn:"))) {
        features_.append(QStringLiteral("SN"));
    }
    if (tokens.contains(QStringLiteral("bandwidth"))) {
        features_.append(QStringLiteral("Bandwidth"));
        const QString bw_result = execCommand(QStringLiteral("bandwidth")).join(QLatin1Char(' '));
        if (bw_result.contains(QLatin1String("Hz)"))) {
            bw_method_ = QStringLiteral("dislord");
        }
    }
    if (valid_datapoints_.size() > 1) {
        features_.append(QStringLiteral("Customizable data points"));
    }

    firmware_info_ = execCommand(QStringLiteral("info")).join(QLatin1Char('\n'));

    if (firmware_version_ >= FirmwareVersion::build(0, 7, 1)) {
        features_.append(QStringLiteral("Scan mask command"));
        sweep_method_ = QStringLiteral("scan_mask");
    } else if (firmware_version_ >= FirmwareVersion::build(0, 2, 0)) {
        features_.append(QStringLiteral("Scan command"));
        sweep_method_ = QStringLiteral("scan");
    }
}

void NanoVNA::initializeFromDevice()
{
    const int previous_bandwidth = bandwidth_hz_;
    const bool restore_bandwidth = initialized_;
    features_.clear();
    readFirmwareVersion();
    initFeatures();
    if (features_.contains(QStringLiteral("Bandwidth"))) {
        try {
            setBandwidth(restore_bandwidth ? previous_bandwidth : 4000);
        } catch (const HardwareError &) {
            bandwidth_hz_ = restore_bandwidth ? previous_bandwidth : 1000;
        }
    }
    initialized_ = true;
}

void NanoVNA::setBandwidth(int bandwidth_hz)
{
    int bw_val = bandwidth_hz;
    if (bw_method_ == QLatin1String("dislord")) {
        const auto it = kDislordBw.find(bandwidth_hz);
        if (it == kDislordBw.end()) {
            throw HardwareError(QStringLiteral("unsupported dislord bandwidth %1").arg(bandwidth_hz));
        }
        bw_val = it->second;
    }
    const QStringList result =
        execCommand(QStringLiteral("bandwidth ") + QString::number(bw_val));
    if (bw_method_ == QLatin1String("ttrftech") && !result.isEmpty()) {
        throw HardwareError(QStringLiteral("set_bandwidth(%1): %2")
                                .arg(bandwidth_hz)
                                .arg(result.join(QLatin1Char(' '))));
    }
    bandwidth_hz_ = bandwidth_hz;
}

void NanoVNA::setSweep(std::int64_t start_hz, std::int64_t stop_hz)
{
    start_hz_ = start_hz;
    stop_hz_ = stop_hz;
    const QByteArray start = formatInt64(start_hz);
    const QByteArray stop = formatInt64(stop_hz);
    const QByteArray points = formatInt64(datapoints_);
    if (sweep_method_ == QLatin1String("sweep")) {
        execCommand(QStringLiteral("sweep %1 %2 %3")
                        .arg(QString::fromLatin1(start), QString::fromLatin1(stop),
                             QString::fromLatin1(points)));
    } else if (sweep_method_ == QLatin1String("scan")) {
        execCommand(QStringLiteral("scan %1 %2 %3")
                        .arg(QString::fromLatin1(start), QString::fromLatin1(stop),
                             QString::fromLatin1(points)));
    }
    // scan_mask stores start/stop only; frequencies and data are read with
    // scan ... 0b001 and scan ... 0b110, matching NanoVNA.py.
}

void NanoVNA::resetSweep(std::int64_t start_hz, std::int64_t stop_hz)
{
    const QByteArray start = formatInt64(start_hz);
    const QByteArray stop = formatInt64(stop_hz);
    const QByteArray points = formatInt64(datapoints_);
    execCommand(QStringLiteral("sweep %1 %2 %3")
                    .arg(QString::fromLatin1(start), QString::fromLatin1(stop),
                         QString::fromLatin1(points)));
    resume();
}

std::vector<std::int64_t> NanoVNA::readFrequencies()
{
    std::vector<std::int64_t> frequencies;
    if (sweep_method_ == QLatin1String("scan_mask")) {
        const QString command = QStringLiteral("scan %1 %2 %3 0b001")
                                    .arg(QString::fromLatin1(formatInt64(start_hz_)),
                                         QString::fromLatin1(formatInt64(stop_hz_)),
                                         QString::fromLatin1(formatInt64(datapoints_)));
        for (const QString &line : execCommand(command)) {
            const auto freq = parseFrequencyLine(line.toLatin1().toStdString());
            if (!freq) {
                throw HardwareError(QStringLiteral("malformed frequency line: %1").arg(line));
            }
            frequencies.push_back(*freq);
        }
        return frequencies;
    }

    for (const QString &line : execCommand(QStringLiteral("frequencies"))) {
        const auto freq = parseFrequencyLine(line.toLatin1().toStdString());
        if (!freq) {
            throw HardwareError(QStringLiteral("malformed frequency line: %1").arg(line));
        }
        frequencies.push_back(*freq);
    }
    return frequencies;
}

std::vector<Complex> NanoVNA::readValues(const QString &channel)
{
    if (sweep_method_ == QLatin1String("scan_mask")) {
        if (channel == QLatin1String("data 0")) {
            sweep_data_.clear();
            const QString command = QStringLiteral("scan %1 %2 %3 0b110")
                                        .arg(QString::fromLatin1(formatInt64(start_hz_)),
                                             QString::fromLatin1(formatInt64(stop_hz_)),
                                             QString::fromLatin1(formatInt64(datapoints_)));
            for (const QString &line : execCommand(command)) {
                const QStringList parts = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
                if (parts.size() < 4) {
                    throw HardwareError(QStringLiteral("malformed scan-mask line: %1").arg(line));
                }
                const auto s11_re = parseDouble(parts[0].toLatin1().toStdString());
                const auto s11_im = parseDouble(parts[1].toLatin1().toStdString());
                const auto s21_re = parseDouble(parts[2].toLatin1().toStdString());
                const auto s21_im = parseDouble(parts[3].toLatin1().toStdString());
                if (!s11_re || !s11_im || !s21_re || !s21_im) {
                    throw HardwareError(QStringLiteral("malformed scan-mask numbers: %1").arg(line));
                }
                sweep_data_.emplace_back(Complex{*s11_re, *s11_im}, Complex{*s21_re, *s21_im});
            }
        }
        std::vector<Complex> values;
        values.reserve(sweep_data_.size());
        const bool s21 = channel == QLatin1String("data 1");
        for (const auto &pair : sweep_data_) {
            values.push_back(s21 ? pair.second : pair.first);
        }
        return values;
    }

    std::vector<Complex> values;
    for (const QString &line : execCommand(channel)) {
        const auto parsed = parseComplexPair(line.toLatin1().toStdString());
        if (!parsed) {
            throw HardwareError(QStringLiteral("malformed data line: %1").arg(line));
        }
        values.push_back(*parsed);
    }
    return values;
}

void NanoVNA::pause()
{
    execCommand(QStringLiteral("pause"));
}

void NanoVNA::resume()
{
    execCommand(QStringLiteral("resume"));
}

void NanoVNA::reconnect()
{
    const int previous_bandwidth = bandwidth_hz_;
    transport_.close();
    QThread::msleep(50);
    if (!transport_.open()) {
        throw HardwareError(QStringLiteral("reconnect failed: %1").arg(transport_.lastError()));
    }
    QThread::msleep(50);
    initialized_ = false;
    initializeFromDevice();
    if (features_.contains(QStringLiteral("Bandwidth"))) {
        try {
            setBandwidth(previous_bandwidth);
        } catch (const HardwareError &) {
            bandwidth_hz_ = previous_bandwidth;
        }
    }
}

NanoVNA_H::NanoVNA_H(ITransport &transport, bool initialize)
    : NanoVNA(transport, initialize)
{
    device_name_ = QStringLiteral("NanoVNA-H");
    sweep_max_freq_hz_ = 1500000000;
}

QString NanoVNA_H::name() const
{
    return QStringLiteral("NanoVNA-H");
}

std::int64_t NanoVNA_H::sweepMaxFreqHz() const
{
    return 1500000000;
}

NanoVNA_H4::NanoVNA_H4(ITransport &transport, bool initialize)
    : NanoVNA(transport, false)
{
    device_name_ = QStringLiteral("NanoVNA-H4");
    valid_datapoints_ = {101, 11, 51, 201, 401};
    sweep_max_freq_hz_ = 1500000000;
    sweep_method_ = QStringLiteral("scan");
    datapoints_ = 101;
    if (initialize && connected()) {
        initializeFromDevice();
        if (features_.contains(QStringLiteral("Scan mask command"))) {
            sweep_method_ = QStringLiteral("scan_mask");
        } else {
            sweep_method_ = QStringLiteral("scan");
        }
    }
}

QString NanoVNA_H4::name() const
{
    return QStringLiteral("NanoVNA-H4");
}

std::vector<int> NanoVNA_H4::validDatapoints() const
{
    return {101, 11, 51, 201, 401};
}

std::int64_t NanoVNA_H4::sweepMaxFreqHz() const
{
    return 1500000000;
}

}  // namespace nanovna
