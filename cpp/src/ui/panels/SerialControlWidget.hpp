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

#include "hardware/VnaFactory.h"

#include <QGroupBox>

class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;

namespace nanovna {

class VnaController;

class SerialControlWidget : public QGroupBox
{
    Q_OBJECT

public:
    explicit SerialControlWidget(VnaController *controller, QWidget *parent = nullptr);
    ~SerialControlWidget() override;

    void refresh();
    void setPoints(int points);
    [[nodiscard]] int points() const;
    void setDriverOverride(VnaDriverOverride driver_override);
    [[nodiscard]] VnaDriverOverride driverOverride() const;

signals:
    void driverOverrideChanged(nanovna::VnaDriverOverride driver_override);
    void pointsChanged(int points);

private:
    void rebuildPorts();
    void toggleConnect();
    void loadReplayFile();

    void updateModelComboEnabled();
    [[nodiscard]] bool replaySelected() const;
    void snapPointsToDevice();
    [[nodiscard]] bool bandwidthHasUnsavedTyping() const;

    VnaController *controller_ = nullptr;
    QComboBox *port_combo_ = nullptr;
    QComboBox *model_combo_ = nullptr;
    QPushButton *rescan_button_ = nullptr;
    QPushButton *connect_button_ = nullptr;
    QPushButton *load_replay_button_ = nullptr;
    QLabel *status_label_ = nullptr;
    QSpinBox *points_spin_ = nullptr;
    QSpinBox *bandwidth_spin_ = nullptr;
    int bandwidth_request_id_at_commit_ = 0;
    int committed_bandwidth_hz_ = 0;
    bool awaiting_bandwidth_ = false;
    bool refreshing_ = false;
};

}  // namespace nanovna
