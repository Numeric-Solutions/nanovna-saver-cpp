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
#include "hardware/MockTransport.h"
#include "hardware/NanoVNA.h"
#include "hardware/NanoVNA_V2.h"
#include "hardware/VnaFactory.h"
#include "mock_devices.hpp"

#include <QtTest>
#include <cmath>

class TestVnaV2 : public QObject
{
    Q_OBJECT

private slots:
    void fifoPacketDecode();
    void write8FrequencyRegisters();
    void v2SweepAndFifoRead();
    void liteVnaFrequencyRangeAndUsbMode();
    void detectV2LiteAndVna6000();
    void driverOverrideCreatesExpectedProfiles();
    void forcedVna6000RejectsV1AndDrainsLeftoverBytes();
    void shortReadAndTimeout();
    void sixtyFourBitFrequencies();
    void delayedRegisterReplies();
    void datapointsOnlyChangeUpdatesDevice();
    void fifoReadMoreThan255Points();
    void liteVnaVersionString();
};

void TestVnaV2::fifoPacketDecode()
{
    const QByteArray packet = mock::fifoPacket(1000, 0, 200, -100, 800, 50, 3);
    QCOMPARE(packet.size(), 32);
    const nanovna::V2FifoSample sample = nanovna::decodeV2FifoSample(packet);
    QCOMPARE(sample.freq_index, 3);
    QVERIFY(std::abs(sample.s11.real() - 0.2) < 1e-12);
    QVERIFY(std::abs(sample.s11.imag() + 0.1) < 1e-12);
    QVERIFY(std::abs(sample.s21.real() - 0.8) < 1e-12);
    QVERIFY(std::abs(sample.s21.imag() - 0.05) < 1e-12);
}

void TestVnaV2::write8FrequencyRegisters()
{
    const QByteArray start = nanovna::encodeV2Write8(nanovna::kV2AddrSweepStart, 6300000000ULL);
    QCOMPARE(start.size(), 10);
    QCOMPARE(static_cast<unsigned char>(start.at(0)), nanovna::kV2CmdWrite8);
    QCOMPARE(static_cast<unsigned char>(start.at(1)), nanovna::kV2AddrSweepStart);
    std::uint64_t decoded = 0;
    for (int i = 0; i < 8; ++i) {
        decoded |= static_cast<std::uint64_t>(static_cast<unsigned char>(start.at(2 + i))) << (8 * i);
    }
    QCOMPARE(decoded, std::uint64_t{6300000000ULL});
}

void TestVnaV2::v2SweepAndFifoRead()
{
    nanovna::MockTransport port;
    mock::V2Device device;
    device.attach(port);
    QVERIFY(port.open());
    nanovna::NanoVNA_V2 vna(port);
    QVERIFY(vna.isValid());
    QCOMPARE(vna.sweepMaxFreqHz(), std::int64_t{4400000000});
    vna.setDatapoints(11);
    vna.setSweep(100000000, 200000000);
    const auto freqs = vna.readFrequencies();
    QCOMPARE(static_cast<int>(freqs.size()), 11);
    QCOMPARE(freqs.front(), std::int64_t{100000000});
    const auto s11 = vna.readValues(QStringLiteral("data 0"));
    const auto s21 = vna.readValues(QStringLiteral("data 1"));
    QCOMPARE(static_cast<int>(s11.size()), 11);
    QVERIFY(std::abs(s11.front().real() - 0.2) < 1e-9);
    QVERIFY(std::abs(s21.front().real() - 0.8) < 1e-9);
}

void TestVnaV2::liteVnaFrequencyRangeAndUsbMode()
{
    nanovna::MockTransport port;
    mock::V2Device device;
    device.lite = true;
    device.attach(port);
    QVERIFY(port.open());
    nanovna::LiteVNA64 vna(port);
    QCOMPARE(vna.name(), QStringLiteral("LiteVNA-64"));
    QCOMPARE(vna.sweepMinFreqHz(), std::int64_t{50000});
    QCOMPARE(vna.sweepMaxFreqHz(), std::int64_t{6300000000});
    vna.setDatapoints(11);
    vna.setSweep(50000, 6300000000);
    const auto freqs = vna.readFrequencies();
    QCOMPARE(freqs.front(), std::int64_t{50000});
    QCOMPARE(freqs.back(), std::int64_t{6300000000});
    port.clearWritten();
    const auto lite_s11 = vna.readValues(QStringLiteral("data 0"));
    QCOMPARE(static_cast<int>(lite_s11.size()), 11);
    QVERIFY(port.written().contains(nanovna::encodeV2Write1(nanovna::kV2AddrRawSamplesMode, 2)));
    vna.setBandwidth(220);
    QCOMPARE(vna.average() >= 1, true);
}

void TestVnaV2::detectV2LiteAndVna6000()
{
    {
        nanovna::MockTransport port;
        mock::V2Device device;
        device.attach(port);
        QVERIFY(port.open());
        const auto detected = nanovna::detectVna(port);
        QCOMPARE(detected.kind, nanovna::VnaKind::NanoVNA_V2);
    }
    {
        nanovna::MockTransport port;
        mock::V2Device device;
        device.lite = true;
        device.attach(port);
        QVERIFY(port.open());
        const auto detected = nanovna::detectVna(port);
        QCOMPARE(detected.kind, nanovna::VnaKind::LiteVNA64);
    }
    {
        nanovna::MockTransport port;
        mock::V2Device device;
        device.hw_rev = 5;
        device.attach(port);
        QVERIFY(port.open());
        const auto detected = nanovna::detectVna(port);
        QCOMPARE(detected.kind, nanovna::VnaKind::NanoVNA_V2);
        auto vna = nanovna::createVna(port, nanovna::VnaKind::VNA6000);
        QCOMPARE(vna->sweepMaxFreqHz(), std::int64_t{6000000000});
    }
}

void TestVnaV2::driverOverrideCreatesExpectedProfiles()
{
    {
        nanovna::MockTransport port;
        mock::V2Device device;
        device.attach(port);
        QVERIFY(port.open());
        auto vna = nanovna::createVnaWithOverride(port, nanovna::VnaDriverOverride::Auto);
        QCOMPARE(vna->name(), QStringLiteral("NanoVNA-V2"));
        QCOMPARE(vna->sweepMaxFreqHz(), std::int64_t{4400000000});
    }
    {
        nanovna::MockTransport port;
        mock::V2Device device;
        device.attach(port);
        QVERIFY(port.open());
        auto vna = nanovna::createVnaWithOverride(port, nanovna::VnaDriverOverride::NanoVNA_V2);
        QCOMPARE(vna->name(), QStringLiteral("NanoVNA-V2"));
        QCOMPARE(vna->sweepMaxFreqHz(), std::int64_t{4400000000});
    }
    {
        nanovna::MockTransport port;
        mock::V2Device device;
        device.hw_rev = 5;
        device.attach(port);
        QVERIFY(port.open());
        auto vna = nanovna::createVnaWithOverride(port, nanovna::VnaDriverOverride::VNA6000);
        QCOMPARE(vna->name(), QStringLiteral("VNA6000"));
        QCOMPARE(vna->sweepMinFreqHz(), std::int64_t{50000});
        QCOMPARE(vna->sweepMaxFreqHz(), std::int64_t{6000000000});
        vna->setDatapoints(11);
        vna->setSweep(50000, 6000000000);
        const auto freqs = vna->readFrequencies();
        QCOMPARE(freqs.front(), std::int64_t{50000});
        QCOMPARE(freqs.back(), std::int64_t{6000000000});
        QVERIFY(device.writes.contains(nanovna::encodeV2Write8(nanovna::kV2AddrSweepStart, 50000)));
        const auto s11 = vna->readValues(QStringLiteral("data 0"));
        QCOMPARE(static_cast<int>(s11.size()), 11);
    }
    {
        nanovna::MockTransport port;
        mock::V2Device device;
        device.lite = true;
        device.attach(port);
        QVERIFY(port.open());
        auto forced_v2 = nanovna::createVnaWithOverride(port, nanovna::VnaDriverOverride::NanoVNA_V2);
        QCOMPARE(forced_v2->name(), QStringLiteral("NanoVNA-V2"));
        QVERIFY(forced_v2->sweepMaxFreqHz() <= std::int64_t{4400000000});
    }
    {
        nanovna::MockTransport port;
        mock::V2Device device;
        device.lite = true;
        device.attach(port);
        QVERIFY(port.open());
        auto lite = nanovna::createVnaWithOverride(port, nanovna::VnaDriverOverride::LiteVNA64);
        QCOMPARE(lite->name(), QStringLiteral("LiteVNA-64"));
        QCOMPARE(lite->sweepMaxFreqHz(), std::int64_t{6300000000});
    }
    {
        nanovna::MockTransport port;
        mock::V1Device device;
        device.attach(port);
        QVERIFY(port.open());
        auto v1 = nanovna::createVnaWithOverride(port, nanovna::VnaDriverOverride::NanoVNA_V1);
        QCOMPARE(v1->name(), QStringLiteral("NanoVNA-H4"));
    }
    QCOMPARE(nanovna::vnaDriverOverrideFromInt(99), nanovna::VnaDriverOverride::Auto);
    bool ok = true;
    QCOMPARE(nanovna::vnaDriverOverrideFromKey(QStringLiteral("nope"), &ok),
             nanovna::VnaDriverOverride::Auto);
    QVERIFY(!ok);
}

void TestVnaV2::forcedVna6000RejectsV1AndDrainsLeftoverBytes()
{
    {
        nanovna::MockTransport port;
        mock::V1Device device;
        device.attach(port);
        QVERIFY(port.open());
        bool rejected = false;
        QString message;
        try {
            auto vna = nanovna::createVnaWithOverride(port, nanovna::VnaDriverOverride::VNA6000);
            Q_UNUSED(vna);
        } catch (const nanovna::HardwareError &ex) {
            rejected = true;
            message = ex.qmessage();
        }
        QVERIFY(rejected);
        QVERIFY(message.contains(QStringLiteral("V2 binary indicate")));
        QVERIFY(message.contains(QStringLiteral("VNA6000")));
    }
    {
        nanovna::MockTransport port;
        mock::V2Device device;
        device.hw_rev = 5;
        device.attach(port);
        QVERIFY(port.open());
        QByteArray leftover;
        leftover.append(static_cast<char>(0xFF));
        leftover.append(static_cast<char>(0x00));
        leftover.append(static_cast<char>(0xFF));
        port.queueIncoming(leftover);
        auto vna = nanovna::createVnaWithOverride(port, nanovna::VnaDriverOverride::VNA6000);
        QCOMPARE(vna->name(), QStringLiteral("VNA6000"));
        QCOMPARE(vna->sweepMaxFreqHz(), std::int64_t{6000000000});
        QVERIFY(vna->version() != QStringLiteral("0.0.0"));
        QVERIFY(vna->isValid());
    }
}

void TestVnaV2::shortReadAndTimeout()
{
    nanovna::MockTransport port;
    mock::V2Device device;
    device.attach(port);
    QVERIFY(port.open());
    nanovna::NanoVNA_V2 vna(port);
    vna.setDatapoints(11);
    vna.setSweep(100000000, 200000000);
    device.short_fifo = true;
    bool short_read = false;
    try {
        const auto ignored = vna.readValues(QStringLiteral("data 0"));
        Q_UNUSED(ignored);
    } catch (const nanovna::HardwareError &) {
        short_read = true;
    }
    QVERIFY(short_read);

    nanovna::MockTransport silent;
    QVERIFY(silent.open());
    nanovna::NanoVNA_V2 broken(silent, false);
    bool timed_out = false;
    try {
        const auto ignored = broken.readValues(QStringLiteral("data 0"));
        Q_UNUSED(ignored);
    } catch (const nanovna::HardwareError &) {
        timed_out = true;
    }
    QVERIFY(timed_out);
}

void TestVnaV2::sixtyFourBitFrequencies()
{
    nanovna::MockTransport port;
    mock::V2Device device;
    device.hw_rev = 5;
    device.attach(port);
    QVERIFY(port.open());
    nanovna::NanoVNA_VNA6000 vna(port);
    vna.setDatapoints(11);
    vna.setSweep(50000, 6000000000);
    const auto freqs = vna.readFrequencies();
    QCOMPARE(freqs.front(), std::int64_t{50000});
    QVERIFY(freqs.back() > 4000000000LL);
    QVERIFY(device.writes.contains(nanovna::encodeV2Write8(nanovna::kV2AddrSweepStart, 50000)));
}

void TestVnaV2::delayedRegisterReplies()
{
    nanovna::MockTransport port;
    mock::V2Device device;
    device.register_delay_ms = 80;
    device.attach(port);
    QVERIFY(port.open());
    nanovna::NanoVNA_V2 vna(port);
    QVERIFY(vna.isValid());
    QCOMPARE(vna.firmwareVersion().major, 1);
    QCOMPARE(vna.firmwareVersion().revision, 2);
}

void TestVnaV2::datapointsOnlyChangeUpdatesDevice()
{
    nanovna::MockTransport port;
    mock::V2Device device;
    device.attach(port);
    QVERIFY(port.open());
    nanovna::NanoVNA_V2 vna(port);
    vna.setDatapoints(101);
    vna.setSweep(100000000, 200000000);
    QCOMPARE(device.points, std::uint16_t{101});
    vna.setDatapoints(201);
    vna.setSweep(100000000, 200000000);
    QCOMPARE(device.points, std::uint16_t{201});
}

void TestVnaV2::fifoReadMoreThan255Points()
{
    nanovna::MockTransport port;
    mock::V2Device device;
    device.attach(port);
    QVERIFY(port.open());
    nanovna::NanoVNA_V2 vna(port);
    vna.setDatapoints(301);
    vna.setSweep(100000000, 400000000);
    const auto s11 = vna.readValues(QStringLiteral("data 0"));
    QCOMPARE(static_cast<int>(s11.size()), 301);
}

void TestVnaV2::liteVnaVersionString()
{
    nanovna::MockTransport port;
    mock::V2Device device;
    device.lite = true;
    device.attach(port);
    QVERIFY(port.open());
    nanovna::LiteVNA64 vna(port);
    QCOMPARE(vna.version(), QStringLiteral("2.2.0"));
}

QTEST_MAIN(TestVnaV2)
#include "test_vna_v2.moc"
