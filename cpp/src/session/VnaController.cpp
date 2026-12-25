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
    markers_.addMarker(10000000, QColor(0xff, 0x70, 0x43), QStringLiteral("M1"));
    markers_.addMarker(20000000, QColor(0x26, 0xc6, 0xda), QStringLiteral("M2"));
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

    connect(worker_, &HardwareWorker::connected, this, [this](const DeviceInfo &info) {
        device_ = info;
        connected_ = true;
        emit connectionChanged(true);
        emit deviceInfoChanged();
        emit statusMessage(QStringLiteral("Connected to %1").arg(info.name));
    });
    connect(worker_, &HardwareWorker::disconnected, this, [this]() {
        connected_ = false;
        device_ = DeviceInfo{};
        emit connectionChanged(false);
        emit deviceInfoChanged();
        emit statusMessage(QStringLiteral("Disconnected"));
    });
    connect(worker_, &HardwareWorker::connectFailed, this, [this](const QString &message) {
        connected_ = false;
        emit connectionChanged(false);
        emit errorOccurred(message);
    });
    connect(worker_, &HardwareWorker::deviceSettingsChanged, this, [this](const DeviceInfo &info) {
        device_ = info;
        emit deviceInfoChanged();
    });
    connect(worker_, &HardwareWorker::errorOccurred, this, &VnaController::errorOccurred);
    connect(sweep, &SweepWorker::sweepUpdated, this, [this]() {
        copySweepData();
        emit sweepUpdated();
        emit liveDataChanged();
    });
    connect(sweep, &SweepWorker::sweepFinished, this, [this]() {
        copySweepData();
        progress_ = 100.0;
        emit sweepFinished();
        emit liveDataChanged();
    });
    connect(sweep, &SweepWorker::progressChanged, this, [this](double percent) {
        progress_ = percent;
        emit progressChanged(percent);
    });
    connect(sweep, &SweepWorker::errorOccurred, this, &VnaController::errorOccurred);
    thread_->start();
}

SweepWorker *VnaController::sweepWorker() const
{
    return worker_ != nullptr ? worker_->sweepWorker() : nullptr;
}

void VnaController::copySweepData()
{
    SweepWorker *sweep = sweepWorker();
    if (sweep == nullptr) {
        return;
    }
    live_s11_ = sweep->data11();
    live_s21_ = sweep->data21();
    raw_s11_ = sweep->rawData11();
    raw_s21_ = sweep->rawData21();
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
    ensureThread();
    stopSweep();
    QMetaObject::invokeMethod(
        worker_, [this, touchstone_path]() { worker_->connectReplay(touchstone_path); },
        Qt::QueuedConnection);
}

void VnaController::connectSerial(const QString &port_name)
{
    ensureThread();
    stopSweep();
    QMetaObject::invokeMethod(
        worker_, [this, port_name]() { worker_->connectSerial(port_name); }, Qt::QueuedConnection);
}

void VnaController::disconnectDevice()
{
    if (worker_ == nullptr) {
        return;
    }
    stopSweep();
    if (SweepWorker *sweep = sweepWorker()) {
        sweep->waitUntilIdle(5000);
    }
    QMetaObject::invokeMethod(worker_, "disconnectDevice", Qt::BlockingQueuedConnection);
    connected_ = false;
    device_ = DeviceInfo{};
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

void VnaController::setDevicePoints(int points)
{
    if (worker_ == nullptr) {
        return;
    }
    sweep_.setPoints(points);
    QMetaObject::invokeMethod(
        worker_, [this, points]() { worker_->setDevicePoints(points); }, Qt::QueuedConnection);
    pushSweepSettings();
}

void VnaController::setDeviceBandwidth(int bandwidth_hz)
{
    if (worker_ == nullptr) {
        return;
    }
    QMetaObject::invokeMethod(
        worker_, [this, bandwidth_hz]() { worker_->setDeviceBandwidth(bandwidth_hz); },
        Qt::QueuedConnection);
}

void VnaController::startSweep()
{
    if (!connected_ || worker_ == nullptr) {
        emit errorOccurred(QStringLiteral("Connect a VNA before sweeping"));
        return;
    }
    if (SweepWorker *sweep = sweepWorker()) {
        if (sweep->isRunning()) {
            sweep->requestStop();
            sweep->waitUntilIdle(5000);
        }
        sweep->setFrozen(frozen_);
        sweep->setPaused(paused_);
    }
    SweepSettings copy = sweep_.copy();
    copy.setCalibration(active_cal_);
    QMetaObject::invokeMethod(
        worker_,
        [this, copy]() {
            worker_->applySweepSettings(copy);
            worker_->startSweep();
        },
        Qt::QueuedConnection);
    progress_ = 0.0;
    emit sweepStarted();
}

void VnaController::stopSweep()
{
    if (SweepWorker *sweep = sweepWorker()) {
        if (sweep->isRunning() || sweep->state() == SweepWorker::State::PendingStart) {
            sweep->requestStop();
        }
    }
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
    return sweep != nullptr && sweep->isRunning();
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
    live_s11_ = std::move(s11);
    live_s21_ = std::move(s21);
    raw_s11_ = live_s11_;
    raw_s21_ = live_s21_;
    emit liveDataChanged();
}

void VnaController::setCurrentAsReference()
{
    reference_s11_ = live_s11_;
    reference_s21_ = live_s21_;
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
        if (live_s11_.empty()) {
            throw std::runtime_error("No sweep data to save");
        }
        Touchstone file(path);
        file.setS11(live_s11_);
        if (ports >= 2) {
            file.setS21(live_s21_);
            file.setS12(live_s21_);
            std::vector<Datapoint> s22 = live_s11_;
            file.setS22(s22);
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
    stopSweep();
    if (SweepWorker *sweep = sweepWorker()) {
        sweep->waitUntilIdle(5000);
    }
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
    if (!ok && error != nullptr) {
        *error = message;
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

bool VnaController::captureStandard(CalibrationStandard standard, QString *error)
{
    const std::vector<Datapoint> &src =
        standardUsesS21(standard) ? (raw_s21_.empty() ? live_s21_ : raw_s21_)
                                  : (raw_s11_.empty() ? live_s11_ : raw_s11_);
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
    try {
        working_cal_.calcCorrections();
        active_cal_ = std::make_shared<Calibration>(working_cal_);
        sweep_.setCalibration(active_cal_);
        pushSweepSettings();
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

void VnaController::resetCalibration()
{
    working_cal_ = Calibration{};
    active_cal_.reset();
    sweep_.setCalibration(nullptr);
    pushSweepSettings();
    emit calibrationChanged();
    emit statusMessage(QStringLiteral("Calibration reset"));
}

bool VnaController::saveCalibration(const QString &path, QString *error)
{
    try {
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
        return false;
    }
}

bool VnaController::loadCalibration(const QString &path, QString *error)
{
    try {
        Calibration loaded;
        loaded.load(path);
        loaded.calcCorrections();
        working_cal_ = loaded;
        active_cal_ = std::make_shared<Calibration>(working_cal_);
        sweep_.setCalibration(active_cal_);
        pushSweepSettings();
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
    if (SweepWorker *sweep = sweepWorker()) {
        sweep->requestStop();
        sweep->setPaused(false);
        sweep->waitUntilIdle(5000);
    }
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
