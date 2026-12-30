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
#include "ui/charts/PhaseChart.hpp"
#include "ui/charts/RealImagChart.hpp"
#include "ui/charts/SmithChart.hpp"
#include "ui/charts/TDRChart.hpp"
#include "ui/charts/TraceHit.hpp"
#include "ui/dialogs/ColorPaletteGrid.hpp"
#include "ui/dialogs/GnomeColorPicker.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "ui/main_window.hpp"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDoubleSpinBox>
#include <QImage>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPalette>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QToolButton>
#include <QWidget>
#include <QtTest>

#include <cmath>
#include <initializer_list>

class TestTraceContextMenu : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void chartHitTestingFindsTraceAndIgnoresEmptySpace();
    void hiddenTraceIsIgnoredByChartHitTest();
    void modeEnablementForAllFourModes();
    void colorFlyoutSwatchUpdatesAndPersists();
    void hideTracePersistsAndUpdatesHover();
    void modifyTraceSelectsSlotInDialog();
    void moveOverlayToOppositeAxis();
    void emptySpaceKeepsGenericChartMenu();
    void colorPickerCurrentPreviewAndRename();
    void quickEditDoesNotCommitDialogPreview();
    void colorFlyoutUpdatesCustomMarkerOnlyTrace();
    void clippedAndInvisibleTracesReturnNoHit();
    void rightClickHideUpdatesHover();
    void twoToneBorderFollowsThemeAndCoversEdges();
    void emptyPlotMenuOmitsShowWhenAllTracesVisible();
    void singleHiddenTraceShowsDirectUnhideAction();
    void multipleHiddenTracesShowSubmenuAndUnhideAll();
};

namespace {

std::vector<nanovna::Datapoint> sampleSweep()
{
    std::vector<nanovna::Datapoint> data;
    for (int i = 0; i < 11; ++i) {
        data.push_back({1000000LL * static_cast<std::int64_t>(i + 1), 0.25, 0.05});
    }
    return data;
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
    }
    return nullptr;
}

QMenu *submenuNamed(QMenu *menu, const QString &title)
{
    QAction *action = actionNamed(menu, title);
    return action == nullptr ? nullptr : action->menu();
}

bool menuHasShowHiddenEntry(QMenu *menu)
{
    if (menu == nullptr) {
        return false;
    }
    if (submenuNamed(menu, QStringLiteral("Show Hidden Traces")) != nullptr) {
        return true;
    }
    for (QAction *action : menu->actions()) {
        if (action->objectName() == QLatin1String("chartContextShowHiddenTrace")
            || action->objectName() == QLatin1String("chartContextShowAllHiddenTraces")
            || action->text().startsWith(QLatin1String("Show Hidden Traces"))) {
            return true;
        }
        if (action->text().startsWith(QLatin1String("Show "))
            && action->text() != QLatin1String("Show Hover Readout")
            && action->text() != QLatin1String("Show Crosshairs")) {
            return true;
        }
    }
    return false;
}

void hideSlots(nanovna::MainWindow *window,
               std::initializer_list<nanovna::TraceStyleSlot> hidden_slots)
{
    nanovna::TraceStyleSet styles = window->currentTraceStyles();
    for (const nanovna::TraceStyleSlot slot : hidden_slots) {
        nanovna::traceStyleForSlot(styles, slot).hidden = true;
    }
    window->setTraceStyles(styles);
}

void prepareChart(nanovna::ChartWidget *chart)
{
    chart->resize(480, 320);
    chart->show();
    chart->setLiveData(sampleSweep());
    QApplication::processEvents();
}

nanovna::PixelPoint firstTracePixel(nanovna::ChartWidget *chart)
{
    const auto traces = chart->traceHitPolylines();
    for (const nanovna::TraceHitPolyline &trace : traces) {
        if (!trace.visible) {
            continue;
        }
        for (std::size_t i = 0; i < trace.pixels.size(); ++i) {
            if (i < trace.valid.size() && trace.valid[i] != 0) {
                return trace.pixels[i];
            }
        }
    }
    return {};
}

}  // namespace

void TestTraceContextMenu::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication::setOrganizationName(QStringLiteral("nanovna-saver-cpp-tests"));
    QApplication::setApplicationName(QStringLiteral("test_trace_context_menu"));
    QSettings settings;
    settings.clear();
}

void TestTraceContextMenu::chartHitTestingFindsTraceAndIgnoresEmptySpace()
{
    nanovna::LogMagChart chart;
    prepareChart(&chart);
    const nanovna::PixelPoint pixel = firstTracePixel(&chart);
    QVERIFY(std::isfinite(pixel.x));
    const nanovna::TraceContextHit hit = chart.hitTestVisibleTrace(pixel.x, pixel.y);
    QVERIFY(hit.valid);
    QCOMPARE(hit.slot, nanovna::TraceStyleSlot::Primary);

    const nanovna::PlotRect plot = chart.plotRect();
    const nanovna::TraceContextHit miss =
        chart.hitTestVisibleTrace(plot.x + 4.0, plot.y + 4.0);
    if (miss.valid) {
        QVERIFY(miss.pixel_distance <= nanovna::kTraceContextHitRadiusPx);
        QVERIFY(std::hypot(pixel.x - (plot.x + 4.0), pixel.y - (plot.y + 4.0))
                > nanovna::kTraceContextHitRadiusPx);
    } else {
        QVERIFY(!miss.valid);
    }
}

void TestTraceContextMenu::hiddenTraceIsIgnoredByChartHitTest()
{
    nanovna::LogMagChart chart;
    prepareChart(&chart);
    const nanovna::PixelPoint pixel = firstTracePixel(&chart);
    nanovna::TraceStyleSet styles = chart.traceStyles();
    styles.primary.hidden = true;
    chart.setTraceStyles(styles);
    const nanovna::TraceContextHit hit = chart.hitTestVisibleTrace(pixel.x, pixel.y);
    QVERIFY(!hit.valid || hit.slot != nanovna::TraceStyleSlot::Primary);
}

void TestTraceContextMenu::modeEnablementForAllFourModes()
{
    nanovna::LogMagChart chart;
    prepareChart(&chart);

    const auto check_mode = [&](nanovna::TraceDrawMode mode, bool lines, bool markers, bool marker_size) {
        nanovna::TraceStyleSet styles = chart.traceStyles();
        styles.primary = nanovna::applyTraceDrawMode(styles.primary, mode);
        chart.setTraceStyles(styles);
        QMenu menu;
        chart.fillTraceContextMenu(&menu, nanovna::TraceStyleSlot::Primary);
        QMenu *mode_menu = submenuNamed(&menu, QStringLiteral("Mode"));
        QMenu *line_style = submenuNamed(&menu, QStringLiteral("Line Style"));
        QMenu *line_size = submenuNamed(&menu, QStringLiteral("Line Size"));
        QMenu *marker_menu = submenuNamed(&menu, QStringLiteral("Markers"));
        QMenu *marker_size_menu = submenuNamed(&menu, QStringLiteral("Marker Size"));
        QVERIFY(mode_menu != nullptr);
        QVERIFY(line_style != nullptr);
        QVERIFY(line_size != nullptr);
        QVERIFY(marker_menu != nullptr);
        QVERIFY(marker_size_menu != nullptr);
        QCOMPARE(line_style->isEnabled(), lines);
        QCOMPARE(line_size->isEnabled(), lines);
        QCOMPARE(marker_menu->isEnabled(), markers);
        QCOMPARE(marker_size_menu->isEnabled(), marker_size);
        QVERIFY(actionNamed(marker_menu, QStringLiteral("Open Circle")) != nullptr);
        QVERIFY(actionNamed(marker_menu, QStringLiteral("Filled Circle")) != nullptr);
        QAction *checked_mode = actionNamed(mode_menu, nanovna::traceDrawModeName(mode));
        QVERIFY(checked_mode != nullptr);
        QVERIFY(checked_mode->isChecked());
    };

    check_mode(nanovna::TraceDrawMode::LinesBetweenPoints, true, false, false);
    check_mode(nanovna::TraceDrawMode::Dots, false, false, true);
    check_mode(nanovna::TraceDrawMode::Markers, false, true, true);
    check_mode(nanovna::TraceDrawMode::LinesAndMarkers, true, true, true);
}

void TestTraceContextMenu::colorFlyoutSwatchUpdatesAndPersists()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();
    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    chart->setLiveData(sampleSweep());
    QApplication::processEvents();

    QMenu menu;
    chart->fillTraceContextMenu(&menu, nanovna::TraceStyleSlot::Primary);
    QMenu *color = submenuNamed(&menu, QStringLiteral("Color"));
    QVERIFY(color != nullptr);
    QMenu *classic = submenuNamed(color, QStringLiteral("Classic Material"));
    QVERIFY(classic != nullptr);
    auto *grid = classic->findChild<nanovna::ColorPaletteGridWidget *>();
    QVERIFY(grid != nullptr);
    QToolButton *amber = grid->swatchButton(3, 3);
    QVERIFY(amber != nullptr);
    amber->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineColor, QColor(0xff, 0xc1, 0x07));
    QCOMPARE(nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).primary.lineColor,
             QColor(0xff, 0xc1, 0x07));
}

void TestTraceContextMenu::hideTracePersistsAndUpdatesHover()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();
    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    chart->setLiveData(sampleSweep());
    QApplication::processEvents();

    QMenu menu;
    chart->fillTraceContextMenu(&menu, nanovna::TraceStyleSlot::Primary);
    QAction *hide = nullptr;
    for (QAction *action : menu.actions()) {
        if (action->objectName() == QLatin1String("traceContextHide")) {
            hide = action;
            break;
        }
    }
    QVERIFY(hide != nullptr);
    hide->trigger();
    QApplication::processEvents();
    QVERIFY(window.currentTraceStyles().primary.hidden);
    QVERIFY(chart->traceStyles().primary.hidden);
    QVERIFY(nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).primary.hidden);
}

void TestTraceContextMenu::modifyTraceSelectsSlotInDialog()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    controller->setCurrentAsReference();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);

    QMenu menu;
    chart->fillTraceContextMenu(&menu, nanovna::TraceStyleSlot::Reference);
    QAction *modify = nullptr;
    for (QAction *action : menu.actions()) {
        if (action->objectName() == QLatin1String("traceContextModify")) {
            modify = action;
            break;
        }
    }
    QVERIFY(modify != nullptr);
    modify->trigger();
    QApplication::processEvents();
    auto *dialog = window.findChild<nanovna::TraceStyleDialog *>();
    QVERIFY(dialog != nullptr);
    QVERIFY(dialog->isVisible());
    QCOMPARE(dialog->selectedSlot(), nanovna::TraceStyleSlot::Reference);
}

void TestTraceContextMenu::moveOverlayToOppositeAxis()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();
    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    auto *freq = qobject_cast<nanovna::FrequencyChart *>(chart);
    QVERIFY(freq != nullptr);
    chart->setPortSweeps(sampleSweep(), sampleSweep(), {}, {});
    chart->setLiveData(sampleSweep());
    freq->setOverlaySignal(nanovna::OverlaySignal::S11Phase);
    freq->setOverlayAxis(nanovna::OverlayAxis::RightY);
    QApplication::processEvents();
    QVERIFY(freq->hasRightYAxis());

    QMenu menu;
    chart->fillTraceContextMenu(&menu, nanovna::TraceStyleSlot::Overlay);
    QAction *move = actionNamed(&menu, QStringLiteral("Move to Opposite Axis"));
    QVERIFY(move != nullptr);
    move->trigger();
    QApplication::processEvents();
    QCOMPARE(freq->overlayAxisPreference(), nanovna::OverlayAxis::LeftY);
    QVERIFY(!freq->hasRightYAxis());

    QMenu again;
    chart->fillTraceContextMenu(&again, nanovna::TraceStyleSlot::Overlay);
    QAction *move_back = actionNamed(&again, QStringLiteral("Move to Opposite Axis"));
    QVERIFY(move_back != nullptr);
    move_back->trigger();
    QApplication::processEvents();
    QCOMPARE(freq->overlayAxisPreference(), nanovna::OverlayAxis::RightY);
}

void TestTraceContextMenu::emptySpaceKeepsGenericChartMenu()
{
    nanovna::LogMagChart chart;
    prepareChart(&chart);
    const nanovna::PlotRect plot = chart.plotRect();
    const QPoint local(static_cast<int>(plot.x + 3.0), static_cast<int>(plot.y + 3.0));
    QContextMenuEvent event(QContextMenuEvent::Mouse, local, chart.mapToGlobal(local));
    QApplication::sendEvent(&chart, &event);
    QApplication::processEvents();
    QMenu *menu = nullptr;
    for (QMenu *candidate : chart.findChildren<QMenu *>()) {
        if (!candidate->actions().isEmpty()) {
            menu = candidate;
            break;
        }
    }
    QVERIFY(menu != nullptr);
    QVERIFY(menu->testAttribute(Qt::WA_DeleteOnClose));
    if (chart.hitTestVisibleTrace(static_cast<double>(local.x()), static_cast<double>(local.y())).valid) {
        QVERIFY(submenuNamed(menu, QStringLiteral("Mode")) != nullptr);
    } else {
        QVERIFY(submenuNamed(menu, QStringLiteral("Plot Type")) != nullptr);
        QVERIFY(submenuNamed(menu, QStringLiteral("Mode")) == nullptr);
    }
}

void TestTraceContextMenu::colorPickerCurrentPreviewAndRename()
{
    QSettings settings;
    settings.clear();
    const QColor custom(0x12, 0x34, 0x56);
    nanovna::GnomeColorPickerDialog picker(custom);
    QCOMPARE(picker.colorPaletteId(), nanovna::ColorPaletteId::ClassicMaterial);
    picker.setColorPaletteId(nanovna::ColorPaletteId::LabOscilloscope);
    QCOMPARE(picker.colorPaletteId(), nanovna::ColorPaletteId::LabOscilloscope);
    auto *original_hex = picker.findChild<QLabel *>(QStringLiteral("gnomeOriginalHex"));
    auto *new_hex = picker.findChild<QLabel *>(QStringLiteral("gnomeNewHex"));
    auto *swatch = picker.findChild<QWidget *>(QStringLiteral("gnomeCompareSwatch"));
    QVERIFY(original_hex != nullptr);
    QVERIFY(new_hex != nullptr);
    QVERIFY(swatch != nullptr);
    QCOMPARE(original_hex->text(), QStringLiteral("#123456"));
    QCOMPARE(new_hex->text(), QStringLiteral("#123456"));
    QCOMPARE(picker.originalColor(), custom);
    QVERIFY(picker.paletteGrid()->hasTwoToneSelectionBorder());
}

void TestTraceContextMenu::quickEditDoesNotCommitDialogPreview()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();
    nanovna::TraceStyleDialog *dialog = window.traceStyleDialog();
    QVERIFY(dialog != nullptr);
    dialog->selectSlot(nanovna::TraceStyleSlot::Primary);
    auto *width = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth"));
    QVERIFY(width != nullptr);
    const double committed_width = window.currentTraceStyles().primary.lineWidth;
    width->setValue(5.0);
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, 5.0);

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    QMenu menu;
    chart->fillTraceContextMenu(&menu, nanovna::TraceStyleSlot::Primary);
    QAction *hide = nullptr;
    for (QAction *action : menu.actions()) {
        if (action->objectName() == QLatin1String("traceContextHide")) {
            hide = action;
            break;
        }
    }
    QVERIFY(hide != nullptr);
    hide->trigger();
    QApplication::processEvents();
    QVERIFY(window.currentTraceStyles().primary.hidden);
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, 5.0);
    QCOMPARE(nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).primary.lineWidth,
             committed_width);
    QVERIFY(nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).primary.hidden);

    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, committed_width);
    QVERIFY(window.currentTraceStyles().primary.hidden);
    QCOMPARE(nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).primary.lineWidth,
             committed_width);
}

void TestTraceContextMenu::colorFlyoutUpdatesCustomMarkerOnlyTrace()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();
    nanovna::TraceStyleSet styles = window.currentTraceStyles();
    styles.primary.connected = false;
    styles.primary.markerShape = nanovna::PointMarkerShape::Point;
    styles.primary.markerUsesLineColor = false;
    styles.primary.markerColor = QColor(0xff, 0x00, 0x00);
    window.setTraceStyles(styles);

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    QMenu menu;
    chart->fillTraceContextMenu(&menu, nanovna::TraceStyleSlot::Primary);
    QMenu *color = submenuNamed(&menu, QStringLiteral("Color"));
    QVERIFY(color != nullptr);
    QMenu *classic = submenuNamed(color, QStringLiteral("Classic Material"));
    QVERIFY(classic != nullptr);
    auto *grid = classic->findChild<nanovna::ColorPaletteGridWidget *>();
    QVERIFY(grid != nullptr);
    QToolButton *amber = grid->swatchButton(3, 3);
    QVERIFY(amber != nullptr);
    amber->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineColor, QColor(0xff, 0xc1, 0x07));
    QCOMPARE(window.currentTraceStyles().primary.markerColor, QColor(0xff, 0xc1, 0x07));
    QVERIFY(window.currentTraceStyles().primary.markerUsesLineColor);
    QCOMPARE(chart->traceStyles().primary.resolvedMarkerColor(), QColor(0xff, 0xc1, 0x07));
}

void TestTraceContextMenu::clippedAndInvisibleTracesReturnNoHit()
{
    nanovna::LogMagChart chart;
    prepareChart(&chart);
    const nanovna::PixelPoint pixel = firstTracePixel(&chart);
    QVERIFY(std::isfinite(pixel.x));

    nanovna::ChartAxisRange range = chart.cartesianAxisRange();
    range.autoRangeY = false;
    range.yMin = 40.0;
    range.yMax = 50.0;
    chart.applyCartesianAxisRange(range);
    QApplication::processEvents();
    const nanovna::PlotRect plot = chart.plotRect();
    const nanovna::TraceContextHit clipped =
        chart.hitTestVisibleTrace(pixel.x, plot.y + 2.0);
    QVERIFY(!clipped.valid);

    chart.resetZoom();
    QApplication::processEvents();
    nanovna::TraceStyleSet styles = chart.traceStyles();
    styles.primary.connected = true;
    styles.primary.lineStyle = nanovna::LineStyle::None;
    styles.primary.markerShape = nanovna::PointMarkerShape::None;
    chart.setTraceStyles(styles);
    const nanovna::TraceContextHit invisible = chart.hitTestVisibleTrace(pixel.x, pixel.y);
    QVERIFY(!invisible.valid);
}

void TestTraceContextMenu::rightClickHideUpdatesHover()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();
    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    chart->setLiveData(sampleSweep());
    QApplication::processEvents();
    const nanovna::PixelPoint pixel = firstTracePixel(chart);
    QVERIFY(std::isfinite(pixel.x));

    const QPoint local(static_cast<int>(std::lround(pixel.x)), static_cast<int>(std::lround(pixel.y)));
    QContextMenuEvent event(QContextMenuEvent::Mouse, local, chart->mapToGlobal(local));
    QApplication::sendEvent(chart, &event);
    QApplication::processEvents();
    QMenu *menu = nullptr;
    for (QMenu *candidate : chart->findChildren<QMenu *>()) {
        if (candidate->objectName() == QLatin1String("traceContextMenu")) {
            menu = candidate;
            break;
        }
    }
    QVERIFY(menu != nullptr);
    QAction *hide = nullptr;
    for (QAction *action : menu->actions()) {
        if (action->objectName() == QLatin1String("traceContextHide")) {
            hide = action;
            break;
        }
    }
    QVERIFY(hide != nullptr);
    hide->trigger();
    QApplication::processEvents();
    QVERIFY(chart->traceStyles().primary.hidden);

    QMouseEvent move(QEvent::MouseMove, QPointF(local), chart->mapToGlobal(local), Qt::NoButton,
                     Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(chart, &move);
    QApplication::processEvents();
    QVERIFY(!chart->currentHover().valid);
}

void TestTraceContextMenu::emptyPlotMenuOmitsShowWhenAllTracesVisible()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    const int panes[] = {0, 1, 3};
    for (const int pane : panes) {
        nanovna::ChartWidget *chart = window.chartPane(pane);
        QVERIFY(chart != nullptr);
        QMenu menu;
        chart->fillContextMenu(&menu);
        QVERIFY(submenuNamed(&menu, QStringLiteral("Plot Type")) != nullptr);
        QVERIFY(actionNamed(&menu, QStringLiteral("Trace Style…")) != nullptr);
        QVERIFY(!menuHasShowHiddenEntry(&menu));
        QVERIFY(actionNamed(&menu, QStringLiteral("Show Hidden Traces")) == nullptr);
        QVERIFY(submenuNamed(&menu, QStringLiteral("Show Hidden Traces")) == nullptr);
    }
}

void TestTraceContextMenu::singleHiddenTraceShowsDirectUnhideAction()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();
    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    chart->setLiveData(sampleSweep());
    QApplication::processEvents();

    nanovna::TraceStyleDialog *dialog = window.traceStyleDialog();
    QVERIFY(dialog != nullptr);
    dialog->selectSlot(nanovna::TraceStyleSlot::Primary);
    auto *width = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth"));
    QVERIFY(width != nullptr);
    const double committed_width = window.currentTraceStyles().primary.lineWidth;
    width->setValue(5.0);
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, 5.0);

    QMenu hide_menu;
    chart->fillTraceContextMenu(&hide_menu, nanovna::TraceStyleSlot::Primary);
    QAction *hide = nullptr;
    for (QAction *action : hide_menu.actions()) {
        if (action->objectName() == QLatin1String("traceContextHide")) {
            hide = action;
            break;
        }
    }
    QVERIFY(hide != nullptr);
    hide->trigger();
    QApplication::processEvents();
    QVERIFY(window.currentTraceStyles().primary.hidden);
    QVERIFY(chart->traceStyles().primary.hidden);
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, 5.0);
    QCOMPARE(nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).primary.lineWidth,
             committed_width);

    QMenu menu;
    chart->fillContextMenu(&menu);
    QVERIFY(submenuNamed(&menu, QStringLiteral("Show Hidden Traces")) == nullptr);
    QAction *show = actionNamed(&menu, QStringLiteral("Show S11 LogMag"));
    QVERIFY(show != nullptr);
    QCOMPARE(show->objectName(), QStringLiteral("chartContextShowHiddenTrace"));
    show->trigger();
    QApplication::processEvents();

    QVERIFY(!window.currentTraceStyles().primary.hidden);
    QVERIFY(!chart->traceStyles().primary.hidden);
    QVERIFY(!nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).primary.hidden);
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, 5.0);
    QCOMPARE(nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).primary.lineWidth,
             committed_width);

    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, committed_width);
    QVERIFY(!window.currentTraceStyles().primary.hidden);
    QCOMPARE(nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).primary.lineWidth,
             committed_width);

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    controller->setCurrentAsReference();
    QApplication::processEvents();

    nanovna::ChartWidget *tdr = window.chartPane(3);
    QVERIFY(qobject_cast<nanovna::TDRChart *>(tdr) != nullptr);
    hideSlots(&window, {nanovna::TraceStyleSlot::Reference});
    QMenu tdr_menu;
    tdr->fillContextMenu(&tdr_menu);
    QVERIFY(actionNamed(&tdr_menu, QStringLiteral("Show Reference")) != nullptr);
    QVERIFY(submenuNamed(&tdr_menu, QStringLiteral("Show Hidden Traces")) == nullptr);
}

void TestTraceContextMenu::multipleHiddenTracesShowSubmenuAndUnhideAll()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    window.setChartPaneKind(1, nanovna::ChartKind::RealImagS11);
    QApplication::processEvents();
    nanovna::ChartWidget *reim = window.chartPane(1);
    QVERIFY(qobject_cast<nanovna::RealImagChart *>(reim) != nullptr);
    auto *freq = qobject_cast<nanovna::FrequencyChart *>(reim);
    QVERIFY(freq != nullptr);
    reim->setPortSweeps(sampleSweep(), sampleSweep(), {}, {});
    reim->setLiveData(sampleSweep());
    freq->setOverlaySignal(nanovna::OverlaySignal::S11Phase);
    freq->setOverlayAxis(nanovna::OverlayAxis::RightY);
    QApplication::processEvents();
    QVERIFY(freq->hasRightYAxis());

    hideSlots(&window, {nanovna::TraceStyleSlot::Overlay, nanovna::TraceStyleSlot::Tertiary});
    QMenu reim_menu;
    reim->fillContextMenu(&reim_menu);
    QVERIFY(actionNamed(&reim_menu, QStringLiteral("Show S11 Imag (Left Y)")) == nullptr);
    QMenu *reim_hidden = submenuNamed(&reim_menu, QStringLiteral("Show Hidden Traces"));
    QVERIFY(reim_hidden != nullptr);
    QVERIFY(actionNamed(reim_hidden, QStringLiteral("Show S11 Imag (Left Y)")) != nullptr);
    QVERIFY(actionNamed(reim_hidden, QStringLiteral("Show S11 Phase (Right Y)")) != nullptr);
    QAction *reim_all = actionNamed(reim_hidden, QStringLiteral("Show All Hidden Traces"));
    QVERIFY(reim_all != nullptr);
    reim_all->trigger();
    QApplication::processEvents();
    QVERIFY(!window.currentTraceStyles().overlay.hidden);
    QVERIFY(!window.currentTraceStyles().tertiary.hidden);
    QVERIFY(!nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).overlay.hidden);
    QVERIFY(!nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).tertiary.hidden);

    nanovna::ChartWidget *smith = window.chartPane(0);
    auto *smith_chart = qobject_cast<nanovna::SmithChart *>(smith);
    QVERIFY(smith_chart != nullptr);
    smith->setPortSweeps(sampleSweep(), sampleSweep(), {}, {});
    smith->setLiveData(sampleSweep());
    smith_chart->setOverlayS21(true);
    QApplication::processEvents();

    hideSlots(&window, {nanovna::TraceStyleSlot::Primary, nanovna::TraceStyleSlot::Overlay});
    QMenu smith_menu;
    smith->fillContextMenu(&smith_menu);
    QMenu *smith_hidden = submenuNamed(&smith_menu, QStringLiteral("Show Hidden Traces"));
    QVERIFY(smith_hidden != nullptr);
    QVERIFY(actionNamed(smith_hidden, QStringLiteral("Show S11")) != nullptr);
    QVERIFY(actionNamed(smith_hidden, QStringLiteral("Show S21")) != nullptr);
    QAction *smith_all = actionNamed(smith_hidden, QStringLiteral("Show All Hidden Traces"));
    QVERIFY(smith_all != nullptr);
    smith_all->trigger();
    QApplication::processEvents();
    QVERIFY(!window.currentTraceStyles().primary.hidden);
    QVERIFY(!window.currentTraceStyles().overlay.hidden);

    window.setTraceStyles(nanovna::defaultTraceStyles(nanovna::ChartThemeMode::Dark));
    window.setChartPaneKind(1, nanovna::ChartKind::LogMagS11);
    QApplication::processEvents();
    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), sampleSweep());
    controller->setCurrentAsReference();
    QApplication::processEvents();
    nanovna::ChartWidget *logmag = window.chartPane(1);
    QVERIFY(logmag != nullptr);
    auto *logmag_freq = qobject_cast<nanovna::FrequencyChart *>(logmag);
    QVERIFY(logmag_freq != nullptr);
    logmag_freq->setOverlaySignal(nanovna::OverlaySignal::None);
    logmag->setLiveData(sampleSweep());
    QApplication::processEvents();
    hideSlots(&window, {nanovna::TraceStyleSlot::Primary, nanovna::TraceStyleSlot::Reference});
    window.popOutChartPane(1);
    QApplication::processEvents();
    QVERIFY(window.isChartPanePoppedOut(1));
    nanovna::ChartWidget *popped = window.chartPane(1);
    QVERIFY(popped != nullptr);
    QVERIFY(popped->poppedOut());
    QMenu pop_menu;
    popped->fillContextMenu(&pop_menu);
    QMenu *pop_hidden = submenuNamed(&pop_menu, QStringLiteral("Show Hidden Traces"));
    QVERIFY(pop_hidden != nullptr);
    QVERIFY(actionNamed(pop_hidden, QStringLiteral("Show S11 LogMag")) != nullptr);
    QVERIFY(actionNamed(pop_hidden, QStringLiteral("Show Reference")) != nullptr);
    QAction *pop_all = actionNamed(pop_hidden, QStringLiteral("Show All Hidden Traces"));
    QVERIFY(pop_all != nullptr);
    pop_all->trigger();
    QApplication::processEvents();
    QVERIFY(!window.currentTraceStyles().primary.hidden);
    QVERIFY(!window.currentTraceStyles().reference.hidden);
    QVERIFY(!popped->traceStyles().primary.hidden);
    QVERIFY(!popped->traceStyles().reference.hidden);
    QVERIFY(!nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).primary.hidden);
    QVERIFY(!nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark).reference.hidden);
}

void TestTraceContextMenu::twoToneBorderFollowsThemeAndCoversEdges()
{
    nanovna::ColorPaletteGridWidget grid;
    grid.resize(280, 160);
    QPalette dark = grid.palette();
    dark.setColor(QPalette::Window, QColor(0x12, 0x14, 0x18));
    grid.setPalette(dark);
    grid.setColorPaletteId(nanovna::ColorPaletteId::ClassicMaterial);
    grid.setSelectedColor(QColor(0xff, 0xff, 0xff));
    QCOMPARE(grid.selectionOuterRingColor(), QColor(0xf4, 0xf6, 0xf8));
    QCOMPARE(grid.selectionInnerRingColor(), QColor(0x1b, 0x1f, 0x24));

    QToolButton *white = grid.swatchButton(8, 0);
    QVERIFY(white != nullptr);
    white->show();
    QApplication::processEvents();
    const QImage dark_image = white->grab().toImage();
    QCOMPARE(dark_image.pixelColor(0, 0), QColor(0xf4, 0xf6, 0xf8));
    QCOMPARE(dark_image.pixelColor(dark_image.width() - 1, dark_image.height() - 1),
             QColor(0xf4, 0xf6, 0xf8));

    QPalette light = grid.palette();
    light.setColor(QPalette::Window, QColor(0xf4, 0xf6, 0xf8));
    grid.setPalette(light);
    grid.setSelectedColor(QColor(0x00, 0x00, 0x00));
    QCOMPARE(grid.selectionOuterRingColor(), QColor(0x1b, 0x1f, 0x24));
    QCOMPARE(grid.selectionInnerRingColor(), QColor(0xf4, 0xf6, 0xf8));
}

QTEST_MAIN(TestTraceContextMenu)
#include "test_trace_context_menu.moc"
