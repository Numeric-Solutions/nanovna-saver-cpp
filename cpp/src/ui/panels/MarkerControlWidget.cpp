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

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace nanovna {

MarkerControlWidget::MarkerControlWidget(VnaController *controller, QWidget *parent)
    : QGroupBox(QStringLiteral("Markers"), parent)
    , controller_(controller)
{
    auto *layout = new QVBoxLayout(this);
    rows_ = new QVBoxLayout();
    layout->addLayout(rows_);

    auto *buttons = new QHBoxLayout();
    auto *add = new QPushButton(QStringLiteral("Add"), this);
    auto *remove = new QPushButton(QStringLiteral("Remove"), this);
    buttons->addWidget(add);
    buttons->addWidget(remove);
    layout->addLayout(buttons);

    auto *peaks = new QHBoxLayout();
    auto *min_s11 = new QPushButton(QStringLiteral("Min S11"), this);
    auto *max_s21 = new QPushButton(QStringLiteral("Max S21"), this);
    auto *min_swr = new QPushButton(QStringLiteral("Min SWR"), this);
    peaks->addWidget(min_s11);
    peaks->addWidget(max_s21);
    peaks->addWidget(min_swr);
    layout->addLayout(peaks);

    delta_label_ = new QLabel(QStringLiteral("Δ = M2 − M1"), this);
    delta_label_->setWordWrap(true);
    layout->addWidget(delta_label_);

    connect(add, &QPushButton::clicked, this, [this]() {
        if (controller_ == nullptr) {
            return;
        }
        const auto &markers = controller_->markers().markers();
        const std::int64_t freq = markers.empty() ? 10000000 : markers.back().freq_hz;
        controller_->markers().addMarker(freq);
        emit controller_->markersChanged();
        rebuildRows();
        refresh();
    });
    connect(remove, &QPushButton::clicked, this, [this]() {
        if (controller_ == nullptr || controller_->markers().markers().empty()) {
            return;
        }
        controller_->markers().removeMarker(controller_->markers().markers().back().id);
        emit controller_->markersChanged();
        rebuildRows();
        refresh();
    });
    connect(min_s11, &QPushButton::clicked, this, [this]() { snap(0); });
    connect(max_s21, &QPushButton::clicked, this, [this]() { snap(1); });
    connect(min_swr, &QPushButton::clicked, this, [this]() { snap(2); });
    if (controller_ != nullptr) {
        connect(controller_, &VnaController::liveDataChanged, this, &MarkerControlWidget::refresh);
        connect(controller_, &VnaController::markersChanged, this, [this]() {
            rebuildRows();
            refresh();
        });
    }
    rebuildRows();
    refresh();
}

void MarkerControlWidget::rebuildRows()
{
    readout_labels_.clear();
    while (QLayoutItem *item = rows_->takeAt(0)) {
        if (item->widget() != nullptr) {
            delete item->widget();
        }
        delete item;
    }
    if (controller_ == nullptr) {
        return;
    }
    for (const ChartMarker &marker : controller_->markers().markers()) {
        auto *row = new QWidget(this);
        auto *row_layout = new QHBoxLayout(row);
        row_layout->setContentsMargins(0, 0, 0, 0);
        auto *enable = new QCheckBox(marker.name, row);
        enable->setChecked(marker.visible);
        auto *freq = new QLineEdit(formatFrequencyInputs(static_cast<double>(marker.freq_hz)), row);
        auto *readout = new QLabel(row);
        readout->setWordWrap(true);
        row_layout->addWidget(enable);
        row_layout->addWidget(freq);
        rows_->addWidget(row);
        rows_->addWidget(readout);
        readout_labels_.push_back(readout);
        const int id = marker.id;
        connect(enable, &QCheckBox::toggled, this, [this, id](bool visible) {
            controller_->markers().setVisible(id, visible);
            emit controller_->markersChanged();
        });
        connect(freq, &QLineEdit::editingFinished, this, [this, id, freq]() {
            const std::int64_t value = parseFrequency(freq->text());
            if (value > 0) {
                controller_->markers().setFrequency(id, value);
                emit controller_->markersChanged();
                refresh();
            }
        });
    }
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
    emit controller_->markersChanged();
    rebuildRows();
    refresh();
}

void MarkerControlWidget::refresh()
{
    if (controller_ == nullptr) {
        return;
    }
    const auto &s11 = controller_->liveS11();
    const auto &s21 = controller_->liveS21();
    const auto &markers_now = controller_->markers().markers();
    for (std::size_t i = 0; i < markers_now.size() && i < readout_labels_.size(); ++i) {
        QLabel *label = readout_labels_[i];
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
    const auto &markers = controller_->markers().markers();
    if (markers.size() >= 2) {
        const MarkerDelta d11 = MarkerModel::delta(s11, markers[0].freq_hz, markers[1].freq_hz);
        const MarkerDelta d21 = MarkerModel::delta(s21, markers[0].freq_hz, markers[1].freq_hz);
        delta_label_->setText(formatMarkerDelta(d11, d21));
    } else {
        delta_label_->setText(QStringLiteral("Δ needs M1 and M2"));
    }
}

}  // namespace nanovna
