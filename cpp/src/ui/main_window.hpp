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
#include "ui/charts/AxisStyle.hpp"
#include "ui/charts/ChartTypes.hpp"
#include "ui/charts/HoverMode.hpp"
#include "ui/charts/MarkerModel.hpp"
#include "ui/charts/OverlaySignal.hpp"
#include "ui/charts/TraceDash.hpp"
#include "ui/charts/TraceStyle.hpp"

#include <QMainWindow>
#include <array>
#include <memory>
#include <vector>

class QAction;
class QEvent;
class QGridLayout;
class QKeyEvent;
class QLabel;
class QMenu;
class QWidget;

namespace nanovna {

class AboutDialog;
class AnalysisDialog;
class AxisSettingsDialog;
class CalibrationDialog;
class ChartPopoutPlaceholder;
class ChartPopoutWindow;
class ChartWidget;
class MarkerControlWidget;
class MarkerStyleDialog;
class SerialControlWidget;
class SweepControlWidget;
class TraceStyleDialog;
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
    [[nodiscard]] HoverModeController &hoverMode() noexcept { return hover_mode_; }
    [[nodiscard]] const HoverModeController &hoverMode() const noexcept { return hover_mode_; }
    MarkerControlWidget *markerPanel() noexcept { return marker_panel_; }

    void popOutChartPane(int index);
    void dockChartPane(int index);
    void toggleChartPanePopOut(int index);
    [[nodiscard]] bool isChartPanePoppedOut(int index) const;
    [[nodiscard]] ChartPopoutWindow *chartPopoutWindow(int index) const;
    [[nodiscard]] ChartPopoutPlaceholder *chartPopoutPlaceholder(int index) const;
    [[nodiscard]] TraceStyleSet currentTraceStyles() const { return trace_styles_; }
    void setTraceStyles(const TraceStyleSet &styles);
    void setDisplayLayout(const DisplayLayout &layout);
    TraceStyleDialog *traceStyleDialog();
    void showTraceStyleDialog();
    void showTraceStyleDialogForChart(ChartWidget *chart);
    void showTraceStyleDialogForChartSlot(ChartWidget *chart, TraceStyleSlot slot);
    MarkerStyleDialog *markerStyleDialog();
    void showMarkerStyleDialog();
    void showMarkerStyleDialogForChart(ChartWidget *chart);
    [[nodiscard]] AxisStyleSettings currentAxisStyle() const { return axis_style_; }
    void setAxisStyle(const AxisStyleSettings &style);
    AxisSettingsDialog *axisSettingsDialog();
    void showAxisSettingsDialog();
    void showAxisSettingsForChart(int pane_index, int axis);

protected:
    void closeEvent(QCloseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void changeEvent(QEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Pane {
        ChartWidget *chart = nullptr;
        QWidget *cell = nullptr;
        ChartPopoutPlaceholder *placeholder = nullptr;
        ChartPopoutWindow *popout = nullptr;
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
    [[nodiscard]] bool ensureCompletedSweep(const QString &title, const QString &action);
    void exportChartGridPng();
    void rebuildRecentFilesMenu();
    void clearRecentFiles();
    void resetAllZooms();
    void showCalibration();
    void showAnalysis();
    void showDisplaySettings();
    void showAbout();
    void openUserGuide();
    void rememberRecent(const QString &path);
    [[nodiscard]] bool focusAcceptsTextInput() const;
    [[nodiscard]] bool focusIsTextEditing() const;
    [[nodiscard]] bool focusBlocksHoverLetters() const;
    void resetMomentaryHover();
    void applyHoverMode();
    void persistHoverMode();
    void syncHoverActions();
    void setPersistentHoverEnabled(bool enabled);
    void setPersistentCrosshairsEnabled(bool enabled);
    bool handleHoverLetter(QKeyEvent *event, bool pressed);
    bool handleMarkerShortcut(QKeyEvent *event);
    void nudgeMarkers(int percent, int direction, bool all_enabled);
    void teardownUiConnections();
    void applyTraceStylesToCharts(bool sync_dialog);
    void persistTraceStyles();
    void persistPaneOverlays();
    void presentTraceStyleDialog(ChartWidget *chart);
    void presentMarkerStyleDialog();
    void handleTraceQuickEdit(int slot, int field, const TraceStyle &patch);
    void handleTraceQuickEditPreview(int slot, int field, const TraceStyle &patch);
    void refreshOpenTraceStyleTraceList();
    void refreshOpenMarkerStyleTraceColors();
    [[nodiscard]] ChartWidget *markerStyleSourceChart() const;
    [[nodiscard]] ChartWidget *markerStyleSourceChartForMarker(const ChartMarker &marker) const;
    [[nodiscard]] bool hasReferenceSweep() const;
    [[nodiscard]] std::vector<TraceStyleListEntry> globalTraceStyleEntriesForUi() const;
    [[nodiscard]] int paneIndexForChart(const ChartWidget *chart) const;
    void previewTraceStyles(const TraceStyleSet &styles);
    void commitTraceStyles(const TraceStyleSet &styles);
    void revertUnconfirmedTracePreview();
    void applyMarkerStylesToCharts(bool sync_dialog);
    void persistMarkerStyles();
    void previewMarkerStyles(const std::vector<ChartMarker> &markers);
    void commitMarkerStyles(const std::vector<ChartMarker> &markers);
    void revertUnconfirmedMarkerPreview();
    void handleMarkerDrag(int id, qint64 freq_hz, int trace_slot);
    void syncCommittedMarkerRoster();
    [[nodiscard]] std::vector<ChartMarker> committedMarkerStylesForPersist() const;
    [[nodiscard]] bool cancelActiveRubberBand();
    void dockAllPoppedOutCharts();
    void closePopoutWindow(int index);
    void attachChartToPane(int index);
    void connectChartSignals(ChartWidget *chart, int pane_index);
    void applyAxisStyleToCharts(bool sync_dialog);
    void persistAxisStyle();
    void previewAxisSettings(const AxisStyleSettings &style, int pane_index, const ChartAxisRange &range,
                             bool apply_range);
    void commitAxisStyle(const AxisStyleSettings &style);
    void revertUnconfirmedAxisPreview();
    void refreshAxisSettingsDialogCharts();
    void retakeAxisPaneSnapshot(int pane_index);

    VnaController *controller_ = nullptr;
    SerialControlWidget *serial_panel_ = nullptr;
    SweepControlWidget *sweep_panel_ = nullptr;
    MarkerControlWidget *marker_panel_ = nullptr;
    CalibrationDialog *calibration_dialog_ = nullptr;
    AnalysisDialog *analysis_dialog_ = nullptr;
    AboutDialog *about_dialog_ = nullptr;
    TraceStyleDialog *trace_style_dialog_ = nullptr;
    MarkerStyleDialog *marker_style_dialog_ = nullptr;
    int trace_style_pane_index_ = -1;
    int marker_style_pane_index_ = -1;
    std::vector<ChartMarker> committed_marker_styles_;
    AxisSettingsDialog *axis_settings_dialog_ = nullptr;
    QMenu *recent_menu_ = nullptr;
    QAction *hover_readout_action_ = nullptr;
    QAction *crosshairs_action_ = nullptr;
    QGridLayout *grid_ = nullptr;
    QWidget *grid_host_ = nullptr;
    QLabel *hover_label_ = nullptr;
    QLabel *status_connection_ = nullptr;
    QLabel *status_calibration_ = nullptr;
    QLabel *status_sweep_ = nullptr;
    std::array<Pane, 4> panes_{};
    DisplayLayout layout_{};
    HoverModeController hover_mode_{};
    TraceStyleSet trace_styles_{};
    TraceStyleSet committed_trace_styles_{};
    AxisStyleSettings axis_style_{};
    AxisStyleSettings committed_axis_style_{};
    std::array<PaneOverlaySettings, 4> pane_overlays_{};
    std::array<ChartAxisRange, 4> axis_range_snapshot_{};
    bool axis_edit_open_ = false;
    ChartThemeMode applied_theme_mode_ = ChartThemeMode::Dark;
    bool shutting_down_ = false;
};

}  // namespace nanovna
