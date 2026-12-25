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

#include "ui/main_window.hpp"

#include "session/VnaController.hpp"
#include "ui/charts/ChartTheme.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/GroupDelayChart.hpp"
#include "ui/charts/LogMagChart.hpp"
#include "ui/charts/PhaseChart.hpp"
#include "ui/charts/SWRChart.hpp"
#include "ui/charts/SmithChart.hpp"
#include "ui/charts/TDRChart.hpp"
#include "ui/dialogs/AnalysisDialog.hpp"
#include "ui/dialogs/CalibrationDialog.hpp"
#include "ui/dialogs/DisplaySettingsDialog.hpp"
#include "ui/panels/MarkerControlWidget.hpp"
#include "ui/panels/SerialControlWidget.hpp"
#include "ui/panels/SweepControlWidget.hpp"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QPalette>
#include <QPixmap>
#include <QScrollArea>
#include <QSettings>
#include <QSplitter>
#include <QStatusBar>
#include <QToolBar>
#include <QVBoxLayout>

namespace nanovna {

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , controller_(new VnaController(this))
{
    setWindowTitle(QStringLiteral("NanoVNA-Saver C++"));
    resize(1440, 900);
    restoreSettings();
    buildUi();
    buildMenus();
    applyTheme();
    rebuildChartGrid();
    updateStatus();
}

MainWindow::~MainWindow()
{
    persistSettings();
    if (controller_ != nullptr) {
        controller_->shutdown();
    }
}

CalibrationDialog *MainWindow::calibrationDialog()
{
    showCalibration();
    return calibration_dialog_;
}

AnalysisDialog *MainWindow::analysisDialog()
{
    showAnalysis();
    return analysis_dialog_;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    persistSettings();
    if (controller_ != nullptr) {
        controller_->shutdown();
    }
    QMainWindow::closeEvent(event);
}

void MainWindow::buildUi()
{
    auto *splitter = new QSplitter(this);
    auto *left_host = new QWidget(splitter);
    auto *left = new QVBoxLayout(left_host);
    serial_panel_ = new SerialControlWidget(controller_, left_host);
    sweep_panel_ = new SweepControlWidget(controller_, left_host);
    marker_panel_ = new MarkerControlWidget(controller_, left_host);
    left->addWidget(serial_panel_);
    left->addWidget(sweep_panel_);
    left->addWidget(marker_panel_);
    left->addStretch(1);
    auto *scroll = new QScrollArea(splitter);
    scroll->setWidgetResizable(true);
    scroll->setWidget(left_host);
    scroll->setMinimumWidth(340);

    auto *right = new QWidget(splitter);
    auto *right_layout = new QVBoxLayout(right);
    hover_label_ = new QLabel(QStringLiteral("Hover a chart for live readout"), right);
    right_layout->addWidget(hover_label_);
    grid_host_ = new QWidget(right);
    grid_ = new QGridLayout(grid_host_);
    grid_->setContentsMargins(0, 0, 0, 0);
    right_layout->addWidget(grid_host_, 1);

    splitter->addWidget(scroll);
    splitter->addWidget(right);
    splitter->setStretchFactor(1, 1);
    setCentralWidget(splitter);

    status_connection_ = new QLabel(this);
    status_calibration_ = new QLabel(this);
    status_sweep_ = new QLabel(this);
    statusBar()->addWidget(status_connection_, 1);
    statusBar()->addWidget(status_calibration_, 1);
    statusBar()->addPermanentWidget(status_sweep_);

    connect(controller_, &VnaController::liveDataChanged, this, &MainWindow::applySweepToCharts);
    connect(controller_, &VnaController::referenceChanged, this, &MainWindow::applySweepToCharts);
    connect(controller_, &VnaController::markersChanged, this, &MainWindow::applySweepToCharts);
    connect(controller_, &VnaController::connectionChanged, this, [this](bool) { updateStatus(); });
    connect(controller_, &VnaController::calibrationChanged, this, [this]() { updateStatus(); });
    connect(controller_, &VnaController::sweepStarted, this, [this]() { updateStatus(); });
    connect(controller_, &VnaController::sweepFinished, this, [this]() { updateStatus(); });
    connect(controller_, &VnaController::errorOccurred, this, [this](const QString &message) {
        statusBar()->showMessage(message, 8000);
    });
    connect(controller_, &VnaController::statusMessage, this, [this](const QString &message) {
        statusBar()->showMessage(message, 4000);
        updateStatus();
    });
}

void MainWindow::buildMenus()
{
    auto *file_menu = menuBar()->addMenu(QStringLiteral("&File"));
    file_menu->addAction(QStringLiteral("Open sweep…"), this, &MainWindow::openSweepFile);
    file_menu->addAction(QStringLiteral("Open reference…"), this, &MainWindow::openReferenceFile);
    file_menu->addAction(QStringLiteral("Save .s1p…"), this, [this]() { saveSweepFile(1); });
    file_menu->addAction(QStringLiteral("Save .s2p…"), this, [this]() { saveSweepFile(2); });
    file_menu->addSeparator();
    file_menu->addAction(QStringLiteral("Set current sweep as reference"), controller_,
                         &VnaController::setCurrentAsReference);
    file_menu->addAction(QStringLiteral("Clear reference"), controller_, &VnaController::clearReference);
    file_menu->addSeparator();
    file_menu->addAction(QStringLiteral("Save screenshot…"), this, &MainWindow::saveScreenshot);
    file_menu->addSeparator();
    file_menu->addAction(QStringLiteral("Quit"), this, &QWidget::close);

    auto *cal_menu = menuBar()->addMenu(QStringLiteral("&Calibration"));
    cal_menu->addAction(QStringLiteral("Calibration…"), this, &MainWindow::showCalibration);

    auto *analysis_menu = menuBar()->addMenu(QStringLiteral("&Analysis"));
    analysis_menu->addAction(QStringLiteral("Sweep analysis…"), this, &MainWindow::showAnalysis);

    auto *view_menu = menuBar()->addMenu(QStringLiteral("&View"));
    view_menu->addAction(QStringLiteral("Display settings…"), this, &MainWindow::showDisplaySettings);
    view_menu->addAction(QStringLiteral("Dark theme"), this, [this]() {
        layout_.theme = ChartThemeMode::Dark;
        applyTheme();
        persistSettings();
    });
    view_menu->addAction(QStringLiteral("Light theme"), this, [this]() {
        layout_.theme = ChartThemeMode::Light;
        applyTheme();
        persistSettings();
    });
    view_menu->addSeparator();
    view_menu->addAction(QStringLiteral("Layout 1×1"), this, [this]() {
        layout_.grid = ChartGridLayout::OneByOne;
        rebuildChartGrid();
        persistSettings();
    });
    view_menu->addAction(QStringLiteral("Layout 1×2"), this, [this]() {
        layout_.grid = ChartGridLayout::OneByTwo;
        rebuildChartGrid();
        persistSettings();
    });
    view_menu->addAction(QStringLiteral("Layout 2×1"), this, [this]() {
        layout_.grid = ChartGridLayout::TwoByOne;
        rebuildChartGrid();
        persistSettings();
    });
    view_menu->addAction(QStringLiteral("Layout 2×2"), this, [this]() {
        layout_.grid = ChartGridLayout::TwoByTwo;
        rebuildChartGrid();
        persistSettings();
    });

    auto *toolbar = addToolBar(QStringLiteral("Main"));
    toolbar->addAction(QStringLiteral("Open"), this, &MainWindow::openSweepFile);
    toolbar->addAction(QStringLiteral("Save"), this, [this]() { saveSweepFile(2); });
    toolbar->addAction(QStringLiteral("Calibration"), this, &MainWindow::showCalibration);
    toolbar->addAction(QStringLiteral("Analysis"), this, &MainWindow::showAnalysis);
    toolbar->addAction(QStringLiteral("Display"), this, &MainWindow::showDisplaySettings);
}

ChartWidget *MainWindow::makeChart(ChartKind kind, QWidget *parent)
{
    ChartWidget *chart = nullptr;
    switch (kind) {
    case ChartKind::Smith:
        chart = new SmithChart(parent);
        break;
    case ChartKind::LogMagS11:
    case ChartKind::LogMagS21:
        chart = new LogMagChart(parent);
        break;
    case ChartKind::Swr:
        chart = new SWRChart(parent);
        break;
    case ChartKind::PhaseS11:
    case ChartKind::PhaseS21:
        chart = new PhaseChart(parent);
        break;
    case ChartKind::GroupDelayS11:
    case ChartKind::GroupDelayS21: {
        auto *delay = new GroupDelayChart(parent);
        delay->setReflective(kind == ChartKind::GroupDelayS11);
        chart = delay;
        break;
    }
    case ChartKind::Tdr:
        chart = new TDRChart(parent);
        break;
    }
    if (chart != nullptr) {
        chart->setTheme(ChartTheme::fromMode(layout_.theme));
        connect(chart, &ChartWidget::hoverChanged, hover_label_, &QLabel::setText);
        connect(chart, &ChartWidget::hoverChanged, this, [this](const QString &) { updateStatus(); });
    }
    return chart;
}

void MainWindow::rebuildChartGrid()
{
    for (Pane &pane : panes_) {
        if (pane.cell != nullptr) {
            pane.cell->deleteLater();
            pane.cell = nullptr;
            pane.chart = nullptr;
        }
    }
    const int slot_count = gridSlotCount(layout_.grid);
    const int columns = gridColumns(layout_.grid);
    for (int i = 0; i < slot_count; ++i) {
        auto *cell = new QWidget(grid_host_);
        auto *cell_layout = new QVBoxLayout(cell);
        cell_layout->setContentsMargins(4, 4, 4, 4);
        panes_[static_cast<std::size_t>(i)].cell = cell;
        panes_[static_cast<std::size_t>(i)].chart =
            makeChart(layout_.chart_kinds[static_cast<std::size_t>(i)], cell);
        cell_layout->addWidget(panes_[static_cast<std::size_t>(i)].chart, 1);
        grid_->addWidget(cell, i / columns, i % columns);
    }
    applySweepToCharts();
}

void MainWindow::replacePaneChart(int index, ChartKind kind)
{
    if (index < 0 || index >= 4) {
        return;
    }
    layout_.chart_kinds[static_cast<std::size_t>(index)] = kind;
    rebuildChartGrid();
}

void MainWindow::feedChart(ChartWidget *chart, ChartKind kind)
{
    if (chart == nullptr) {
        return;
    }
    const bool use_s21 = kind == ChartKind::LogMagS21 || kind == ChartKind::PhaseS21
        || kind == ChartKind::GroupDelayS21;
    chart->setLiveData(use_s21 ? controller_->liveS21() : controller_->liveS11());
    chart->setReferenceData(use_s21 ? controller_->referenceS21() : controller_->referenceS11());
    chart->markers().setMarkers(controller_->markers().markers());
    chart->setTheme(ChartTheme::fromMode(layout_.theme));
    chart->update();
}

void MainWindow::applySweepToCharts()
{
    const int slot_count = gridSlotCount(layout_.grid);
    for (int i = 0; i < slot_count; ++i) {
        feedChart(panes_[static_cast<std::size_t>(i)].chart,
                  layout_.chart_kinds[static_cast<std::size_t>(i)]);
    }
    if (marker_panel_ != nullptr) {
        marker_panel_->refresh();
    }
}

void MainWindow::applyTheme()
{
    const ChartTheme theme = ChartTheme::fromMode(layout_.theme);
    QPalette palette;
    palette.setColor(QPalette::Window, theme.background);
    palette.setColor(QPalette::WindowText, theme.text);
    palette.setColor(QPalette::Base, theme.plot_background);
    palette.setColor(QPalette::Text, theme.text);
    palette.setColor(QPalette::Button, theme.plot_background);
    palette.setColor(QPalette::ButtonText, theme.text);
    qApp->setPalette(palette);
    applySweepToCharts();
}

void MainWindow::applyLayout(const DisplayLayout &layout)
{
    layout_ = layout;
    applyTheme();
    rebuildChartGrid();
}

void MainWindow::updateStatus()
{
    if (controller_->isConnected()) {
        status_connection_->setText(QStringLiteral("Connected: %1").arg(controller_->deviceInfo().name));
    } else {
        status_connection_->setText(QStringLiteral("Disconnected"));
    }
    status_calibration_->setText(controller_->calibrationSummary());
    const SweepSettings settings = controller_->sweepSettings();
    status_sweep_->setText(QStringLiteral("%1 pts × %2 seg")
                               .arg(settings.points() * settings.segments())
                               .arg(settings.segments()));
}

void MainWindow::persistSettings()
{
    QSettings settings;
    saveDisplayLayout(settings, layout_);
    settings.setValue(QStringLiteral("window/geometry"), saveGeometry());
}

void MainWindow::restoreSettings()
{
    QSettings settings;
    layout_ = loadDisplayLayout(settings);
    const QByteArray geometry = settings.value(QStringLiteral("window/geometry")).toByteArray();
    if (!geometry.isEmpty()) {
        restoreGeometry(geometry);
    }
}

void MainWindow::rememberRecent(const QString &path)
{
    QSettings settings;
    QStringList recent = settings.value(QStringLiteral("files/recent")).toStringList();
    recent.removeAll(path);
    recent.prepend(path);
    while (recent.size() > 8) {
        recent.removeLast();
    }
    settings.setValue(QStringLiteral("files/recent"), recent);
}

void MainWindow::openSweepFile()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open sweep"), {}, QStringLiteral("Touchstone (*.s1p *.s2p)"));
    if (path.isEmpty()) {
        return;
    }
    QString error;
    if (!controller_->loadTouchstoneAsLive(path, &error)) {
        QMessageBox::warning(this, QStringLiteral("Open sweep"), error);
        return;
    }
    rememberRecent(path);
}

void MainWindow::openReferenceFile()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open reference"), {}, QStringLiteral("Touchstone (*.s1p *.s2p)"));
    if (path.isEmpty()) {
        return;
    }
    QString error;
    if (!controller_->loadTouchstoneAsReference(path, &error)) {
        QMessageBox::warning(this, QStringLiteral("Open reference"), error);
        return;
    }
    rememberRecent(path);
}

void MainWindow::saveSweepFile(int ports)
{
    const QString filter = ports >= 2 ? QStringLiteral("Touchstone (*.s2p)")
                                      : QStringLiteral("Touchstone (*.s1p)");
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save sweep"), {}, filter);
    if (path.isEmpty()) {
        return;
    }
    QString error;
    if (!controller_->saveTouchstone(path, ports, &error)) {
        QMessageBox::warning(this, QStringLiteral("Save sweep"), error);
    }
}

void MainWindow::saveScreenshot()
{
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save screenshot"), {},
                                                      QStringLiteral("PNG (*.png)"));
    if (path.isEmpty()) {
        return;
    }
    grab().save(path);
}

void MainWindow::showCalibration()
{
    if (calibration_dialog_ == nullptr) {
        calibration_dialog_ = new CalibrationDialog(controller_, this);
    }
    calibration_dialog_->refresh();
    calibration_dialog_->show();
    calibration_dialog_->raise();
}

void MainWindow::showAnalysis()
{
    if (analysis_dialog_ == nullptr) {
        analysis_dialog_ = new AnalysisDialog(controller_, this);
    }
    analysis_dialog_->show();
    analysis_dialog_->raise();
}

void MainWindow::showDisplaySettings()
{
    DisplaySettingsDialog dialog(layout_, this);
    if (dialog.exec() == QDialog::Accepted) {
        applyLayout(dialog.layoutSettings());
        persistSettings();
    }
}

}  // namespace nanovna
