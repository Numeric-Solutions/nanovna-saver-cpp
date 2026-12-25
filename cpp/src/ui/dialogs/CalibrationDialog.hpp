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

#include "session/VnaController.hpp"

#include <QDialog>
#include <map>

class QCheckBox;
class QLabel;
class QLineEdit;

namespace nanovna {

class CalibrationDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CalibrationDialog(VnaController *controller, QWidget *parent = nullptr);

    void refresh();

private:
    void capture(CalibrationStandard standard);
    void loadStandard(CalibrationStandard standard);
    void applyParameters();
    void applyCalibration();
    void resetCalibration();
    void saveCal();
    void loadCal();
    void showError(const QString &message);

    VnaController *controller_ = nullptr;
    QLabel *status_label_ = nullptr;
    QLabel *error_label_ = nullptr;
    std::map<CalibrationStandard, QLabel *> standard_labels_;
    QCheckBox *ideal_short_ = nullptr;
    QCheckBox *ideal_open_ = nullptr;
    QCheckBox *ideal_load_ = nullptr;
    QLineEdit *short_l0_ = nullptr;
    QLineEdit *short_l1_ = nullptr;
    QLineEdit *short_l2_ = nullptr;
    QLineEdit *short_l3_ = nullptr;
    QLineEdit *open_c0_ = nullptr;
    QLineEdit *open_c1_ = nullptr;
    QLineEdit *open_c2_ = nullptr;
    QLineEdit *open_c3_ = nullptr;
    QLineEdit *load_r_ = nullptr;
    QLineEdit *load_l_ = nullptr;
    QLineEdit *load_c_ = nullptr;
    QLineEdit *short_delay_ = nullptr;
    QLineEdit *open_delay_ = nullptr;
    QLineEdit *load_delay_ = nullptr;
    QLineEdit *through_delay_ = nullptr;
    void syncFieldsFromCalibration();
};

}  // namespace nanovna
