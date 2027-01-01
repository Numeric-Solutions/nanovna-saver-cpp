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

#include "ui/charts/MarkerStep.hpp"

#include <QGroupBox>
#include <vector>

class QCheckBox;
class QEvent;
class QLabel;
class QLineEdit;
class QVBoxLayout;
class QWidget;

namespace nanovna {

class VnaController;

class MarkerControlWidget : public QGroupBox
{
    Q_OBJECT

public:
    explicit MarkerControlWidget(VnaController *controller, QWidget *parent = nullptr);

    void refresh();
    [[nodiscard]] int activeMarkerId() const noexcept { return active_marker_id_; }
    void setActiveMarkerId(int id);
    bool nudgeMarkers(int percent, int direction, bool all_enabled);
    [[nodiscard]] bool focusedFrequencyHasUnsavedTyping() const;

signals:
    void activeMarkerChanged(int id);
    void markerStyleRequested();

private:
    struct MarkerRow {
        int id = 0;
        QWidget *container = nullptr;
        QCheckBox *enable = nullptr;
        QLineEdit *frequency = nullptr;
        QLabel *readout = nullptr;
        QString default_tooltip;
    };

    void syncRows();
    void rebuildRows();
    void updateRowsInPlace();
    void applyVisible(int id, bool visible);
    void applyFrequency(int id);
    void clearFrequencyFeedback(MarkerRow &row);
    void showFrequencyRejection(MarkerRow &row, const QString &reason);
    void snap(int kind);
    void notifyMarkersChanged();
    [[nodiscard]] bool rowsMatchModel() const;
    [[nodiscard]] MarkerRow *rowForId(int id);
    void ensureActiveMarker();
    void applyActiveHighlight();
    [[nodiscard]] SweepFrequencySpan currentSweepSpan() const;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

    VnaController *controller_ = nullptr;
    QVBoxLayout *rows_layout_ = nullptr;
    QLabel *delta_label_ = nullptr;
    QLabel *frequency_error_ = nullptr;
    std::vector<MarkerRow> rows_;
    int active_marker_id_ = 0;
    bool updating_ = false;
};

}  // namespace nanovna
