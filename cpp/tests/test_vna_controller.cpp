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

#include "session/VnaController.hpp"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

class TestVnaController : public QObject
{
    Q_OBJECT

private slots:
    void connectReplayAndSingleSweep();
    void continuousFreezePauseResume();
    void calibrationCaptureApplyClear();
    void referenceAndTouchstoneRoundTrip();
    void disconnectAndDestroyWhileSweeping();
};

namespace {

bool waitConnected(nanovna::VnaController &controller)
{
    if (controller.isConnected()) {
        return true;
    }
    QSignalSpy spy(&controller, &nanovna::VnaController::connectionChanged);
    return spy.wait(5000) && controller.isConnected();
}

bool waitSweepFinished(nanovna::VnaController &controller)
{
    QSignalSpy spy(&controller, &nanovna::VnaController::sweepFinished);
    controller.startSweep();
    return spy.wait(8000);
}

}  // namespace

void TestVnaController::connectReplayAndSingleSweep()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    QCOMPARE(controller.deviceInfo().name, QStringLiteral("ReplayVNA"));
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));
    QCOMPARE(static_cast<int>(controller.liveS11().size()), 11);
    QCOMPARE(controller.liveS11().front().freq_hz, std::int64_t{1000000});
    controller.disconnectDevice();
    QVERIFY(!controller.isConnected());
}

void TestVnaController::continuousFreezePauseResume()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Continuous);
    QSignalSpy updated(&controller, &nanovna::VnaController::sweepUpdated);
    controller.startSweep();
    QVERIFY(updated.wait(5000));
    controller.setFrozen(true);
    controller.setPaused(true);
    QVERIFY(controller.isFrozen());
    QVERIFY(controller.isPaused());
    QTest::qWait(80);
    controller.setPaused(false);
    controller.setFrozen(false);
    QVERIFY(!controller.isFrozen());
    QVERIFY(!controller.isPaused());
    QVERIFY(updated.wait(5000));
    controller.stopSweep();
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    controller.disconnectDevice();
}

void TestVnaController::calibrationCaptureApplyClear()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));
    QString error;
    QVERIFY(controller.captureStandard(nanovna::CalibrationStandard::Short, &error));
    QVERIFY(controller.captureStandard(nanovna::CalibrationStandard::Open, &error));
    QVERIFY(controller.captureStandard(nanovna::CalibrationStandard::Load, &error));
    std::vector<nanovna::Datapoint> short_dp;
    std::vector<nanovna::Datapoint> open_dp;
    std::vector<nanovna::Datapoint> load_dp;
    for (const nanovna::Datapoint &dp : controller.liveS11()) {
        short_dp.push_back({dp.freq_hz, -1.0, 0.0});
        open_dp.push_back({dp.freq_hz, 1.0, 0.0});
        load_dp.push_back({dp.freq_hz, 0.0, 0.0});
    }
    controller.workingCalibration() = nanovna::Calibration{};
    controller.workingCalibration().insert(QStringLiteral("short"), short_dp);
    controller.workingCalibration().insert(QStringLiteral("open"), open_dp);
    controller.workingCalibration().insert(QStringLiteral("load"), load_dp);
    controller.workingCalibration().cal_element.short_state = QStringLiteral("IDEAL");
    controller.workingCalibration().cal_element.open_state = QStringLiteral("IDEAL");
    controller.workingCalibration().cal_element.load_state = QStringLiteral("IDEAL");
    QVERIFY2(controller.applyCalibration(&error), qPrintable(error));
    QVERIFY(controller.activeCalibration());
    QVERIFY(controller.calibrationSummary().contains(QStringLiteral("1-port")));
    controller.resetCalibration();
    QVERIFY(!controller.activeCalibration());
    QCOMPARE(controller.calibrationSummary(), QStringLiteral("Uncalibrated"));
    controller.disconnectDevice();
}

void TestVnaController::referenceAndTouchstoneRoundTrip()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));
    controller.setCurrentAsReference();
    QCOMPARE(controller.referenceS11().size(), controller.liveS11().size());
    controller.clearReference();
    QVERIFY(controller.referenceS11().empty());

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString s1p = dir.filePath(QStringLiteral("sweep.s1p"));
    const QString s2p = dir.filePath(QStringLiteral("sweep.s2p"));
    QString error;
    QVERIFY2(controller.saveTouchstone(s1p, 1, &error), qPrintable(error));
    QVERIFY2(controller.saveTouchstone(s2p, 2, &error), qPrintable(error));
    QVERIFY2(controller.loadTouchstoneAsLive(s2p, &error), qPrintable(error));
    QCOMPARE(static_cast<int>(controller.liveS11().size()), 11);
    QVERIFY2(controller.loadTouchstoneAsReference(s1p, &error), qPrintable(error));
    QCOMPARE(static_cast<int>(controller.referenceS11().size()), 11);
    controller.disconnectDevice();
}

void TestVnaController::disconnectAndDestroyWhileSweeping()
{
    {
        nanovna::VnaController controller;
        controller.connectReplay();
        QVERIFY(waitConnected(controller));
        controller.setSweepRange(1000000, 5000000, 1, 21);
        controller.setSweepMode(nanovna::SweepMode::Continuous);
        controller.startSweep();
        QTest::qWait(50);
        controller.disconnectDevice();
        QVERIFY(!controller.isConnected());
    }
    {
        auto *controller = new nanovna::VnaController();
        controller->connectReplay();
        QVERIFY(waitConnected(*controller));
        controller->setSweepMode(nanovna::SweepMode::Continuous);
        controller->startSweep();
        QTest::qWait(40);
        delete controller;
    }
}

QTEST_MAIN(TestVnaController)
#include "test_vna_controller.moc"
