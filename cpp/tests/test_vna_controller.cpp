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
#include "session/VnaController.hpp"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTextStream>
#include <QtTest>

#include <cmath>

class TestVnaController : public QObject
{
    Q_OBJECT

private slots:
    void connectReplayAndSingleSweep();
    void connectingStateBlocksDuplicateConnect();
    void continuousFreezePauseResume();
    void calibrationCaptureApplyClear();
    void calibrationSaveReloadFidelity();
    void applyResetRefreshesExistingSweep();
    void midSweepCaptureRejected();
    void referenceAndTouchstoneRoundTrip();
    void s2pWritesZeroS12S22AndFailedSaveKeepsFile();
    void continuousStartStopAndDisconnectDoNotDeadlock();
    void boundedReplayContinuousMode();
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

void insertIdealSol(nanovna::VnaController &controller)
{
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
}

}  // namespace

void TestVnaController::connectingStateBlocksDuplicateConnect()
{
    nanovna::VnaController controller;
    QVERIFY(!controller.isConnecting());
    controller.connectReplay();
    QVERIFY(controller.isConnecting());
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    QVERIFY(!controller.isConnecting());
    QVERIFY(controller.isConnected());
}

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
    QVERIFY(controller.hasCompletedRawSweep());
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
    insertIdealSol(controller);
    QVERIFY2(controller.applyCalibration(&error), qPrintable(error));
    QVERIFY(controller.activeCalibration());
    QVERIFY(controller.calibrationSummary().contains(QStringLiteral("1-port")));
    controller.resetCalibration();
    QVERIFY(!controller.activeCalibration());
    QCOMPARE(controller.calibrationSummary(), QStringLiteral("Uncalibrated"));
    controller.disconnectDevice();
}

void TestVnaController::calibrationSaveReloadFidelity()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));
    insertIdealSol(controller);
    QString error;
    QVERIFY2(controller.applyCalibration(&error), qPrintable(error));
    const auto corrected = controller.liveS11();
    QVERIFY(!corrected.empty());

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("reload.cal"));
    QVERIFY2(controller.saveCalibration(path, &error), qPrintable(error));
    controller.resetCalibration();
    QVERIFY2(controller.loadCalibration(path, &error), qPrintable(error));
    QCOMPARE(controller.workingCalibration().cal_element.short_state, QStringLiteral("IDEAL"));
    QCOMPARE(static_cast<int>(controller.liveS11().size()), static_cast<int>(corrected.size()));
    QVERIFY(std::abs(controller.liveS11().front().re - corrected.front().re) < 1e-9);
    QVERIFY(std::abs(controller.liveS11().front().im - corrected.front().im) < 1e-9);
    controller.disconnectDevice();
}

void TestVnaController::applyResetRefreshesExistingSweep()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));
    const auto raw = controller.rawS11();
    std::vector<nanovna::Datapoint> short_dp;
    std::vector<nanovna::Datapoint> open_dp;
    std::vector<nanovna::Datapoint> load_dp;
    for (const nanovna::Datapoint &dp : controller.liveS11()) {
        short_dp.push_back({dp.freq_hz, -0.85, 0.05});
        open_dp.push_back({dp.freq_hz, 0.90, -0.04});
        load_dp.push_back({dp.freq_hz, 0.04, 0.01});
    }
    controller.workingCalibration() = nanovna::Calibration{};
    controller.workingCalibration().insert(QStringLiteral("short"), short_dp);
    controller.workingCalibration().insert(QStringLiteral("open"), open_dp);
    controller.workingCalibration().insert(QStringLiteral("load"), load_dp);
    QString error;
    QVERIFY2(controller.applyCalibration(&error), qPrintable(error));
    QVERIFY(std::abs(controller.liveS11().front().re - raw.front().re) > 1e-6
            || std::abs(controller.liveS11().front().im - raw.front().im) > 1e-6);
    controller.resetCalibration();
    QVERIFY(std::abs(controller.liveS11().front().re - raw.front().re) < 1e-12);
    controller.disconnectDevice();
}

void TestVnaController::midSweepCaptureRejected()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Continuous);
    controller.startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(controller.isSweeping(), 2000);
    QString error;
    QVERIFY(!controller.captureStandard(nanovna::CalibrationStandard::Short, &error));
    QVERIFY(error.contains(QStringLiteral("Stop")) || error.contains(QStringLiteral("completed")));
    controller.stopSweep();
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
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

void TestVnaController::s2pWritesZeroS12S22AndFailedSaveKeepsFile()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString s2p = dir.filePath(QStringLiteral("zeros.s2p"));
    QString error;
    QVERIFY2(controller.saveTouchstone(s2p, 2, &error), qPrintable(error));
    nanovna::Touchstone loaded(s2p);
    loaded.load();
    QCOMPARE(static_cast<int>(loaded.s12().size()), 11);
    QCOMPARE(loaded.s12().front().re, 0.0);
    QCOMPARE(loaded.s12().front().im, 0.0);
    QCOMPARE(loaded.s22().front().re, 0.0);
    QCOMPARE(loaded.s22().front().im, 0.0);

    const QString keep = dir.filePath(QStringLiteral("keep.s2p"));
    QFile keep_file(keep);
    QVERIFY(keep_file.open(QIODevice::WriteOnly | QIODevice::Text));
    QTextStream out(&keep_file);
    out << "ORIGINAL\n";
    keep_file.close();

    nanovna::Touchstone broken(keep);
    broken.setS11(controller.liveS11());
    bool threw = false;
    try {
        broken.save(4);
    } catch (const std::exception &) {
        threw = true;
    }
    QVERIFY(threw);
    QFile check(keep);
    QVERIFY(check.open(QIODevice::ReadOnly | QIODevice::Text));
    QCOMPARE(QString::fromUtf8(check.readAll()), QStringLiteral("ORIGINAL\n"));
    controller.disconnectDevice();
}

void TestVnaController::continuousStartStopAndDisconnectDoNotDeadlock()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Continuous);
    controller.startSweep();
    controller.stopSweep();
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    controller.startSweep();
    controller.disconnectDevice();
    QVERIFY(!controller.isConnected());
}

void TestVnaController::boundedReplayContinuousMode()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Continuous);
    QSignalSpy updated(&controller, &nanovna::VnaController::liveDataChanged);
    controller.startSweep();
    QTest::qWait(400);
    const auto updates = updated.count();
    controller.stopSweep();
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    QVERIFY(updates >= 1);
    QVERIFY2(updates < 40, qPrintable(QStringLiteral("too many GUI updates: %1").arg(updates)));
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
