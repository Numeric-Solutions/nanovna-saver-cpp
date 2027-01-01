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

#include "ui/panels/MarkerControlWidget.hpp"

#include "core/Formatting.hpp"
#include "session/MarkerSearch.hpp"
#include "session/VnaController.hpp"
#include "ui/charts/MarkerStep.hpp"

#include <QCheckBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QPalette>
#include <QLabel>
#include <QLayoutItem>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <cmath>

namespace nanovna {

MarkerControlWidget::MarkerControlWidget(VnaController *controller, QWidget *parent)
    : QGroupBox(QStringLiteral("Markers"), parent)
    , controller_(controller)
{
    auto *layout = new QVBoxLayout(this);
    rows_layout_ = new QVBoxLayout();
    layout->addLayout(rows_layout_);

    auto *buttons = new QHBoxLayout();
    auto *add = new QPushButton(QStringLiteral("Add"), this);
    auto *remove = new QPushButton(QStringLiteral("Remove"), this);
    auto *style = new QPushButton(QStringLiteral("Marker Style…"), this);
    add->setObjectName(QStringLiteral("markerAdd"));
    add->setToolTip(QStringLiteral("Add a marker at the last marker frequency"));
    remove->setObjectName(QStringLiteral("markerRemove"));
    remove->setToolTip(QStringLiteral("Remove the last marker"));
    style->setObjectName(QStringLiteral("markerStyle"));
    style->setToolTip(QStringLiteral("Edit frequency marker color, shape, and size"));
    buttons->addWidget(add);
    buttons->addWidget(remove);
    buttons->addWidget(style);
    layout->addLayout(buttons);

    auto *peaks = new QHBoxLayout();
    auto *min_s11 = new QPushButton(QStringLiteral("Min S11"), this);
    auto *max_s21 = new QPushButton(QStringLiteral("Max S21"), this);
    auto *min_swr = new QPushButton(QStringLiteral("Min SWR"), this);
    min_s11->setObjectName(QStringLiteral("markerMinS11"));
    min_s11->setToolTip(QStringLiteral("Move the first marker to the S11 minimum"));
    max_s21->setObjectName(QStringLiteral("markerMaxS21"));
    max_s21->setToolTip(QStringLiteral("Move the first marker to the S21 maximum"));
    min_swr->setObjectName(QStringLiteral("markerMinSwr"));
    min_swr->setToolTip(QStringLiteral("Move the first marker to the SWR minimum"));
    peaks->addWidget(min_s11);
    peaks->addWidget(max_s21);
    peaks->addWidget(min_swr);
    layout->addLayout(peaks);

    delta_label_ = new QLabel(QStringLiteral("Δ = M2 − M1"), this);
    delta_label_->setObjectName(QStringLiteral("markerDelta"));
    delta_label_->setWordWrap(true);
    layout->addWidget(delta_label_);

    frequency_error_ = new QLabel(this);
    frequency_error_->setObjectName(QStringLiteral("markerFrequencyError"));
    frequency_error_->setStyleSheet(QStringLiteral("color: #c62828;"));
    frequency_error_->setWordWrap(true);
    layout->addWidget(frequency_error_);

    connect(add, &QPushButton::clicked, this, [this]() {
        if (controller_ == nullptr) {
            return;
        }
        const auto &markers = controller_->markers().markers();
        const std::int64_t freq = markers.empty() ? 10000000 : markers.back().freq_hz;
        controller_->markers().addMarker(freq);
        notifyMarkersChanged();
    });
    connect(remove, &QPushButton::clicked, this, [this]() {
        if (controller_ == nullptr || controller_->markers().markers().empty()) {
            return;
        }
        controller_->markers().removeMarker(controller_->markers().markers().back().id);
        notifyMarkersChanged();
    });
    connect(style, &QPushButton::clicked, this, [this]() { emit markerStyleRequested(); });
    connect(min_s11, &QPushButton::clicked, this, [this]() { snap(0); });
    connect(max_s21, &QPushButton::clicked, this, [this]() { snap(1); });
    connect(min_swr, &QPushButton::clicked, this, [this]() { snap(2); });
    if (controller_ != nullptr) {
        connect(controller_, &VnaController::liveDataChanged, this, &MarkerControlWidget::refresh);
        connect(controller_, &VnaController::markersChanged, this, [this]() {
            syncRows();
            refresh();
        });
    }
    syncRows();
    ensureActiveMarker();
    refresh();
}

void MarkerControlWidget::setActiveMarkerId(int id)
{
    if (controller_ == nullptr) {
        active_marker_id_ = 0;
        return;
    }
    if (!controller_->markers().marker(id).has_value()) {
        ensureActiveMarker();
        return;
    }
    if (active_marker_id_ == id) {
        applyActiveHighlight();
        return;
    }
    active_marker_id_ = id;
    applyActiveHighlight();
    emit activeMarkerChanged(active_marker_id_);
}

bool MarkerControlWidget::nudgeMarkers(int percent, int direction, bool all_enabled)
{
    if (controller_ == nullptr) {
        return false;
    }
    const SweepFrequencySpan span = currentSweepSpan();
    if (!span.valid) {
        return false;
    }
    ensureActiveMarker();
    bool changed = false;
    if (all_enabled) {
        changed = stepEnabledMarkers(&controller_->markers(), span.min_hz, span.max_hz, percent,
                                     direction);
    } else {
        changed = stepActiveMarker(&controller_->markers(), active_marker_id_, span.min_hz, span.max_hz,
                                   percent, direction);
    }
    if (changed) {
        notifyMarkersChanged();
    }
    return changed;
}

bool MarkerControlWidget::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::FocusIn) {
        for (const MarkerRow &row : rows_) {
            if (watched == row.container || watched == row.enable || watched == row.frequency
                || watched == row.readout) {
                setActiveMarkerId(row.id);
                break;
            }
        }
    }
    return QGroupBox::eventFilter(watched, event);
}

void MarkerControlWidget::ensureActiveMarker()
{
    if (controller_ == nullptr) {
        active_marker_id_ = 0;
        return;
    }
    const auto current = controller_->markers().marker(active_marker_id_);
    if (current.has_value() && current->visible) {
        applyActiveHighlight();
        return;
    }
    active_marker_id_ = defaultActiveMarkerId(controller_->markers());
    applyActiveHighlight();
}

void MarkerControlWidget::applyActiveHighlight()
{
    const QColor text = palette().color(QPalette::WindowText);
    const QString active_style =
        QStringLiteral("background-color: rgba(255, 193, 7, 56); color: %1;").arg(text.name());
    for (MarkerRow &row : rows_) {
        if (row.container == nullptr) {
            continue;
        }
        if (row.id == active_marker_id_) {
            row.container->setStyleSheet(active_style);
            if (row.enable != nullptr) {
                row.enable->setStyleSheet(QStringLiteral("color: %1;").arg(text.name()));
            }
            if (row.frequency != nullptr) {
                row.frequency->setStyleSheet(QString());
            }
        } else {
            row.container->setStyleSheet(QString());
            if (row.enable != nullptr) {
                row.enable->setStyleSheet(QString());
            }
        }
    }
}

SweepFrequencySpan MarkerControlWidget::currentSweepSpan() const
{
    if (controller_ == nullptr) {
        return {};
    }
    const SweepSettings settings = controller_->sweepSettings();
    return sweepFrequencySpan(controller_->liveS11(), settings.startHz(), settings.endHz());
}

bool MarkerControlWidget::rowsMatchModel() const
{
    if (controller_ == nullptr) {
        return rows_.empty();
    }
    const auto &markers = controller_->markers().markers();
    if (rows_.size() != markers.size()) {
        return false;
    }
    for (std::size_t i = 0; i < markers.size(); ++i) {
        if (rows_[i].id != markers[i].id || rows_[i].enable == nullptr || rows_[i].frequency == nullptr
            || rows_[i].readout == nullptr) {
            return false;
        }
    }
    return true;
}

MarkerControlWidget::MarkerRow *MarkerControlWidget::rowForId(int id)
{
    for (MarkerRow &row : rows_) {
        if (row.id == id) {
            return &row;
        }
    }
    return nullptr;
}

void MarkerControlWidget::syncRows()
{
    if (updating_) {
        return;
    }
    updating_ = true;
    if (!rowsMatchModel()) {
        rebuildRows();
    } else {
        updateRowsInPlace();
    }
    ensureActiveMarker();
    updating_ = false;
}

void MarkerControlWidget::rebuildRows()
{
    if (frequency_error_ != nullptr) {
        frequency_error_->clear();
    }
    rows_.clear();
    while (QLayoutItem *item = rows_layout_->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->hide();
            widget->setParent(nullptr);
            widget->deleteLater();
        }
        delete item;
    }
    if (controller_ == nullptr) {
        return;
    }
    for (const ChartMarker &marker : controller_->markers().markers()) {
        MarkerRow row;
        row.id = marker.id;
        row.container = new QWidget(this);
        auto *row_layout = new QHBoxLayout(row.container);
        row_layout->setContentsMargins(0, 0, 0, 0);
        row.enable = new QCheckBox(marker.name, row.container);
        row.enable->setObjectName(QStringLiteral("markerEnable_%1").arg(marker.name));
        row.enable->setToolTip(QStringLiteral("Show or hide marker %1").arg(marker.name));
        row.enable->setChecked(marker.visible);
        row.frequency =
            new QLineEdit(formatFrequencyInputs(static_cast<double>(marker.freq_hz)), row.container);
        row.frequency->setObjectName(QStringLiteral("markerFreq_%1").arg(marker.name));
        row.default_tooltip =
            QStringLiteral("Marker %1 frequency. Unsaved typing is kept while this field has focus. "
                           "Prefixes are case-strict: k kilo, M mega, G giga, m milli. Other prefix "
                           "letters are rejected. Use k, not K.")
                .arg(marker.name);
        row.frequency->setToolTip(row.default_tooltip);
        row.readout = new QLabel(this);
        row.readout->setObjectName(QStringLiteral("markerReadout_%1").arg(marker.name));
        row.readout->setWordWrap(true);
        row_layout->addWidget(row.enable);
        row_layout->addWidget(row.frequency);
        rows_layout_->addWidget(row.container);
        rows_layout_->addWidget(row.readout);
        const int id = marker.id;
        connect(row.enable, &QCheckBox::toggled, this,
                [this, id](bool visible) { applyVisible(id, visible); });
        connect(row.frequency, &QLineEdit::editingFinished, this, [this, id]() { applyFrequency(id); });
        row.container->installEventFilter(this);
        row.enable->installEventFilter(this);
        row.frequency->installEventFilter(this);
        row.readout->installEventFilter(this);
        rows_.push_back(row);
    }
    ensureActiveMarker();
}

void MarkerControlWidget::updateRowsInPlace()
{
    if (controller_ == nullptr) {
        return;
    }
    const auto &markers = controller_->markers().markers();
    for (std::size_t i = 0; i < markers.size() && i < rows_.size(); ++i) {
        const ChartMarker &marker = markers[i];
        MarkerRow &row = rows_[i];
        if (row.enable != nullptr) {
            const QSignalBlocker blocker(row.enable);
            row.enable->setChecked(marker.visible);
            row.enable->setText(marker.name);
        }
        if (row.frequency != nullptr) {
            // Keep half-typed text while the user is still editing this field.
            // Unfocused or unmodified fields still follow the marker model.
            const bool keep_unsaved_typing = row.frequency->hasFocus() && row.frequency->isModified();
            if (!keep_unsaved_typing) {
                const QSignalBlocker blocker(row.frequency);
                row.frequency->setText(formatFrequencyInputs(static_cast<double>(marker.freq_hz)));
                clearFrequencyFeedback(row);
            }
        }
    }
}

void MarkerControlWidget::applyVisible(int id, bool visible)
{
    if (controller_ == nullptr || updating_) {
        return;
    }
    if (visible) {
        setActiveMarkerId(id);
    }
    controller_->markers().setVisible(id, visible);
    if (!visible && active_marker_id_ == id) {
        active_marker_id_ = defaultActiveMarkerId(controller_->markers());
    }
    notifyMarkersChanged();
}

void MarkerControlWidget::applyFrequency(int id)
{
    if (controller_ == nullptr || updating_) {
        return;
    }
    MarkerRow *row = rowForId(id);
    if (row == nullptr || row->frequency == nullptr) {
        return;
    }
    const QString typed = row->frequency->text();
    const QString hint = frequencyPrefixHint(typed);
    const auto parsed_hz = parseFrequencyHz(typed);
    const bool sub_hz = parsed_hz.has_value() && *parsed_hz != 0.0 && std::abs(*parsed_hz) < 1.0;
    const std::int64_t value = parseFrequency(typed);
    if (hint.isEmpty() && !sub_hz && value > 0) {
        controller_->markers().setFrequency(id, value);
        if (const auto marker = controller_->markers().marker(id)) {
            const QSignalBlocker blocker(row->frequency);
            row->frequency->setText(formatFrequencyInputs(static_cast<double>(marker->freq_hz)));
            clearFrequencyFeedback(*row);
        }
        notifyMarkersChanged();
    } else if (const auto marker = controller_->markers().marker(id)) {
        const QSignalBlocker blocker(row->frequency);
        row->frequency->setText(formatFrequencyInputs(static_cast<double>(marker->freq_hz)));
        QString reason = hint;
        if (reason.isEmpty() && sub_hz) {
            reason = QStringLiteral("Frequency is below 1 Hz");
        }
        if (reason.isEmpty()) {
            reason = QStringLiteral("Could not parse marker frequency");
        }
        showFrequencyRejection(*row, reason);
    }
}

void MarkerControlWidget::clearFrequencyFeedback(MarkerRow &row)
{
    if (row.frequency != nullptr) {
        row.frequency->setStyleSheet(QString());
        row.frequency->setToolTip(row.default_tooltip);
    }
    if (frequency_error_ != nullptr) {
        frequency_error_->clear();
    }
}

void MarkerControlWidget::showFrequencyRejection(MarkerRow &row, const QString &reason)
{
    if (row.frequency != nullptr) {
        row.frequency->setStyleSheet(QStringLiteral("QLineEdit { color: #c62828; }"));
        row.frequency->setToolTip(reason);
    }
    if (frequency_error_ != nullptr) {
        frequency_error_->setText(reason);
    }
}

bool MarkerControlWidget::focusedFrequencyHasUnsavedTyping() const
{
    for (const MarkerRow &row : rows_) {
        if (row.frequency != nullptr && row.frequency->hasFocus() && row.frequency->isModified()) {
            return true;
        }
    }
    return false;
}

void MarkerControlWidget::snap(int kind)
{
    if (controller_ == nullptr || controller_->markers().markers().empty()) {
        return;
    }
    MarkerPeakKind peak = MarkerPeakKind::MinS11;
    if (kind == 1) {
        peak = MarkerPeakKind::MaxS21;
    } else if (kind == 2) {
        peak = MarkerPeakKind::MinSwr;
    }
    const auto freq = findPeakFrequency(controller_->liveS11(), controller_->liveS21(), peak);
    if (!freq.has_value()) {
        return;
    }
    controller_->markers().setFrequency(controller_->markers().markers().front().id, *freq);
    notifyMarkersChanged();
}

void MarkerControlWidget::notifyMarkersChanged()
{
    if (controller_ == nullptr) {
        return;
    }
    emit controller_->markersChanged();
}

void MarkerControlWidget::refresh()
{
    if (controller_ == nullptr) {
        return;
    }
    const auto &s11 = controller_->liveS11();
    const auto &s21 = controller_->liveS21();
    const auto &markers_now = controller_->markers().markers();
    for (std::size_t i = 0; i < markers_now.size() && i < rows_.size(); ++i) {
        QLabel *label = rows_[i].readout;
        if (label == nullptr) {
            continue;
        }
        const ChartMarker &marker = markers_now[i];
        if (!marker.visible) {
            label->setText(QStringLiteral("%1 disabled").arg(marker.name));
            continue;
        }
        label->setText(formatMarkerReadout(marker.name, markerReadout(s11, s21, marker.freq_hz)));
    }
    applyActiveHighlight();
    const auto &markers = controller_->markers().markers();
    if (markers.size() >= 2) {
        const bool first_visible = markers[0].visible;
        const bool second_visible = markers[1].visible;
        if (!first_visible || !second_visible) {
            delta_label_->setText(QStringLiteral("Δ needs M1 and M2 enabled"));
        } else {
            const MarkerDelta d11 = MarkerModel::delta(s11, markers[0].freq_hz, markers[1].freq_hz);
            const MarkerDelta d21 = MarkerModel::delta(s21, markers[0].freq_hz, markers[1].freq_hz);
            delta_label_->setText(formatMarkerDelta(d11, d21));
        }
    } else {
        delta_label_->setText(QStringLiteral("Δ needs M1 and M2"));
    }
}

}  // namespace nanovna
