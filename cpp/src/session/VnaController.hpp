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

#include "core/Calibration.hpp"
#include "core/RFTools.hpp"
#include "hardware/DeviceDiscovery.h"
#include "hardware/SweepSettings.h"
#include "hardware/Transport.h"
#include "hardware/VnaFactory.h"
#include "ui/charts/MarkerModel.hpp"

#include <QMetaType>
#include <QObject>
#include <QString>
#include <QStringList>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

class QThread;

namespace nanovna {

class HardwareWorker;
class SweepWorker;

enum class CalibrationStandard {
    Short,
    Open,
    Load,
    Isolation,
    Through,
    ThruReflection,
};

struct DeviceInfo {
    QString name;
    QString version;
    QString port;
    QStringList features;
    std::int64_t min_freq_hz = 50000;
    std::int64_t max_freq_hz = 900000000;
    int datapoints = 101;
    int bandwidth_hz = 0;
    // Allocated by VnaController::setDeviceBandwidth and echoed by the worker
    // when that request finishes, including a no-op or a rejected set.
    // SerialControlWidget accepts a bandwidth reply whose id is at least the
    // id returned for the user's latest commit.
    int bandwidth_request_id = 0;
    std::vector<int> valid_datapoints;
    bool replay = false;
};

class VnaController : public QObject
{
    Q_OBJECT

public:
    explicit VnaController(QObject *parent = nullptr);
    ~VnaController() override;

    void rescanPorts();
    [[nodiscard]] const std::vector<DiscoveredInterface> &ports() const noexcept { return ports_; }

    void connectReplay(const QString &touchstone_path = {});
    void connectSerial(const QString &port_name,
                       VnaDriverOverride driver_override = VnaDriverOverride::Auto);
    void connectToPort(const QString &port_name,
                       VnaDriverOverride driver_override = VnaDriverOverride::Auto);
    void disconnectDevice();
    [[nodiscard]] bool isConnected() const noexcept { return connected_; }
    [[nodiscard]] bool isConnecting() const noexcept { return connecting_; }
    [[nodiscard]] const DeviceInfo &deviceInfo() const noexcept { return device_; }
    [[nodiscard]] VnaDriverOverride driverOverride() const noexcept { return driver_override_; }
    [[nodiscard]] QString lastSerialPort() const { return last_serial_port_; }

    using TransportFactory = std::function<std::unique_ptr<ITransport>(const QString &port_name)>;
    void setTransportFactory(TransportFactory factory);

    void setSweepRange(std::int64_t start_hz, std::int64_t stop_hz, int segments, int points);
    void setSweepMode(SweepMode mode, int averages = 3, int truncates = 0);
    void setAverageCombineMode(AverageCombineMode mode);
    void setDevicePoints(int points);
    int setDeviceBandwidth(int bandwidth_hz);
    void applyPendingDeviceSettings();
    [[nodiscard]] SweepSettings sweepSettings() const { return sweep_; }

    void startSweep();
    void stopSweep();
    void setFrozen(bool frozen);
    void setPaused(bool paused);
    void toggleFreeze();
    void togglePause();
    [[nodiscard]] bool isSweeping() const;
    [[nodiscard]] bool isFrozen() const;
    [[nodiscard]] bool isPaused() const;
    [[nodiscard]] bool hasCompletedRawSweep() const noexcept { return has_completed_raw_sweep_; }
    [[nodiscard]] double progress() const noexcept { return progress_; }

    [[nodiscard]] const std::vector<Datapoint> &liveS11() const noexcept { return live_s11_; }
    [[nodiscard]] const std::vector<Datapoint> &liveS21() const noexcept { return live_s21_; }
    [[nodiscard]] const std::vector<Datapoint> &rawS11() const noexcept { return raw_s11_; }
    [[nodiscard]] const std::vector<Datapoint> &rawS21() const noexcept { return raw_s21_; }
    // Last complete measurement used for save, export, and reference.
    // While Continuous is running this is the last full-pass snapshot.
    // Calibration capture requires the sweep to be stopped.
    [[nodiscard]] const std::vector<Datapoint> &completedS11() const noexcept { return completed_s11_; }
    [[nodiscard]] const std::vector<Datapoint> &completedS21() const noexcept { return completed_s21_; }
    [[nodiscard]] const std::vector<Datapoint> &referenceS11() const noexcept { return reference_s11_; }
    [[nodiscard]] const std::vector<Datapoint> &referenceS21() const noexcept { return reference_s21_; }

    void setLiveSweep(std::vector<Datapoint> s11, std::vector<Datapoint> s21);
    void setCurrentAsReference();
    void clearReference();
    bool loadTouchstoneAsLive(const QString &path, QString *error);
    bool loadTouchstoneAsReference(const QString &path, QString *error);
    bool saveTouchstone(const QString &path, int ports, QString *error);
    bool loadReplayTouchstone(const QString &path, QString *error);

    bool captureStandard(CalibrationStandard standard, QString *error);
    bool loadStandardTouchstone(CalibrationStandard standard, const QString &path, QString *error);
    Calibration &workingCalibration() noexcept { return working_cal_; }
    [[nodiscard]] const Calibration &workingCalibration() const noexcept { return working_cal_; }
    bool applyCalibration(QString *error);
    bool resetCalibration(QString *error = nullptr);
    bool saveCalibration(const QString &path, QString *error);
    bool loadCalibration(const QString &path, QString *error);
    [[nodiscard]] std::shared_ptr<Calibration> activeCalibration() const { return active_cal_; }
    [[nodiscard]] QString calibrationSummary() const;

    MarkerModel &markers() noexcept { return markers_; }
    [[nodiscard]] const MarkerModel &markers() const noexcept { return markers_; }

    void shutdown();

    // Test-only hooks. Set or clear the start hook only while the controller
    // is idle (no pending start and the worker is not sweeping). The cancel
    // hook may be installed while a sweep is running so a test can delay
    // requestStop() until the worker has gone idle. The start hook runs on
    // the worker thread after the generation checks and beginStart(),
    // immediately before HardwareWorker::startSweep(). The cancel hook runs
    // on the GUI thread after the live generation is bumped and before
    // requestStop() if the worker was busy when the generation was bumped.
    // The Apply hook runs on the GUI thread at the start of applyCalibration(),
    // before the sweep-state check. It is a no-op unless a test sets it.
    void setBeforeWorkerStartHookForTest(std::function<void()> hook);
    void setAfterCancelGenerationBumpHookForTest(std::function<void()> hook);
    void setBeforeApplyCalibrationHookForTest(std::function<void()> hook);

signals:
    void portsChanged();
    void connectingChanged(bool connecting);
    void connectionChanged(bool connected);
    void deviceInfoChanged();
    void sweepStarted();
    // Emitted whenever live sweep data is copied from the worker, including
    // the final snapshot delivered with sweepFinished. A very fast sweep may
    // produce only that final update. liveDataChanged is emitted with it.
    void sweepUpdated();
    // Emitted when a sweep ends, including a cancel or error. Restarting a
    // running sweep drains the previous start first, so this signal can fire
    // from inside startSweep() for the sweep that was just cancelled. Handlers
    // that act on a completed measurement should check hasCompletedRawSweep()
    // and isSweeping() rather than assuming the just-started sweep finished.
    // Two cases emit no sweepFinished for the interrupted start: Stop then
    // Start before the old finish is handled (the stale finish is dropped),
    // and a start cancelled before the worker picks it up.
    void sweepFinished();
    void progressChanged(double percent);
    void freezeChanged(bool frozen);
    void pauseChanged(bool paused);
    void calibrationChanged();
    void referenceChanged();
    void liveDataChanged();
    void markersChanged();
    void errorOccurred(const QString &message);
    void statusMessage(const QString &message);

private:
    void ensureThread();
    void copySweepData(bool completed);
    void adoptCompletedPassIfAvailable();
    void scheduleSweepFlush(bool completed);
    void flushSweepUpdates();
    void pushSweepSettings();
    void applyCalibrationToStoredSweep();
    void cancelPendingStart();
    void waitForWorkerIdle();
    void stopSweepAndDrain();
    void storeCompletedMeasurement(const std::vector<Datapoint> &s11,
                                   const std::vector<Datapoint> &s21,
                                   const std::vector<Datapoint> &raw11,
                                   const std::vector<Datapoint> &raw21);
    void clearCompletedMeasurement();
    [[nodiscard]] bool acceptSweepGeneration(int start_generation) const;
    [[nodiscard]] SweepWorker *sweepWorker() const;
    [[nodiscard]] static QString standardName(CalibrationStandard standard);
    [[nodiscard]] static bool standardUsesS21(CalibrationStandard standard);
    // Shared refusal text for Reset, Apply, Load, and Capture. After Stop,
    // pending_start_ is already false while the worker may still be winding
    // down, so asking the user to stop again is misleading.
    [[nodiscard]] QString stoppedSweepRefusalMessage() const;

    QThread *thread_ = nullptr;
    HardwareWorker *worker_ = nullptr;
    SweepSettings sweep_{};
    DeviceInfo device_{};
    VnaDriverOverride driver_override_ = VnaDriverOverride::Auto;
    QString last_serial_port_;
    TransportFactory transport_factory_;
    std::vector<DiscoveredInterface> ports_;
    std::vector<Datapoint> live_s11_;
    std::vector<Datapoint> live_s21_;
    std::vector<Datapoint> raw_s11_;
    std::vector<Datapoint> raw_s21_;
    std::vector<Datapoint> completed_s11_;
    std::vector<Datapoint> completed_s21_;
    std::vector<Datapoint> completed_raw_s11_;
    std::vector<Datapoint> completed_raw_s21_;
    std::vector<Datapoint> reference_s11_;
    std::vector<Datapoint> reference_s21_;
    Calibration working_cal_;
    std::shared_ptr<Calibration> active_cal_;
    MarkerModel markers_;
    std::atomic<int> start_generation_{0};
    int pending_start_generation_ = 0;
    mutable std::mutex test_hook_mutex_;
    std::function<void()> before_worker_start_hook_;
    std::function<void()> after_cancel_generation_bump_hook_;
    std::function<void()> before_apply_calibration_hook_;
    double progress_ = 0.0;
    int pending_points_ = 0;
    int pending_bandwidth_hz_ = 0;
    int pending_bandwidth_id_ = 0;
    int bandwidth_request_seq_ = 0;
    bool connected_ = false;
    bool connecting_ = false;
    bool frozen_ = false;
    bool paused_ = false;
    bool shutdown_ = false;
    bool pending_start_ = false;
    bool has_completed_raw_sweep_ = false;
    bool sweep_flush_scheduled_ = false;
    bool pending_completed_flush_ = false;
    bool accept_worker_data_ = false;
};

}  // namespace nanovna

Q_DECLARE_METATYPE(nanovna::DeviceInfo)
Q_DECLARE_METATYPE(nanovna::SweepSettings)
