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
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <cstdlib>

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
    form_ = new QFormLayout();
    auto *form = form_;
    start_edit_ = new QLineEdit(this);
    start_edit_->setObjectName(QStringLiteral("sweepStart"));
    start_edit_->setToolTip(QStringLiteral(
        "Sweep start frequency, for example 3.6 MHz. Prefixes are case-strict: k kilo, M mega, G giga, m milli. Other prefix letters are rejected. Unlike the Python app, m is milli, not mega. Use k, not K."));
    stop_edit_ = new QLineEdit(this);
    stop_edit_->setObjectName(QStringLiteral("sweepStop"));
    stop_edit_->setToolTip(QStringLiteral(
        "Sweep stop frequency, for example 30 MHz. Prefixes are case-strict: k kilo, M mega, G giga, m milli. Other prefix letters are rejected. Unlike the Python app, m is milli, not mega. Use k, not K."));
    center_edit_ = new QLineEdit(this);
    center_edit_->setObjectName(QStringLiteral("sweepCenter"));
    center_edit_->setToolTip(QStringLiteral(
        "Sweep center frequency. Prefixes are case-strict: k kilo, M mega, G giga, m milli. Other prefix letters are rejected. Use k, not K."));
    span_edit_ = new QLineEdit(this);
    span_edit_->setObjectName(QStringLiteral("sweepSpan"));
    span_edit_->setToolTip(QStringLiteral(
        "Sweep span from start to stop. Prefixes are case-strict: k kilo, M mega, G giga, m milli. Other prefix letters are rejected. Use k, not K."));
    setFreqEdit(start_edit_, 3600000);
    setFreqEdit(stop_edit_, 30000000);
    form->addRow(QStringLiteral("Start"), start_edit_);
    form->addRow(QStringLiteral("Stop"), stop_edit_);
    form->addRow(QStringLiteral("Center"), center_edit_);
    form->addRow(QStringLiteral("Span"), span_edit_);
    segments_spin_ = new QSpinBox(this);
    segments_spin_->setObjectName(QStringLiteral("sweepSegments"));
    segments_spin_->setToolTip(QStringLiteral("Number of sweep segments to stitch together"));
    segments_spin_->setRange(1, 64);
    segments_spin_->setValue(1);
    form->addRow(QStringLiteral("Segments"), segments_spin_);
    total_points_label_ = new QLabel(this);
    total_points_label_->setObjectName(QStringLiteral("sweepTotalPoints"));
    total_points_label_->setToolTip(
        QStringLiteral("Total sweep points: Points/Seg × Segments"));
    form->addRow(QStringLiteral("Total"), total_points_label_);
    total_points_label_->setText(QStringLiteral("101 pts"));
    mode_combo_ = new QComboBox(this);
    mode_combo_->setObjectName(QStringLiteral("sweepMode"));
    mode_combo_->setToolTip(QStringLiteral("Single, continuous, or averaged sweep mode"));
    mode_combo_->addItem(QStringLiteral("Single"), static_cast<int>(SweepMode::Single));
    mode_combo_->addItem(QStringLiteral("Continuous"), static_cast<int>(SweepMode::Continuous));
    mode_combo_->addItem(QStringLiteral("Averaged"), static_cast<int>(SweepMode::Average));
    form->addRow(QStringLiteral("Mode"), mode_combo_);
    combine_combo_ = new QComboBox(this);
    combine_combo_->setObjectName(QStringLiteral("sweepCombineMode"));
    combine_combo_->setToolTip(QStringLiteral(
        "How repeated sweeps are combined at each frequency: Mean, Trimmed Mean, or Median"));
    combine_combo_->addItem(QStringLiteral("Mean"), static_cast<int>(AverageCombineMode::Mean));
    combine_combo_->addItem(QStringLiteral("Trimmed Mean"),
                            static_cast<int>(AverageCombineMode::TrimmedMean));
    combine_combo_->addItem(QStringLiteral("Median"), static_cast<int>(AverageCombineMode::Median));
    averages_spin_ = new QSpinBox(this);
    averages_spin_->setObjectName(QStringLiteral("sweepAverages"));
    averages_spin_->setToolTip(QStringLiteral("Number of sweeps to combine at each frequency"));
    averages_spin_->setRange(kAverageCountMin, kAverageCountMax);
    averages_spin_->setKeyboardTracking(false);
    averages_spin_->setValue(3);
    auto *averages_row = new QWidget(this);
    auto *averages_layout = new QHBoxLayout(averages_row);
    averages_layout->setContentsMargins(0, 0, 0, 0);
    averages_layout->addWidget(combine_combo_, 1);
    averages_layout->addWidget(averages_spin_);
    truncates_spin_ = new QSpinBox(this);
    truncates_spin_->setObjectName(QStringLiteral("sweepTruncates"));
    truncates_spin_->setToolTip(
        QStringLiteral("Discard this many values furthest from the average at each frequency"));
    truncates_spin_->setRange(0, 32);
    form->addRow(QStringLiteral("Averages"), averages_row);
    form->addRow(QStringLiteral("Truncates"), truncates_spin_);
    layout->addLayout(form);

    progress_ = new QProgressBar(this);
    progress_->setRange(0, 100);
    layout->addWidget(progress_);

    auto *buttons = new QHBoxLayout();
    sweep_button_ = new QPushButton(QStringLiteral("Sweep"), this);
    sweep_button_->setObjectName(QStringLiteral("sweepStartButton"));
    sweep_button_->setToolTip(QStringLiteral("Start a sweep (F5 runs a single sweep)"));
    stop_button_ = new QPushButton(QStringLiteral("Stop"), this);
    stop_button_->setObjectName(QStringLiteral("sweepStopButton"));
    stop_button_->setToolTip(QStringLiteral("Stop the current sweep (Esc)"));
    buttons->addWidget(sweep_button_);
    buttons->addWidget(stop_button_);
    layout->addLayout(buttons);

    freeze_button_ = new QPushButton(QStringLiteral("Freeze / Pause"), this);
    freeze_button_->setObjectName(QStringLiteral("sweepFreeze"));
    freeze_button_->setToolTip(QStringLiteral(
        "Pause sweep and display updates, or resume them (Space; works when a chart or non-input widget has focus)"));
    freeze_button_->setCheckable(true);
    freeze_button_->setMinimumHeight(36);
    freeze_button_->setStyleSheet(
        QStringLiteral("QPushButton { font-weight: 700; } QPushButton:checked { background: #c62828; color: white; }"));
    layout->addWidget(freeze_button_);
    validation_label_ = new QLabel(this);
    validation_label_->setStyleSheet(QStringLiteral("color: #c62828;"));
    validation_label_->setWordWrap(true);
    layout->addWidget(validation_label_);

    connect(start_edit_, &QLineEdit::editingFinished, this, &SweepControlWidget::syncFromStartStop);
    connect(stop_edit_, &QLineEdit::editingFinished, this, &SweepControlWidget::syncFromStartStop);
    connect(center_edit_, &QLineEdit::editingFinished, this, &SweepControlWidget::syncFromCenterSpan);
    connect(span_edit_, &QLineEdit::editingFinished, this, &SweepControlWidget::syncFromCenterSpan);
    connect(sweep_button_, &QPushButton::clicked, this, &SweepControlWidget::startSweep);
    connect(stop_button_, &QPushButton::clicked, this, &SweepControlWidget::stopSweep);
    connect(segments_spin_, &QSpinBox::valueChanged, this, [this](int) {
        updateTotalPoints();
        applyRangeToController();
    });
    connect(mode_combo_, &QComboBox::currentIndexChanged, this, [this](int) {
        if (currentSweepMode() == SweepMode::Single && controller_ != nullptr
            && controller_->isSweeping()) {
            controller_->stopSweep();
        }
        updateFreezeVisibility();
        applyRangeToController();
    });
    connect(combine_combo_, &QComboBox::currentIndexChanged, this, [this](int) {
        applyCombineModeUi();
        applyRangeToController();
    });
    connect(averages_spin_, &QSpinBox::valueChanged, this, [this](int) {
        snapAveragesSpin();
        applyCombineModeUi();
        applyRangeToController();
    });
    connect(averages_spin_, &QSpinBox::editingFinished, this, [this]() {
        snapAveragesSpin();
        applyCombineModeUi();
        applyRangeToController();
    });
    connect(truncates_spin_, &QSpinBox::valueChanged, this, [this](int) { applyRangeToController(); });
    connect(freeze_button_, &QPushButton::toggled, this, [this](bool checked) {
        if (controller_ == nullptr) {
            return;
        }
        controller_->setFrozen(checked);
        controller_->setPaused(checked);
        freeze_button_->setText(checked ? QStringLiteral("Resume") : QStringLiteral("Freeze / Pause"));
    });
    applyCombineModeUi();
    updateTotalPoints();
    updateFreezeVisibility();
    syncFromStartStop();
    if (controller_ != nullptr) {
        connect(controller_, &VnaController::progressChanged, this, [this](double percent) {
            progress_->setValue(static_cast<int>(percent));
        });
        connect(controller_, &VnaController::connectionChanged, this, [this](bool) {
            updateButtons();
            revalidateAgainstDevice();
        });
        connect(controller_, &VnaController::deviceInfoChanged, this,
                [this]() { revalidateAgainstDevice(); });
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

SweepControlWidget::~SweepControlWidget()
{
    const auto disconnect_widget = [this](QObject *object) {
        if (object != nullptr) {
            disconnect(object, nullptr, this, nullptr);
        }
    };
    disconnect_widget(start_edit_);
    disconnect_widget(stop_edit_);
    disconnect_widget(center_edit_);
    disconnect_widget(span_edit_);
    disconnect_widget(segments_spin_);
    disconnect_widget(mode_combo_);
    disconnect_widget(combine_combo_);
    disconnect_widget(averages_spin_);
    disconnect_widget(truncates_spin_);
    disconnect_widget(sweep_button_);
    disconnect_widget(stop_button_);
    disconnect_widget(freeze_button_);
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
    const std::int64_t min_hz =
        controller_ != nullptr && controller_->isConnected() ? controller_->deviceInfo().min_freq_hz : 1;
    const std::int64_t max_hz =
        controller_ != nullptr && controller_->isConnected() ? controller_->deviceInfo().max_freq_hz : 0;
    const SweepRangeParse parsed =
        parseStartStopText(start_edit_->text(), stop_edit_->text(), min_hz, max_hz);
    if (!parsed.ok) {
        validation_label_->setText(parsed.error);
        start_edit_->setStyleSheet(QStringLiteral("QLineEdit { color: #c62828; }"));
        stop_edit_->setStyleSheet(QStringLiteral("QLineEdit { color: #c62828; }"));
        return;
    }
    syncing_ = true;
    last_valid_range_ = parsed.range;
    validation_label_->clear();
    start_edit_->setStyleSheet(QString());
    stop_edit_->setStyleSheet(QString());
    setFreqEdit(start_edit_, parsed.range.start_hz);
    setFreqEdit(stop_edit_, parsed.range.stop_hz);
    setFreqEdit(center_edit_, parsed.range.centerHz());
    setFreqEdit(span_edit_, parsed.range.spanHz());
    applyRangeToController();
    syncing_ = false;
}

void SweepControlWidget::syncFromCenterSpan()
{
    if (syncing_) {
        return;
    }
    const std::int64_t min_hz =
        controller_ != nullptr && controller_->isConnected() ? controller_->deviceInfo().min_freq_hz : 1;
    const std::int64_t max_hz =
        controller_ != nullptr && controller_->isConnected() ? controller_->deviceInfo().max_freq_hz : 0;
    const SweepRangeParse parsed =
        parseCenterSpanText(center_edit_->text(), span_edit_->text(), min_hz, max_hz);
    if (!parsed.ok) {
        validation_label_->setText(parsed.error);
        center_edit_->setStyleSheet(QStringLiteral("QLineEdit { color: #c62828; }"));
        span_edit_->setStyleSheet(QStringLiteral("QLineEdit { color: #c62828; }"));
        return;
    }
    syncing_ = true;
    last_valid_range_ = parsed.range;
    validation_label_->clear();
    center_edit_->setStyleSheet(QString());
    span_edit_->setStyleSheet(QString());
    setFreqEdit(start_edit_, parsed.range.start_hz);
    setFreqEdit(stop_edit_, parsed.range.stop_hz);
    setFreqEdit(center_edit_, parsed.range.centerHz());
    setFreqEdit(span_edit_, parsed.range.spanHz());
    applyRangeToController();
    syncing_ = false;
}

void SweepControlWidget::revalidateAgainstDevice()
{
    if (syncing_ || start_edit_ == nullptr || stop_edit_ == nullptr || validation_label_ == nullptr) {
        return;
    }
    const bool connected = controller_ != nullptr && controller_->isConnected();
    const std::int64_t min_hz =
        connected ? controller_->deviceInfo().min_freq_hz : 1;
    const std::int64_t max_hz =
        connected ? controller_->deviceInfo().max_freq_hz : 0;
    if (connected == validated_connected_ && min_hz == validated_min_hz_ && max_hz == validated_max_hz_) {
        return;
    }
    validated_connected_ = connected;
    validated_min_hz_ = min_hz;
    validated_max_hz_ = max_hz;

    const bool editing_frequency =
        start_edit_->hasFocus() || stop_edit_->hasFocus()
        || (center_edit_ != nullptr && center_edit_->hasFocus())
        || (span_edit_ != nullptr && span_edit_->hasFocus());
    if (editing_frequency) {
        return;
    }
    const bool center_span_error =
        (center_edit_ != nullptr
         && center_edit_->styleSheet().contains(QLatin1String("c62828")))
        || (span_edit_ != nullptr && span_edit_->styleSheet().contains(QLatin1String("c62828")));
    if (center_span_error) {
        return;
    }

    const SweepRange committed =
        last_valid_range_.spanHz() > 0 ? last_valid_range_ : currentRange();
    if (committed.start_hz < std::max(min_hz, std::int64_t{1})
        || (max_hz > 0 && committed.stop_hz > max_hz)) {
        validation_label_->setText(committed.stop_hz > max_hz && max_hz > 0
                                       ? QStringLiteral("Stop frequency is above the device maximum")
                                       : QStringLiteral("Start frequency is below the device minimum"));
        start_edit_->setStyleSheet(QStringLiteral("QLineEdit { color: #c62828; }"));
        stop_edit_->setStyleSheet(QStringLiteral("QLineEdit { color: #c62828; }"));
        return;
    }
    if (start_edit_->styleSheet().contains(QLatin1String("c62828"))
        || stop_edit_->styleSheet().contains(QLatin1String("c62828"))) {
        validation_label_->clear();
        start_edit_->setStyleSheet(QString());
        stop_edit_->setStyleSheet(QString());
    }
}

void SweepControlWidget::applyRangeToController()
{
    if (controller_ == nullptr) {
        return;
    }
    if (segments_spin_ == nullptr || mode_combo_ == nullptr || averages_spin_ == nullptr
        || truncates_spin_ == nullptr || combine_combo_ == nullptr) {
        return;
    }
    snapAveragesSpin();
    const SweepRange range = last_valid_range_.spanHz() > 0 ? last_valid_range_ : currentRange();
    int points = points_per_seg_ > 0 ? points_per_seg_ : controller_->sweepSettings().points();
    if (controller_->isConnected()) {
        const DeviceInfo &info = controller_->deviceInfo();
        if (!info.valid_datapoints.empty()) {
            points = snapDatapointCount(points, info.valid_datapoints);
        } else if (info.datapoints > 0 && points <= 0) {
            points = info.datapoints;
        }
    }
    points_per_seg_ = std::max(points, 1);
    updateTotalPoints();
    controller_->setSweepRange(range.start_hz, range.stop_hz, segments_spin_->value(), points);
    controller_->setSweepMode(currentSweepMode(), averages_spin_->value(), truncates_spin_->value());
    controller_->setAverageCombineMode(currentCombineMode());
}

void SweepControlWidget::startSweep()
{
    syncFromStartStop();
    if (!validation_label_->text().isEmpty()) {
        return;
    }
    applyRangeToController();
    if (controller_ != nullptr) {
        controller_->applyPendingDeviceSettings();
        controller_->startSweep();
    }
}

void SweepControlWidget::startSingleSweep()
{
    syncFromStartStop();
    if (!validation_label_->text().isEmpty()) {
        return;
    }
    applyRangeToController();
    if (controller_ != nullptr) {
        controller_->setSweepMode(SweepMode::Single, averages_spin_->value(), truncates_spin_->value());
        controller_->setAverageCombineMode(currentCombineMode());
        controller_->applyPendingDeviceSettings();
        controller_->startSweep();
    }
}

void SweepControlWidget::stopSweep()
{
    if (controller_ != nullptr) {
        controller_->stopSweep();
    }
}

void SweepControlWidget::toggleFreezePause()
{
    if (freeze_button_ == nullptr || currentSweepMode() == SweepMode::Single) {
        return;
    }
    freeze_button_->toggle();
}

void SweepControlWidget::applyPersisted(const PersistedSweepSettings &settings)
{
    syncing_ = true;
    setFreqEdit(start_edit_, settings.start_hz);
    setFreqEdit(stop_edit_, settings.stop_hz);
    segments_spin_->setValue(settings.segments);
    const int mode_index = mode_combo_->findData(static_cast<int>(settings.mode));
    if (mode_index >= 0) {
        mode_combo_->setCurrentIndex(mode_index);
    }
    const int combine_index = combine_combo_->findData(static_cast<int>(settings.combine_mode));
    if (combine_index >= 0) {
        combine_combo_->setCurrentIndex(combine_index);
    } else {
        combine_combo_->setCurrentIndex(0);
    }
    averages_spin_->setValue(settings.avg_count);
    truncates_spin_->setValue(settings.trunc_count);
    setPointsPerSeg(settings.points);
    applyCombineModeUi();
    updateTotalPoints();
    updateFreezeVisibility();
    syncing_ = false;
    syncFromStartStop();
}

PersistedSweepSettings SweepControlWidget::persistedSettings() const
{
    PersistedSweepSettings settings;
    const SweepRange range = last_valid_range_.spanHz() > 0 ? last_valid_range_ : currentRange();
    settings.start_hz = range.start_hz;
    settings.stop_hz = range.stop_hz;
    settings.segments = segments_spin_->value();
    settings.mode = static_cast<SweepMode>(mode_combo_->currentData().toInt());
    settings.avg_count = averages_spin_->value();
    settings.trunc_count = truncates_spin_->value();
    settings.combine_mode = currentCombineMode();
    settings.points = points_per_seg_;
    if (controller_ != nullptr) {
        settings.points = controller_->sweepSettings().points();
    }
    return settings;
}

void SweepControlWidget::updateButtons()
{
    const bool connected = controller_ != nullptr && controller_->isConnected();
    sweep_button_->setEnabled(connected);
}

void SweepControlWidget::refresh()
{
    updateButtons();
    updateTotalPoints();
    updateFreezeVisibility();
}

void SweepControlWidget::setPointsPerSeg(int points)
{
    int snapped = std::max(points, 1);
    if (controller_ != nullptr && controller_->isConnected()) {
        snapped = snapDatapointCount(snapped, controller_->deviceInfo().valid_datapoints);
    }
    points_per_seg_ = std::max(snapped, 1);
    updateTotalPoints();
}

int SweepControlWidget::totalPoints() const noexcept
{
    const int segments = segments_spin_ != nullptr ? segments_spin_->value() : 1;
    return points_per_seg_ * std::max(segments, 1);
}

void SweepControlWidget::updateTotalPoints()
{
    if (total_points_label_ == nullptr) {
        return;
    }
    total_points_label_->setText(QStringLiteral("%1 pts").arg(totalPoints()));
}

AverageCombineMode SweepControlWidget::currentCombineMode() const
{
    if (combine_combo_ == nullptr) {
        return AverageCombineMode::Mean;
    }
    return averageCombineModeFromInt(combine_combo_->currentData().toInt());
}

SweepMode SweepControlWidget::currentSweepMode() const
{
    if (mode_combo_ == nullptr) {
        return SweepMode::Single;
    }
    return static_cast<SweepMode>(mode_combo_->currentData().toInt());
}

void SweepControlWidget::snapAveragesSpin()
{
    if (averages_spin_ == nullptr || snapping_averages_) {
        return;
    }
    const int snapped = snapAverageCount(currentCombineMode(), averages_spin_->value());
    if (snapped == averages_spin_->value()) {
        return;
    }
    snapping_averages_ = true;
    averages_spin_->setValue(snapped);
    snapping_averages_ = false;
}

void SweepControlWidget::applyCombineModeUi()
{
    if (averages_spin_ == nullptr || truncates_spin_ == nullptr || form_ == nullptr) {
        return;
    }
    const AverageCombineMode mode = currentCombineMode();
    const QSignalBlocker averages_blocker(averages_spin_);
    const QSignalBlocker truncates_blocker(truncates_spin_);
    averages_spin_->setRange(averageCountMin(mode), averageCountMax(mode));
    averages_spin_->setSingleStep(averageCountStep(mode));
    averages_spin_->setValue(snapAverageCount(mode, averages_spin_->value()));
    if (mode == AverageCombineMode::Median) {
        averages_spin_->setToolTip(
            QStringLiteral("Odd sweep count (3, 5, 7, …) for a component-wise median"));
    } else if (mode == AverageCombineMode::TrimmedMean) {
        averages_spin_->setToolTip(
            QStringLiteral("At least 3 sweeps so Trimmed Mean can drop outliers"));
    } else {
        averages_spin_->setToolTip(QStringLiteral("Number of sweeps to combine at each frequency"));
    }
    const bool trimmed = mode == AverageCombineMode::TrimmedMean;
    form_->setRowVisible(truncates_spin_, trimmed);
    if (trimmed) {
        truncates_spin_->setRange(1, std::min(kTruncateCountMax, averages_spin_->value() - 1));
        truncates_spin_->setValue(
            snapTruncateCount(mode, averages_spin_->value(), truncates_spin_->value()));
    }
}

void SweepControlWidget::clearFreezePause()
{
    if (freeze_button_ != nullptr) {
        const QSignalBlocker blocker(freeze_button_);
        freeze_button_->setChecked(false);
        freeze_button_->setText(QStringLiteral("Freeze / Pause"));
    }
    if (controller_ != nullptr) {
        controller_->setFrozen(false);
        controller_->setPaused(false);
    }
}

void SweepControlWidget::updateFreezeVisibility()
{
    if (freeze_button_ == nullptr) {
        return;
    }
    const bool show_freeze = currentSweepMode() != SweepMode::Single;
    if (!show_freeze
        && (freeze_button_->isChecked()
            || (controller_ != nullptr && (controller_->isFrozen() || controller_->isPaused())))) {
        clearFreezePause();
    }
    freeze_button_->setVisible(show_freeze);
}

}  // namespace nanovna
