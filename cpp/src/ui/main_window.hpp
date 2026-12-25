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

#include "core/RFTools.hpp"
#include "ui/charts/ChartTypes.hpp"

#include <QMainWindow>
#include <array>
#include <memory>
#include <vector>

class QComboBox;
class QGridLayout;
class QLabel;
class QPushButton;
class QThread;
class QTimer;

namespace nanovna {

class ChartWidget;
class ReplayVNA;
class SweepWorker;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    struct Pane {
        QComboBox *kind = nullptr;
        ChartWidget *chart = nullptr;
    };

    void buildUi();
    void startReplaySweep();
    void stopReplaySweep();
    void applySweepToCharts();
    void replacePaneChart(int index, ChartKind kind);
    void resetAllZoom();
    void toggleAllUnits();
    void feedChart(ChartWidget *chart, ChartKind kind);
    [[nodiscard]] ChartWidget *makeChart(ChartKind kind, QWidget *parent);
    void applySharedUnits(ChartWidget *chart, ChartKind kind);
    [[nodiscard]] QString findSampleTouchstone() const;

    std::array<Pane, 4> panes_{};
    QGridLayout *grid_ = nullptr;
    QPushButton *freeze_button_ = nullptr;
    QPushButton *pause_button_ = nullptr;
    QLabel *hover_label_ = nullptr;

    QThread *sweep_thread_ = nullptr;
    SweepWorker *worker_ = nullptr;
    QTimer *refresh_timer_ = nullptr;
    bool sweep_dirty_ = false;
    bool linear_units_ = false;
    std::shared_ptr<ReplayVNA> replay_;
    std::vector<Datapoint> live_s11_;
    std::vector<Datapoint> live_s21_;
    std::vector<Datapoint> reference_s11_;
    std::vector<Datapoint> reference_s21_;
};

}  // namespace nanovna
