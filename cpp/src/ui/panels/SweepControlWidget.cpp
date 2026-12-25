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

#include "ui/panels/SweepControlWidget.hpp"

#include "core/Formatting.hpp"
#include "session/VnaController.hpp"

#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace nanovna {
namespace {

void setFreqEdit(QLineEdit *edit, std::int64_t freq_hz)
{
    edit->setText(formatFrequencyInputs(static_cast<double>(freq_hz)));
}

std::int64_t readFreqEdit(const QLineEdit *edit)
{
    return parseFrequency(edit->text());
}

}  // namespace

SweepControlWidget::SweepControlWidget(VnaController *controller, QWidget *parent)
    : QGroupBox(QStringLiteral("Sweep control"), parent)
    , controller_(controller)
{
    auto *layout = new QVBoxLayout(this);
    auto *form = new QFormLayout();
    start_edit_ = new QLineEdit(this);
    stop_edit_ = new QLineEdit(this);
    center_edit_ = new QLineEdit(this);
    span_edit_ = new QLineEdit(this);
    setFreqEdit(start_edit_, 3600000);
    setFreqEdit(stop_edit_, 30000000);
    form->addRow(QStringLiteral("Start"), start_edit_);
    form->addRow(QStringLiteral("Stop"), stop_edit_);
    form->addRow(QStringLiteral("Center"), center_edit_);
    form->addRow(QStringLiteral("Span"), span_edit_);
    segments_spin_ = new QSpinBox(this);
    segments_spin_->setRange(1, 64);
    segments_spin_->setValue(1);
    form->addRow(QStringLiteral("Segments"), segments_spin_);
    mode_combo_ = new QComboBox(this);
    mode_combo_->addItem(QStringLiteral("Single"), static_cast<int>(SweepMode::Single));
    mode_combo_->addItem(QStringLiteral("Continuous"), static_cast<int>(SweepMode::Continuous));
    mode_combo_->addItem(QStringLiteral("Averaged"), static_cast<int>(SweepMode::Average));
    form->addRow(QStringLiteral("Mode"), mode_combo_);
    averages_spin_ = new QSpinBox(this);
    averages_spin_->setRange(1, 64);
    averages_spin_->setValue(3);
    truncates_spin_ = new QSpinBox(this);
    truncates_spin_->setRange(0, 32);
    form->addRow(QStringLiteral("Averages"), averages_spin_);
    form->addRow(QStringLiteral("Truncates"), truncates_spin_);
    layout->addLayout(form);

    progress_ = new QProgressBar(this);
    progress_->setRange(0, 100);
    layout->addWidget(progress_);

    auto *buttons = new QHBoxLayout();
    sweep_button_ = new QPushButton(QStringLiteral("Sweep"), this);
    stop_button_ = new QPushButton(QStringLiteral("Stop"), this);
    buttons->addWidget(sweep_button_);
    buttons->addWidget(stop_button_);
    layout->addLayout(buttons);

    freeze_button_ = new QPushButton(QStringLiteral("Freeze / Pause"), this);
    freeze_button_->setCheckable(true);
    freeze_button_->setMinimumHeight(36);
    freeze_button_->setStyleSheet(
        QStringLiteral("QPushButton { font-weight: 700; } QPushButton:checked { background: #c62828; color: white; }"));
    layout->addWidget(freeze_button_);

    connect(start_edit_, &QLineEdit::editingFinished, this, &SweepControlWidget::syncFromStartStop);
    connect(stop_edit_, &QLineEdit::editingFinished, this, &SweepControlWidget::syncFromStartStop);
    connect(center_edit_, &QLineEdit::editingFinished, this, &SweepControlWidget::syncFromCenterSpan);
    connect(span_edit_, &QLineEdit::editingFinished, this, &SweepControlWidget::syncFromCenterSpan);
    connect(sweep_button_, &QPushButton::clicked, this, &SweepControlWidget::startSweep);
    connect(stop_button_, &QPushButton::clicked, this, [this]() {
        if (controller_ != nullptr) {
            controller_->stopSweep();
        }
    });
    connect(freeze_button_, &QPushButton::toggled, this, [this](bool checked) {
        if (controller_ == nullptr) {
            return;
        }
        controller_->setFrozen(checked);
        controller_->setPaused(checked);
        freeze_button_->setText(checked ? QStringLiteral("Resume") : QStringLiteral("Freeze / Pause"));
    });
    syncFromStartStop();
    if (controller_ != nullptr) {
        connect(controller_, &VnaController::progressChanged, this, [this](double percent) {
            progress_->setValue(static_cast<int>(percent));
        });
        connect(controller_, &VnaController::connectionChanged, this, [this](bool) { updateButtons(); });
        connect(controller_, &VnaController::sweepStarted, this, &SweepControlWidget::updateButtons);
        connect(controller_, &VnaController::sweepFinished, this, &SweepControlWidget::updateButtons);
        connect(controller_, &VnaController::freezeChanged, this, [this](bool frozen) {
            freeze_button_->blockSignals(true);
            freeze_button_->setChecked(frozen);
            freeze_button_->setText(frozen ? QStringLiteral("Resume")
                                           : QStringLiteral("Freeze / Pause"));
            freeze_button_->blockSignals(false);
        });
    }
    updateButtons();
}

SweepRange SweepControlWidget::currentRange() const
{
    return SweepRange::fromStartStop(readFreqEdit(start_edit_), readFreqEdit(stop_edit_));
}

void SweepControlWidget::syncFromStartStop()
{
    if (syncing_) {
        return;
    }
    syncing_ = true;
    const SweepRange range = SweepRange::fromStartStop(readFreqEdit(start_edit_), readFreqEdit(stop_edit_));
    setFreqEdit(start_edit_, range.start_hz);
    setFreqEdit(stop_edit_, range.stop_hz);
    setFreqEdit(center_edit_, range.centerHz());
    setFreqEdit(span_edit_, range.spanHz());
    applyRangeToController();
    syncing_ = false;
}

void SweepControlWidget::syncFromCenterSpan()
{
    if (syncing_) {
        return;
    }
    syncing_ = true;
    const SweepRange range =
        SweepRange::fromCenterSpan(readFreqEdit(center_edit_), readFreqEdit(span_edit_));
    setFreqEdit(start_edit_, range.start_hz);
    setFreqEdit(stop_edit_, range.stop_hz);
    setFreqEdit(center_edit_, range.centerHz());
    setFreqEdit(span_edit_, range.spanHz());
    applyRangeToController();
    syncing_ = false;
}

void SweepControlWidget::applyRangeToController()
{
    if (controller_ == nullptr) {
        return;
    }
    if (segments_spin_ == nullptr || mode_combo_ == nullptr || averages_spin_ == nullptr
        || truncates_spin_ == nullptr) {
        return;
    }
    const SweepRange range = currentRange();
    const int points = controller_->isConnected() ? controller_->deviceInfo().datapoints : 101;
    controller_->setSweepRange(range.start_hz, range.stop_hz, segments_spin_->value(), points);
    controller_->setSweepMode(static_cast<SweepMode>(mode_combo_->currentData().toInt()),
                              averages_spin_->value(), truncates_spin_->value());
}

void SweepControlWidget::startSweep()
{
    applyRangeToController();
    if (controller_ != nullptr) {
        controller_->startSweep();
    }
}

void SweepControlWidget::updateButtons()
{
    const bool connected = controller_ != nullptr && controller_->isConnected();
    sweep_button_->setEnabled(connected);
}

void SweepControlWidget::refresh()
{
    updateButtons();
}

}  // namespace nanovna
