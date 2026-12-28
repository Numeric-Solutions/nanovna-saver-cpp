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

#include "session/VnaController.hpp"
#include "ui/charts/FrequencyChart.hpp"
#include "ui/charts/GroupDelayChart.hpp"
#include "ui/charts/LogMagChart.hpp"
#include "ui/charts/PhaseChart.hpp"
#include "ui/charts/RealImagChart.hpp"
#include "ui/charts/SWRChart.hpp"
#include "ui/charts/SmithChart.hpp"
#include "ui/charts/TDRChart.hpp"
#include "ui/dialogs/AxisSettingsDialog.hpp"
#include "ui/main_window.hpp"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QSettings>
#include <QStandardPaths>
#include <QWheelEvent>
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <vector>

class TestDualYUnits : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void dualYWheelZoomMovesBothAxesAroundCursor();
    void dualYBoxZoomUsesVerticalFractions();
    void dualYCtrlPanPreservesSpansAndAllowsNegative();
    void resetZoomAndCtrl0RestoreAutoRange();
    void openAxisDialogTracksRightYZoomAndPan();
    void unitSubmenusReplaceToggleUnits();
    void triggeringUnitActionsSwitchesChartUnits();
    void unitChangeRefreshesDialogHoverAndKeepsSameUnitZoom();
};

namespace {

std::vector<nanovna::Datapoint> sampleS11()
{
    std::vector<nanovna::Datapoint> data;
    for (int i = 0; i < 21; ++i) {
        const auto freq = 1000000LL * static_cast<std::int64_t>(i + 1);
        data.push_back({freq, 0.45 - 0.01 * static_cast<double>(i), 0.18});
    }
    return data;
}

std::vector<nanovna::Datapoint> sampleS21()
{
    std::vector<nanovna::Datapoint> data;
    for (int i = 0; i < 21; ++i) {
        const auto freq = 1000000LL * static_cast<std::int64_t>(i + 1);
        data.push_back({freq, 0.12, -0.28 + 0.01 * static_cast<double>(i)});
    }
    return data;
}

void prepareChart(nanovna::ChartWidget *chart)
{
    chart->resize(520, 340);
    chart->show();
    QApplication::processEvents();
    chart->update();
    QApplication::processEvents();
}

void enableRightY(nanovna::FrequencyChart *chart)
{
    chart->setPortSweeps(sampleS11(), sampleS21(), {}, {});
    chart->setLiveData(sampleS11());
    nanovna::PaneOverlaySettings overlay;
    overlay.signal = nanovna::OverlaySignal::S11Phase;
    overlay.axis = nanovna::OverlayAxis::RightY;
    chart->setOverlaySettings(overlay);
    QApplication::processEvents();
}

QMenu *submenuNamed(QMenu *menu, const QString &title)
{
    if (menu == nullptr) {
        return nullptr;
    }
    for (QAction *action : menu->actions()) {
        if (action->menu() != nullptr && action->text() == title) {
            return action->menu();
        }
    }
    return nullptr;
}

QAction *actionNamed(QMenu *menu, const QString &title)
{
    if (menu == nullptr) {
        return nullptr;
    }
    for (QAction *action : menu->actions()) {
        if (action->text() == title) {
            return action;
        }
        if (action->menu() != nullptr) {
            if (QAction *nested = actionNamed(action->menu(), title)) {
                return nested;
            }
        }
    }
    return nullptr;
}

bool menuHasText(QMenu *menu, const QString &title)
{
    return actionNamed(menu, title) != nullptr;
}

void sendWheel(QWidget *widget, const QPoint &pos, int angle_y)
{
    const QPointF local(pos);
    const QPointF global(widget->mapToGlobal(pos));
    QWheelEvent event(local, global, QPoint(), QPoint(0, angle_y), Qt::NoButton, Qt::NoModifier,
                      Qt::NoScrollPhase, false);
    QApplication::sendEvent(widget, &event);
    QApplication::processEvents();
}

void drag(QWidget *widget, const QPoint &from, const QPoint &to,
          Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    QTest::mouseMove(widget, from);
    QApplication::processEvents();
    QTest::mousePress(widget, Qt::LeftButton, modifiers, from);
    QMouseEvent move(QEvent::MouseMove, QPointF(to), widget->mapToGlobal(to), Qt::NoButton, Qt::LeftButton,
                     modifiers);
    QApplication::sendEvent(widget, &move);
    QTest::mouseRelease(widget, Qt::LeftButton, modifiers, to);
    QApplication::processEvents();
}

double verticalFraction(const nanovna::PlotRect &plot, double pixel_y)
{
    return 1.0 - (pixel_y - plot.y) / plot.height;
}

void checkExclusiveChecked(QMenu *menu, const QString &checked_label)
{
    QVERIFY(menu != nullptr);
    int checked = 0;
    for (QAction *action : menu->actions()) {
        QVERIFY(action->isCheckable());
        if (action->isChecked()) {
            ++checked;
            QCOMPARE(action->text(), checked_label);
        }
    }
    QCOMPARE(checked, 1);
    QVERIFY(menu->findChild<QActionGroup *>() != nullptr);
}

void checkDialogRightY(QLineEdit *right_min, QLineEdit *right_max, nanovna::FrequencyChart *chart)
{
    double parsed_min = 0.0;
    double parsed_max = 0.0;
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(right_min->text(), &parsed_min));
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(right_max->text(), &parsed_max));
    QVERIFY(std::abs(parsed_min - chart->viewport().rightYMin()) < 1e-9);
    QVERIFY(std::abs(parsed_max - chart->viewport().rightYMax()) < 1e-9);
}

void checkDialogLeftY(QLineEdit *y_min, QLineEdit *y_max, nanovna::ChartWidget *chart)
{
    double parsed_min = 0.0;
    double parsed_max = 0.0;
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(y_min->text(), &parsed_min));
    QVERIFY(nanovna::AxisSettingsDialog::parseAxisNumber(y_max->text(), &parsed_max));
    QVERIFY(std::abs(parsed_min - chart->viewport().yMin()) < 1e-6);
    QVERIFY(std::abs(parsed_max - chart->viewport().yMax()) < 1e-6);
}

bool hoverAnyTrace(nanovna::ChartWidget *chart)
{
    const nanovna::PlotRect plot = chart->plotRect();
    for (int iy = 1; iy < 12; ++iy) {
        for (int ix = 1; ix < 16; ++ix) {
            const QPoint pos(static_cast<int>(std::lround(plot.x + plot.width * static_cast<double>(ix) / 16.0)),
                             static_cast<int>(std::lround(plot.y + plot.height * static_cast<double>(iy) / 12.0)));
            QTest::mouseMove(chart, pos);
            QApplication::processEvents();
            chart->refreshHoverFromCursor();
            if (chart->currentHover().valid) {
                return true;
            }
        }
    }
    return false;
}

}  // namespace

void TestDualYUnits::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication::setOrganizationName(QStringLiteral("nanovna-saver-cpp-tests"));
    QApplication::setApplicationName(QStringLiteral("test_dual_y_units"));
    QSettings settings;
    settings.clear();
}

void TestDualYUnits::dualYWheelZoomMovesBothAxesAroundCursor()
{
    nanovna::LogMagChart chart;
    chart.setChartKind(nanovna::ChartKind::LogMagS11);
    prepareChart(&chart);
    enableRightY(&chart);
    prepareChart(&chart);
    QVERIFY(chart.hasRightYAxis());

    const nanovna::PlotRect plot = chart.plotRect();
    const QPoint cursor(static_cast<int>(std::lround(plot.x + plot.width * 0.40)),
                        static_cast<int>(std::lround(plot.y + plot.height * 0.30)));
    const double uy = verticalFraction(plot, static_cast<double>(cursor.y()));
    const double left_anchor =
        chart.viewport().yMin() + uy * chart.viewport().ySpan();
    const double right_anchor =
        chart.viewport().rightYMin() + uy * (chart.viewport().rightYMax() - chart.viewport().rightYMin());
    const double left_span = chart.viewport().ySpan();
    const double right_span = chart.viewport().rightYMax() - chart.viewport().rightYMin();
    QVERIFY(chart.viewport().autoRangeY());
    QVERIFY(chart.viewport().autoRangeRightY());

    sendWheel(&chart, cursor, 120);

    QVERIFY(!chart.viewport().autoRangeY());
    QVERIFY(!chart.viewport().autoRangeRightY());
    QVERIFY(chart.viewport().ySpan() < left_span);
    QVERIFY((chart.viewport().rightYMax() - chart.viewport().rightYMin()) < right_span);
    const double left_after =
        chart.viewport().yMin() + uy * chart.viewport().ySpan();
    const double right_after =
        chart.viewport().rightYMin() + uy * (chart.viewport().rightYMax() - chart.viewport().rightYMin());
    QVERIFY2(std::abs(left_after - left_anchor) < 1e-6,
             qPrintable(QStringLiteral("left anchor %1 -> %2").arg(left_anchor).arg(left_after)));
    QVERIFY2(std::abs(right_after - right_anchor) < 1e-6,
             qPrintable(QStringLiteral("right anchor %1 -> %2").arg(right_anchor).arg(right_after)));
}

void TestDualYUnits::dualYBoxZoomUsesVerticalFractions()
{
    nanovna::LogMagChart chart;
    chart.setChartKind(nanovna::ChartKind::LogMagS11);
    prepareChart(&chart);
    enableRightY(&chart);
    prepareChart(&chart);
    QVERIFY(chart.hasRightYAxis());

    const nanovna::PlotRect plot = chart.plotRect();
    const double left_min = chart.viewport().yMin();
    const double left_span = chart.viewport().ySpan();
    const double right_min = chart.viewport().rightYMin();
    const double right_span = chart.viewport().rightYMax() - right_min;

    const QPoint start(static_cast<int>(std::lround(plot.x + plot.width * 0.20)),
                       static_cast<int>(std::lround(plot.y + plot.height * 0.20)));
    const QPoint end(static_cast<int>(std::lround(plot.x + plot.width * 0.70)),
                     static_cast<int>(std::lround(plot.y + plot.height * 0.65)));
    drag(&chart, start, end);

    const double top_uy = verticalFraction(plot, static_cast<double>(std::min(start.y(), end.y())));
    const double bottom_uy = verticalFraction(plot, static_cast<double>(std::max(start.y(), end.y())));
    const double expected_left_min = left_min + bottom_uy * left_span;
    const double expected_left_max = left_min + top_uy * left_span;
    const double expected_right_min = right_min + bottom_uy * right_span;
    const double expected_right_max = right_min + top_uy * right_span;

    QVERIFY(!chart.viewport().autoRangeY());
    QVERIFY(!chart.viewport().autoRangeRightY());
    QVERIFY2(std::abs(chart.viewport().yMin() - expected_left_min) < 1e-6,
             qPrintable(QStringLiteral("left min %1 expected %2")
                            .arg(chart.viewport().yMin())
                            .arg(expected_left_min)));
    QVERIFY2(std::abs(chart.viewport().yMax() - expected_left_max) < 1e-6,
             qPrintable(QStringLiteral("left max %1 expected %2")
                            .arg(chart.viewport().yMax())
                            .arg(expected_left_max)));
    QVERIFY2(std::abs(chart.viewport().rightYMin() - expected_right_min) < 1e-6,
             qPrintable(QStringLiteral("right min %1 expected %2")
                            .arg(chart.viewport().rightYMin())
                            .arg(expected_right_min)));
    QVERIFY2(std::abs(chart.viewport().rightYMax() - expected_right_max) < 1e-6,
             qPrintable(QStringLiteral("right max %1 expected %2")
                            .arg(chart.viewport().rightYMax())
                            .arg(expected_right_max)));
}

void TestDualYUnits::dualYCtrlPanPreservesSpansAndAllowsNegative()
{
    nanovna::LogMagChart chart;
    chart.setChartKind(nanovna::ChartKind::LogMagS11);
    prepareChart(&chart);
    enableRightY(&chart);
    prepareChart(&chart);
    QVERIFY(chart.hasRightYAxis());

    nanovna::ChartAxisRange range = chart.cartesianAxisRange();
    range.autoRangeY = false;
    range.yMin = 0.2;
    range.yMax = 1.2;
    range.autoRangeRightY = false;
    range.rightYMin = 0.1;
    range.rightYMax = 1.1;
    chart.applyCartesianAxisRange(range);
    QApplication::processEvents();

    const nanovna::PlotRect plot = chart.plotRect();
    const double left_span = chart.viewport().ySpan();
    const double right_span = chart.viewport().rightYMax() - chart.viewport().rightYMin();
    const QPoint start(static_cast<int>(std::lround(plot.x + plot.width * 0.50)),
                       static_cast<int>(std::lround(plot.y + plot.height * 0.50)));
    const int delta_y = static_cast<int>(std::lround(plot.height * 0.40));
    drag(&chart, start, QPoint(start.x(), start.y() - delta_y), Qt::ControlModifier);

    QVERIFY(std::abs(chart.viewport().ySpan() - left_span) < 1e-9);
    QVERIFY(std::abs((chart.viewport().rightYMax() - chart.viewport().rightYMin()) - right_span) < 1e-9);
    QVERIFY(chart.viewport().yMin() < 0.2);
    QVERIFY(chart.viewport().rightYMin() < 0.1);
    QVERIFY(chart.viewport().yMin() < 0.0 || chart.viewport().rightYMin() < 0.0);
}

void TestDualYUnits::resetZoomAndCtrl0RestoreAutoRange()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();

    auto *chart = qobject_cast<nanovna::FrequencyChart *>(window.chartPane(1));
    QVERIFY(chart != nullptr);
    enableRightY(chart);
    prepareChart(chart);
    QVERIFY(chart->hasRightYAxis());

    const nanovna::PlotRect plot = chart->plotRect();
    const QPoint cursor(static_cast<int>(std::lround(plot.x + plot.width * 0.45)),
                        static_cast<int>(std::lround(plot.y + plot.height * 0.45)));
    sendWheel(chart, cursor, 120);
    QVERIFY(!chart->viewport().autoRangeX());
    QVERIFY(!chart->viewport().autoRangeY());
    QVERIFY(!chart->viewport().autoRangeRightY());

    chart->resetZoom();
    QApplication::processEvents();
    QVERIFY(chart->viewport().autoRangeX());
    QVERIFY(chart->viewport().autoRangeY());
    QVERIFY(chart->viewport().autoRangeRightY());

    sendWheel(chart, cursor, 120);
    QVERIFY(!chart->viewport().autoRangeRightY());
    QTest::keyClick(&window, Qt::Key_0, Qt::ControlModifier);
    QApplication::processEvents();
    QVERIFY(chart->viewport().autoRangeX());
    QVERIFY(chart->viewport().autoRangeY());
    QVERIFY(chart->viewport().autoRangeRightY());
}

void TestDualYUnits::openAxisDialogTracksRightYZoomAndPan()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();

    auto *chart = qobject_cast<nanovna::FrequencyChart *>(window.chartPane(1));
    QVERIFY(chart != nullptr);
    enableRightY(chart);
    prepareChart(chart);
    QVERIFY(chart->hasRightYAxis());

    window.showAxisSettingsForChart(1, 2);
    QApplication::processEvents();
    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    auto *auto_right = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY"));
    auto *right_min = dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMin"));
    auto *right_max = dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMax"));
    QVERIFY(auto_right != nullptr);
    QVERIFY(right_min != nullptr);
    QVERIFY(right_max != nullptr);
    QVERIFY(auto_right->isChecked());

    const nanovna::PlotRect plot = chart->plotRect();
    const QPoint cursor(static_cast<int>(std::lround(plot.x + plot.width * 0.35)),
                        static_cast<int>(std::lround(plot.y + plot.height * 0.40)));
    sendWheel(chart, cursor, 120);
    QApplication::processEvents();
    QVERIFY(!auto_right->isChecked());
    checkDialogRightY(right_min, right_max, chart);

    const QPoint start(static_cast<int>(std::lround(plot.x + plot.width * 0.55)),
                       static_cast<int>(std::lround(plot.y + plot.height * 0.55)));
    drag(chart, start, QPoint(start.x(), start.y() + 24), Qt::ControlModifier);
    QApplication::processEvents();
    checkDialogRightY(right_min, right_max, chart);

    const QPoint box_end(start.x() + 50, start.y() + 40);
    drag(chart, start, box_end);
    QApplication::processEvents();
    checkDialogRightY(right_min, right_max, chart);
}

void TestDualYUnits::unitSubmenusReplaceToggleUnits()
{
    nanovna::LogMagChart logmag;
    logmag.setChartKind(nanovna::ChartKind::LogMagS11);
    QMenu logmag_menu;
    logmag.fillContextMenu(&logmag_menu);
    QVERIFY(!menuHasText(&logmag_menu, QStringLiteral("Toggle units")));
    QVERIFY(submenuNamed(&logmag_menu, QStringLiteral("X Units")) == nullptr);
    QMenu *logmag_y = submenuNamed(&logmag_menu, QStringLiteral("Y Units"));
    QVERIFY(logmag_y != nullptr);
    QCOMPARE(logmag_y->objectName(), QStringLiteral("chartContextYUnits"));
    QVERIFY(actionNamed(logmag_y, QStringLiteral("dB")) != nullptr);
    QVERIFY(actionNamed(logmag_y, QStringLiteral("Linear (|S|)")) != nullptr);
    checkExclusiveChecked(logmag_y, QStringLiteral("dB"));

    nanovna::PhaseChart phase;
    phase.setChartKind(nanovna::ChartKind::PhaseS11);
    QMenu phase_menu;
    phase.fillContextMenu(&phase_menu);
    QVERIFY(!menuHasText(&phase_menu, QStringLiteral("Toggle units")));
    QVERIFY(actionNamed(&phase_menu, QStringLiteral("Unwrap phase")) != nullptr);
    QVERIFY(submenuNamed(&phase_menu, QStringLiteral("X Units")) == nullptr);
    QMenu *phase_y = submenuNamed(&phase_menu, QStringLiteral("Y Units"));
    QVERIFY(phase_y != nullptr);
    QVERIFY(actionNamed(phase_y, QStringLiteral("Degrees (°)")) != nullptr);
    QVERIFY(actionNamed(phase_y, QStringLiteral("Radians (rad)")) != nullptr);
    checkExclusiveChecked(phase_y, QStringLiteral("Degrees (°)"));

    nanovna::GroupDelayChart delay;
    delay.setChartKind(nanovna::ChartKind::GroupDelayS11);
    QMenu delay_menu;
    delay.fillContextMenu(&delay_menu);
    QVERIFY(!menuHasText(&delay_menu, QStringLiteral("Toggle units")));
    QMenu *delay_y = submenuNamed(&delay_menu, QStringLiteral("Y Units"));
    QVERIFY(delay_y != nullptr);
    QVERIFY(actionNamed(delay_y, QStringLiteral("Seconds (s)")) != nullptr);
    QVERIFY(actionNamed(delay_y, QStringLiteral("Nanoseconds (ns)")) != nullptr);
    QVERIFY(actionNamed(delay_y, QStringLiteral("Picoseconds (ps)")) != nullptr);
    checkExclusiveChecked(delay_y, QStringLiteral("Nanoseconds (ns)"));

    nanovna::TDRChart tdr;
    tdr.setChartKind(nanovna::ChartKind::Tdr);
    QMenu tdr_menu;
    tdr.fillContextMenu(&tdr_menu);
    QVERIFY(!menuHasText(&tdr_menu, QStringLiteral("Toggle units")));
    QVERIFY(!menuHasText(&tdr_menu, QStringLiteral("X: meters")));
    QVERIFY(!menuHasText(&tdr_menu, QStringLiteral("X: feet")));
    QVERIFY(!menuHasText(&tdr_menu, QStringLiteral("X: nanoseconds")));
    QVERIFY(!menuHasText(&tdr_menu, QStringLiteral("Y: impedance Ω")));
    QVERIFY(!menuHasText(&tdr_menu, QStringLiteral("Y: reflection Γ")));
    QMenu *tdr_x = submenuNamed(&tdr_menu, QStringLiteral("X Units"));
    QMenu *tdr_y = submenuNamed(&tdr_menu, QStringLiteral("Y Units"));
    QVERIFY(tdr_x != nullptr);
    QVERIFY(tdr_y != nullptr);
    QCOMPARE(tdr_x->objectName(), QStringLiteral("chartContextXUnits"));
    QVERIFY(actionNamed(tdr_x, QStringLiteral("Meters (m)")) != nullptr);
    QVERIFY(actionNamed(tdr_x, QStringLiteral("Feet (ft)")) != nullptr);
    QVERIFY(actionNamed(tdr_x, QStringLiteral("Nanoseconds (ns)")) != nullptr);
    QVERIFY(actionNamed(tdr_y, QStringLiteral("Impedance (Ω)")) != nullptr);
    QVERIFY(actionNamed(tdr_y, QStringLiteral("Reflection (Γ)")) != nullptr);
    checkExclusiveChecked(tdr_x, QStringLiteral("Meters (m)"));
    checkExclusiveChecked(tdr_y, QStringLiteral("Impedance (Ω)"));

    nanovna::SWRChart swr;
    swr.setChartKind(nanovna::ChartKind::Swr);
    QMenu swr_menu;
    swr.fillContextMenu(&swr_menu);
    QVERIFY(!menuHasText(&swr_menu, QStringLiteral("Toggle units")));
    QVERIFY(submenuNamed(&swr_menu, QStringLiteral("X Units")) == nullptr);
    QVERIFY(submenuNamed(&swr_menu, QStringLiteral("Y Units")) == nullptr);

    nanovna::RealImagChart reim;
    reim.setChartKind(nanovna::ChartKind::RealImagS11);
    QMenu reim_menu;
    reim.fillContextMenu(&reim_menu);
    QVERIFY(submenuNamed(&reim_menu, QStringLiteral("X Units")) == nullptr);
    QVERIFY(submenuNamed(&reim_menu, QStringLiteral("Y Units")) == nullptr);

    nanovna::SmithChart smith;
    smith.setChartKind(nanovna::ChartKind::Smith);
    QMenu smith_menu;
    smith.fillContextMenu(&smith_menu);
    QVERIFY(!menuHasText(&smith_menu, QStringLiteral("Toggle units")));
    QVERIFY(submenuNamed(&smith_menu, QStringLiteral("X Units")) == nullptr);
    QVERIFY(submenuNamed(&smith_menu, QStringLiteral("Y Units")) == nullptr);
}

void TestDualYUnits::triggeringUnitActionsSwitchesChartUnits()
{
    nanovna::LogMagChart logmag;
    logmag.setChartKind(nanovna::ChartKind::LogMagS11);
    logmag.setLiveData(sampleS11());
    QMenu logmag_menu;
    logmag.fillContextMenu(&logmag_menu);
    QAction *linear = actionNamed(&logmag_menu, QStringLiteral("Linear (|S|)"));
    QVERIFY(linear != nullptr);
    linear->trigger();
    QCOMPARE(logmag.unit(), nanovna::LogMagUnit::Linear);
    QCOMPARE(logmag.yAxisTitle(), QStringLiteral("|S|"));
    QVERIFY(logmag.viewport().autoRangeY());

    nanovna::PhaseChart phase;
    phase.setChartKind(nanovna::ChartKind::PhaseS11);
    phase.setLiveData(sampleS11());
    QMenu phase_menu;
    phase.fillContextMenu(&phase_menu);
    QAction *unwrap = actionNamed(&phase_menu, QStringLiteral("Unwrap phase"));
    QVERIFY(unwrap != nullptr);
    unwrap->trigger();
    QVERIFY(phase.unwrap());
    QAction *radians = actionNamed(&phase_menu, QStringLiteral("Radians (rad)"));
    QVERIFY(radians != nullptr);
    radians->trigger();
    QCOMPARE(phase.unit(), nanovna::PhaseUnit::Radians);
    QCOMPARE(phase.yAxisTitle(), QStringLiteral("rad"));
    QVERIFY(phase.unwrap());

    nanovna::GroupDelayChart delay;
    delay.setChartKind(nanovna::ChartKind::GroupDelayS11);
    delay.setLiveData(sampleS11());
    QMenu delay_menu;
    delay.fillContextMenu(&delay_menu);
    QAction *picos = actionNamed(&delay_menu, QStringLiteral("Picoseconds (ps)"));
    QVERIFY(picos != nullptr);
    picos->trigger();
    QCOMPARE(delay.unit(), nanovna::GroupDelayUnit::Picoseconds);
    QCOMPARE(delay.yAxisTitle(), QStringLiteral("ps"));

    nanovna::TDRChart tdr;
    tdr.setChartKind(nanovna::ChartKind::Tdr);
    tdr.setLiveData(sampleS11());
    QMenu tdr_menu;
    tdr.fillContextMenu(&tdr_menu);
    QAction *feet = actionNamed(&tdr_menu, QStringLiteral("Feet (ft)"));
    QAction *gamma = actionNamed(&tdr_menu, QStringLiteral("Reflection (Γ)"));
    QVERIFY(feet != nullptr);
    QVERIFY(gamma != nullptr);
    feet->trigger();
    QCOMPARE(tdr.xUnit(), nanovna::TdrXUnit::Feet);
    QCOMPARE(tdr.xAxisTitle(), QStringLiteral("Length (ft)"));
    gamma->trigger();
    QCOMPARE(tdr.yUnit(), nanovna::TdrYUnit::ReflectionGamma);
    QCOMPARE(tdr.yAxisTitle(), QStringLiteral("Γ"));
    QVERIFY(tdr.viewport().autoRangeX());
    QVERIFY(tdr.viewport().autoRangeY());
}

void TestDualYUnits::unitChangeRefreshesDialogHoverAndKeepsSameUnitZoom()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();

    auto *logmag = qobject_cast<nanovna::LogMagChart *>(window.chartPane(1));
    QVERIFY(logmag != nullptr);
    prepareChart(logmag);
    QVERIFY(hoverAnyTrace(logmag));
    const QString db_hover = logmag->currentHover().text;
    QVERIFY(db_hover.contains(QStringLiteral("dB")));

    window.showAxisSettingsForChart(1, 1);
    QApplication::processEvents();
    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    auto *auto_y = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"));
    auto *ymin = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin"));
    auto *ymax = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMax"));
    QVERIFY(auto_y != nullptr);
    QVERIFY(ymin != nullptr);
    QVERIFY(ymax != nullptr);
    const double db_ymin = logmag->viewport().yMin();
    const double db_ymax = logmag->viewport().yMax();
    QVERIFY(db_ymax < 0.0);

    QMenu logmag_menu;
    logmag->fillContextMenu(&logmag_menu);
    QAction *linear = actionNamed(&logmag_menu, QStringLiteral("Linear (|S|)"));
    QVERIFY(linear != nullptr);
    linear->trigger();
    QApplication::processEvents();

    QCOMPARE(logmag->unit(), nanovna::LogMagUnit::Linear);
    QVERIFY(logmag->viewport().autoRangeY());
    QVERIFY(logmag->viewport().yMax() < 10.0);
    QVERIFY(logmag->viewport().yMin() != db_ymin || logmag->viewport().yMax() != db_ymax);
    QVERIFY(auto_y->isChecked());
    checkDialogLeftY(ymin, ymax, logmag);
    QVERIFY(hoverAnyTrace(logmag));
    const QString linear_hover = logmag->currentHover().text;
    QVERIFY(linear_hover.contains(QStringLiteral("|S|")));
    QVERIFY(!linear_hover.contains(QStringLiteral("dB")));
    QVERIFY(linear_hover != db_hover);

    auto_y->setChecked(false);
    QApplication::processEvents();
    QVERIFY(!logmag->viewport().autoRangeY());
    QVERIFY(logmag->viewport().yMax() < 10.0);
    checkDialogLeftY(ymin, ymax, logmag);

    auto_y->setChecked(true);
    QApplication::processEvents();
    const nanovna::PlotRect plot = logmag->plotRect();
    const QPoint cursor(static_cast<int>(std::lround(plot.x + plot.width * 0.45)),
                        static_cast<int>(std::lround(plot.y + plot.height * 0.45)));
    sendWheel(logmag, cursor, 120);
    QVERIFY(!logmag->viewport().autoRangeY());
    const double zoomed_span = logmag->viewport().ySpan();
    logmag->setUnit(nanovna::LogMagUnit::Linear);
    QApplication::processEvents();
    QCOMPARE(logmag->viewport().ySpan(), zoomed_span);
    QVERIFY(!logmag->viewport().autoRangeY());

    window.setChartPaneKind(3, nanovna::ChartKind::Tdr);
    QApplication::processEvents();
    auto *tdr = qobject_cast<nanovna::TDRChart *>(window.chartPane(3));
    QVERIFY(tdr != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();
    prepareChart(tdr);
    QVERIFY(hoverAnyTrace(tdr));
    const QString ohm_hover = tdr->currentHover().text;
    QVERIFY(ohm_hover.contains(QStringLiteral("Ω")));

    window.showAxisSettingsForChart(3, 1);
    QApplication::processEvents();
    dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    auto_y = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"));
    ymin = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin"));
    ymax = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMax"));
    QVERIFY(auto_y != nullptr);
    QVERIFY(ymin != nullptr);
    QVERIFY(ymax != nullptr);
    const double ohm_ymin = tdr->viewport().yMin();
    const double ohm_ymax = tdr->viewport().yMax();

    QMenu tdr_menu;
    tdr->fillContextMenu(&tdr_menu);
    QAction *gamma = actionNamed(&tdr_menu, QStringLiteral("Reflection (Γ)"));
    QVERIFY(gamma != nullptr);
    gamma->trigger();
    QApplication::processEvents();

    QCOMPARE(tdr->yUnit(), nanovna::TdrYUnit::ReflectionGamma);
    QVERIFY(tdr->viewport().autoRangeY());
    QVERIFY(tdr->viewport().yMin() != ohm_ymin || tdr->viewport().yMax() != ohm_ymax);
    QVERIFY(tdr->viewport().yMax() < 5.0);
    QVERIFY(auto_y->isChecked());
    checkDialogLeftY(ymin, ymax, tdr);
    QVERIFY(hoverAnyTrace(tdr));
    const QString gamma_hover = tdr->currentHover().text;
    QVERIFY(gamma_hover.contains(QStringLiteral("Γ")));
    QVERIFY(!gamma_hover.contains(QStringLiteral("Ω")));
    QVERIFY(gamma_hover != ohm_hover);

    auto_y->setChecked(false);
    QApplication::processEvents();
    QVERIFY(!tdr->viewport().autoRangeY());
    QVERIFY(tdr->viewport().yMax() < 5.0);
    checkDialogLeftY(ymin, ymax, tdr);
}

QTEST_MAIN(TestDualYUnits)
#include "test_dual_y_units.moc"
