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

#include "hardware/DeviceDiscovery.h"
#include "hardware/MockTransport.h"
#include "hardware/NanoVNA.h"
#include "hardware/ProtocolParse.h"
#include "hardware/VnaFactory.h"
#include "mock_devices.hpp"

#include <QtTest>

#include <algorithm>
#include <clocale>
#include <cstdint>
#include <string>

class TestVnaV1 : public QObject
{
    Q_OBJECT

private slots:
    void localeIndependentParsing();
    void usbTableContainsPriorityDevices();
    void promptSynchronizationAndEcho();
    void h4FeaturesAndScanMask();
    void frequenciesAndDataParsing();
    void detectH4FromInfo();
    void malformedAndTimeoutErrors();
    void pauseResumeCommands();
    void h4ScanMaskOmitsPlainScan();
    void detectNanoVnaHAndUnsupported();
};

void TestVnaV1::localeIndependentParsing()
{
    const char *current_locale = std::setlocale(LC_ALL, nullptr);
    const std::string previous_locale =
        current_locale != nullptr ? std::string(current_locale) : std::string();

    struct RestoreLocale {
        std::string previous;
        ~RestoreLocale()
        {
            if (!previous.empty()) {
                std::setlocale(LC_ALL, previous.c_str());
            }
        }
    } restore{previous_locale};

    std::setlocale(LC_NUMERIC, "de_DE.UTF-8");
    const auto value = nanovna::parseDouble("1.25");
    const bool have_value = value.has_value();
    const double parsed = have_value ? *value : 0.0;
    const auto freq = nanovna::parseFrequencyLine("6300000000");
    const bool have_freq = freq.has_value();
    const auto parsed_freq = have_freq ? *freq : std::int64_t{0};

    if (!previous_locale.empty()) {
        std::setlocale(LC_ALL, previous_locale.c_str());
    }

    QVERIFY(have_value);
    QCOMPARE(parsed, 1.25);
    QVERIFY(have_freq);
    QCOMPARE(parsed_freq, std::int64_t{6300000000});
}

void TestVnaV1::usbTableContainsPriorityDevices()
{
    QCOMPARE(nanovna::usbTypeName(0x0483, 0x5740), QStringLiteral("NanoVNA"));
    QCOMPARE(nanovna::usbTypeName(0x04B4, 0x0008), QStringLiteral("S-A-A-2"));
    QCOMPARE(nanovna::usbTypeName(0x16C0, 0x0483), QStringLiteral("AVNA"));
    QVERIFY(nanovna::usbTypeName(0x0000, 0x0000).isEmpty());
}

void TestVnaV1::promptSynchronizationAndEcho()
{
    nanovna::MockTransport port;
    mock::V1Device device;
    device.attach(port);
    QVERIFY(port.open());
    nanovna::NanoVNA vna(port);
    QVERIFY(vna.isValid());
    QCOMPARE(vna.version(), QStringLiteral("1.0.7"));
    QVERIFY(port.written().contains("version\r"));
}

void TestVnaV1::h4FeaturesAndScanMask()
{
    nanovna::MockTransport port;
    mock::V1Device device;
    device.firmware = QStringLiteral("1.2.0");
    device.attach(port);
    QVERIFY(port.open());
    nanovna::NanoVNA_H4 vna(port);
    QCOMPARE(vna.name(), QStringLiteral("NanoVNA-H4"));
    QCOMPARE(vna.sweepMaxFreqHz(), std::int64_t{1500000000});
    const auto points = vna.validDatapoints();
    QVERIFY(std::find(points.begin(), points.end(), 401) != points.end());
    QVERIFY(vna.features().contains(QStringLiteral("Scan mask command")));
    QVERIFY(vna.features().contains(QStringLiteral("Bandwidth")));
}

void TestVnaV1::frequenciesAndDataParsing()
{
    nanovna::MockTransport port;
    mock::V1Device device;
    device.attach(port);
    QVERIFY(port.open());
    nanovna::NanoVNA_H4 vna(port);
    vna.setDatapoints(11);
    vna.setSweep(1000000, 11000000);
    const auto freqs = vna.readFrequencies();
    QCOMPARE(static_cast<int>(freqs.size()), 11);
    QCOMPARE(freqs.front(), std::int64_t{1000000});
    QCOMPARE(freqs.back(), std::int64_t{11000000});
    const auto s11 = vna.readValues(QStringLiteral("data 0"));
    const auto s21 = vna.readValues(QStringLiteral("data 1"));
    QCOMPARE(static_cast<int>(s11.size()), 11);
    QCOMPARE(s11.front().real(), 0.10);
    QCOMPARE(s11.front().imag(), -0.20);
    QCOMPARE(s21.front().real(), 0.30);
    QCOMPARE(s21.front().imag(), 0.40);
}

void TestVnaV1::detectH4FromInfo()
{
    nanovna::MockTransport port;
    mock::V1Device device;
    device.attach(port);
    QVERIFY(port.open());
    const nanovna::DetectedVna detected = nanovna::detectVna(port);
    QCOMPARE(detected.kind, nanovna::VnaKind::NanoVNA_H4);
}

void TestVnaV1::malformedAndTimeoutErrors()
{
    nanovna::MockTransport port;
    mock::V1Device device;
    device.attach(port);
    QVERIFY(port.open());
    nanovna::NanoVNA_H4 vna(port);
    vna.setDatapoints(11);
    vna.setSweep(1000000, 2000000);
    device.malformed_next = true;
    bool malformed = false;
    try {
        const auto ignored = vna.readValues(QStringLiteral("data 0"));
        Q_UNUSED(ignored);
    } catch (const nanovna::HardwareError &) {
        malformed = true;
    }
    QVERIFY(malformed);

    nanovna::MockTransport silent;
    QVERIFY(silent.open());
    silent.setTimeout(1);
    nanovna::NanoVNA broken(silent, false);
    bool timed_out = false;
    try {
        const auto ignored = broken.readFrequencies();
        Q_UNUSED(ignored);
    } catch (const nanovna::HardwareError &) {
        timed_out = true;
    }
    QVERIFY(timed_out);
}

void TestVnaV1::pauseResumeCommands()
{
    nanovna::MockTransport port;
    mock::V1Device device;
    device.attach(port);
    QVERIFY(port.open());
    nanovna::NanoVNA vna(port);
    port.clearWritten();
    vna.pause();
    QVERIFY(port.written().contains("pause\r"));
    port.clearWritten();
    vna.resume();
    QVERIFY(port.written().contains("resume\r"));
}

void TestVnaV1::h4ScanMaskOmitsPlainScan()
{
    nanovna::MockTransport port;
    mock::V1Device device;
    device.firmware = QStringLiteral("1.2.0");
    device.attach(port);
    QVERIFY(port.open());
    nanovna::NanoVNA_H4 vna(port);
    vna.setDatapoints(11);
    port.clearWritten();
    vna.setSweep(1000000, 11000000);
    const auto freqs = vna.readFrequencies();
    const auto s11 = vna.readValues(QStringLiteral("data 0"));
    QCOMPARE(static_cast<int>(freqs.size()), 11);
    QCOMPARE(static_cast<int>(s11.size()), 11);
    const QByteArray written = port.written();
    QVERIFY(written.contains("scan 1000000 11000000 11 0b001\r"));
    QVERIFY(written.contains("scan 1000000 11000000 11 0b110\r"));
    QVERIFY(!written.contains("scan 1000000 11000000 11\r"));
}

void TestVnaV1::detectNanoVnaHAndUnsupported()
{
    {
        nanovna::MockTransport port;
        mock::V1Device device;
        device.info = QStringLiteral("Board: NanoVNA-H\nNanoVNA-H");
        device.attach(port);
        QVERIFY(port.open());
        const auto detected = nanovna::detectVna(port);
        QCOMPARE(detected.kind, nanovna::VnaKind::NanoVNA_H);
        auto vna = nanovna::createVna(port, detected.kind);
        QCOMPARE(vna->sweepMaxFreqHz(), std::int64_t{1500000000});
    }
    {
        nanovna::MockTransport port;
        mock::V1Device device;
        device.info = QStringLiteral("tinySA ultra\ntinySA4");
        device.attach(port);
        QVERIFY(port.open());
        const auto detected = nanovna::detectVna(port);
        QCOMPARE(detected.kind, nanovna::VnaKind::Unsupported);
    }
}

QTEST_MAIN(TestVnaV1)
#include "test_vna_v1.moc"
