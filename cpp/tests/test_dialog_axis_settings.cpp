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

#include "axis_settings_scenario.hpp"
#include "dialog_scenario.hpp"
#include "scenario_settings.hpp"
#include "typing_scenario.hpp"
#include "ui/charts/LogMagChart.hpp"
#include "ui/charts/TDRChart.hpp"
#include "ui/dialogs/AxisSettingsDialog.hpp"
#include "ui/main_window.hpp"
#include "ui_snapshot.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QSignalSpy>
#include <QTabWidget>
#include <QVariant>
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <functional>

using nanovna::AxisSettingsDialog;
using nanovna::AxisStyleSettings;
using nanovna::ChartAxisRange;
using nanovna::ChartWidget;
using nanovna::LogMagChart;
using nanovna::LogMagUnit;
using nanovna::MainWindow;
using nanovna::OverlayAxis;
using nanovna::OverlaySignal;
using nanovna::TDRChart;
using nanovna::TdrXUnit;
using nanovna::VnaController;
using nanovna::scenario::AxisPreviewEdit;
using nanovna::scenario::AxisSettingsClosePath;
using nanovna::scenario::SnapshotPair;
using nanovna::scenario::UiSnapshot;
using nanovna::scenario::applyAxisPreviewEdit;
using nanovna::scenario::axisSampleSweep;
using nanovna::scenario::axisShiftedSweep;
using nanovna::scenario::axisSnapshotHook;
using nanovna::scenario::captureAxisUiSnapshot;
using nanovna::scenario::captureThenCloseRestore;
using nanovna::scenario::changeLogMagPlotTypeToPhase;
using nanovna::scenario::changeTdrPlotTypeToSmith;
using nanovna::scenario::changeLogMagYUnitsToLinear;
using nanovna::scenario::changeTdrXUnitsToFeet;
using nanovna::scenario::clearProcessSettings;
using nanovna::scenario::clickAxisDialogButton;
using nanovna::scenario::closeAndDestroy;
using nanovna::scenario::closeAxisSettingsDialog;
using nanovna::scenario::defaultAxisPreviewEdit;
using nanovna::scenario::diffUiSnapshots;
using nanovna::scenario::diffUiSnapshotsPair;
using nanovna::scenario::diffUiSnapshotsPairPersistedRestore;
using nanovna::scenario::dragLogMagRightYAxis;
using nanovna::scenario::dragLogMagXAxis;
using nanovna::scenario::dragLogMagYAxis;
using nanovna::scenario::dragTdrXAxis;
using nanovna::scenario::dragTdrYAxis;
using nanovna::scenario::focusAxisXMinWithoutEditing;
using nanovna::scenario::errorBeyondLostDrag;
using nanovna::scenario::injectShiftedLiveSweep;
using nanovna::scenario::isolatedSettingsPath;
using nanovna::scenario::isolateProcessSettings;
using nanovna::scenario::kAxisPaneLogMag;
using nanovna::scenario::layoutStableAxisPreviewEdit;
using nanovna::scenario::manualYRangePreviewEdit;
using nanovna::scenario::kAxisPaneTdr;
using nanovna::scenario::makeScenarioWindow;
using nanovna::scenario::openAxisSettingsFromAxisDoubleClick;
using nanovna::scenario::openAxisSettingsFromChartMenu;
using nanovna::scenario::openAxisSettingsFromView;
using nanovna::scenario::originalsMatchSeededAxisStyle;
using nanovna::scenario::popOutLogMagPane;
using nanovna::scenario::requireAxisDialogMatchesChart;
using nanovna::scenario::requireTypedAxisNumber;
using nanovna::scenario::resetAllZoomsFromView;
using nanovna::scenario::resetLogMagZoomFromMenu;
using nanovna::scenario::runCancelScenario;
using nanovna::scenario::seedAxisScenarioState;
using nanovna::scenario::seedManualRightYRange;
using nanovna::scenario::seedManualXRange;
using nanovna::scenario::seedManualYRange;
using nanovna::scenario::setAxisEditNumber;
using nanovna::scenario::seededAxisScenarioStyle;
using nanovna::scenario::selectAxisChartPane;
using nanovna::scenario::selectAxisTab;
using nanovna::scenario::setLogMagOverlay;
using nanovna::scenario::snapshotWithoutDialogFields;
using nanovna::scenario::startReplaySingleSweep;
using nanovna::scenario::styleOnlyAxisPreviewEdit;
using nanovna::scenario::switchToLightTheme;
using nanovna::scenario::tickAxisAutoRangeX;
using nanovna::scenario::tickAxisAutoRangeY;
using nanovna::scenario::triggerViewAction;
using nanovna::scenario::typedRightYRangePreviewEdit;
using nanovna::scenario::typedXRangePreviewEdit;
using nanovna::scenario::typedYRangePreviewEdit;
using nanovna::scenario::typeAxisLineEdit;
using nanovna::scenario::visibleAxisSettingsDialog;
using nanovna::scenario::wheelZoomLogMag;
using nanovna::scenario::wheelZoomLogMagYAxis;

class TestDialogAxisSettings : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanupTestCase();
    void snapshotCapturesAxisUnitsAndDialogOriginal();
    void typedAxisFieldsReadBackIncludingMetres();
    void s1CancelFromViewRestoresControlState();
    void s1CancelFromChartMenuRestoresControlState();
    void s1CancelFromAxisDoubleClickRestoresControlState();
    void s1EscapeRestoresControlState();
    void s1WindowCloseRestoresControlState();
    void s1PopOutCancelRestoresControlState();
    void s2ReopenSameViewKeepsOriginalAndCancelRestores();
    void s2ReopenFromChartMenuKeepsOriginalAndCancelRestores();
    void s3ResetThenCancelRestoresControlState();
    void s4DragThenCancelKeepsDraggedRange();
    void s4WheelZoomThenCancelKeepsZoomedRange();
    void s4ResetZoomThenCancelKeepsAutoRange();
    void s4ResetAllZoomsThenCancelKeepsAutoRange();
    void s4TypeYThenDragXThenCancelKeepsDraggedX();
    void s4TypeXThenDragYThenCancelKeepsDraggedY();
    void s4TypeRightYThenDragLeftYThenCancelKeepsDraggedY();
    void s4TypeXThenWheelZoomYThenCancelKeepsZoomedY();
    void s4WheelZoomYThenTypeXThenCancelKeepsZoomedY();
    void s4FocusXMinThenWheelThenTypeYThenCancelKeepsZoomedX();
    void s4DragXThenTypeYThenCancelKeepsDraggedXBitExact();
    void s4DragRightYThenTypeYThenCancelKeepsDraggedRightYBitExact();
    void s4TypeYThenDragXThenEscapeKeepsDraggedX();
    void s4TypeXThenDragYThenEscapeKeepsDraggedY();
    void s4TypeYThenDragXThenWindowCloseKeepsDraggedX();
    void s4TypeXThenDragYThenWindowCloseKeepsDraggedY();
    void s4TypeRightYThenDragLeftYThenEscapeKeepsDraggedY();
    void s4TypeXThenWheelZoomYThenWindowCloseKeepsZoomedY();
    void s4WheelZoomYThenTypeXThenWindowCloseKeepsZoomedY();
    void s4TwoPanesTypeYThenDragOtherPaneKeepsDraggedX();
    void s4TwoPanesMixedEditAndDragCancelKeepsDrags();
    void s5aThemeChangeThenCancelKeepsTheme();
    void s5bPlotTypeChangeThenCancelKeepsPlotType();
    void s5bTypeYThenPlotTypeThenRetypeYThenCancel();
    void s1CancelRestoresEditedRangesOnTwoPanes();
    void s5cYUnitsChangeThenCancelKeepsNewUnitRange();
    void s5cXUnitsChangeThenCancelKeepsNewUnitRange();
    void s5cAutoYThenYUnitsChangeThenCancelKeepsAutoLinear();
    void s5cAutoXThenTdrFeetThenCancelKeepsAutoFeet();
    void s5dOverlayChangeThenCancelKeepsNewRightY();
    void s5dOverlayNoneToPhaseThenCancelKeepsRightY();
    void s6LiveSweepAfterAutoYThenCancelRestoresManualY();
    void s6ReplaySweepAfterAutoYThenCancelRestoresManualY();
    void s7WindowCloseDuringPreviewRestoresCommitted();
    void s7PopOutWindowCloseDuringPreviewRestoresCommitted();
    void s7CloseAfterAutoYAndSweepRestoresManualY();
    void s7CloseAfterOverlayChangeRestoresNewRightY();
    void s7CloseAfterTypeYAndDragXKeepsDraggedX();
    void s7CloseAfterTypeXAndDragYKeepsDraggedY();
    void s7CloseAfterTypeRightYAndDragYKeepsDraggedY();
    void s7CloseAfterFocusXMinWheelAndTypeYKeepsZoomedX();
    void s7CloseAfterWheelZoomYAndTypeXKeepsZoomedY();
    void s7CloseAfterTwoPanesMixedEditAndDragKeepsDrags();
    void s8OkCommitsEditedValues();
    void s9ApplyThenEditThenCancelKeepsAppliedState();
    void s9ApplyThenDragOtherAxisThenCancelKeepsAppliedAndDrag();
    void s9ApplyThenDragXThenRetypeYThenCancelKeepsAppliedAndDrag();
    void l1ReopenAfterCancelAndLiveSweepShowsCurrentYLimits();
    void l1ReopenAfterEscapeAndLiveSweepShowsCurrentYLimits();
    void l1ReopenAfterDialogCloseAndLiveSweepShowsCurrentYLimits();
    void l1ReopenAfterCancelAndReplaySweepShowsCurrentYLimits();
    void l1ReopenAfterOkAndLiveSweepShowsCurrentYLimits();
    void l1ReopenAfterCancelAndLiveSweepShowsCurrentXLimits();
    void emptyCartesianChartListDisablesRangeControls();
    void firstOpenLandsOnXAxisTab();
    void yAxisTabSurvivesEmptyChartListThenReturn();
    void openDialogDisablesThenReenablesRangeControlsAcrossLayouts();
    void selectedChartChangeShowsChartLimits();
    void paneSmithChangeShowsRemainingChartLimits();
    void selectedChartChangeReloadsRightYAndAutoRange();
    void selectedChartChangeThenTypeYCancelRestoresEditedAxis();
    void layoutOneByTwoThenTypeYCancelKeepsRebuiltRange();
    void poppedOutPaneSmithChangeShowsRemainingChartLimits();
    void overlayChangeKeepsSelectedPaneAndRightYFields();
    void samePaneRefreshKeepsTypedUnappliedRange();
    void samePaneSweepUpdatesAutoRangeGreyedFields();
    void samePaneSweepKeepsTypedUnappliedManualRange();
    void editedAutoRangeFollowsLiveLimitsAfterSweepAndStyle();
    void editedAutoRangeYAndRightYFollowLiveLimits();
    void neverEditedAxisRetickFollowsLiveLimits();
    void selectedChartReloadDoesNotMarkDraggedXEdited();
    void layoutOneByTwoRestoresTabAndChartLimits();
    void l2LayoutChangeThenCancelKeepsRebuiltChartRange();
    void l2LayoutChangeThenWindowCloseKeepsRebuiltChartRange();
    void l2LayoutChangeThenRetypeYThenCancelKeepsRebuiltChartRange();
    void l2LayoutChangeThenRetypeYThenWindowCloseKeepsRebuiltChartRange();
    void l2LayoutChangeWithoutPriorEditThenRetypeYThenCancelKeepsRebuiltChartRange();
    void l2LayoutChangeWithoutPriorEditThenRetypeYThenWindowCloseKeepsRebuiltChartRange();
    void l2LayoutChangeRefreshesChartComboCounts();
    void l2LayoutChangeThenRetypeYCancelEmitsRebuiltSnapshot();
    void l2OverlayChangeThenRetypeRightYCancelEmitsUpdatedSnapshot();
    void l3SmithToCartesianThenCancelRestoresByPane();
    void l3SmithToCartesianThenEscapeRestoresByPane();
    void l3SmithToCartesianThenDialogCloseRestoresByPane();
    void axisRangeErrorClearsWhenFieldsReload();
};

namespace {

QString axisRangeEditorTexts(AxisSettingsDialog *dialog, QString *xmin, QString *xmax, QString *ymin,
                             QString *ymax)
{
    if (dialog == nullptr || xmin == nullptr || xmax == nullptr || ymin == nullptr || ymax == nullptr) {
        return QStringLiteral("axis dialog missing while reading range editors");
    }
    auto *x_min = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin"));
    auto *x_max = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax"));
    auto *y_min = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin"));
    auto *y_max = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMax"));
    if (x_min == nullptr || x_max == nullptr || y_min == nullptr || y_max == nullptr) {
        return QStringLiteral("axis dialog range editors missing");
    }
    *xmin = x_min->text();
    *xmax = x_max->text();
    *ymin = y_min->text();
    *ymax = y_max->text();
    return {};
}

QString rejectUnexpectedAxisRangeMismatch(AxisSettingsDialog *dialog, const QString &match, bool expect_empty)
{
    if (match.isEmpty()) {
        return {};
    }
    if (!match.contains(QStringLiteral("axis dialog range editors did not refresh to the chart"))) {
        return match;
    }
    QString xmin;
    QString xmax;
    QString ymin;
    QString ymax;
    const QString read_error = axisRangeEditorTexts(dialog, &xmin, &xmax, &ymin, &ymax);
    if (!read_error.isEmpty()) {
        return read_error;
    }
    const bool empty_fields = xmin.isEmpty() && xmax.isEmpty() && ymin.isEmpty() && ymax.isEmpty();
    const bool default_fields = xmin == QStringLiteral("0") && xmax == QStringLiteral("1")
        && ymin == QStringLiteral("0") && ymax == QStringLiteral("1");
    if (expect_empty ? empty_fields : default_fields) {
        return {};
    }
    return match;
}

QString seedAxisAndManualY(MainWindow &window)
{
    QString error = seedAxisScenarioState(window);
    if (!error.isEmpty()) {
        return error;
    }
    return seedManualYRange(window, kAxisPaneLogMag, -30.0, 0.0);
}

QString seedAxisAndPhaseOverlay(MainWindow &window)
{
    QString error = seedAxisScenarioState(window);
    if (!error.isEmpty()) {
        return error;
    }
    error = setLogMagOverlay(window, OverlaySignal::S11Phase, OverlayAxis::RightY);
    if (!error.isEmpty()) {
        return error;
    }
    return seedManualRightYRange(window, kAxisPaneLogMag, -80.0, 80.0);
}

QString seedAxisManualYAndPhaseOverlay(MainWindow &window)
{
    QString error = seedAxisAndPhaseOverlay(window);
    if (!error.isEmpty()) {
        return error;
    }
    return seedManualYRange(window, kAxisPaneLogMag, -30.0, 0.0);
}

QString seedAxisAndManualTdrX(MainWindow &window)
{
    QString error = seedAxisScenarioState(window);
    if (!error.isEmpty()) {
        return error;
    }
    return seedManualXRange(window, kAxisPaneTdr, 1.0, 8.0);
}

QString seedAxisAndManualX(MainWindow &window)
{
    QString error = seedAxisScenarioState(window);
    if (!error.isEmpty()) {
        return error;
    }
    return seedManualXRange(window, kAxisPaneLogMag, 2.0e6, 2.0e7);
}

QString requireDraggedXNotTwelveDigitExact(MainWindow &window)
{
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing");
    }
    const double xmin = chart->viewport().xMin();
    const double xmax = chart->viewport().xMax();
    double parsed_min = 0.0;
    double parsed_max = 0.0;
    if (!AxisSettingsDialog::parseAxisNumber(QString::number(xmin, 'g', 12), &parsed_min)
        || !AxisSettingsDialog::parseAxisNumber(QString::number(xmax, 'g', 12), &parsed_max)) {
        return QStringLiteral("dragged X did not round-trip through 12-digit text");
    }
    if (parsed_min == xmin && parsed_max == xmax) {
        return QStringLiteral("dragged X is already 12-digit exact, so rounding would not be visible");
    }
    return {};
}

QString requireDraggedRightYNotTwelveDigitExact(MainWindow &window)
{
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing");
    }
    const double ymin = chart->viewport().rightYMin();
    const double ymax = chart->viewport().rightYMax();
    double parsed_min = 0.0;
    double parsed_max = 0.0;
    if (!AxisSettingsDialog::parseAxisNumber(QString::number(ymin, 'g', 12), &parsed_min)
        || !AxisSettingsDialog::parseAxisNumber(QString::number(ymax, 'g', 12), &parsed_max)) {
        return QStringLiteral("dragged Right Y did not round-trip through 12-digit text");
    }
    if (parsed_min == ymin && parsed_max == ymax) {
        return QStringLiteral("dragged Right Y is already 12-digit exact, so rounding would not be visible");
    }
    return {};
}

AxisPreviewEdit typedTdrXRangePreviewEdit()
{
    AxisPreviewEdit edit;
    edit.pane_index = kAxisPaneTdr;
    edit.uncheck_auto_x = 1;
    setAxisEditNumber(edit.x_min, edit.has_x_min_value, edit.x_min_value, QStringLiteral("1 m"), 1.0);
    setAxisEditNumber(edit.x_max, edit.has_x_max_value, edit.x_max_value, QStringLiteral("8 m"), 8.0);
    return edit;
}

QString applyTwoPaneMixedEdits(MainWindow &window)
{
    QString error =
        applyAxisPreviewEdit(window, visibleAxisSettingsDialog(window),
                             typedYRangePreviewEdit(QStringLiteral("-20"), -20.0, QStringLiteral("5"), 5.0));
    if (!error.isEmpty()) {
        return error;
    }
    return applyAxisPreviewEdit(window, visibleAxisSettingsDialog(window), typedTdrXRangePreviewEdit());
}

QString dragLogMagXAndTdrY(MainWindow &window)
{
    QString error = dragLogMagXAxis(window);
    if (!error.isEmpty()) {
        return error;
    }
    return dragTdrYAxis(window);
}

AxisPreviewEdit overlayRightYPreviewEdit()
{
    AxisPreviewEdit edit = defaultAxisPreviewEdit();
    setAxisEditNumber(edit.right_y_min, edit.has_right_y_min_value, edit.right_y_min_value,
                      QStringLiteral("-10"), -10.0);
    setAxisEditNumber(edit.right_y_max, edit.has_right_y_max_value, edit.right_y_max_value,
                      QStringLiteral("10"), 10.0);
    return edit;
}

QString runAxisCancel(const std::function<QString(MainWindow &)> &seed,
                      const std::function<QString(MainWindow &)> &common,
                      const std::function<QString(MainWindow &)> &open, const AxisPreviewEdit &edit,
                      AxisSettingsClosePath close_path,
                      const std::function<QString(MainWindow &)> &after_edit = {})
{
    return runCancelScenario(
        seed, common, open,
        [&edit](MainWindow &window) {
            return applyAxisPreviewEdit(window, visibleAxisSettingsDialog(window), edit);
        },
        after_edit,
        [close_path](MainWindow &window) {
            return closeAxisSettingsDialog(visibleAxisSettingsDialog(window), close_path);
        },
        axisSnapshotHook());
}

QString compareCloseDuringPreview(const std::function<QString(MainWindow &)> &seed,
                                  const std::function<QString(MainWindow &)> &common,
                                  const std::function<QString(MainWindow &)> &during_preview,
                                  const AxisPreviewEdit &edit = defaultAxisPreviewEdit())
{
    QString error;
    SnapshotPair control;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seed(*window);
        }
        if (error.isEmpty() && common) {
            error = common(*window);
        }
        if (error.isEmpty()) {
            window->close();
            QApplication::processEvents();
            control = captureThenCloseRestore(window, axisSnapshotHook());
            error = control.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seed(*window);
        }
        if (error.isEmpty()) {
            error = openAxisSettingsFromView(*window);
        }
        if (error.isEmpty()) {
            error = applyAxisPreviewEdit(*window, visibleAxisSettingsDialog(*window), edit);
        }
        if (error.isEmpty() && during_preview) {
            error = during_preview(*window);
        }
        if (error.isEmpty() && common) {
            error = common(*window);
        }
        if (error.isEmpty()) {
            window->close();
            QApplication::processEvents();
            actual = captureThenCloseRestore(window, axisSnapshotHook());
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPairPersistedRestore(snapshotWithoutDialogFields(control.live),
                                                    snapshotWithoutDialogFields(actual.live),
                                                    control.restored, actual.restored,
                                                    QStringLiteral("close during preview"));
    }
    return error;
}

QString applyTypedXRangeOnLogMag(MainWindow &window)
{
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing");
    }
    ChartAxisRange range = chart->cartesianAxisRange();
    range.autoRangeX = false;
    range.xMin = 2.0e6;
    range.xMax = 1.2e7;
    chart->applyCartesianAxisRange(range);
    QApplication::processEvents();
    if (chart->viewport().autoRangeX() || chart->viewport().xMin() != 2.0e6
        || chart->viewport().xMax() != 1.2e7) {
        return QStringLiteral("typed X range did not stick on the logmag pane");
    }
    return {};
}

QString restoreLogMagXRange(MainWindow &window, const ChartAxisRange &opening)
{
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing");
    }
    ChartAxisRange range = chart->cartesianAxisRange();
    range.autoRangeX = opening.autoRangeX;
    range.xMin = opening.xMin;
    range.xMax = opening.xMax;
    chart->applyCartesianAxisRange(range);
    QApplication::processEvents();
    if (chart->viewport().autoRangeX() != opening.autoRangeX
        || (!opening.autoRangeX
            && (chart->viewport().xMin() != opening.xMin || chart->viewport().xMax() != opening.xMax))) {
        return QStringLiteral("could not restore the opening X range after wheel zoom");
    }
    return {};
}

QString restoreLogMagYRange(MainWindow &window, const ChartAxisRange &opening)
{
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing");
    }
    ChartAxisRange range = chart->cartesianAxisRange();
    range.autoRangeY = opening.autoRangeY;
    range.yMin = opening.yMin;
    range.yMax = opening.yMax;
    chart->applyCartesianAxisRange(range);
    QApplication::processEvents();
    if (chart->viewport().autoRangeY() != opening.autoRangeY
        || (!opening.autoRangeY
            && (chart->viewport().yMin() != opening.yMin || chart->viewport().yMax() != opening.yMax))) {
        return QStringLiteral("could not restore the opening Y range after wheel zoom");
    }
    return {};
}

QString applyTypedXRangeAlreadyManual(MainWindow &window)
{
    AxisPreviewEdit edit;
    edit.pane_index = kAxisPaneLogMag;
    setAxisEditNumber(edit.x_min, edit.has_x_min_value, edit.x_min_value, QStringLiteral("2e6"), 2.0e6);
    setAxisEditNumber(edit.x_max, edit.has_x_max_value, edit.x_max_value, QStringLiteral("1.2e7"), 1.2e7);
    return applyAxisPreviewEdit(window, visibleAxisSettingsDialog(window), edit);
}

QString compareWheelThenTypeXThenClose(AxisSettingsClosePath close_path)
{
    QString error;
    SnapshotPair expected;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisScenarioState(*window);
        }
        ChartAxisRange opening;
        if (error.isEmpty()) {
            ChartWidget *chart = window->chartPane(kAxisPaneLogMag);
            if (chart == nullptr) {
                error = QStringLiteral("logmag pane missing");
            } else {
                opening = chart->cartesianAxisRange();
            }
        }
        if (error.isEmpty()) {
            error = wheelZoomLogMagYAxis(*window);
        }
        if (error.isEmpty()) {
            error = restoreLogMagXRange(*window, opening);
        }
        if (error.isEmpty()) {
            expected = captureThenCloseRestore(window, axisSnapshotHook());
            error = expected.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = openAxisSettingsFromView(*window);
        }
        if (error.isEmpty()) {
            error = wheelZoomLogMagYAxis(*window);
        }
        if (error.isEmpty()) {
            error = applyTypedXRangeAlreadyManual(*window);
        }
        if (error.isEmpty()) {
            error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window), close_path);
        }
        if (error.isEmpty()) {
            actual = captureThenCloseRestore(window, axisSnapshotHook());
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(expected.live, actual.live, expected.restored, actual.restored,
                                    QStringLiteral("wheel zoom Y then type X"));
    }
    return error;
}

QString compareCloseAfterWheelThenTypeX()
{
    QString error;
    SnapshotPair control;
    {
        auto window = makeScenarioWindow();
        ChartAxisRange opening;
        if (error.isEmpty()) {
            error = seedAxisScenarioState(*window);
        }
        if (error.isEmpty()) {
            ChartWidget *chart = window->chartPane(kAxisPaneLogMag);
            if (chart == nullptr) {
                error = QStringLiteral("logmag pane missing");
            } else {
                opening = chart->cartesianAxisRange();
            }
        }
        if (error.isEmpty()) {
            error = wheelZoomLogMagYAxis(*window);
        }
        if (error.isEmpty()) {
            error = restoreLogMagXRange(*window, opening);
        }
        if (error.isEmpty()) {
            window->close();
            QApplication::processEvents();
            control = captureThenCloseRestore(window, axisSnapshotHook());
            error = control.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = openAxisSettingsFromView(*window);
        }
        if (error.isEmpty()) {
            error = wheelZoomLogMagYAxis(*window);
        }
        if (error.isEmpty()) {
            error = applyTypedXRangeAlreadyManual(*window);
        }
        if (error.isEmpty()) {
            window->close();
            QApplication::processEvents();
            actual = captureThenCloseRestore(window, axisSnapshotHook());
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPairPersistedRestore(snapshotWithoutDialogFields(control.live),
                                                    snapshotWithoutDialogFields(actual.live),
                                                    control.restored, actual.restored,
                                                    QStringLiteral("close after wheel zoom Y and type X"));
    }
    return error;
}

QString focusWheelThenTypeY(MainWindow &window)
{
    QString error = focusAxisXMinWithoutEditing(window);
    if (!error.isEmpty()) {
        return error;
    }
    error = wheelZoomLogMag(window);
    if (!error.isEmpty()) {
        return error;
    }
    auto *dialog = visibleAxisSettingsDialog(window);
    auto *xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
    if (xmin == nullptr) {
        return QStringLiteral("axisXMin missing after wheel zoom");
    }
    if (!xmin->hasFocus()) {
        xmin->setFocus();
        QApplication::processEvents();
    }
    if (!xmin->hasFocus()) {
        return QStringLiteral("axisXMin lost focus after wheel zoom");
    }
    return applyAxisPreviewEdit(window, dialog,
                                typedYRangePreviewEdit(QStringLiteral("-20"), -20.0, QStringLiteral("5"), 5.0));
}

QString compareFocusXMinWheelThenTypeYThenCancel()
{
    QString error;
    SnapshotPair expected;
    {
        auto window = makeScenarioWindow();
        ChartAxisRange opening;
        if (error.isEmpty()) {
            error = seedAxisAndManualX(*window);
        }
        if (error.isEmpty()) {
            ChartWidget *chart = window->chartPane(kAxisPaneLogMag);
            if (chart == nullptr) {
                error = QStringLiteral("logmag pane missing");
            } else {
                opening = chart->cartesianAxisRange();
            }
        }
        if (error.isEmpty()) {
            error = wheelZoomLogMag(*window);
        }
        if (error.isEmpty()) {
            error = restoreLogMagYRange(*window, opening);
        }
        if (error.isEmpty()) {
            expected = captureThenCloseRestore(window, axisSnapshotHook());
            error = expected.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisAndManualX(*window);
        }
        if (error.isEmpty()) {
            error = openAxisSettingsFromView(*window);
        }
        if (error.isEmpty()) {
            error = focusWheelThenTypeY(*window);
        }
        if (error.isEmpty()) {
            error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window),
                                            AxisSettingsClosePath::CancelButton);
        }
        if (error.isEmpty()) {
            actual = captureThenCloseRestore(window, axisSnapshotHook());
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(expected.live, actual.live, expected.restored, actual.restored,
                                    QStringLiteral("focus X Minimum, wheel, type Y, Cancel"));
    }
    return error;
}

QString compareCloseAfterFocusXMinWheelAndTypeY()
{
    QString error;
    SnapshotPair control;
    {
        auto window = makeScenarioWindow();
        ChartAxisRange opening;
        if (error.isEmpty()) {
            error = seedAxisAndManualX(*window);
        }
        if (error.isEmpty()) {
            ChartWidget *chart = window->chartPane(kAxisPaneLogMag);
            if (chart == nullptr) {
                error = QStringLiteral("logmag pane missing");
            } else {
                opening = chart->cartesianAxisRange();
            }
        }
        if (error.isEmpty()) {
            error = wheelZoomLogMag(*window);
        }
        if (error.isEmpty()) {
            error = restoreLogMagYRange(*window, opening);
        }
        if (error.isEmpty()) {
            window->close();
            QApplication::processEvents();
            control = captureThenCloseRestore(window, axisSnapshotHook());
            error = control.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisAndManualX(*window);
        }
        if (error.isEmpty()) {
            error = openAxisSettingsFromView(*window);
        }
        if (error.isEmpty()) {
            error = focusWheelThenTypeY(*window);
        }
        if (error.isEmpty()) {
            window->close();
            QApplication::processEvents();
            actual = captureThenCloseRestore(window, axisSnapshotHook());
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPairPersistedRestore(snapshotWithoutDialogFields(control.live),
                                                    snapshotWithoutDialogFields(actual.live),
                                                    control.restored, actual.restored,
                                                    QStringLiteral("close after focus X Minimum, wheel, type Y"));
    }
    return error;
}

QString compareDragXThenTypeYThenCancelBitExact()
{
    QString error;
    SnapshotPair expected;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisAndManualY(*window);
        }
        if (error.isEmpty()) {
            error = dragLogMagXAxis(*window);
        }
        if (error.isEmpty()) {
            error = requireDraggedXNotTwelveDigitExact(*window);
        }
        if (error.isEmpty()) {
            expected = captureThenCloseRestore(window, axisSnapshotHook());
            error = expected.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisAndManualY(*window);
        }
        if (error.isEmpty()) {
            error = openAxisSettingsFromView(*window);
        }
        if (error.isEmpty()) {
            error = dragLogMagXAxis(*window);
        }
        if (error.isEmpty()) {
            error = requireDraggedXNotTwelveDigitExact(*window);
        }
        if (error.isEmpty()) {
            error = applyAxisPreviewEdit(*window, visibleAxisSettingsDialog(*window),
                                         typedYRangePreviewEdit(QStringLiteral("-20"), -20.0,
                                                                QStringLiteral("5"), 5.0));
        }
        if (error.isEmpty()) {
            error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window),
                                            AxisSettingsClosePath::CancelButton);
        }
        if (error.isEmpty()) {
            actual = captureThenCloseRestore(window, axisSnapshotHook());
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(expected.live, actual.live, expected.restored, actual.restored,
                                    QStringLiteral("drag X then type Y then Cancel"));
    }
    return error;
}

QString compareDragRightYThenTypeYThenCancelBitExact()
{
    QString error;
    SnapshotPair expected;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisManualYAndPhaseOverlay(*window);
        }
        if (error.isEmpty()) {
            error = dragLogMagRightYAxis(*window);
        }
        if (error.isEmpty()) {
            error = requireDraggedRightYNotTwelveDigitExact(*window);
        }
        if (error.isEmpty()) {
            expected = captureThenCloseRestore(window, axisSnapshotHook());
            error = expected.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisManualYAndPhaseOverlay(*window);
        }
        if (error.isEmpty()) {
            error = openAxisSettingsFromView(*window);
        }
        if (error.isEmpty()) {
            error = dragLogMagRightYAxis(*window);
        }
        if (error.isEmpty()) {
            error = requireDraggedRightYNotTwelveDigitExact(*window);
        }
        if (error.isEmpty()) {
            error = applyAxisPreviewEdit(*window, visibleAxisSettingsDialog(*window),
                                         typedYRangePreviewEdit(QStringLiteral("-20"), -20.0,
                                                                QStringLiteral("5"), 5.0));
        }
        if (error.isEmpty()) {
            error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window),
                                            AxisSettingsClosePath::CancelButton);
        }
        if (error.isEmpty()) {
            actual = captureThenCloseRestore(window, axisSnapshotHook());
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(expected.live, actual.live, expected.restored, actual.restored,
                                    QStringLiteral("drag Right Y then type Y then Cancel"));
    }
    return error;
}

QString compareTypeXThenWheelZoomYThenClose(AxisSettingsClosePath close_path)
{
    QString error;
    SnapshotPair expected;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = applyTypedXRangeOnLogMag(*window);
        }
        if (error.isEmpty()) {
            error = wheelZoomLogMagYAxis(*window);
        }
        if (error.isEmpty()) {
            expected = captureThenCloseRestore(window, axisSnapshotHook());
            error = expected.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = openAxisSettingsFromView(*window);
        }
        if (error.isEmpty()) {
            error = applyAxisPreviewEdit(*window, visibleAxisSettingsDialog(*window), typedXRangePreviewEdit());
        }
        if (error.isEmpty()) {
            error = wheelZoomLogMagYAxis(*window);
        }
        if (error.isEmpty()) {
            error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window), close_path);
        }
        if (error.isEmpty()) {
            actual = captureThenCloseRestore(window, axisSnapshotHook());
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(expected.live, actual.live, expected.restored, actual.restored,
                                    QStringLiteral("type X then wheel zoom Y"));
    }
    return error;
}

}  // namespace

void TestDialogAxisSettings::initTestCase()
{
    isolateProcessSettings(QStringLiteral("test_dialog_axis_settings"));
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    qRegisterMetaType<AxisStyleSettings>();
    qRegisterMetaType<ChartAxisRange>();
}

void TestDialogAxisSettings::init()
{
    clearProcessSettings();
}

void TestDialogAxisSettings::cleanupTestCase()
{
    const QString path = isolatedSettingsPath();
    QVERIFY2(!path.isEmpty(), "isolated settings path was not recorded");
    nanovna::scenario::removeIsolatedSettingsFiles();
    QVERIFY2(!QFile::exists(path), qPrintable(path));
}

void TestDialogAxisSettings::snapshotCapturesAxisUnitsAndDialogOriginal()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    UiSnapshot closed;
    UiSnapshot opened;
    if (error.isEmpty()) {
        closed = captureAxisUiSnapshot(*window);
        if (!closed.fields.contains(QStringLiteral("settings.axis.axisFontSizePt"))) {
            error = QStringLiteral("snapshot is missing settings.axis.axisFontSizePt");
        }
        if (error.isEmpty() && !closed.fields.contains(QStringLiteral("drawn.pane[1].logMagUnit"))) {
            error = QStringLiteral("snapshot is missing drawn.pane[1].logMagUnit");
        }
        if (error.isEmpty() && !closed.fields.contains(QStringLiteral("drawn.pane[3].tdrXUnit"))) {
            error = QStringLiteral("snapshot is missing drawn.pane[3].tdrXUnit");
        }
        if (error.isEmpty() && !closed.fields.contains(QStringLiteral("drawn.pane[1].viewport.yMin"))) {
            error = QStringLiteral("snapshot is missing drawn.pane[1].viewport.yMin");
        }
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        opened = captureAxisUiSnapshot(*window);
        const QString diff = diffUiSnapshots(closed, opened, QStringLiteral("axis dialog open"));
        if (!diff.contains(QStringLiteral("dialog.axis.original.axisFontSizePt"))) {
            error = diff.isEmpty() ? QStringLiteral("open axis dialog snapshot missed originalStyle") : diff;
        }
        const auto original = opened.fields.constFind(QStringLiteral("dialog.axis.original.axisFontSizePt"));
        if (error.isEmpty()
            && (original == opened.fields.cend()
                || original->text != QString::number(seededAxisScenarioStyle().axisFontSizePt, 'g', 17))) {
            error = QStringLiteral("open dialog originalStyle font size did not match the seed");
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::typedAxisFieldsReadBackIncludingMetres()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        AxisPreviewEdit logmag;
        logmag.pane_index = kAxisPaneLogMag;
        logmag.uncheck_auto_x = 1;
        setAxisEditNumber(logmag.x_min, logmag.has_x_min_value, logmag.x_min_value, QStringLiteral("2e6"),
                          2.0e6);
        setAxisEditNumber(logmag.x_max, logmag.has_x_max_value, logmag.x_max_value, QStringLiteral("1.2e7"),
                          1.2e7);
        logmag.uncheck_auto_y = 1;
        setAxisEditNumber(logmag.y_min, logmag.has_y_min_value, logmag.y_min_value, QStringLiteral("-45.5"),
                          -45.5);
        setAxisEditNumber(logmag.y_max, logmag.has_y_max_value, logmag.y_max_value, QStringLiteral("12.5"),
                          12.5);
        error = applyAxisPreviewEdit(*window, visibleAxisSettingsDialog(*window), logmag);
    }
    if (error.isEmpty()) {
        auto *dialog = visibleAxisSettingsDialog(*window);
        error = selectAxisChartPane(dialog, kAxisPaneTdr);
        if (error.isEmpty()) {
            error = selectAxisTab(dialog, 0, QStringLiteral("X-Axis"));
        }
        if (error.isEmpty()) {
            error = nanovna::scenario::setCheckBox(
                dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX")), false,
                QStringLiteral("axisAutoRangeX"));
        }
        if (error.isEmpty()) {
            auto *xmin = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin"));
            error = typeAxisLineEdit(xmin, QStringLiteral("5 m"), QStringLiteral("axisXMin"));
            if (error.isEmpty()) {
                error = requireTypedAxisNumber(xmin, QStringLiteral("5 m"), 5.0, QStringLiteral("axisXMin"));
            }
        }
        if (error.isEmpty()) {
            auto *xmax = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax"));
            error = typeAxisLineEdit(xmax, QStringLiteral("12 m"), QStringLiteral("axisXMax"));
        }
        auto *tdr = qobject_cast<TDRChart *>(window->chartPane(kAxisPaneTdr));
        if (error.isEmpty() && (tdr == nullptr || tdr->xUnit() != TdrXUnit::Meters)) {
            error = QStringLiteral("TDR X unit was not metres");
        }
        if (error.isEmpty() && (tdr->viewport().xMin() != 5.0 || tdr->viewport().xMax() != 12.0)) {
            error = QStringLiteral("typed 5 m on a metres axis did not preview as 5 m");
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s1CancelFromViewRestoresControlState()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisScenarioState(window); }, {},
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      defaultAxisPreviewEdit(), AxisSettingsClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s1CancelFromChartMenuRestoresControlState()
{
    const QString error = runAxisCancel(
        [](MainWindow &window) { return seedAxisScenarioState(window); }, {},
        [](MainWindow &window) { return openAxisSettingsFromChartMenu(window, kAxisPaneLogMag); },
        defaultAxisPreviewEdit(), AxisSettingsClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s1CancelFromAxisDoubleClickRestoresControlState()
{
    const QString error = runAxisCancel(
        [](MainWindow &window) { return seedAxisScenarioState(window); }, {},
        [](MainWindow &window) { return openAxisSettingsFromAxisDoubleClick(window, kAxisPaneLogMag, 1); },
        defaultAxisPreviewEdit(), AxisSettingsClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s1EscapeRestoresControlState()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisScenarioState(window); }, {},
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      defaultAxisPreviewEdit(), AxisSettingsClosePath::Escape);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s1WindowCloseRestoresControlState()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisScenarioState(window); }, {},
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      defaultAxisPreviewEdit(), AxisSettingsClosePath::WindowClose);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s1PopOutCancelRestoresControlState()
{
    const QString error = runAxisCancel(
        [](MainWindow &window) {
            QString seed = seedAxisScenarioState(window);
            if (!seed.isEmpty()) {
                return seed;
            }
            return popOutLogMagPane(window);
        },
        {}, [](MainWindow &window) { return openAxisSettingsFromAxisDoubleClick(window, kAxisPaneLogMag, 0); },
        defaultAxisPreviewEdit(), AxisSettingsClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s2ReopenSameViewKeepsOriginalAndCancelRestores()
{
    const QString error = runAxisCancel(
        [](MainWindow &window) { return seedAxisScenarioState(window); }, {},
        [](MainWindow &window) { return openAxisSettingsFromView(window); }, defaultAxisPreviewEdit(),
        AxisSettingsClosePath::Escape, [](MainWindow &window) {
            const QString reopen = openAxisSettingsFromView(window);
            if (!reopen.isEmpty()) {
                return reopen;
            }
            return originalsMatchSeededAxisStyle(visibleAxisSettingsDialog(window));
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s2ReopenFromChartMenuKeepsOriginalAndCancelRestores()
{
    const QString error = runAxisCancel(
        [](MainWindow &window) { return seedAxisScenarioState(window); }, {},
        [](MainWindow &window) { return openAxisSettingsFromView(window); }, defaultAxisPreviewEdit(),
        AxisSettingsClosePath::CancelButton, [](MainWindow &window) {
            const QString reopen = openAxisSettingsFromChartMenu(window, kAxisPaneLogMag);
            if (!reopen.isEmpty()) {
                return reopen;
            }
            return originalsMatchSeededAxisStyle(visibleAxisSettingsDialog(window));
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s3ResetThenCancelRestoresControlState()
{
    const QString error = runAxisCancel(
        [](MainWindow &window) { return seedAxisScenarioState(window); }, {},
        [](MainWindow &window) { return openAxisSettingsFromView(window); }, defaultAxisPreviewEdit(),
        AxisSettingsClosePath::CancelButton, [](MainWindow &window) {
            return clickAxisDialogButton(visibleAxisSettingsDialog(window),
                                         QStringLiteral("axisSettingsReset"));
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4DragThenCancelKeepsDraggedRange()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisScenarioState(window); },
                      [](MainWindow &window) { return dragLogMagXAxis(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      layoutStableAxisPreviewEdit(), AxisSettingsClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4WheelZoomThenCancelKeepsZoomedRange()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisScenarioState(window); },
                      [](MainWindow &window) { return wheelZoomLogMag(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      layoutStableAxisPreviewEdit(), AxisSettingsClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4ResetZoomThenCancelKeepsAutoRange()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisAndManualY(window); },
                      [](MainWindow &window) { return resetLogMagZoomFromMenu(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      styleOnlyAxisPreviewEdit(), AxisSettingsClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4ResetAllZoomsThenCancelKeepsAutoRange()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisAndManualY(window); },
                      [](MainWindow &window) { return resetAllZoomsFromView(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      styleOnlyAxisPreviewEdit(), AxisSettingsClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4TypeYThenDragXThenCancelKeepsDraggedX()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisAndManualY(window); },
                      [](MainWindow &window) { return dragLogMagXAxis(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      typedYRangePreviewEdit(QStringLiteral("-20"), -20.0, QStringLiteral("5"), 5.0),
                      AxisSettingsClosePath::CancelButton);
    const QString other = errorBeyondLostDrag(error, QStringLiteral("X"));
    QVERIFY2(other.isEmpty(), qPrintable(other));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4TypeXThenDragYThenCancelKeepsDraggedY()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisScenarioState(window); },
                      [](MainWindow &window) { return dragLogMagYAxis(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      typedXRangePreviewEdit(), AxisSettingsClosePath::CancelButton);
    const QString other = errorBeyondLostDrag(error, QStringLiteral("Y"));
    QVERIFY2(other.isEmpty(), qPrintable(other));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4TypeRightYThenDragLeftYThenCancelKeepsDraggedY()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisAndPhaseOverlay(window); },
                      [](MainWindow &window) { return dragLogMagYAxis(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      typedRightYRangePreviewEdit(), AxisSettingsClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

// Also locks in the owner's decision: an axis edited in the dialog and then moved on the chart keeps the chart's range on Cancel.
void TestDialogAxisSettings::s4TypeXThenWheelZoomYThenCancelKeepsZoomedY()
{
    const QString error = compareTypeXThenWheelZoomYThenClose(AxisSettingsClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4WheelZoomYThenTypeXThenCancelKeepsZoomedY()
{
    const QString error = compareWheelThenTypeXThenClose(AxisSettingsClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4FocusXMinThenWheelThenTypeYThenCancelKeepsZoomedX()
{
    const QString error = compareFocusXMinWheelThenTypeYThenCancel();
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4DragXThenTypeYThenCancelKeepsDraggedXBitExact()
{
    const QString error = compareDragXThenTypeYThenCancelBitExact();
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4DragRightYThenTypeYThenCancelKeepsDraggedRightYBitExact()
{
    const QString error = compareDragRightYThenTypeYThenCancelBitExact();
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4TypeYThenDragXThenEscapeKeepsDraggedX()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisAndManualY(window); },
                      [](MainWindow &window) { return dragLogMagXAxis(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      typedYRangePreviewEdit(QStringLiteral("-20"), -20.0, QStringLiteral("5"), 5.0),
                      AxisSettingsClosePath::Escape);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4TypeXThenDragYThenEscapeKeepsDraggedY()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisScenarioState(window); },
                      [](MainWindow &window) { return dragLogMagYAxis(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      typedXRangePreviewEdit(), AxisSettingsClosePath::Escape);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4TypeYThenDragXThenWindowCloseKeepsDraggedX()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisAndManualY(window); },
                      [](MainWindow &window) { return dragLogMagXAxis(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      typedYRangePreviewEdit(QStringLiteral("-20"), -20.0, QStringLiteral("5"), 5.0),
                      AxisSettingsClosePath::WindowClose);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4TypeXThenDragYThenWindowCloseKeepsDraggedY()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisScenarioState(window); },
                      [](MainWindow &window) { return dragLogMagYAxis(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      typedXRangePreviewEdit(), AxisSettingsClosePath::WindowClose);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4TypeRightYThenDragLeftYThenEscapeKeepsDraggedY()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisAndPhaseOverlay(window); },
                      [](MainWindow &window) { return dragLogMagYAxis(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      typedRightYRangePreviewEdit(), AxisSettingsClosePath::Escape);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

// Also locks in the owner's decision: an axis edited in the dialog and then moved on the chart keeps the chart's range on Cancel.
void TestDialogAxisSettings::s4TypeXThenWheelZoomYThenWindowCloseKeepsZoomedY()
{
    const QString error = compareTypeXThenWheelZoomYThenClose(AxisSettingsClosePath::WindowClose);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4WheelZoomYThenTypeXThenWindowCloseKeepsZoomedY()
{
    const QString error = compareWheelThenTypeXThenClose(AxisSettingsClosePath::WindowClose);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4TwoPanesTypeYThenDragOtherPaneKeepsDraggedX()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisAndManualY(window); },
                      [](MainWindow &window) { return dragTdrXAxis(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      typedYRangePreviewEdit(QStringLiteral("-20"), -20.0, QStringLiteral("5"), 5.0),
                      AxisSettingsClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s4TwoPanesMixedEditAndDragCancelKeepsDrags()
{
    const QString error =
        runCancelScenario([](MainWindow &window) { return seedAxisAndManualY(window); },
                          [](MainWindow &window) { return dragLogMagXAndTdrY(window); },
                          [](MainWindow &window) { return openAxisSettingsFromView(window); },
                          [](MainWindow &window) { return applyTwoPaneMixedEdits(window); }, {},
                          [](MainWindow &window) {
                              return closeAxisSettingsDialog(visibleAxisSettingsDialog(window),
                                                             AxisSettingsClosePath::CancelButton);
                          },
                          axisSnapshotHook());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s5aThemeChangeThenCancelKeepsTheme()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisScenarioState(window); },
                      [](MainWindow &window) { return switchToLightTheme(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      defaultAxisPreviewEdit(), AxisSettingsClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s5bPlotTypeChangeThenCancelKeepsPlotType()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisScenarioState(window); },
                      [](MainWindow &window) { return changeLogMagPlotTypeToPhase(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      defaultAxisPreviewEdit(), AxisSettingsClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s5bTypeYThenPlotTypeThenRetypeYThenCancel()
{
    const QString error = runAxisCancel(
        [](MainWindow &window) { return seedAxisAndManualY(window); },
        [](MainWindow &window) { return changeLogMagPlotTypeToPhase(window); },
        [](MainWindow &window) { return openAxisSettingsFromView(window); },
        typedYRangePreviewEdit(QStringLiteral("-45.5"), -45.5, QStringLiteral("12.5"), 12.5),
        AxisSettingsClosePath::CancelButton, [](MainWindow &window) {
            AxisPreviewEdit edit =
                typedYRangePreviewEdit(QStringLiteral("-20"), -20.0, QStringLiteral("5"), 5.0);
            edit.uncheck_auto_y = 1;
            return applyAxisPreviewEdit(window, visibleAxisSettingsDialog(window), edit);
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s1CancelRestoresEditedRangesOnTwoPanes()
{
    const QString error = runCancelScenario(
        [](MainWindow &window) { return seedAxisScenarioState(window); }, {},
        [](MainWindow &window) { return openAxisSettingsFromView(window); },
        [](MainWindow &window) {
            QString edit_error =
                applyAxisPreviewEdit(window, visibleAxisSettingsDialog(window), defaultAxisPreviewEdit());
            if (!edit_error.isEmpty()) {
                return edit_error;
            }
            AxisPreviewEdit tdr;
            tdr.pane_index = kAxisPaneTdr;
            tdr.uncheck_auto_x = 1;
            setAxisEditNumber(tdr.x_min, tdr.has_x_min_value, tdr.x_min_value, QStringLiteral("1 m"), 1.0);
            setAxisEditNumber(tdr.x_max, tdr.has_x_max_value, tdr.x_max_value, QStringLiteral("8 m"), 8.0);
            return applyAxisPreviewEdit(window, visibleAxisSettingsDialog(window), tdr);
        },
        {},
        [](MainWindow &window) {
            return closeAxisSettingsDialog(visibleAxisSettingsDialog(window),
                                           AxisSettingsClosePath::CancelButton);
        },
        axisSnapshotHook());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s5cYUnitsChangeThenCancelKeepsNewUnitRange()
{
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisAndManualY(window); },
                      [](MainWindow &window) { return changeLogMagYUnitsToLinear(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); },
                      manualYRangePreviewEdit(), AxisSettingsClosePath::CancelButton,
                      [](MainWindow &window) { return requireAxisDialogMatchesChart(window, kAxisPaneLogMag); });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s5cXUnitsChangeThenCancelKeepsNewUnitRange()
{
    AxisPreviewEdit edit = defaultAxisPreviewEdit();
    edit.pane_index = kAxisPaneTdr;
    edit.uncheck_auto_x = 1;
    setAxisEditNumber(edit.x_min, edit.has_x_min_value, edit.x_min_value, QStringLiteral("1 m"), 1.0);
    setAxisEditNumber(edit.x_max, edit.has_x_max_value, edit.x_max_value, QStringLiteral("8 m"), 8.0);
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisScenarioState(window); },
                      [](MainWindow &window) { return changeTdrXUnitsToFeet(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); }, edit,
                      AxisSettingsClosePath::CancelButton,
                      [](MainWindow &window) { return requireAxisDialogMatchesChart(window, kAxisPaneTdr); });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s5cAutoYThenYUnitsChangeThenCancelKeepsAutoLinear()
{
    const QString error = runCancelScenario(
        [](MainWindow &window) { return seedAxisAndManualY(window); },
        [](MainWindow &window) { return changeLogMagYUnitsToLinear(window); },
        [](MainWindow &window) { return openAxisSettingsFromView(window); },
        [](MainWindow &window) { return tickAxisAutoRangeY(window); },
        [](MainWindow &window) { return requireAxisDialogMatchesChart(window, kAxisPaneLogMag); },
        [](MainWindow &window) {
            return closeAxisSettingsDialog(visibleAxisSettingsDialog(window),
                                           AxisSettingsClosePath::CancelButton);
        },
        axisSnapshotHook());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s5cAutoXThenTdrFeetThenCancelKeepsAutoFeet()
{
    const QString error = runCancelScenario(
        [](MainWindow &window) { return seedAxisAndManualTdrX(window); },
        [](MainWindow &window) { return changeTdrXUnitsToFeet(window); },
        [](MainWindow &window) { return openAxisSettingsFromView(window); },
        [](MainWindow &window) {
            QString select = selectAxisChartPane(visibleAxisSettingsDialog(window), kAxisPaneTdr);
            if (!select.isEmpty()) {
                return select;
            }
            return tickAxisAutoRangeX(window);
        },
        [](MainWindow &window) { return requireAxisDialogMatchesChart(window, kAxisPaneTdr); },
        [](MainWindow &window) {
            return closeAxisSettingsDialog(visibleAxisSettingsDialog(window),
                                           AxisSettingsClosePath::CancelButton);
        },
        axisSnapshotHook());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s5dOverlayChangeThenCancelKeepsNewRightY()
{
    const QString error = runAxisCancel(
        [](MainWindow &window) { return seedAxisAndPhaseOverlay(window); },
        [](MainWindow &window) {
            return setLogMagOverlay(window, OverlaySignal::S11Swr, OverlayAxis::RightY);
        },
        [](MainWindow &window) { return openAxisSettingsFromView(window); }, overlayRightYPreviewEdit(),
        AxisSettingsClosePath::CancelButton,
        [](MainWindow &window) { return requireAxisDialogMatchesChart(window, kAxisPaneLogMag); });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s5dOverlayNoneToPhaseThenCancelKeepsRightY()
{
    const QString error = runAxisCancel(
        [](MainWindow &window) { return seedAxisScenarioState(window); },
        [](MainWindow &window) {
            return setLogMagOverlay(window, OverlaySignal::S11Phase, OverlayAxis::RightY);
        },
        [](MainWindow &window) { return openAxisSettingsFromView(window); }, defaultAxisPreviewEdit(),
        AxisSettingsClosePath::CancelButton,
        [](MainWindow &window) { return requireAxisDialogMatchesChart(window, kAxisPaneLogMag); });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s6LiveSweepAfterAutoYThenCancelRestoresManualY()
{
    const QString error = runCancelScenario(
        [](MainWindow &window) { return seedAxisAndManualY(window); },
        [](MainWindow &window) { return injectShiftedLiveSweep(window); },
        [](MainWindow &window) { return openAxisSettingsFromView(window); },
        [](MainWindow &window) { return tickAxisAutoRangeY(window); }, {},
        [](MainWindow &window) {
            return closeAxisSettingsDialog(visibleAxisSettingsDialog(window),
                                           AxisSettingsClosePath::CancelButton);
        },
        axisSnapshotHook());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s6ReplaySweepAfterAutoYThenCancelRestoresManualY()
{
    QString error;
    SnapshotPair control;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisAndManualY(*window);
        }
        auto *connect = window->findChild<QPushButton *>(QStringLiteral("serialConnect"));
        if (error.isEmpty() && connect == nullptr) {
            error = QStringLiteral("serialConnect missing");
        }
        if (error.isEmpty()) {
            connect->click();
            QApplication::processEvents();
        }
        auto *controller = window->findChild<VnaController *>();
        if (error.isEmpty()) {
            QTRY_VERIFY_WITH_TIMEOUT(controller != nullptr && controller->isConnected(), 5000);
            if (controller == nullptr || !controller->isConnected()) {
                error = QStringLiteral("ReplayVNA did not connect");
            }
        }
        QSignalSpy spy(controller, &VnaController::sweepFinished);
        if (error.isEmpty()) {
            error = startReplaySingleSweep(*window, &spy);
        }
        if (error.isEmpty()) {
            QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 1 && controller != nullptr && !controller->isSweeping(),
                                     5000);
            if (spy.count() < 1) {
                error = QStringLiteral("control ReplayVNA sweepFinished did not arrive");
            }
        }
        if (error.isEmpty()) {
            control = captureThenCloseRestore(window, axisSnapshotHook());
            error = control.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisAndManualY(*window);
        }
        auto *connect = window->findChild<QPushButton *>(QStringLiteral("serialConnect"));
        if (error.isEmpty() && connect == nullptr) {
            error = QStringLiteral("serialConnect missing");
        }
        if (error.isEmpty()) {
            connect->click();
            QApplication::processEvents();
        }
        auto *controller = window->findChild<VnaController *>();
        if (error.isEmpty()) {
            QTRY_VERIFY_WITH_TIMEOUT(controller != nullptr && controller->isConnected(), 5000);
            if (controller == nullptr || !controller->isConnected()) {
                error = QStringLiteral("ReplayVNA did not connect");
            }
        }
        if (error.isEmpty()) {
            error = openAxisSettingsFromView(*window);
        }
        if (error.isEmpty()) {
            error = tickAxisAutoRangeY(*window);
        }
        QSignalSpy spy(controller, &VnaController::sweepFinished);
        if (error.isEmpty()) {
            error = startReplaySingleSweep(*window, &spy);
        }
        if (error.isEmpty()) {
            QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 1 && controller != nullptr && !controller->isSweeping(),
                                     5000);
            if (spy.count() < 1) {
                error = QStringLiteral("preview ReplayVNA sweepFinished did not arrive");
            }
        }
        if (error.isEmpty()) {
            error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window),
                                            AxisSettingsClosePath::CancelButton);
        }
        if (error.isEmpty()) {
            actual = captureThenCloseRestore(window, axisSnapshotHook());
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(control.live, actual.live, control.restored, actual.restored,
                                    QStringLiteral("ReplayVNA sweep Cancel"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s7WindowCloseDuringPreviewRestoresCommitted()
{
    const QString error = compareCloseDuringPreview(
        [](MainWindow &window) { return seedAxisScenarioState(window); }, {}, {});
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s7PopOutWindowCloseDuringPreviewRestoresCommitted()
{
    const QString error = compareCloseDuringPreview(
        [](MainWindow &window) {
            QString seed = seedAxisScenarioState(window);
            if (!seed.isEmpty()) {
                return seed;
            }
            return popOutLogMagPane(window);
        },
        {}, {});
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s7CloseAfterAutoYAndSweepRestoresManualY()
{
    const QString error = compareCloseDuringPreview(
        [](MainWindow &window) { return seedAxisAndManualY(window); },
        [](MainWindow &window) { return injectShiftedLiveSweep(window); },
        [](MainWindow &window) { return tickAxisAutoRangeY(window); },
        typedYRangePreviewEdit(QStringLiteral("-45.5"), -45.5, QStringLiteral("12.5"), 12.5));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s7CloseAfterOverlayChangeRestoresNewRightY()
{
    const QString error = compareCloseDuringPreview(
        [](MainWindow &window) { return seedAxisAndPhaseOverlay(window); },
        [](MainWindow &window) {
            return setLogMagOverlay(window, OverlaySignal::S11Swr, OverlayAxis::RightY);
        },
        {}, overlayRightYPreviewEdit());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s7CloseAfterTypeYAndDragXKeepsDraggedX()
{
    const QString error = compareCloseDuringPreview(
        [](MainWindow &window) { return seedAxisAndManualY(window); },
        [](MainWindow &window) { return dragLogMagXAxis(window); }, {},
        typedYRangePreviewEdit(QStringLiteral("-20"), -20.0, QStringLiteral("5"), 5.0));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s7CloseAfterTypeXAndDragYKeepsDraggedY()
{
    const QString error = compareCloseDuringPreview(
        [](MainWindow &window) { return seedAxisScenarioState(window); },
        [](MainWindow &window) { return dragLogMagYAxis(window); }, {}, typedXRangePreviewEdit());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s7CloseAfterTypeRightYAndDragYKeepsDraggedY()
{
    const QString error = compareCloseDuringPreview(
        [](MainWindow &window) { return seedAxisAndPhaseOverlay(window); },
        [](MainWindow &window) { return dragLogMagYAxis(window); }, {}, typedRightYRangePreviewEdit());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s7CloseAfterFocusXMinWheelAndTypeYKeepsZoomedX()
{
    const QString error = compareCloseAfterFocusXMinWheelAndTypeY();
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s7CloseAfterWheelZoomYAndTypeXKeepsZoomedY()
{
    const QString error = compareCloseAfterWheelThenTypeX();
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s7CloseAfterTwoPanesMixedEditAndDragKeepsDrags()
{
    QString error;
    SnapshotPair control;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisAndManualY(*window);
        }
        if (error.isEmpty()) {
            error = dragLogMagXAndTdrY(*window);
        }
        if (error.isEmpty()) {
            window->close();
            QApplication::processEvents();
            control = captureThenCloseRestore(window, axisSnapshotHook());
            error = control.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisAndManualY(*window);
        }
        if (error.isEmpty()) {
            error = openAxisSettingsFromView(*window);
        }
        if (error.isEmpty()) {
            error = applyTwoPaneMixedEdits(*window);
        }
        if (error.isEmpty()) {
            error = dragLogMagXAndTdrY(*window);
        }
        if (error.isEmpty()) {
            window->close();
            QApplication::processEvents();
            actual = captureThenCloseRestore(window, axisSnapshotHook());
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPairPersistedRestore(snapshotWithoutDialogFields(control.live),
                                                    snapshotWithoutDialogFields(actual.live),
                                                    control.restored, actual.restored,
                                                    QStringLiteral("close after two-pane mixed edit and drag"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s8OkCommitsEditedValues()
{
    const AxisPreviewEdit edit = defaultAxisPreviewEdit();
    const AxisStyleSettings expected_style = []() {
        AxisStyleSettings style = seededAxisScenarioStyle();
        style.showVerticalGrid = false;
        style.showHorizontalGrid = true;
        style.showMinorTicksX = true;
        style.showMinorTicksY = false;
        style.minorTicksPerMajor = 5;
        style.axisFontSizePt = 13.5;
        return style;
    }();

    QString error;
    SnapshotPair expected;
    {
        auto expected_window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisScenarioState(*expected_window);
        }
        if (error.isEmpty()) {
            expected_window->setAxisStyle(expected_style);
            QApplication::processEvents();
            ChartWidget *chart = expected_window->chartPane(kAxisPaneLogMag);
            if (chart == nullptr) {
                error = QStringLiteral("logmag pane missing");
            } else {
                ChartAxisRange range = chart->cartesianAxisRange();
                range.autoRangeY = false;
                range.yMin = -45.5;
                range.yMax = 12.5;
                chart->applyCartesianAxisRange(range);
                QApplication::processEvents();
            }
        }
        if (error.isEmpty()) {
            expected = captureThenCloseRestore(expected_window, axisSnapshotHook());
            error = expected.error;
        } else {
            closeAndDestroy(expected_window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = openAxisSettingsFromView(*window);
        }
        if (error.isEmpty()) {
            error = applyAxisPreviewEdit(*window, visibleAxisSettingsDialog(*window), edit);
        }
        if (error.isEmpty()) {
            error = clickAxisDialogButton(visibleAxisSettingsDialog(*window),
                                          QStringLiteral("axisSettingsOk"));
        }
        if (error.isEmpty() && window->currentAxisStyle() != expected_style) {
            error = QStringLiteral("OK did not commit the edited axis style");
        }
        if (error.isEmpty()) {
            actual = captureThenCloseRestore(window, axisSnapshotHook());
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(expected.live, actual.live, expected.restored, actual.restored,
                                    QStringLiteral("OK"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s9ApplyThenEditThenCancelKeepsAppliedState()
{
    const AxisPreviewEdit applied = defaultAxisPreviewEdit();
    AxisPreviewEdit second;
    second.pane_index = kAxisPaneLogMag;
    second.font_size = QStringLiteral("16.0");
    second.minor_ticks = QStringLiteral("2");
    second.show_vertical_grid = 1;
    setAxisEditNumber(second.y_min, second.has_y_min_value, second.y_min_value, QStringLiteral("-20"), -20.0);
    setAxisEditNumber(second.y_max, second.has_y_max_value, second.y_max_value, QStringLiteral("5"), 5.0);

    const AxisStyleSettings applied_style = []() {
        AxisStyleSettings style = seededAxisScenarioStyle();
        style.showVerticalGrid = false;
        style.showHorizontalGrid = true;
        style.showMinorTicksX = true;
        style.showMinorTicksY = false;
        style.minorTicksPerMajor = 5;
        style.axisFontSizePt = 13.5;
        return style;
    }();

    QString error;
    SnapshotPair expected;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisScenarioState(*window);
        }
        if (error.isEmpty()) {
            window->setAxisStyle(applied_style);
            QApplication::processEvents();
            ChartWidget *chart = window->chartPane(kAxisPaneLogMag);
            if (chart == nullptr) {
                error = QStringLiteral("logmag pane missing");
            } else {
                ChartAxisRange range = chart->cartesianAxisRange();
                range.autoRangeY = false;
                range.yMin = -45.5;
                range.yMax = 12.5;
                chart->applyCartesianAxisRange(range);
                QApplication::processEvents();
            }
        }
        if (error.isEmpty()) {
            expected = captureThenCloseRestore(window, axisSnapshotHook());
            error = expected.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromChartMenu(*window, kAxisPaneLogMag);
    }
    if (error.isEmpty()) {
        error = applyAxisPreviewEdit(*window, visibleAxisSettingsDialog(*window), applied);
    }
    if (error.isEmpty()) {
        error = clickAxisDialogButton(visibleAxisSettingsDialog(*window), QStringLiteral("axisSettingsApply"));
    }
    if (error.isEmpty()) {
        error = applyAxisPreviewEdit(*window, visibleAxisSettingsDialog(*window), second);
    }
    if (error.isEmpty()) {
        error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window),
                                        AxisSettingsClosePath::CancelButton);
    }
    SnapshotPair actual;
    if (error.isEmpty()) {
        actual = captureThenCloseRestore(window, axisSnapshotHook());
        error = actual.error;
    } else {
        closeAndDestroy(window);
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(expected.live, actual.live, expected.restored, actual.restored,
                                    QStringLiteral("Apply then Cancel"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s9ApplyThenDragOtherAxisThenCancelKeepsAppliedAndDrag()
{
    const AxisPreviewEdit applied =
        typedYRangePreviewEdit(QStringLiteral("-20"), -20.0, QStringLiteral("5"), 5.0);

    QString error;
    SnapshotPair expected;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisAndManualY(*window);
        }
        if (error.isEmpty()) {
            ChartWidget *chart = window->chartPane(kAxisPaneLogMag);
            if (chart == nullptr) {
                error = QStringLiteral("logmag pane missing");
            } else {
                ChartAxisRange range = chart->cartesianAxisRange();
                range.autoRangeY = false;
                range.yMin = -20.0;
                range.yMax = 5.0;
                chart->applyCartesianAxisRange(range);
                QApplication::processEvents();
            }
        }
        if (error.isEmpty()) {
            error = dragLogMagXAxis(*window);
        }
        if (error.isEmpty()) {
            expected = captureThenCloseRestore(window, axisSnapshotHook());
            error = expected.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisAndManualY(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = applyAxisPreviewEdit(*window, visibleAxisSettingsDialog(*window), applied);
    }
    if (error.isEmpty()) {
        error = clickAxisDialogButton(visibleAxisSettingsDialog(*window), QStringLiteral("axisSettingsApply"));
    }
    if (error.isEmpty()) {
        error = dragLogMagXAxis(*window);
    }
    if (error.isEmpty()) {
        error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window),
                                        AxisSettingsClosePath::CancelButton);
    }
    SnapshotPair actual;
    if (error.isEmpty()) {
        actual = captureThenCloseRestore(window, axisSnapshotHook());
        error = actual.error;
    } else {
        closeAndDestroy(window);
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(expected.live, actual.live, expected.restored, actual.restored,
                                    QStringLiteral("Apply then drag then Cancel"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s9ApplyThenDragXThenRetypeYThenCancelKeepsAppliedAndDrag()
{
    const AxisPreviewEdit applied =
        typedYRangePreviewEdit(QStringLiteral("-20"), -20.0, QStringLiteral("5"), 5.0);
    const AxisPreviewEdit retyped =
        typedYRangePreviewEdit(QStringLiteral("-10"), -10.0, QStringLiteral("0"), 0.0);

    QString error;
    SnapshotPair expected;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedAxisAndManualY(*window);
        }
        if (error.isEmpty()) {
            ChartWidget *chart = window->chartPane(kAxisPaneLogMag);
            if (chart == nullptr) {
                error = QStringLiteral("logmag pane missing");
            } else {
                ChartAxisRange range = chart->cartesianAxisRange();
                range.autoRangeY = false;
                range.yMin = -20.0;
                range.yMax = 5.0;
                chart->applyCartesianAxisRange(range);
                QApplication::processEvents();
            }
        }
        if (error.isEmpty()) {
            error = dragLogMagXAxis(*window);
        }
        if (error.isEmpty()) {
            expected = captureThenCloseRestore(window, axisSnapshotHook());
            error = expected.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisAndManualY(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = applyAxisPreviewEdit(*window, visibleAxisSettingsDialog(*window), applied);
    }
    if (error.isEmpty()) {
        error = clickAxisDialogButton(visibleAxisSettingsDialog(*window), QStringLiteral("axisSettingsApply"));
    }
    if (error.isEmpty()) {
        error = dragLogMagXAxis(*window);
    }
    if (error.isEmpty()) {
        error = applyAxisPreviewEdit(*window, visibleAxisSettingsDialog(*window), retyped);
    }
    if (error.isEmpty()) {
        error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window),
                                        AxisSettingsClosePath::CancelButton);
    }
    SnapshotPair actual;
    if (error.isEmpty()) {
        actual = captureThenCloseRestore(window, axisSnapshotHook());
        error = actual.error;
    } else {
        closeAndDestroy(window);
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(expected.live, actual.live, expected.restored, actual.restored,
                                    QStringLiteral("Apply then drag X then retype Y then Cancel"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

QString typeManualYOnAutoLogMag(MainWindow &window)
{
    AxisPreviewEdit edit;
    edit.pane_index = kAxisPaneLogMag;
    edit.uncheck_auto_y = 1;
    setAxisEditNumber(edit.y_min, edit.has_y_min_value, edit.y_min_value, QStringLiteral("-45.5"), -45.5);
    setAxisEditNumber(edit.y_max, edit.has_y_max_value, edit.y_max_value, QStringLiteral("12.5"), 12.5);
    return applyAxisPreviewEdit(window, visibleAxisSettingsDialog(window), edit);
}

QString requireLogMagAutoY(MainWindow &window, const QString &when)
{
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing %1").arg(when);
    }
    if (!chart->viewport().autoRangeY()) {
        return QStringLiteral("logmag Y was not auto range %1").arg(when);
    }
    return {};
}

QString requireLogMagYLimitsChanged(MainWindow &window, double old_min, double old_max, const QString &when)
{
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing %1").arg(when);
    }
    if (chart->viewport().yMin() == old_min && chart->viewport().yMax() == old_max) {
        return QStringLiteral("logmag auto Y limits did not change %1").arg(when);
    }
    return {};
}

QString reopenAndUntickAutoYUsesCurrentLimits(MainWindow &window)
{
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing before reopen");
    }
    const double current_min = chart->viewport().yMin();
    const double current_max = chart->viewport().yMax();
    QString error = openAxisSettingsFromView(window);
    if (!error.isEmpty()) {
        return error;
    }
    error = requireAxisDialogMatchesChart(window, kAxisPaneLogMag);
    if (!error.isEmpty()) {
        return error;
    }
    auto *dialog = visibleAxisSettingsDialog(window);
    error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    if (!error.isEmpty()) {
        return error;
    }
    error = nanovna::scenario::setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY")),
                                           false, QStringLiteral("axisAutoRangeY"));
    if (!error.isEmpty()) {
        return error;
    }
    chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing after unticking Auto Range");
    }
    const auto close_enough = [](double actual, double expected) {
        const double scale = std::max(1.0, std::abs(expected));
        return std::abs(actual - expected) <= 1e-9 * scale;
    };
    if (chart->viewport().autoRangeY() || !close_enough(chart->viewport().yMin(), current_min)
        || !close_enough(chart->viewport().yMax(), current_max)) {
        return QStringLiteral("unticking Auto Range did not start from the current auto-fit Y limits: "
                              "chart %1..%2 expected %3..%4")
            .arg(QString::number(chart->viewport().yMin(), 'g', 17),
                 QString::number(chart->viewport().yMax(), 'g', 17), QString::number(current_min, 'g', 17),
                 QString::number(current_max, 'g', 17));
    }
    return requireAxisDialogMatchesChart(window, kAxisPaneLogMag);
}

QString runL1ReopenAfterSweep(AxisSettingsClosePath close_path)
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    ChartWidget *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    double old_min = 0.0;
    double old_max = 0.0;
    if (error.isEmpty() && chart == nullptr) {
        error = QStringLiteral("logmag pane missing");
    }
    if (error.isEmpty()) {
        error = requireLogMagAutoY(*window, QStringLiteral("after seed"));
    }
    if (error.isEmpty()) {
        old_min = chart->viewport().yMin();
        old_max = chart->viewport().yMax();
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = typeManualYOnAutoLogMag(*window);
    }
    if (error.isEmpty()) {
        error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window), close_path);
    }
    if (error.isEmpty()) {
        error = requireLogMagAutoY(*window, QStringLiteral("after Cancel"));
    }
    if (error.isEmpty()) {
        error = injectShiftedLiveSweep(*window);
    }
    if (error.isEmpty()) {
        error = requireLogMagAutoY(*window, QStringLiteral("after shifted sweep"));
    }
    if (error.isEmpty()) {
        error = requireLogMagYLimitsChanged(*window, old_min, old_max, QStringLiteral("after shifted sweep"));
    }
    if (error.isEmpty()) {
        error = reopenAndUntickAutoYUsesCurrentLimits(*window);
    }
    closeAndDestroy(window);
    return error;
}

void TestDialogAxisSettings::l1ReopenAfterCancelAndLiveSweepShowsCurrentYLimits()
{
    const QString error = runL1ReopenAfterSweep(AxisSettingsClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::l1ReopenAfterEscapeAndLiveSweepShowsCurrentYLimits()
{
    const QString error = runL1ReopenAfterSweep(AxisSettingsClosePath::Escape);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::l1ReopenAfterDialogCloseAndLiveSweepShowsCurrentYLimits()
{
    const QString error = runL1ReopenAfterSweep(AxisSettingsClosePath::WindowClose);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::l1ReopenAfterOkAndLiveSweepShowsCurrentYLimits()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisAndManualY(*window);
    }
    ChartWidget *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    double old_min = 0.0;
    double old_max = 0.0;
    if (error.isEmpty() && chart == nullptr) {
        error = QStringLiteral("logmag pane missing");
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = tickAxisAutoRangeY(*window);
    }
    if (error.isEmpty()) {
        error = clickAxisDialogButton(visibleAxisSettingsDialog(*window), QStringLiteral("axisSettingsOk"));
    }
    if (error.isEmpty()) {
        error = requireLogMagAutoY(*window, QStringLiteral("after OK"));
    }
    if (error.isEmpty()) {
        chart = window->chartPane(kAxisPaneLogMag);
        if (chart == nullptr) {
            error = QStringLiteral("logmag pane missing after OK");
        } else {
            old_min = chart->viewport().yMin();
            old_max = chart->viewport().yMax();
            error = injectShiftedLiveSweep(*window);
        }
    }
    if (error.isEmpty()) {
        error = requireLogMagAutoY(*window, QStringLiteral("after shifted sweep"));
    }
    if (error.isEmpty()) {
        error = requireLogMagYLimitsChanged(*window, old_min, old_max, QStringLiteral("after shifted sweep"));
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = requireAxisDialogMatchesChart(*window, kAxisPaneLogMag);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

QString typeManualXOnAutoLogMag(MainWindow &window)
{
    return applyAxisPreviewEdit(window, visibleAxisSettingsDialog(window), typedXRangePreviewEdit());
}

QString requireLogMagAutoX(MainWindow &window, const QString &when)
{
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing %1").arg(when);
    }
    if (!chart->viewport().autoRangeX()) {
        return QStringLiteral("logmag X was not auto range %1").arg(when);
    }
    return {};
}

QString requireLogMagXLimitsChanged(MainWindow &window, double old_min, double old_max, const QString &when)
{
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing %1").arg(when);
    }
    if (chart->viewport().xMin() == old_min && chart->viewport().xMax() == old_max) {
        return QStringLiteral("logmag auto X limits did not change %1").arg(when);
    }
    return {};
}

QString reopenAndUntickAutoXUsesCurrentLimits(MainWindow &window)
{
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing before reopen");
    }
    const double current_min = chart->viewport().xMin();
    const double current_max = chart->viewport().xMax();
    QString error = openAxisSettingsFromView(window);
    if (!error.isEmpty()) {
        return error;
    }
    error = requireAxisDialogMatchesChart(window, kAxisPaneLogMag);
    if (!error.isEmpty()) {
        return error;
    }
    auto *dialog = visibleAxisSettingsDialog(window);
    error = selectAxisTab(dialog, 0, QStringLiteral("X-Axis"));
    if (!error.isEmpty()) {
        return error;
    }
    error = nanovna::scenario::setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX")),
                                           false, QStringLiteral("axisAutoRangeX"));
    if (!error.isEmpty()) {
        return error;
    }
    chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing after unticking Auto Range X");
    }
    const auto close_enough = [](double actual, double expected) {
        const double scale = std::max(1.0, std::abs(expected));
        return std::abs(actual - expected) <= 1e-9 * scale;
    };
    if (chart->viewport().autoRangeX() || !close_enough(chart->viewport().xMin(), current_min)
        || !close_enough(chart->viewport().xMax(), current_max)) {
        return QStringLiteral("unticking Auto Range X did not start from the current auto-fit X limits: "
                              "chart %1..%2 expected %3..%4")
            .arg(QString::number(chart->viewport().xMin(), 'g', 17),
                 QString::number(chart->viewport().xMax(), 'g', 17), QString::number(current_min, 'g', 17),
                 QString::number(current_max, 'g', 17));
    }
    return requireAxisDialogMatchesChart(window, kAxisPaneLogMag);
}

void TestDialogAxisSettings::l1ReopenAfterCancelAndLiveSweepShowsCurrentXLimits()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    ChartWidget *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    double old_min = 0.0;
    double old_max = 0.0;
    if (error.isEmpty() && chart == nullptr) {
        error = QStringLiteral("logmag pane missing");
    }
    if (error.isEmpty()) {
        error = requireLogMagAutoX(*window, QStringLiteral("after seed"));
    }
    if (error.isEmpty()) {
        old_min = chart->viewport().xMin();
        old_max = chart->viewport().xMax();
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = typeManualXOnAutoLogMag(*window);
    }
    if (error.isEmpty()) {
        error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window),
                                        AxisSettingsClosePath::CancelButton);
    }
    if (error.isEmpty()) {
        error = requireLogMagAutoX(*window, QStringLiteral("after Cancel"));
    }
    if (error.isEmpty()) {
        error = injectShiftedLiveSweep(*window);
    }
    if (error.isEmpty()) {
        error = requireLogMagAutoX(*window, QStringLiteral("after shifted sweep"));
    }
    if (error.isEmpty()) {
        error = requireLogMagXLimitsChanged(*window, old_min, old_max, QStringLiteral("after shifted sweep"));
    }
    if (error.isEmpty()) {
        error = reopenAndUntickAutoXUsesCurrentLimits(*window);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

QString requireAxisRangeControlsEnabled(AxisSettingsDialog *dialog, bool enabled, const QString &when)
{
    if (dialog == nullptr) {
        return QStringLiteral("axis settings dialog missing %1").arg(when);
    }
    auto *combo = dialog->findChild<QComboBox *>(QStringLiteral("axisChartCombo"));
    auto *tabs = dialog->findChild<QTabWidget *>(QStringLiteral("axisSettingsTabs"));
    auto *auto_x = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"));
    auto *auto_y = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"));
    auto *auto_right_y = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY"));
    auto *xmin = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin"));
    auto *xmax = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax"));
    auto *ymin = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin"));
    auto *ymax = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMax"));
    if (combo == nullptr || tabs == nullptr || auto_x == nullptr || auto_y == nullptr || auto_right_y == nullptr
        || xmin == nullptr || xmax == nullptr || ymin == nullptr || ymax == nullptr) {
        return QStringLiteral("axis range controls missing %1").arg(when);
    }
    if (enabled) {
        if (combo->count() <= 0) {
            return QStringLiteral("Chart list was empty %1").arg(when);
        }
        if (!combo->isEnabled() || !tabs->isTabEnabled(0) || !tabs->isTabEnabled(1) || !auto_x->isEnabled()
            || !auto_y->isEnabled()) {
            return QStringLiteral("range controls stayed disabled %1").arg(when);
        }
        return {};
    }
    if (combo->count() != 0) {
        return QStringLiteral("Chart list had %1 entries %2, expected 0").arg(combo->count()).arg(when);
    }
    if (combo->isEnabled() || tabs->isTabEnabled(0) || tabs->isTabEnabled(1) || tabs->isTabEnabled(2)
        || auto_x->isEnabled() || auto_y->isEnabled() || auto_right_y->isEnabled() || xmin->isEnabled()
        || xmax->isEnabled() || ymin->isEnabled() || ymax->isEnabled()) {
        return QStringLiteral("range controls stayed enabled with an empty Chart list %1").arg(when);
    }
    if (!tabs->isTabEnabled(3)) {
        return QStringLiteral("Style / Ticks tab was disabled %1").arg(when);
    }
    return {};
}

void TestDialogAxisSettings::emptyCartesianChartListDisablesRangeControls()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = triggerViewAction(*window, QStringLiteral("Layout 1×1"));
    }
    ChartWidget *smith = window ? window->chartPane(0) : nullptr;
    if (error.isEmpty() && (smith == nullptr || smith->hasCartesianAxes())) {
        error = QStringLiteral("Layout 1×1 did not leave a Smith-only pane");
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = requireAxisRangeControlsEnabled(visibleAxisSettingsDialog(*window), false,
                                                QStringLiteral("after Layout 1×1"));
    }
    if (error.isEmpty()) {
        error = triggerViewAction(*window, QStringLiteral("Layout 2×2"));
    }
    if (error.isEmpty() && visibleAxisSettingsDialog(*window) == nullptr) {
        error = QStringLiteral("axis settings dialog closed after charts returned");
    }
    if (error.isEmpty()) {
        error = requireAxisRangeControlsEnabled(visibleAxisSettingsDialog(*window), true,
                                                QStringLiteral("after Layout 2×2"));
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::firstOpenLandsOnXAxisTab()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    AxisSettingsDialog *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty() && dialog == nullptr) {
        error = QStringLiteral("axis settings dialog missing after first open");
    }
    if (error.isEmpty() && dialog->currentTab() != 0) {
        error = QStringLiteral("first Axis Settings open landed on tab %1, expected X-Axis")
                    .arg(dialog->currentTab());
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::yAxisTabSurvivesEmptyChartListThenReturn()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = selectAxisTab(visibleAxisSettingsDialog(*window), 1, QStringLiteral("Y-Axis"));
    }
    if (error.isEmpty()) {
        error = triggerViewAction(*window, QStringLiteral("Layout 1×1"));
    }
    AxisSettingsDialog *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty() && (dialog == nullptr || dialog->currentTab() != 3)) {
        error = QStringLiteral("empty Chart list did not move Axis Settings to Style / Ticks");
    }
    if (error.isEmpty()) {
        error = triggerViewAction(*window, QStringLiteral("Layout 2×2"));
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty() && (dialog == nullptr || dialog->currentTab() != 1)) {
        error = QStringLiteral("Y-Axis selection did not survive Layout 1×1 then 2×2");
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::openDialogDisablesThenReenablesRangeControlsAcrossLayouts()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = requireAxisRangeControlsEnabled(visibleAxisSettingsDialog(*window), true,
                                                QStringLiteral("after opening in Layout 2×2"));
    }
    if (error.isEmpty()) {
        error = requireAxisDialogMatchesChart(*window, kAxisPaneLogMag);
    }
    if (error.isEmpty()) {
        error = triggerViewAction(*window, QStringLiteral("Layout 1×1"));
    }
    if (error.isEmpty() && visibleAxisSettingsDialog(*window) == nullptr) {
        error = QStringLiteral("axis settings dialog closed after Layout 1×1");
    }
    if (error.isEmpty()) {
        error = requireAxisRangeControlsEnabled(visibleAxisSettingsDialog(*window), false,
                                                QStringLiteral("after Layout 1×1"));
    }
    if (error.isEmpty()) {
        error = triggerViewAction(*window, QStringLiteral("Layout 2×2"));
    }
    if (error.isEmpty() && visibleAxisSettingsDialog(*window) == nullptr) {
        error = QStringLiteral("axis settings dialog closed after charts returned");
    }
    if (error.isEmpty()) {
        error = requireAxisRangeControlsEnabled(visibleAxisSettingsDialog(*window), true,
                                                QStringLiteral("after returning to Layout 2×2"));
    }
    if (error.isEmpty()) {
        error = requireAxisDialogMatchesChart(*window, kAxisPaneLogMag);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::selectedChartChangeShowsChartLimits()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = triggerViewAction(*window, QStringLiteral("Layout 1×1"));
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = requireAxisRangeControlsEnabled(visibleAxisSettingsDialog(*window), false,
                                                QStringLiteral("after Layout 1×1"));
    }
    if (error.isEmpty()) {
        error = triggerViewAction(*window, QStringLiteral("Layout 1×2"));
    }
    AxisSettingsDialog *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    ChartWidget *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty() && (dialog == nullptr || chart == nullptr || !chart->hasCartesianAxes())) {
        error = QStringLiteral("Layout 1×2 did not restore a Cartesian chart under the open dialog");
    }
    if (error.isEmpty() && dialog->currentPaneIndex() != kAxisPaneLogMag) {
        error = QStringLiteral("selected chart did not change to pane %1 after Layout 1×2")
                    .arg(kAxisPaneLogMag);
    }
    QString match;
    if (error.isEmpty()) {
        match = requireAxisDialogMatchesChart(*window, kAxisPaneLogMag);
        error = rejectUnexpectedAxisRangeMismatch(dialog, match, true);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY2(match.isEmpty(), qPrintable(match));
}

void TestDialogAxisSettings::paneSmithChangeShowsRemainingChartLimits()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    AxisSettingsDialog *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty()) {
        error = selectAxisChartPane(dialog, kAxisPaneTdr);
    }
    if (error.isEmpty() && (dialog == nullptr || dialog->currentPaneIndex() != kAxisPaneTdr)) {
        error = QStringLiteral("Axis Settings did not select pane %1").arg(kAxisPaneTdr);
    }
    if (error.isEmpty()) {
        error = changeTdrPlotTypeToSmith(*window);
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    ChartWidget *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty() && (dialog == nullptr || chart == nullptr || !chart->hasCartesianAxes())) {
        error = QStringLiteral("pane 3 Smith change did not leave a Cartesian pane 1 under the open dialog");
    }
    if (error.isEmpty() && dialog->currentPaneIndex() != kAxisPaneLogMag) {
        error = QStringLiteral("selected chart did not change to pane %1 after pane 3 became Smith")
                    .arg(kAxisPaneLogMag);
    }
    QString match;
    if (error.isEmpty()) {
        match = requireAxisDialogMatchesChart(*window, kAxisPaneLogMag);
        error = rejectUnexpectedAxisRangeMismatch(dialog, match, false);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY2(match.isEmpty(), qPrintable(match));
}

void TestDialogAxisSettings::l1ReopenAfterCancelAndReplaySweepShowsCurrentYLimits()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    ChartWidget *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    double old_min = 0.0;
    double old_max = 0.0;
    if (error.isEmpty() && chart == nullptr) {
        error = QStringLiteral("logmag pane missing");
    }
    if (error.isEmpty()) {
        error = requireLogMagAutoY(*window, QStringLiteral("after seed"));
    }
    if (error.isEmpty()) {
        old_min = chart->viewport().yMin();
        old_max = chart->viewport().yMax();
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = typeManualYOnAutoLogMag(*window);
    }
    if (error.isEmpty()) {
        error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window),
                                        AxisSettingsClosePath::CancelButton);
    }
    if (error.isEmpty()) {
        error = requireLogMagAutoY(*window, QStringLiteral("after Cancel"));
    }
    auto *connect = window ? window->findChild<QPushButton *>(QStringLiteral("serialConnect")) : nullptr;
    if (error.isEmpty() && connect == nullptr) {
        error = QStringLiteral("serialConnect missing");
    }
    if (error.isEmpty()) {
        connect->click();
        QApplication::processEvents();
    }
    auto *controller = window ? window->findChild<VnaController *>() : nullptr;
    if (error.isEmpty()) {
        QTRY_VERIFY_WITH_TIMEOUT(controller != nullptr && controller->isConnected(), 5000);
        if (controller == nullptr || !controller->isConnected()) {
            error = QStringLiteral("ReplayVNA did not connect");
        }
    }
    QSignalSpy spy(controller, &VnaController::sweepFinished);
    if (error.isEmpty()) {
        error = startReplaySingleSweep(*window, &spy);
    }
    if (error.isEmpty()) {
        QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 1 && controller != nullptr && !controller->isSweeping(), 5000);
        if (spy.count() < 1) {
            error = QStringLiteral("ReplayVNA sweepFinished did not arrive");
        }
    }
    if (error.isEmpty()) {
        error = requireLogMagAutoY(*window, QStringLiteral("after ReplayVNA sweep"));
    }
    if (error.isEmpty()) {
        error = requireLogMagYLimitsChanged(*window, old_min, old_max, QStringLiteral("after ReplayVNA sweep"));
    }
    if (error.isEmpty()) {
        error = reopenAndUntickAutoYUsesCurrentLimits(*window);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

QString changeLayoutToOneByTwo(MainWindow &window)
{
    return nanovna::scenario::triggerViewAction(window, QStringLiteral("Layout 1×2"));
}

QString changeLayoutNamed(MainWindow &window, const QString &action)
{
    return nanovna::scenario::triggerViewAction(window, action);
}

QString requireAxisChartComboCount(MainWindow &window, int expected, const QString &when)
{
    auto *dialog = visibleAxisSettingsDialog(window);
    if (dialog == nullptr) {
        return QStringLiteral("axis settings dialog missing while checking Chart list %1").arg(when);
    }
    auto *combo = dialog->findChild<QComboBox *>(QStringLiteral("axisChartCombo"));
    if (combo == nullptr) {
        return QStringLiteral("axisChartCombo missing %1").arg(when);
    }
    if (combo->count() != expected) {
        return QStringLiteral("Chart list has %1 entries %2, expected %3")
            .arg(combo->count())
            .arg(when)
            .arg(expected);
    }
    return {};
}

QString requireExactLogMagY(MainWindow &window, bool auto_y, double y_min, double y_max, const QString &when)
{
    const QString prepared = nanovna::scenario::prepareCartesianPane(window, kAxisPaneLogMag);
    if (!prepared.isEmpty()) {
        return prepared;
    }
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing %1").arg(when);
    }
    if (chart->viewport().autoRangeY() != auto_y || chart->viewport().yMin() != y_min
        || chart->viewport().yMax() != y_max) {
        return QStringLiteral("logmag Y was not the rebuilt range %1: auto=%2 min=%3 max=%4 expected auto=%5 %6..%7")
            .arg(when, chart->viewport().autoRangeY() ? QStringLiteral("true") : QStringLiteral("false"),
                 QString::number(chart->viewport().yMin(), 'g', 17),
                 QString::number(chart->viewport().yMax(), 'g', 17),
                 auto_y ? QStringLiteral("true") : QStringLiteral("false"), QString::number(y_min, 'g', 17),
                 QString::number(y_max, 'g', 17));
    }
    return {};
}

QString requirePaneYRestoreEmission(const QSignalSpy &spy, int pane_index, bool auto_y, double y_min,
                                    double y_max)
{
    for (int i = 0; i < spy.count(); ++i) {
        const QList<QVariant> args = spy.at(i);
        if (args.size() < 4 || args.at(1).toInt() != pane_index || !args.at(3).toBool()) {
            continue;
        }
        const ChartAxisRange range = args.at(2).value<ChartAxisRange>();
        if (range.autoRangeY == auto_y && range.yMin == y_min && range.yMax == y_max) {
            return {};
        }
        return QStringLiteral("dialog restore emission for pane %1 was Y auto=%2 %3..%4, expected auto=%5 %6..%7")
            .arg(pane_index)
            .arg(range.autoRangeY ? QStringLiteral("true") : QStringLiteral("false"),
                 QString::number(range.yMin, 'g', 17), QString::number(range.yMax, 'g', 17),
                 auto_y ? QStringLiteral("true") : QStringLiteral("false"), QString::number(y_min, 'g', 17),
                 QString::number(y_max, 'g', 17));
    }
    return QStringLiteral("dialog did not emit a pane %1 restore with apply_range true").arg(pane_index);
}

QString requirePaneRightYRestoreEmission(const QSignalSpy &spy, int pane_index, bool auto_right_y,
                                         double right_y_min, double right_y_max)
{
    for (int i = 0; i < spy.count(); ++i) {
        const QList<QVariant> args = spy.at(i);
        if (args.size() < 4 || args.at(1).toInt() != pane_index || !args.at(3).toBool()) {
            continue;
        }
        const ChartAxisRange range = args.at(2).value<ChartAxisRange>();
        if (range.autoRangeRightY == auto_right_y && range.rightYMin == right_y_min
            && range.rightYMax == right_y_max) {
            return {};
        }
        return QStringLiteral(
                   "dialog restore emission for pane %1 was Right Y auto=%2 %3..%4, expected auto=%5 %6..%7")
            .arg(pane_index)
            .arg(range.autoRangeRightY ? QStringLiteral("true") : QStringLiteral("false"),
                 QString::number(range.rightYMin, 'g', 17), QString::number(range.rightYMax, 'g', 17),
                 auto_right_y ? QStringLiteral("true") : QStringLiteral("false"),
                 QString::number(right_y_min, 'g', 17), QString::number(right_y_max, 'g', 17));
    }
    return QStringLiteral("dialog did not emit a pane %1 restore with apply_range true").arg(pane_index);
}

QString requireRebuiltLogMagAutoY(MainWindow &window, const QString &when);

QString captureRebuiltLogMagY(MainWindow &window, double *y_min, double *y_max)
{
    QString error = requireRebuiltLogMagAutoY(window, QStringLiteral("after layout change"));
    if (!error.isEmpty()) {
        return error;
    }
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing after layout change");
    }
    *y_min = chart->viewport().yMin();
    *y_max = chart->viewport().yMax();
    return {};
}

QString retypeLogMagYAfterLayout(MainWindow &window)
{
    AxisPreviewEdit edit =
        typedYRangePreviewEdit(QStringLiteral("-12"), -12.0, QStringLiteral("4"), 4.0);
    edit.uncheck_auto_y = 1;
    return applyAxisPreviewEdit(window, visibleAxisSettingsDialog(window), edit);
}

QString runL2RetypeAfterLayout(bool prior_auto_edit, bool close_window)
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisAndManualY(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty() && prior_auto_edit) {
        error = tickAxisAutoRangeY(*window);
    }
    if (error.isEmpty()) {
        error = changeLayoutToOneByTwo(*window);
    }
    double rebuilt_min = 0.0;
    double rebuilt_max = 0.0;
    if (error.isEmpty()) {
        error = captureRebuiltLogMagY(*window, &rebuilt_min, &rebuilt_max);
    }
    if (error.isEmpty() && visibleAxisSettingsDialog(*window) == nullptr) {
        error = QStringLiteral("axis settings dialog closed after layout change");
    }
    if (error.isEmpty()) {
        error = retypeLogMagYAfterLayout(*window);
    }
    if (error.isEmpty() && close_window) {
        window->close();
        QApplication::processEvents();
        error = requireExactLogMagY(*window, true, rebuilt_min, rebuilt_max,
                                    QStringLiteral("after main-window close"));
    } else if (error.isEmpty()) {
        error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window),
                                        AxisSettingsClosePath::CancelButton);
        if (error.isEmpty()) {
            error = requireExactLogMagY(*window, true, rebuilt_min, rebuilt_max, QStringLiteral("after Cancel"));
        }
    }
    closeAndDestroy(window);
    return error;
}

QString requireRebuiltLogMagAutoY(MainWindow &window, const QString &when)
{
    const QString prepared = nanovna::scenario::prepareCartesianPane(window, kAxisPaneLogMag);
    if (!prepared.isEmpty()) {
        return prepared;
    }
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing %1").arg(when);
    }
    if (!chart->hasCartesianAxes() || !chart->viewport().autoRangeY()) {
        return QStringLiteral("rebuilt logmag Y was not auto range %1: auto=%2 min=%3 max=%4")
            .arg(when, chart->viewport().autoRangeY() ? QStringLiteral("true") : QStringLiteral("false"),
                 QString::number(chart->viewport().yMin(), 'g', 17),
                 QString::number(chart->viewport().yMax(), 'g', 17));
    }
    if (chart->viewport().yMin() == -30.0 && chart->viewport().yMax() == 0.0) {
        return QStringLiteral("rebuilt logmag kept the old manual Y range %1").arg(when);
    }
    return {};
}

void TestDialogAxisSettings::l2LayoutChangeThenCancelKeepsRebuiltChartRange()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisAndManualY(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = tickAxisAutoRangeY(*window);
    }
    if (error.isEmpty()) {
        error = changeLayoutToOneByTwo(*window);
    }
    if (error.isEmpty()) {
        error = requireRebuiltLogMagAutoY(*window, QStringLiteral("after layout change"));
    }
    if (error.isEmpty() && visibleAxisSettingsDialog(*window) == nullptr) {
        error = QStringLiteral("axis settings dialog closed after layout change");
    }
    if (error.isEmpty()) {
        error = requireAxisDialogMatchesChart(*window, kAxisPaneLogMag);
    }
    if (error.isEmpty()) {
        error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window),
                                        AxisSettingsClosePath::CancelButton);
    }
    if (error.isEmpty()) {
        error = requireRebuiltLogMagAutoY(*window, QStringLiteral("after Cancel"));
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::l2LayoutChangeThenWindowCloseKeepsRebuiltChartRange()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisAndManualY(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = tickAxisAutoRangeY(*window);
    }
    if (error.isEmpty()) {
        error = changeLayoutToOneByTwo(*window);
    }
    if (error.isEmpty()) {
        error = requireRebuiltLogMagAutoY(*window, QStringLiteral("after layout change"));
    }
    if (error.isEmpty()) {
        window->close();
        QApplication::processEvents();
        error = requireRebuiltLogMagAutoY(*window, QStringLiteral("after main-window close"));
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::l2LayoutChangeThenRetypeYThenCancelKeepsRebuiltChartRange()
{
    const QString error = runL2RetypeAfterLayout(true, false);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::l2LayoutChangeThenRetypeYThenWindowCloseKeepsRebuiltChartRange()
{
    const QString error = runL2RetypeAfterLayout(true, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::l2LayoutChangeWithoutPriorEditThenRetypeYThenCancelKeepsRebuiltChartRange()
{
    const QString error = runL2RetypeAfterLayout(false, false);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::l2LayoutChangeWithoutPriorEditThenRetypeYThenWindowCloseKeepsRebuiltChartRange()
{
    const QString error = runL2RetypeAfterLayout(false, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::l2LayoutChangeRefreshesChartComboCounts()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = requireAxisChartComboCount(*window, 3, QStringLiteral("on the default 2×2 layout"));
    }
    if (error.isEmpty()) {
        error = changeLayoutNamed(*window, QStringLiteral("Layout 1×2"));
    }
    if (error.isEmpty()) {
        error = requireAxisChartComboCount(*window, 1, QStringLiteral("after Layout 1×2"));
    }
    if (error.isEmpty()) {
        error = changeLayoutNamed(*window, QStringLiteral("Layout 1×1"));
    }
    if (error.isEmpty()) {
        error = requireAxisChartComboCount(*window, 0, QStringLiteral("after Layout 1×1"));
    }
    if (error.isEmpty()) {
        error = changeLayoutNamed(*window, QStringLiteral("Layout 2×2"));
    }
    if (error.isEmpty()) {
        error = requireAxisChartComboCount(*window, 3, QStringLiteral("after Layout 2×2"));
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::l2LayoutChangeThenRetypeYCancelEmitsRebuiltSnapshot()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisAndManualY(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = tickAxisAutoRangeY(*window);
    }
    if (error.isEmpty()) {
        error = changeLayoutToOneByTwo(*window);
    }
    double rebuilt_min = 0.0;
    double rebuilt_max = 0.0;
    if (error.isEmpty()) {
        error = captureRebuiltLogMagY(*window, &rebuilt_min, &rebuilt_max);
    }
    if (error.isEmpty()) {
        error = retypeLogMagYAfterLayout(*window);
    }
    auto *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty() && dialog == nullptr) {
        error = QStringLiteral("axis settings dialog closed before Cancel");
    }
    if (error.isEmpty()) {
        QSignalSpy spy(dialog, &AxisSettingsDialog::previewChanged);
        if (!spy.isValid()) {
            error = QStringLiteral("previewChanged spy is invalid");
        } else {
            error = closeAxisSettingsDialog(dialog, AxisSettingsClosePath::CancelButton);
            if (error.isEmpty()) {
                error = requirePaneYRestoreEmission(spy, kAxisPaneLogMag, true, rebuilt_min, rebuilt_max);
            }
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::l2OverlayChangeThenRetypeRightYCancelEmitsUpdatedSnapshot()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisAndPhaseOverlay(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = setLogMagOverlay(*window, OverlaySignal::S11Swr, OverlayAxis::RightY);
    }
    ChartWidget *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    bool overlay_auto = true;
    double overlay_min = 0.0;
    double overlay_max = 0.0;
    if (error.isEmpty() && (chart == nullptr || !chart->hasRightYAxis())) {
        error = QStringLiteral("logmag Right Y missing after overlay change");
    }
    if (error.isEmpty()) {
        overlay_auto = chart->viewport().autoRangeRightY();
        overlay_min = chart->viewport().rightYMin();
        overlay_max = chart->viewport().rightYMax();
        if (overlay_min == -80.0 && overlay_max == 80.0) {
            error = QStringLiteral("overlay change did not replace the seeded Right Y range");
        }
    }
    if (error.isEmpty()) {
        AxisPreviewEdit right_y = overlayRightYPreviewEdit();
        right_y.uncheck_auto_right_y = 1;
        error = applyAxisPreviewEdit(*window, visibleAxisSettingsDialog(*window), right_y);
    }
    auto *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty() && dialog == nullptr) {
        error = QStringLiteral("axis settings dialog closed before Cancel");
    }
    if (error.isEmpty()) {
        QSignalSpy spy(dialog, &AxisSettingsDialog::previewChanged);
        if (!spy.isValid()) {
            error = QStringLiteral("previewChanged spy is invalid");
        } else {
            error = closeAxisSettingsDialog(dialog, AxisSettingsClosePath::CancelButton);
            if (error.isEmpty()) {
                error = requirePaneRightYRestoreEmission(spy, kAxisPaneLogMag, overlay_auto, overlay_min,
                                                         overlay_max);
            }
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

QString changeSmithPaneToLogMag(MainWindow &window)
{
    ChartWidget *chart = window.chartPane(0);
    if (chart == nullptr) {
        return QStringLiteral("smith pane missing");
    }
    QMenu menu;
    chart->fillContextMenu(&menu);
    QMenu *plot_type = nanovna::scenario::findSubMenu(&menu, QStringLiteral("Plot Type"));
    const QString error = nanovna::scenario::triggerEnabledAction(
        nanovna::scenario::findMenuAction(plot_type, QStringLiteral("S11 LogMag")),
        QStringLiteral("Plot Type S11 LogMag"));
    if (!error.isEmpty()) {
        return error;
    }
    ChartWidget *logmag = window.chartPane(0);
    if (logmag == nullptr || !logmag->hasCartesianAxes()) {
        return QStringLiteral("smith pane did not become a cartesian chart");
    }
    return nanovna::scenario::prepareCartesianPane(window, 0);
}

QString runL3SmithToCartesianClose(AxisSettingsClosePath close_path)
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = seedManualYRange(*window, kAxisPaneLogMag, -30.0, 0.0);
    }
    if (error.isEmpty()) {
        error = seedManualYRange(*window, 2, 1.0, 3.0);
    }
    ChartWidget *logmag = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    ChartWidget *swr = window ? window->chartPane(2) : nullptr;
    if (error.isEmpty() && (logmag == nullptr || swr == nullptr)) {
        error = QStringLiteral("logmag or SWR pane missing");
    }
    if (error.isEmpty() && logmag->cartesianAxisRange().yMin == swr->cartesianAxisRange().yMin
        && logmag->cartesianAxisRange().yMax == swr->cartesianAxisRange().yMax) {
        error = QStringLiteral("pane 1 and pane 2 original Y ranges were not distinct");
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = applyAxisPreviewEdit(
            *window, visibleAxisSettingsDialog(*window),
            typedYRangePreviewEdit(QStringLiteral("-20"), -20.0, QStringLiteral("5"), 5.0));
    }
    if (error.isEmpty()) {
        error = changeSmithPaneToLogMag(*window);
    }
    auto *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty() && dialog == nullptr) {
        error = QStringLiteral("axis settings dialog closed after plot type change");
    }
    if (error.isEmpty()) {
        QSignalSpy spy(dialog, &AxisSettingsDialog::previewChanged);
        if (!spy.isValid()) {
            error = QStringLiteral("previewChanged spy is invalid");
        } else {
            // MainWindow restore can hide a list-position mix-up on the chart.
            // The dialog's own Cancel emission still shows the snapshot it used.
            error = closeAxisSettingsDialog(dialog, close_path);
            if (error.isEmpty()) {
                error = requirePaneYRestoreEmission(spy, kAxisPaneLogMag, false, -30.0, 0.0);
            }
            if (error.isEmpty()) {
                error = requireExactLogMagY(*window, false, -30.0, 0.0, QStringLiteral("after close"));
            }
        }
    }
    closeAndDestroy(window);
    return error;
}

void TestDialogAxisSettings::l3SmithToCartesianThenCancelRestoresByPane()
{
    const QString error = runL3SmithToCartesianClose(AxisSettingsClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::l3SmithToCartesianThenEscapeRestoresByPane()
{
    const QString error = runL3SmithToCartesianClose(AxisSettingsClosePath::Escape);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::l3SmithToCartesianThenDialogCloseRestoresByPane()
{
    const QString error = runL3SmithToCartesianClose(AxisSettingsClosePath::WindowClose);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::selectedChartChangeReloadsRightYAndAutoRange()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisAndPhaseOverlay(*window);
    }
    if (error.isEmpty()) {
        error = seedManualYRange(*window, kAxisPaneLogMag, -30.0, 0.0);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    AxisSettingsDialog *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty()) {
        error = selectAxisChartPane(dialog, kAxisPaneTdr);
    }
    ChartWidget *tdr = window ? window->chartPane(kAxisPaneTdr) : nullptr;
    ChartWidget *logmag = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty() && (tdr == nullptr || logmag == nullptr || !logmag->hasRightYAxis())) {
        error = QStringLiteral("TDR pane or logmag Right Y axis missing before Smith change");
    }
    if (error.isEmpty()
        && tdr->cartesianAxisRange().autoRangeY == logmag->cartesianAxisRange().autoRangeY
        && tdr->viewport().yMin() == logmag->viewport().yMin()
        && tdr->viewport().yMax() == logmag->viewport().yMax()) {
        error = QStringLiteral("pane 3 and pane 1 Y ranges were not distinct before Smith change");
    }
    if (error.isEmpty()) {
        error = changeTdrPlotTypeToSmith(*window);
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty() && (dialog == nullptr || dialog->currentPaneIndex() != kAxisPaneLogMag)) {
        error = QStringLiteral("selected chart did not change to pane %1 after pane 3 became Smith")
                    .arg(kAxisPaneLogMag);
    }
    if (error.isEmpty()) {
        error = requireAxisDialogMatchesChart(*window, kAxisPaneLogMag);
    }
    if (error.isEmpty()) {
        auto *auto_y = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"));
        auto *auto_right_y = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY"));
        if (auto_y == nullptr || auto_right_y == nullptr) {
            error = QStringLiteral("Auto Range checkboxes missing after selected chart change");
        } else if (auto_y->isChecked() || auto_right_y->isChecked()) {
            error = QStringLiteral("Auto Range did not match the newly selected chart after pane 3 became Smith");
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::selectedChartChangeThenTypeYCancelRestoresEditedAxis()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisAndManualY(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = selectAxisChartPane(visibleAxisSettingsDialog(*window), kAxisPaneTdr);
    }
    if (error.isEmpty()) {
        error = changeTdrPlotTypeToSmith(*window);
    }
    if (error.isEmpty()) {
        error = requireAxisDialogMatchesChart(*window, kAxisPaneLogMag);
    }
    if (error.isEmpty()) {
        error = applyAxisPreviewEdit(
            *window, visibleAxisSettingsDialog(*window),
            typedYRangePreviewEdit(QStringLiteral("-12"), -12.0, QStringLiteral("4"), 4.0));
    }
    if (error.isEmpty()) {
        error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window),
                                        AxisSettingsClosePath::CancelButton);
    }
    if (error.isEmpty()) {
        error = requireExactLogMagY(*window, false, -30.0, 0.0, QStringLiteral("after Cancel"));
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::layoutOneByTwoThenTypeYCancelKeepsRebuiltRange()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisAndManualY(*window);
    }
    if (error.isEmpty()) {
        error = triggerViewAction(*window, QStringLiteral("Layout 1×1"));
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = triggerViewAction(*window, QStringLiteral("Layout 1×2"));
    }
    if (error.isEmpty()) {
        error = requireAxisDialogMatchesChart(*window, kAxisPaneLogMag);
    }
    double rebuilt_min = 0.0;
    double rebuilt_max = 0.0;
    if (error.isEmpty()) {
        error = captureRebuiltLogMagY(*window, &rebuilt_min, &rebuilt_max);
    }
    if (error.isEmpty()) {
        error = retypeLogMagYAfterLayout(*window);
    }
    if (error.isEmpty()) {
        error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window),
                                        AxisSettingsClosePath::CancelButton);
    }
    if (error.isEmpty()) {
        error = requireExactLogMagY(*window, true, rebuilt_min, rebuilt_max, QStringLiteral("after Cancel"));
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::poppedOutPaneSmithChangeShowsRemainingChartLimits()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    AxisSettingsDialog *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty()) {
        error = selectAxisChartPane(dialog, kAxisPaneTdr);
    }
    if (error.isEmpty() && window) {
        window->popOutChartPane(kAxisPaneTdr);
        QApplication::processEvents();
        if (!window->isChartPanePoppedOut(kAxisPaneTdr)) {
            error = QStringLiteral("pane 3 did not pop out");
        }
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::prepareCartesianPane(*window, kAxisPaneTdr);
    }
    if (error.isEmpty()) {
        error = changeTdrPlotTypeToSmith(*window);
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    ChartWidget *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty() && (dialog == nullptr || chart == nullptr || !chart->hasCartesianAxes())) {
        error = QStringLiteral("popped-out pane 3 Smith change did not leave a Cartesian pane 1");
    }
    if (error.isEmpty() && dialog->currentPaneIndex() != kAxisPaneLogMag) {
        error = QStringLiteral("selected chart did not change to pane %1 after popped-out pane 3 became Smith")
                    .arg(kAxisPaneLogMag);
    }
    if (error.isEmpty()) {
        error = requireAxisDialogMatchesChart(*window, kAxisPaneLogMag);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::overlayChangeKeepsSelectedPaneAndRightYFields()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisAndPhaseOverlay(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    AxisSettingsDialog *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty()) {
        error = selectAxisChartPane(dialog, kAxisPaneTdr);
    }
    auto *right_min = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMin"))
                                        : nullptr;
    auto *right_max = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMax"))
                                        : nullptr;
    QString right_min_before;
    QString right_max_before;
    if (error.isEmpty() && (dialog == nullptr || dialog->currentPaneIndex() != kAxisPaneTdr)) {
        error = QStringLiteral("Axis Settings did not select pane %1 before the overlay change")
                    .arg(kAxisPaneTdr);
    }
    if (error.isEmpty() && (right_min == nullptr || right_max == nullptr)) {
        error = QStringLiteral("Right Y editors missing before the overlay change");
    }
    if (error.isEmpty()) {
        right_min_before = right_min->text();
        right_max_before = right_max->text();
        error = setLogMagOverlay(*window, OverlaySignal::S21Phase, OverlayAxis::RightY);
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    right_min = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMin")) : nullptr;
    right_max = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMax")) : nullptr;
    if (error.isEmpty() && (dialog == nullptr || dialog->currentPaneIndex() != kAxisPaneTdr)) {
        error = QStringLiteral("overlay change on pane 1 moved Axis Settings off pane %1").arg(kAxisPaneTdr);
    }
    if (error.isEmpty()) {
        error = requireAxisDialogMatchesChart(*window, kAxisPaneTdr);
    }
    if (error.isEmpty()
        && (right_min == nullptr || right_max == nullptr || right_min->text() != right_min_before
            || right_max->text() != right_max_before)) {
        error = QStringLiteral("overlay change on pane 1 overwrote pane 3 Right Y fields %1..%2, expected %3..%4")
                    .arg(right_min != nullptr ? right_min->text() : QStringLiteral("<missing>"),
                         right_max != nullptr ? right_max->text() : QStringLiteral("<missing>"),
                         right_min_before, right_max_before);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

QString typeUnappliedDash(QLineEdit *edit, const QString &name, bool leave_focus)
{
    if (edit == nullptr) {
        return QStringLiteral("missing line edit %1").arg(name);
    }
    if (QWidget *owner = edit->window()) {
        nanovna::scenario::reactivateDialog(owner);
    }
    if (!edit->isEnabled() || !edit->isVisible()) {
        return QStringLiteral("line edit %1 is hidden or disabled").arg(name);
    }
    nanovna::scenario::TypingRequest request;
    request.field.widget = edit;
    request.field.name = name;
    request.text = QStringLiteral("-");
    request.expected_visible = {QStringLiteral("-")};
    request.require_committed_unchanged = false;
    QString typed_error = nanovna::scenario::typeOneKeyAtATime(request);
    if (!typed_error.isEmpty()) {
        return typed_error;
    }
    if (edit->text() != QStringLiteral("-")) {
        return QStringLiteral("line edit %1 shows %2 after typing '-'").arg(name, edit->text());
    }
    if (leave_focus) {
        typed_error = nanovna::scenario::commitTypedField(edit, nanovna::scenario::TypingCommit::Tab, nullptr,
                                                          name);
        if (!typed_error.isEmpty()) {
            return typed_error;
        }
        if (edit->hasFocus()) {
            return QStringLiteral("line edit %1 still had focus after Tab").arg(name);
        }
        if (edit->text() != QStringLiteral("-")) {
            return QStringLiteral("line edit %1 changed to %2 after Tab").arg(name, edit->text());
        }
    } else if (!edit->hasFocus()) {
        return QStringLiteral("line edit %1 lost focus while keeping unapplied '-'").arg(name);
    }
    return {};
}

QString runSamePaneUnappliedDash(bool seed_overlay, int tab, const QString &tab_name, const QString &auto_name,
                                 const QString &edit_name, bool leave_focus)
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seed_overlay ? seedAxisAndPhaseOverlay(*window) : seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    AxisSettingsDialog *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty() && (dialog == nullptr || dialog->currentPaneIndex() != kAxisPaneLogMag)) {
        error = QStringLiteral("Axis Settings did not start on pane %1").arg(kAxisPaneLogMag);
    }
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, tab, tab_name);
    }
    auto *auto_box = dialog != nullptr ? dialog->findChild<QCheckBox *>(auto_name) : nullptr;
    if (error.isEmpty() && auto_box == nullptr) {
        error = QStringLiteral("checkbox %1 missing").arg(auto_name);
    }
    if (error.isEmpty() && auto_box->isChecked()) {
        error = nanovna::scenario::setCheckBox(auto_box, false, auto_name);
    }
    auto *edit = dialog != nullptr ? dialog->findChild<QLineEdit *>(edit_name) : nullptr;
    if (error.isEmpty()) {
        error = typeUnappliedDash(edit, edit_name, leave_focus);
    }
    if (error.isEmpty()) {
        error = injectShiftedLiveSweep(*window);
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    edit = dialog != nullptr ? dialog->findChild<QLineEdit *>(edit_name) : nullptr;
    if (error.isEmpty() && (dialog == nullptr || dialog->currentPaneIndex() != kAxisPaneLogMag)) {
        error = QStringLiteral("same-pane refresh changed the selected chart");
    }
    if (error.isEmpty() && (edit == nullptr || edit->text() != QStringLiteral("-"))) {
        error = QStringLiteral("same-pane refresh overwrote typed %1 %2")
                    .arg(edit_name, edit != nullptr ? edit->text() : QStringLiteral("<missing>"));
    }
    closeAndDestroy(window);
    return error;
}

QString requireAxisFieldText(AxisSettingsDialog *dialog, const QString &object_name, const QString &expected)
{
    auto *edit = dialog != nullptr ? dialog->findChild<QLineEdit *>(object_name) : nullptr;
    if (edit == nullptr) {
        return QStringLiteral("missing line edit %1").arg(object_name);
    }
    if (edit->text() != expected) {
        return QStringLiteral("%1: expected %2 got %3").arg(object_name, expected, edit->text());
    }
    return {};
}

QString seedAxisAndAutoPhaseOverlay(MainWindow &window)
{
    QString error = seedAxisScenarioState(window);
    if (!error.isEmpty()) {
        return error;
    }
    return setLogMagOverlay(window, OverlaySignal::S11Phase, OverlayAxis::RightY);
}

void TestDialogAxisSettings::samePaneSweepUpdatesAutoRangeGreyedFields()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisAndAutoPhaseOverlay(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    AxisSettingsDialog *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    ChartWidget *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty() && (dialog == nullptr || dialog->currentPaneIndex() != kAxisPaneLogMag)) {
        error = QStringLiteral("Axis Settings did not start on pane %1").arg(kAxisPaneLogMag);
    }
    if (error.isEmpty() && chart == nullptr) {
        error = QStringLiteral("logmag pane missing");
    }
    if (error.isEmpty()
        && (!chart->viewport().autoRangeX() || !chart->viewport().autoRangeY()
            || !chart->viewport().autoRangeRightY())) {
        error = QStringLiteral("seeded logmag axes were not all on Auto Range");
    }
    if (error.isEmpty()) {
        error = requireAxisFieldText(dialog, QStringLiteral("axisXMin"), QStringLiteral("-450000"));
    }
    if (error.isEmpty()) {
        error = requireAxisFieldText(dialog, QStringLiteral("axisXMax"), QStringLiteral("31450000"));
    }
    if (error.isEmpty()) {
        error = requireAxisFieldText(dialog, QStringLiteral("axisYMin"), QStringLiteral("-13.4389662049"));
    }
    if (error.isEmpty()) {
        error = requireAxisFieldText(dialog, QStringLiteral("axisYMax"), QStringLiteral("-4.00830874411"));
    }
    if (error.isEmpty()) {
        error = requireAxisFieldText(dialog, QStringLiteral("axisRightYMin"), QStringLiteral("-31.4715562948"));
    }
    if (error.isEmpty()) {
        error = requireAxisFieldText(dialog, QStringLiteral("axisRightYMax"), QStringLiteral("76.4715562948"));
    }
    if (error.isEmpty()) {
        error = injectShiftedLiveSweep(*window);
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty() && (dialog == nullptr || dialog->currentPaneIndex() != kAxisPaneLogMag)) {
        error = QStringLiteral("same-pane sweep changed the selected chart");
    }
    if (error.isEmpty() && dialog->rangeEdited(kAxisPaneLogMag)) {
        error = QStringLiteral("same-pane Auto Range sweep marked the pane as edited");
    }
    if (error.isEmpty()) {
        error = requireAxisFieldText(dialog, QStringLiteral("axisXMin"), QStringLiteral("-150000"));
    }
    if (error.isEmpty()) {
        error = requireAxisFieldText(dialog, QStringLiteral("axisXMax"), QStringLiteral("47150000"));
    }
    if (error.isEmpty()) {
        error = requireAxisFieldText(dialog, QStringLiteral("axisYMin"), QStringLiteral("-26.0482500368"));
    }
    if (error.isEmpty()) {
        error = requireAxisFieldText(dialog, QStringLiteral("axisYMax"), QStringLiteral("-11.259189689"));
    }
    if (error.isEmpty()) {
        error = requireAxisFieldText(dialog, QStringLiteral("axisRightYMin"), QStringLiteral("-22.1721928878"));
    }
    if (error.isEmpty()) {
        error = requireAxisFieldText(dialog, QStringLiteral("axisRightYMax"), QStringLiteral("60.0471765389"));
    }
    if (error.isEmpty() && chart != nullptr
        && (chart->viewport().xMin() != -150000.0 || chart->viewport().xMax() != 47150000.0)) {
        error = QStringLiteral("shifted sweep X limits were %1..%2")
                    .arg(QString::number(chart->viewport().xMin(), 'g', 17),
                         QString::number(chart->viewport().xMax(), 'g', 17));
    }
    if (error.isEmpty()) {
        error = closeAxisSettingsDialog(dialog, AxisSettingsClosePath::CancelButton);
    }
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty() && chart != nullptr
        && (chart->viewport().xMin() != -150000.0 || chart->viewport().xMax() != 47150000.0
            || !chart->viewport().autoRangeX() || !chart->viewport().autoRangeY()
            || !chart->viewport().autoRangeRightY())) {
        error = QStringLiteral("Cancel after an Auto Range sweep did not keep the live auto limits");
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

QString requireAxisStep(AxisSettingsDialog *dialog, ChartWidget *chart, const QString &step,
                        const QString &min_name, const QString &max_name, const QString &expected_min,
                        const QString &expected_max, bool x_axis, bool right_y)
{
    QString error = requireAxisFieldText(dialog, min_name, expected_min);
    error = error.isEmpty() ? requireAxisFieldText(dialog, max_name, expected_max) : error;
    if (error.isEmpty() && chart == nullptr) {
        error = QStringLiteral("logmag pane missing");
    }
    if (error.isEmpty()) {
        const double live_min = right_y ? chart->viewport().rightYMin()
                                        : (x_axis ? chart->viewport().xMin() : chart->viewport().yMin());
        const double live_max = right_y ? chart->viewport().rightYMax()
                                        : (x_axis ? chart->viewport().xMax() : chart->viewport().yMax());
        const QString live_min_text = QString::number(live_min, 'g', 12);
        const QString live_max_text = QString::number(live_max, 'g', 12);
        if (live_min_text != expected_min || live_max_text != expected_max) {
            error = QStringLiteral("chart limits were %1..%2").arg(live_min_text, live_max_text);
        }
        if (error.isEmpty() && x_axis) {
            bool min_ok = false;
            bool max_ok = false;
            const double expected_min_value = expected_min.toDouble(&min_ok);
            const double expected_max_value = expected_max.toDouble(&max_ok);
            if (!min_ok || !max_ok || live_min != expected_min_value || live_max != expected_max_value) {
                error = QStringLiteral("chart X limits were %1..%2")
                            .arg(QString::number(live_min, 'g', 17), QString::number(live_max, 'g', 17));
            }
        }
    }
    if (!error.isEmpty()) {
        return step + QStringLiteral(": ") + error;
    }
    return {};
}

void TestDialogAxisSettings::editedAutoRangeFollowsLiveLimitsAfterSweepAndStyle()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisAndAutoPhaseOverlay(*window);
    }
    if (error.isEmpty()) {
        error = seedManualXRange(*window, kAxisPaneLogMag, 5.0e6, 25.0e6);
    }
    if (error.isEmpty()) {
        error = seedManualYRange(*window, kAxisPaneLogMag, -8.0, -2.0);
    }
    if (error.isEmpty()) {
        error = seedManualRightYRange(*window, kAxisPaneLogMag, -40.0, 40.0);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    AxisSettingsDialog *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    ChartWidget *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("manual X"), QStringLiteral("axisXMin"),
                                QStringLiteral("axisXMax"), QStringLiteral("5000000"), QStringLiteral("25000000"),
                                true, false);
    }
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 0, QStringLiteral("X-Axis"));
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX")),
                                               true, QStringLiteral("axisAutoRangeX"));
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("tick Auto Range X"), QStringLiteral("axisXMin"),
                                QStringLiteral("axisXMax"), QStringLiteral("-450000"), QStringLiteral("31450000"),
                                true, false);
    }
    if (error.isEmpty()) {
        error = injectShiftedLiveSweep(*window);
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("sweep with Auto Range X"), QStringLiteral("axisXMin"),
                                QStringLiteral("axisXMax"), QStringLiteral("-150000"), QStringLiteral("47150000"),
                                true, false);
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisShowVerticalGrid")),
                                               false, QStringLiteral("axisShowVerticalGrid"));
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("gridline toggle"), QStringLiteral("axisXMin"),
                                QStringLiteral("axisXMax"), QStringLiteral("-150000"), QStringLiteral("47150000"),
                                true, false);
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX")),
                                               false, QStringLiteral("axisAutoRangeX"));
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("untick Auto Range X"), QStringLiteral("axisXMin"),
                                QStringLiteral("axisXMax"), QStringLiteral("-150000"), QStringLiteral("47150000"),
                                true, false);
    }
    if (error.isEmpty()) {
        error = clickAxisDialogButton(dialog, QStringLiteral("axisSettingsReset"));
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("Reset to Defaults"), QStringLiteral("axisXMin"),
                                QStringLiteral("axisXMax"), QStringLiteral("-150000"), QStringLiteral("47150000"),
                                true, false);
    }
    if (error.isEmpty()) {
        error = closeAxisSettingsDialog(dialog, AxisSettingsClosePath::CancelButton);
    }
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty() && chart != nullptr
        && (chart->viewport().autoRangeX() || chart->viewport().xMin() != 5.0e6
            || chart->viewport().xMax() != 25.0e6)) {
        error = QStringLiteral("Cancel did not restore the pre-dialog manual X range 5000000..25000000");
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::editedAutoRangeYAndRightYFollowLiveLimits()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisAndAutoPhaseOverlay(*window);
    }
    if (error.isEmpty()) {
        error = seedManualYRange(*window, kAxisPaneLogMag, -8.0, -2.0);
    }
    if (error.isEmpty()) {
        error = seedManualRightYRange(*window, kAxisPaneLogMag, -40.0, 40.0);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    AxisSettingsDialog *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    ChartWidget *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY")),
                                               true, QStringLiteral("axisAutoRangeY"));
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("tick Auto Range Y"), QStringLiteral("axisYMin"),
                                QStringLiteral("axisYMax"), QStringLiteral("-13.4389662049"),
                                QStringLiteral("-4.00830874411"), false, false);
    }
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 2, QStringLiteral("Right Y-Axis"));
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(
            dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY")), true,
            QStringLiteral("axisAutoRangeRightY"));
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("tick Auto Range Right Y"),
                                QStringLiteral("axisRightYMin"), QStringLiteral("axisRightYMax"),
                                QStringLiteral("-31.4715562948"), QStringLiteral("76.4715562948"),
                                false, true);
    }
    if (error.isEmpty()) {
        error = injectShiftedLiveSweep(*window);
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    }
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("sweep with Auto Range Y"), QStringLiteral("axisYMin"),
                                QStringLiteral("axisYMax"), QStringLiteral("-26.0482500368"),
                                QStringLiteral("-11.259189689"), false, false);
    }
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 2, QStringLiteral("Right Y-Axis"));
    }
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("sweep with Auto Range Right Y"),
                                QStringLiteral("axisRightYMin"), QStringLiteral("axisRightYMax"),
                                QStringLiteral("-22.1721928878"), QStringLiteral("60.0471765389"),
                                false, true);
    }
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(
            dialog->findChild<QCheckBox *>(QStringLiteral("axisShowHorizontalGrid")), true,
            QStringLiteral("axisShowHorizontalGrid"));
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("gridline toggle Right Y"),
                                QStringLiteral("axisRightYMin"), QStringLiteral("axisRightYMax"),
                                QStringLiteral("-22.1721928878"), QStringLiteral("60.0471765389"),
                                false, true);
    }
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    }
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("gridline toggle Y"), QStringLiteral("axisYMin"),
                                QStringLiteral("axisYMax"), QStringLiteral("-26.0482500368"),
                                QStringLiteral("-11.259189689"), false, false);
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY")),
                                               false, QStringLiteral("axisAutoRangeY"));
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("untick Auto Range Y"), QStringLiteral("axisYMin"),
                                QStringLiteral("axisYMax"), QStringLiteral("-26.0482500368"),
                                QStringLiteral("-11.259189689"), false, false);
    }
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 2, QStringLiteral("Right Y-Axis"));
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(
            dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY")), false,
            QStringLiteral("axisAutoRangeRightY"));
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("untick Auto Range Right Y"),
                                QStringLiteral("axisRightYMin"), QStringLiteral("axisRightYMax"),
                                QStringLiteral("-22.1721928878"), QStringLiteral("60.0471765389"),
                                false, true);
    }
    if (error.isEmpty()) {
        error = closeAxisSettingsDialog(dialog, AxisSettingsClosePath::CancelButton);
    }
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty() && chart != nullptr
        && (chart->viewport().autoRangeY() || chart->viewport().yMin() != -8.0 || chart->viewport().yMax() != -2.0
            || chart->viewport().autoRangeRightY() || chart->viewport().rightYMin() != -40.0
            || chart->viewport().rightYMax() != 40.0)) {
        error = QStringLiteral("Cancel did not restore the pre-dialog manual Y and Right Y ranges");
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::neverEditedAxisRetickFollowsLiveLimits()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisAndAutoPhaseOverlay(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    AxisSettingsDialog *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    ChartWidget *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("never-edited Auto Range X"),
                                QStringLiteral("axisXMin"), QStringLiteral("axisXMax"), QStringLiteral("-450000"),
                                QStringLiteral("31450000"), true, false);
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX")),
                                               false, QStringLiteral("axisAutoRangeX"));
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("untick never-edited X"), QStringLiteral("axisXMin"),
                                QStringLiteral("axisXMax"), QStringLiteral("-450000"), QStringLiteral("31450000"),
                                true, false);
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX")),
                                               true, QStringLiteral("axisAutoRangeX"));
    }
    if (error.isEmpty()) {
        error = injectShiftedLiveSweep(*window);
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("retick then sweep"), QStringLiteral("axisXMin"),
                                QStringLiteral("axisXMax"), QStringLiteral("-150000"), QStringLiteral("47150000"),
                                true, false);
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisShowVerticalGrid")),
                                               false, QStringLiteral("axisShowVerticalGrid"));
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = requireAxisStep(dialog, chart, QStringLiteral("retick gridline toggle"), QStringLiteral("axisXMin"),
                                QStringLiteral("axisXMax"), QStringLiteral("-150000"), QStringLiteral("47150000"),
                                true, false);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::samePaneSweepKeepsTypedUnappliedManualRange()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    AxisSettingsDialog *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty() && (dialog == nullptr || dialog->currentPaneIndex() != kAxisPaneLogMag)) {
        error = QStringLiteral("Axis Settings did not start on pane %1").arg(kAxisPaneLogMag);
    }
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    }
    auto *auto_y = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY")) : nullptr;
    if (error.isEmpty() && auto_y == nullptr) {
        error = QStringLiteral("checkbox axisAutoRangeY missing");
    }
    if (error.isEmpty() && auto_y->isChecked()) {
        error = nanovna::scenario::setCheckBox(auto_y, false, QStringLiteral("axisAutoRangeY"));
    }
    auto *ymin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin")) : nullptr;
    if (error.isEmpty()) {
        error = typeAxisLineEdit(ymin, QStringLiteral("7.25"), QStringLiteral("axisYMin"));
    }
    if (error.isEmpty()) {
        error = injectShiftedLiveSweep(*window);
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty()) {
        error = requireAxisFieldText(dialog, QStringLiteral("axisYMin"), QStringLiteral("7.25"));
    }
    if (error.isEmpty() && dialog != nullptr && !dialog->axisEdited(kAxisPaneLogMag, false)) {
        error = QStringLiteral("typed Auto Range OFF Y axis was not marked edited");
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::samePaneRefreshKeepsTypedUnappliedRange()
{
    QString error = runSamePaneUnappliedDash(false, 0, QStringLiteral("X-Axis"),
                                             QStringLiteral("axisAutoRangeX"), QStringLiteral("axisXMin"),
                                             false);
    if (error.isEmpty()) {
        error = runSamePaneUnappliedDash(false, 0, QStringLiteral("X-Axis"), QStringLiteral("axisAutoRangeX"),
                                         QStringLiteral("axisXMin"), true);
    }
    if (error.isEmpty()) {
        error = runSamePaneUnappliedDash(false, 1, QStringLiteral("Y-Axis"), QStringLiteral("axisAutoRangeY"),
                                         QStringLiteral("axisYMin"), true);
    }
    if (error.isEmpty()) {
        error = runSamePaneUnappliedDash(true, 2, QStringLiteral("Right Y-Axis"),
                                         QStringLiteral("axisAutoRangeRightY"),
                                         QStringLiteral("axisRightYMin"), true);
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::selectedChartReloadDoesNotMarkDraggedXEdited()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = selectAxisChartPane(visibleAxisSettingsDialog(*window), kAxisPaneTdr);
    }
    if (error.isEmpty()) {
        error = dragLogMagXAxis(*window);
    }
    if (error.isEmpty()) {
        error = requireDraggedXNotTwelveDigitExact(*window);
    }
    ChartWidget *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    double dragged_min = 0.0;
    double dragged_max = 0.0;
    if (error.isEmpty() && chart == nullptr) {
        error = QStringLiteral("logmag pane missing after X drag");
    }
    if (error.isEmpty()) {
        dragged_min = chart->viewport().xMin();
        dragged_max = chart->viewport().xMax();
        error = changeTdrPlotTypeToSmith(*window);
    }
    AxisSettingsDialog *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty() && (dialog == nullptr || dialog->currentPaneIndex() != kAxisPaneLogMag)) {
        error = QStringLiteral("selected chart did not change to pane %1 after pane 3 became Smith")
                    .arg(kAxisPaneLogMag);
    }
    if (error.isEmpty()) {
        error = closeAxisSettingsDialog(dialog, AxisSettingsClosePath::CancelButton);
    }
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty() && chart == nullptr) {
        error = QStringLiteral("logmag pane missing after Cancel");
    }
    if (error.isEmpty()
        && (chart->viewport().autoRangeX() || chart->viewport().xMin() != dragged_min
            || chart->viewport().xMax() != dragged_max)) {
        error = QStringLiteral("Cancel after selected-chart reload did not keep dragged X bit-exact: "
                               "auto=%1 %2..%3 expected manual %4..%5")
                    .arg(chart->viewport().autoRangeX() ? QStringLiteral("true") : QStringLiteral("false"),
                         QString::number(chart->viewport().xMin(), 'g', 17),
                         QString::number(chart->viewport().xMax(), 'g', 17),
                         QString::number(dragged_min, 'g', 17), QString::number(dragged_max, 'g', 17));
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::layoutOneByTwoRestoresTabAndChartLimits()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = selectAxisTab(visibleAxisSettingsDialog(*window), 1, QStringLiteral("Y-Axis"));
    }
    if (error.isEmpty()) {
        error = triggerViewAction(*window, QStringLiteral("Layout 1×1"));
    }
    AxisSettingsDialog *dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty() && (dialog == nullptr || dialog->currentTab() != 3)) {
        error = QStringLiteral("empty Chart list did not move Axis Settings to Style / Ticks");
    }
    if (error.isEmpty()) {
        error = requireAxisRangeControlsEnabled(dialog, false, QStringLiteral("after Layout 1×1"));
    }
    if (error.isEmpty()) {
        error = triggerViewAction(*window, QStringLiteral("Layout 1×2"));
    }
    dialog = window ? visibleAxisSettingsDialog(*window) : nullptr;
    if (error.isEmpty() && (dialog == nullptr || dialog->currentTab() != 1)) {
        error = QStringLiteral("Y-Axis selection did not survive Layout 1×1 then 1×2");
    }
    if (error.isEmpty()) {
        error = requireAxisRangeControlsEnabled(dialog, true, QStringLiteral("after Layout 1×2"));
    }
    if (error.isEmpty()) {
        error = requireAxisDialogMatchesChart(*window, kAxisPaneLogMag);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::axisRangeErrorClearsWhenFieldsReload()
{
    const QString kilo_hint =
        QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo");
    const auto reject_five_k = [&](MainWindow &window) -> QString {
        QString error = openAxisSettingsFromView(window);
        auto *dialog = visibleAxisSettingsDialog(window);
        auto *auto_x = dialog != nullptr
                           ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                           : nullptr;
        auto *xmin =
            dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
        auto *range_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRangeError")) : nullptr;
        if (error.isEmpty() && (dialog == nullptr || auto_x == nullptr || xmin == nullptr
                                || range_error == nullptr)) {
            error = QStringLiteral("Axis Settings error widgets missing");
        }
        if (error.isEmpty() && auto_x->isChecked()) {
            error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
        }
        if (error.isEmpty()) {
            error = typeAxisLineEdit(xmin, QStringLiteral("5K"), QStringLiteral("axisXMin"));
        }
        if (error.isEmpty() && range_error->text() != kilo_hint) {
            error = QStringLiteral("axisRangeError shows '%1' after '5K', expected the K hint")
                        .arg(range_error->text());
        }
        return error;
    };
    const auto require_error_cleared = [](MainWindow &window, const QString &when) -> QString {
        auto *dialog = visibleAxisSettingsDialog(window);
        auto *range_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRangeError")) : nullptr;
        if (range_error == nullptr) {
            return QStringLiteral("axisRangeError missing %1").arg(when);
        }
        if (!range_error->text().isEmpty()) {
            return QStringLiteral("axisRangeError still shows '%1' %2")
                .arg(range_error->text(), when);
        }
        return {};
    };

    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = reject_five_k(*window);
    }
    if (error.isEmpty()) {
        error = selectAxisChartPane(visibleAxisSettingsDialog(*window), kAxisPaneTdr);
    }
    if (error.isEmpty()) {
        error = require_error_cleared(*window, QStringLiteral("after switching chart"));
    }
    closeAndDestroy(window);

    if (error.isEmpty()) {
        window = makeScenarioWindow();
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = reject_five_k(*window);
    }
    if (error.isEmpty()) {
        auto *dialog = visibleAxisSettingsDialog(*window);
        error = nanovna::scenario::setCheckBox(
            dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                              : nullptr,
            true, QStringLiteral("axisAutoRangeX"));
    }
    if (error.isEmpty()) {
        error = require_error_cleared(*window, QStringLiteral("after Auto Range on"));
    }
    closeAndDestroy(window);

    if (error.isEmpty()) {
        window = makeScenarioWindow();
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = reject_five_k(*window);
    }
    if (error.isEmpty()) {
        error = clickAxisDialogButton(visibleAxisSettingsDialog(*window),
                                      QStringLiteral("axisSettingsReset"));
    }
    if (error.isEmpty()) {
        error = require_error_cleared(*window, QStringLiteral("after Reset to Defaults"));
    }
    closeAndDestroy(window);

    if (error.isEmpty()) {
        window = makeScenarioWindow();
        error = seedAxisScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = reject_five_k(*window);
    }
    if (error.isEmpty()) {
        error = closeAxisSettingsDialog(visibleAxisSettingsDialog(*window),
                                        AxisSettingsClosePath::CancelButton);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    if (error.isEmpty()) {
        error = require_error_cleared(*window, QStringLiteral("after Cancel then reopen"));
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

QTEST_MAIN(TestDialogAxisSettings)
#include "test_dialog_axis_settings.moc"
