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

#include "ui/panels/SerialControlWidget.hpp"

#include "core/Formatting.hpp"
#include "hardware/SweepSettings.h"
#include "session/VnaController.hpp"

#include <QComboBox>
#include <QFileDialog>
#include <QLineEdit>
#include <QMetaType>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace nanovna {
namespace {

class DatapointSpinBox : public QSpinBox
{
public:
    using QSpinBox::QSpinBox;

    void setValidDatapoints(std::vector<int> values)
    {
        valid_datapoints_ = std::move(values);
        std::sort(valid_datapoints_.begin(), valid_datapoints_.end());
        valid_datapoints_.erase(std::unique(valid_datapoints_.begin(), valid_datapoints_.end()),
                                valid_datapoints_.end());
    }

    void stepBy(int steps) override
    {
        if (valid_datapoints_.empty() || steps == 0) {
            QSpinBox::stepBy(steps);
            return;
        }
        int index = nearestIndex(value());
        index = std::clamp(index + steps, 0, static_cast<int>(valid_datapoints_.size()) - 1);
        setValue(valid_datapoints_[static_cast<std::size_t>(index)]);
    }

private:
    [[nodiscard]] int nearestIndex(int points) const
    {
        int best = 0;
        int best_delta = std::abs(valid_datapoints_.front() - points);
        for (int i = 1; i < static_cast<int>(valid_datapoints_.size()); ++i) {
            const int delta = std::abs(valid_datapoints_[static_cast<std::size_t>(i)] - points);
            if (delta < best_delta) {
                best = i;
                best_delta = delta;
            }
        }
        return best;
    }

    std::vector<int> valid_datapoints_;
};

DatapointSpinBox *asDatapointSpinBox(QSpinBox *spin)
{
    return dynamic_cast<DatapointSpinBox *>(spin);
}

}  // namespace

SerialControlWidget::SerialControlWidget(VnaController *controller, QWidget *parent)
    : QGroupBox(QStringLiteral("Serial port control"), parent)
    , controller_(controller)
{
    qRegisterMetaType<VnaDriverOverride>("nanovna::VnaDriverOverride");
    auto *layout = new QVBoxLayout(this);
    auto *port_row = new QHBoxLayout();
    port_combo_ = new QComboBox(this);
    port_combo_->setObjectName(QStringLiteral("serialPort"));
    port_combo_->setMinimumWidth(180);
    port_combo_->setToolTip(QStringLiteral("Select the serial port or ReplayVNA demo source"));
    rescan_button_ = new QPushButton(QStringLiteral("Rescan"), this);
    rescan_button_->setObjectName(QStringLiteral("serialRescan"));
    rescan_button_->setToolTip(QStringLiteral("Scan again for connected NanoVNA devices"));
    port_row->addWidget(new QLabel(QStringLiteral("Port"), this));
    port_row->addWidget(port_combo_, 1);
    port_row->addWidget(rescan_button_);
    layout->addLayout(port_row);

    auto *model_row = new QHBoxLayout();
    model_combo_ = new QComboBox(this);
    model_combo_->setObjectName(QStringLiteral("serialModel"));
    model_combo_->setMinimumWidth(180);
    model_combo_->setToolTip(QStringLiteral(
        "Applies to serial VNAs only. Auto-detect works for most VNAs. "
        "Select NanoRFE VNA6000 (6 GHz) to enable the full 50 kHz–6 GHz range "
        "on VNA6000 hardware."));
    model_combo_->addItem(QStringLiteral("Auto-detect"), static_cast<int>(VnaDriverOverride::Auto));
    model_combo_->addItem(QStringLiteral("NanoVNA / H4 (V1)"),
                          static_cast<int>(VnaDriverOverride::NanoVNA_V1));
    model_combo_->addItem(QStringLiteral("NanoVNA-V2 / S-A-A-2"),
                          static_cast<int>(VnaDriverOverride::NanoVNA_V2));
    model_combo_->addItem(QStringLiteral("NanoRFE VNA6000 (6 GHz)"),
                          static_cast<int>(VnaDriverOverride::VNA6000));
    model_combo_->addItem(QStringLiteral("LiteVNA 64 / 67 (6.3 GHz)"),
                          static_cast<int>(VnaDriverOverride::LiteVNA64));
    model_row->addWidget(new QLabel(QStringLiteral("Model"), this));
    model_row->addWidget(model_combo_, 1);
    layout->addLayout(model_row);

    connect_button_ = new QPushButton(QStringLiteral("Connect"), this);
    connect_button_->setObjectName(QStringLiteral("serialConnect"));
    connect_button_->setToolTip(QStringLiteral("Connect to or disconnect from the selected VNA"));
    load_replay_button_ = new QPushButton(QStringLiteral("Load Replay Touchstone…"), this);
    load_replay_button_->setObjectName(QStringLiteral("serialLoadReplay"));
    load_replay_button_->setToolTip(QStringLiteral("Load a Touchstone file into the ReplayVNA demo"));
    layout->addWidget(connect_button_);
    layout->addWidget(load_replay_button_);

    status_label_ = new QLabel(QStringLiteral("Disconnected"), this);
    status_label_->setWordWrap(true);
    layout->addWidget(status_label_);

    auto *form = new QFormLayout();
    points_spin_ = new DatapointSpinBox(this);
    points_spin_->setObjectName(QStringLiteral("serialPoints"));
    points_spin_->setToolTip(QStringLiteral(
        "Points per hardware sweep segment. One segment is faster and avoids PLL "
        "re-settling when the VNA supports the desired point count in a single sweep."));
    points_spin_->setRange(11, 4096);
    points_spin_->setKeyboardTracking(false);
    points_spin_->setValue(101);
    bandwidth_spin_ = new QSpinBox(this);
    bandwidth_spin_->setObjectName(QStringLiteral("serialBandwidth"));
    bandwidth_spin_->setToolTip(QStringLiteral(
        "Receiver IF bandwidth in hertz. Unsaved typing is kept while this field has focus. "
        "A reply for an earlier bandwidth request cannot restore that previous value after a "
        "later committed change."));
    bandwidth_spin_->setRange(10, 100000);
    bandwidth_spin_->setKeyboardTracking(false);
    bandwidth_spin_->setValue(1000);
    bandwidth_spin_->setSuffix(QStringLiteral(" Hz"));
    form->addRow(QStringLiteral("Points/Seg"), points_spin_);
    form->addRow(QStringLiteral("Bandwidth"), bandwidth_spin_);
    layout->addLayout(form);

    connect(rescan_button_, &QPushButton::clicked, this, [this]() {
        if (controller_ != nullptr) {
            controller_->rescanPorts();
        }
    });
    connect(connect_button_, &QPushButton::clicked, this, &SerialControlWidget::toggleConnect);
    connect(load_replay_button_, &QPushButton::clicked, this, &SerialControlWidget::loadReplayFile);
    connect(model_combo_, &QComboBox::currentIndexChanged, this, [this](int) {
        emit driverOverrideChanged(driverOverride());
    });
    connect(port_combo_, &QComboBox::currentIndexChanged, this, [this](int) {
        updateModelComboEnabled();
    });
    connect(points_spin_, &QSpinBox::valueChanged, this, [this](int) {
        if (controller_ != nullptr && controller_->isConnected()) {
            controller_->setDevicePoints(points_spin_->value());
        }
        emit pointsChanged(points_spin_->value());
    });
    connect(points_spin_, &QSpinBox::editingFinished, this, [this]() {
        snapPointsToDevice();
        if (controller_ != nullptr && controller_->isConnected()) {
            controller_->setDevicePoints(points_spin_->value());
        }
        emit pointsChanged(points_spin_->value());
    });
    connect(bandwidth_spin_, &QSpinBox::editingFinished, this, [this]() {
        if (controller_ != nullptr && controller_->isConnected()) {
            committed_bandwidth_hz_ = bandwidth_spin_->value();
            bandwidth_request_id_at_commit_ =
                controller_->setDeviceBandwidth(committed_bandwidth_hz_);
            awaiting_bandwidth_ = true;
        }
    });
    if (controller_ != nullptr) {
        connect(controller_, &VnaController::portsChanged, this, &SerialControlWidget::rebuildPorts);
        connect(controller_, &VnaController::connectionChanged, this, [this](bool) { refresh(); });
        connect(controller_, &VnaController::connectingChanged, this, [this](bool) { refresh(); });
        connect(controller_, &VnaController::deviceInfoChanged, this, &SerialControlWidget::refresh);
    }
    rebuildPorts();
    refresh();
}

SerialControlWidget::~SerialControlWidget()
{
    if (points_spin_ != nullptr) {
        disconnect(points_spin_, nullptr, this, nullptr);
    }
    if (bandwidth_spin_ != nullptr) {
        disconnect(bandwidth_spin_, nullptr, this, nullptr);
    }
    if (model_combo_ != nullptr) {
        disconnect(model_combo_, nullptr, this, nullptr);
    }
    if (port_combo_ != nullptr) {
        disconnect(port_combo_, nullptr, this, nullptr);
    }
}

void SerialControlWidget::rebuildPorts()
{
    const QString current = port_combo_->currentData().toString();
    port_combo_->clear();
    port_combo_->addItem(QStringLiteral("ReplayVNA (Demo)"), QStringLiteral("replay"));
    if (controller_ != nullptr) {
        for (const DiscoveredInterface &iface : controller_->ports()) {
            const QString label = iface.type_name.isEmpty()
                ? iface.port
                : QStringLiteral("%1 (%2)").arg(iface.port, iface.type_name);
            port_combo_->addItem(label, iface.port);
        }
    }
    const int index = port_combo_->findData(current);
    if (index >= 0) {
        port_combo_->setCurrentIndex(index);
    }
    updateModelComboEnabled();
}

bool SerialControlWidget::replaySelected() const
{
    if (port_combo_ == nullptr) {
        return true;
    }
    const QString id = port_combo_->currentData().toString();
    return id == QLatin1String("replay") || id.isEmpty();
}

void SerialControlWidget::updateModelComboEnabled()
{
    if (model_combo_ == nullptr) {
        return;
    }
    const bool connecting = controller_ != nullptr && controller_->isConnecting();
    const bool connected = controller_ != nullptr && controller_->isConnected();
    model_combo_->setEnabled(!connecting && !connected && !replaySelected());
}

void SerialControlWidget::toggleConnect()
{
    if (controller_ == nullptr || controller_->isConnecting()) {
        return;
    }
    if (controller_->isConnected()) {
        controller_->disconnectDevice();
        return;
    }
    const QString id = port_combo_->currentData().toString();
    if (id == QLatin1String("replay") || id.isEmpty()) {
        controller_->connectReplay();
    } else {
        controller_->connectToPort(id, driverOverride());
    }
    refresh();
}

void SerialControlWidget::loadReplayFile()
{
    if (controller_ == nullptr) {
        return;
    }
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Load Touchstone into ReplayVNA"), {},
        QStringLiteral("Touchstone (*.s1p *.s2p);;All files (*)"));
    if (path.isEmpty()) {
        return;
    }
    if (!controller_->isConnected() || !controller_->deviceInfo().replay) {
        controller_->connectReplay(path);
        return;
    }
    QString error;
    if (!controller_->loadReplayTouchstone(path, &error) && !error.isEmpty()) {
        status_label_->setText(error);
    }
}

void SerialControlWidget::setPoints(int points)
{
    points_spin_->setValue(points);
    snapPointsToDevice();
    emit pointsChanged(points_spin_->value());
}

void SerialControlWidget::snapPointsToDevice()
{
    if (points_spin_ == nullptr || controller_ == nullptr || !controller_->isConnected()) {
        return;
    }
    const int snapped =
        snapDatapointCount(points_spin_->value(), controller_->deviceInfo().valid_datapoints);
    if (snapped == points_spin_->value()) {
        return;
    }
    const QSignalBlocker blocker(points_spin_);
    points_spin_->setValue(snapped);
}

int SerialControlWidget::points() const
{
    return points_spin_->value();
}

bool SerialControlWidget::bandwidthHasUnsavedTyping() const
{
    if (bandwidth_spin_ == nullptr || !bandwidth_spin_->hasFocus()) {
        return false;
    }
    if (QLineEdit *edit = bandwidth_spin_->findChild<QLineEdit *>()) {
        return edit->isModified();
    }
    return true;
}

void SerialControlWidget::setDriverOverride(VnaDriverOverride driver_override)
{
    if (model_combo_ == nullptr) {
        return;
    }
    const int index = model_combo_->findData(static_cast<int>(vnaDriverOverrideFromInt(
        static_cast<int>(driver_override))));
    const QSignalBlocker blocker(model_combo_);
    model_combo_->setCurrentIndex(index >= 0 ? index : 0);
}

VnaDriverOverride SerialControlWidget::driverOverride() const
{
    if (model_combo_ == nullptr) {
        return VnaDriverOverride::Auto;
    }
    return vnaDriverOverrideFromInt(model_combo_->currentData().toInt());
}

void SerialControlWidget::refresh()
{
    if (refreshing_) {
        return;
    }
    refreshing_ = true;
    const bool connecting = controller_ != nullptr && controller_->isConnecting();
    const bool connected = controller_ != nullptr && controller_->isConnected();
    if (connecting) {
        connect_button_->setText(QStringLiteral("Connecting…"));
        connect_button_->setEnabled(false);
        port_combo_->setEnabled(false);
        updateModelComboEnabled();
        rescan_button_->setEnabled(false);
        points_spin_->setEnabled(false);
        bandwidth_spin_->setEnabled(false);
        load_replay_button_->setEnabled(false);
        status_label_->setText(QStringLiteral("Connecting…"));
        awaiting_bandwidth_ = false;
        refreshing_ = false;
        return;
    }
    connect_button_->setEnabled(true);
    connect_button_->setText(connected ? QStringLiteral("Disconnect") : QStringLiteral("Connect"));
    port_combo_->setEnabled(!connected);
    updateModelComboEnabled();
    rescan_button_->setEnabled(!connected);
    points_spin_->setEnabled(connected);
    bandwidth_spin_->setEnabled(connected);
    load_replay_button_->setEnabled(true);
    if (!connected) {
        awaiting_bandwidth_ = false;
        if (DatapointSpinBox *points = asDatapointSpinBox(points_spin_)) {
            points->setValidDatapoints({});
        }
        status_label_->setText(QStringLiteral("Disconnected"));
        refreshing_ = false;
        return;
    }
    const DeviceInfo &info = controller_->deviceInfo();
    int max_points = 4096;
    for (const int points : info.valid_datapoints) {
        max_points = std::max(max_points, points);
    }
    const QSignalBlocker points_blocker(points_spin_);
    const QSignalBlocker bandwidth_blocker(bandwidth_spin_);
    if (DatapointSpinBox *points = asDatapointSpinBox(points_spin_)) {
        points->setValidDatapoints(info.valid_datapoints);
    }
    points_spin_->setMaximum(std::max(max_points, 4096));
    status_label_->setText(
        QStringLiteral("%1\nFirmware %2\n%3 – %4\n%5 points, %6 Hz IF")
            .arg(info.name, info.version, formatFrequency(static_cast<double>(info.min_freq_hz)),
                 formatFrequency(static_cast<double>(info.max_freq_hz)))
            .arg(info.datapoints)
            .arg(info.bandwidth_hz));
    const bool editing_points = points_spin_->hasFocus();
    int points = editing_points ? info.datapoints : points_spin_->value();
    if (!editing_points) {
        if (!info.valid_datapoints.empty()) {
            points = snapDatapointCount(points, info.valid_datapoints);
        } else {
            points = std::clamp(points, points_spin_->minimum(), points_spin_->maximum());
        }
        points_spin_->setValue(points);
    }
    emit pointsChanged(points_spin_->value());
    if (!bandwidthHasUnsavedTyping() && info.bandwidth_hz > 0) {
        if (awaiting_bandwidth_) {
            if (info.bandwidth_request_id >= bandwidth_request_id_at_commit_) {
                awaiting_bandwidth_ = false;
                const bool focused_value_changed =
                    bandwidth_spin_->hasFocus()
                    && bandwidth_spin_->value() != committed_bandwidth_hz_;
                if (!focused_value_changed) {
                    bandwidth_spin_->setValue(info.bandwidth_hz);
                }
            }
        } else if (!bandwidth_spin_->hasFocus()) {
            bandwidth_spin_->setValue(info.bandwidth_hz);
        }
    }
    if (!editing_points && points != info.datapoints) {
        controller_->setDevicePoints(points);
        controller_->setSweepRange(controller_->sweepSettings().startHz(),
                                   controller_->sweepSettings().endHz(),
                                   controller_->sweepSettings().segments(), points);
    }
    refreshing_ = false;
}

}  // namespace nanovna
