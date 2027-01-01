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

#include "ui/FileExtension.hpp"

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
    error_label_->setObjectName(QStringLiteral("calError"));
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
        capture_btn->setObjectName(QStringLiteral("calCapture_%1").arg(standardTitle(standard)));
        capture_btn->setToolTip(
            QStringLiteral("Capture the current sweep as the %1 standard").arg(standardTitle(standard)));
        auto *load_btn = new QPushButton(QStringLiteral("Load file"), steps);
        load_btn->setObjectName(QStringLiteral("calLoad_%1").arg(standardTitle(standard)));
        load_btn->setToolTip(
            QStringLiteral("Load a Touchstone file as the %1 standard").arg(standardTitle(standard)));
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
    ideal_short_->setObjectName(QStringLiteral("calIdealShort"));
    ideal_open_->setObjectName(QStringLiteral("calIdealOpen"));
    ideal_load_->setObjectName(QStringLiteral("calIdealLoad"));
    ideal_short_->setToolTip(QStringLiteral("Treat the short standard as ideal"));
    ideal_open_->setToolTip(QStringLiteral("Treat the open standard as ideal"));
    ideal_load_->setToolTip(QStringLiteral("Treat the load standard as ideal"));
    short_l0_ = new QLineEdit(QStringLiteral("5.7e-12"), params);
    short_l1_ = new QLineEdit(QStringLiteral("-8.96e-20"), params);
    short_l2_ = new QLineEdit(QStringLiteral("-1.1e-29"), params);
    short_l3_ = new QLineEdit(QStringLiteral("-4.12e-37"), params);
    open_c0_ = new QLineEdit(QStringLiteral("2.1e-14"), params);
    open_c1_ = new QLineEdit(QStringLiteral("5.67e-23"), params);
    open_c2_ = new QLineEdit(QStringLiteral("-2.39e-31"), params);
    open_c3_ = new QLineEdit(QStringLiteral("2.0e-40"), params);
    load_r_ = new QLineEdit(QStringLiteral("50"), params);
    load_l_ = new QLineEdit(QStringLiteral("0"), params);
    load_c_ = new QLineEdit(QStringLiteral("0"), params);
    short_delay_ = new QLineEdit(QStringLiteral("-34.2"), params);
    open_delay_ = new QLineEdit(QStringLiteral("0"), params);
    load_delay_ = new QLineEdit(QStringLiteral("0"), params);
    through_delay_ = new QLineEdit(QStringLiteral("0"), params);
    short_l0_->setToolTip(QStringLiteral("Short inductance L0 in henries"));
    short_l1_->setToolTip(QStringLiteral("Short inductance L1 coefficient"));
    short_l2_->setToolTip(QStringLiteral("Short inductance L2 coefficient"));
    short_l3_->setToolTip(QStringLiteral("Short inductance L3 coefficient"));
    open_c0_->setToolTip(QStringLiteral("Open capacitance C0 in farads"));
    open_c1_->setToolTip(QStringLiteral("Open capacitance C1 coefficient"));
    open_c2_->setToolTip(QStringLiteral("Open capacitance C2 coefficient"));
    open_c3_->setToolTip(QStringLiteral("Open capacitance C3 coefficient"));
    load_r_->setToolTip(QStringLiteral("Load resistance in ohms"));
    load_l_->setToolTip(QStringLiteral("Load inductance in henries"));
    load_c_->setToolTip(QStringLiteral("Load capacitance in farads"));
    short_delay_->setToolTip(QStringLiteral("Short delay in picoseconds"));
    open_delay_->setToolTip(QStringLiteral("Open delay in picoseconds"));
    load_delay_->setToolTip(QStringLiteral("Load delay in picoseconds"));
    through_delay_->setToolTip(QStringLiteral("Through delay in picoseconds"));
    short_l0_->setObjectName(QStringLiteral("calShortL0"));
    short_l1_->setObjectName(QStringLiteral("calShortL1"));
    short_l2_->setObjectName(QStringLiteral("calShortL2"));
    short_l3_->setObjectName(QStringLiteral("calShortL3"));
    open_c0_->setObjectName(QStringLiteral("calOpenC0"));
    open_c1_->setObjectName(QStringLiteral("calOpenC1"));
    open_c2_->setObjectName(QStringLiteral("calOpenC2"));
    open_c3_->setObjectName(QStringLiteral("calOpenC3"));
    load_r_->setObjectName(QStringLiteral("calLoadR"));
    load_l_->setObjectName(QStringLiteral("calLoadL"));
    load_c_->setObjectName(QStringLiteral("calLoadC"));
    short_delay_->setObjectName(QStringLiteral("calShortDelay"));
    open_delay_->setObjectName(QStringLiteral("calOpenDelay"));
    load_delay_->setObjectName(QStringLiteral("calLoadDelay"));
    through_delay_->setObjectName(QStringLiteral("calThroughDelay"));
    form->addRow(ideal_short_);
    form->addRow(QStringLiteral("Short L0 (H)"), short_l0_);
    form->addRow(QStringLiteral("Short L1"), short_l1_);
    form->addRow(QStringLiteral("Short L2"), short_l2_);
    form->addRow(QStringLiteral("Short L3"), short_l3_);
    form->addRow(QStringLiteral("Short delay (ps)"), short_delay_);
    form->addRow(ideal_open_);
    form->addRow(QStringLiteral("Open C0 (F)"), open_c0_);
    form->addRow(QStringLiteral("Open C1"), open_c1_);
    form->addRow(QStringLiteral("Open C2"), open_c2_);
    form->addRow(QStringLiteral("Open C3"), open_c3_);
    form->addRow(QStringLiteral("Open delay (ps)"), open_delay_);
    form->addRow(ideal_load_);
    form->addRow(QStringLiteral("Load R (Ω)"), load_r_);
    form->addRow(QStringLiteral("Load L (H)"), load_l_);
    form->addRow(QStringLiteral("Load C (F)"), load_c_);
    form->addRow(QStringLiteral("Load delay (ps)"), load_delay_);
    form->addRow(QStringLiteral("Through delay (ps)"), through_delay_);
    layout->addWidget(params);

    auto *actions = new QHBoxLayout();
    auto *apply = new QPushButton(QStringLiteral("Apply"), this);
    apply->setObjectName(QStringLiteral("calApply"));
    apply->setToolTip(QStringLiteral("Compute and apply the current calibration. Stop the sweep first."));
    auto *reset = new QPushButton(QStringLiteral("Reset"), this);
    reset->setObjectName(QStringLiteral("calReset"));
    reset->setToolTip(QStringLiteral("Clear captured standards and reset calibration. Stop the sweep first."));
    auto *save = new QPushButton(QStringLiteral("Save .cal"), this);
    save->setObjectName(QStringLiteral("calSave"));
    save->setToolTip(QStringLiteral("Save the current calibration to a .cal file"));
    auto *load = new QPushButton(QStringLiteral("Load .cal"), this);
    load->setObjectName(QStringLiteral("calLoad"));
    load->setToolTip(QStringLiteral("Load a calibration from a .cal file. Stop the sweep first."));
    actions->addWidget(apply);
    actions->addWidget(reset);
    actions->addWidget(save);
    actions->addWidget(load);
    layout->addLayout(actions);

    auto *close = new QDialogButtonBox(QDialogButtonBox::Close, this);
    if (QPushButton *close_btn = close->button(QDialogButtonBox::Close)) {
        close_btn->setToolTip(QStringLiteral("Close the calibration dialog"));
    }
    layout->addWidget(close);
    connect(close, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(apply, &QPushButton::clicked, this, &CalibrationDialog::applyCalibration);
    connect(reset, &QPushButton::clicked, this, &CalibrationDialog::resetCalibration);
    connect(save, &QPushButton::clicked, this, &CalibrationDialog::saveCal);
    connect(load, &QPushButton::clicked, this, &CalibrationDialog::loadCal);
    // QDialog makes every QPushButton auto-default, so Return in a parameter
    // field would otherwise click Capture Short. The Python calibration window
    // is a plain QWidget with no default button. Return still reaches the
    // focused QLineEdit and commits it the same way focus-out does.
    const QList<QPushButton *> buttons = findChildren<QPushButton *>();
    for (QPushButton *button : buttons) {
        button->setAutoDefault(false);
        button->setDefault(false);
    }
    if (controller_ != nullptr) {
        connect(controller_, &VnaController::calibrationChanged, this, &CalibrationDialog::refresh);
        connect(controller_, &VnaController::sweepFinished, this, [this]() {
            error_label_->clear();
        });
    }
    refresh();
    syncFieldsFromCalibration();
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

void CalibrationDialog::syncFieldsFromCalibration()
{
    if (controller_ == nullptr) {
        return;
    }
    const CalElement &el = controller_->workingCalibration().cal_element;
    ideal_short_->setChecked(el.short_state.isEmpty() || el.short_state == QLatin1String("IDEAL")
                             || el.short_is_ideal);
    ideal_open_->setChecked(el.open_state.isEmpty() || el.open_state == QLatin1String("IDEAL")
                            || el.open_is_ideal);
    ideal_load_->setChecked(el.load_state.isEmpty() || el.load_state == QLatin1String("IDEAL")
                            || el.load_is_ideal);
    short_l0_->setText(QString::number(el.short_l0, 'g', 8));
    short_l1_->setText(QString::number(el.short_l1, 'g', 8));
    short_l2_->setText(QString::number(el.short_l2, 'g', 8));
    short_l3_->setText(QString::number(el.short_l3, 'g', 8));
    open_c0_->setText(QString::number(el.open_c0, 'g', 8));
    open_c1_->setText(QString::number(el.open_c1, 'g', 8));
    open_c2_->setText(QString::number(el.open_c2, 'g', 8));
    open_c3_->setText(QString::number(el.open_c3, 'g', 8));
    load_r_->setText(QString::number(el.load_r, 'g', 8));
    load_l_->setText(QString::number(el.load_l, 'g', 8));
    load_c_->setText(QString::number(el.load_c, 'g', 8));
    short_delay_->setText(QString::number(el.short_length * 1.0e12, 'g', 8));
    open_delay_->setText(QString::number(el.open_length * 1.0e12, 'g', 8));
    load_delay_->setText(QString::number(el.load_length * 1.0e12, 'g', 8));
    through_delay_->setText(QString::number(el.through_length * 1.0e12, 'g', 8));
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
    cal.cal_element.short_l1 = parseDouble(short_l1_, cal.cal_element.short_l1);
    cal.cal_element.short_l2 = parseDouble(short_l2_, cal.cal_element.short_l2);
    cal.cal_element.short_l3 = parseDouble(short_l3_, cal.cal_element.short_l3);
    cal.cal_element.open_c0 = parseDouble(open_c0_, cal.cal_element.open_c0);
    cal.cal_element.open_c1 = parseDouble(open_c1_, cal.cal_element.open_c1);
    cal.cal_element.open_c2 = parseDouble(open_c2_, cal.cal_element.open_c2);
    cal.cal_element.open_c3 = parseDouble(open_c3_, cal.cal_element.open_c3);
    cal.cal_element.load_r = parseDouble(load_r_, cal.cal_element.load_r);
    cal.cal_element.load_l = parseDouble(load_l_, cal.cal_element.load_l);
    cal.cal_element.load_c = parseDouble(load_c_, cal.cal_element.load_c);
    cal.cal_element.short_length = parseDouble(short_delay_, cal.cal_element.short_length * 1.0e12) / 1.0e12;
    cal.cal_element.open_length = parseDouble(open_delay_, cal.cal_element.open_length * 1.0e12) / 1.0e12;
    cal.cal_element.load_length = parseDouble(load_delay_, cal.cal_element.load_length * 1.0e12) / 1.0e12;
    cal.cal_element.through_length =
        parseDouble(through_delay_, cal.cal_element.through_length * 1.0e12) / 1.0e12;
    cal.cal_element.through_is_ideal = cal.cal_element.through_length == 0.0;
}

void CalibrationDialog::applyCalibration()
{
    if (controller_ == nullptr) {
        return;
    }
    // Read the sweep state once. A later applyCalibration() can see a sweep
    // that finished in between; applying the typed parameters first keeps a
    // successful Apply from installing the previous standards. A refusal
    // while that remembered sweep was running restores the previous
    // cal_element so the working calibration stays unchanged.
    const bool sweeping = controller_->isSweeping();
    const CalElement previous = controller_->workingCalibration().cal_element;
    applyParameters();
    QString error;
    if (!controller_->applyCalibration(&error)) {
        if (sweeping) {
            controller_->workingCalibration().cal_element = previous;
        }
        showError(error);
        return;
    }
    error_label_->clear();
    refresh();
}

void CalibrationDialog::resetCalibration()
{
    QString error;
    if (!controller_->resetCalibration(&error)) {
        showError(error);
        return;
    }
    error_label_->clear();
    refresh();
    syncFieldsFromCalibration();
}

void CalibrationDialog::saveCal()
{
    const QString path = resolveSaveFilePath(
        this,
        QFileDialog::getSaveFileName(this, QStringLiteral("Save calibration"), {},
                                     QStringLiteral("Calibration (*.cal)")),
        QStringLiteral(".cal"), QStringLiteral("Save calibration"));
    if (path.isEmpty()) {
        return;
    }
    // Keep a copy so a failed write cannot leave typed parameters, filled
    // standard states, or freshly calculated error terms on the working
    // calibration. A successful save still applies the typed fields first,
    // matching the previous on-disk and in-memory result.
    const Calibration previous = controller_->workingCalibration();
    applyParameters();
    QString error;
    if (!controller_->saveCalibration(path, &error)) {
        controller_->workingCalibration() = previous;
        showError(error);
        return;
    }
    error_label_->clear();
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
