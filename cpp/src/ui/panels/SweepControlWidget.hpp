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

#include "session/SessionSettings.hpp"
#include "session/SweepRange.hpp"

#include <QGroupBox>

class QComboBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QSpinBox;

namespace nanovna {

class VnaController;

class SweepControlWidget : public QGroupBox
{
    Q_OBJECT

public:
    explicit SweepControlWidget(VnaController *controller, QWidget *parent = nullptr);
    ~SweepControlWidget() override;

    void refresh();
    [[nodiscard]] SweepRange currentRange() const;
    void startSweep();
    void startSingleSweep();
    void stopSweep();
    void toggleFreezePause();
    void applyPersisted(const PersistedSweepSettings &settings);
    [[nodiscard]] PersistedSweepSettings persistedSettings() const;

private:
    void syncFromStartStop();
    void syncFromCenterSpan();
    void applyRangeToController();
    void revalidateAgainstDevice();
    void updateButtons();

    VnaController *controller_ = nullptr;
    QLineEdit *start_edit_ = nullptr;
    QLineEdit *stop_edit_ = nullptr;
    QLineEdit *center_edit_ = nullptr;
    QLineEdit *span_edit_ = nullptr;
    QSpinBox *segments_spin_ = nullptr;
    QComboBox *mode_combo_ = nullptr;
    QSpinBox *averages_spin_ = nullptr;
    QSpinBox *truncates_spin_ = nullptr;
    QPushButton *sweep_button_ = nullptr;
    QPushButton *stop_button_ = nullptr;
    QPushButton *freeze_button_ = nullptr;
    QProgressBar *progress_ = nullptr;
    QLabel *validation_label_ = nullptr;
    SweepRange last_valid_range_{};
    std::int64_t validated_min_hz_ = 1;
    std::int64_t validated_max_hz_ = 0;
    bool validated_connected_ = false;
    bool syncing_ = false;
};

}  // namespace nanovna
