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

#include "core/Formatting.hpp"
#include "core/Touchstone.hpp"
#include "hardware/DeviceDiscovery.h"
#include "session/HardwareWorker.hpp"

#include <QCoreApplication>
#include <QEvent>
#include <QMetaObject>
#include <QThread>

#include <algorithm>
#include <stdexcept>

namespace nanovna {

VnaController::VnaController(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<DeviceInfo>("nanovna::DeviceInfo");
    qRegisterMetaType<SweepSettings>("nanovna::SweepSettings");
    sweep_.setMode(SweepMode::Single);
    working_cal_.cal_element.short_state = QStringLiteral("IDEAL");
    working_cal_.cal_element.open_state = QStringLiteral("IDEAL");
    working_cal_.cal_element.load_state = QStringLiteral("IDEAL");
    markers_.addMarker(10000000, {}, QStringLiteral("M1"));
    markers_.addMarker(20000000, {}, QStringLiteral("M2"));
    ensureThread();
    rescanPorts();
}

VnaController::~VnaController()
{
    shutdown();
}

void VnaController::ensureThread()
{
    if (thread_ != nullptr) {
        return;
    }
    thread_ = new QThread(this);
    worker_ = new HardwareWorker();
    worker_->moveToThread(thread_);
    SweepWorker *sweep = worker_->sweepWorker();
    sweep->moveToThread(thread_);
    sweep->bindLiveStartGeneration(&start_generation_);

    connect(worker_, &HardwareWorker::connected, this, [this](const DeviceInfo &info) {
        device_ = info;
        connected_ = true;
        connecting_ = false;
        emit connectingChanged(false);
        emit connectionChanged(true);
        emit deviceInfoChanged();
        emit statusMessage(QStringLiteral("Connected to %1").arg(info.name));
    });
    connect(worker_, &HardwareWorker::disconnected, this, [this]() {
        connected_ = false;
        connecting_ = false;
        device_ = DeviceInfo{};
        emit connectingChanged(false);
        emit connectionChanged(false);
        emit deviceInfoChanged();
        emit statusMessage(QStringLiteral("Disconnected"));
    });
    connect(worker_, &HardwareWorker::connectFailed, this, [this](const QString &message) {
        connected_ = false;
        connecting_ = false;
        emit connectingChanged(false);
        emit connectionChanged(false);
        emit errorOccurred(message);
    });
    connect(worker_, &HardwareWorker::deviceSettingsChanged, this, [this](const DeviceInfo &info) {
        device_ = info;
        emit deviceInfoChanged();
    });
    connect(worker_, &HardwareWorker::errorOccurred, this, &VnaController::errorOccurred);
    connect(sweep, &SweepWorker::sweepUpdated, this, [this]() { scheduleSweepFlush(false); });
    connect(sweep, &SweepWorker::sweepFinished, this, [this](int start_generation, bool completed) {
        // Ignore a finish from an older start. After Stop, pending_start_ is
        // already false, so the generation check cannot depend on that flag.
        if (!acceptSweepGeneration(start_generation)) {
            return;
        }
        pending_start_ = false;
        if (!accept_worker_data_) {
            emit sweepFinished();
            return;
        }
        if (completed) {
            progress_ = 100.0;
        }
        // A start that fails before measuring never calls initData(), so the
        // worker still holds the previous sweep. Copying that snapshot would
        // put old corrected data back on the chart after Reset, or replace a
        // loaded file. Skip the copy unless this start actually initialized.
        if (SweepWorker *worker_sweep = sweepWorker();
            worker_sweep != nullptr
            && worker_sweep->dataGeneration() != pending_start_generation_) {
            accept_worker_data_ = false;
            emit sweepFinished();
            return;
        }
        // Live charts still receive the latest snapshot. Only a sweep that
        // finished without cancel or error is stored as a completed raw sweep.
        copySweepData(completed);
        accept_worker_data_ = false;
        // A fast sweep can finish before the queued flush runs. Emit
        // sweepUpdated here so every accepted finish still reports the copy.
        emit sweepUpdated();
        emit liveDataChanged();
        emit sweepFinished();
    });
    connect(sweep, &SweepWorker::progressChanged, this, [this](double percent) {
        progress_ = percent;
        emit progressChanged(percent);
    });
    connect(sweep, &SweepWorker::errorOccurred, this,
            [this](const QString &message, int start_generation) {
                // A cancelled sweep can report "sweep cancelled" after a newer
                // start is already running. Ignore errors from stale
                // generations so a restart does not flash a false status-bar
                // error. Real errors from the current generation still surface.
                if (start_generation != 0
                    && start_generation != start_generation_.load()) {
                    return;
                }
                emit errorOccurred(message);
            });
    thread_->start();
    if (transport_factory_) {
        TransportFactory copy = transport_factory_;
        QMetaObject::invokeMethod(
            worker_, [worker = worker_, copy]() { worker->setTransportFactory(copy); },
            Qt::BlockingQueuedConnection);
    }
}

SweepWorker *VnaController::sweepWorker() const
{
    return worker_ != nullptr ? worker_->sweepWorker() : nullptr;
}

bool VnaController::acceptSweepGeneration(int start_generation) const
{
    return start_generation == 0 || start_generation == pending_start_generation_;
}

void VnaController::storeCompletedMeasurement(const std::vector<Datapoint> &s11,
                                              const std::vector<Datapoint> &s21,
                                              const std::vector<Datapoint> &raw11,
                                              const std::vector<Datapoint> &raw21)
{
    completed_s11_ = s11;
    completed_s21_ = s21;
    completed_raw_s11_ = raw11;
    completed_raw_s21_ = raw21;
    has_completed_raw_sweep_ = !completed_raw_s11_.empty();
}

void VnaController::clearCompletedMeasurement()
{
    has_completed_raw_sweep_ = false;
    completed_s11_.clear();
    completed_s21_.clear();
    completed_raw_s11_.clear();
    completed_raw_s21_.clear();
}

void VnaController::copySweepData(bool completed)
{
    SweepWorker *sweep = sweepWorker();
    if (sweep == nullptr) {
        return;
    }
    const SweepWorker::Snapshot snap = sweep->snapshot();
    live_s11_ = snap.data11;
    live_s21_ = snap.data21;
    raw_s11_ = snap.raw11;
    raw_s21_ = snap.raw21;
    if (completed && !raw_s11_.empty()) {
        storeCompletedMeasurement(live_s11_, live_s21_, raw_s11_, raw_s21_);
    } else if (!completed) {
        clearCompletedMeasurement();
    }
}

void VnaController::adoptCompletedPassIfAvailable()
{
    SweepWorker *sweep = sweepWorker();
    if (sweep == nullptr || !sweep->hasCompletedPass()) {
        return;
    }
    const SweepWorker::Snapshot snap = sweep->completedPassSnapshot();
    if (snap.raw11.empty()) {
        return;
    }
    storeCompletedMeasurement(snap.data11, snap.data21, snap.raw11, snap.raw21);
}

void VnaController::scheduleSweepFlush(bool completed)
{
    pending_completed_flush_ = pending_completed_flush_ || completed;
    if (sweep_flush_scheduled_) {
        return;
    }
    sweep_flush_scheduled_ = true;
    QMetaObject::invokeMethod(this, [this]() { flushSweepUpdates(); }, Qt::QueuedConnection);
}

void VnaController::flushSweepUpdates()
{
    sweep_flush_scheduled_ = false;
    const bool completed = pending_completed_flush_;
    pending_completed_flush_ = false;
    if (!accept_worker_data_) {
        return;
    }
    if (SweepWorker *sweep = sweepWorker()) {
        const int worker_generation = sweep->startGeneration();
        if (worker_generation != 0 && worker_generation != pending_start_generation_) {
            return;
        }
        if (sweep->dataGeneration() != pending_start_generation_) {
            return;
        }
    }
    copySweepData(completed);
    if (!completed) {
        // Continuous mode can keep sweeping after a full pass. Keep the last
        // complete pass available for save, export, and reference while the
        // live chart shows the in-progress pass.
        adoptCompletedPassIfAvailable();
    }
    emit sweepUpdated();
    emit liveDataChanged();
}

void VnaController::cancelPendingStart()
{
    start_generation_.fetch_add(1);
    pending_start_ = false;
    std::function<void()> after_bump_hook;
    {
        std::lock_guard<std::mutex> lock(test_hook_mutex_);
        after_bump_hook = after_cancel_generation_bump_hook_;
    }
    SweepWorker *sweep = sweepWorker();
    const bool worker_busy =
        sweep != nullptr
        && (sweep->isRunning() || sweep->state() == SweepWorker::State::PendingStart);
    if (after_bump_hook) {
        after_bump_hook();
    }
    if (sweep != nullptr) {
        // Always requestStop when the worker looked busy, even if it went idle
        // after the generation bump. This may leave stop_ set if the worker
        // has just gone idle; beginStart() clears it.
        if (worker_busy) {
            sweep->requestStop();
        }
        sweep->setPaused(false);
    }
}

void VnaController::waitForWorkerIdle()
{
    if (SweepWorker *sweep = sweepWorker()) {
        sweep->waitUntilIdle(5000);
    }
}

void VnaController::stopSweepAndDrain()
{
    if (isSweeping()) {
        stopSweep();
    }
    waitForWorkerIdle();
    // Always deliver queued worker updates and finishes before a later load
    // or calibration apply installs new live data. isSweeping() can already
    // be false while those events are still posted.
    QCoreApplication::sendPostedEvents(this, QEvent::MetaCall);
}

void VnaController::applyCalibrationToStoredSweep()
{
    const bool use_completed = has_completed_raw_sweep_ && !completed_raw_s11_.empty();
    const std::vector<Datapoint> &src11 = use_completed ? completed_raw_s11_ : raw_s11_;
    const std::vector<Datapoint> &src21 = use_completed ? completed_raw_s21_ : raw_s21_;
    if (src11.empty()) {
        return;
    }
    live_s11_ = src11;
    live_s21_ = src21;
    raw_s11_ = src11;
    raw_s21_ = src21;
    if (active_cal_ && active_cal_->is_calculated && active_cal_->isValid1Port()) {
        live_s11_.clear();
        for (const Datapoint &dp : src11) {
            // A stopped partial sweep leaves unmeasured points at the
            // initial zeros. Correcting those zeros produces a plausible
            // but invented reading, so leave them untouched.
            if (!use_completed && dp.re == 0.0 && dp.im == 0.0) {
                live_s11_.push_back(dp);
            } else {
                live_s11_.push_back(active_cal_->correct11(dp));
            }
        }
        if (active_cal_->isValid2Port() && src21.size() == src11.size()) {
            live_s21_.clear();
            for (std::size_t i = 0; i < src21.size(); ++i) {
                const Datapoint &dp11 = src11[i];
                if (!use_completed && dp11.re == 0.0 && dp11.im == 0.0) {
                    live_s21_.push_back(src21[i]);
                } else {
                    live_s21_.push_back(active_cal_->correct21(src21[i], dp11));
                }
            }
        }
    }
    if (use_completed) {
        completed_s11_ = live_s11_;
        completed_s21_ = live_s21_;
    }
    emit liveDataChanged();
}

void VnaController::pushSweepSettings()
{
    if (worker_ == nullptr) {
        return;
    }
    SweepSettings copy = sweep_.copy();
    QMetaObject::invokeMethod(
        worker_, [this, copy]() { worker_->applySweepSettings(copy); }, Qt::QueuedConnection);
}

void VnaController::rescanPorts()
{
    ports_ = discoverInterfaces();
    emit portsChanged();
}

void VnaController::connectReplay(const QString &touchstone_path)
{
    if (connecting_) {
        return;
    }
    ensureThread();
    stopSweep();
    connecting_ = true;
    emit connectingChanged(true);
    emit statusMessage(QStringLiteral("Connecting…"));
    QMetaObject::invokeMethod(
        worker_, [this, touchstone_path]() { worker_->connectReplay(touchstone_path); },
        Qt::QueuedConnection);
}

void VnaController::connectSerial(const QString &port_name, VnaDriverOverride driver_override)
{
    connectToPort(port_name, driver_override);
}

void VnaController::connectToPort(const QString &port_name, VnaDriverOverride driver_override)
{
    if (connecting_) {
        return;
    }
    ensureThread();
    stopSweep();
    connecting_ = true;
    driver_override_ = driver_override;
    last_serial_port_ = port_name;
    emit connectingChanged(true);
    emit statusMessage(QStringLiteral("Connecting…"));
    QMetaObject::invokeMethod(
        worker_,
        [this, port_name, driver_override]() { worker_->connectSerial(port_name, driver_override); },
        Qt::QueuedConnection);
}

void VnaController::setTransportFactory(TransportFactory factory)
{
    transport_factory_ = std::move(factory);
    ensureThread();
    TransportFactory copy = transport_factory_;
    QMetaObject::invokeMethod(
        worker_, [this, copy]() { worker_->setTransportFactory(copy); }, Qt::BlockingQueuedConnection);
}

void VnaController::disconnectDevice()
{
    if (worker_ == nullptr) {
        return;
    }
    cancelPendingStart();
    waitForWorkerIdle();
    QMetaObject::invokeMethod(worker_, "disconnectDevice", Qt::BlockingQueuedConnection);
    connected_ = false;
    connecting_ = false;
    device_ = DeviceInfo{};
    pending_points_ = 0;
    pending_bandwidth_hz_ = 0;
    pending_bandwidth_id_ = 0;
}



void VnaController::setSweepRange(std::int64_t start_hz, std::int64_t stop_hz, int segments,
                                  int points)
{
    sweep_.update(start_hz, stop_hz, segments, points);
    pushSweepSettings();
}

void VnaController::setSweepMode(SweepMode mode, int averages, int truncates)
{
    sweep_.setMode(mode);
    sweep_.setAverages(std::max(averages, 1), std::max(truncates, 0));
    pushSweepSettings();
}

void VnaController::setAverageCombineMode(AverageCombineMode mode)
{
    sweep_.setCombineMode(mode);
    pushSweepSettings();
}

void VnaController::setDevicePoints(int points)
{
    pending_points_ = points;
    if (!isSweeping() && !pending_start_) {
        applyPendingDeviceSettings();
    }
}

int VnaController::setDeviceBandwidth(int bandwidth_hz)
{
    pending_bandwidth_hz_ = bandwidth_hz;
    const int request_id = ++bandwidth_request_seq_;
    pending_bandwidth_id_ = request_id;
    if (!isSweeping() && !pending_start_) {
        applyPendingDeviceSettings();
    }
    return request_id;
}

void VnaController::applyPendingDeviceSettings()
{
    if (worker_ == nullptr) {
        return;
    }
    if (pending_points_ > 0) {
        const int points = pending_points_;
        sweep_.setPoints(points);
        QMetaObject::invokeMethod(
            worker_, [this, points]() { worker_->setDevicePoints(points); }, Qt::QueuedConnection);
        pushSweepSettings();
        pending_points_ = 0;
    }
    if (pending_bandwidth_hz_ > 0) {
        const int bandwidth_hz = pending_bandwidth_hz_;
        const int request_id = pending_bandwidth_id_;
        QMetaObject::invokeMethod(
            worker_,
            [this, bandwidth_hz, request_id]() {
                worker_->setDeviceBandwidth(bandwidth_hz, request_id);
            },
            Qt::QueuedConnection);
        pending_bandwidth_hz_ = 0;
        pending_bandwidth_id_ = 0;
    }
}

void VnaController::startSweep()
{
    if (!connected_ || worker_ == nullptr) {
        emit errorOccurred(QStringLiteral("Connect a VNA before sweeping"));
        return;
    }
    if (isSweeping() || pending_start_) {
        cancelPendingStart();
        waitForWorkerIdle();
        // Deliver the cancelled sweep's finish before the new start. That
        // emits sweepFinished() for the old sweep from inside startSweep().
        QCoreApplication::sendPostedEvents(this, QEvent::MetaCall);
    }
    applyPendingDeviceSettings();
    setFrozen(false);
    setPaused(false);
    // A new sweep replaces the previous measurement. Keep charts on live
    // data, but do not treat the old completed sweep as current.
    clearCompletedMeasurement();
    const int generation = start_generation_.load() + 1;
    start_generation_.store(generation);
    pending_start_generation_ = generation;
    pending_start_ = true;
    accept_worker_data_ = true;
    SweepSettings copy = sweep_.copy();
    copy.setCalibration(active_cal_);
    QMetaObject::invokeMethod(
        worker_,
        [this, copy, generation]() {
            if (generation != start_generation_.load()) {
                return;
            }
            if (SweepWorker *sweep = sweepWorker()) {
                sweep->beginStart(generation);
            }
            worker_->setDevicePoints(copy.points());
            worker_->applySweepSettings(copy);
            if (generation != start_generation_.load()) {
                return;
            }
            std::function<void()> start_hook;
            {
                std::lock_guard<std::mutex> lock(test_hook_mutex_);
                start_hook = before_worker_start_hook_;
            }
            if (start_hook) {
                start_hook();
            }
            worker_->startSweep();
        },
        Qt::QueuedConnection);
    progress_ = 0.0;
    emit sweepStarted();
}

void VnaController::setBeforeWorkerStartHookForTest(std::function<void()> hook)
{
    std::lock_guard<std::mutex> lock(test_hook_mutex_);
    before_worker_start_hook_ = std::move(hook);
}

void VnaController::setAfterCancelGenerationBumpHookForTest(std::function<void()> hook)
{
    std::lock_guard<std::mutex> lock(test_hook_mutex_);
    after_cancel_generation_bump_hook_ = std::move(hook);
}

void VnaController::setBeforeApplyCalibrationHookForTest(std::function<void()> hook)
{
    std::lock_guard<std::mutex> lock(test_hook_mutex_);
    before_apply_calibration_hook_ = std::move(hook);
}

void VnaController::stopSweep()
{
    cancelPendingStart();
}

void VnaController::setFrozen(bool frozen)
{
    frozen_ = frozen;
    if (SweepWorker *sweep = sweepWorker()) {
        sweep->setFrozen(frozen);
    }
    emit freezeChanged(frozen_);
}

void VnaController::setPaused(bool paused)
{
    paused_ = paused;
    if (SweepWorker *sweep = sweepWorker()) {
        sweep->setPaused(paused);
    }
    emit pauseChanged(paused_);
}

void VnaController::toggleFreeze()
{
    setFrozen(!frozen_);
}

void VnaController::togglePause()
{
    setPaused(!paused_);
}

bool VnaController::isSweeping() const
{
    SweepWorker *sweep = sweepWorker();
    return pending_start_ || (sweep != nullptr && sweep->isRunning());
}

bool VnaController::isFrozen() const
{
    return frozen_;
}

bool VnaController::isPaused() const
{
    return paused_;
}

void VnaController::setLiveSweep(std::vector<Datapoint> s11, std::vector<Datapoint> s21)
{
    accept_worker_data_ = false;
    live_s11_ = std::move(s11);
    live_s21_ = std::move(s21);
    raw_s11_ = live_s11_;
    raw_s21_ = live_s21_;
    storeCompletedMeasurement(live_s11_, live_s21_, raw_s11_, raw_s21_);
    emit liveDataChanged();
}

void VnaController::setCurrentAsReference()
{
    if (!has_completed_raw_sweep_ || completed_s11_.empty()) {
        emit statusMessage(QStringLiteral("Set reference requires a completed sweep"));
        return;
    }
    reference_s11_ = completed_s11_;
    reference_s21_ = completed_s21_;
    emit referenceChanged();
}

void VnaController::clearReference()
{
    reference_s11_.clear();
    reference_s21_.clear();
    emit referenceChanged();
}

bool VnaController::loadTouchstoneAsLive(const QString &path, QString *error)
{
    try {
        Touchstone file(path);
        file.load();
        if (file.s11().empty()) {
            throw std::runtime_error("Touchstone file has no S11 data");
        }
        stopSweepAndDrain();
        setLiveSweep(file.s11(), file.s21());
        emit statusMessage(QStringLiteral("Loaded sweep %1").arg(path));
        return true;
    } catch (const std::exception &ex) {
        if (error != nullptr) {
            *error = QString::fromUtf8(ex.what());
        }
        emit errorOccurred(QString::fromUtf8(ex.what()));
        return false;
    }
}

bool VnaController::loadTouchstoneAsReference(const QString &path, QString *error)
{
    try {
        Touchstone file(path);
        file.load();
        if (file.s11().empty()) {
            throw std::runtime_error("Touchstone file has no S11 data");
        }
        reference_s11_ = file.s11();
        reference_s21_ = file.s21();
        emit referenceChanged();
        emit statusMessage(QStringLiteral("Loaded reference %1").arg(path));
        return true;
    } catch (const std::exception &ex) {
        if (error != nullptr) {
            *error = QString::fromUtf8(ex.what());
        }
        emit errorOccurred(QString::fromUtf8(ex.what()));
        return false;
    }
}

bool VnaController::saveTouchstone(const QString &path, int ports, QString *error)
{
    try {
        if (!has_completed_raw_sweep_ || completed_s11_.empty()) {
            throw std::runtime_error("Save requires a completed sweep");
        }
        Touchstone file(path);
        file.setS11(completed_s11_);
        if (ports >= 2) {
            if (completed_s21_.size() != completed_s11_.size()) {
                throw std::runtime_error("S21 data is required to save a 2-port file");
            }
            file.setS21(completed_s21_);
            std::vector<Datapoint> zeros;
            zeros.reserve(completed_s11_.size());
            for (const Datapoint &dp : completed_s11_) {
                zeros.push_back({dp.freq_hz, 0.0, 0.0});
            }
            file.setS12(zeros);
            file.setS22(zeros);
        }
        file.save(ports >= 2 ? 4 : 1);
        emit statusMessage(QStringLiteral("Saved %1").arg(path));
        return true;
    } catch (const std::exception &ex) {
        if (error != nullptr) {
            *error = QString::fromUtf8(ex.what());
        }
        emit errorOccurred(QString::fromUtf8(ex.what()));
        return false;
    }
}

bool VnaController::loadReplayTouchstone(const QString &path, QString *error)
{
    if (!connected_ || !device_.replay || worker_ == nullptr) {
        if (error != nullptr) {
            *error = QStringLiteral("Connect ReplayVNA before loading a demo Touchstone");
        }
        return false;
    }
    cancelPendingStart();
    waitForWorkerIdle();
    bool ok = true;
    QString message;
    QMetaObject::invokeMethod(
        worker_,
        [this, path, &ok, &message]() {
            try {
                worker_->loadReplayTouchstone(path);
            } catch (const std::exception &ex) {
                ok = false;
                message = QString::fromUtf8(ex.what());
            }
        },
        Qt::BlockingQueuedConnection);
    if (!ok) {
        if (error != nullptr) {
            *error = message;
        }
        emit errorOccurred(message);
    }
    return ok;
}

QString VnaController::standardName(CalibrationStandard standard)
{
    switch (standard) {
    case CalibrationStandard::Short:
        return QStringLiteral("short");
    case CalibrationStandard::Open:
        return QStringLiteral("open");
    case CalibrationStandard::Load:
        return QStringLiteral("load");
    case CalibrationStandard::Isolation:
        return QStringLiteral("isolation");
    case CalibrationStandard::Through:
        return QStringLiteral("through");
    case CalibrationStandard::ThruReflection:
        return QStringLiteral("thrurefl");
    }
    return QStringLiteral("short");
}

bool VnaController::standardUsesS21(CalibrationStandard standard)
{
    return standard == CalibrationStandard::Isolation || standard == CalibrationStandard::Through;
}

QString VnaController::stoppedSweepRefusalMessage() const
{
    if (pending_start_) {
        return QStringLiteral("Stop the sweep first");
    }
    return QStringLiteral("The sweep is still stopping. Try again when it finishes.");
}

bool VnaController::captureStandard(CalibrationStandard standard, QString *error)
{
    if (isSweeping() || !has_completed_raw_sweep_) {
        QString message;
        if (isSweeping()) {
            // Stop leaves a Single or Averaged sweep partial, so Capture
            // cannot reuse the generic "Stop the sweep first" text.
            message = pending_start_
                ? QStringLiteral(
                      "Stop the sweep first, or wait for a Single or Averaged sweep to finish")
                : stoppedSweepRefusalMessage();
        } else {
            message = QStringLiteral("Capture %1 requires a completed sweep").arg(standardName(standard));
        }
        if (error != nullptr) {
            *error = message;
        }
        emit statusMessage(message);
        return false;
    }
    const std::vector<Datapoint> &src =
        standardUsesS21(standard) ? completed_raw_s21_ : completed_raw_s11_;
    if (src.empty()) {
        const QString message = QStringLiteral("No sweep data to capture %1").arg(standardName(standard));
        if (error != nullptr) {
            *error = message;
        }
        return false;
    }
    working_cal_.insert(standardName(standard), src);
    working_cal_.is_calculated = false;
    emit calibrationChanged();
    emit statusMessage(QStringLiteral("Captured %1 (%2 points)")
                           .arg(standardName(standard))
                           .arg(src.size()));
    return true;
}

bool VnaController::loadStandardTouchstone(CalibrationStandard standard, const QString &path,
                                           QString *error)
{
    try {
        Touchstone file(path);
        file.load();
        const std::vector<Datapoint> &src =
            standardUsesS21(standard) && !file.s21().empty() ? file.s21() : file.s11();
        if (src.empty()) {
            throw std::runtime_error("Touchstone standard has no usable data");
        }
        working_cal_.insert(standardName(standard), src);
        working_cal_.is_calculated = false;
        emit calibrationChanged();
        return true;
    } catch (const std::exception &ex) {
        if (error != nullptr) {
            *error = QString::fromUtf8(ex.what());
        }
        return false;
    }
}

bool VnaController::applyCalibration(QString *error)
{
    std::function<void()> apply_hook;
    {
        std::lock_guard<std::mutex> lock(test_hook_mutex_);
        apply_hook = before_apply_calibration_hook_;
    }
    if (apply_hook) {
        apply_hook();
    }
    if (isSweeping()) {
        const QString message = stoppedSweepRefusalMessage();
        if (error != nullptr) {
            *error = message;
        }
        emit errorOccurred(message);
        return false;
    }
    try {
        if (working_cal_.cal_element.short_state.isEmpty()) {
            working_cal_.cal_element.short_state = QStringLiteral("IDEAL");
        }
        if (working_cal_.cal_element.open_state.isEmpty()) {
            working_cal_.cal_element.open_state = QStringLiteral("IDEAL");
        }
        if (working_cal_.cal_element.load_state.isEmpty()) {
            working_cal_.cal_element.load_state = QStringLiteral("IDEAL");
        }
        working_cal_.calcCorrections();
        // Drain any queued finish before switching calibration so a
        // sweepFinished handler still sees the previous status with the
        // matching live data.
        stopSweepAndDrain();
        accept_worker_data_ = false;
        active_cal_ = std::make_shared<Calibration>(working_cal_);
        sweep_.setCalibration(active_cal_);
        pushSweepSettings();
        applyCalibrationToStoredSweep();
        emit calibrationChanged();
        emit statusMessage(calibrationSummary());
        return true;
    } catch (const std::exception &ex) {
        if (error != nullptr) {
            *error = QString::fromUtf8(ex.what());
        }
        emit errorOccurred(QString::fromUtf8(ex.what()));
        return false;
    }
}

bool VnaController::resetCalibration(QString *error)
{
    // Match Apply: a running sweep still holds the old calibration on the
    // worker. Resetting now would mark the session Uncalibrated while later
    // Continuous passes, or a finish still queued after Stop, stay corrected.
    if (isSweeping()) {
        const QString message = stoppedSweepRefusalMessage();
        if (error != nullptr) {
            *error = message;
        }
        emit errorOccurred(message);
        return false;
    }
    // Stop may already have returned while the finish is still posted.
    // Drain that finish, and ignore further worker copies, before changing
    // calibration so sweepFinished handlers see a matching status and trace.
    stopSweepAndDrain();
    accept_worker_data_ = false;
    working_cal_ = Calibration{};
    active_cal_.reset();
    sweep_.setCalibration(nullptr);
    pushSweepSettings();
    applyCalibrationToStoredSweep();
    emit calibrationChanged();
    emit statusMessage(QStringLiteral("Calibration reset"));
    return true;
}

bool VnaController::saveCalibration(const QString &path, QString *error)
{
    try {
        if (working_cal_.cal_element.short_state.isEmpty()) {
            working_cal_.cal_element.short_state = QStringLiteral("IDEAL");
        }
        if (working_cal_.cal_element.open_state.isEmpty()) {
            working_cal_.cal_element.open_state = QStringLiteral("IDEAL");
        }
        if (working_cal_.cal_element.load_state.isEmpty()) {
            working_cal_.cal_element.load_state = QStringLiteral("IDEAL");
        }
        if (!working_cal_.is_calculated) {
            working_cal_.calcCorrections();
        }
        working_cal_.save(path);
        emit statusMessage(QStringLiteral("Saved calibration %1").arg(path));
        return true;
    } catch (const std::exception &ex) {
        if (error != nullptr) {
            *error = QString::fromUtf8(ex.what());
        }
        emit errorOccurred(QString::fromUtf8(ex.what()));
        return false;
    }
}

bool VnaController::loadCalibration(const QString &path, QString *error)
{
    try {
        if (isSweeping()) {
            throw std::runtime_error(stoppedSweepRefusalMessage().toStdString());
        }
        Calibration loaded;
        loaded.load(path);
        loaded.cal_element = working_cal_.cal_element;
        if (loaded.cal_element.short_state.isEmpty()) {
            loaded.cal_element.short_state = QStringLiteral("IDEAL");
        }
        if (loaded.cal_element.open_state.isEmpty()) {
            loaded.cal_element.open_state = QStringLiteral("IDEAL");
        }
        if (loaded.cal_element.load_state.isEmpty()) {
            loaded.cal_element.load_state = QStringLiteral("IDEAL");
        }
        loaded.calcCorrections();
        // Same drain-before-switch order as Apply and Reset.
        stopSweepAndDrain();
        accept_worker_data_ = false;
        working_cal_ = loaded;
        active_cal_ = std::make_shared<Calibration>(working_cal_);
        sweep_.setCalibration(active_cal_);
        pushSweepSettings();
        applyCalibrationToStoredSweep();
        emit calibrationChanged();
        emit statusMessage(calibrationSummary());
        return true;
    } catch (const std::exception &ex) {
        if (error != nullptr) {
            *error = QString::fromUtf8(ex.what());
        }
        emit errorOccurred(QString::fromUtf8(ex.what()));
        return false;
    }
}

QString VnaController::calibrationSummary() const
{
    if (!active_cal_ || !active_cal_->is_calculated) {
        return QStringLiteral("Uncalibrated");
    }
    const QString kind = active_cal_->isValid2Port() ? QStringLiteral("2-port SOLT")
                                                     : QStringLiteral("1-port SOL");
    if (active_cal_->dataset.frequencies().empty()) {
        return kind;
    }
    return QStringLiteral("%1  %2 – %3")
        .arg(kind, formatFrequency(static_cast<double>(active_cal_->dataset.freqMin())),
             formatFrequency(static_cast<double>(active_cal_->dataset.freqMax())));
}

void VnaController::shutdown()
{
    if (shutdown_) {
        return;
    }
    shutdown_ = true;
    cancelPendingStart();
    waitForWorkerIdle();
    if (worker_ != nullptr && thread_ != nullptr && thread_->isRunning()) {
        QMetaObject::invokeMethod(worker_, "disconnectDevice", Qt::BlockingQueuedConnection);
        HardwareWorker *doomed = worker_;
        worker_ = nullptr;
        QMetaObject::invokeMethod(
            doomed, [doomed]() { delete doomed; }, Qt::BlockingQueuedConnection);
    } else if (worker_ != nullptr) {
        delete worker_;
        worker_ = nullptr;
    }
    if (thread_ != nullptr) {
        thread_->quit();
        thread_->wait(5000);
    }
}

}  // namespace nanovna
