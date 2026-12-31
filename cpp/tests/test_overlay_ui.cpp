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

#include "scenario_settings.hpp"
#include "typing_scenario.hpp"
#include "session/SessionSettings.hpp"
#include "session/VnaController.hpp"
#include "ui/charts/FrequencyChart.hpp"
#include "ui/charts/LogMagChart.hpp"
#include "ui/charts/PhaseChart.hpp"
#include "ui/charts/RealImagChart.hpp"
#include "ui/charts/SWRChart.hpp"
#include "ui/charts/SmithChart.hpp"
#include "core/Formatting.hpp"
#include "ui/charts/SmithGridMath.hpp"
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
#include <QListWidget>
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
    void traceStyleDialogHasOverlayTrace();
    void smithHoverUsesNearestTraceAndCorrectLabels();
    void hiddenSmithTraceOmitsS11Readout();
    void emptyPrimaryLeftOverlayDoesNotGrowRange();
    void reImOverlayUsesDistinctColorAndLegendData();
    void hoverSnapsImAndLeftOverlay();
    void changingOverlaySignalResetsManualRightY();
    void overlayChangeKeepsAxisDialogCancelSnapshot();
    void smithTogglePreservesCartesianOverlay();
    void flatRightYUsesMinimumSpan();
    void swrAndPhaseKeepDefaultLeftYWithOverlays();
    void cancelAfterOverlaySignalChangeKeepsNewRightY();
    void rightYJmpDragPullsData();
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
    nanovna::scenario::isolateProcessSettings(QStringLiteral("test_overlay_ui"));
}

void TestOverlayUi::frequencyChartContextMenuHasOverlayActions()
{
    nanovna::LogMagChart chart;
    chart.setChartKind(nanovna::ChartKind::LogMagS11);
    QMenu menu;
    chart.fillContextMenu(&menu);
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
    QVERIFY(chart.viewport().yMin() < -0.2);
    QVERIFY(chart.viewport().yMax() > 0.8);

    prepareChart(&chart);
    const nanovna::ChartPoint im = chart.secondarySeries().front();
    const nanovna::PixelPoint pixel = chart.viewport().dataToPixel(im.x, im.y);
    QTest::mouseMove(&chart, QPoint(static_cast<int>(std::lround(pixel.x)),
                                   static_cast<int>(std::lround(pixel.y))));
    QApplication::processEvents();
    QVERIFY(chart.currentHover().valid);
    QVERIFY(chart.currentHover().text.contains(QStringLiteral("Re")));
    QVERIFY(chart.currentHover().text.contains(QStringLiteral("Im")));

    nanovna::RealImagChart s21;
    s21.setChartKind(nanovna::ChartKind::RealImagS21);
    s21.setLiveData({});
    QVERIFY(std::isfinite(s21.viewport().yMin()));
    QVERIFY(std::isfinite(s21.viewport().yMax()));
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
    QVERIFY2(nanovna::scenario::typeLineEditKeys(right_min, QStringLiteral("1.0"),
                                                 QStringLiteral("axisRightYMin"),
                                                 nanovna::scenario::TypingCommit::None)
                 .isEmpty(),
             "axisRightYMin did not take 1.0");
    QVERIFY2(nanovna::scenario::typeLineEditKeys(right_max, QStringLiteral("3.0"),
                                                 QStringLiteral("axisRightYMax"),
                                                 nanovna::scenario::TypingCommit::None)
                 .isEmpty(),
             "axisRightYMax did not take 3.0");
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

void TestOverlayUi::traceStyleDialogHasOverlayTrace()
{
    nanovna::TraceStyleDialog dialog(nanovna::defaultTraceStyles(nanovna::ChartThemeMode::Dark),
                                     nanovna::ChartThemeMode::Dark);
    auto *list = dialog.findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    QVERIFY(list != nullptr);
    QCOMPARE(list->count(), 4);
    QCOMPARE(list->item(1)->text(), QStringLiteral("Secondary / Overlay Trace"));
    QCOMPARE(list->item(2)->text(), QStringLiteral("3rd Trace (Overlay on Re/Im)"));
}

void TestOverlayUi::smithHoverUsesNearestTraceAndCorrectLabels()
{
    nanovna::SmithChart chart;
    chart.setPortSweeps(sampleS11(), sampleS21(), {}, {});
    chart.setLiveData(sampleS11());
    chart.setOverlayS21(true);
    prepareChart(&chart);

    const nanovna::PlotRect plot = chart.plotRect();
    nanovna::SmithView view;
    view.center_x = plot.x + plot.width * 0.5;
    view.center_y = plot.y + plot.height * 0.5;
    view.radius_px = 0.46 * std::min(plot.width, plot.height);
    const nanovna::PixelPoint s21_pixel = nanovna::gammaToPixel(sampleS21().front().z(), view);
    QTest::mouseMove(&chart, QPoint(static_cast<int>(std::lround(s21_pixel.x)),
                                   static_cast<int>(std::lround(s21_pixel.y))));
    QApplication::processEvents();
    QVERIFY(chart.currentHover().valid);
    const QString text = chart.currentHover().text;
    QVERIFY(text.contains(QStringLiteral("S11 Γ")));
    QVERIFY(text.contains(QStringLiteral("S21 Γ")));
    QVERIFY(text.contains(QStringLiteral("VSWR")));
    const nanovna::Datapoint s11 = sampleS11().front();
    QCOMPARE(chart.currentHover().freq_hz, s11.freq_hz);
    QVERIFY(text.contains(nanovna::formatMagnitude(std::abs(s11.z()))));
    QVERIFY(text.contains(nanovna::formatMagnitude(std::abs(sampleS21().front().z()))));
}

void TestOverlayUi::hiddenSmithTraceOmitsS11Readout()
{
    nanovna::SmithChart chart;
    chart.setPortSweeps(sampleS11(), sampleS21(), {}, {});
    chart.setLiveData(sampleS11());
    chart.setOverlayS21(true);
    chart.setTraceStyles(nanovna::defaultTraceStyles(nanovna::ChartThemeMode::Dark));
    prepareChart(&chart);

    const nanovna::PlotRect plot = chart.plotRect();
    nanovna::SmithView view;
    view.center_x = plot.x + plot.width * 0.5;
    view.center_y = plot.y + plot.height * 0.5;
    view.radius_px = 0.46 * std::min(plot.width, plot.height);
    const nanovna::PixelPoint s21_pixel = nanovna::gammaToPixel(sampleS21().front().z(), view);
    QTest::mouseMove(&chart, QPoint(static_cast<int>(std::lround(s21_pixel.x)),
                                   static_cast<int>(std::lround(s21_pixel.y))));
    QApplication::processEvents();
    QVERIFY(chart.currentHover().valid);
    QVERIFY(chart.currentHover().text.contains(QStringLiteral("S11 Γ")));
    QVERIFY(chart.currentHover().text.contains(QStringLiteral("VSWR")));

    nanovna::TraceStyleSet hidden = chart.traceStyles();
    hidden.primary.hidden = true;
    chart.setTraceStyles(hidden);
    QApplication::processEvents();
    QVERIFY(!chart.currentHover().valid || !chart.currentHover().text.contains(QStringLiteral("S11")));

    QTest::mouseMove(&chart, QPoint(static_cast<int>(std::lround(s21_pixel.x)),
                                   static_cast<int>(std::lround(s21_pixel.y))));
    QApplication::processEvents();
    QVERIFY(chart.currentHover().valid);
    QVERIFY(!chart.currentHover().text.contains(QStringLiteral("S11")));
    QVERIFY(!chart.currentHover().text.contains(QStringLiteral("VSWR")));
    QVERIFY(!chart.currentHover().text.contains(QStringLiteral(" RL ")));
    QVERIFY(chart.currentHover().text.contains(QStringLiteral("S21 Γ")));
}

void TestOverlayUi::emptyPrimaryLeftOverlayDoesNotGrowRange()
{
    nanovna::LogMagChart chart;
    chart.setChartKind(nanovna::ChartKind::LogMagS21);
    chart.setPortSweeps(sampleS11(), {}, {}, {});
    chart.setLiveData({});
    nanovna::PaneOverlaySettings overlay;
    overlay.signal = nanovna::OverlaySignal::S11LogMag;
    overlay.axis = nanovna::OverlayAxis::LeftY;
    chart.setOverlaySettings(overlay);
    QVERIFY(!chart.overlaySeries().empty());
    const double first_span = chart.viewport().ySpan();
    const double first_xmin = chart.viewport().xMin();
    QVERIFY(first_span > 0.0);
    QVERIFY(chart.viewport().xMax() > first_xmin);
    for (int i = 0; i < 5; ++i) {
        chart.setPortSweeps(sampleS11(), {}, {}, {});
        chart.setLiveData({});
        chart.setReferenceData({});
    }
    QCOMPARE(chart.viewport().ySpan(), first_span);
    QVERIFY(std::isfinite(chart.viewport().yMin()));
    QVERIFY(std::isfinite(chart.viewport().yMax()));
}

void TestOverlayUi::reImOverlayUsesDistinctColorAndLegendData()
{
    nanovna::RealImagChart chart;
    chart.setChartKind(nanovna::ChartKind::RealImagS11);
    chart.setTheme(nanovna::ChartTheme::dark());
    chart.setTraceStyles(nanovna::defaultTraceStyles(nanovna::ChartThemeMode::Dark));
    chart.setPortSweeps(sampleS11(), sampleS21(), {}, {});
    chart.setLiveData(sampleS11());
    chart.setOverlaySignal(nanovna::OverlaySignal::S21LogMag);
    QVERIFY(!chart.overlaySeries().empty());
    QVERIFY(!chart.secondarySeries().empty());
    QCOMPARE(chart.resolvedOverlayStyle().lineColor, QColor(0x57, 0xe3, 0x89));
    QCOMPARE(chart.resolvedOverlayStyle().lineColor, chart.traceStyles().tertiary.lineColor);
    QVERIFY(chart.resolvedOverlayStyle().lineColor != chart.traceStyles().overlay.lineColor);
    QVERIFY(chart.resolvedOverlayStyle().lineColor != chart.traceStyles().primary.lineColor);
}

void TestOverlayUi::hoverSnapsImAndLeftOverlay()
{
    nanovna::RealImagChart reim;
    reim.setChartKind(nanovna::ChartKind::RealImagS11);
    reim.setLiveData(sampleS11());
    prepareChart(&reim);
    const nanovna::ChartPoint im = reim.secondarySeries()[1];
    const nanovna::PixelPoint im_pixel = reim.viewport().dataToPixel(im.x, im.y);
    QTest::mouseMove(&reim, QPoint(static_cast<int>(std::lround(im_pixel.x)),
                                   static_cast<int>(std::lround(im_pixel.y))));
    QApplication::processEvents();
    QVERIFY(reim.currentHover().valid);
    QCOMPARE(reim.currentHover().index, 1);

    nanovna::LogMagChart logmag;
    logmag.setChartKind(nanovna::ChartKind::LogMagS11);
    logmag.setPortSweeps(sampleS11(), sampleS21(), {}, {});
    logmag.setLiveData(sampleS11());
    logmag.setOverlaySignal(nanovna::OverlaySignal::S21LogMag);
    QCOMPARE(logmag.resolvedOverlayAxis(), nanovna::ResolvedOverlayAxis::LeftY);
    prepareChart(&logmag);
    const nanovna::ChartPoint overlay = logmag.overlaySeries()[1];
    const nanovna::PixelPoint overlay_pixel = logmag.viewport().dataToPixel(overlay.x, overlay.y);
    QTest::mouseMove(&logmag, QPoint(static_cast<int>(std::lround(overlay_pixel.x)),
                                     static_cast<int>(std::lround(overlay_pixel.y))));
    QApplication::processEvents();
    QVERIFY(logmag.currentHover().valid);
    QCOMPARE(logmag.currentHover().index, 1);
}

void TestOverlayUi::changingOverlaySignalResetsManualRightY()
{
    nanovna::LogMagChart chart;
    chart.setChartKind(nanovna::ChartKind::LogMagS11);
    chart.setPortSweeps(sampleS11(), sampleS21(), {}, {});
    chart.setLiveData(sampleS11());
    chart.setOverlaySignal(nanovna::OverlaySignal::S11Phase);
    QVERIFY(chart.hasRightYAxis());
    nanovna::ChartAxisRange range = chart.cartesianAxisRange();
    range.autoRangeRightY = false;
    range.rightYMin = -10.0;
    range.rightYMax = 10.0;
    range.hasRightY = true;
    chart.applyCartesianAxisRange(range);
    QVERIFY(!chart.viewport().autoRangeRightY());
    chart.setOverlaySignal(nanovna::OverlaySignal::S11Swr);
    QVERIFY(chart.viewport().autoRangeRightY());
}

void TestOverlayUi::overlayChangeKeepsAxisDialogCancelSnapshot()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    prepareChart(chart);
    chart->setPortSweeps(sampleS11(), sampleS21(), {}, {});
    chart->setLiveData(sampleS11());
    const double original_ymin = chart->viewport().yMin();
    const double original_ymax = chart->viewport().yMax();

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
    auto_y->setChecked(false);
    QVERIFY2(nanovna::scenario::typeLineEditKeys(ymin, QStringLiteral("-45.5"), QStringLiteral("axisYMin"),
                                                 nanovna::scenario::TypingCommit::None)
                 .isEmpty(),
             "axisYMin did not take -45.5");
    QVERIFY2(nanovna::scenario::typeLineEditKeys(ymax, QStringLiteral("12.5"), QStringLiteral("axisYMax"),
                                                 nanovna::scenario::TypingCommit::None)
                 .isEmpty(),
             "axisYMax did not take 12.5");
    QApplication::processEvents();
    QCOMPARE(chart->viewport().yMin(), -45.5);

    nanovna::PaneOverlaySettings overlay;
    overlay.signal = nanovna::OverlaySignal::S11Phase;
    overlay.axis = nanovna::OverlayAxis::RightY;
    chart->setOverlaySettings(overlay);
    QApplication::processEvents();
    dialog->revertAndReject();
    QApplication::processEvents();
    QCOMPARE(chart->viewport().yMin(), original_ymin);
    QCOMPARE(chart->viewport().yMax(), original_ymax);
}

void TestOverlayUi::smithTogglePreservesCartesianOverlay()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    window.setChartPaneKind(1, nanovna::ChartKind::LogMagS11);
    QApplication::processEvents();
    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    nanovna::PaneOverlaySettings overlay;
    overlay.signal = nanovna::OverlaySignal::S21LogMag;
    overlay.axis = nanovna::OverlayAxis::LeftY;
    chart->setOverlaySettings(overlay);
    QCOMPARE(chart->overlaySettings().signal, nanovna::OverlaySignal::S21LogMag);

    window.setChartPaneKind(1, nanovna::ChartKind::Smith);
    QApplication::processEvents();
    nanovna::ChartWidget *smith = window.chartPane(1);
    QVERIFY(smith != nullptr);
    smith->setOverlaySettings([&]() {
        nanovna::PaneOverlaySettings next = smith->overlaySettings();
        next.smith_overlay_s21 = true;
        return next;
    }());
    QVERIFY(smith->overlaySettings().smith_overlay_s21);
    QCOMPARE(smith->overlaySettings().signal, nanovna::OverlaySignal::S21LogMag);

    window.setChartPaneKind(1, nanovna::ChartKind::LogMagS11);
    QApplication::processEvents();
    nanovna::ChartWidget *restored = window.chartPane(1);
    QVERIFY(restored != nullptr);
    QCOMPARE(restored->overlaySettings().signal, nanovna::OverlaySignal::S21LogMag);
    QCOMPARE(restored->overlaySettings().axis, nanovna::OverlayAxis::LeftY);
}

void TestOverlayUi::flatRightYUsesMinimumSpan()
{
    nanovna::LogMagChart chart;
    chart.setChartKind(nanovna::ChartKind::LogMagS11);
    const std::vector<nanovna::Datapoint> flat{
        {1000000, 0.5, 0.0},
        {2000000, 0.5, 0.0},
        {3000000, 0.5, 0.0},
    };
    chart.setPortSweeps(flat, sampleS21(), {}, {});
    chart.setLiveData(flat);
    chart.setOverlaySignal(nanovna::OverlaySignal::S11Phase);
    QVERIFY(chart.hasRightYAxis());
    QVERIFY(chart.viewport().rightYMax() - chart.viewport().rightYMin() >= 10.0);
}

void TestOverlayUi::swrAndPhaseKeepDefaultLeftYWithOverlays()
{
    const std::vector<nanovna::Datapoint> matched{
        {1000000, 0.05, 0.0},
        {2000000, 0.04, 0.01},
        {3000000, 0.03, -0.01},
    };

    nanovna::SWRChart swr;
    swr.setChartKind(nanovna::ChartKind::Swr);
    swr.setPortSweeps(matched, sampleS21(), {}, {});
    swr.setLiveData(matched);
    swr.setOverlaySignal(nanovna::OverlaySignal::S11LogMag);
    QCOMPARE(swr.resolvedOverlayAxis(), nanovna::ResolvedOverlayAxis::RightY);
    QVERIFY(swr.viewport().yMin() <= 1.0);
    QVERIFY(swr.viewport().yMax() >= 3.0);
    QVERIFY(swr.viewport().yMax() <= 25.0);

    swr.setOverlaySignal(nanovna::OverlaySignal::S11Swr);
    swr.setOverlayAxis(nanovna::OverlayAxis::LeftY);
    QCOMPARE(swr.resolvedOverlayAxis(), nanovna::ResolvedOverlayAxis::LeftY);
    QVERIFY(swr.viewport().yMin() <= 1.0);
    QVERIFY(swr.viewport().yMax() >= 3.0);
    QVERIFY(swr.viewport().yMax() <= 25.0);

    nanovna::PhaseChart phase;
    phase.setChartKind(nanovna::ChartKind::PhaseS11);
    phase.setPortSweeps(matched, sampleS21(), {}, {});
    phase.setLiveData(matched);
    phase.setOverlaySignal(nanovna::OverlaySignal::S11LogMag);
    QCOMPARE(phase.resolvedOverlayAxis(), nanovna::ResolvedOverlayAxis::RightY);
    QCOMPARE(phase.viewport().yMin(), -180.0);
    QCOMPARE(phase.viewport().yMax(), 180.0);

    phase.setOverlaySignal(nanovna::OverlaySignal::S21Phase);
    QCOMPARE(phase.resolvedOverlayAxis(), nanovna::ResolvedOverlayAxis::LeftY);
    QCOMPARE(phase.viewport().yMin(), -180.0);
    QCOMPARE(phase.viewport().yMax(), 180.0);
}

void TestOverlayUi::cancelAfterOverlaySignalChangeKeepsNewRightY()
{
    QSettings settings;
    settings.clear();
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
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
    auto_right->setChecked(false);
    QVERIFY2(nanovna::scenario::typeLineEditKeys(right_min, QStringLiteral("-10"),
                                                 QStringLiteral("axisRightYMin"),
                                                 nanovna::scenario::TypingCommit::None)
                 .isEmpty(),
             "axisRightYMin did not take -10");
    QVERIFY2(nanovna::scenario::typeLineEditKeys(right_max, QStringLiteral("10"),
                                                 QStringLiteral("axisRightYMax"),
                                                 nanovna::scenario::TypingCommit::None)
                 .isEmpty(),
             "axisRightYMax did not take 10");
    QApplication::processEvents();
    QVERIFY(!chart->viewport().autoRangeRightY());
    QCOMPARE(chart->viewport().rightYMin(), -10.0);
    QCOMPARE(chart->viewport().rightYMax(), 10.0);

    overlay.signal = nanovna::OverlaySignal::S11Swr;
    chart->setOverlaySettings(overlay);
    QApplication::processEvents();
    QVERIFY(chart->viewport().autoRangeRightY());
    dialog->revertAndReject();
    QApplication::processEvents();
    QVERIFY(chart->viewport().autoRangeRightY());
    QVERIFY(chart->viewport().rightYMin() != -10.0 || chart->viewport().rightYMax() != 10.0);
}

void TestOverlayUi::rightYJmpDragPullsData()
{
    nanovna::LogMagChart chart;
    chart.setChartKind(nanovna::ChartKind::LogMagS11);
    chart.setPortSweeps(sampleS11(), sampleS21(), {}, {});
    chart.setLiveData(sampleS11());
    nanovna::PaneOverlaySettings overlay;
    overlay.signal = nanovna::OverlaySignal::S11Phase;
    overlay.axis = nanovna::OverlayAxis::RightY;
    chart.setOverlaySettings(overlay);
    prepareChart(&chart);
    QVERIFY(chart.hasRightYAxis());

    nanovna::ChartAxisRange range = chart.cartesianAxisRange();
    range.autoRangeRightY = false;
    range.rightYMin = -10.0;
    range.rightYMax = 10.0;
    range.hasRightY = true;
    chart.applyCartesianAxisRange(range);
    QApplication::processEvents();
    prepareChart(&chart);

    const nanovna::PlotRect plot = chart.plotRect();
    const int right_x = static_cast<int>(plot.x + plot.width + 8.0);
    const int y_mid = static_cast<int>(plot.y + plot.height * 0.5);
    const int y_upper = static_cast<int>(plot.y + plot.height * 0.1);
    const int y_lower = static_cast<int>(plot.y + plot.height * 0.9);

    auto reset_right = [&]() {
        chart.applyCartesianAxisRange(range);
        QApplication::processEvents();
        prepareChart(&chart);
    };

    auto drag = [&](const QPoint &from, const QPoint &to) {
        QTest::mousePress(&chart, Qt::LeftButton, Qt::NoModifier, from);
        QMouseEvent move(QEvent::MouseMove, QPointF(to), chart.mapToGlobal(to), Qt::NoButton, Qt::LeftButton,
                         Qt::NoModifier);
        QApplication::sendEvent(&chart, &move);
        QTest::mouseRelease(&chart, Qt::LeftButton, Qt::NoModifier, to);
        QApplication::processEvents();
    };

    reset_right();
    drag(QPoint(right_x, y_mid), QPoint(right_x, y_mid + 30));
    QVERIFY(chart.viewport().rightYMin() > -10.0);
    QVERIFY(chart.viewport().rightYMax() > 10.0);
    QVERIFY(std::abs((chart.viewport().rightYMax() - chart.viewport().rightYMin()) - 20.0) < 1e-9);

    reset_right();
    drag(QPoint(right_x, y_upper), QPoint(right_x, y_upper + 30));
    QCOMPARE(chart.viewport().rightYMin(), -10.0);
    QVERIFY(chart.viewport().rightYMax() > 10.0);

    reset_right();
    drag(QPoint(right_x, y_lower), QPoint(right_x, y_lower - 30));
    QCOMPARE(chart.viewport().rightYMax(), 10.0);
    QVERIFY(chart.viewport().rightYMin() < -10.0);
}

QTEST_MAIN(TestOverlayUi)
#include "test_overlay_ui.moc"
