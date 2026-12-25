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

#include "hardware/Transport.h"
#include "hardware/VNA.h"

#include <QByteArray>
#include <cstdint>
#include <utility>
#include <vector>

namespace nanovna {

inline constexpr std::uint8_t kV2CmdNop = 0x00;
inline constexpr std::uint8_t kV2CmdIndicate = 0x0D;
inline constexpr std::uint8_t kV2CmdRead = 0x10;
inline constexpr std::uint8_t kV2CmdRead2 = 0x11;
inline constexpr std::uint8_t kV2CmdRead4 = 0x12;
inline constexpr std::uint8_t kV2CmdReadFifo = 0x18;
inline constexpr std::uint8_t kV2CmdWrite = 0x20;
inline constexpr std::uint8_t kV2CmdWrite2 = 0x21;
inline constexpr std::uint8_t kV2CmdWrite4 = 0x22;
inline constexpr std::uint8_t kV2CmdWrite8 = 0x23;
inline constexpr std::uint8_t kV2CmdWriteFifo = 0x28;

inline constexpr std::uint8_t kV2AddrSweepStart = 0x00;
inline constexpr std::uint8_t kV2AddrSweepStep = 0x10;
inline constexpr std::uint8_t kV2AddrSweepPoints = 0x20;
inline constexpr std::uint8_t kV2AddrSweepValsPerFreq = 0x22;
inline constexpr std::uint8_t kV2AddrRawSamplesMode = 0x26;
inline constexpr std::uint8_t kV2AddrValuesFifo = 0x30;
inline constexpr std::uint8_t kV2AddrAverage = 0x40;
inline constexpr std::uint8_t kV2AddrDeviceVariant = 0xF0;
inline constexpr std::uint8_t kV2AddrProtocolVersion = 0xF1;
inline constexpr std::uint8_t kV2AddrHardwareRevision = 0xF2;
inline constexpr std::uint8_t kV2AddrFwMajor = 0xF3;
inline constexpr std::uint8_t kV2AddrFwMinor = 0xF4;

struct V2FifoSample {
    Complex s11{};
    Complex s21{};
    int freq_index = 0;
};

[[nodiscard]] QByteArray encodeV2Write8(std::uint8_t addr, std::uint64_t value);
[[nodiscard]] QByteArray encodeV2Write2(std::uint8_t addr, std::uint16_t value);
[[nodiscard]] QByteArray encodeV2Write1(std::uint8_t addr, std::uint8_t value);
[[nodiscard]] QByteArray encodeV2Read(std::uint8_t addr);
[[nodiscard]] V2FifoSample decodeV2FifoSample(const QByteArray &packet, int offset = 0);

class NanoVNA_V2 : public VNA
{
public:
    explicit NanoVNA_V2(ITransport &transport, bool initialize = true);

    [[nodiscard]] QString name() const override;
    [[nodiscard]] QString version() const override;
    [[nodiscard]] QStringList features() const override;
    [[nodiscard]] std::vector<int> validDatapoints() const override;
    [[nodiscard]] std::int64_t sweepMaxFreqHz() const override;
    [[nodiscard]] std::int64_t sweepMinFreqHz() const override;
    [[nodiscard]] int bandwidth() const override;
    void setBandwidth(int bandwidth_hz) override;
    [[nodiscard]] int datapoints() const override;
    void setDatapoints(int points) override;
    [[nodiscard]] std::vector<Complex> readValues(const QString &channel) override;
    [[nodiscard]] std::vector<std::int64_t> readFrequencies() override;
    void setSweep(std::int64_t start_hz, std::int64_t stop_hz) override;
    void resetSweep(std::int64_t start_hz, std::int64_t stop_hz) override;
    void pause() override;
    void resume() override;
    void reconnect() override;
    [[nodiscard]] bool isValid() const override;
    [[nodiscard]] bool connected() const override;

    void setAverage(int average);
    [[nodiscard]] int average() const { return average_; }
    [[nodiscard]] FirmwareVersion firmwareVersion() const { return firmware_version_; }
    [[nodiscard]] FirmwareVersion boardRevision() const { return board_revision_; }
    [[nodiscard]] std::uint8_t protocolVersion() const { return protocol_version_; }

protected:
    void initializeFromDevice();
    virtual void initFeatures();
    void resetProtocol();
    void updateSweep();
    [[nodiscard]] QByteArray readExact(qint64 nbytes);
    [[nodiscard]] std::uint8_t readRegister8(std::uint8_t addr);
    [[nodiscard]] std::uint16_t readRegister16(std::uint8_t addr);
    void writeBytes(const QByteArray &data);
    void decodeFifoChunk(const QByteArray &data, int points);
    [[nodiscard]] FirmwareVersion readVersionPair(std::uint8_t major_addr, std::uint8_t minor_addr);

    ITransport &transport_;
    QString device_name_ = QStringLiteral("NanoVNA-V2");
    FirmwareVersion firmware_version_{};
    FirmwareVersion board_revision_{};
    std::uint8_t protocol_version_ = 0;
    QStringList features_;
    std::vector<int> valid_datapoints_{101, 11, 51, 201, 301, 501, 1023};
    std::int64_t sweep_max_freq_hz_ = 3000000000;
    std::int64_t sweep_min_freq_hz_ = 50000;
    std::int64_t sweep_start_hz_ = 200000000;
    std::int64_t sweep_step_hz_ = 1000000;
    int bandwidth_hz_ = 1000;
    int average_ = 1;
    int datapoints_ = 101;
    int last_datapoints_ = -1;
    std::vector<std::pair<Complex, Complex>> sweep_data_;
    bool initialized_ = false;
    bool s21_hack_ = false;
};

class NanoVNA_VNA6000 : public NanoVNA_V2
{
public:
    explicit NanoVNA_VNA6000(ITransport &transport, bool initialize = true);

    [[nodiscard]] QString name() const override;
    [[nodiscard]] std::int64_t sweepMaxFreqHz() const override;
};

}  // namespace nanovna
