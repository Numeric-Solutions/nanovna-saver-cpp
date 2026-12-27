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
#include "ui/charts/LogMagChart.hpp"
#include "ui/charts/PhaseChart.hpp"
#include "ui/charts/SmithChart.hpp"
#include "ui/charts/TraceHit.hpp"
#include "ui/dialogs/ColorPaletteGrid.hpp"
#include "ui/dialogs/GnomeColorPicker.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "ui/main_window.hpp"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QSettings>
#include <QStandardPaths>
#include <QToolButton>
#include <QtTest>

#include <cmath>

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
    auto *hex = picker.findChild<QLabel *>(QStringLiteral("gnomeCurrentHex"));
    auto *swatch = picker.findChild<QLabel *>(QStringLiteral("gnomeCurrentSwatch"));
    QVERIFY(hex != nullptr);
    QVERIFY(swatch != nullptr);
    QCOMPARE(hex->text(), QStringLiteral("#123456"));
    QVERIFY(swatch->styleSheet().contains(QStringLiteral("#123456")));
    QVERIFY(picker.paletteGrid()->hasTwoToneSelectionBorder());
}

QTEST_MAIN(TestTraceContextMenu)
#include "test_trace_context_menu.moc"
