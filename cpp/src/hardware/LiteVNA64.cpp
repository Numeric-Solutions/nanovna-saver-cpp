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

#include "hardware/LiteVNA64.h"

#include <QElapsedTimer>
#include <QThread>

#include <algorithm>
#include <cmath>

namespace nanovna {
namespace {

FirmwareVersion readLiteVersionPair(ITransport &transport, std::uint8_t major_addr,
                                    std::uint8_t minor_addr)
{
    QByteArray cmd;
    cmd.append(static_cast<char>(kV2CmdRead));
    cmd.append(static_cast<char>(major_addr));
    cmd.append(static_cast<char>(kV2CmdRead));
    cmd.append(static_cast<char>(minor_addr));
    if (transport.write(cmd) < 0) {
        throw HardwareError(QStringLiteral("LiteVNA version read failed"));
    }
    QByteArray resp;
    const int previous = transport.timeout();
    transport.setTimeout(std::max(previous, 2000));
    QElapsedTimer timer;
    timer.start();
    try {
        while (resp.size() < 2) {
            const QByteArray chunk = transport.read(2 - resp.size());
            if (!chunk.isEmpty()) {
                resp.append(chunk);
                continue;
            }
            if (timer.elapsed() >= 2000) {
                throw HardwareError(QStringLiteral("timeout reading LiteVNA version registers"));
            }
            QThread::msleep(5);
        }
    } catch (...) {
        transport.setTimeout(previous);
        throw;
    }
    transport.setTimeout(previous);
    // LiteVNA64.py stores major.minor (revision 0), unlike V2's major.0.minor.
    return FirmwareVersion::build(static_cast<unsigned char>(resp.at(0)),
                                  static_cast<unsigned char>(resp.at(1)));
}

}  // namespace

LiteVNA64::LiteVNA64(ITransport &transport, bool initialize)
    : NanoVNA_V2(transport, false)
{
    device_name_ = QStringLiteral("LiteVNA-64");
    valid_datapoints_ = {51, 101, 201, 401, 801, 1024, 1601, 3201, 4501, 6401, 12801, 25601};
    datapoints_ = 201;
    sweep_max_freq_hz_ = 6300000000;
    sweep_min_freq_hz_ = 50000;
    if (initialize && connected()) {
        initializeFromDevice();
        firmware_version_ = readLiteVersionPair(transport_, kV2AddrFwMajor, kV2AddrFwMinor);
        datapoints_ = 201;
        sweep_max_freq_hz_ = 6300000000;
    }
}

QString LiteVNA64::name() const
{
    return QStringLiteral("LiteVNA-64");
}

QString LiteVNA64::version() const
{
    return firmware_version_.toString();
}

std::vector<int> LiteVNA64::validDatapoints() const
{
    return {51, 101, 201, 401, 801, 1024, 1601, 3201, 4501, 6401, 12801, 25601};
}

std::int64_t LiteVNA64::sweepMaxFreqHz() const
{
    return 6300000000;
}

std::int64_t LiteVNA64::sweepMinFreqHz() const
{
    return 50000;
}

void LiteVNA64::initFeatures()
{
    features_.clear();
    features_.append(QStringLiteral("Customizable data points"));
    features_.append(QStringLiteral("Screenshots"));
    features_.append(QStringLiteral("Multi data points"));
    features_.append(QStringLiteral("Set Average"));
    features_.append(QStringLiteral("Set TX power partial"));
    features_.append(QStringLiteral("Bandwidth"));
    board_revision_ = FirmwareVersion::build(2, 2, 0);
    protocol_version_ = 1;
}

void LiteVNA64::exitUsbMode()
{
    if (!connected()) {
        return;
    }
    writeBytes(encodeV2Write1(kV2AddrRawSamplesMode, 2));
}

void LiteVNA64::setSweep(std::int64_t start_hz, std::int64_t stop_hz)
{
    if (datapoints_ < 2) {
        throw HardwareError(QStringLiteral("datapoints must be at least 2"));
    }
    const std::int64_t step = (stop_hz - start_hz) / (datapoints_ - 1);
    sweep_start_hz_ = start_hz;
    sweep_step_hz_ = step;
    updateSweep();
}

std::vector<Complex> LiteVNA64::readValues(const QString &channel)
{
    std::vector<Complex> result = NanoVNA_V2::readValues(channel);
    exitUsbMode();
    return result;
}

void LiteVNA64::setBandwidth(int bandwidth_hz)
{
    bandwidth_hz_ = bandwidth_hz > 0 ? bandwidth_hz : 1000;
    const int avg =
        std::clamp(static_cast<int>(std::lround(1100.0 / static_cast<double>(bandwidth_hz_))), 1, 80);
    setAverage(avg);
}

void LiteVNA64::reconnect()
{
    exitUsbMode();
    NanoVNA_V2::reconnect();
}

double LiteVNA64::readVbatVolts()
{
    const std::uint16_t millivolts = readRegister16(kLiteVnaAddrVbatMillivolts);
    return static_cast<double>(millivolts) / 1000.0;
}

bool LiteVNA64::isLiteVna64(ITransport &transport)
{
    try {
        const FirmwareVersion hw =
            readLiteVersionPair(transport, kV2AddrDeviceVariant, kV2AddrHardwareRevision);
        const FirmwareVersion fw = readLiteVersionPair(transport, kV2AddrFwMajor, kV2AddrFwMinor);
        const FirmwareVersion expected = FirmwareVersion::build(2, 2, 0);
        return hw == expected && fw == expected;
    } catch (const HardwareError &) {
        return false;
    }
}

}  // namespace nanovna
