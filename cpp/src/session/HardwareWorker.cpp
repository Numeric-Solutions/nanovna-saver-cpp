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

#include "session/HardwareWorker.hpp"

#include "hardware/ReplayVNA.h"
#include "hardware/SerialTransport.h"
#include "hardware/VnaFactory.h"

#include <QThread>

namespace nanovna {

HardwareWorker::HardwareWorker(QObject *parent)
    : QObject(parent)
{
}

void HardwareWorker::setTransportFactory(TransportFactory factory)
{
    transport_factory_ = std::move(factory);
}

HardwareWorker::~HardwareWorker()
{
    if (sweep_.isBusy()) {
        sweep_.requestStop();
        sweep_.waitUntilIdle(5000);
    }
    closeHardware();
}

void HardwareWorker::closeHardware()
{
    sweep_.setVna(std::shared_ptr<VNA>{});
    vna_.reset();
    replay_.reset();
    if (transport_) {
        transport_->close();
        transport_.reset();
    }
    port_name_.clear();
    bandwidth_request_id_ = 0;
    replay_mode_ = false;
}

DeviceInfo HardwareWorker::currentInfo() const
{
    DeviceInfo info;
    if (!vna_) {
        return info;
    }
    info.name = vna_->name();
    info.version = vna_->version();
    info.port = port_name_;
    info.features = vna_->features();
    info.min_freq_hz = vna_->sweepMinFreqHz();
    info.max_freq_hz = vna_->sweepMaxFreqHz();
    info.datapoints = vna_->datapoints();
    info.bandwidth_hz = vna_->bandwidth();
    info.bandwidth_request_id = bandwidth_request_id_;
    info.valid_datapoints = vna_->validDatapoints();
    info.replay = replay_mode_;
    return info;
}

void HardwareWorker::connectReplay(const QString &touchstone_path)
{
    try {
        if (sweep_.isBusy()) {
            sweep_.requestStop();
            sweep_.waitUntilIdle(5000);
        }
        closeHardware();

        ReplayOptions options;
        options.delay_ms = 80;
        replay_ = std::make_shared<ReplayVNA>(options);
        if (!touchstone_path.isEmpty()) {
            replay_->loadTouchstone(touchstone_path);
        } else {
            replay_->setSynthetic(Complex{0.22, -0.18}, Complex{0.72, 0.04});
        }
        vna_ = replay_;
        replay_mode_ = true;
        port_name_ = QStringLiteral("ReplayVNA (Demo)");
        sweep_.setVna(vna_);
        emit connected(currentInfo());
    } catch (const std::exception &ex) {
        closeHardware();
        emit connectFailed(QString::fromUtf8(ex.what()));
    }
}

void HardwareWorker::connectSerial(const QString &port_name, VnaDriverOverride driver_override)
{
    try {
        if (sweep_.isBusy()) {
            sweep_.requestStop();
            sweep_.waitUntilIdle(5000);
        }
        closeHardware();

        if (transport_factory_) {
            transport_ = transport_factory_(port_name);
        } else {
            SerialSettings settings;
            settings.port_name = port_name;
            transport_ = std::make_unique<SerialTransport>(settings);
        }
        if (!transport_) {
            throw HardwareError(QStringLiteral("Failed to create transport for %1").arg(port_name));
        }
        if (!transport_->open()) {
            throw HardwareError(transport_->lastError().isEmpty()
                                    ? QStringLiteral("Failed to open %1").arg(port_name)
                                    : transport_->lastError());
        }
        std::unique_ptr<VNA> created = createVnaWithOverride(*transport_, driver_override);
        vna_ = std::shared_ptr<VNA>(created.release());
        replay_mode_ = false;
        port_name_ = port_name;
        sweep_.setVna(vna_);
        emit connected(currentInfo());
    } catch (const std::exception &ex) {
        closeHardware();
        emit connectFailed(QString::fromUtf8(ex.what()));
    }
}

void HardwareWorker::disconnectDevice()
{
    if (sweep_.isBusy()) {
        sweep_.requestStop();
        sweep_.waitUntilIdle(5000);
    }
    closeHardware();
    emit disconnected();
}

void HardwareWorker::applySweepSettings(SweepSettings settings)
{
    sweep_.setSweepSettings(settings);
}

void HardwareWorker::startSweep()
{
    sweep_.startSweep();
}

void HardwareWorker::setDevicePoints(int points)
{
    if (!vna_) {
        emit errorOccurred(QStringLiteral("No VNA connected"));
        return;
    }
    try {
        if (vna_->datapoints() == points) {
            return;
        }
        vna_->setDatapoints(points);
        emit deviceSettingsChanged(currentInfo());
    } catch (const std::exception &ex) {
        emit errorOccurred(QString::fromUtf8(ex.what()));
    }
}

void HardwareWorker::setDeviceBandwidth(int bandwidth_hz, int request_id)
{
    if (!vna_) {
        emit errorOccurred(QStringLiteral("No VNA connected"));
        return;
    }
    bandwidth_request_id_ = request_id;
    try {
        if (vna_->bandwidth() != bandwidth_hz) {
            vna_->setBandwidth(bandwidth_hz);
        }
        // Always report the bandwidth the device actually holds. A clamp or a
        // rejected set still echoes request_id so the panel can show that
        // later value instead of waiting forever for the request.
        emit deviceSettingsChanged(currentInfo());
    } catch (const std::exception &ex) {
        emit errorOccurred(QString::fromUtf8(ex.what()));
        emit deviceSettingsChanged(currentInfo());
    }
}

void HardwareWorker::loadReplayTouchstone(const QString &path)
{
    if (!replay_) {
        emit errorOccurred(QStringLiteral("ReplayVNA is not connected"));
        return;
    }
    try {
        if (sweep_.isBusy()) {
            sweep_.requestStop();
            sweep_.waitUntilIdle(5000);
        }
        replay_->loadTouchstone(path);
        emit deviceSettingsChanged(currentInfo());
    } catch (const std::exception &ex) {
        emit errorOccurred(QString::fromUtf8(ex.what()));
        throw;
    }
}

}  // namespace nanovna
