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

#include "session/DisplayLayout.hpp"
#include "ui/charts/ChartTypes.hpp"

#include <QMainWindow>
#include <array>
#include <memory>

class QGridLayout;
class QKeyEvent;
class QLabel;
class QMenu;
class QWidget;

namespace nanovna {

class AboutDialog;
class AnalysisDialog;
class CalibrationDialog;
class ChartWidget;
class MarkerControlWidget;
class SerialControlWidget;
class SweepControlWidget;
class VnaController;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    CalibrationDialog *calibrationDialog();
    AnalysisDialog *analysisDialog();

    [[nodiscard]] ChartWidget *chartPane(int index) const;
    [[nodiscard]] DisplayLayout currentDisplayLayout() const { return layout_; }
    void setChartPaneKind(int index, ChartKind kind);

protected:
    void closeEvent(QCloseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    struct Pane {
        ChartWidget *chart = nullptr;
        QWidget *cell = nullptr;
    };

    void buildUi();
    void buildMenus();
    void rebuildChartGrid();
    void applyLayout(const DisplayLayout &layout);
    void applyTheme();
    void applySweepToCharts();
    void feedChart(ChartWidget *chart, ChartKind kind);
    [[nodiscard]] ChartWidget *makeChart(ChartKind kind, QWidget *parent, int pane_index);
    void replacePaneChart(int index, ChartKind kind);
    void updateStatus();
    void persistSettings();
    void restoreSettings();
    void applyPersistedSweep();
    void openSweepFile();
    void openSweepPath(const QString &path);
    void openReferenceFile();
    void saveSweepFile(int ports);
    void saveCurrentTouchstone();
    void saveScreenshot();
    void exportCsvFile();
    void exportIgorItxFile();
    void exportIgorH5xpFile();
    void exportChartGridPng();
    void rebuildRecentFilesMenu();
    void clearRecentFiles();
    void resetAllZooms();
    void showCalibration();
    void showAnalysis();
    void showDisplaySettings();
    void showAbout();
    void rememberRecent(const QString &path);
    [[nodiscard]] bool focusAcceptsTextInput() const;

    VnaController *controller_ = nullptr;
    SerialControlWidget *serial_panel_ = nullptr;
    SweepControlWidget *sweep_panel_ = nullptr;
    MarkerControlWidget *marker_panel_ = nullptr;
    CalibrationDialog *calibration_dialog_ = nullptr;
    AnalysisDialog *analysis_dialog_ = nullptr;
    AboutDialog *about_dialog_ = nullptr;
    QMenu *recent_menu_ = nullptr;
    QGridLayout *grid_ = nullptr;
    QWidget *grid_host_ = nullptr;
    QLabel *hover_label_ = nullptr;
    QLabel *status_connection_ = nullptr;
    QLabel *status_calibration_ = nullptr;
    QLabel *status_sweep_ = nullptr;
    std::array<Pane, 4> panes_{};
    DisplayLayout layout_{};
};

}  // namespace nanovna
