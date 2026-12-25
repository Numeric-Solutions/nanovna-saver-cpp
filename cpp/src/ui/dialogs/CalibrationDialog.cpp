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

#include "ui/dialogs/CalibrationDialog.hpp"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace nanovna {
namespace {

double parseDouble(const QLineEdit *edit, double fallback)
{
    bool ok = false;
    const double value = edit->text().toDouble(&ok);
    return ok ? value : fallback;
}

QString standardTitle(CalibrationStandard standard)
{
    switch (standard) {
    case CalibrationStandard::Short:
        return QStringLiteral("Short");
    case CalibrationStandard::Open:
        return QStringLiteral("Open");
    case CalibrationStandard::Load:
        return QStringLiteral("Load");
    case CalibrationStandard::Isolation:
        return QStringLiteral("Isolation");
    case CalibrationStandard::Through:
        return QStringLiteral("Through");
    case CalibrationStandard::ThruReflection:
        return QStringLiteral("Thru reflect");
    }
    return QStringLiteral("Standard");
}

}  // namespace

CalibrationDialog::CalibrationDialog(VnaController *controller, QWidget *parent)
    : QDialog(parent)
    , controller_(controller)
{
    setWindowTitle(QStringLiteral("Calibration"));
    resize(520, 640);
    auto *layout = new QVBoxLayout(this);
    status_label_ = new QLabel(this);
    error_label_ = new QLabel(this);
    error_label_->setStyleSheet(QStringLiteral("color: #c62828;"));
    error_label_->setWordWrap(true);
    layout->addWidget(status_label_);
    layout->addWidget(error_label_);

    auto *steps = new QGroupBox(QStringLiteral("Standards"), this);
    auto *steps_layout = new QVBoxLayout(steps);
    const CalibrationStandard standards[] = {
        CalibrationStandard::Short,     CalibrationStandard::Open,    CalibrationStandard::Load,
        CalibrationStandard::Isolation, CalibrationStandard::Through, CalibrationStandard::ThruReflection};
    for (const CalibrationStandard standard : standards) {
        auto *row = new QHBoxLayout();
        auto *capture_btn = new QPushButton(QStringLiteral("Capture %1").arg(standardTitle(standard)), steps);
        auto *load_btn = new QPushButton(QStringLiteral("Load file"), steps);
        auto *label = new QLabel(QStringLiteral("Uncalibrated"), steps);
        standard_labels_[standard] = label;
        row->addWidget(capture_btn);
        row->addWidget(load_btn);
        row->addWidget(label, 1);
        steps_layout->addLayout(row);
        connect(capture_btn, &QPushButton::clicked, this, [this, standard]() { capture(standard); });
        connect(load_btn, &QPushButton::clicked, this, [this, standard]() { loadStandard(standard); });
    }
    layout->addWidget(steps);

    auto *params = new QGroupBox(QStringLiteral("Standard parameters"), this);
    auto *form = new QFormLayout(params);
    ideal_short_ = new QCheckBox(QStringLiteral("Ideal short"), params);
    ideal_open_ = new QCheckBox(QStringLiteral("Ideal open"), params);
    ideal_load_ = new QCheckBox(QStringLiteral("Ideal load"), params);
    ideal_short_->setChecked(true);
    ideal_open_->setChecked(true);
    ideal_load_->setChecked(true);
    short_l0_ = new QLineEdit(QStringLiteral("5.7e-12"), params);
    open_c0_ = new QLineEdit(QStringLiteral("2.1e-14"), params);
    load_r_ = new QLineEdit(QStringLiteral("50"), params);
    short_delay_ = new QLineEdit(QStringLiteral("-34.2"), params);
    open_delay_ = new QLineEdit(QStringLiteral("0"), params);
    load_delay_ = new QLineEdit(QStringLiteral("0"), params);
    form->addRow(ideal_short_);
    form->addRow(QStringLiteral("Short L0 (H)"), short_l0_);
    form->addRow(QStringLiteral("Short delay (ps)"), short_delay_);
    form->addRow(ideal_open_);
    form->addRow(QStringLiteral("Open C0 (F)"), open_c0_);
    form->addRow(QStringLiteral("Open delay (ps)"), open_delay_);
    form->addRow(ideal_load_);
    form->addRow(QStringLiteral("Load R (Ω)"), load_r_);
    form->addRow(QStringLiteral("Load delay (ps)"), load_delay_);
    layout->addWidget(params);

    auto *actions = new QHBoxLayout();
    auto *apply = new QPushButton(QStringLiteral("Apply"), this);
    auto *reset = new QPushButton(QStringLiteral("Reset"), this);
    auto *save = new QPushButton(QStringLiteral("Save .cal"), this);
    auto *load = new QPushButton(QStringLiteral("Load .cal"), this);
    actions->addWidget(apply);
    actions->addWidget(reset);
    actions->addWidget(save);
    actions->addWidget(load);
    layout->addLayout(actions);

    auto *close = new QDialogButtonBox(QDialogButtonBox::Close, this);
    layout->addWidget(close);
    connect(close, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(apply, &QPushButton::clicked, this, &CalibrationDialog::applyCalibration);
    connect(reset, &QPushButton::clicked, this, &CalibrationDialog::resetCalibration);
    connect(save, &QPushButton::clicked, this, &CalibrationDialog::saveCal);
    connect(load, &QPushButton::clicked, this, &CalibrationDialog::loadCal);
    if (controller_ != nullptr) {
        connect(controller_, &VnaController::calibrationChanged, this, &CalibrationDialog::refresh);
    }
    refresh();
}

void CalibrationDialog::refresh()
{
    if (controller_ == nullptr) {
        return;
    }
    status_label_->setText(controller_->calibrationSummary());
    const Calibration &cal = controller_->workingCalibration();
    const std::pair<CalibrationStandard, QString> names[] = {
        {CalibrationStandard::Short, QStringLiteral("short")},
        {CalibrationStandard::Open, QStringLiteral("open")},
        {CalibrationStandard::Load, QStringLiteral("load")},
        {CalibrationStandard::Isolation, QStringLiteral("isolation")},
        {CalibrationStandard::Through, QStringLiteral("through")},
        {CalibrationStandard::ThruReflection, QStringLiteral("thrurefl")},
    };
    for (const auto &entry : names) {
        const int count = cal.dataSize(entry.second);
        standard_labels_[entry.first]->setText(
            count > 0 ? QStringLiteral("Set (%1 points)").arg(count) : QStringLiteral("Uncalibrated"));
    }
}

void CalibrationDialog::showError(const QString &message)
{
    error_label_->setText(message);
}

void CalibrationDialog::capture(CalibrationStandard standard)
{
    QString error;
    if (!controller_->captureStandard(standard, &error)) {
        showError(error);
        return;
    }
    error_label_->clear();
    refresh();
}

void CalibrationDialog::loadStandard(CalibrationStandard standard)
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Load calibration standard"), {},
        QStringLiteral("Touchstone (*.s1p *.s2p);;All files (*)"));
    if (path.isEmpty()) {
        return;
    }
    QString error;
    if (!controller_->loadStandardTouchstone(standard, path, &error)) {
        showError(error);
        return;
    }
    error_label_->clear();
    refresh();
}

void CalibrationDialog::applyParameters()
{
    Calibration &cal = controller_->workingCalibration();
    cal.cal_element.short_is_ideal = ideal_short_->isChecked();
    cal.cal_element.open_is_ideal = ideal_open_->isChecked();
    cal.cal_element.load_is_ideal = ideal_load_->isChecked();
    cal.cal_element.short_state =
        ideal_short_->isChecked() ? QStringLiteral("IDEAL") : QStringLiteral("PARAMS");
    cal.cal_element.open_state =
        ideal_open_->isChecked() ? QStringLiteral("IDEAL") : QStringLiteral("PARAMS");
    cal.cal_element.load_state =
        ideal_load_->isChecked() ? QStringLiteral("IDEAL") : QStringLiteral("PARAMS");
    cal.cal_element.short_l0 = parseDouble(short_l0_, cal.cal_element.short_l0);
    cal.cal_element.open_c0 = parseDouble(open_c0_, cal.cal_element.open_c0);
    cal.cal_element.load_r = parseDouble(load_r_, cal.cal_element.load_r);
    cal.cal_element.short_length = parseDouble(short_delay_, cal.cal_element.short_length);
    cal.cal_element.open_length = parseDouble(open_delay_, cal.cal_element.open_length);
    cal.cal_element.load_length = parseDouble(load_delay_, cal.cal_element.load_length);
}

void CalibrationDialog::applyCalibration()
{
    applyParameters();
    QString error;
    if (!controller_->applyCalibration(&error)) {
        showError(error);
        return;
    }
    error_label_->clear();
    refresh();
}

void CalibrationDialog::resetCalibration()
{
    controller_->resetCalibration();
    error_label_->clear();
    refresh();
}

void CalibrationDialog::saveCal()
{
    applyParameters();
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save calibration"), {},
                                                      QStringLiteral("Calibration (*.cal)"));
    if (path.isEmpty()) {
        return;
    }
    QString error;
    if (!controller_->saveCalibration(path, &error)) {
        showError(error);
    }
}

void CalibrationDialog::loadCal()
{
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Load calibration"), {},
                                                      QStringLiteral("Calibration (*.cal)"));
    if (path.isEmpty()) {
        return;
    }
    QString error;
    if (!controller_->loadCalibration(path, &error)) {
        showError(error);
        return;
    }
    error_label_->clear();
    refresh();
}

}  // namespace nanovna
