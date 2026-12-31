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
#include "ui/charts/LogMagChart.hpp"
#include "ui/charts/TDRChart.hpp"
#include "ui/dialogs/AxisSettingsDialog.hpp"
#include "ui/main_window.hpp"
#include "ui_snapshot.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QFile>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QtTest>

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
using nanovna::scenario::changeLogMagYUnitsToLinear;
using nanovna::scenario::changeTdrXUnitsToFeet;
using nanovna::scenario::clearProcessSettings;
using nanovna::scenario::clickAxisDialogButton;
using nanovna::scenario::closeAndDestroy;
using nanovna::scenario::closeAxisSettingsDialog;
using nanovna::scenario::defaultAxisPreviewEdit;
using nanovna::scenario::diffUiSnapshots;
using nanovna::scenario::diffUiSnapshotsPair;
using nanovna::scenario::dragLogMagXAxis;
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
using nanovna::scenario::seedManualYRange;
using nanovna::scenario::seededAxisScenarioStyle;
using nanovna::scenario::selectAxisChartPane;
using nanovna::scenario::selectAxisTab;
using nanovna::scenario::setLogMagOverlay;
using nanovna::scenario::snapshotWithoutDialogFields;
using nanovna::scenario::startReplaySingleSweep;
using nanovna::scenario::styleOnlyAxisPreviewEdit;
using nanovna::scenario::switchToLightTheme;
using nanovna::scenario::tickAxisAutoRangeY;
using nanovna::scenario::typeAxisLineEdit;
using nanovna::scenario::visibleAxisSettingsDialog;
using nanovna::scenario::wheelZoomLogMag;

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
    void s5aThemeChangeThenCancelKeepsTheme();
    void s5bPlotTypeChangeThenCancelKeepsPlotType();
    void s1CancelRestoresEditedRangesOnTwoPanes();
    void s5cYUnitsChangeThenCancelKeepsNewUnitRange();
    void s5cXUnitsChangeThenCancelKeepsNewUnitRange();
    void s5dOverlayChangeThenCancelKeepsNewRightY();
    void s6LiveSweepAfterAutoYThenCancelRestoresManualY();
    void s6ReplaySweepAfterAutoYThenCancelRestoresManualY();
    void s7WindowCloseDuringPreviewRestoresCommitted();
    void s7PopOutWindowCloseDuringPreviewRestoresCommitted();
    void s7CloseAfterAutoYAndSweepRestoresManualY();
    void s7CloseAfterOverlayChangeRestoresNewRightY();
    void s8OkCommitsEditedValues();
    void s9ApplyThenEditThenCancelKeepsAppliedState();
};

namespace {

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
                                  const AxisPreviewEdit &edit = styleOnlyAxisPreviewEdit())
{
    QString error;
    SnapshotPair control;
    {
        auto window = makeScenarioWindow(&error);
        if (!error.isEmpty()) {
            closeAndDestroy(window);
            return error;
        }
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
        auto window = makeScenarioWindow(&error);
        if (!error.isEmpty()) {
            closeAndDestroy(window);
            return error;
        }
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
        error = diffUiSnapshots(snapshotWithoutDialogFields(control.live),
                                snapshotWithoutDialogFields(actual.live),
                                QStringLiteral("close during preview live"));
        error = nanovna::scenario::appendError(
            error, diffUiSnapshots(nanovna::scenario::snapshotPersistedFields(control.restored),
                                   nanovna::scenario::snapshotPersistedFields(actual.restored),
                                   QStringLiteral("close during preview restored")));
    }
    return error;
}

}  // namespace

void TestDialogAxisSettings::initTestCase()
{
    isolateProcessSettings(QStringLiteral("test_dialog_axis_settings"));
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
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
    auto window = makeScenarioWindow(&error);
    if (!error.isEmpty()) {
        closeAndDestroy(window);
        QVERIFY2(false, qPrintable(error));
    }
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
    auto window = makeScenarioWindow(&error);
    if (!error.isEmpty()) {
        closeAndDestroy(window);
        QVERIFY2(false, qPrintable(error));
    }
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
        logmag.x_min = QStringLiteral("2e6");
        logmag.x_max = QStringLiteral("1.2e7");
        logmag.uncheck_auto_y = 1;
        logmag.y_min = QStringLiteral("-45.5");
        logmag.y_max = QStringLiteral("12.5");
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
        AxisSettingsClosePath::WindowClose, [](MainWindow &window) {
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
            tdr.x_min = QStringLiteral("1 m");
            tdr.x_max = QStringLiteral("8 m");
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
    edit.x_min = QStringLiteral("1 m");
    edit.x_max = QStringLiteral("8 m");
    const QString error =
        runAxisCancel([](MainWindow &window) { return seedAxisScenarioState(window); },
                      [](MainWindow &window) { return changeTdrXUnitsToFeet(window); },
                      [](MainWindow &window) { return openAxisSettingsFromView(window); }, edit,
                      AxisSettingsClosePath::CancelButton,
                      [](MainWindow &window) { return requireAxisDialogMatchesChart(window, kAxisPaneTdr); });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s5dOverlayChangeThenCancelKeepsNewRightY()
{
    AxisPreviewEdit edit = defaultAxisPreviewEdit();
    edit.right_y_min = QStringLiteral("-10");
    edit.right_y_max = QStringLiteral("10");
    const QString error = runAxisCancel(
        [](MainWindow &window) { return seedAxisAndPhaseOverlay(window); },
        [](MainWindow &window) {
            return setLogMagOverlay(window, OverlaySignal::S11Swr, OverlayAxis::RightY);
        },
        [](MainWindow &window) { return openAxisSettingsFromView(window); }, edit,
        AxisSettingsClosePath::CancelButton);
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
        auto window = makeScenarioWindow(&error);
        if (!error.isEmpty()) {
            closeAndDestroy(window);
            QVERIFY2(false, qPrintable(error));
        }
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
        auto window = makeScenarioWindow(&error);
        if (!error.isEmpty()) {
            closeAndDestroy(window);
            QVERIFY2(false, qPrintable(error));
        }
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
        [](MainWindow &window) { return tickAxisAutoRangeY(window); });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAxisSettings::s7CloseAfterOverlayChangeRestoresNewRightY()
{
    AxisPreviewEdit edit = defaultAxisPreviewEdit();
    edit.right_y_min = QStringLiteral("-10");
    edit.right_y_max = QStringLiteral("10");
    const QString error = compareCloseDuringPreview(
        [](MainWindow &window) { return seedAxisAndPhaseOverlay(window); },
        [](MainWindow &window) {
            return setLogMagOverlay(window, OverlaySignal::S11Swr, OverlayAxis::RightY);
        },
        {}, edit);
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
        auto expected_window = makeScenarioWindow(&error);
        if (!error.isEmpty()) {
            closeAndDestroy(expected_window);
            QVERIFY2(false, qPrintable(error));
        }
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
        auto window = makeScenarioWindow(&error);
        if (!error.isEmpty()) {
            closeAndDestroy(window);
            QVERIFY2(false, qPrintable(error));
        }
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
        auto window = makeScenarioWindow(&error);
        if (!error.isEmpty()) {
            closeAndDestroy(window);
            QVERIFY2(false, qPrintable(error));
        }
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

    auto window = makeScenarioWindow(&error);
    if (!error.isEmpty()) {
        closeAndDestroy(window);
        QVERIFY2(false, qPrintable(error));
    }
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

QTEST_MAIN(TestDialogAxisSettings)
#include "test_dialog_axis_settings.moc"
