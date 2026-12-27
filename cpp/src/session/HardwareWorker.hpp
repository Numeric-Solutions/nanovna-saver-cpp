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

#include "hardware/SweepSettings.h"
#include "hardware/SweepWorker.h"
#include "hardware/Transport.h"
#include "hardware/VnaFactory.h"
#include "session/VnaController.hpp"

#include <QObject>
#include <QString>
#include <functional>
#include <memory>

namespace nanovna {

class ReplayVNA;
class VNA;

// Lives on the dedicated worker QThread. SerialTransport and VNA are created,
// opened, used, and closed only on that thread.
class HardwareWorker : public QObject
{
    Q_OBJECT

public:
    explicit HardwareWorker(QObject *parent = nullptr);
    ~HardwareWorker() override;

    SweepWorker *sweepWorker() noexcept { return &sweep_; }

    using TransportFactory = std::function<std::unique_ptr<ITransport>(const QString &port_name)>;
    void setTransportFactory(TransportFactory factory);

public slots:
    void connectReplay(const QString &touchstone_path);
    void connectSerial(const QString &port_name,
                       VnaDriverOverride driver_override = VnaDriverOverride::Auto);
    void disconnectDevice();
    void applySweepSettings(SweepSettings settings);
    void startSweep();
    void setDevicePoints(int points);
    void setDeviceBandwidth(int bandwidth_hz);
    void loadReplayTouchstone(const QString &path);

signals:
    void connected(nanovna::DeviceInfo info);
    void disconnected();
    void connectFailed(const QString &message);
    void deviceSettingsChanged(nanovna::DeviceInfo info);
    void errorOccurred(const QString &message);

private:
    void closeHardware();
    [[nodiscard]] DeviceInfo currentInfo() const;

    SweepWorker sweep_;
    TransportFactory transport_factory_;
    std::unique_ptr<ITransport> transport_;
    std::shared_ptr<VNA> vna_;
    std::shared_ptr<ReplayVNA> replay_;
    QString port_name_;
    VnaDriverOverride driver_override_ = VnaDriverOverride::Auto;
    bool replay_mode_ = false;
};

}  // namespace nanovna
