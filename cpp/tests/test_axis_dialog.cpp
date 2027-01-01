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
#include "scenario_settings.hpp"
#include "typing_scenario.hpp"
#include "session/SessionSettings.hpp"
#include "session/VnaController.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/FrequencyChart.hpp"
#include "ui/charts/GroupDelayChart.hpp"
#include "ui/charts/LogMagChart.hpp"
#include "ui/charts/PhaseChart.hpp"
#include "ui/charts/RealImagChart.hpp"
#include "ui/charts/SWRChart.hpp"
#include "ui/charts/TDRChart.hpp"
#include "ui/dialogs/AxisSettingsDialog.hpp"
#include "ui/main_window.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QMouseEvent>
#include <QTabWidget>
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

class TestAxisDialog : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void contextMenuAndViewHaveAxisSettings();
    void doubleClickXAxisSelectsXTab();
    void doubleClickYAxisSelectsYTab();
    void livePreviewDoesNotFightDecimalTyping();
    void resetThenCancelReverts();
    void reopenWhileOpenKeepsCancelSnapshot();
    void applyAndOkPersistStyle();
    void closeMainWindowRevertsUnconfirmedPreview();
    void poppedOutChartOpensAxisDialog();
    void jmpDragSwitchesAxisToManual();
    void cancelAfterAxisPanKeepsManualRange();
    void clickAndDoubleClickKeepAutoRange();
    void swrAndPhaseManualXSurviveRefresh();
    void lowerXStretchNearZeroKeepsMax();
    void siUnitParsing();
    void liveDragAndPlotTypeSwitchRefreshDialog();
    void resetThenUncheckAutoUsesFittedBounds();
    void styleToggleDoesNotOverwriteAxisDrag();
    void viewMenuWhileOpenDoesNotJumpChart();
    void panTowardZeroHzPreservesSpan();
    void editedPaneFollowsExternalDragApplyAndReset();
    void plotTypeAndUnitChangeRetakeSnapshots();
    void liveSweepDoesNotClobberTypedAxisInput();
    void cancelAfterAutoYAndLiveSweepRestoresManualY();
    void jmpChartDragPullsDataOnXY();
    void typedNegativeFrequencyLimitsApply();
    void autoScalePadsFrequencyAndTdrX();
    void autoScaleYPaddingAndSpecialCharts();
    void resetZoomAndAutoRangeRestorePaddedBounds();
};

namespace {

QAction *actionNamed(QMenu *menu, const QString &title)
{
    if (menu == nullptr) {
        return nullptr;
    }
    for (QAction *action : menu->actions()) {
        if (action->text() == title) {
            return action;
        }
    }
    return nullptr;
}

QAction *findAction(QWidget *root, const QString &text)
{
    for (QAction *action : root->findChildren<QAction *>()) {
        if (action->text() == text) {
            return action;
        }
    }
    return nullptr;
}

nanovna::ChartWidget *firstCartesian(nanovna::MainWindow &window)
{
    for (int i = 0; i < 4; ++i) {
        nanovna::ChartWidget *chart = window.chartPane(i);
        if (chart != nullptr && chart->hasCartesianAxes()) {
            return chart;
        }
    }
    return nullptr;
}

int firstCartesianIndex(nanovna::MainWindow &window)
{
    for (int i = 0; i < 4; ++i) {
        nanovna::ChartWidget *chart = window.chartPane(i);
        if (chart != nullptr && chart->hasCartesianAxes()) {
            return i;
        }
    }
    return -1;
}

void prepareChart(nanovna::ChartWidget *chart)
{
    chart->resize(480, 320);
    chart->show();
    QApplication::processEvents();
    chart->update();
    QApplication::processEvents();
}

void dragWithLeftButton(QWidget *widget, const QPoint &from, const QPoint &to)
{
    QTest::mousePress(widget, Qt::LeftButton, Qt::NoModifier, from);
    QMouseEvent move(QEvent::MouseMove, QPointF(to), widget->mapToGlobal(to), Qt::NoButton, Qt::LeftButton,
                     Qt::NoModifier);
    QApplication::sendEvent(widget, &move);
    QTest::mouseRelease(widget, Qt::LeftButton, Qt::NoModifier, to);
}

QString typeAxisValue(QLineEdit *edit, const QString &text)
{
    return nanovna::scenario::typeLineEditKeys(
        edit, text, edit != nullptr ? edit->objectName() : QStringLiteral("axis"),
        nanovna::scenario::TypingCommit::None);
}

}  // namespace

void TestAxisDialog::initTestCase()
{
    nanovna::scenario::isolateProcessSettings(QStringLiteral("test_axis_dialog"));
}

void TestAxisDialog::contextMenuAndViewHaveAxisSettings()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    QMenu menu;
    chart->fillContextMenu(&menu);
    QVERIFY(actionNamed(&menu, QStringLiteral("Axis Settings…")) != nullptr);
    QVERIFY(findAction(&window, QStringLiteral("Axis Settings…")) != nullptr);

    nanovna::ChartWidget *smith = window.chartPane(0);
    QVERIFY(smith != nullptr);
    QVERIFY(!smith->hasCartesianAxes());
    QMenu smith_menu;
    smith->fillContextMenu(&smith_menu);
    QVERIFY(actionNamed(&smith_menu, QStringLiteral("Axis Settings…")) == nullptr);
}

void TestAxisDialog::doubleClickXAxisSelectsXTab()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    const nanovna::PlotRect plot = chart->plotRect();
    QVERIFY(plot.width > 30.0);
    const QPoint pos(static_cast<int>(plot.x + plot.width * 0.5),
                     static_cast<int>(plot.y + plot.height + 8.0));
    QTest::mouseDClick(chart, Qt::LeftButton, Qt::NoModifier, pos);
    QApplication::processEvents();

    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    QVERIFY(dialog->isVisible());
    QCOMPARE(dialog->currentTab(), 0);
    QVERIFY(chart->viewport().autoRangeX());
}

void TestAxisDialog::doubleClickYAxisSelectsYTab()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    const nanovna::PlotRect plot = chart->plotRect();
    const QPoint pos(static_cast<int>(plot.x - 8.0), static_cast<int>(plot.y + plot.height * 0.5));
    QTest::mouseDClick(chart, Qt::LeftButton, Qt::NoModifier, pos);
    QApplication::processEvents();

    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    QCOMPARE(dialog->currentTab(), 1);
    QVERIFY(chart->viewport().autoRangeY());
}

void TestAxisDialog::livePreviewDoesNotFightDecimalTyping()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    QCOMPARE(dialog->currentPaneIndex(), firstCartesianIndex(window));
    const QString y_tab = nanovna::scenario::selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    QVERIFY2(y_tab.isEmpty(), qPrintable(y_tab));
    auto *auto_y = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"));
    auto *ymin = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin"));
    auto *ymax = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMax"));
    QVERIFY(auto_y != nullptr);
    QVERIFY(ymin != nullptr);
    QVERIFY(ymax != nullptr);
    auto_y->setChecked(false);
    QApplication::processEvents();
    const QString typed_ymin = typeAxisValue(ymin, QStringLiteral("-45.5"));
    QVERIFY2(typed_ymin.isEmpty(), qPrintable(typed_ymin));
    const QString typed_ymax = typeAxisValue(ymax, QStringLiteral("12.5"));
    QVERIFY2(typed_ymax.isEmpty(), qPrintable(typed_ymax));
    QApplication::processEvents();
    QCOMPARE(ymin->text(), QStringLiteral("-45.5"));
    QCOMPARE(ymax->text(), QStringLiteral("12.5"));

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    QCOMPARE(chart->viewport().yMin(), -45.5);
    QCOMPARE(chart->viewport().yMax(), 12.5);
}

void TestAxisDialog::resetThenCancelReverts()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    const nanovna::AxisStyleSettings defaults = window.currentAxisStyle();
    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    auto *minor = dialog->findChild<QCheckBox *>(QStringLiteral("axisShowMinorTicksX"));
    auto *reset = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsReset"));
    auto *apply = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsApply"));
    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsCancel"));
    QVERIFY(minor != nullptr);
    QVERIFY(reset != nullptr);
    QVERIFY(apply != nullptr);
    QVERIFY(cancel != nullptr);

    minor->setChecked(false);
    apply->click();
    QApplication::processEvents();
    QVERIFY(!window.currentAxisStyle().showMinorTicksX);

    dialog = window.axisSettingsDialog();
    reset = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsReset"));
    cancel = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsCancel"));
    QVERIFY(reset != nullptr);
    QVERIFY(cancel != nullptr);
    reset->click();
    QApplication::processEvents();
    QCOMPARE(window.currentAxisStyle(), defaults);
    cancel->click();
    QApplication::processEvents();
    QVERIFY(!window.currentAxisStyle().showMinorTicksX);
}

void TestAxisDialog::reopenWhileOpenKeepsCancelSnapshot()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    auto *grid = dialog->findChild<QCheckBox *>(QStringLiteral("axisShowVerticalGrid"));
    auto *apply = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsApply"));
    QVERIFY(grid != nullptr);
    QVERIFY(apply != nullptr);
    grid->setChecked(false);
    apply->click();
    QApplication::processEvents();
    QVERIFY(!window.currentAxisStyle().showVerticalGrid);

    grid->setChecked(true);
    QApplication::processEvents();
    QVERIFY(window.currentAxisStyle().showVerticalGrid);
    window.showAxisSettingsDialog();
    QApplication::processEvents();
    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QVERIFY(!window.currentAxisStyle().showVerticalGrid);
}

void TestAxisDialog::applyAndOkPersistStyle()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    auto *font = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("axisFontSizePt"));
    auto *ticks = dialog->findChild<QSpinBox *>(QStringLiteral("axisMinorTicksPerMajor"));
    auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsOk"));
    QVERIFY(font != nullptr);
    QVERIFY(ticks != nullptr);
    QVERIFY(ok != nullptr);
    font->setValue(12.5);
    ticks->setValue(2);
    ok->click();
    QApplication::processEvents();
    QCOMPARE(window.currentAxisStyle().axisFontSizePt, 12.5);
    QCOMPARE(window.currentAxisStyle().minorTicksPerMajor, 2);

    const nanovna::AxisStyleSettings loaded = nanovna::loadAxisStyleSettings(settings);
    QCOMPARE(loaded.axisFontSizePt, 12.5);
    QCOMPARE(loaded.minorTicksPerMajor, 2);
}

void TestAxisDialog::closeMainWindowRevertsUnconfirmedPreview()
{
    QSettings settings;
    settings.clear();
    auto *window = new nanovna::MainWindow;
    window->show();
    QApplication::processEvents();

    nanovna::AxisSettingsDialog *dialog = window->axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    auto *font = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("axisFontSizePt"));
    QVERIFY(font != nullptr);
    font->setValue(16.0);
    QApplication::processEvents();
    QCOMPARE(window->currentAxisStyle().axisFontSizePt, 16.0);
    window->close();
    QApplication::processEvents();
    delete window;

    const nanovna::AxisStyleSettings loaded = nanovna::loadAxisStyleSettings(settings);
    QCOMPARE(loaded.axisFontSizePt, nanovna::kAxisFontSizePtDefault);
}

void TestAxisDialog::poppedOutChartOpensAxisDialog()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    const int index = firstCartesianIndex(window);
    QVERIFY(index >= 0);
    window.popOutChartPane(index);
    QApplication::processEvents();
    QVERIFY(window.isChartPanePoppedOut(index));

    nanovna::ChartWidget *chart = window.chartPane(index);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    const nanovna::PlotRect plot = chart->plotRect();
    const QPoint pos(static_cast<int>(plot.x + plot.width * 0.2),
                     static_cast<int>(plot.y + plot.height + 8.0));
    QTest::mouseDClick(chart, Qt::LeftButton, Qt::NoModifier, pos);
    QApplication::processEvents();

    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    QVERIFY(dialog->isVisible());
    QCOMPARE(dialog->currentTab(), 0);
    QCOMPARE(dialog->currentPaneIndex(), index);
}

void TestAxisDialog::jmpDragSwitchesAxisToManual()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    QVERIFY(chart->viewport().autoRangeX());
    const nanovna::PlotRect plot = chart->plotRect();
    const QPoint start(static_cast<int>(plot.x + plot.width * 0.5),
                       static_cast<int>(plot.y + plot.height + 8.0));
    const QPoint end(start.x() + 40, start.y());
    dragWithLeftButton(chart, start, end);
    QApplication::processEvents();
    QVERIFY(!chart->viewport().autoRangeX());
    chart->resetZoom();
    QVERIFY(chart->viewport().autoRangeX());
}

std::vector<nanovna::Datapoint> sampleSweep()
{
    return {
        {1000000, 0.2, 0.1},
        {5000000, 0.4, -0.2},
        {10000000, 0.1, 0.3},
        {20000000, 0.6, 0.0},
        {30000000, 0.3, -0.1},
    };
}

std::vector<nanovna::Datapoint> shiftedSweep()
{
    return {
        {1000000, 0.05, 0.02},
        {5000000, 0.15, -0.05},
        {10000000, 0.08, 0.12},
        {20000000, 0.25, 0.04},
        {30000000, 0.11, -0.03},
    };
}

void TestAxisDialog::cancelAfterAxisPanKeepsManualRange()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    prepareChart(chart);

    nanovna::ChartAxisRange panned = chart->cartesianAxisRange();
    panned.autoRangeX = false;
    panned.xMin = 0.25;
    panned.xMax = 1.25;
    chart->applyCartesianAxisRange(panned);
    QApplication::processEvents();
    QVERIFY(!chart->viewport().autoRangeX());
    QCOMPARE(chart->viewport().xMin(), 0.25);
    QCOMPARE(chart->viewport().xMax(), 1.25);

    const nanovna::PlotRect plot = chart->plotRect();
    const QPoint pos(static_cast<int>(plot.x + plot.width * 0.5),
                     static_cast<int>(plot.y + plot.height + 8.0));
    QTest::mouseDClick(chart, Qt::LeftButton, Qt::NoModifier, pos);
    QApplication::processEvents();
    QVERIFY(!chart->viewport().autoRangeX());
    QCOMPARE(chart->viewport().xMin(), 0.25);

    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    QVERIFY(dialog->isVisible());
    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();

    QVERIFY(!chart->viewport().autoRangeX());
    QCOMPARE(chart->viewport().xMin(), 0.25);
    QCOMPARE(chart->viewport().xMax(), 1.25);
}

void TestAxisDialog::clickAndDoubleClickKeepAutoRange()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    QVERIFY(chart->viewport().autoRangeX());
    QVERIFY(chart->viewport().autoRangeY());

    const nanovna::PlotRect plot = chart->plotRect();
    const QPoint pos(static_cast<int>(plot.x + plot.width * 0.5),
                     static_cast<int>(plot.y + plot.height + 8.0));
    QTest::mousePress(chart, Qt::LeftButton, Qt::NoModifier, pos);
    QTest::mouseRelease(chart, Qt::LeftButton, Qt::NoModifier, pos);
    QApplication::processEvents();
    QVERIFY(chart->viewport().autoRangeX());
    QVERIFY(chart->viewport().autoRangeY());

    QTest::mousePress(chart, Qt::LeftButton, Qt::NoModifier, pos);
    QTest::mouseRelease(chart, Qt::LeftButton, Qt::NoModifier, pos);
    QTest::mouseDClick(chart, Qt::LeftButton, Qt::NoModifier, pos);
    QApplication::processEvents();
    QVERIFY(chart->viewport().autoRangeX());
    QVERIFY(chart->viewport().autoRangeY());

    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    QVERIFY(dialog->isVisible());
    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QVERIFY(chart->viewport().autoRangeX());
    QVERIFY(chart->viewport().autoRangeY());
}

void TestAxisDialog::swrAndPhaseManualXSurviveRefresh()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    QApplication::processEvents();

    nanovna::ChartWidget *swr = window.chartPane(2);
    QVERIFY(swr != nullptr);
    QCOMPARE(swr->chartKind(), nanovna::ChartKind::Swr);
    nanovna::ChartAxisRange swr_range = swr->cartesianAxisRange();
    swr_range.autoRangeX = false;
    swr_range.xMin = 4.0e6;
    swr_range.xMax = 1.2e7;
    swr->applyCartesianAxisRange(swr_range);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    QApplication::processEvents();
    QVERIFY(!swr->viewport().autoRangeX());
    QCOMPARE(swr->viewport().xMin(), 4.0e6);
    QCOMPARE(swr->viewport().xMax(), 1.2e7);

    window.setChartPaneKind(1, nanovna::ChartKind::PhaseS11);
    QApplication::processEvents();
    nanovna::ChartWidget *phase = window.chartPane(1);
    QVERIFY(phase != nullptr);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    QApplication::processEvents();
    nanovna::ChartAxisRange phase_range = phase->cartesianAxisRange();
    phase_range.autoRangeX = false;
    phase_range.xMin = 6.0e6;
    phase_range.xMax = 1.8e7;
    phase->applyCartesianAxisRange(phase_range);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    QApplication::processEvents();
    QVERIFY(!phase->viewport().autoRangeX());
    QCOMPARE(phase->viewport().xMin(), 6.0e6);
    QCOMPARE(phase->viewport().xMax(), 1.8e7);
}

void TestAxisDialog::lowerXStretchNearZeroKeepsMax()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    QApplication::processEvents();

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    const double max_before = chart->viewport().xMax();
    nanovna::ChartAxisRange range = chart->cartesianAxisRange();
    range.autoRangeX = false;
    range.xMin = 0.0;
    range.xMax = max_before;
    chart->applyCartesianAxisRange(range);
    QApplication::processEvents();

    const nanovna::PlotRect plot = chart->plotRect();
    const QPoint start(static_cast<int>(plot.x + plot.width * 0.1),
                       static_cast<int>(plot.y + plot.height + 8.0));
    const QPoint end(start.x() + 40, start.y());
    dragWithLeftButton(chart, start, end);
    QApplication::processEvents();
    QCOMPARE(chart->viewport().xMax(), max_before);
    QVERIFY(chart->viewport().xMin() < 0.0);
}

void TestAxisDialog::siUnitParsing()
{
    double value = 0.0;
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("1GHz"), &value));
    QCOMPARE(value, 1.0e9);
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("100MHz"), &value));
    QCOMPARE(value, 1.0e8);
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("50kHz"), &value));
    QCOMPARE(value, 5.0e4);
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("500Hz"), &value));
    QCOMPARE(value, 500.0);
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("500m"), &value));
    QCOMPARE(value, 0.5);
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5m"), &value, nullptr, true));
    QCOMPARE(value, 0.005);
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5k"), &value, nullptr, true));
    QCOMPARE(value, 5000.0);
    QString prefix_error;
    QVERIFY(!nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5K"), &value, &prefix_error,
                                                          true));
    QCOMPARE(prefix_error,
             QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo"));
    QVERIFY(!nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5g"), &value, &prefix_error,
                                                          true));
    QCOMPARE(prefix_error, QStringLiteral("'g' is not a recognized prefix; use 'G' for giga"));
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5 m"), &value));
    QCOMPARE(value, 5.0);
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5 m"), &value, nullptr, true));
    QCOMPARE(value, 0.005);
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5K"), &value));
    QCOMPARE(value, 5000.0);
    QString y_prefix_error;
    QVERIFY(!nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5K"), &value, &y_prefix_error,
                                                          false, true));
    QCOMPARE(y_prefix_error,
             QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo"));
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5u"), &value, nullptr, false,
                                                         true));
    QCOMPARE(value, 5.0e-6);
    QVERIFY(!nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5u"), &value, &prefix_error,
                                                          true));
    QCOMPARE(prefix_error, QStringLiteral("'u' is not a recognized prefix; use k, M, G, or m"));
    QVERIFY(!nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5n"), &value, &prefix_error,
                                                          true));
    QCOMPARE(prefix_error, QStringLiteral("'n' is not a recognized prefix; use k, M, G, or m"));
    QVERIFY(!nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5p"), &value, &prefix_error,
                                                          true));
    QCOMPARE(prefix_error, QStringLiteral("'p' is not a recognized prefix; use k, M, G, or m"));
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("500 mm"), &value));
    QCOMPARE(value, 0.5);
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("50 ns"), &value));
    QCOMPARE(value, 50.0e-9);
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("900 M"), &value));
    QCOMPARE(value, 9.0e8);
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("900M"), &value));
    QCOMPARE(value, 9.0e8);
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("1E6"), &value, nullptr, true));
    QCOMPARE(value, 1.0e6);
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("1e6"), &value, nullptr, true));
    QCOMPARE(value, 1.0e6);
    QString exponent_error;
    QVERIFY(!nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5E"), &value, &exponent_error,
                                                          true, false, true));
    QCOMPARE(exponent_error, QStringLiteral("'E' is not a recognized prefix; use k, M, G, or m"));
    QVERIFY(!nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5E"), &value, &exponent_error,
                                                          false, true, true));
    QCOMPARE(exponent_error, QStringLiteral("'E' is not a recognized prefix; use k, M, G, or m"));
    QVERIFY(!nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5e"), &value, &exponent_error,
                                                          false, true, true));
    QCOMPARE(exponent_error, QStringLiteral("'e' is not a recognized prefix; use k, M, G, or m"));
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("1e3"), &value, nullptr, false,
                                                         true, true));
    QCOMPARE(value, 1.0e3);
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("1E-3"), &value, nullptr, false,
                                                         true, true));
    QCOMPARE(value, 1.0e-3);
    QVERIFY(!nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5EHz"), &value, &exponent_error,
                                                          true));
    QCOMPARE(exponent_error, QStringLiteral("'E' is not a recognized prefix; use k, M, G, or m"));
    QVERIFY(!nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5MM"), &value, nullptr, true));
    QVERIFY(!nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5mm"), &value, nullptr, true));
    QString millimetre_error;
    QVERIFY(!nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5MM"), &value, &millimetre_error,
                                                          true));
    QCOMPARE(millimetre_error,
             QStringLiteral("'mm' is not a frequency unit; use m for milli or M for mega"));
    QVERIFY(!nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5mm"), &value, &millimetre_error,
                                                          true));
    QCOMPARE(millimetre_error,
             QStringLiteral("'mm' is not a frequency unit; use m for milli or M for mega"));
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("5 mm"), &value));
    QCOMPARE(value, 0.005);
}

void TestAxisDialog::liveDragAndPlotTypeSwitchRefreshDialog()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    dialog->focusChartAndAxis(1, 0);

    nanovna::ChartAxisRange dragged = chart->cartesianAxisRange();
    dragged.autoRangeX = false;
    dragged.xMin = 3.0e6;
    dragged.xMax = 1.5e7;
    chart->applyCartesianAxisRange(dragged);
    QApplication::processEvents();
    QCOMPARE(dialog->currentRange().xMin, 3.0e6);
    QCOMPARE(dialog->currentRange().xMax, 1.5e7);

    auto *grid = dialog->findChild<QCheckBox *>(QStringLiteral("axisShowVerticalGrid"));
    QVERIFY(grid != nullptr);
    grid->setChecked(!grid->isChecked());
    QApplication::processEvents();
    QCOMPARE(chart->viewport().xMin(), 3.0e6);
    QCOMPARE(chart->viewport().xMax(), 1.5e7);

    window.setChartPaneKind(1, nanovna::ChartKind::PhaseS11);
    QApplication::processEvents();
    QVERIFY(dialog->isVisible());
    auto *combo = dialog->findChild<QComboBox *>(QStringLiteral("axisChartCombo"));
    QVERIFY(combo != nullptr);
    QVERIFY(combo->currentText().contains(QStringLiteral("Phase")));
}

void TestAxisDialog::resetThenUncheckAutoUsesFittedBounds()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    QApplication::processEvents();

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    const double fitted_min = chart->viewport().xMin();
    const double fitted_max = chart->viewport().xMax();
    QVERIFY(fitted_max > fitted_min);
    QVERIFY(fitted_max > 1.0);

    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    auto *reset = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsReset"));
    auto *auto_x = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"));
    auto *xmin = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin"));
    auto *xmax = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax"));
    QVERIFY(reset != nullptr);
    QVERIFY(auto_x != nullptr);
    QVERIFY(xmin != nullptr);
    QVERIFY(xmax != nullptr);
    reset->click();
    QApplication::processEvents();
    auto_x->setChecked(false);
    QApplication::processEvents();
    QCOMPARE(xmin->text().toDouble(), fitted_min);
    QCOMPARE(xmax->text().toDouble(), fitted_max);
    QVERIFY(xmin->text() != QStringLiteral("0") || fitted_min == 0.0);
    QVERIFY(xmax->text() != QStringLiteral("1"));
}

void TestAxisDialog::styleToggleDoesNotOverwriteAxisDrag()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);

    nanovna::ChartAxisRange dragged = chart->cartesianAxisRange();
    dragged.autoRangeX = false;
    dragged.xMin = 0.2;
    dragged.xMax = 1.4;
    chart->applyCartesianAxisRange(dragged);
    QApplication::processEvents();

    auto *minor = dialog->findChild<QCheckBox *>(QStringLiteral("axisShowMinorTicksX"));
    QVERIFY(minor != nullptr);
    minor->setChecked(!minor->isChecked());
    QApplication::processEvents();
    QCOMPARE(chart->viewport().xMin(), 0.2);
    QCOMPARE(chart->viewport().xMax(), 1.4);

    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QCOMPARE(chart->viewport().xMin(), 0.2);
    QCOMPARE(chart->viewport().xMax(), 1.4);
}

void TestAxisDialog::panTowardZeroHzPreservesSpan()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    QApplication::processEvents();

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    prepareChart(chart);

    nanovna::ChartAxisRange range = chart->cartesianAxisRange();
    range.autoRangeX = false;
    range.xMin = 5.0e4;
    range.xMax = 9.0e8;
    chart->applyCartesianAxisRange(range);
    QApplication::processEvents();
    const double span = chart->viewport().xSpan();
    QCOMPARE(span, 9.0e8 - 5.0e4);

    const nanovna::PlotRect plot = chart->plotRect();
    const QPoint plot_start(static_cast<int>(plot.x + plot.width * 0.5),
                            static_cast<int>(plot.y + plot.height * 0.5));
    const QPoint plot_end(plot_start.x() + static_cast<int>(plot.width), plot_start.y());
    QTest::mousePress(chart, Qt::LeftButton, Qt::ControlModifier, plot_start);
    QMouseEvent pan_move(QEvent::MouseMove, QPointF(plot_end), chart->mapToGlobal(plot_end), Qt::NoButton,
                         Qt::LeftButton, Qt::ControlModifier);
    QApplication::sendEvent(chart, &pan_move);
    QTest::mouseRelease(chart, Qt::LeftButton, Qt::ControlModifier, plot_end);
    QApplication::processEvents();
    QVERIFY(chart->viewport().xMin() < 0.0);
    QVERIFY(std::abs(chart->viewport().xSpan() - span) < 1.0);
    QVERIFY(chart->viewport().xMax() > chart->viewport().xMin());

    range.xMin = 5.0e4;
    range.xMax = 9.0e8;
    chart->applyCartesianAxisRange(range);
    QApplication::processEvents();
    const QPoint axis_start(static_cast<int>(plot.x + plot.width * 0.5),
                            static_cast<int>(plot.y + plot.height + 8.0));
    const QPoint axis_end(axis_start.x() + static_cast<int>(plot.width), axis_start.y());
    dragWithLeftButton(chart, axis_start, axis_end);
    QApplication::processEvents();
    QVERIFY(chart->viewport().xMin() < 0.0);
    QVERIFY(std::abs(chart->viewport().xSpan() - span) < 1.0);
    QVERIFY(chart->viewport().xMax() > chart->viewport().xMin());
}

void TestAxisDialog::editedPaneFollowsExternalDragApplyAndReset()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    dialog->focusChartAndAxis(1, 0);

    auto *auto_x = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"));
    auto *xmin = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin"));
    auto *xmax = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax"));
    auto *grid = dialog->findChild<QCheckBox *>(QStringLiteral("axisShowVerticalGrid"));
    auto *apply = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsApply"));
    QVERIFY(auto_x != nullptr);
    QVERIFY(xmin != nullptr);
    QVERIFY(xmax != nullptr);
    QVERIFY(grid != nullptr);
    QVERIFY(apply != nullptr);

    auto_x->setChecked(false);
    const QString typed_xmin_2e6 = typeAxisValue(xmin, QStringLiteral("2e6"));
    QVERIFY2(typed_xmin_2e6.isEmpty(), qPrintable(typed_xmin_2e6));
    const QString typed_xmax_1_2e7 = typeAxisValue(xmax, QStringLiteral("1.2e7"));
    QVERIFY2(typed_xmax_1_2e7.isEmpty(), qPrintable(typed_xmax_1_2e7));
    QApplication::processEvents();
    xmax->clearFocus();
    QVERIFY(dialog->axisEdited(1, true));

    nanovna::ChartAxisRange dragged = chart->cartesianAxisRange();
    dragged.autoRangeX = false;
    dragged.xMin = 4.0e6;
    dragged.xMax = 1.6e7;
    chart->applyCartesianAxisRange(dragged);
    QApplication::processEvents();
    QVERIFY(!dialog->axisEdited(1, true));
    QCOMPARE(dialog->currentRange().xMin, 4.0e6);
    QCOMPARE(dialog->currentRange().xMax, 1.6e7);

    grid->setChecked(!grid->isChecked());
    QApplication::processEvents();
    QCOMPARE(chart->viewport().xMin(), 4.0e6);
    QCOMPARE(chart->viewport().xMax(), 1.6e7);

    const QString typed_xmin_3e6 = typeAxisValue(xmin, QStringLiteral("3e6"));
    QVERIFY2(typed_xmin_3e6.isEmpty(), qPrintable(typed_xmin_3e6));
    const QString typed_xmax_1_1e7 = typeAxisValue(xmax, QStringLiteral("1.1e7"));
    QVERIFY2(typed_xmax_1_1e7.isEmpty(), qPrintable(typed_xmax_1_1e7));
    QApplication::processEvents();
    xmax->clearFocus();
    apply->click();
    QApplication::processEvents();
    QVERIFY(!dialog->rangeEdited(1));

    dragged.xMin = 5.0e6;
    dragged.xMax = 1.8e7;
    chart->applyCartesianAxisRange(dragged);
    QApplication::processEvents();
    grid->setChecked(!grid->isChecked());
    QApplication::processEvents();
    QCOMPARE(chart->viewport().xMin(), 5.0e6);
    QCOMPARE(chart->viewport().xMax(), 1.8e7);

    const QString typed_xmin_6e6 = typeAxisValue(xmin, QStringLiteral("6e6"));
    QVERIFY2(typed_xmin_6e6.isEmpty(), qPrintable(typed_xmin_6e6));
    const QString typed_xmax_1_4e7 = typeAxisValue(xmax, QStringLiteral("1.4e7"));
    QVERIFY2(typed_xmax_1_4e7.isEmpty(), qPrintable(typed_xmax_1_4e7));
    QApplication::processEvents();
    xmax->clearFocus();
    QAction *reset_zoom = findAction(&window, QStringLiteral("Reset All Zooms"));
    QVERIFY(reset_zoom != nullptr);
    reset_zoom->trigger();
    QApplication::processEvents();
    QVERIFY(!dialog->axisEdited(1, true));
    const double fitted_min = chart->viewport().xMin();
    const double fitted_max = chart->viewport().xMax();
    grid->setChecked(!grid->isChecked());
    QApplication::processEvents();
    QCOMPARE(chart->viewport().xMin(), fitted_min);
    QCOMPARE(chart->viewport().xMax(), fitted_max);

    auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsOk"));
    QVERIFY(ok != nullptr);
    ok->click();
    QApplication::processEvents();
    QCOMPARE(chart->viewport().xMin(), fitted_min);
    QCOMPARE(chart->viewport().xMax(), fitted_max);
}

void TestAxisDialog::plotTypeAndUnitChangeRetakeSnapshots()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    QCOMPARE(chart->chartKind(), nanovna::ChartKind::LogMagS11);

    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    QCOMPARE(dialog->currentPaneIndex(), firstCartesianIndex(window));
    const QString y_tab = nanovna::scenario::selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    QVERIFY2(y_tab.isEmpty(), qPrintable(y_tab));
    auto *auto_y = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"));
    auto *ymin = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin"));
    auto *ymax = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMax"));
    QVERIFY(auto_y != nullptr);
    QVERIFY(ymin != nullptr);
    QVERIFY(ymax != nullptr);
    auto_y->setChecked(false);
    QApplication::processEvents();
    const QString typed_ymin = typeAxisValue(ymin, QStringLiteral("-30"));
    QVERIFY2(typed_ymin.isEmpty(), qPrintable(typed_ymin));
    const QString typed_ymax = typeAxisValue(ymax, QStringLiteral("0"));
    QVERIFY2(typed_ymax.isEmpty(), qPrintable(typed_ymax));
    QApplication::processEvents();
    QCOMPARE(chart->viewport().yMin(), -30.0);
    QCOMPARE(chart->viewport().yMax(), 0.0);

    window.setChartPaneKind(1, nanovna::ChartKind::PhaseS11);
    QApplication::processEvents();
    nanovna::ChartWidget *phase = window.chartPane(1);
    QVERIFY(phase != nullptr);
    prepareChart(phase);
    const double phase_ymin = phase->viewport().yMin();
    const double phase_ymax = phase->viewport().yMax();
    QVERIFY(phase_ymax > phase_ymin);
    QVERIFY(phase_ymin != -30.0 || phase_ymax != 0.0);

    auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsOk"));
    QVERIFY(ok != nullptr);
    ok->click();
    QApplication::processEvents();
    QCOMPARE(phase->viewport().yMin(), phase_ymin);
    QCOMPARE(phase->viewport().yMax(), phase_ymax);

    window.setChartPaneKind(1, nanovna::ChartKind::LogMagS11);
    QApplication::processEvents();
    auto *logmag = qobject_cast<nanovna::LogMagChart *>(window.chartPane(1));
    QVERIFY(logmag != nullptr);
    prepareChart(logmag);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    QApplication::processEvents();

    dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    QCOMPARE(dialog->currentPaneIndex(), firstCartesianIndex(window));
    const QString y_tab_again = nanovna::scenario::selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    QVERIFY2(y_tab_again.isEmpty(), qPrintable(y_tab_again));
    auto_y = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"));
    ymin = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin"));
    ymax = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMax"));
    QVERIFY(auto_y != nullptr);
    QVERIFY(ymin != nullptr);
    QVERIFY(ymax != nullptr);
    auto_y->setChecked(false);
    QApplication::processEvents();
    const QString typed_ymin_again = typeAxisValue(ymin, QStringLiteral("-30"));
    QVERIFY2(typed_ymin_again.isEmpty(), qPrintable(typed_ymin_again));
    const QString typed_ymax_again = typeAxisValue(ymax, QStringLiteral("0"));
    QVERIFY2(typed_ymax_again.isEmpty(), qPrintable(typed_ymax_again));
    QApplication::processEvents();
    QCOMPARE(logmag->viewport().yMin(), -30.0);
    QCOMPARE(logmag->viewport().yMax(), 0.0);

    logmag->setUnit(nanovna::LogMagUnit::Linear);
    QApplication::processEvents();
    const double linear_ymin = logmag->viewport().yMin();
    const double linear_ymax = logmag->viewport().yMax();
    QVERIFY(linear_ymax > linear_ymin);
    QVERIFY(linear_ymin != -30.0 || linear_ymax != 0.0);
    QVERIFY(linear_ymax < 10.0);

    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QCOMPARE(logmag->viewport().yMin(), linear_ymin);
    QCOMPARE(logmag->viewport().yMax(), linear_ymax);
}

void TestAxisDialog::liveSweepDoesNotClobberTypedAxisInput()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    QApplication::processEvents();

    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    dialog->focusChartAndAxis(1, 0);
    auto *auto_x = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"));
    auto *xmin = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin"));
    QVERIFY(auto_x != nullptr);
    QVERIFY(xmin != nullptr);
    auto_x->setChecked(false);
    QApplication::processEvents();

    auto typeWithSweeps = [&](const QString &text) -> QString {
        nanovna::scenario::TypingRequest request;
        request.field.widget = xmin;
        request.field.name = QStringLiteral("axisXMin");
        request.text = text;
        request.require_committed_unchanged = false;
        for (qsizetype i = 1; i <= text.size(); ++i) {
            request.expected_visible.append(text.left(i));
        }
        request.interrupt = [&]() -> QString {
            const QString kept = xmin->text();
            controller->setLiveSweep(shiftedSweep(), shiftedSweep());
            QApplication::processEvents();
            if (xmin->text() != kept) {
                return QStringLiteral("axisXMin shows %1 after shifted sweep, expected %2")
                    .arg(xmin->text(), kept);
            }
            controller->setLiveSweep(sampleSweep(), sampleSweep());
            QApplication::processEvents();
            if (xmin->text() != kept) {
                return QStringLiteral("axisXMin shows %1 after sample sweep, expected %2")
                    .arg(xmin->text(), kept);
            }
            return {};
        };
        return nanovna::scenario::typeOneKeyAtATime(request);
    };

    const QString typed_100_5m = typeWithSweeps(QStringLiteral("100.5M"));
    QVERIFY2(typed_100_5m.isEmpty(), qPrintable(typed_100_5m));
    const QString typed_100e6 = typeWithSweeps(QStringLiteral("100e6"));
    QVERIFY2(typed_100e6.isEmpty(), qPrintable(typed_100e6));
}

void TestAxisDialog::cancelAfterAutoYAndLiveSweepRestoresManualY()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    nanovna::ChartAxisRange range = chart->cartesianAxisRange();
    range.autoRangeY = false;
    range.yMin = -30.0;
    range.yMax = 0.0;
    chart->applyCartesianAxisRange(range);
    QApplication::processEvents();
    QCOMPARE(chart->viewport().yMin(), -30.0);
    QCOMPARE(chart->viewport().yMax(), 0.0);
    QVERIFY(!chart->viewport().autoRangeY());

    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    auto *auto_y = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"));
    QVERIFY(auto_y != nullptr);
    auto_y->setChecked(true);
    QApplication::processEvents();
    QVERIFY(chart->viewport().autoRangeY());
    QVERIFY(dialog->axisEdited(1, false));

    controller->setLiveSweep(shiftedSweep(), shiftedSweep());
    QApplication::processEvents();
    QVERIFY(dialog->axisEdited(1, false));
    QVERIFY(chart->viewport().autoRangeY());

    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QVERIFY(!chart->viewport().autoRangeY());
    QCOMPARE(chart->viewport().yMin(), -30.0);
    QCOMPARE(chart->viewport().yMax(), 0.0);
}

void TestAxisDialog::jmpChartDragPullsDataOnXY()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    QApplication::processEvents();

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    prepareChart(chart);

    nanovna::ChartAxisRange range = chart->cartesianAxisRange();
    range.autoRangeX = false;
    range.autoRangeY = false;
    range.xMin = 0.0;
    range.xMax = 10.0;
    range.yMin = -10.0;
    range.yMax = 10.0;
    chart->applyCartesianAxisRange(range);
    QApplication::processEvents();
    prepareChart(chart);

    const nanovna::PlotRect plot = chart->plotRect();
    const int x_mid = static_cast<int>(plot.x + plot.width * 0.5);
    const int x_lower = static_cast<int>(plot.x + plot.width * 0.1);
    const int x_upper = static_cast<int>(plot.x + plot.width * 0.9);
    const int y_mid = static_cast<int>(plot.y + plot.height * 0.5);
    const int y_upper = static_cast<int>(plot.y + plot.height * 0.1);
    const int y_lower = static_cast<int>(plot.y + plot.height * 0.9);
    const int x_axis_y = static_cast<int>(plot.y + plot.height + 8.0);
    const int y_axis_x = static_cast<int>(plot.x - 8.0);

    auto reset_xy = [&]() {
        chart->applyCartesianAxisRange(range);
        QApplication::processEvents();
        prepareChart(chart);
    };

    reset_xy();
    dragWithLeftButton(chart, QPoint(x_mid, x_axis_y), QPoint(x_mid + 40, x_axis_y));
    QApplication::processEvents();
    QVERIFY(chart->viewport().xMin() < 0.0);
    QVERIFY(chart->viewport().xMax() < 10.0);
    QVERIFY(std::abs(chart->viewport().xSpan() - 10.0) < 1e-9);

    reset_xy();
    dragWithLeftButton(chart, QPoint(x_lower, x_axis_y), QPoint(x_lower + 40, x_axis_y));
    QApplication::processEvents();
    QCOMPARE(chart->viewport().xMax(), 10.0);
    QVERIFY(chart->viewport().xMin() < 0.0);

    reset_xy();
    dragWithLeftButton(chart, QPoint(x_upper, x_axis_y), QPoint(x_upper - 40, x_axis_y));
    QApplication::processEvents();
    QCOMPARE(chart->viewport().xMin(), 0.0);
    QVERIFY(chart->viewport().xMax() > 10.0);

    reset_xy();
    dragWithLeftButton(chart, QPoint(y_axis_x, y_mid), QPoint(y_axis_x, y_mid + 30));
    QApplication::processEvents();
    QVERIFY(chart->viewport().yMin() > -10.0);
    QVERIFY(chart->viewport().yMax() > 10.0);
    QVERIFY(std::abs(chart->viewport().ySpan() - 20.0) < 1e-9);

    reset_xy();
    dragWithLeftButton(chart, QPoint(y_axis_x, y_upper), QPoint(y_axis_x, y_upper + 30));
    QApplication::processEvents();
    QCOMPARE(chart->viewport().yMin(), -10.0);
    QVERIFY(chart->viewport().yMax() > 10.0);

    reset_xy();
    dragWithLeftButton(chart, QPoint(y_axis_x, y_lower), QPoint(y_axis_x, y_lower - 30));
    QApplication::processEvents();
    QCOMPARE(chart->viewport().yMax(), 10.0);
    QVERIFY(chart->viewport().yMin() < -10.0);
}

void TestAxisDialog::typedNegativeFrequencyLimitsApply()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    QApplication::processEvents();

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    dialog->focusChartAndAxis(firstCartesianIndex(window), 0);

    auto *auto_x = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"));
    auto *xmin = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin"));
    auto *xmax = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax"));
    QVERIFY(auto_x != nullptr);
    QVERIFY(xmin != nullptr);
    QVERIFY(xmax != nullptr);
    auto_x->setChecked(false);
    QApplication::processEvents();
    const QString typed_xmin_neg = typeAxisValue(xmin, QStringLiteral("-50M"));
    QVERIFY2(typed_xmin_neg.isEmpty(), qPrintable(typed_xmin_neg));
    const QString typed_xmax_900m = typeAxisValue(xmax, QStringLiteral("900M"));
    QVERIFY2(typed_xmax_900m.isEmpty(), qPrintable(typed_xmax_900m));
    QApplication::processEvents();
    xmax->clearFocus();
    QCOMPARE(chart->viewport().xMin(), -5.0e7);
    QCOMPARE(chart->viewport().xMax(), 9.0e8);

    double parsed = 0.0;
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("-50M"), &parsed));
    QCOMPARE(parsed, -5.0e7);
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(QStringLiteral("-100k"), &parsed));
    QCOMPARE(parsed, -1.0e5);
}

void TestAxisDialog::autoScalePadsFrequencyAndTdrX()
{
    std::vector<nanovna::Datapoint> lite_sweep{
        {50000, 0.2, 0.1},
        {450000000, 0.3, -0.1},
        {900000000, 0.1, 0.2},
    };

    nanovna::LogMagChart logmag;
    logmag.setChartKind(nanovna::ChartKind::LogMagS11);
    logmag.resize(520, 340);
    logmag.setLiveData(lite_sweep);
    const double data_min = 5.0e4;
    const double data_max = 9.0e8;
    const double span = data_max - data_min;
    QVERIFY(std::abs(logmag.viewport().xMin() - (data_min - 0.05 * span)) < 1.0);
    QVERIFY(std::abs(logmag.viewport().xMax() - (data_max + 0.05 * span)) < 1.0);
    QVERIFY(logmag.viewport().xMin() < 0.0);

    nanovna::TDRChart tdr;
    tdr.resize(520, 340);
    tdr.setLiveData(lite_sweep);
    QVERIFY(tdr.viewport().xMax() > tdr.viewport().xMin());
    QVERIFY(tdr.viewport().xMin() < 0.0);
    QVERIFY(tdr.viewport().xSpan() > 0.0);
}

void TestAxisDialog::autoScaleYPaddingAndSpecialCharts()
{
    std::vector<nanovna::Datapoint> sweep = sampleSweep();

    nanovna::LogMagChart logmag;
    logmag.setChartKind(nanovna::ChartKind::LogMagS11);
    logmag.setLiveData(sweep);
    double ymin = std::numeric_limits<double>::infinity();
    double ymax = -std::numeric_limits<double>::infinity();
    for (const nanovna::Datapoint &point : sweep) {
        ymin = std::min(ymin, point.gain());
        ymax = std::max(ymax, point.gain());
    }
    QVERIFY(logmag.viewport().yMin() < ymin);
    QVERIFY(logmag.viewport().yMax() > ymax);

    nanovna::RealImagChart reim;
    reim.setChartKind(nanovna::ChartKind::RealImagS11);
    reim.setLiveData(sweep);
    QVERIFY(reim.viewport().yMin() < -0.2);
    QVERIFY(reim.viewport().yMax() > 0.6);

    nanovna::GroupDelayChart delay;
    delay.setChartKind(nanovna::ChartKind::GroupDelayS11);
    delay.setLiveData(sweep);
    QVERIFY(delay.viewport().yMax() > delay.viewport().yMin());

    nanovna::SWRChart swr;
    const std::vector<nanovna::Datapoint> swr_sweep{
        {1000000, 0.0196078431372549, 0.0},
        {2000000, 0.3, 0.0},
        {3000000, 0.6666666666666666, 0.0},
    };
    swr.setLiveData(swr_sweep);
    QCOMPARE(swr.viewport().yMin(), 1.0);
    QVERIFY(swr.viewport().yMax() >= 3.0);
    nanovna::ChartAxisRange manual_swr = swr.cartesianAxisRange();
    manual_swr.autoRangeY = false;
    manual_swr.yMin = -0.5;
    manual_swr.yMax = 6.0;
    swr.applyCartesianAxisRange(manual_swr);
    QCOMPARE(swr.viewport().yMin(), -0.5);
    QCOMPARE(swr.viewport().yMax(), 6.0);

    nanovna::SWRChart swr_overlay;
    swr_overlay.setChartKind(nanovna::ChartKind::Swr);
    swr_overlay.setPortSweeps(swr_sweep, swr_sweep, {}, {});
    swr_overlay.setLiveData(swr_sweep);
    swr_overlay.setOverlaySignal(nanovna::OverlaySignal::S11Real);
    swr_overlay.setOverlayAxis(nanovna::OverlayAxis::LeftY);
    QCOMPARE(swr_overlay.resolvedOverlayAxis(), nanovna::ResolvedOverlayAxis::LeftY);
    QVERIFY(swr_overlay.viewport().yMin() < 1.0);

    nanovna::PhaseChart phase;
    phase.setChartKind(nanovna::ChartKind::PhaseS11);
    phase.setLiveData(sweep);
    QCOMPARE(phase.viewport().yMin(), -180.0);
    QCOMPARE(phase.viewport().yMax(), 180.0);
    phase.setUnwrap(true);
    QVERIFY(phase.viewport().yMax() > phase.viewport().yMin());
    QVERIFY(phase.viewport().yMin() < 0.0 || phase.viewport().yMax() > 0.0);

    nanovna::LogMagChart overlay;
    overlay.setChartKind(nanovna::ChartKind::LogMagS11);
    overlay.setPortSweeps(sweep, sweep, {}, {});
    overlay.setLiveData(sweep);
    nanovna::PaneOverlaySettings settings;
    settings.signal = nanovna::OverlaySignal::S11Phase;
    settings.axis = nanovna::OverlayAxis::RightY;
    overlay.setOverlaySettings(settings);
    QVERIFY(overlay.hasRightYAxis());
    QVERIFY(overlay.viewport().rightYMax() > overlay.viewport().rightYMin());
    QVERIFY(overlay.viewport().rightYMin() < 0.0 || overlay.viewport().rightYMax() > 0.0);
}

void TestAxisDialog::resetZoomAndAutoRangeRestorePaddedBounds()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    std::vector<nanovna::Datapoint> lite_sweep{
        {50000, 0.2, 0.1},
        {450000000, 0.3, -0.1},
        {900000000, 0.1, 0.2},
    };
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(lite_sweep, lite_sweep);
    QApplication::processEvents();

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    const double fitted_min = chart->viewport().xMin();
    const double fitted_max = chart->viewport().xMax();
    QVERIFY(fitted_min < 0.0);
    QVERIFY(fitted_max > 9.0e8);

    nanovna::ChartAxisRange zoomed = chart->cartesianAxisRange();
    zoomed.autoRangeX = false;
    zoomed.autoRangeY = false;
    zoomed.xMin = 1.0e6;
    zoomed.xMax = 2.0e6;
    chart->applyCartesianAxisRange(zoomed);
    QApplication::processEvents();
    QVERIFY(!chart->viewport().autoRangeX());

    QAction *reset_zoom = findAction(&window, QStringLiteral("Reset All Zooms"));
    QVERIFY(reset_zoom != nullptr);
    reset_zoom->trigger();
    QApplication::processEvents();
    QVERIFY(chart->viewport().autoRangeX());
    QCOMPARE(chart->viewport().xMin(), fitted_min);
    QCOMPARE(chart->viewport().xMax(), fitted_max);

    chart->applyCartesianAxisRange(zoomed);
    QApplication::processEvents();
    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    dialog->focusChartAndAxis(firstCartesianIndex(window), 0);
    auto *auto_x = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"));
    QVERIFY(auto_x != nullptr);
    auto_x->setChecked(true);
    QApplication::processEvents();
    QVERIFY(chart->viewport().autoRangeX());
    QCOMPARE(chart->viewport().xMin(), fitted_min);
    QCOMPARE(chart->viewport().xMax(), fitted_max);
}

void TestAxisDialog::viewMenuWhileOpenDoesNotJumpChart()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    dialog->focusChartAndAxis(2, 1);
    QCOMPARE(dialog->currentPaneIndex(), 2);
    window.showAxisSettingsDialog();
    QApplication::processEvents();
    QCOMPARE(dialog->currentPaneIndex(), 2);
    QCOMPARE(dialog->currentTab(), 1);
}

QTEST_MAIN(TestAxisDialog)
#include "test_axis_dialog.moc"
