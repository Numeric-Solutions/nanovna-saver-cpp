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

#include "session/SessionSettings.hpp"
#include "session/VnaController.hpp"
#include "ui/charts/FrequencyChart.hpp"
#include "ui/charts/LogMagChart.hpp"
#include "ui/charts/RealImagChart.hpp"
#include "ui/charts/SmithChart.hpp"
#include "ui/dialogs/AxisSettingsDialog.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "ui/main_window.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QSettings>
#include <QStandardPaths>
#include <QTabWidget>
#include <QtTest>

#include <cmath>
#include <vector>

class TestOverlayUi : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void frequencyChartContextMenuHasOverlayActions();
    void overlayAutoAxisAndMissingS21StaySafe();
    void realImagChartFitsBothCurvesAndReadout();
    void smithOverlayToggleAndOnePortSafety();
    void rightYDoubleClickSelectsRightYTab();
    void rightYDialogCancelAndResetZoom();
    void sessionSettingsRoundTripAndCorruptFallback();
    void popOutPreservesOverlayAndRightY();
    void traceStyleDialogHasOverlayTab();
};

namespace {

std::vector<nanovna::Datapoint> sampleS11()
{
    return {
        {1000000, 0.8, -0.1},
        {2000000, 0.2, 0.3},
        {3000000, 0.4, -0.2},
    };
}

std::vector<nanovna::Datapoint> sampleS21()
{
    return {
        {1000000, 0.15, 0.05},
        {2000000, 0.7, -0.25},
        {3000000, 0.35, 0.4},
    };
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

void prepareChart(nanovna::ChartWidget *chart)
{
    chart->resize(520, 340);
    chart->show();
    QApplication::processEvents();
}

}  // namespace

void TestOverlayUi::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication::setOrganizationName(QStringLiteral("nanovna-saver-cpp-tests"));
    QApplication::setApplicationName(QStringLiteral("test_overlay_ui"));
    QSettings settings;
    settings.clear();
}

void TestOverlayUi::frequencyChartContextMenuHasOverlayActions()
{
    nanovna::LogMagChart chart;
    chart.setChartKind(nanovna::ChartKind::LogMagS11);
    QMenu menu;
    chart.fillContextMenu(&menu);
    QVERIFY(actionNamed(&menu, QStringLiteral("Overlay Signal")) != nullptr
            || menu.actions().size() > 0);
    bool found_signal = false;
    bool found_axis = false;
    for (QAction *action : menu.actions()) {
        if (action->menu() != nullptr && action->text() == QStringLiteral("Overlay Signal")) {
            found_signal = true;
            QVERIFY(actionNamed(action->menu(), QStringLiteral("S21 LogMag")) != nullptr);
            QVERIFY(actionNamed(action->menu(), QStringLiteral("None")) != nullptr);
        }
        if (action->menu() != nullptr && action->text() == QStringLiteral("Overlay Axis")) {
            found_axis = true;
            QVERIFY(actionNamed(action->menu(), QStringLiteral("Auto (Match Units)")) != nullptr);
            QVERIFY(actionNamed(action->menu(), QStringLiteral("Right Y-Axis")) != nullptr);
        }
    }
    QVERIFY(found_signal);
    QVERIFY(found_axis);
}

void TestOverlayUi::overlayAutoAxisAndMissingS21StaySafe()
{
    nanovna::LogMagChart chart;
    chart.setChartKind(nanovna::ChartKind::LogMagS11);
    chart.setPortSweeps(sampleS11(), sampleS21(), {}, {});
    chart.setLiveData(sampleS11());
    chart.setOverlaySignal(nanovna::OverlaySignal::S21LogMag);
    QCOMPARE(chart.resolvedOverlayAxis(), nanovna::ResolvedOverlayAxis::LeftY);
    QVERIFY(!chart.hasRightYAxis());
    const double left_span = chart.viewport().ySpan();
    QVERIFY(left_span > 0.0);

    chart.setOverlaySignal(nanovna::OverlaySignal::S11Phase);
    QCOMPARE(chart.resolvedOverlayAxis(), nanovna::ResolvedOverlayAxis::RightY);
    QVERIFY(chart.hasRightYAxis());

    chart.setOverlayAxis(nanovna::OverlayAxis::LeftY);
    QCOMPARE(chart.resolvedOverlayAxis(), nanovna::ResolvedOverlayAxis::LeftY);

    nanovna::LogMagChart one_port;
    one_port.setChartKind(nanovna::ChartKind::LogMagS11);
    one_port.setPortSweeps(sampleS11(), {}, {}, {});
    one_port.setLiveData(sampleS11());
    one_port.setOverlaySignal(nanovna::OverlaySignal::S21LogMag);
    QVERIFY(!one_port.hasRightYAxis());
    QVERIFY(one_port.overlaySeries().empty());
    QVERIFY(std::isfinite(one_port.viewport().yMin()));
    QVERIFY(std::isfinite(one_port.viewport().yMax()));
}

void TestOverlayUi::realImagChartFitsBothCurvesAndReadout()
{
    nanovna::RealImagChart chart;
    chart.setChartKind(nanovna::ChartKind::RealImagS11);
    chart.resize(520, 340);
    chart.setLiveData(sampleS11());
    chart.setReferenceData(sampleS11());
    QVERIFY2(chart.viewport().yMin() <= -0.19,
             qPrintable(QStringLiteral("yMin=%1 yMax=%2").arg(chart.viewport().yMin()).arg(chart.viewport().yMax())));
    QVERIFY(chart.viewport().yMax() >= 0.79);

    const nanovna::PlotRect plot = chart.plotRect();
    const nanovna::HoverHit hit = chart.currentHover();
    static_cast<void>(hit);
    chart.refreshHoverFromCursor();
    const QPointF pos(plot.x + plot.width * 0.5, plot.y + plot.height * 0.5);
    QMouseEvent move(QEvent::MouseMove, pos, chart.mapToGlobal(pos), Qt::NoButton, Qt::NoButton,
                     Qt::NoModifier);
    QApplication::sendEvent(&chart, &move);
    const QString text = chart.currentHover().text;
    if (chart.currentHover().valid) {
        QVERIFY(text.contains(QStringLiteral("Re")));
        QVERIFY(text.contains(QStringLiteral("Im")));
    }

    nanovna::RealImagChart s21;
    s21.setChartKind(nanovna::ChartKind::RealImagS21);
    s21.setLiveData({});
    QVERIFY(std::isfinite(s21.viewport().yMin()) || s21.viewport().ySpan() > 0.0);
}

void TestOverlayUi::smithOverlayToggleAndOnePortSafety()
{
    nanovna::SmithChart chart;
    chart.setPortSweeps(sampleS11(), sampleS21(), {}, {});
    chart.setLiveData(sampleS11());
    chart.setOverlayS21(true);
    QVERIFY(chart.overlayS21());
    QCOMPARE(chart.overlaySettings().smith_overlay_s21, true);

    QMenu menu;
    chart.fillContextMenu(&menu);
    QAction *overlay = actionNamed(&menu, QStringLiteral("Overlay S21"));
    QVERIFY(overlay != nullptr);
    QVERIFY(overlay->isCheckable());

    nanovna::SmithChart one_port;
    one_port.setPortSweeps(sampleS11(), {}, {}, {});
    one_port.setLiveData(sampleS11());
    one_port.setOverlayS21(true);
    QVERIFY(one_port.overlayS21());
    one_port.refreshHoverFromCursor();
}

void TestOverlayUi::rightYDoubleClickSelectsRightYTab()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    chart->setPortSweeps(sampleS11(), sampleS21(), {}, {});
    chart->setLiveData(sampleS11());
    nanovna::PaneOverlaySettings overlay;
    overlay.signal = nanovna::OverlaySignal::S11Phase;
    overlay.axis = nanovna::OverlayAxis::RightY;
    chart->setOverlaySettings(overlay);
    prepareChart(chart);
    QVERIFY(chart->hasRightYAxis());

    const nanovna::PlotRect plot = chart->plotRect();
    const QPoint pos(static_cast<int>(plot.x + plot.width + 8.0),
                     static_cast<int>(plot.y + plot.height * 0.5));
    QTest::mouseDClick(chart, Qt::LeftButton, Qt::NoModifier, pos);
    QApplication::processEvents();

    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    QVERIFY(dialog->isVisible());
    QCOMPARE(dialog->currentTab(), 2);
    QVERIFY(chart->viewport().autoRangeRightY());
}

void TestOverlayUi::rightYDialogCancelAndResetZoom()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    chart->setPortSweeps(sampleS11(), sampleS21(), {}, {});
    chart->setLiveData(sampleS11());
    nanovna::PaneOverlaySettings overlay;
    overlay.signal = nanovna::OverlaySignal::S11Swr;
    overlay.axis = nanovna::OverlayAxis::RightY;
    chart->setOverlaySettings(overlay);
    prepareChart(chart);

    window.showAxisSettingsForChart(1, 2);
    QApplication::processEvents();
    nanovna::AxisSettingsDialog *dialog = window.axisSettingsDialog();
    QVERIFY(dialog != nullptr);
    QCOMPARE(dialog->currentTab(), 2);

    auto *auto_right = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY"));
    auto *right_min = dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMin"));
    auto *right_max = dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMax"));
    QVERIFY(auto_right != nullptr);
    QVERIFY(right_min != nullptr);
    QVERIFY(right_max != nullptr);
    auto_right->setChecked(false);
    right_min->setText(QStringLiteral("1.0"));
    right_max->setText(QStringLiteral("3.0"));
    QTest::keyClick(right_max, Qt::Key_Return);
    QApplication::processEvents();
    dialog->revertAndReject();
    QApplication::processEvents();
    QVERIFY(chart->viewport().autoRangeRightY());

    nanovna::ChartAxisRange range = chart->cartesianAxisRange();
    range.autoRangeRightY = false;
    range.rightYMin = 1.2;
    range.rightYMax = 2.4;
    range.hasRightY = true;
    chart->applyCartesianAxisRange(range);
    QVERIFY(!chart->viewport().autoRangeRightY());
    chart->resetZoom();
    QVERIFY(chart->viewport().autoRangeRightY());
}

void TestOverlayUi::sessionSettingsRoundTripAndCorruptFallback()
{
    QSettings settings;
    settings.clear();
    std::array<nanovna::PaneOverlaySettings, 4> panes{};
    panes[1].signal = nanovna::OverlaySignal::S21Phase;
    panes[1].axis = nanovna::OverlayAxis::RightY;
    panes[0].smith_overlay_s21 = true;
    nanovna::savePaneOverlaySettings(settings, panes);
    const auto loaded = nanovna::loadPaneOverlaySettings(settings);
    QCOMPARE(loaded[1].signal, nanovna::OverlaySignal::S21Phase);
    QCOMPARE(loaded[1].axis, nanovna::OverlayAxis::RightY);
    QVERIFY(loaded[0].smith_overlay_s21);

    settings.setValue(QStringLiteral("overlay/pane1/signal"), 99);
    settings.setValue(QStringLiteral("overlay/pane1/axis"), QStringLiteral("nope"));
    settings.setValue(QStringLiteral("overlay/pane0/smithS21"), QStringLiteral("maybe"));
    const auto corrupt = nanovna::loadPaneOverlaySettings(settings);
    QCOMPARE(corrupt[1].signal, nanovna::OverlaySignal::None);
    QCOMPARE(corrupt[1].axis, nanovna::OverlayAxis::AutoMatchUnits);
    QVERIFY(!corrupt[0].smith_overlay_s21);

    nanovna::TraceStyleSet styles = nanovna::defaultTraceStyles(nanovna::ChartThemeMode::Dark);
    styles.overlay.lineWidth = 3.5;
    styles.overlay.lineStyle = nanovna::LineStyle::Dashed;
    nanovna::saveTraceStyles(settings, styles);
    const nanovna::TraceStyleSet loaded_styles =
        nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark);
    QCOMPARE(loaded_styles.overlay.lineWidth, 3.5);
    QCOMPARE(loaded_styles.overlay.lineStyle, nanovna::LineStyle::Dashed);

    settings.setValue(QStringLiteral("trace/overlay/lineWidth"), QStringLiteral("NaN-bad"));
    settings.setValue(QStringLiteral("trace/overlay/lineColor"), QStringLiteral("not-a-color"));
    const nanovna::TraceStyleSet fallback =
        nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark);
    QCOMPARE(fallback.overlay.lineColor,
             nanovna::defaultOverlayTraceStyle(nanovna::ChartThemeMode::Dark).lineColor);
}

void TestOverlayUi::popOutPreservesOverlayAndRightY()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = firstCartesian(window);
    QVERIFY(chart != nullptr);
    const int index = 1;
    chart = window.chartPane(index);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    chart->setPortSweeps(sampleS11(), sampleS21(), {}, {});
    chart->setLiveData(sampleS11());
    nanovna::PaneOverlaySettings overlay;
    overlay.signal = nanovna::OverlaySignal::S11Phase;
    overlay.axis = nanovna::OverlayAxis::RightY;
    chart->setOverlaySettings(overlay);
    QVERIFY(chart->hasRightYAxis());

    window.popOutChartPane(index);
    QApplication::processEvents();
    QVERIFY(window.isChartPanePoppedOut(index));
    nanovna::ChartWidget *popped = window.chartPane(index);
    QVERIFY(popped != nullptr);
    QCOMPARE(popped->overlaySettings().signal, nanovna::OverlaySignal::S11Phase);
    QVERIFY(popped->hasRightYAxis());

    window.dockChartPane(index);
    QApplication::processEvents();
    nanovna::ChartWidget *docked = window.chartPane(index);
    QVERIFY(docked != nullptr);
    QCOMPARE(docked->overlaySettings().signal, nanovna::OverlaySignal::S11Phase);
    QVERIFY(docked->hasRightYAxis());
}

void TestOverlayUi::traceStyleDialogHasOverlayTab()
{
    nanovna::TraceStyleDialog dialog(nanovna::defaultTraceStyles(nanovna::ChartThemeMode::Dark),
                                     nanovna::ChartThemeMode::Dark);
    auto *tabs = dialog.findChild<QTabWidget *>(QStringLiteral("traceStyleTabs"));
    QVERIFY(tabs != nullptr);
    QCOMPARE(tabs->count(), 3);
    QCOMPARE(tabs->tabText(2), QStringLiteral("Overlay / Secondary Trace"));
}

QTEST_MAIN(TestOverlayUi)
#include "test_overlay_ui.moc"
