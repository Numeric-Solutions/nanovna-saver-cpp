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
#include "hardware/MockTransport.h"
#include "session/VnaController.hpp"
#include "mock_devices.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTextStream>
#include <QtTest>

#include <QElapsedTimer>
#include <QThread>

#include <chrono>
#include <cmath>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <set>

class TestVnaController : public QObject
{
    Q_OBJECT

private slots:
    void connectReplayAndSingleSweep();
    void connectingStateBlocksDuplicateConnect();
    void continuousFreezePauseResume();
    void calibrationCaptureApplyClear();
    void calibrationSaveReloadFidelity();
    void calibrationSaveFailureEmitsError();
    void applyResetRefreshesExistingSweep();
    void resetDuringContinuousKeepsCalibrationConsistent();
    void resetRightAfterStopKeepsUncorrectedData();
    void resetAfterStopFinishHandlerSeesConsistentStatusAndData_data();
    void resetAfterStopFinishHandlerSeesConsistentStatusAndData();
    void staleGenerationFlushDoesNotReachSweepUpdated();
    void calibrationActionsRefuseWhileSweepStopping();
    void failedStartDoesNotRestoreStaleWorkerData();
    void fastSingleSweepEmitsSweepUpdated();
    void stopThenOpenFileWhileFinishQueuedKeepsLoadedMeasurement();
    void midSweepCaptureRejected();
    void referenceAndTouchstoneRoundTrip();
    void s2pWritesZeroS12S22AndFailedSaveKeepsFile();
    void continuousStartStopAndDisconnectDoNotDeadlock();
    void stopBetweenGenerationCheckAndStartDoesNotLoseCancel();
    void restartDuringStartWindowDoesNotReviveCancelledSweep();
    void stopThenStartDuringStartWindowRunsOnlyTheNewSweep();
    void lateStopDoesNotCancelTheNextSweep();
    void restartRunningSweepDoesNotReportStaleCancelError();
    void currentSweepErrorIsStillReported();
    void stoppedPartialSweepIsNotAcceptedAsCalibrationStandard();
    void openingFileDuringSweepKeepsLoadedMeasurement();
    void saveOnSweepFinishedIsAccepted();
    void continuousMidPassStopKeepsLastFullPass();
    void resetSweepFailureKeepsCompletedSweep();
    void continuousSaveUsesLastFullPassWhileRunning();
    void startStartStopDoesNotMarkZerosComplete();
    void applyCalibrationCorrectsStoppedPartialTrace();
    void averagedOpenCaptureStoresExactFrequencyCount();
    void freezeOpenFileResumeKeepsLoadedMeasurement();
    void freezeStopApplyResumeKeepsCorrectedTrace();
    void lateFinishDoesNotOverwriteLoadedFile();
    void fileOpenDuringSweepStartKeepsLoadedMeasurement();
    void boundedReplayContinuousMode();
    void disconnectAndDestroyWhileSweeping();
    void vna6000OverrideSweepsToSixGigahertz();
    void reconnectPreservesVna6000Override();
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

struct StartLatch {
    std::mutex mutex;
    std::condition_variable cv;
    bool reached_start_window = false;
    bool release_start = false;
    int calls = 0;
};

void releaseLatch(const std::shared_ptr<StartLatch> &latch)
{
    {
        std::lock_guard<std::mutex> lock(latch->mutex);
        latch->release_start = true;
    }
    latch->cv.notify_all();
}

bool waitForLatch(const std::shared_ptr<StartLatch> &latch)
{
    std::unique_lock<std::mutex> lock(latch->mutex);
    return latch->cv.wait_for(lock, std::chrono::seconds(5),
                              [latch]() { return latch->reached_start_window; });
}

void installFirstCallStartLatch(nanovna::VnaController &controller,
                                const std::shared_ptr<StartLatch> &latch)
{
    controller.setBeforeWorkerStartHookForTest([latch]() {
        std::unique_lock<std::mutex> lock(latch->mutex);
        ++latch->calls;
        if (latch->calls > 1) {
            return;
        }
        latch->reached_start_window = true;
        latch->cv.notify_all();
        latch->cv.wait_for(lock, std::chrono::seconds(5),
                           [latch]() { return latch->release_start; });
    });
}

void clearControllerTestHooks(nanovna::VnaController &controller)
{
    controller.stopSweep();
    controller.disconnectDevice();
    controller.setBeforeWorkerStartHookForTest({});
    controller.setAfterCancelGenerationBumpHookForTest({});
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

void installV1MockFactory(nanovna::VnaController &controller,
                          const std::shared_ptr<mock::V1Device> &device)
{
    controller.setTransportFactory([device](const QString &port_name) {
        auto transport = std::make_unique<nanovna::MockTransport>(port_name);
        device->attach(*transport);
        return transport;
    });
}

int uniqueFrequencyCount(const std::vector<nanovna::Datapoint> &points)
{
    std::set<std::int64_t> freqs;
    for (const nanovna::Datapoint &point : points) {
        freqs.insert(point.freq_hz);
    }
    return static_cast<int>(freqs.size());
}

bool tracesDiffer(const std::vector<nanovna::Datapoint> &left,
                  const std::vector<nanovna::Datapoint> &right)
{
    if (left.size() != right.size() || left.empty()) {
        return true;
    }
    return std::abs(left.front().re - right.front().re) > 1e-6
        || std::abs(left.front().im - right.front().im) > 1e-6;
}

bool tracesMatch(const std::vector<nanovna::Datapoint> &left,
                 const std::vector<nanovna::Datapoint> &right)
{
    if (left.size() != right.size() || left.empty()) {
        return false;
    }
    return std::abs(left.front().re - right.front().re) < 1e-12
        && std::abs(left.front().im - right.front().im) < 1e-12;
}

void insertSol(nanovna::VnaController &controller, double short_re, double open_re, double load_re)
{
    std::vector<nanovna::Datapoint> short_dp;
    std::vector<nanovna::Datapoint> open_dp;
    std::vector<nanovna::Datapoint> load_dp;
    for (const nanovna::Datapoint &dp : controller.liveS11()) {
        short_dp.push_back({dp.freq_hz, short_re, 0.05});
        open_dp.push_back({dp.freq_hz, open_re, -0.04});
        load_dp.push_back({dp.freq_hz, load_re, 0.01});
    }
    controller.workingCalibration() = nanovna::Calibration{};
    controller.workingCalibration().insert(QStringLiteral("short"), short_dp);
    controller.workingCalibration().insert(QStringLiteral("open"), open_dp);
    controller.workingCalibration().insert(QStringLiteral("load"), load_dp);
}

void insertNonIdealSol(nanovna::VnaController &controller)
{
    insertSol(controller, -0.85, 0.90, 0.04);
}

void insertAlternateSol(nanovna::VnaController &controller)
{
    insertSol(controller, -0.55, 0.70, 0.12);
}

bool waitUntilIdleWithoutGuiEvents(nanovna::VnaController &controller, int timeout_ms)
{
    QElapsedTimer timer;
    timer.start();
    while (controller.isSweeping() && timer.elapsed() < timeout_ms) {
        QThread::msleep(1);
    }
    return !controller.isSweeping();
}

struct ReleaseHoldOnExit {
    std::shared_ptr<mock::V1Device> device;
    ~ReleaseHoldOnExit()
    {
        if (device) {
            device->setHoldDataRead(false);
        }
    }
};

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

void TestVnaController::calibrationSaveFailureEmitsError()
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

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString blocker = dir.filePath(QStringLiteral("not-a-dir"));
    QFile blocker_file(blocker);
    QVERIFY(blocker_file.open(QIODevice::WriteOnly));
    blocker_file.write("x");
    blocker_file.close();

    QSignalSpy errors(&controller, &nanovna::VnaController::errorOccurred);
    QVERIFY(errors.isValid());
    QVERIFY(!controller.saveCalibration(QDir(blocker).filePath(QStringLiteral("out.cal")), &error));
    QCOMPARE(errors.count(), 1);
    QVERIFY2(errors.front().front().toString().contains(QStringLiteral("failed to write calibration")),
             qPrintable(errors.front().front().toString()));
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

void TestVnaController::resetDuringContinuousKeepsCalibrationConsistent()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    device->data_delay_ms.store(30);
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));
    insertNonIdealSol(controller);
    QString error;
    QVERIFY2(controller.applyCalibration(&error), qPrintable(error));
    QVERIFY(controller.calibrationSummary().contains(QStringLiteral("1-port")));
    QVERIFY(tracesDiffer(controller.liveS11(), controller.rawS11()));

    controller.setSweepMode(nanovna::SweepMode::Continuous);
    controller.startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(controller.hasCompletedRawSweep() && controller.isSweeping(), 15000);
    QVERIFY(tracesDiffer(controller.completedS11(), controller.rawS11()));

    error.clear();
    QVERIFY2(!controller.resetCalibration(&error), "Reset during Continuous must be refused");
    QVERIFY2(error.contains(QStringLiteral("Stop the sweep")), qPrintable(error));
    QVERIFY(controller.activeCalibration());
    QVERIFY(controller.calibrationSummary().contains(QStringLiteral("1-port")));
    QVERIFY(controller.isSweeping());

    const int reads_after_reset = device->data_reads.load();
    QTRY_VERIFY_WITH_TIMEOUT(device->data_reads.load() >= reads_after_reset + 2, 8000);
    QVERIFY(controller.calibrationSummary().contains(QStringLiteral("1-port")));
    QVERIFY(tracesDiffer(controller.liveS11(), controller.rawS11()));
    QVERIFY(tracesDiffer(controller.completedS11(), controller.rawS11()));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString during_path = dir.filePath(QStringLiteral("during-continuous.s1p"));
    QVERIFY2(controller.saveTouchstone(during_path, 1, &error), qPrintable(error));
    nanovna::Touchstone during_save(during_path);
    during_save.load();
    QVERIFY(tracesDiffer(during_save.s11(), controller.rawS11()));

    controller.stopSweep();
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    QCoreApplication::processEvents();
    QVERIFY2(controller.resetCalibration(&error), qPrintable(error));
    QCOMPARE(controller.calibrationSummary(), QStringLiteral("Uncalibrated"));
    QVERIFY(!controller.activeCalibration());
    QVERIFY(tracesMatch(controller.liveS11(), controller.rawS11()));
    QVERIFY(tracesMatch(controller.completedS11(), controller.rawS11()));
    const QString after_path = dir.filePath(QStringLiteral("after-reset.s1p"));
    QVERIFY2(controller.saveTouchstone(after_path, 1, &error), qPrintable(error));
    nanovna::Touchstone after_save(after_path);
    after_save.load();
    QVERIFY(tracesMatch(after_save.s11(), controller.rawS11()));
    controller.disconnectDevice();
}

void TestVnaController::resetRightAfterStopKeepsUncorrectedData()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    ReleaseHoldOnExit release_hold{device};
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 5000000, 5, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));
    insertNonIdealSol(controller);
    QString error;
    QVERIFY2(controller.applyCalibration(&error), qPrintable(error));
    QVERIFY(tracesDiffer(controller.liveS11(), controller.rawS11()));

    device->setHoldDataRead(true);
    controller.startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(device->in_data_read.load(), 8000);
    const int reads_before = device->data_reads.load();
    device->releaseOneDataRead();
    QTRY_VERIFY_WITH_TIMEOUT(device->data_reads.load() > reads_before, 8000);
    QTRY_VERIFY_WITH_TIMEOUT(device->in_data_read.load(), 8000);
    QVERIFY(controller.isSweeping());
    controller.stopSweep();
    QVERIFY2(controller.isSweeping(), "held mock read must keep the worker stopping");
    error.clear();
    QVERIFY2(!controller.resetCalibration(&error),
             "Reset while the worker is still stopping must be refused");
    QVERIFY2(error.contains(QStringLiteral("still stopping")), qPrintable(error));
    device->setHoldDataRead(false);
    QVERIFY2(waitUntilIdleWithoutGuiEvents(controller, 8000),
             "worker did not go idle after Stop");

    QVERIFY2(controller.resetCalibration(&error), qPrintable(error));
    QCoreApplication::processEvents();
    QTest::qWait(150);
    QCoreApplication::processEvents();
    QCOMPARE(controller.calibrationSummary(), QStringLiteral("Uncalibrated"));
    QVERIFY(!controller.activeCalibration());
    QVERIFY(!controller.rawS11().empty());
    QVERIFY2(controller.rawS11().front().re != 0.0 || controller.rawS11().front().im != 0.0,
             "stopped sweep did not keep the first measured segment");
    QVERIFY(tracesMatch(controller.liveS11(), controller.rawS11()));
    if (controller.hasCompletedRawSweep()) {
        QVERIFY(tracesMatch(controller.completedS11(), controller.rawS11()));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("reset-after-stop.s1p"));
        QVERIFY2(controller.saveTouchstone(path, 1, &error), qPrintable(error));
        nanovna::Touchstone saved(path);
        saved.load();
        QVERIFY(tracesMatch(saved.s11(), controller.rawS11()));
    }
    controller.disconnectDevice();
}

void TestVnaController::resetAfterStopFinishHandlerSeesConsistentStatusAndData_data()
{
    QTest::addColumn<QString>("action");
    QTest::newRow("reset") << QStringLiteral("reset");
    QTest::newRow("apply") << QStringLiteral("apply");
    QTest::newRow("load") << QStringLiteral("load");
}

void TestVnaController::resetAfterStopFinishHandlerSeesConsistentStatusAndData()
{
    QFETCH(QString, action);

    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    ReleaseHoldOnExit release_hold{device};
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 5000000, 5, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));
    insertNonIdealSol(controller);
    QString error;
    QVERIFY2(controller.applyCalibration(&error), qPrintable(error));
    QVERIFY(tracesDiffer(controller.liveS11(), controller.rawS11()));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString cal_path = dir.filePath(QStringLiteral("alternate.cal"));
    if (action == QLatin1String("load")) {
        insertAlternateSol(controller);
        QVERIFY2(controller.saveCalibration(cal_path, &error), qPrintable(error));
        insertNonIdealSol(controller);
        QVERIFY2(controller.applyCalibration(&error), qPrintable(error));
    }

    device->setHoldDataRead(true);
    controller.startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(device->in_data_read.load(), 8000);
    const int reads_before = device->data_reads.load();
    device->releaseOneDataRead();
    QTRY_VERIFY_WITH_TIMEOUT(device->data_reads.load() > reads_before, 8000);
    QTRY_VERIFY_WITH_TIMEOUT(device->in_data_read.load(), 8000);
    QTRY_VERIFY_WITH_TIMEOUT(controller.rawS11().front().re != 0.0
                                 && tracesDiffer(controller.liveS11(), controller.rawS11()),
                             8000);
    QVERIFY(controller.isSweeping());
    controller.stopSweep();
    device->setHoldDataRead(false);
    QVERIFY2(waitUntilIdleWithoutGuiEvents(controller, 8000),
             "worker did not go idle after Stop");

    const QString summary_before = controller.calibrationSummary();
    const auto live_before = controller.liveS11();
    const auto active_before = controller.activeCalibration();
    QVERIFY(summary_before.contains(QStringLiteral("1-port")));
    QVERIFY(tracesDiffer(live_before, controller.rawS11()));

    bool handler_ran = false;
    bool consistent = false;
    bool calibration_changed_before_finish = false;
    QString summary_in_handler;
    const QMetaObject::Connection finished_connection = QObject::connect(
        &controller, &nanovna::VnaController::sweepFinished, &controller, [&]() {
            handler_ran = true;
            summary_in_handler = controller.calibrationSummary();
            const bool calibrated = summary_in_handler.contains(QStringLiteral("1-port"));
            const bool uncalibrated = summary_in_handler == QStringLiteral("Uncalibrated");
            const bool corrected = tracesDiffer(controller.liveS11(), controller.rawS11());
            const bool uncorrected = tracesMatch(controller.liveS11(), controller.rawS11());
            consistent = ((calibrated && corrected) || (uncalibrated && uncorrected))
                && controller.activeCalibration() == active_before;
        });
    const QMetaObject::Connection changed_connection = QObject::connect(
        &controller, &nanovna::VnaController::calibrationChanged, &controller, [&]() {
            if (!handler_ran) {
                calibration_changed_before_finish = true;
            }
        });

    if (action == QLatin1String("reset")) {
        QVERIFY2(controller.resetCalibration(&error), qPrintable(error));
    } else if (action == QLatin1String("apply")) {
        insertAlternateSol(controller);
        QVERIFY2(controller.applyCalibration(&error), qPrintable(error));
    } else {
        QVERIFY2(controller.loadCalibration(cal_path, &error), qPrintable(error));
    }
    QObject::disconnect(finished_connection);
    QObject::disconnect(changed_connection);
    QVERIFY2(handler_ran,
             qPrintable(QStringLiteral("%1 after Stop did not deliver the queued sweepFinished")
                            .arg(action)));
    QVERIFY2(!calibration_changed_before_finish,
             qPrintable(QStringLiteral("%1 changed calibration before the queued sweepFinished")
                            .arg(action)));
    QVERIFY2(consistent,
             qPrintable(QStringLiteral("sweepFinished handler saw mismatched status '%1'")
                            .arg(summary_in_handler)));
    if (action == QLatin1String("reset")) {
        QCOMPARE(controller.calibrationSummary(), QStringLiteral("Uncalibrated"));
        QVERIFY(tracesMatch(controller.liveS11(), controller.rawS11()));
    } else {
        QVERIFY(controller.calibrationSummary().contains(QStringLiteral("1-port")));
        QVERIFY(tracesDiffer(controller.liveS11(), live_before));
        QVERIFY(tracesDiffer(controller.liveS11(), controller.rawS11()));
    }
    controller.disconnectDevice();
}

void TestVnaController::staleGenerationFlushDoesNotReachSweepUpdated()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    ReleaseHoldOnExit release_hold{device};
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));
    insertNonIdealSol(controller);
    QString error;
    QVERIFY2(controller.applyCalibration(&error), qPrintable(error));
    QVERIFY(tracesDiffer(controller.liveS11(), controller.rawS11()));

    controller.setSweepMode(nanovna::SweepMode::Continuous);
    device->setHoldDataRead(true);
    controller.startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(device->in_data_read.load(), 8000);
    controller.setFrozen(true);
    QVERIFY(controller.isFrozen());
    const int reads_before_unhold = device->data_reads.load();
    device->setHoldDataRead(false);
    // Wait for a later read so the frozen worker has stored the previous
    // segment and left a pending update that Start will flush.
    QTRY_VERIFY_WITH_TIMEOUT(device->data_reads.load() >= reads_before_unhold + 2, 8000);
    controller.stopSweep();
    QVERIFY2(waitUntilIdleWithoutGuiEvents(controller, 8000),
             "worker did not go idle after Stop");
    QVERIFY2(controller.resetCalibration(&error), qPrintable(error));
    QCOMPARE(controller.calibrationSummary(), QStringLiteral("Uncalibrated"));
    QVERIFY(tracesMatch(controller.liveS11(), controller.rawS11()));
    const auto uncorrected = controller.liveS11();

    auto latch = std::make_shared<StartLatch>();
    installFirstCallStartLatch(controller, latch);
    QSignalSpy updated(&controller, &nanovna::VnaController::sweepUpdated);
    controller.startSweep();
    QVERIFY2(waitForLatch(latch), "new sweep did not reach the start window");
    QCoreApplication::processEvents();
    QCOMPARE(updated.count(), 0);
    QCOMPARE(controller.calibrationSummary(), QStringLiteral("Uncalibrated"));
    QVERIFY2(tracesMatch(controller.liveS11(), uncorrected),
             "stale worker update restored the previous calibrated trace");
    QVERIFY2(tracesMatch(controller.liveS11(), controller.rawS11()),
             "stale worker update corrected the live trace after Reset");
    releaseLatch(latch);
    controller.stopSweep();
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    clearControllerTestHooks(controller);
}

void TestVnaController::calibrationActionsRefuseWhileSweepStopping()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    ReleaseHoldOnExit release_hold{device};
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));
    insertNonIdealSol(controller);
    QString error;
    QVERIFY2(controller.applyCalibration(&error), qPrintable(error));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString cal_path = dir.filePath(QStringLiteral("refuse.cal"));
    QVERIFY2(controller.saveCalibration(cal_path, &error), qPrintable(error));

    const auto refused_with = [&](const QString &needle) {
        QString apply_error;
        QString load_error;
        QString reset_error;
        QString capture_error;
        const bool apply_refused = !controller.applyCalibration(&apply_error);
        const bool load_refused = !controller.loadCalibration(cal_path, &load_error);
        const bool reset_refused = !controller.resetCalibration(&reset_error);
        const bool capture_refused =
            !controller.captureStandard(nanovna::CalibrationStandard::Short, &capture_error);
        return apply_refused && load_refused && reset_refused && capture_refused
            && apply_error.contains(needle) && load_error.contains(needle)
            && reset_error.contains(needle) && capture_error.contains(needle)
            && controller.activeCalibration();
    };

    controller.setSweepMode(nanovna::SweepMode::Continuous);
    device->setHoldDataRead(true);
    controller.startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(device->in_data_read.load(), 8000);
    QVERIFY(controller.isSweeping());
    QVERIFY2(refused_with(QStringLiteral("Stop the sweep first")),
             "Apply, Load, Reset, and Capture must ask to stop a running sweep");
    QString capture_error;
    QVERIFY(!controller.captureStandard(nanovna::CalibrationStandard::Short, &capture_error));
    QVERIFY2(capture_error.contains(QStringLiteral("Single or Averaged")), qPrintable(capture_error));

    controller.stopSweep();
    QVERIFY2(controller.isSweeping(), "held mock read must keep the worker stopping");
    QVERIFY2(refused_with(QStringLiteral("still stopping")),
             "Apply, Load, Reset, and Capture must say the sweep is still stopping");

    device->setHoldDataRead(false);
    QVERIFY2(waitUntilIdleWithoutGuiEvents(controller, 8000),
             "worker did not go idle after Stop");
    QVERIFY(controller.activeCalibration());
    controller.disconnectDevice();
}

void TestVnaController::failedStartDoesNotRestoreStaleWorkerData()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));
    insertNonIdealSol(controller);
    QString error;
    QVERIFY2(controller.applyCalibration(&error), qPrintable(error));
    const auto corrected = controller.liveS11();
    QVERIFY(tracesDiffer(corrected, controller.rawS11()));
    QVERIFY2(controller.resetCalibration(&error), qPrintable(error));
    const auto uncorrected = controller.liveS11();
    QVERIFY(tracesMatch(uncorrected, controller.rawS11()));
    QVERIFY(tracesDiffer(corrected, uncorrected));

    controller.setBeforeWorkerStartHookForTest([device]() { device->closePort(); });
    QSignalSpy reset_updated(&controller, &nanovna::VnaController::sweepUpdated);
    QSignalSpy reset_finished(&controller, &nanovna::VnaController::sweepFinished);
    QSignalSpy reset_errors(&controller, &nanovna::VnaController::errorOccurred);
    controller.startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(reset_finished.count() > 0, 8000);
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    QVERIFY(reset_errors.count() >= 1);
    QCOMPARE(reset_updated.count(), 0);
    QCOMPARE(controller.calibrationSummary(), QStringLiteral("Uncalibrated"));
    QVERIFY2(tracesMatch(controller.liveS11(), uncorrected),
             "failed start copied the previous corrected worker trace after Reset");

    controller.setBeforeWorkerStartHookForTest({});
    controller.disconnectDevice();
    device->transport = nullptr;
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    QVERIFY(waitSweepFinished(controller));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("loaded.s1p"));
    QVERIFY2(controller.saveTouchstone(path, 1, &error), qPrintable(error));
    const auto loaded_s11 = controller.liveS11();

    device->s11_re_milli.store(500);
    QVERIFY(waitSweepFinished(controller));
    QVERIFY(tracesDiffer(controller.liveS11(), loaded_s11));
    QVERIFY2(controller.loadTouchstoneAsLive(path, &error), qPrintable(error));
    QCOMPARE(controller.liveS11().front().re, loaded_s11.front().re);

    controller.setBeforeWorkerStartHookForTest([device]() { device->closePort(); });
    QSignalSpy load_updated(&controller, &nanovna::VnaController::sweepUpdated);
    QSignalSpy load_finished(&controller, &nanovna::VnaController::sweepFinished);
    controller.startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(load_finished.count() > 0, 8000);
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    QCOMPARE(load_updated.count(), 0);
    QCOMPARE(controller.liveS11().front().re, loaded_s11.front().re);
    controller.disconnectDevice();
}

void TestVnaController::fastSingleSweepEmitsSweepUpdated()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);

    int missing_updates = 0;
    for (int i = 0; i < 10; ++i) {
        QSignalSpy updated(&controller, &nanovna::VnaController::sweepUpdated);
        QSignalSpy finished(&controller, &nanovna::VnaController::sweepFinished);
        controller.startSweep();
        if (finished.isEmpty()) {
            QVERIFY(finished.wait(8000));
        }
        if (updated.count() < 1) {
            ++missing_updates;
        }
        QVERIFY(controller.hasCompletedRawSweep());
    }
    QCOMPARE(missing_updates, 0);
    controller.disconnectDevice();
}

void TestVnaController::stopThenOpenFileWhileFinishQueuedKeepsLoadedMeasurement()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("loaded.s1p"));
    QString error;
    QVERIFY2(controller.saveTouchstone(path, 1, &error), qPrintable(error));
    const auto loaded_s11 = controller.liveS11();

    device->s11_re_milli.store(500);
    device->data_delay_ms.store(200);
    controller.startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(device->in_data_read.load(), 8000);
    QVERIFY(controller.isSweeping());
    controller.stopSweep();
    QVERIFY2(waitUntilIdleWithoutGuiEvents(controller, 8000),
             "worker did not go idle after Stop");
    QVERIFY2(controller.loadTouchstoneAsLive(path, &error), qPrintable(error));
    QCoreApplication::processEvents();
    QTest::qWait(150);
    QCoreApplication::processEvents();
    QCOMPARE(controller.liveS11().front().re, loaded_s11.front().re);
    QVERIFY(controller.hasCompletedRawSweep());
    QVERIFY2(controller.saveTouchstone(dir.filePath(QStringLiteral("after-stop-load.s1p")), 1, &error),
             qPrintable(error));
    nanovna::Touchstone saved(dir.filePath(QStringLiteral("after-stop-load.s1p")));
    saved.load();
    QCOMPARE(saved.s11().front().re, loaded_s11.front().re);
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
    QVERIFY2(error.contains(QStringLiteral("Stop the sweep")), qPrintable(error));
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

void TestVnaController::stopBetweenGenerationCheckAndStartDoesNotLoseCancel()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Continuous);

    const auto latch = std::make_shared<StartLatch>();
    installFirstCallStartLatch(controller, latch);
    QSignalSpy finished(&controller, &nanovna::VnaController::sweepFinished);

    controller.startSweep();
    if (!waitForLatch(latch)) {
        releaseLatch(latch);
        clearControllerTestHooks(controller);
        QFAIL("worker did not reach the start window");
    }

    // Worker has passed the generation check and has not yet entered
    // startSweep(), so it still looks idle to cancelPendingStart().
    controller.stopSweep();
    releaseLatch(latch);

    if (finished.isEmpty()) {
        QVERIFY(finished.wait(2000));
    }
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 2000);
    QTest::qWait(150);
    QVERIFY(!controller.isSweeping());
    clearControllerTestHooks(controller);
}

void TestVnaController::restartDuringStartWindowDoesNotReviveCancelledSweep()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Continuous);

    const auto latch = std::make_shared<StartLatch>();
    installFirstCallStartLatch(controller, latch);
    QSignalSpy finished(&controller, &nanovna::VnaController::sweepFinished);

    controller.startSweep();
    if (!waitForLatch(latch)) {
        releaseLatch(latch);
        clearControllerTestHooks(controller);
        QFAIL("worker did not reach the start window");
    }

    // Restart as Single while the Continuous start is still in the window.
    // If the cancelled Continuous start is revived, isSweeping() stays true.
    controller.setSweepMode(nanovna::SweepMode::Single);
    controller.startSweep();
    releaseLatch(latch);

    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 3000);
    QVERIFY(controller.hasCompletedRawSweep());
    QTest::qWait(200);
    QVERIFY(!controller.isSweeping());
    QCOMPARE(finished.count(), 1);
    clearControllerTestHooks(controller);
}

void TestVnaController::stopThenStartDuringStartWindowRunsOnlyTheNewSweep()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Continuous);

    const auto latch = std::make_shared<StartLatch>();
    installFirstCallStartLatch(controller, latch);

    controller.startSweep();
    if (!waitForLatch(latch)) {
        releaseLatch(latch);
        clearControllerTestHooks(controller);
        QFAIL("worker did not reach the start window");
    }

    controller.stopSweep();
    controller.setSweepMode(nanovna::SweepMode::Single);
    controller.startSweep();
    releaseLatch(latch);

    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 3000);
    QVERIFY(controller.hasCompletedRawSweep());
    QTest::qWait(200);
    QVERIFY(!controller.isSweeping());
    clearControllerTestHooks(controller);
}

void TestVnaController::lateStopDoesNotCancelTheNextSweep()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Continuous);

    QSignalSpy updated(&controller, &nanovna::VnaController::sweepUpdated);
    controller.startSweep();
    QVERIFY(updated.wait(3000));
    QVERIFY(controller.isSweeping());

    controller.setAfterCancelGenerationBumpHookForTest([&controller]() {
        QElapsedTimer timer;
        timer.start();
        while (controller.isSweeping() && timer.elapsed() < 5000) {
            QThread::msleep(1);
        }
    });
    controller.stopSweep();
    QVERIFY(!controller.isSweeping());
    controller.setAfterCancelGenerationBumpHookForTest({});

    QSignalSpy restarted(&controller, &nanovna::VnaController::sweepUpdated);
    controller.startSweep();
    QVERIFY(restarted.wait(3000));
    QTest::qWait(150);
    QVERIFY(controller.isSweeping());
    clearControllerTestHooks(controller);
}

void TestVnaController::restartRunningSweepDoesNotReportStaleCancelError()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    device->data_delay_ms.store(150);
    controller.setTransportFactory([device](const QString &port_name) {
        auto transport = std::make_unique<nanovna::MockTransport>(port_name);
        device->attach(*transport);
        return transport;
    });
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Continuous);

    QSignalSpy errors(&controller, &nanovna::VnaController::errorOccurred);
    controller.startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(device->in_data_read.load(), 3000);
    QVERIFY(controller.isSweeping());

    // Restart while the worker is blocked in a data read. After that read
    // returns, the next read sees the cancel and queues "sweep cancelled"
    // from the old start generation.
    controller.startSweep();
    device->data_delay_ms.store(0);

    QSignalSpy restarted(&controller, &nanovna::VnaController::sweepUpdated);
    QVERIFY(restarted.wait(5000));
    QVERIFY(controller.isSweeping());
    QTest::qWait(200);
    for (int i = 0; i < errors.count(); ++i) {
        const QString message = errors.at(i).at(0).toString();
        QVERIFY2(!message.contains(QStringLiteral("ERROR during sweep")), qPrintable(message));
        QVERIFY2(!message.contains(QStringLiteral("sweep cancelled")), qPrintable(message));
    }
    controller.stopSweep();
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    controller.disconnectDevice();
}

void TestVnaController::currentSweepErrorIsStillReported()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    device->empty_data.store(true);
    controller.setTransportFactory([device](const QString &port_name) {
        auto transport = std::make_unique<nanovna::MockTransport>(port_name);
        device->attach(*transport);
        return transport;
    });
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);

    QSignalSpy errors(&controller, &nanovna::VnaController::errorOccurred);
    QSignalSpy finished(&controller, &nanovna::VnaController::sweepFinished);
    controller.startSweep();
    QVERIFY(errors.wait(8000));
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 2000);
    QCOMPARE(finished.count(), 1);
    QCOMPARE(errors.count(), 1);
    const QString message = errors.at(0).at(0).toString();
    QVERIFY2(message.contains(QStringLiteral("ERROR during sweep")), qPrintable(message));
    QVERIFY(!controller.hasCompletedRawSweep());
    QString capture_error;
    QVERIFY(!controller.captureStandard(nanovna::CalibrationStandard::Short, &capture_error));
    QVERIFY(capture_error.contains(QStringLiteral("completed")));

    // Restart once with the same empty-data mock. The current generation must
    // still report exactly one error, and the failed sweep stays incomplete.
    errors.clear();
    finished.clear();
    controller.startSweep();
    QVERIFY(errors.wait(8000));
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 2000);
    QCOMPARE(finished.count(), 1);
    QCOMPARE(errors.count(), 1);
    const QString restart_message = errors.at(0).at(0).toString();
    QVERIFY2(restart_message.contains(QStringLiteral("ERROR during sweep")),
             qPrintable(restart_message));
    QVERIFY(!controller.hasCompletedRawSweep());
    controller.disconnectDevice();
}

void TestVnaController::stoppedPartialSweepIsNotAcceptedAsCalibrationStandard()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    device->data_delay_ms.store(120);
    controller.setTransportFactory([device](const QString &port_name) {
        auto transport = std::make_unique<nanovna::MockTransport>(port_name);
        device->attach(*transport);
        return transport;
    });
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 5000000, 5, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);

    QSignalSpy updated(&controller, &nanovna::VnaController::sweepUpdated);
    QSignalSpy finished(&controller, &nanovna::VnaController::sweepFinished);
    controller.startSweep();
    QVERIFY(updated.wait(8000));
    QVERIFY(controller.isSweeping());
    controller.stopSweep();
    if (finished.isEmpty()) {
        QVERIFY(finished.wait(5000));
    }
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);

    QCOMPARE(static_cast<int>(controller.rawS11().size()), 55);
    int unmeasured = 0;
    for (const nanovna::Datapoint &point : controller.rawS11()) {
        if (point.re == 0.0 && point.im == 0.0) {
            ++unmeasured;
        }
    }
    QVERIFY2(unmeasured > 0, "stopped sweep filled every point");
    QVERIFY(!controller.hasCompletedRawSweep());

    QString error;
    QVERIFY(!controller.captureStandard(nanovna::CalibrationStandard::Short, &error));
    QVERIFY2(error.contains(QStringLiteral("completed")), qPrintable(error));
    QCOMPARE(controller.workingCalibration().dataSize(QStringLiteral("short")), 0);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString partial_path = dir.filePath(QStringLiteral("partial.s1p"));
    QVERIFY(!controller.saveTouchstone(partial_path, 1, &error));
    QVERIFY2(error.contains(QStringLiteral("completed")), qPrintable(error));
    controller.setCurrentAsReference();
    QVERIFY(controller.referenceS11().empty());

    device->data_delay_ms.store(0);
    QVERIFY(waitSweepFinished(controller));
    QVERIFY(controller.hasCompletedRawSweep());
    QCOMPARE(static_cast<int>(controller.rawS11().size()), 55);
    error.clear();
    QVERIFY2(controller.captureStandard(nanovna::CalibrationStandard::Short, &error),
             qPrintable(error));
    QCOMPARE(controller.workingCalibration().dataSize(QStringLiteral("short")), 55);
    QCOMPARE(uniqueFrequencyCount(controller.rawS11()), 55);
    controller.disconnectDevice();
}

void TestVnaController::openingFileDuringSweepKeepsLoadedMeasurement()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 5000000, 5, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));
    QCOMPARE(static_cast<int>(controller.liveS11().size()), 55);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("loaded.s1p"));
    QString error;
    QVERIFY2(controller.saveTouchstone(path, 1, &error), qPrintable(error));
    const auto loaded_s11 = controller.liveS11();

    device->data_delay_ms.store(80);
    device->s11_re_milli.store(500);
    QSignalSpy updated(&controller, &nanovna::VnaController::sweepUpdated);
    controller.startSweep();
    QVERIFY(updated.wait(8000));
    QVERIFY(controller.isSweeping());
    QVERIFY2(controller.loadTouchstoneAsLive(path, &error), qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    QCoreApplication::processEvents();
    QTest::qWait(150);
    QCoreApplication::processEvents();
    QVERIFY(controller.hasCompletedRawSweep());
    QCOMPARE(static_cast<int>(controller.liveS11().size()), 55);
    QCOMPARE(controller.liveS11().front().re, loaded_s11.front().re);
    QVERIFY2(controller.saveTouchstone(dir.filePath(QStringLiteral("after-load.s1p")), 1, &error),
             qPrintable(error));
    controller.setCurrentAsReference();
    QCOMPARE(static_cast<int>(controller.referenceS11().size()), 55);
    QCOMPARE(controller.referenceS11().front().re, loaded_s11.front().re);
    controller.disconnectDevice();
}

void TestVnaController::saveOnSweepFinishedIsAccepted()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QVERIFY(waitConnected(controller));
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    bool saved = false;
    bool sweeping_in_handler = true;
    QString save_error;
    const QString path = dir.filePath(QStringLiteral("finish.s1p"));
    const QMetaObject::Connection connection = QObject::connect(
        &controller, &nanovna::VnaController::sweepFinished, &controller, [&]() {
            sweeping_in_handler = controller.isSweeping();
            saved = controller.saveTouchstone(path, 1, &save_error);
            controller.setCurrentAsReference();
        });
    QVERIFY(waitSweepFinished(controller));
    QObject::disconnect(connection);
    QVERIFY2(!sweeping_in_handler, "sweepFinished handler still saw a running sweep");
    QVERIFY2(saved, qPrintable(save_error));
    QCOMPARE(static_cast<int>(controller.referenceS11().size()), 11);
    QVERIFY(!controller.isSweeping());
    QVERIFY(controller.hasCompletedRawSweep());
    controller.disconnectDevice();
}

void TestVnaController::continuousMidPassStopKeepsLastFullPass()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    device->data_delay_ms.store(40);
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 5000000, 5, 11);
    controller.setSweepMode(nanovna::SweepMode::Continuous);
    controller.startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(controller.hasCompletedRawSweep(), 15000);
    QCOMPARE(static_cast<int>(controller.completedS11().size()), 55);
    QVERIFY(std::abs(controller.completedS11().front().re - 0.10) < 1e-9);

    device->s11_re_milli.store(500);
    const int reads_after_first_pass = device->data_reads.load();
    QTRY_VERIFY_WITH_TIMEOUT(device->data_reads.load() >= reads_after_first_pass + 2, 8000);
    controller.stopSweep();
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    QVERIFY(controller.hasCompletedRawSweep());
    QCOMPARE(static_cast<int>(controller.rawS11().size()), 55);
    QCOMPARE(uniqueFrequencyCount(controller.rawS11()), 55);
    for (const nanovna::Datapoint &point : controller.completedS11()) {
        QVERIFY2(std::abs(point.re - 0.10) < 1e-9, "stopped Continuous sweep mixed two passes");
    }
    QString error;
    QVERIFY2(controller.captureStandard(nanovna::CalibrationStandard::Open, &error),
             qPrintable(error));
    QCOMPARE(controller.workingCalibration().dataSize(QStringLiteral("open")), 55);
    controller.disconnectDevice();
}

void TestVnaController::resetSweepFailureKeepsCompletedSweep()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    device->fail_sweep_command.store(true);
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 5000000, 5, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);

    QSignalSpy errors(&controller, &nanovna::VnaController::errorOccurred);
    QSignalSpy finished(&controller, &nanovna::VnaController::sweepFinished);
    controller.startSweep();
    QVERIFY(finished.wait(20000));
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    QVERIFY(controller.hasCompletedRawSweep());
    QCOMPARE(static_cast<int>(controller.rawS11().size()), 55);
    QCOMPARE(uniqueFrequencyCount(controller.rawS11()), 55);
    QVERIFY(errors.count() >= 1);
    bool saw_reset_error = false;
    for (int i = 0; i < errors.count(); ++i) {
        if (errors.at(i).at(0).toString().contains(QStringLiteral("reset"))) {
            saw_reset_error = true;
        }
    }
    QVERIFY(saw_reset_error);
    QString error;
    QVERIFY2(controller.captureStandard(nanovna::CalibrationStandard::Load, &error),
             qPrintable(error));
    QCOMPARE(controller.workingCalibration().dataSize(QStringLiteral("load")), 55);
    controller.disconnectDevice();
}

void TestVnaController::continuousSaveUsesLastFullPassWhileRunning()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    device->data_delay_ms.store(30);
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 5000000, 5, 11);
    controller.setSweepMode(nanovna::SweepMode::Continuous);
    controller.startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(controller.hasCompletedRawSweep() && controller.isSweeping(), 15000);

    device->s11_re_milli.store(500);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("continuous.s1p"));
    QString error;
    QVERIFY2(controller.saveTouchstone(path, 1, &error), qPrintable(error));
    controller.setCurrentAsReference();
    QCOMPARE(static_cast<int>(controller.referenceS11().size()), 55);
    for (const nanovna::Datapoint &point : controller.referenceS11()) {
        QVERIFY(std::abs(point.re - 0.10) < 1e-9);
    }
    QVERIFY(!controller.captureStandard(nanovna::CalibrationStandard::Short, &error));
    QVERIFY2(error.contains(QStringLiteral("Stop the sweep")), qPrintable(error));
    QCOMPARE(controller.workingCalibration().dataSize(QStringLiteral("short")), 0);
    QVERIFY(controller.isSweeping());
    controller.stopSweep();
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    QVERIFY(controller.hasCompletedRawSweep());
    error.clear();
    QVERIFY2(controller.captureStandard(nanovna::CalibrationStandard::Short, &error),
             qPrintable(error));
    QCOMPARE(controller.workingCalibration().dataSize(QStringLiteral("short")), 55);
    controller.disconnectDevice();
}

void TestVnaController::startStartStopDoesNotMarkZerosComplete()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 5000000, 5, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);

    const auto latch = std::make_shared<StartLatch>();
    installFirstCallStartLatch(controller, latch);
    controller.startSweep();
    if (!waitForLatch(latch)) {
        releaseLatch(latch);
        clearControllerTestHooks(controller);
        QFAIL("worker did not reach the start window");
    }
    releaseLatch(latch);

    // Let the first sweep finish on the worker without delivering the GUI
    // finish. Restart then Stop so that finish is stale.
    QElapsedTimer timer;
    timer.start();
    while (device->data_reads.load() < 5 && timer.elapsed() < 8000) {
        QThread::msleep(5);
    }
    QCOMPARE(device->data_reads.load(), 5);
    timer.restart();
    while (device->in_data_read.load() && timer.elapsed() < 2000) {
        QThread::msleep(5);
    }
    QThread::msleep(40);

    device->data_delay_ms.store(80);
    controller.startSweep();
    controller.stopSweep();
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 8000);
    QTest::qWait(150);
    QCoreApplication::processEvents();
    QVERIFY(!controller.hasCompletedRawSweep());
    QString error;
    QTemporaryDir unused_dir;
    QVERIFY(unused_dir.isValid());
    QVERIFY(!controller.saveTouchstone(unused_dir.filePath(QStringLiteral("unused-partial.s1p")), 1,
                                       &error));
    QVERIFY2(error.contains(QStringLiteral("completed")), qPrintable(error));
    clearControllerTestHooks(controller);
}

void TestVnaController::applyCalibrationCorrectsStoppedPartialTrace()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 5000000, 5, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));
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

    device->data_delay_ms.store(120);
    QSignalSpy finished(&controller, &nanovna::VnaController::sweepFinished);
    const int reads_before = device->data_reads.load();
    controller.startSweep();
    // Wait for this sweep's own data read. A leftover flush from the previous
    // completed sweep can emit sweepUpdated before the new worker start runs.
    QTRY_VERIFY_WITH_TIMEOUT(device->data_reads.load() > reads_before, 8000);
    QVERIFY(controller.isSweeping());
    controller.stopSweep();
    QTRY_VERIFY_WITH_TIMEOUT(finished.count() >= 1, 8000);
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    QVERIFY(!controller.hasCompletedRawSweep());
    const auto raw = controller.rawS11();
    QVERIFY(!raw.empty());
    int unmeasured = 0;
    int first_unmeasured = -1;
    for (int i = 0; i < static_cast<int>(raw.size()); ++i) {
        if (raw[static_cast<std::size_t>(i)].re == 0.0
            && raw[static_cast<std::size_t>(i)].im == 0.0) {
            ++unmeasured;
            if (first_unmeasured < 0) {
                first_unmeasured = i;
            }
        }
    }
    QVERIFY2(unmeasured > 0, "stopped sweep filled every point");
    QVERIFY(raw.front().re != 0.0 || raw.front().im != 0.0);
    QString error;
    QVERIFY2(controller.applyCalibration(&error), qPrintable(error));
    QVERIFY(controller.calibrationSummary().contains(QStringLiteral("1-port")));
    QVERIFY(std::abs(controller.liveS11().front().re - raw.front().re) > 1e-6
            || std::abs(controller.liveS11().front().im - raw.front().im) > 1e-6);
    QVERIFY(first_unmeasured >= 0);
    QCOMPARE(controller.liveS11()[static_cast<std::size_t>(first_unmeasured)].re, 0.0);
    QCOMPARE(controller.liveS11()[static_cast<std::size_t>(first_unmeasured)].im, 0.0);
    controller.disconnectDevice();
}

void TestVnaController::averagedOpenCaptureStoresExactFrequencyCount()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 5000000, 5, 11);
    controller.setSweepMode(nanovna::SweepMode::Average, 3);
    QVERIFY(waitSweepFinished(controller));
    QVERIFY(controller.hasCompletedRawSweep());
    QCOMPARE(static_cast<int>(controller.rawS11().size()), 55);
    QCOMPARE(uniqueFrequencyCount(controller.rawS11()), 55);
    QString error;
    QVERIFY2(controller.captureStandard(nanovna::CalibrationStandard::Open, &error),
             qPrintable(error));
    QCOMPARE(controller.workingCalibration().dataSize(QStringLiteral("open")), 55);
    controller.disconnectDevice();
}

void TestVnaController::freezeOpenFileResumeKeepsLoadedMeasurement()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 5000000, 5, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("loaded.s1p"));
    QString error;
    QVERIFY2(controller.saveTouchstone(path, 1, &error), qPrintable(error));
    const auto loaded_s11 = controller.liveS11();

    device->data_delay_ms.store(40);
    device->s11_re_milli.store(500);
    controller.setSweepMode(nanovna::SweepMode::Continuous);
    QSignalSpy updated(&controller, &nanovna::VnaController::sweepUpdated);
    controller.startSweep();
    QVERIFY(updated.wait(8000));
    controller.setFrozen(true);
    const int reads_after_freeze = device->data_reads.load();
    QTRY_VERIFY_WITH_TIMEOUT(device->data_reads.load() > reads_after_freeze, 8000);
    QVERIFY2(controller.loadTouchstoneAsLive(path, &error), qPrintable(error));
    controller.setFrozen(false);
    QCoreApplication::processEvents();
    QTest::qWait(150);
    QCoreApplication::processEvents();
    QCOMPARE(controller.liveS11().front().re, loaded_s11.front().re);
    QVERIFY2(controller.saveTouchstone(dir.filePath(QStringLiteral("after-resume.s1p")), 1, &error),
             qPrintable(error));
    nanovna::Touchstone saved(dir.filePath(QStringLiteral("after-resume.s1p")));
    saved.load();
    QCOMPARE(saved.s11().front().re, loaded_s11.front().re);
    controller.disconnectDevice();
}

void TestVnaController::freezeStopApplyResumeKeepsCorrectedTrace()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));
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

    controller.setSweepMode(nanovna::SweepMode::Continuous);
    device->data_delay_ms.store(30);
    QSignalSpy updated(&controller, &nanovna::VnaController::sweepUpdated);
    controller.startSweep();
    QVERIFY(updated.wait(8000));
    QTRY_VERIFY_WITH_TIMEOUT(!controller.rawS11().empty()
                                 && (controller.rawS11().front().re != 0.0
                                     || controller.rawS11().front().im != 0.0),
                             8000);
    controller.setFrozen(true);
    const int reads_after_freeze = device->data_reads.load();
    QTRY_VERIFY_WITH_TIMEOUT(device->data_reads.load() > reads_after_freeze, 8000);
    controller.stopSweep();
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    QCoreApplication::processEvents();
    const auto raw = controller.rawS11();
    QVERIFY(!raw.empty());
    QVERIFY(raw.front().re != 0.0 || raw.front().im != 0.0);
    QString error;
    QVERIFY2(controller.applyCalibration(&error), qPrintable(error));
    const auto corrected = controller.liveS11();
    QVERIFY(std::abs(corrected.front().re - raw.front().re) > 1e-6
            || std::abs(corrected.front().im - raw.front().im) > 1e-6);
    controller.setFrozen(false);
    QCoreApplication::processEvents();
    QTest::qWait(150);
    QCoreApplication::processEvents();
    QVERIFY(controller.calibrationSummary().contains(QStringLiteral("1-port")));
    QCOMPARE(controller.liveS11().front().re, corrected.front().re);
    QCOMPARE(controller.liveS11().front().im, corrected.front().im);
    controller.disconnectDevice();
}

void TestVnaController::lateFinishDoesNotOverwriteLoadedFile()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("loaded.s1p"));
    QString error;
    QVERIFY2(controller.saveTouchstone(path, 1, &error), qPrintable(error));
    const auto loaded_s11 = controller.liveS11();

    device->s11_re_milli.store(500);
    controller.startSweep();
    QElapsedTimer timer;
    timer.start();
    while (device->data_reads.load() < 1 && timer.elapsed() < 8000) {
        QThread::msleep(5);
    }
    QVERIFY(device->data_reads.load() >= 1);
    // Let the worker finish without delivering the queued GUI finish.
    timer.restart();
    while (controller.isSweeping() && timer.elapsed() < 8000) {
        QThread::msleep(5);
        if (!controller.isSweeping()) {
            break;
        }
        // isSweeping() stays true until the finish is handled, so also stop
        // waiting once the mock has gone idle after the data read.
        if (!device->in_data_read.load() && device->data_reads.load() >= 1
            && timer.elapsed() > 50) {
            break;
        }
    }
    QVERIFY2(controller.loadTouchstoneAsLive(path, &error), qPrintable(error));
    QCoreApplication::processEvents();
    QTest::qWait(150);
    QCoreApplication::processEvents();
    QCOMPARE(controller.liveS11().front().re, loaded_s11.front().re);
    QVERIFY(controller.hasCompletedRawSweep());
    controller.disconnectDevice();
}

void TestVnaController::fileOpenDuringSweepStartKeepsLoadedMeasurement()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V1Device>();
    installV1MockFactory(controller, device);
    controller.connectToPort(QStringLiteral("mock-h4"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("loaded.s1p"));
    QString error;
    QVERIFY2(controller.saveTouchstone(path, 1, &error), qPrintable(error));
    const auto loaded_s11 = controller.liveS11();

    device->s11_re_milli.store(500);
    device->data_delay_ms.store(80);
    controller.startSweep();
    QVERIFY2(controller.loadTouchstoneAsLive(path, &error), qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    QCoreApplication::processEvents();
    QTest::qWait(150);
    QCoreApplication::processEvents();
    QCOMPARE(controller.liveS11().front().re, loaded_s11.front().re);
    QVERIFY(controller.hasCompletedRawSweep());
    controller.disconnectDevice();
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

namespace {

void installV2MockFactory(nanovna::VnaController &controller,
                          const std::shared_ptr<mock::V2Device> &device)
{
    controller.setTransportFactory([device](const QString &port_name) {
        auto transport = std::make_unique<nanovna::MockTransport>(port_name);
        device->attach(*transport);
        return transport;
    });
}

}  // namespace

void TestVnaController::vna6000OverrideSweepsToSixGigahertz()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V2Device>();
    device->hw_rev = 5;
    installV2MockFactory(controller, device);

    controller.connectToPort(QStringLiteral("mock-vna6000"), nanovna::VnaDriverOverride::Auto);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    QCOMPARE(controller.deviceInfo().name, QStringLiteral("NanoVNA-V2"));
    QCOMPARE(controller.deviceInfo().max_freq_hz, std::int64_t{4400000000});
    controller.disconnectDevice();

    controller.connectToPort(QStringLiteral("mock-vna6000"), nanovna::VnaDriverOverride::VNA6000);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    QCOMPARE(controller.driverOverride(), nanovna::VnaDriverOverride::VNA6000);
    QCOMPARE(controller.deviceInfo().name, QStringLiteral("VNA6000"));
    QCOMPARE(controller.deviceInfo().min_freq_hz, std::int64_t{50000});
    QCOMPARE(controller.deviceInfo().max_freq_hz, std::int64_t{6000000000});

    controller.setDevicePoints(11);
    controller.setSweepRange(50000, 6000000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    QVERIFY(waitSweepFinished(controller));
    QCOMPARE(static_cast<int>(controller.liveS11().size()), 11);
    QCOMPARE(controller.liveS11().front().freq_hz, std::int64_t{50000});
    QCOMPARE(controller.liveS11().back().freq_hz, std::int64_t{6000000000});
    QVERIFY(controller.liveS11().back().freq_hz > 4400000000);
    controller.disconnectDevice();
}

void TestVnaController::reconnectPreservesVna6000Override()
{
    nanovna::VnaController controller;
    auto device = std::make_shared<mock::V2Device>();
    device->hw_rev = 5;
    installV2MockFactory(controller, device);

    controller.connectToPort(QStringLiteral("mock-vna6000"), nanovna::VnaDriverOverride::VNA6000);
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    QCOMPARE(controller.deviceInfo().max_freq_hz, std::int64_t{6000000000});
    controller.disconnectDevice();
    QVERIFY(!controller.isConnected());
    QCOMPARE(controller.driverOverride(), nanovna::VnaDriverOverride::VNA6000);

    controller.connectToPort(controller.lastSerialPort(), controller.driverOverride());
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    QCOMPARE(controller.deviceInfo().name, QStringLiteral("VNA6000"));
    QCOMPARE(controller.deviceInfo().max_freq_hz, std::int64_t{6000000000});
    controller.disconnectDevice();
}

QTEST_MAIN(TestVnaController)
#include "test_vna_controller.moc"
