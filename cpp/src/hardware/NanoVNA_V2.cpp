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

#include "hardware/NanoVNA_V2.h"

#include <QElapsedTimer>
#include <QThread>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace nanovna {
namespace {

std::int32_t readLeI32(const char *p)
{
    const auto b0 = static_cast<std::uint32_t>(static_cast<unsigned char>(p[0]));
    const auto b1 = static_cast<std::uint32_t>(static_cast<unsigned char>(p[1]));
    const auto b2 = static_cast<std::uint32_t>(static_cast<unsigned char>(p[2]));
    const auto b3 = static_cast<std::uint32_t>(static_cast<unsigned char>(p[3]));
    const std::uint32_t u = b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
    std::int32_t value = 0;
    std::memcpy(&value, &u, sizeof(value));
    return value;
}

std::int16_t readLeI16(const char *p)
{
    const auto b0 = static_cast<std::uint16_t>(static_cast<unsigned char>(p[0]));
    const auto b1 = static_cast<std::uint16_t>(static_cast<unsigned char>(p[1]));
    const std::uint16_t u = static_cast<std::uint16_t>(b0 | static_cast<std::uint16_t>(b1 << 8));
    std::int16_t value = 0;
    std::memcpy(&value, &u, sizeof(value));
    return value;
}

void appendLe16(QByteArray &out, std::uint16_t value)
{
    out.append(static_cast<char>(value & 0xFF));
    out.append(static_cast<char>((value >> 8) & 0xFF));
}

void appendLe64(QByteArray &out, std::uint64_t value)
{
    for (int i = 0; i < 8; ++i) {
        out.append(static_cast<char>((value >> (8 * i)) & 0xFFU));
    }
}

}  // namespace

QByteArray encodeV2Write8(std::uint8_t addr, std::uint64_t value)
{
    QByteArray out;
    out.append(static_cast<char>(kV2CmdWrite8));
    out.append(static_cast<char>(addr));
    appendLe64(out, value);
    return out;
}

QByteArray encodeV2Write2(std::uint8_t addr, std::uint16_t value)
{
    QByteArray out;
    out.append(static_cast<char>(kV2CmdWrite2));
    out.append(static_cast<char>(addr));
    appendLe16(out, value);
    return out;
}

QByteArray encodeV2Write1(std::uint8_t addr, std::uint8_t value)
{
    QByteArray out;
    out.append(static_cast<char>(kV2CmdWrite));
    out.append(static_cast<char>(addr));
    out.append(static_cast<char>(value));
    return out;
}

QByteArray encodeV2Read(std::uint8_t addr)
{
    QByteArray out;
    out.append(static_cast<char>(kV2CmdRead));
    out.append(static_cast<char>(addr));
    return out;
}

V2FifoSample decodeV2FifoSample(const QByteArray &packet, int offset)
{
    if (packet.size() < offset + 32) {
        throw HardwareError(QStringLiteral("FIFO packet shorter than 32 bytes"));
    }
    const char *p = packet.constData() + offset;
    const Complex fwd{static_cast<double>(readLeI32(p + 0)), static_cast<double>(readLeI32(p + 4))};
    const Complex refl{static_cast<double>(readLeI32(p + 8)), static_cast<double>(readLeI32(p + 12))};
    const Complex thru{static_cast<double>(readLeI32(p + 16)), static_cast<double>(readLeI32(p + 20))};
    V2FifoSample sample;
    sample.freq_index = static_cast<int>(readLeI16(p + 24));
    if (fwd.real() == 0.0 && fwd.imag() == 0.0) {
        sample.s11 = {};
        sample.s21 = {};
    } else {
        sample.s11 = refl / fwd;
        sample.s21 = thru / fwd;
    }
    return sample;
}

NanoVNA_V2::NanoVNA_V2(ITransport &transport, bool initialize)
    : transport_(transport)
{
    if (initialize && connected()) {
        initializeFromDevice();
    }
}

QString NanoVNA_V2::name() const
{
    return device_name_;
}

QString NanoVNA_V2::version() const
{
    return firmware_version_.toString();
}

QStringList NanoVNA_V2::features() const
{
    return features_;
}

std::vector<int> NanoVNA_V2::validDatapoints() const
{
    return valid_datapoints_;
}

std::int64_t NanoVNA_V2::sweepMaxFreqHz() const
{
    return sweep_max_freq_hz_;
}

std::int64_t NanoVNA_V2::sweepMinFreqHz() const
{
    return sweep_min_freq_hz_;
}

int NanoVNA_V2::bandwidth() const
{
    return bandwidth_hz_;
}

int NanoVNA_V2::datapoints() const
{
    return datapoints_;
}

void NanoVNA_V2::setDatapoints(int points)
{
    if (points < 2 || points > 65535) {
        throw HardwareError(QStringLiteral("datapoints must be between 2 and 65535"));
    }
    datapoints_ = points;
}

bool NanoVNA_V2::connected() const
{
    return transport_.isOpen();
}

bool NanoVNA_V2::isValid() const
{
    return connected() && initialized_ && firmware_version_.major != 0xFF;
}

void NanoVNA_V2::writeBytes(const QByteArray &data)
{
    if (!connected()) {
        throw HardwareError(QStringLiteral("VNA is not connected"));
    }
    if (transport_.write(data) < 0) {
        throw HardwareError(QStringLiteral("V2 write failed: %1").arg(transport_.lastError()));
    }
}

QByteArray NanoVNA_V2::readExact(qint64 nbytes)
{
    const int previous = transport_.timeout();
    // Python waits 2.0 s for version/register replies (bug #585).
    transport_.setTimeout(std::max(previous, 2000));
    QByteArray out;
    QElapsedTimer timer;
    timer.start();
    try {
        while (static_cast<qint64>(out.size()) < nbytes) {
            const QByteArray chunk = transport_.read(nbytes - static_cast<qint64>(out.size()));
            if (!chunk.isEmpty()) {
                out.append(chunk);
                continue;
            }
            if (timer.elapsed() >= 2000) {
                throw HardwareError(QStringLiteral("timeout reading %1 V2 bytes, got %2")
                                        .arg(nbytes)
                                        .arg(out.size()));
            }
            QThread::msleep(5);
        }
    } catch (...) {
        transport_.setTimeout(previous);
        throw;
    }
    transport_.setTimeout(previous);
    return out;
}

void NanoVNA_V2::resetProtocol()
{
    writeBytes(QByteArray(8, '\0'));
}

std::uint8_t NanoVNA_V2::readRegister8(std::uint8_t addr)
{
    writeBytes(encodeV2Read(addr));
    const QByteArray resp = readExact(1);
    return static_cast<std::uint8_t>(resp.at(0));
}

std::uint16_t NanoVNA_V2::readRegister16(std::uint8_t addr)
{
    QByteArray cmd;
    cmd.append(static_cast<char>(kV2CmdRead2));
    cmd.append(static_cast<char>(addr));
    writeBytes(cmd);
    const QByteArray resp = readExact(2);
    const auto lo = static_cast<std::uint16_t>(static_cast<unsigned char>(resp.at(0)));
    const auto hi = static_cast<std::uint16_t>(static_cast<unsigned char>(resp.at(1)));
    return static_cast<std::uint16_t>(lo | static_cast<std::uint16_t>(hi << 8));
}

FirmwareVersion NanoVNA_V2::readVersionPair(std::uint8_t major_addr, std::uint8_t minor_addr)
{
    QByteArray cmd;
    cmd.append(static_cast<char>(kV2CmdRead));
    cmd.append(static_cast<char>(major_addr));
    cmd.append(static_cast<char>(kV2CmdRead));
    cmd.append(static_cast<char>(minor_addr));
    writeBytes(cmd);
    const QByteArray resp = readExact(2);
    return FirmwareVersion::build(static_cast<unsigned char>(resp.at(0)), 0,
                                  static_cast<unsigned char>(resp.at(1)));
}

void NanoVNA_V2::initFeatures()
{
    features_.clear();
    features_.append(QStringLiteral("Customizable data points"));
    features_.append(QStringLiteral("Multi data points"));
    board_revision_ = readVersionPair(kV2AddrDeviceVariant, kV2AddrHardwareRevision);
    protocol_version_ = readRegister8(kV2AddrProtocolVersion);
    if (board_revision_ >= FirmwareVersion::build(2, 0, 4)) {
        sweep_max_freq_hz_ = 4400000000;
    } else {
        sweep_max_freq_hz_ = 3000000000;
    }
    // VNA6000 (6 GHz) identification is not present in NanoVNA_V2.py.
    // Auto-detect therefore follows the Python V2 rules. When a VNA6000 is
    // configured explicitly, NanoVNA_VNA6000 raises the ceiling to 6 GHz.
    // Confirm any future hardware heuristic on a real VNA6000 before enabling it.
    if (firmware_version_ <= FirmwareVersion::build(1, 0, 1)) {
        features_.append(QStringLiteral("S21 hack"));
        s21_hack_ = true;
        valid_datapoints_ = {101, 11, 51, 201, 301, 501, 1021};
    }
    if (firmware_version_ >= FirmwareVersion::build(1, 0, 2)) {
        features_.append(QStringLiteral("Set TX power partial"));
        features_.append(QStringLiteral("Set Average"));
        features_.append(QStringLiteral("Bandwidth"));
    }
}

void NanoVNA_V2::initializeFromDevice()
{
    resetProtocol();
    firmware_version_ = readVersionPair(kV2AddrFwMajor, kV2AddrFwMinor);
    if (firmware_version_.major == 0xFF) {
        throw HardwareError(QStringLiteral("Device is in DFU mode"));
    }
    initFeatures();
    updateSweep();
    last_datapoints_ = datapoints_;
    initialized_ = true;
}

void NanoVNA_V2::setAverage(int average)
{
    average_ = std::clamp(average, 1, 255);
    writeBytes(encodeV2Write1(kV2AddrAverage, static_cast<std::uint8_t>(average_)));
}

void NanoVNA_V2::setBandwidth(int bandwidth_hz)
{
    bandwidth_hz_ = bandwidth_hz > 0 ? bandwidth_hz : 1000;
    // Higher averaging narrows IF bandwidth. Map a requested Hz bandwidth
    // onto the V2/LiteVNA average register.
    const int avg = std::clamp(static_cast<int>(std::lround(1100.0 / static_cast<double>(bandwidth_hz_))),
                               1, 80);
    setAverage(avg);
}

void NanoVNA_V2::updateSweep()
{
    const int extra = s21_hack_ ? 1 : 0;
    std::int64_t start = sweep_start_hz_ - sweep_step_hz_ * extra;
    if (start < 50000) {
        start = 50000;
    }
    QByteArray cmd = encodeV2Write8(kV2AddrSweepStart, static_cast<std::uint64_t>(start));
    cmd += encodeV2Write8(kV2AddrSweepStep, static_cast<std::uint64_t>(sweep_step_hz_));
    cmd += encodeV2Write2(kV2AddrSweepPoints, static_cast<std::uint16_t>(datapoints_ + extra));
    cmd += encodeV2Write2(kV2AddrSweepValsPerFreq, 1);
    writeBytes(cmd);
}

void NanoVNA_V2::setSweep(std::int64_t start_hz, std::int64_t stop_hz)
{
    if (datapoints_ < 2) {
        throw HardwareError(QStringLiteral("datapoints must be at least 2"));
    }
    const std::int64_t step = (stop_hz - start_hz) / (datapoints_ - 1);
    if (start_hz == sweep_start_hz_ && step == sweep_step_hz_ && datapoints_ == last_datapoints_) {
        return;
    }
    sweep_start_hz_ = start_hz;
    sweep_step_hz_ = step;
    last_datapoints_ = datapoints_;
    updateSweep();
}

void NanoVNA_V2::resetSweep(std::int64_t start_hz, std::int64_t stop_hz)
{
    sweep_start_hz_ = start_hz - 1;  // force update
    setSweep(start_hz, stop_hz);
}

std::vector<std::int64_t> NanoVNA_V2::readFrequencies()
{
    std::vector<std::int64_t> frequencies;
    frequencies.reserve(static_cast<std::size_t>(datapoints_));
    for (int i = 0; i < datapoints_; ++i) {
        frequencies.push_back(sweep_start_hz_ + static_cast<std::int64_t>(i) * sweep_step_hz_);
    }
    return frequencies;
}

void NanoVNA_V2::decodeFifoChunk(const QByteArray &data, int points)
{
    for (int i = 0; i < points; ++i) {
        const V2FifoSample sample = decodeV2FifoSample(data, i * 32);
        if (sample.freq_index < 0
            || sample.freq_index >= static_cast<int>(sweep_data_.size())) {
            throw HardwareError(QStringLiteral("FIFO frequency index %1 out of range")
                                    .arg(sample.freq_index));
        }
        sweep_data_[static_cast<std::size_t>(sample.freq_index)] = {sample.s11, sample.s21};
    }
}

std::vector<Complex> NanoVNA_V2::readValues(const QString &channel)
{
    if (channel == QLatin1String("data 0") || sweep_data_.empty()) {
        const int extra = s21_hack_ ? 1 : 0;
        resetProtocol();
        writeBytes(encodeV2Write1(kV2AddrValuesFifo, 0));
        sweep_data_.assign(static_cast<std::size_t>(datapoints_ + extra), {Complex{}, Complex{}});
        int remaining = datapoints_ + extra;
        const int previous_timeout = transport_.timeout();
        const int fifo_timeout =
            static_cast<int>(std::lround((std::min(remaining, 255) * 0.035 + 0.1) * 1000.0));
        transport_.setTimeout(std::max(previous_timeout, fifo_timeout));
        try {
            while (remaining > 0) {
                const int points = std::min(255, remaining);
                QByteArray cmd;
                cmd.append(static_cast<char>(kV2CmdReadFifo));
                cmd.append(static_cast<char>(kV2AddrValuesFifo));
                cmd.append(static_cast<char>(points));
                writeBytes(cmd);
                const qint64 nbytes = static_cast<qint64>(points) * 32;
                QByteArray data = transport_.read(nbytes);
                if (data.size() < nbytes) {
                    data.append(transport_.read(nbytes - data.size()));
                }
                if (data.size() != nbytes) {
                    transport_.setTimeout(previous_timeout);
                    throw HardwareError(QStringLiteral("short FIFO read: expected %1 bytes, got %2")
                                            .arg(nbytes)
                                            .arg(data.size()));
                }
                decodeFifoChunk(data, points);
                remaining -= points;
            }
        } catch (...) {
            transport_.setTimeout(previous_timeout);
            throw;
        }
        transport_.setTimeout(previous_timeout);
        if (s21_hack_ && !sweep_data_.empty()) {
            sweep_data_.erase(sweep_data_.begin());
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

void NanoVNA_V2::pause()
{
    // V2 firmware has no ASCII pause; SweepWorker implements host-side pause.
}

void NanoVNA_V2::resume()
{
}

void NanoVNA_V2::reconnect()
{
    transport_.close();
    QThread::msleep(50);
    if (!transport_.open()) {
        throw HardwareError(QStringLiteral("reconnect failed: %1").arg(transport_.lastError()));
    }
    QThread::msleep(50);
    initialized_ = false;
    initializeFromDevice();
    setAverage(average_);
}

NanoVNA_VNA6000::NanoVNA_VNA6000(ITransport &transport, bool initialize)
    : NanoVNA_V2(transport, false)
{
    device_name_ = QStringLiteral("VNA6000");
    sweep_max_freq_hz_ = 6000000000;
    if (initialize && connected()) {
        initializeFromDevice();
        sweep_max_freq_hz_ = 6000000000;
        device_name_ = QStringLiteral("VNA6000");
    }
}

QString NanoVNA_VNA6000::name() const
{
    return QStringLiteral("VNA6000");
}

std::int64_t NanoVNA_VNA6000::sweepMaxFreqHz() const
{
    return 6000000000;
}

}  // namespace nanovna
