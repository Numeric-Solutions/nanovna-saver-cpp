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

#include <QGroupBox>
#include <vector>

class QCheckBox;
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

private:
    struct MarkerRow {
        int id = 0;
        QWidget *container = nullptr;
        QCheckBox *enable = nullptr;
        QLineEdit *frequency = nullptr;
        QLabel *readout = nullptr;
    };

    void syncRows();
    void rebuildRows();
    void updateRowsInPlace();
    void applyVisible(int id, bool visible);
    void applyFrequency(int id);
    void snap(int kind);
    void notifyMarkersChanged();
    [[nodiscard]] bool rowsMatchModel() const;
    [[nodiscard]] MarkerRow *rowForId(int id);

    VnaController *controller_ = nullptr;
    QVBoxLayout *rows_layout_ = nullptr;
    QLabel *delta_label_ = nullptr;
    std::vector<MarkerRow> rows_;
    bool updating_ = false;
};

}  // namespace nanovna
