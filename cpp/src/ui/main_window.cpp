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

#include "core/Export.hpp"
#include "core/Formatting.hpp"
#include "session/SessionSettings.hpp"
#include "session/VnaController.hpp"
#include "ui/FileExtension.hpp"
#include "ui/MenuToolTips.hpp"
#include "ui/charts/AxisStyle.hpp"
#include "ui/charts/ChartPopoutWindow.hpp"
#include "ui/charts/ChartTheme.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/HoverMode.hpp"
#include "ui/charts/MarkerStep.hpp"
#include "ui/charts/MarkerStyle.hpp"
#include "ui/charts/TraceStyle.hpp"
#include "ui/charts/GroupDelayChart.hpp"
#include "ui/charts/LogMagChart.hpp"
#include "ui/charts/PhaseChart.hpp"
#include "ui/charts/RealImagChart.hpp"
#include "ui/charts/SWRChart.hpp"
#include "ui/charts/SmithChart.hpp"
#include "ui/charts/TDRChart.hpp"
#include "ui/dialogs/AboutDialog.hpp"
#include "ui/dialogs/AnalysisDialog.hpp"
#include "ui/dialogs/AxisSettingsDialog.hpp"
#include "ui/dialogs/CalibrationDialog.hpp"
#include "ui/dialogs/DisplaySettingsDialog.hpp"
#include "ui/dialogs/MarkerStyleDialog.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "ui/panels/MarkerControlWidget.hpp"
#include "ui/panels/SerialControlWidget.hpp"
#include "ui/panels/SweepControlWidget.hpp"

#include <QAbstractButton>
#include <QAbstractSpinBox>
#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QColor>
#include <QComboBox>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QDesktopServices>
#include <QDialog>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QSignalBlocker>
#include <QLayout>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPalette>
#include <QPixmap>
#include <QSaveFile>
#include <QScrollArea>
#include <QSettings>
#include <QSplitter>
#include <QStatusBar>
#include <QToolBar>
#include <QUrl>
#include <QVBoxLayout>

namespace nanovna {

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , controller_(new VnaController(this))
{
    setWindowTitle(QStringLiteral("NanoVNA-Saver C++"));
    resize(1440, 900);
    restoreSettings();
    committed_trace_styles_ = trace_styles_;
    committed_axis_style_ = axis_style_;
    applied_theme_mode_ = layout_.theme;
    buildUi();
    applyPersistedSweep();
    buildMenus();
    applyTheme();
    rebuildChartGrid();
    applyHoverMode();
    updateStatus();
    qApp->installEventFilter(this);
}

MainWindow::~MainWindow()
{
    shutting_down_ = true;
    revertUnconfirmedAxisPreview();
    revertUnconfirmedTracePreview();
    revertUnconfirmedMarkerPreview();
    dockAllPoppedOutCharts();
    teardownUiConnections();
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
    shutting_down_ = true;
    revertUnconfirmedAxisPreview();
    revertUnconfirmedTracePreview();
    revertUnconfirmedMarkerPreview();
    dockAllPoppedOutCharts();
    teardownUiConnections();
    persistSettings();
    if (controller_ != nullptr) {
        controller_->shutdown();
    }
    QMainWindow::closeEvent(event);
}

void MainWindow::teardownUiConnections()
{
    if (qApp != nullptr) {
        qApp->removeEventFilter(this);
    }
    if (controller_ != nullptr) {
        disconnect(controller_, nullptr, this, nullptr);
    }
    if (serial_panel_ != nullptr) {
        disconnect(serial_panel_, nullptr, this, nullptr);
        if (sweep_panel_ != nullptr) {
            disconnect(serial_panel_, nullptr, sweep_panel_, nullptr);
        }
    }
    if (sweep_panel_ != nullptr) {
        disconnect(sweep_panel_, nullptr, this, nullptr);
    }
    if (marker_panel_ != nullptr) {
        disconnect(marker_panel_, nullptr, this, nullptr);
    }
    for (Pane &pane : panes_) {
        if (pane.chart != nullptr) {
            disconnect(pane.chart, nullptr, this, nullptr);
            if (hover_label_ != nullptr) {
                disconnect(pane.chart, nullptr, hover_label_, nullptr);
            }
        }
    }
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape && cancelActiveRubberBand()) {
        event->accept();
        return;
    }
    if (handleHoverLetter(event, true) || handleMarkerShortcut(event)) {
        return;
    }
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat() && !focusAcceptsTextInput()) {
        if (sweep_panel_ != nullptr) {
            sweep_panel_->toggleFreezePause();
        }
        event->accept();
        return;
    }
    QMainWindow::keyPressEvent(event);
}

void MainWindow::keyReleaseEvent(QKeyEvent *event)
{
    if (handleHoverLetter(event, false)) {
        return;
    }
    QMainWindow::keyReleaseEvent(event);
}

void MainWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::ActivationChange && !isActiveWindow()) {
        resetMomentaryHover();
    }
    QMainWindow::changeEvent(event);
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease) {
        auto *key_event = static_cast<QKeyEvent *>(event);
        const bool pressed = event->type() == QEvent::KeyPress;
        if (handleHoverLetter(key_event, pressed)) {
            return true;
        }
        if (pressed && handleMarkerShortcut(key_event)) {
            return true;
        }
        if (pressed && key_event->key() == Qt::Key_Escape && cancelActiveRubberBand()) {
            return true;
        }
    }
    if (event->type() == QEvent::ApplicationDeactivate
        || event->type() == QEvent::ApplicationStateChange) {
        if (QApplication::applicationState() != Qt::ApplicationActive) {
            resetMomentaryHover();
        }
    }
    if ((event->type() == QEvent::WindowDeactivate || event->type() == QEvent::FocusOut)
        && watched == this) {
        resetMomentaryHover();
    }
    if (event->type() == QEvent::FocusIn) {
        if (auto *widget = qobject_cast<QWidget *>(watched)) {
            if (qobject_cast<QLineEdit *>(widget) != nullptr
                || qobject_cast<QAbstractSpinBox *>(widget) != nullptr
                || qobject_cast<QPlainTextEdit *>(widget) != nullptr
                || qobject_cast<QTextEdit *>(widget) != nullptr || widget->inherits("QLineEdit")
                || widget->inherits("QAbstractSpinBox") || widget->inherits("QPlainTextEdit")
                || widget->inherits("QTextEdit")) {
                resetMomentaryHover();
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::resetMomentaryHover()
{
    if (!hover_mode_.momentaryActive()) {
        return;
    }
    hover_mode_.resetMomentary();
    applyHoverMode();
}

bool MainWindow::focusAcceptsTextInput() const
{
    QWidget *focus = QApplication::focusWidget();
    if (focus == nullptr) {
        return false;
    }
    if (qobject_cast<QLineEdit *>(focus) != nullptr || qobject_cast<QAbstractSpinBox *>(focus) != nullptr
        || qobject_cast<QComboBox *>(focus) != nullptr
        || qobject_cast<QAbstractButton *>(focus) != nullptr) {
        return true;
    }
    return focus->inherits("QLineEdit") || focus->inherits("QAbstractSpinBox")
        || focus->inherits("QComboBox") || focus->inherits("QAbstractButton");
}

bool MainWindow::focusIsTextEditing() const
{
    QWidget *focus = QApplication::focusWidget();
    if (focus == nullptr) {
        return false;
    }
    if (qobject_cast<QLineEdit *>(focus) != nullptr || qobject_cast<QAbstractSpinBox *>(focus) != nullptr
        || qobject_cast<QPlainTextEdit *>(focus) != nullptr
        || qobject_cast<QTextEdit *>(focus) != nullptr) {
        return true;
    }
    return focus->inherits("QLineEdit") || focus->inherits("QAbstractSpinBox")
        || focus->inherits("QPlainTextEdit") || focus->inherits("QTextEdit");
}

bool MainWindow::focusBlocksHoverLetters() const
{
    if (QApplication::activeModalWidget() != nullptr || QApplication::activePopupWidget() != nullptr) {
        return true;
    }
    if (focusIsTextEditing()) {
        return true;
    }
    QWidget *focus = QApplication::focusWidget();
    if (focus == nullptr) {
        return false;
    }
    if (qobject_cast<QComboBox *>(focus) != nullptr || qobject_cast<QMenu *>(focus) != nullptr) {
        return true;
    }
    return focus->inherits("QComboBox") || focus->inherits("QMenu");
}

void MainWindow::applyHoverMode()
{
    const bool hover = hover_mode_.hoverEnabled();
    const bool crosshairs = hover_mode_.crosshairsEnabled();
    for (Pane &pane : panes_) {
        if (pane.chart != nullptr) {
            pane.chart->setHoverDisplay(hover, crosshairs);
            pane.chart->setHoverMenuState(hover_mode_.persistentHoverEnabled(),
                                          hover_mode_.persistentCrosshairsEnabled());
        }
    }
    syncHoverActions();
    if (!hover && hover_label_ != nullptr) {
        hover_label_->setText(QStringLiteral("Hover readout off"));
    }
}

void MainWindow::persistHoverMode()
{
    QSettings settings;
    PersistedHoverSettings hover;
    hover.show_hover_readout = hover_mode_.persistentHoverEnabled();
    hover.show_crosshairs = hover_mode_.persistentCrosshairsEnabled();
    saveHoverSettings(settings, hover);
}

void MainWindow::syncHoverActions()
{
    if (hover_readout_action_ != nullptr) {
        const QSignalBlocker blocker(hover_readout_action_);
        hover_readout_action_->setChecked(hover_mode_.persistentHoverEnabled());
    }
    if (crosshairs_action_ != nullptr) {
        const QSignalBlocker blocker(crosshairs_action_);
        crosshairs_action_->setChecked(hover_mode_.persistentCrosshairsEnabled());
    }
}

void MainWindow::setPersistentHoverEnabled(bool enabled)
{
    hover_mode_.setHoverEnabled(enabled);
    applyHoverMode();
    persistHoverMode();
}

void MainWindow::setPersistentCrosshairsEnabled(bool enabled)
{
    hover_mode_.setCrosshairsEnabled(enabled);
    applyHoverMode();
    persistHoverMode();
}

bool MainWindow::handleHoverLetter(QKeyEvent *event, bool pressed)
{
    if (event == nullptr) {
        return false;
    }
    const auto modifiers = event->modifiers() & ~(Qt::KeypadModifier | Qt::GroupSwitchModifier);
    const bool ctrl_or_meta =
        modifiers.testFlag(Qt::ControlModifier) || modifiers.testFlag(Qt::MetaModifier)
        || modifiers.testFlag(Qt::AltModifier);
    char letter = 0;
    switch (event->key()) {
    case Qt::Key_C:
        letter = 'C';
        break;
    case Qt::Key_X:
        letter = 'X';
        break;
    case Qt::Key_H:
        letter = 'H';
        break;
    default:
        return false;
    }
    if (!hover_mode_.handleLetterKey(letter, pressed, event->isAutoRepeat(), focusBlocksHoverLetters(),
                                     ctrl_or_meta)) {
        return false;
    }
    applyHoverMode();
    if (letter == 'H' && pressed && !event->isAutoRepeat()) {
        persistHoverMode();
    }
    event->accept();
    return true;
}

bool MainWindow::handleMarkerShortcut(QKeyEvent *event)
{
    if (event == nullptr) {
        return false;
    }
    const auto modifiers = event->modifiers() & ~(Qt::KeypadModifier | Qt::GroupSwitchModifier);
    if (!modifiers.testFlag(Qt::AltModifier) || modifiers.testFlag(Qt::ControlModifier)
        || modifiers.testFlag(Qt::MetaModifier)) {
        return false;
    }
    const bool all = modifiers.testFlag(Qt::ShiftModifier);
    int direction = 0;
    int percent = kMarkerStepFinePercent;
    switch (event->key()) {
    case Qt::Key_Left:
        direction = -1;
        percent = kMarkerStepFinePercent;
        break;
    case Qt::Key_Right:
        direction = 1;
        percent = kMarkerStepFinePercent;
        break;
    case Qt::Key_Down:
        direction = -1;
        percent = kMarkerStepCoarsePercent;
        break;
    case Qt::Key_Up:
        direction = 1;
        percent = kMarkerStepCoarsePercent;
        break;
    default:
        return false;
    }
    // Owner decision D1: ignore Alt+Arrow only while a marker frequency field
    // has unsaved typing. A focused but unmodified field still nudges.
    if (marker_panel_ != nullptr && marker_panel_->focusedFrequencyHasUnsavedTyping()) {
        event->accept();
        return true;
    }
    nudgeMarkers(percent, direction, all);
    event->accept();
    return true;
}

void MainWindow::nudgeMarkers(int percent, int direction, bool all_enabled)
{
    if (marker_panel_ != nullptr) {
        marker_panel_->nudgeMarkers(percent, direction, all_enabled);
    }
}

void MainWindow::buildUi()
{
    auto *splitter = new QSplitter(this);
    auto *left_host = new QWidget(splitter);
    auto *left = new QVBoxLayout(left_host);
    serial_panel_ = new SerialControlWidget(controller_, left_host);
    connect(serial_panel_, &SerialControlWidget::driverOverrideChanged, this,
            [this](VnaDriverOverride) { persistSettings(); });
    sweep_panel_ = new SweepControlWidget(controller_, left_host);
    connect(serial_panel_, &SerialControlWidget::pointsChanged, sweep_panel_, [this](int points) {
        if (sweep_panel_ != nullptr) {
            sweep_panel_->setPointsPerSeg(points);
        }
    });
    sweep_panel_->setPointsPerSeg(serial_panel_->points());
    marker_panel_ = new MarkerControlWidget(controller_, left_host);
    connect(marker_panel_, &MarkerControlWidget::markerStyleRequested, this, &MainWindow::showMarkerStyleDialog);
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
    connect(controller_, &VnaController::deviceInfoChanged, this, [this]() { updateStatus(); });
    connect(controller_, &VnaController::connectingChanged, this, [this](bool connecting) {
        if (connecting) {
            status_connection_->setText(QStringLiteral("Connecting…"));
        } else {
            updateStatus();
        }
    });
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
    auto *open_action = file_menu->addAction(QStringLiteral("Open sweep…"), this, &MainWindow::openSweepFile);
    open_action->setShortcut(QKeySequence::Open);
    file_menu->addAction(QStringLiteral("Open reference…"), this, &MainWindow::openReferenceFile);
    recent_menu_ = file_menu->addMenu(QStringLiteral("Recent Files"));
    rebuildRecentFilesMenu();
    auto *save_action =
        file_menu->addAction(QStringLiteral("Save Touchstone…"), this, &MainWindow::saveCurrentTouchstone);
    save_action->setShortcut(QKeySequence::Save);
    file_menu->addAction(QStringLiteral("Save .s1p…"), this, [this]() { saveSweepFile(1); });
    file_menu->addAction(QStringLiteral("Save .s2p…"), this, [this]() { saveSweepFile(2); });
    auto *export_menu = file_menu->addMenu(QStringLiteral("Export"));
    auto *csv_action = export_menu->addAction(QStringLiteral("CSV (.csv)…"), this, &MainWindow::exportCsvFile);
    csv_action->setShortcut(QKeySequence(QStringLiteral("Ctrl+E")));
    export_menu->addAction(QStringLiteral("Igor Pro Text (.itx)…"), this, &MainWindow::exportIgorItxFile);
    auto *h5xp_action =
        export_menu->addAction(QStringLiteral("Igor Pro HDF5 (.h5xp)…"), this, &MainWindow::exportIgorH5xpFile);
    h5xp_action->setEnabled(isIgorH5xpSupported());
    export_menu->addAction(QStringLiteral("Chart Grid PNG (.png)…"), this, &MainWindow::exportChartGridPng);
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
    view_menu->addAction(QStringLiteral("Trace Style…"), this, &MainWindow::showTraceStyleDialog);
    view_menu->addAction(QStringLiteral("Marker Style…"), this, &MainWindow::showMarkerStyleDialog);
    view_menu->addAction(QStringLiteral("Axis Settings…"), this, &MainWindow::showAxisSettingsDialog);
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
    view_menu->addSeparator();
    hover_readout_action_ = view_menu->addAction(QStringLiteral("Show Hover Readout"));
    hover_readout_action_->setCheckable(true);
    hover_readout_action_->setChecked(hover_mode_.persistentHoverEnabled());
    hover_readout_action_->setToolTip(
        QStringLiteral("Show snapped hover values. Tap H to cycle, hold C for momentary hover."));
    connect(hover_readout_action_, &QAction::toggled, this, &MainWindow::setPersistentHoverEnabled);
    crosshairs_action_ = view_menu->addAction(QStringLiteral("Show Crosshairs"));
    crosshairs_action_->setCheckable(true);
    crosshairs_action_->setChecked(hover_mode_.persistentCrosshairsEnabled());
    crosshairs_action_->setToolTip(
        QStringLiteral("Show thin crosshair hairlines. Hold X for momentary hover with crosshairs."));
    connect(crosshairs_action_, &QAction::toggled, this, &MainWindow::setPersistentCrosshairsEnabled);
    view_menu->addSeparator();
    auto *reset_zoom = view_menu->addAction(QStringLiteral("Reset All Zooms"), this, &MainWindow::resetAllZooms);
    reset_zoom->setToolTip(QStringLiteral("Restore auto-range on every chart (Ctrl+0)"));
    reset_zoom->setShortcut(QKeySequence(QStringLiteral("Ctrl+0")));

    auto *sweep_menu = menuBar()->addMenu(QStringLiteral("&Sweep"));
    auto *single = sweep_menu->addAction(QStringLiteral("Single Sweep"), this, [this]() {
        if (sweep_panel_ != nullptr) {
            sweep_panel_->startSingleSweep();
        }
    });
    single->setShortcut(QKeySequence(Qt::Key_F5));
    auto *stop = sweep_menu->addAction(QStringLiteral("Stop"), this, [this]() {
        if (cancelActiveRubberBand()) {
            return;
        }
        if (sweep_panel_ != nullptr) {
            sweep_panel_->stopSweep();
        }
    });
    stop->setShortcut(QKeySequence(Qt::Key_Escape));

    auto *help_menu = menuBar()->addMenu(QStringLiteral("&Help"));
    auto *user_guide = help_menu->addAction(QStringLiteral("User Guide"), this, &MainWindow::openUserGuide);
    user_guide->setObjectName(QStringLiteral("helpUserGuide"));
    user_guide->setToolTip(QStringLiteral("Open the NanoVNA Saver C++ User Guide"));
    auto *about = help_menu->addAction(QStringLiteral("About"), this, &MainWindow::showAbout);
    about->setObjectName(QStringLiteral("helpAbout"));
    about->setToolTip(QStringLiteral("Show application version, license, and project links"));

    auto *toolbar = addToolBar(QStringLiteral("Main"));
    toolbar->setObjectName(QStringLiteral("mainToolbar"));
    QAction *tb_open = toolbar->addAction(QStringLiteral("Open"), this, &MainWindow::openSweepFile);
    tb_open->setObjectName(QStringLiteral("toolbarOpen"));
    tb_open->setToolTip(QStringLiteral("Open a Touchstone sweep file (Ctrl+O)"));
    QAction *tb_save = toolbar->addAction(QStringLiteral("Save"), this, &MainWindow::saveCurrentTouchstone);
    tb_save->setObjectName(QStringLiteral("toolbarSave"));
    tb_save->setToolTip(QStringLiteral("Save the current sweep as Touchstone (Ctrl+S)"));
    QAction *tb_cal = toolbar->addAction(QStringLiteral("Calibration"), this, &MainWindow::showCalibration);
    tb_cal->setObjectName(QStringLiteral("toolbarCalibration"));
    tb_cal->setToolTip(QStringLiteral("Open the calibration dialog"));
    QAction *tb_analysis = toolbar->addAction(QStringLiteral("Analysis"), this, &MainWindow::showAnalysis);
    tb_analysis->setObjectName(QStringLiteral("toolbarAnalysis"));
    tb_analysis->setToolTip(QStringLiteral("Open sweep analysis tools"));
    QAction *tb_display = toolbar->addAction(QStringLiteral("Display"), this, &MainWindow::showDisplaySettings);
    tb_display->setObjectName(QStringLiteral("toolbarDisplay"));
    tb_display->setToolTip(QStringLiteral("Choose chart layout, theme, and plot types"));

    if (QMenuBar *bar = menuBar()) {
        for (QAction *action : bar->actions()) {
            enableMenuToolTips(action->menu());
        }
    }
}

ChartWidget *MainWindow::chartPane(int index) const
{
    if (index < 0 || index >= 4) {
        return nullptr;
    }
    return panes_[static_cast<std::size_t>(index)].chart;
}

void MainWindow::setChartPaneKind(int index, ChartKind kind)
{
    replacePaneChart(index, kind);
}

ChartWidget *MainWindow::makeChart(ChartKind kind, QWidget *parent, int pane_index)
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
    case ChartKind::RealImagS11:
    case ChartKind::RealImagS21:
        chart = new RealImagChart(parent);
        break;
    }
    if (chart != nullptr) {
        chart->setChartKind(kind);
        chart->setTheme(ChartTheme::fromMode(layout_.theme));
        chart->setTraceStyles(trace_styles_);
        chart->setAxisStyle(axis_style_);
        chart->setHoverDisplay(hover_mode_.hoverEnabled(), hover_mode_.crosshairsEnabled());
        chart->setHoverMenuState(hover_mode_.persistentHoverEnabled(),
                                 hover_mode_.persistentCrosshairsEnabled());
        chart->setOverlaySettings(pane_overlays_[static_cast<std::size_t>(pane_index)]);
        connectChartSignals(chart, pane_index);
    }
    return chart;
}

void MainWindow::connectChartSignals(ChartWidget *chart, int pane_index)
{
    if (chart == nullptr) {
        return;
    }
    connect(chart, &ChartWidget::hoverChanged, hover_label_, [this](const QString &text) {
        if (hover_label_ == nullptr) {
            return;
        }
        if (!hover_mode_.hoverEnabled()) {
            hover_label_->setText(QStringLiteral("Hover readout off"));
            return;
        }
        hover_label_->setText(text.isEmpty() ? QStringLiteral("Hover a chart for live readout") : text);
    });
    connect(chart, &ChartWidget::hoverChanged, this, [this](const QString &) { updateStatus(); });
    connect(chart, &ChartWidget::plotTypeRequested, this, [this, pane_index](ChartKind requested) {
        replacePaneChart(pane_index, requested);
    });
    connect(chart, &ChartWidget::hoverReadoutToggled, this, &MainWindow::setPersistentHoverEnabled);
    connect(chart, &ChartWidget::crosshairsToggled, this, &MainWindow::setPersistentCrosshairsEnabled);
    connect(chart, &ChartWidget::markerNudgeRequested, this, &MainWindow::nudgeMarkers);
    connect(chart, &ChartWidget::popOutToggleRequested, this, [this, pane_index]() {
        toggleChartPanePopOut(pane_index);
    });
    connect(chart, &ChartWidget::traceStyleRequested, this, [this, pane_index]() {
        showTraceStyleDialogForChart(panes_[static_cast<std::size_t>(pane_index)].chart);
    });
    connect(chart, &ChartWidget::traceModifyRequested, this, [this, pane_index](int slot) {
        showTraceStyleDialogForChartSlot(panes_[static_cast<std::size_t>(pane_index)].chart,
                                         static_cast<TraceStyleSlot>(slot));
    });
    connect(chart, &ChartWidget::traceQuickEditRequested, this, &MainWindow::handleTraceQuickEdit);
    connect(chart, &ChartWidget::traceQuickEditPreviewRequested, this,
            &MainWindow::handleTraceQuickEditPreview);
    connect(chart, &ChartWidget::markerStyleRequested, this, [this, pane_index]() {
        showMarkerStyleDialogForChart(panes_[static_cast<std::size_t>(pane_index)].chart);
    });
    connect(chart, &ChartWidget::markerDragRequested, this, &MainWindow::handleMarkerDrag);
    connect(chart, &ChartWidget::markerActivated, this, [this](int id) {
        if (marker_panel_ != nullptr) {
            marker_panel_->setActiveMarkerId(id);
        }
    });
    connect(chart, &ChartWidget::axisSettingsRequested, this, [this, pane_index](int axis) {
        showAxisSettingsForChart(pane_index, axis);
    });
    connect(chart, &ChartWidget::viewportChanged, this, [this]() {
        if (axis_settings_dialog_ != nullptr && axis_settings_dialog_->isVisible()) {
            refreshAxisSettingsDialogCharts();
        }
    });
    connect(chart, &ChartWidget::axisContextChanged, this, [this, pane_index]() {
        retakeAxisPaneSnapshot(pane_index);
        if (axis_settings_dialog_ != nullptr && axis_settings_dialog_->isVisible()) {
            refreshAxisSettingsDialogCharts();
        }
    });
    connect(chart, &ChartWidget::overlaySettingsChanged, this, [this, pane_index]() {
        ChartWidget *pane_chart = panes_[static_cast<std::size_t>(pane_index)].chart;
        if (pane_chart != nullptr) {
            PaneOverlaySettings stored = pane_overlays_[static_cast<std::size_t>(pane_index)];
            const PaneOverlaySettings incoming = pane_chart->overlaySettings();
            const bool signal_changed = stored.signal != incoming.signal;
            if (pane_chart->chartKind() == ChartKind::Smith) {
                stored.smith_overlay_s21 = incoming.smith_overlay_s21;
            } else {
                stored.signal = incoming.signal;
                stored.axis = incoming.axis;
            }
            pane_overlays_[static_cast<std::size_t>(pane_index)] = stored;
            persistPaneOverlays();
            refreshOpenTraceStyleTraceList();
            refreshOpenMarkerStyleTraceColors();
            if (pane_chart->hasCartesianAxes()) {
                const ChartAxisRange live = pane_chart->cartesianAxisRange();
                if (signal_changed) {
                    ChartAxisRange &snapshot = axis_range_snapshot_[static_cast<std::size_t>(pane_index)];
                    snapshot.autoRangeRightY = live.autoRangeRightY;
                    snapshot.rightYMin = live.rightYMin;
                    snapshot.rightYMax = live.rightYMax;
                    snapshot.hasRightY = live.hasRightY;
                }
                if (axis_settings_dialog_ != nullptr && axis_settings_dialog_->isVisible()) {
                    axis_settings_dialog_->refreshRightYAvailability(pane_index, live);
                }
            }
        }
    });
}

void MainWindow::rebuildChartGrid()
{
    dockAllPoppedOutCharts();
    for (Pane &pane : panes_) {
        if (pane.cell != nullptr) {
            pane.cell->deleteLater();
            pane.cell = nullptr;
            pane.chart = nullptr;
            pane.placeholder = nullptr;
            pane.popout = nullptr;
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
            makeChart(layout_.chart_kinds[static_cast<std::size_t>(i)], cell, i);
        cell_layout->addWidget(panes_[static_cast<std::size_t>(i)].chart, 1);
        grid_->addWidget(cell, i / columns, i % columns);
    }
    applySweepToCharts();
    for (Pane &pane : panes_) {
        if (pane.chart != nullptr) {
            pane.chart->refreshHoverFromCursor();
        }
    }
    // Rebuilt charts are a new axis baseline. Dialog and MainWindow snapshots
    // must refer to those widgets, and Cancel must not restore ranges from the
    // destroyed charts.
    if (axis_edit_open_ && axis_settings_dialog_ != nullptr && axis_settings_dialog_->isVisible()) {
        for (int i = 0; i < 4; ++i) {
            retakeAxisPaneSnapshot(i);
        }
        refreshAxisSettingsDialogCharts();
    }
}

void MainWindow::replacePaneChart(int index, ChartKind kind)
{
    const int slot_count = gridSlotCount(layout_.grid);
    if (index < 0 || index >= slot_count) {
        return;
    }
    layout_.chart_kinds[static_cast<std::size_t>(index)] = kind;
    Pane &pane = panes_[static_cast<std::size_t>(index)];
    if (pane.cell == nullptr) {
        rebuildChartGrid();
        persistSettings();
        return;
    }
    const bool popped = pane.popout != nullptr;
    if (pane.chart != nullptr) {
        if (popped) {
            pane.popout->takeChart();
        } else if (QLayout *cell_layout = pane.cell->layout()) {
            cell_layout->removeWidget(pane.chart);
        }
        pane.chart->hide();
        pane.chart->setParent(nullptr);
        pane.chart->deleteLater();
        pane.chart = nullptr;
    }
    pane.chart = makeChart(kind, popped ? static_cast<QWidget *>(pane.popout) : pane.cell, index);
    if (pane.chart != nullptr) {
        if (popped) {
            pane.popout->setChart(pane.chart);
            pane.popout->setChartTitle(pane.chart->chartTitle());
            if (pane.placeholder != nullptr) {
                pane.placeholder->setChartTitle(pane.chart->chartTitle());
            }
        } else if (auto *cell_layout = qobject_cast<QVBoxLayout *>(pane.cell->layout())) {
            cell_layout->addWidget(pane.chart, 1);
        }
        feedChart(pane.chart, kind);
        pane.chart->refreshHoverFromCursor();
    }
    retakeAxisPaneSnapshot(index);
    if (axis_settings_dialog_ != nullptr && axis_settings_dialog_->isVisible()) {
        refreshAxisSettingsDialogCharts();
    }
    refreshOpenTraceStyleTraceList();
    refreshOpenMarkerStyleTraceColors();
    persistSettings();
}

void MainWindow::feedChart(ChartWidget *chart, ChartKind kind)
{
    if (chart == nullptr) {
        return;
    }
    const bool use_s21 = chartKindUsesS21(kind);
    chart->setPortSweeps(controller_->liveS11(), controller_->liveS21(), controller_->referenceS11(),
                         controller_->referenceS21());
    chart->setLiveData(use_s21 ? controller_->liveS21() : controller_->liveS11());
    chart->setReferenceData(use_s21 ? controller_->referenceS21() : controller_->referenceS11());
    chart->markers().setMarkers(controller_->markers().markers());
    chart->setTheme(ChartTheme::fromMode(layout_.theme));
    chart->setTraceStyles(trace_styles_);
    chart->setAxisStyle(axis_style_);
    chart->update();
}

void MainWindow::applySweepToCharts()
{
    if (controller_ == nullptr) {
        return;
    }
    controller_->markers().applyThemeDefaults(ChartThemeMode::Dark, layout_.theme);
    syncCommittedMarkerRoster();
    const int slot_count = gridSlotCount(layout_.grid);
    for (int i = 0; i < slot_count; ++i) {
        feedChart(panes_[static_cast<std::size_t>(i)].chart,
                  layout_.chart_kinds[static_cast<std::size_t>(i)]);
    }
    if (marker_panel_ != nullptr) {
        marker_panel_->refresh();
    }
    if (marker_style_dialog_ != nullptr && marker_style_dialog_->isVisible() && controller_ != nullptr) {
        marker_style_dialog_->setTraceStyles(trace_styles_);
        marker_style_dialog_->syncLiveMarkers(controller_->markers().markers());
        refreshOpenMarkerStyleTraceColors();
    }
    refreshOpenTraceStyleTraceList();
    for (Pane &pane : panes_) {
        if (pane.chart != nullptr) {
            pane.chart->refreshHoverFromCursor();
        }
    }
}

void MainWindow::applyTheme()
{
    if (layout_.theme != applied_theme_mode_) {
        retargetTraceStyleSetColors(trace_styles_, applied_theme_mode_, layout_.theme);
        retargetTraceStyleSetColors(committed_trace_styles_, applied_theme_mode_, layout_.theme);
        if (controller_ != nullptr) {
            controller_->markers().applyThemeDefaults(applied_theme_mode_, layout_.theme);
        }
        for (std::size_t i = 0; i < committed_marker_styles_.size(); ++i) {
            MarkerVisualStyle style = committed_marker_styles_[i].visualStyle();
            retargetMarkerVisualStyleColors(style, static_cast<int>(i), applied_theme_mode_, layout_.theme);
            committed_marker_styles_[i].applyVisualStyle(style);
        }
        applied_theme_mode_ = layout_.theme;
        persistTraceStyles();
        persistMarkerStyles();
        if (trace_style_dialog_ != nullptr) {
            trace_style_dialog_->applyThemeChange(layout_.theme);
        }
        if (marker_style_dialog_ != nullptr) {
            marker_style_dialog_->setTraceStyles(trace_styles_);
            marker_style_dialog_->applyThemeChange(layout_.theme);
        }
    }
    const ChartTheme theme = ChartTheme::fromMode(layout_.theme);
    QPalette palette;
    palette.setColor(QPalette::Window, theme.background);
    palette.setColor(QPalette::WindowText, theme.text);
    palette.setColor(QPalette::Base, theme.plot_background);
    palette.setColor(QPalette::Text, theme.text);
    palette.setColor(QPalette::Button, theme.plot_background);
    palette.setColor(QPalette::ButtonText, theme.text);
    palette.setColor(QPalette::Link, layout_.theme == ChartThemeMode::Light ? QColor(0x1a, 0x5f, 0xb4)
                                                                            : QColor(0x99, 0xc1, 0xf1));
    palette.setColor(QPalette::LinkVisited,
                     layout_.theme == ChartThemeMode::Light ? QColor(0x1a, 0x5f, 0xb4)
                                                            : QColor(0x99, 0xc1, 0xf1));
    qApp->setPalette(palette);
    applySweepToCharts();
}

void MainWindow::applyLayout(const DisplayLayout &layout)
{
    const bool panes_changed =
        layout.grid != layout_.grid || layout.chart_kinds != layout_.chart_kinds;
    layout_ = layout;
    applyTheme();
    if (panes_changed) {
        rebuildChartGrid();
    }
    if (axis_settings_dialog_ != nullptr && axis_settings_dialog_->isVisible()) {
        refreshAxisSettingsDialogCharts();
    }
}

void MainWindow::setDisplayLayout(const DisplayLayout &layout)
{
    applyLayout(layout);
    persistSettings();
}

void MainWindow::updateStatus()
{
    if (controller_->isConnecting()) {
        status_connection_->setText(QStringLiteral("Connecting…"));
    } else if (controller_->isConnected()) {
        const DeviceInfo &info = controller_->deviceInfo();
        status_connection_->setText(
            QStringLiteral("Connected: %1  %2 – %3")
                .arg(info.name, formatFrequency(static_cast<double>(info.min_freq_hz)),
                     formatFrequency(static_cast<double>(info.max_freq_hz))));
    } else {
        status_connection_->setText(QStringLiteral("Disconnected"));
    }
    status_calibration_->setText(controller_->calibrationSummary());
    const SweepSettings settings = controller_->sweepSettings();
    status_sweep_->setText(QStringLiteral("%1 pts × %2 seg")
                               .arg(settings.points())
                               .arg(settings.segments()));
}

void MainWindow::persistSettings()
{
    QSettings settings;
    saveDisplayLayout(settings, layout_);
    saveTraceStyles(settings, committed_trace_styles_);
    saveAxisStyleSettings(settings, committed_axis_style_);
    if (controller_ != nullptr) {
        saveMarkerStyles(settings, committedMarkerStylesForPersist());
    }
    savePaneOverlaySettings(settings, pane_overlays_);
    PersistedHoverSettings hover;
    hover.show_hover_readout = hover_mode_.persistentHoverEnabled();
    hover.show_crosshairs = hover_mode_.persistentCrosshairsEnabled();
    saveHoverSettings(settings, hover);
    settings.setValue(QStringLiteral("window/geometry"), saveGeometry());
    if (sweep_panel_ != nullptr) {
        PersistedSweepSettings sweep = sweep_panel_->persistedSettings();
        if (serial_panel_ != nullptr) {
            sweep.points = serial_panel_->points();
        }
        saveSweepSettings(settings, sweep);
    }
    if (serial_panel_ != nullptr) {
        saveDriverOverride(settings, serial_panel_->driverOverride());
    }
}

void MainWindow::restoreSettings()
{
    QSettings settings;
    layout_ = loadDisplayLayout(settings);
    trace_styles_ = loadTraceStyles(settings, layout_.theme);
    committed_trace_styles_ = trace_styles_;
    axis_style_ = loadAxisStyleSettings(settings);
    committed_axis_style_ = axis_style_;
    pane_overlays_ = loadPaneOverlaySettings(settings);
    if (controller_ != nullptr) {
        loadMarkerStyles(settings, controller_->markers(), layout_.theme);
        committed_marker_styles_ = controller_->markers().markers();
    }
    applied_theme_mode_ = layout_.theme;
    const PersistedHoverSettings hover = loadHoverSettings(settings);
    hover_mode_.setPersistentMode(sanitizeHoverMode(hover.show_hover_readout, hover.show_crosshairs));
    const QByteArray geometry = settings.value(QStringLiteral("window/geometry")).toByteArray();
    if (!geometry.isEmpty()) {
        restoreGeometry(geometry);
    }
}

void MainWindow::applyPersistedSweep()
{
    QSettings settings;
    const PersistedSweepSettings sweep = loadSweepSettings(settings);
    if (sweep_panel_ != nullptr) {
        sweep_panel_->applyPersisted(sweep);
    }
    if (serial_panel_ != nullptr) {
        serial_panel_->setPoints(sweep.points);
        serial_panel_->setDriverOverride(loadDriverOverride(settings));
    }
    if (controller_ != nullptr) {
        controller_->setSweepRange(sweep.start_hz, sweep.stop_hz, sweep.segments, sweep.points);
        controller_->setSweepMode(sweep.mode, sweep.avg_count, sweep.trunc_count);
        controller_->setAverageCombineMode(sweep.combine_mode);
    }
    if (sweep_panel_ != nullptr && serial_panel_ != nullptr) {
        sweep_panel_->setPointsPerSeg(serial_panel_->points());
    }
}

void MainWindow::rememberRecent(const QString &path)
{
    QSettings settings;
    rememberRecentFile(settings, path);
    rebuildRecentFilesMenu();
}

void MainWindow::rebuildRecentFilesMenu()
{
    if (recent_menu_ == nullptr) {
        return;
    }
    recent_menu_->clear();
    QSettings settings;
    const QStringList recent = loadRecentFiles(settings);
    if (recent.isEmpty()) {
        auto *empty = recent_menu_->addAction(QStringLiteral("(empty)"));
        empty->setEnabled(false);
    } else {
        for (const QString &path : recent) {
            if (path.trimmed().isEmpty()) {
                continue;
            }
            QString label = QFileInfo(path).fileName();
            label.replace(QLatin1Char('&'), QStringLiteral("&&"));
            recent_menu_->addAction(label, this, [this, path]() { openSweepPath(path); });
        }
    }
    recent_menu_->addSeparator();
    recent_menu_->addAction(QStringLiteral("Clear Recent"), this, &MainWindow::clearRecentFiles);
}

void MainWindow::clearRecentFiles()
{
    QSettings settings;
    nanovna::clearRecentFiles(settings);
    rebuildRecentFilesMenu();
}

void MainWindow::openSweepFile()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open sweep"), {}, QStringLiteral("Touchstone (*.s1p *.s2p)"));
    if (path.isEmpty()) {
        return;
    }
    openSweepPath(path);
}

void MainWindow::openSweepPath(const QString &path)
{
    if (!QFileInfo::exists(path)) {
        QSettings settings;
        forgetRecentFile(settings, path);
        rebuildRecentFilesMenu();
        QMessageBox::warning(this, QStringLiteral("Open sweep"),
                             QStringLiteral("File not found: %1").arg(path));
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

bool MainWindow::ensureCompletedSweep(const QString &title, const QString &action)
{
    if (controller_->hasCompletedRawSweep()) {
        return true;
    }
    QMessageBox::warning(this, title, QStringLiteral("%1 requires a completed sweep").arg(action));
    return false;
}

void MainWindow::saveSweepFile(int ports)
{
    if (!ensureCompletedSweep(QStringLiteral("Save sweep"), QStringLiteral("Save"))) {
        return;
    }
    const QString filter = ports >= 2 ? QStringLiteral("Touchstone (*.s2p)")
                                      : QStringLiteral("Touchstone (*.s1p)");
    const QString path = resolveSaveFilePath(
        this, QFileDialog::getSaveFileName(this, QStringLiteral("Save sweep"), {}, filter),
        ports >= 2 ? QStringLiteral(".s2p") : QStringLiteral(".s1p"), QStringLiteral("Save sweep"));
    if (path.isEmpty()) {
        return;
    }
    QString error;
    if (!controller_->saveTouchstone(path, ports, &error)) {
        QMessageBox::warning(this, QStringLiteral("Save sweep"), error);
    }
}

void MainWindow::saveCurrentTouchstone()
{
    const int ports = controller_->liveS21().empty() ? 1 : 2;
    saveSweepFile(ports);
}

void MainWindow::saveScreenshot()
{
    exportChartGridPng();
}

void MainWindow::exportCsvFile()
{
    if (!ensureCompletedSweep(QStringLiteral("Export CSV"), QStringLiteral("Export"))) {
        return;
    }
    const QString path = resolveSaveFilePath(
        this,
        QFileDialog::getSaveFileName(this, QStringLiteral("Export CSV"), {}, QStringLiteral("CSV (*.csv)")),
        QStringLiteral(".csv"), QStringLiteral("Export CSV"));
    if (path.isEmpty()) {
        return;
    }
    if (!ensureCompletedSweep(QStringLiteral("Export CSV"), QStringLiteral("Export"))) {
        return;
    }
    SweepExportData sweep;
    sweep.s11 = controller_->completedS11();
    sweep.s21 = controller_->completedS21();
    QString error;
    if (!exportCsv(path, sweep, &error)) {
        QMessageBox::warning(this, QStringLiteral("Export CSV"), error);
    }
}

void MainWindow::exportIgorItxFile()
{
    if (!ensureCompletedSweep(QStringLiteral("Export Igor Pro Text"), QStringLiteral("Export"))) {
        return;
    }
    const QString path = resolveSaveFilePath(
        this,
        QFileDialog::getSaveFileName(this, QStringLiteral("Export Igor Pro Text"), {},
                                     QStringLiteral("Igor Pro Text (*.itx)")),
        QStringLiteral(".itx"), QStringLiteral("Export Igor Pro Text"));
    if (path.isEmpty()) {
        return;
    }
    if (!ensureCompletedSweep(QStringLiteral("Export Igor Pro Text"), QStringLiteral("Export"))) {
        return;
    }
    SweepExportData sweep;
    sweep.s11 = controller_->completedS11();
    sweep.s21 = controller_->completedS21();
    QString error;
    if (!exportIgorItx(path, sweep, &error)) {
        QMessageBox::warning(this, QStringLiteral("Export Igor Pro Text"), error);
    }
}

void MainWindow::exportIgorH5xpFile()
{
    if (!isIgorH5xpSupported()) {
        QMessageBox::information(this, QStringLiteral("Export Igor Pro HDF5"),
                                 QStringLiteral("HDF5 .h5xp export was not compiled in."));
        return;
    }
    if (!ensureCompletedSweep(QStringLiteral("Export Igor Pro HDF5"), QStringLiteral("Export"))) {
        return;
    }
    const QString path = resolveSaveFilePath(
        this,
        QFileDialog::getSaveFileName(this, QStringLiteral("Export Igor Pro HDF5"), {},
                                     QStringLiteral("Igor Pro HDF5 (*.h5xp)")),
        QStringLiteral(".h5xp"), QStringLiteral("Export Igor Pro HDF5"));
    if (path.isEmpty()) {
        return;
    }
    if (!ensureCompletedSweep(QStringLiteral("Export Igor Pro HDF5"), QStringLiteral("Export"))) {
        return;
    }
    SweepExportData sweep;
    sweep.s11 = controller_->completedS11();
    sweep.s21 = controller_->completedS21();
    QString error;
    if (!exportIgorH5xp(path, sweep, &error)) {
        QMessageBox::warning(this, QStringLiteral("Export Igor Pro HDF5"), error);
    }
}

void MainWindow::exportChartGridPng()
{
    const QString path = resolveSaveFilePath(
        this,
        QFileDialog::getSaveFileName(this, QStringLiteral("Export Chart Grid PNG"), {},
                                     QStringLiteral("PNG (*.png)")),
        QStringLiteral(".png"), QStringLiteral("Export Chart Grid PNG"));
    if (path.isEmpty()) {
        return;
    }
    const QPixmap pixmap = grid_host_ != nullptr ? grid_host_->grab() : grab();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || !pixmap.save(&file, "PNG") || !file.commit()) {
        QMessageBox::warning(this, QStringLiteral("Export Chart Grid PNG"),
                             QStringLiteral("Failed to write %1").arg(path));
    }
}

void MainWindow::resetAllZooms()
{
    for (Pane &pane : panes_) {
        if (pane.chart != nullptr) {
            pane.chart->resetZoom();
        }
    }
    if (axis_settings_dialog_ != nullptr && axis_settings_dialog_->isVisible()) {
        refreshAxisSettingsDialogCharts();
    }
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

void MainWindow::showAbout()
{
    if (about_dialog_ == nullptr) {
        about_dialog_ = new AboutDialog(this);
    }
    about_dialog_->show();
    about_dialog_->raise();
}

void MainWindow::openUserGuide()
{
    const QUrl url = AboutDialog::userGuideUrl();
    if (!QDesktopServices::openUrl(url)) {
        QMessageBox::information(this, QStringLiteral("User Guide"),
                                 QStringLiteral("Open the User Guide at:\n%1").arg(url.toString()));
    }
}

bool MainWindow::isChartPanePoppedOut(int index) const
{
    if (index < 0 || index >= 4) {
        return false;
    }
    return panes_[static_cast<std::size_t>(index)].popout != nullptr;
}

ChartPopoutWindow *MainWindow::chartPopoutWindow(int index) const
{
    if (index < 0 || index >= 4) {
        return nullptr;
    }
    return panes_[static_cast<std::size_t>(index)].popout;
}

ChartPopoutPlaceholder *MainWindow::chartPopoutPlaceholder(int index) const
{
    if (index < 0 || index >= 4) {
        return nullptr;
    }
    return panes_[static_cast<std::size_t>(index)].placeholder;
}

void MainWindow::toggleChartPanePopOut(int index)
{
    if (isChartPanePoppedOut(index)) {
        dockChartPane(index);
    } else {
        popOutChartPane(index);
    }
}

void MainWindow::popOutChartPane(int index)
{
    const int slot_count = gridSlotCount(layout_.grid);
    if (index < 0 || index >= slot_count) {
        return;
    }
    Pane &pane = panes_[static_cast<std::size_t>(index)];
    if (pane.chart == nullptr || pane.cell == nullptr || pane.popout != nullptr) {
        return;
    }
    if (QLayout *cell_layout = pane.cell->layout()) {
        cell_layout->removeWidget(pane.chart);
    }
    pane.placeholder = new ChartPopoutPlaceholder(index, pane.cell);
    pane.placeholder->setChartTitle(pane.chart->chartTitle());
    connect(pane.placeholder, &ChartPopoutPlaceholder::dockBackRequested, this,
            &MainWindow::dockChartPane);
    if (auto *cell_layout = qobject_cast<QVBoxLayout *>(pane.cell->layout())) {
        cell_layout->addWidget(pane.placeholder, 1);
    }
    pane.popout = new ChartPopoutWindow(index, this);
    pane.popout->setChart(pane.chart);
    connect(pane.popout, &ChartPopoutWindow::dockBackRequested, this, &MainWindow::dockChartPane);
    pane.popout->show();
    pane.popout->raise();
}

void MainWindow::attachChartToPane(int index)
{
    Pane &pane = panes_[static_cast<std::size_t>(index)];
    if (pane.chart == nullptr || pane.cell == nullptr) {
        return;
    }
    pane.chart->setPoppedOut(false);
    pane.chart->setParent(pane.cell);
    if (auto *cell_layout = qobject_cast<QVBoxLayout *>(pane.cell->layout())) {
        cell_layout->addWidget(pane.chart, 1);
    }
    pane.chart->show();
}

void MainWindow::closePopoutWindow(int index)
{
    Pane &pane = panes_[static_cast<std::size_t>(index)];
    if (pane.popout != nullptr) {
        pane.popout->setAllowClose(true);
        pane.popout->hide();
        pane.popout->deleteLater();
        pane.popout = nullptr;
    }
    if (pane.placeholder != nullptr) {
        if (QLayout *cell_layout = pane.cell != nullptr ? pane.cell->layout() : nullptr) {
            cell_layout->removeWidget(pane.placeholder);
        }
        pane.placeholder->hide();
        pane.placeholder->deleteLater();
        pane.placeholder = nullptr;
    }
}

void MainWindow::dockChartPane(int index)
{
    if (index < 0 || index >= 4) {
        return;
    }
    Pane &pane = panes_[static_cast<std::size_t>(index)];
    if (pane.popout == nullptr) {
        return;
    }
    if (pane.chart != nullptr && pane.popout->chart() == pane.chart) {
        pane.popout->takeChart();
    }
    closePopoutWindow(index);
    attachChartToPane(index);
    if (!shutting_down_ && pane.chart != nullptr) {
        pane.chart->refreshHoverFromCursor();
    }
}

void MainWindow::dockAllPoppedOutCharts()
{
    for (int i = 0; i < 4; ++i) {
        if (isChartPanePoppedOut(i)) {
            dockChartPane(i);
        }
    }
}

void MainWindow::applyTraceStylesToCharts(bool sync_dialog)
{
    for (Pane &pane : panes_) {
        if (pane.chart != nullptr) {
            pane.chart->setTraceStyles(trace_styles_);
        }
    }
    if (sync_dialog && trace_style_dialog_ != nullptr) {
        trace_style_dialog_->setThemeMode(layout_.theme);
        trace_style_dialog_->setStyles(trace_styles_);
    }
    refreshOpenMarkerStyleTraceColors();
}

void MainWindow::persistTraceStyles()
{
    QSettings settings;
    saveTraceStyles(settings, committed_trace_styles_);
}

void MainWindow::persistPaneOverlays()
{
    QSettings settings;
    savePaneOverlaySettings(settings, pane_overlays_);
}

void MainWindow::previewTraceStyles(const TraceStyleSet &styles)
{
    trace_styles_.primary = sanitizeTraceStyle(styles.primary, defaultPrimaryTraceStyle(layout_.theme));
    trace_styles_.reference =
        sanitizeTraceStyle(styles.reference, defaultReferenceTraceStyle(layout_.theme));
    trace_styles_.overlay = sanitizeTraceStyle(styles.overlay, defaultOverlayTraceStyle(layout_.theme));
    trace_styles_.tertiary =
        sanitizeTraceStyle(styles.tertiary, defaultTertiaryTraceStyle(layout_.theme));
    applyTraceStylesToCharts(false);
}

void MainWindow::commitTraceStyles(const TraceStyleSet &styles)
{
    previewTraceStyles(styles);
    committed_trace_styles_ = trace_styles_;
    persistTraceStyles();
}

void MainWindow::revertUnconfirmedTracePreview()
{
    if (trace_styles_ == committed_trace_styles_) {
        return;
    }
    trace_styles_ = committed_trace_styles_;
    applyTraceStylesToCharts(true);
}

void MainWindow::setTraceStyles(const TraceStyleSet &styles)
{
    commitTraceStyles(styles);
}

TraceStyleDialog *MainWindow::traceStyleDialog()
{
    showTraceStyleDialog();
    return trace_style_dialog_;
}

void MainWindow::showTraceStyleDialog()
{
    presentTraceStyleDialog(nullptr);
}

void MainWindow::showTraceStyleDialogForChart(ChartWidget *chart)
{
    presentTraceStyleDialog(chart);
}

void MainWindow::showTraceStyleDialogForChartSlot(ChartWidget *chart, TraceStyleSlot slot)
{
    presentTraceStyleDialog(chart);
    if (trace_style_dialog_ != nullptr) {
        trace_style_dialog_->selectSlot(slot);
    }
}

void MainWindow::handleTraceQuickEdit(int slot_value, int field_value, const TraceStyle &patch)
{
    const auto slot = static_cast<TraceStyleSlot>(slot_value);
    const auto field = static_cast<TraceQuickEditField>(field_value);
    TraceStyle live = traceStyleForSlot(trace_styles_, slot);
    TraceStyle committed = traceStyleForSlot(committed_trace_styles_, slot);
    applyTraceQuickEdit(live, field, patch);
    applyTraceQuickEdit(committed, field, patch);
    live = sanitizeTraceStyle(live, traceStyleForSlot(trace_styles_, slot));
    committed = sanitizeTraceStyle(committed, traceStyleForSlot(committed_trace_styles_, slot));
    setTraceStyleForSlot(trace_styles_, slot, live);
    setTraceStyleForSlot(committed_trace_styles_, slot, committed);
    applyTraceStylesToCharts(false);
    persistTraceStyles();
    if (trace_style_dialog_ != nullptr && trace_style_dialog_->isVisible()) {
        trace_style_dialog_->syncQuickEdit(slot, field, patch);
    }
    for (Pane &pane : panes_) {
        if (pane.chart != nullptr) {
            pane.chart->refreshHoverFromCursor();
        }
    }
}

void MainWindow::handleTraceQuickEditPreview(int slot_value, int field_value, const TraceStyle &patch)
{
    const auto slot = static_cast<TraceStyleSlot>(slot_value);
    const auto field = static_cast<TraceQuickEditField>(field_value);
    TraceStyle live = traceStyleForSlot(trace_styles_, slot);
    applyTraceQuickEdit(live, field, patch);
    live = sanitizeTraceStyle(live, traceStyleForSlot(trace_styles_, slot));
    setTraceStyleForSlot(trace_styles_, slot, live);
    applyTraceStylesToCharts(false);
    for (Pane &pane : panes_) {
        if (pane.chart != nullptr) {
            pane.chart->refreshHoverFromCursor();
        }
    }
}

int MainWindow::paneIndexForChart(const ChartWidget *chart) const
{
    if (chart == nullptr) {
        return -1;
    }
    for (int i = 0; i < 4; ++i) {
        if (panes_[static_cast<std::size_t>(i)].chart == chart) {
            return i;
        }
    }
    return -1;
}

bool MainWindow::hasReferenceSweep() const
{
    if (controller_ == nullptr) {
        return false;
    }
    return !controller_->referenceS11().empty() || !controller_->referenceS21().empty();
}

std::vector<TraceStyleListEntry> MainWindow::globalTraceStyleEntriesForUi() const
{
    return globalTraceStyleEntries(hasReferenceSweep());
}

ChartWidget *MainWindow::markerStyleSourceChart() const
{
    if (marker_style_pane_index_ >= 0 && marker_style_pane_index_ < 4) {
        ChartWidget *chart = panes_[static_cast<std::size_t>(marker_style_pane_index_)].chart;
        if (chart != nullptr && chart->drawsFrequencyMarkers()) {
            return chart;
        }
    }
    const int slot_count = gridSlotCount(layout_.grid);
    for (int i = 0; i < slot_count; ++i) {
        ChartWidget *chart = panes_[static_cast<std::size_t>(i)].chart;
        if (chart != nullptr && chart->drawsFrequencyMarkers() && chart->isVisible()) {
            return chart;
        }
    }
    for (int i = 0; i < slot_count; ++i) {
        ChartWidget *chart = panes_[static_cast<std::size_t>(i)].chart;
        if (chart != nullptr && chart->drawsFrequencyMarkers()) {
            return chart;
        }
    }
    return nullptr;
}

ChartWidget *MainWindow::markerStyleSourceChartForMarker(const ChartMarker &marker) const
{
    if (marker_style_pane_index_ >= 0) {
        return markerStyleSourceChart();
    }
    const int slot_count = gridSlotCount(layout_.grid);
    const auto visit = [&](bool visible_only, auto predicate) -> ChartWidget * {
        for (int i = 0; i < slot_count; ++i) {
            ChartWidget *chart = panes_[static_cast<std::size_t>(i)].chart;
            if (chart == nullptr || !chart->drawsFrequencyMarkers()) {
                continue;
            }
            if (visible_only && !chart->isVisible()) {
                continue;
            }
            if (predicate(chart)) {
                return chart;
            }
        }
        return nullptr;
    };
    if (ChartWidget *chart = visit(true, [&](ChartWidget *candidate) {
            return candidate->markerSlotVisible(marker.trace_slot);
        })) {
        return chart;
    }
    if (ChartWidget *chart = visit(false, [&](ChartWidget *candidate) {
            return candidate->markerSlotVisible(marker.trace_slot);
        })) {
        return chart;
    }
    if (ChartWidget *chart = visit(true, [&](ChartWidget *candidate) {
            ChartMarker probe = marker;
            if (const auto live = candidate->markers().marker(marker.id)) {
                probe.trace_slot = live->trace_slot;
            }
            return candidate->markerAnchorDrawable(probe);
        })) {
        return chart;
    }
    if (ChartWidget *chart = visit(false, [&](ChartWidget *candidate) {
            ChartMarker probe = marker;
            if (const auto live = candidate->markers().marker(marker.id)) {
                probe.trace_slot = live->trace_slot;
            }
            return candidate->markerAnchorDrawable(probe);
        })) {
        return chart;
    }
    return markerStyleSourceChart();
}

void MainWindow::refreshOpenMarkerStyleTraceColors()
{
    if (marker_style_dialog_ == nullptr || !marker_style_dialog_->isVisible()) {
        return;
    }
    marker_style_dialog_->setTraceStyles(trace_styles_);
    const auto markers = marker_style_dialog_->markers();
    std::vector<QColor> colors;
    colors.reserve(markers.size());
    for (const ChartMarker &marker : markers) {
        ChartWidget *chart = markerStyleSourceChartForMarker(marker);
        if (chart != nullptr) {
            ChartMarker probe = marker;
            probe.match_line_color = true;
            if (const auto live = chart->markers().marker(marker.id)) {
                probe.trace_slot = live->trace_slot;
            }
            colors.push_back(chart->resolvedFrequencyMarkerColor(probe));
        } else {
            colors.push_back(marker.match_line_color
                                 ? matchedMarkerTraceColor(trace_styles_, marker.trace_slot)
                                 : marker.color);
        }
    }
    marker_style_dialog_->setMatchedMarkerColors(colors);
}

void MainWindow::refreshOpenTraceStyleTraceList()
{
    if (trace_style_dialog_ == nullptr || !trace_style_dialog_->isVisible()) {
        return;
    }
    if (trace_style_pane_index_ < 0) {
        trace_style_dialog_->setTraceEntries(globalTraceStyleEntriesForUi());
        return;
    }
    ChartWidget *chart = panes_[static_cast<std::size_t>(trace_style_pane_index_)].chart;
    if (chart == nullptr) {
        return;
    }
    trace_style_dialog_->setTraceEntries(chart->traceStyleEntries());
}

void MainWindow::presentTraceStyleDialog(ChartWidget *chart)
{
    const auto entries =
        chart != nullptr ? chart->traceStyleEntries() : globalTraceStyleEntriesForUi();
    trace_style_pane_index_ = paneIndexForChart(chart);
    if (trace_style_dialog_ != nullptr && trace_style_dialog_->isVisible()) {
        trace_style_dialog_->setTraceEntries(entries);
        trace_style_dialog_->raise();
        trace_style_dialog_->activateWindow();
        return;
    }
    if (trace_style_dialog_ == nullptr) {
        trace_style_dialog_ = new TraceStyleDialog(trace_styles_, layout_.theme, this);
        connect(trace_style_dialog_, &TraceStyleDialog::stylesApplied, this,
                &MainWindow::previewTraceStyles);
        connect(trace_style_dialog_, &TraceStyleDialog::stylesCommitted, this,
                &MainWindow::commitTraceStyles);
    } else {
        trace_style_dialog_->setThemeMode(layout_.theme);
        trace_style_dialog_->setStyles(trace_styles_);
    }
    trace_style_dialog_->setTraceEntries(entries);
    trace_style_dialog_->beginEdit();
    trace_style_dialog_->show();
    trace_style_dialog_->raise();
    trace_style_dialog_->activateWindow();
}

void MainWindow::applyAxisStyleToCharts(bool sync_dialog)
{
    for (Pane &pane : panes_) {
        if (pane.chart != nullptr) {
            pane.chart->setAxisStyle(axis_style_);
        }
    }
    if (sync_dialog && axis_settings_dialog_ != nullptr) {
        axis_settings_dialog_->setStyle(axis_style_);
        refreshAxisSettingsDialogCharts();
    }
}

void MainWindow::persistAxisStyle()
{
    QSettings settings;
    saveAxisStyleSettings(settings, committed_axis_style_);
}

void MainWindow::previewAxisSettings(const AxisStyleSettings &style, int pane_index,
                                     const ChartAxisRange &range, bool apply_range)
{
    if (axis_settings_dialog_ != nullptr) {
        axis_settings_dialog_->setApplyingPreview(true);
    }
    axis_style_ = sanitizeAxisStyleSettings(style);
    applyAxisStyleToCharts(false);
    if (apply_range && pane_index >= 0 && pane_index < 4) {
        ChartWidget *chart = panes_[static_cast<std::size_t>(pane_index)].chart;
        if (chart != nullptr && chart->hasCartesianAxes()) {
            chart->applyCartesianAxisRange(range);
        }
    }
    if (axis_settings_dialog_ != nullptr) {
        axis_settings_dialog_->setApplyingPreview(false);
    }
}

void MainWindow::commitAxisStyle(const AxisStyleSettings &style)
{
    previewAxisSettings(style, -1, ChartAxisRange{}, false);
    committed_axis_style_ = axis_style_;
    persistAxisStyle();
    for (int i = 0; i < 4; ++i) {
        ChartWidget *chart = panes_[static_cast<std::size_t>(i)].chart;
        axis_range_snapshot_[static_cast<std::size_t>(i)] =
            chart != nullptr ? chart->cartesianAxisRange() : ChartAxisRange{};
    }
}

void MainWindow::revertUnconfirmedAxisPreview()
{
    if (!axis_edit_open_ && (axis_settings_dialog_ == nullptr || !axis_settings_dialog_->isVisible())) {
        if (axis_style_ == committed_axis_style_) {
            return;
        }
    }
    axis_style_ = committed_axis_style_;
    applyAxisStyleToCharts(true);
    if (axis_edit_open_ || (axis_settings_dialog_ != nullptr && axis_settings_dialog_->isVisible())) {
        for (int i = 0; i < 4; ++i) {
            ChartWidget *chart = panes_[static_cast<std::size_t>(i)].chart;
            if (chart == nullptr || !chart->hasCartesianAxes()) {
                continue;
            }
            const ChartAxisRange snapshot = axis_range_snapshot_[static_cast<std::size_t>(i)];
            if (axis_settings_dialog_ == nullptr) {
                chart->applyCartesianAxisRange(snapshot);
                continue;
            }
            const bool restore_x = axis_settings_dialog_->axisEdited(i, true);
            const bool restore_y = axis_settings_dialog_->axisEdited(i, false);
            const bool restore_right_y = axis_settings_dialog_->rightYEdited(i);
            if (!restore_x && !restore_y && !restore_right_y) {
                continue;
            }
            chart->applyCartesianAxisRange(
                restoreEditedChartAxes(chart->cartesianAxisRange(), snapshot, restore_x, restore_y,
                                       restore_right_y));
        }
    }
    axis_edit_open_ = false;
}

void MainWindow::retakeAxisPaneSnapshot(int pane_index)
{
    if (pane_index < 0 || pane_index >= 4) {
        return;
    }
    ChartWidget *chart = panes_[static_cast<std::size_t>(pane_index)].chart;
    const ChartAxisRange range =
        chart != nullptr && chart->hasCartesianAxes() ? chart->cartesianAxisRange() : ChartAxisRange{};
    axis_range_snapshot_[static_cast<std::size_t>(pane_index)] = range;
    if (axis_settings_dialog_ != nullptr) {
        axis_settings_dialog_->retakePaneSnapshot(pane_index, range);
    }
}

void MainWindow::refreshAxisSettingsDialogCharts()
{
    if (axis_settings_dialog_ == nullptr) {
        return;
    }
    QVector<AxisDialogChart> charts;
    const int slot_count = gridSlotCount(layout_.grid);
    for (int i = 0; i < slot_count; ++i) {
        ChartWidget *chart = panes_[static_cast<std::size_t>(i)].chart;
        if (chart == nullptr || !chart->hasCartesianAxes()) {
            continue;
        }
        AxisDialogChart entry;
        entry.pane_index = i;
        entry.title = chartKindPlotTypeName(layout_.chart_kinds[static_cast<std::size_t>(i)]);
        entry.range = chart->cartesianAxisRange();
        entry.x_is_frequency = chart->chartKind() != ChartKind::Tdr;
        charts.push_back(entry);
    }
    if (axis_settings_dialog_->isVisible() && axis_edit_open_) {
        axis_settings_dialog_->refreshCharts(charts);
    } else {
        axis_settings_dialog_->setCharts(charts);
    }
}

void MainWindow::setAxisStyle(const AxisStyleSettings &style)
{
    commitAxisStyle(style);
}

AxisSettingsDialog *MainWindow::axisSettingsDialog()
{
    showAxisSettingsDialog();
    return axis_settings_dialog_;
}

void MainWindow::showAxisSettingsDialog()
{
    if (axis_settings_dialog_ != nullptr && axis_settings_dialog_->isVisible()) {
        axis_settings_dialog_->raise();
        axis_settings_dialog_->activateWindow();
        return;
    }
    int pane = -1;
    const int slot_count = gridSlotCount(layout_.grid);
    for (int i = 0; i < slot_count; ++i) {
        ChartWidget *chart = panes_[static_cast<std::size_t>(i)].chart;
        if (chart != nullptr && chart->hasCartesianAxes()) {
            pane = i;
            break;
        }
    }
    showAxisSettingsForChart(pane, -1);
}

void MainWindow::showAxisSettingsForChart(int pane_index, int axis)
{
    if (axis_settings_dialog_ != nullptr && axis_settings_dialog_->isVisible()) {
        refreshAxisSettingsDialogCharts();
        if (pane_index >= 0) {
            axis_settings_dialog_->focusChartAndAxis(pane_index, axis);
        }
        axis_settings_dialog_->raise();
        axis_settings_dialog_->activateWindow();
        return;
    }
    for (int i = 0; i < 4; ++i) {
        ChartWidget *chart = panes_[static_cast<std::size_t>(i)].chart;
        axis_range_snapshot_[static_cast<std::size_t>(i)] =
            chart != nullptr ? chart->cartesianAxisRange() : ChartAxisRange{};
    }
    if (axis_settings_dialog_ == nullptr) {
        axis_settings_dialog_ = new AxisSettingsDialog(this);
        connect(axis_settings_dialog_, &AxisSettingsDialog::previewChanged, this,
                &MainWindow::previewAxisSettings);
        connect(axis_settings_dialog_, &AxisSettingsDialog::settingsCommitted, this,
                &MainWindow::commitAxisStyle);
        connect(axis_settings_dialog_, &QDialog::finished, this, [this](int result) {
            if (result != QDialog::Accepted) {
                revertUnconfirmedAxisPreview();
            } else {
                axis_edit_open_ = false;
            }
            // Clear edited flags only after MainWindow has restored from them.
            // Esc, Cancel, and the dialog close button all reach this handler
            // after revertAndReject(); main-window close restores first in
            // closeEvent() while the flags are still set.
            if (axis_settings_dialog_ != nullptr) {
                axis_settings_dialog_->endEdit();
            }
        });
    }
    axis_settings_dialog_->setStyle(axis_style_);
    refreshAxisSettingsDialogCharts();
    if (pane_index >= 0) {
        axis_settings_dialog_->focusChartAndAxis(pane_index, axis);
    }
    axis_settings_dialog_->beginEdit();
    axis_edit_open_ = true;
    axis_settings_dialog_->show();
    axis_settings_dialog_->raise();
    axis_settings_dialog_->activateWindow();
}

void MainWindow::applyMarkerStylesToCharts(bool sync_dialog)
{
    applySweepToCharts();
    if (sync_dialog && marker_style_dialog_ != nullptr && controller_ != nullptr) {
        marker_style_dialog_->setThemeMode(layout_.theme);
        marker_style_dialog_->setMarkers(controller_->markers().markers());
    }
}

void MainWindow::persistMarkerStyles()
{
    QSettings settings;
    saveMarkerStyles(settings, committed_marker_styles_);
}

void MainWindow::previewMarkerStyles(const std::vector<ChartMarker> &markers)
{
    if (controller_ == nullptr) {
        return;
    }
    auto live = controller_->markers().markers();
    for (ChartMarker &marker : live) {
        for (const ChartMarker &styled : markers) {
            if (styled.id == marker.id) {
                marker.applyVisualStyle(styled.visualStyle());
                break;
            }
        }
    }
    controller_->markers().setMarkers(std::move(live));
    applyMarkerStylesToCharts(false);
    emit controller_->markersChanged();
}

void MainWindow::commitMarkerStyles(const std::vector<ChartMarker> &markers)
{
    previewMarkerStyles(markers);
    if (controller_ != nullptr) {
        committed_marker_styles_ = controller_->markers().markers();
    }
    persistMarkerStyles();
}

void MainWindow::syncCommittedMarkerRoster()
{
    if (controller_ == nullptr) {
        return;
    }
    const auto &live = controller_->markers().markers();
    std::vector<ChartMarker> next;
    next.reserve(live.size());
    for (const ChartMarker &marker : live) {
        bool found = false;
        for (const ChartMarker &committed : committed_marker_styles_) {
            if (committed.id == marker.id) {
                ChartMarker kept = marker;
                kept.applyVisualStyle(committed.visualStyle());
                next.push_back(kept);
                found = true;
                break;
            }
        }
        if (!found) {
            next.push_back(marker);
        }
    }
    committed_marker_styles_ = std::move(next);
}

std::vector<ChartMarker> MainWindow::committedMarkerStylesForPersist() const
{
    if (controller_ == nullptr) {
        return committed_marker_styles_;
    }
    std::vector<ChartMarker> persist = controller_->markers().markers();
    for (ChartMarker &marker : persist) {
        for (const ChartMarker &committed : committed_marker_styles_) {
            if (committed.id == marker.id) {
                marker.applyVisualStyle(committed.visualStyle());
                break;
            }
        }
    }
    return persist;
}

void MainWindow::revertUnconfirmedMarkerPreview()
{
    if (controller_ == nullptr) {
        return;
    }
    auto restored = controller_->markers().markers();
    bool dirty = false;
    for (std::size_t i = 0; i < restored.size(); ++i) {
        ChartMarker &marker = restored[i];
        const ChartMarker *committed = nullptr;
        for (const ChartMarker &candidate : committed_marker_styles_) {
            if (candidate.id == marker.id) {
                committed = &candidate;
                break;
            }
        }
        const MarkerVisualStyle target =
            committed != nullptr ? committed->visualStyle()
                                 : defaultMarkerVisualStyle(layout_.theme, static_cast<int>(i));
        if (marker.visualStyle() != target) {
            dirty = true;
        }
        marker.applyVisualStyle(target);
    }
    if (!dirty) {
        return;
    }
    controller_->markers().setMarkers(std::move(restored));
    applyMarkerStylesToCharts(true);
    emit controller_->markersChanged();
}

void MainWindow::handleMarkerDrag(int id, qint64 freq_hz, int trace_slot)
{
    if (controller_ == nullptr || freq_hz <= 0) {
        return;
    }
    const auto current = controller_->markers().marker(id);
    const MarkerTraceSlot slot = sanitizeMarkerTraceSlot(static_cast<MarkerTraceSlot>(trace_slot));
    if (current.has_value() && current->freq_hz == static_cast<std::int64_t>(freq_hz)
        && current->trace_slot == slot) {
        return;
    }
    controller_->markers().setFrequency(id, static_cast<std::int64_t>(freq_hz));
    controller_->markers().setTraceSlot(id, slot);
    emit controller_->markersChanged();
}

bool MainWindow::cancelActiveRubberBand()
{
    bool cancelled = false;
    for (Pane &pane : panes_) {
        if (pane.chart != nullptr && pane.chart->rubberBandActive()) {
            pane.chart->cancelRubberBand();
            cancelled = true;
        }
    }
    return cancelled;
}

MarkerStyleDialog *MainWindow::markerStyleDialog()
{
    showMarkerStyleDialog();
    return marker_style_dialog_;
}

void MainWindow::showMarkerStyleDialogForChart(ChartWidget *chart)
{
    marker_style_pane_index_ = paneIndexForChart(chart);
    presentMarkerStyleDialog();
}

void MainWindow::showMarkerStyleDialog()
{
    marker_style_pane_index_ = -1;
    presentMarkerStyleDialog();
}

void MainWindow::presentMarkerStyleDialog()
{
    if (controller_ == nullptr) {
        return;
    }
    if (marker_style_dialog_ != nullptr && marker_style_dialog_->isVisible()) {
        refreshOpenMarkerStyleTraceColors();
        marker_style_dialog_->raise();
        marker_style_dialog_->activateWindow();
        return;
    }
    if (marker_style_dialog_ == nullptr) {
        marker_style_dialog_ =
            new MarkerStyleDialog(controller_->markers().markers(), layout_.theme, this);
        connect(marker_style_dialog_, &MarkerStyleDialog::stylesApplied, this,
                &MainWindow::previewMarkerStyles);
        connect(marker_style_dialog_, &MarkerStyleDialog::stylesCommitted, this,
                &MainWindow::commitMarkerStyles);
        connect(marker_style_dialog_, &QDialog::finished, this, [this](int result) {
            if (result != QDialog::Accepted) {
                revertUnconfirmedMarkerPreview();
            }
        });
    } else {
        marker_style_dialog_->setThemeMode(layout_.theme);
        marker_style_dialog_->setMarkers(controller_->markers().markers());
    }
    marker_style_dialog_->setTraceStyles(trace_styles_);
    marker_style_dialog_->beginEdit();
    marker_style_dialog_->show();
    refreshOpenMarkerStyleTraceColors();
    marker_style_dialog_->raise();
    marker_style_dialog_->activateWindow();
}

}  // namespace nanovna

