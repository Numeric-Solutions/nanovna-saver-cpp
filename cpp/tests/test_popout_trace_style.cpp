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
#include "session/VnaController.hpp"
#include "ui/charts/ChartPopoutWindow.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/FrequencyChart.hpp"
#include "ui/charts/LogMagChart.hpp"
#include "ui/charts/RealImagChart.hpp"
#include "ui/charts/SmithChart.hpp"
#include "ui/charts/TraceStyle.hpp"
#include "session/SessionSettings.hpp"
#include "ui/dialogs/DisplaySettingsDialog.hpp"
#include "ui/dialogs/GnomeColorPicker.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "ui/main_window.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QToolButton>
#include <QWidget>
#include <QtTest>

#include <cmath>

class TestPopoutTraceStyle : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void contextMenuHasPopOutAndTraceStyle();
    void popOutReceivesLiveUpdatesAndRedocks();
    void plotTypeSwitchWhilePoppedOut();
    void gridLayoutSwitchDocksPoppedPane();
    void closeMainWindowWithPopoutsOpen();
    void traceStyleDialogRoundTrip();
    void gnomePickerHasFortyFiveSwatches();
    void colorPickerPaletteDropdownSwitchesAndPersists();
    void reopenTraceStyleDialogCancelStillReverts();
    void typingDecimalLineWidthKeepsFraction();
    void themeSwitchUpdatesOpenTraceStyleDialog();
    void customizedWidthStillFollowsThemeColors();
    void themeOnlyDisplayChangeKeepsPopout();
    void closeRevertsUnconfirmedTracePreview();
    void colorPickerButtonsStayThemed();
    void pointMarkerAndHalfPixelSize();
    void threeTraceChartListsTertiaryAndReverts();
    void hideTraceToggleRevertsOnCancel();
    void reopenFromAnotherChartUpdatesListWithoutClobberingCancel();
    void typingExtraDecimalDoesNotSnapToMinimum();
    void hiddenTraceOmitsHoverReadoutAndClearsStaleHover();
    void smithAndLogMagTraceListEntries();
    void overlayChangeRefreshesOpenTraceStyleList();
    void dialogNotesGlobalTraceStyleScope();
};

namespace {

std::vector<nanovna::Datapoint> sampleS11()
{
    return {
        {1000000, 0.8, 0.0},
        {2000000, 0.1, 0.0},
        {3000000, 0.4, 0.0},
    };
}

std::vector<nanovna::Datapoint> sampleS21()
{
    return {
        {1000000, 0.2, 0.0},
        {2000000, 0.9, 0.0},
        {3000000, 0.3, 0.0},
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

void prepareChart(nanovna::ChartWidget *chart)
{
    chart->resize(520, 340);
    chart->show();
    QApplication::processEvents();
}

bool selectTraceNamed(nanovna::TraceStyleDialog *dialog, const QString &name)
{
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    if (list == nullptr) {
        return false;
    }
    for (int i = 0; i < list->count(); ++i) {
        if (list->item(i) != nullptr && list->item(i)->text() == name) {
            list->setCurrentRow(i);
            return true;
        }
    }
    return false;
}

}  // namespace

void TestPopoutTraceStyle::initTestCase()
{
    nanovna::scenario::isolateProcessSettings(QStringLiteral("test_popout_trace_style"));
}

void TestPopoutTraceStyle::contextMenuHasPopOutAndTraceStyle()
{
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    QMenu menu;
    chart->fillContextMenu(&menu);
    QVERIFY(actionNamed(&menu, QStringLiteral("Trace Style…")) != nullptr);
    QVERIFY(actionNamed(&menu, QStringLiteral("Pop Out Chart")) != nullptr);
    QVERIFY(findAction(&window, QStringLiteral("Trace Style…")) != nullptr);
}

void TestPopoutTraceStyle::popOutReceivesLiveUpdatesAndRedocks()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    controller->setCurrentAsReference();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    QCOMPARE(chart->chartKind(), nanovna::ChartKind::LogMagS11);
    QWidget *original_parent = chart->parentWidget();
    QVERIFY(original_parent != nullptr);

    window.popOutChartPane(1);
    QApplication::processEvents();
    QVERIFY(window.isChartPanePoppedOut(1));
    QCOMPARE(window.chartPane(1), chart);
    QVERIFY(chart->poppedOut());
    QVERIFY(window.chartPopoutWindow(1) != nullptr);
    QCOMPARE(window.chartPopoutWindow(1)->windowTitle(),
             QStringLiteral("S11 LogMag — NanoVNA Saver"));
    QVERIFY(window.chartPopoutPlaceholder(1) != nullptr);
    QVERIFY(window.chartPopoutPlaceholder(1)->isVisible());
    QVERIFY(chart->parentWidget() == window.chartPopoutWindow(1));

    const std::vector<nanovna::Datapoint> next{
        {1000000, 0.1, 0.0},
        {2000000, 0.2, 0.0},
        {3000000, 0.3, 0.0},
        {4000000, 0.4, 0.0},
    };
    controller->setLiveSweep(next, sampleS21());
    QApplication::processEvents();
    QCOMPARE(chart->liveData().size(), next.size());
    QCOMPARE(chart->referenceData().size(), sampleS11().size());
    QVERIFY(chart->markers().marker(1).has_value());

    window.hoverMode().setHoverEnabled(false);
    chart->setHoverDisplay(false, false);
    QVERIFY(!chart->hoverReadoutEnabled());
    window.hoverMode().setHoverEnabled(true);
    chart->setHoverDisplay(true, true);
    QVERIFY(chart->hoverReadoutEnabled());
    QVERIFY(chart->crosshairsEnabled());

    nanovna::TraceStyleSet styles = window.currentTraceStyles();
    styles.primary.lineStyle = nanovna::LineStyle::Dotted;
    styles.primary.markerShape = nanovna::PointMarkerShape::Circle;
    window.setTraceStyles(styles);
    QCOMPARE(chart->traceStyles().primary.lineStyle, nanovna::LineStyle::Dotted);
    QCOMPARE(chart->traceStyles().primary.markerShape, nanovna::PointMarkerShape::Circle);

    window.dockChartPane(1);
    QApplication::processEvents();
    QVERIFY(!window.isChartPanePoppedOut(1));
    QCOMPARE(window.chartPane(1), chart);
    QVERIFY(!chart->poppedOut());
    QCOMPARE(chart->parentWidget(), original_parent);
    QVERIFY(window.chartPopoutPlaceholder(1) == nullptr);
}

void TestPopoutTraceStyle::plotTypeSwitchWhilePoppedOut()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();

    window.popOutChartPane(1);
    QApplication::processEvents();
    QVERIFY(window.isChartPanePoppedOut(1));

    window.setChartPaneKind(1, nanovna::ChartKind::PhaseS11);
    QApplication::processEvents();
    QVERIFY(window.isChartPanePoppedOut(1));
    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    QCOMPARE(chart->chartKind(), nanovna::ChartKind::PhaseS11);
    QCOMPARE(chart->chartTitle(), QStringLiteral("S11 Phase"));
    QCOMPARE(chart->liveData().size(), sampleS11().size());
    QVERIFY(chart->poppedOut());
    QCOMPARE(window.chartPopoutWindow(1)->windowTitle(),
             QStringLiteral("S11 Phase — NanoVNA Saver"));
    QCOMPARE(chart->parentWidget(), window.chartPopoutWindow(1));

    window.chartPopoutWindow(1)->close();
    QApplication::processEvents();
    QTRY_VERIFY(!window.isChartPanePoppedOut(1));
    QVERIFY(!window.chartPane(1)->poppedOut());
    QCOMPARE(window.chartPane(1)->chartKind(), nanovna::ChartKind::PhaseS11);
}

void TestPopoutTraceStyle::gridLayoutSwitchDocksPoppedPane()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    window.popOutChartPane(3);
    QApplication::processEvents();
    QVERIFY(window.isChartPanePoppedOut(3));
    QVERIFY(window.chartPane(3) != nullptr);

    QAction *one_by_one = findAction(&window, QStringLiteral("Layout 1×1"));
    QVERIFY(one_by_one != nullptr);
    one_by_one->trigger();
    QApplication::processEvents();

    QVERIFY(!window.isChartPanePoppedOut(3));
    QCOMPARE(window.currentDisplayLayout().grid, nanovna::ChartGridLayout::OneByOne);
    QVERIFY(window.chartPane(0) != nullptr);
    QVERIFY(window.chartPane(3) == nullptr);
    QVERIFY(window.chartPopoutWindow(3) == nullptr);
}

void TestPopoutTraceStyle::closeMainWindowWithPopoutsOpen()
{
    QSettings settings;
    settings.clear();

    auto *window = new nanovna::MainWindow();
    window->show();
    QApplication::processEvents();
    window->popOutChartPane(0);
    window->popOutChartPane(2);
    QApplication::processEvents();
    QVERIFY(window->isChartPanePoppedOut(0));
    QVERIFY(window->isChartPanePoppedOut(2));
    QVERIFY(window->chartPopoutWindow(0) != nullptr);
    window->close();
    QApplication::processEvents();
    delete window;
    QApplication::processEvents();
}

void TestPopoutTraceStyle::traceStyleDialogRoundTrip()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    const nanovna::TraceStyleSet defaults = window.currentTraceStyles();
    nanovna::TraceStyleDialog *dialog = window.traceStyleDialog();
    QVERIFY(dialog != nullptr);
    dialog->show();
    QApplication::processEvents();

    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    QVERIFY(list != nullptr);
    QCOMPARE(list->count(), 3);
    QVERIFY(selectTraceNamed(dialog, QStringLiteral("Primary Trace")));
    auto *width = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth"));
    auto *style = dialog->findChild<QComboBox *>(QStringLiteral("traceLineStyle"));
    auto *connected = dialog->findChild<QCheckBox *>(QStringLiteral("traceConnected"));
    auto *shape = dialog->findChild<QComboBox *>(QStringLiteral("traceMarkerShape"));
    auto *apply = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleApply"));
    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    auto *reset = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleReset"));
    QVERIFY(width != nullptr);
    QVERIFY(style != nullptr);
    QVERIFY(connected != nullptr);
    QVERIFY(shape != nullptr);
    QVERIFY(apply != nullptr);
    QVERIFY(cancel != nullptr);
    QVERIFY(reset != nullptr);

    width->setValue(4.0);
    style->setCurrentIndex(static_cast<int>(nanovna::LineStyle::Dashed));
    connected->setChecked(false);
    shape->setCurrentIndex(shape->findData(static_cast<int>(nanovna::PointMarkerShape::Square)));
    apply->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, 4.0);
    QCOMPARE(window.currentTraceStyles().primary.lineStyle, nanovna::LineStyle::Dashed);
    QVERIFY(!window.currentTraceStyles().primary.connected);
    QCOMPARE(window.chartPane(0)->traceStyles().primary.markerShape, nanovna::PointMarkerShape::Square);

    width->setValue(1.0);
    cancel->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, 4.0);

    dialog = window.traceStyleDialog();
    reset = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleReset"));
    QVERIFY(reset != nullptr);
    reset->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles(), defaults);
    cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, 4.0);
    QCOMPARE(window.currentTraceStyles().primary.lineStyle, nanovna::LineStyle::Dashed);
}

void TestPopoutTraceStyle::gnomePickerHasFortyFiveSwatches()
{
    QSettings settings;
    settings.clear();

    nanovna::GnomeColorPickerDialog picker(QColor(0x99, 0xc1, 0xf1));
    int count = 0;
    for (int column = 0; column < nanovna::kGnomeHigColumns; ++column) {
        for (int row = 0; row < nanovna::kGnomeHigRows; ++row) {
            auto *button = picker.findChild<QToolButton *>(
                QStringLiteral("gnomeSwatch_%1_%2").arg(column).arg(row));
            QVERIFY(button != nullptr);
            QVERIFY(!button->toolTip().isEmpty());
            ++count;
        }
    }
    QCOMPARE(count, 45);
    QVERIFY(picker.findChild<QPushButton *>(QStringLiteral("gnomeCustomColor")) != nullptr);
    auto *combo = picker.findChild<QComboBox *>(QStringLiteral("gnomePaletteCombo"));
    QVERIFY(combo != nullptr);
    QCOMPARE(combo->count(), 4);
    QCOMPARE(combo->itemText(0), QStringLiteral("Classic Material"));
    QCOMPARE(combo->itemText(1), QStringLiteral("GNOME HIG"));
    QCOMPARE(combo->itemText(2), QStringLiteral("Scientific (Colorblind-Safe)"));
    QCOMPARE(combo->itemText(3), QStringLiteral("Lab / Oscilloscope"));
    QCOMPARE(picker.colorPaletteId(), nanovna::ColorPaletteId::ClassicMaterial);
    auto *compare_swatch = picker.findChild<QWidget *>(QStringLiteral("gnomeCompareSwatch"));
    auto *original_hex = picker.findChild<QLabel *>(QStringLiteral("gnomeOriginalHex"));
    auto *new_hex = picker.findChild<QLabel *>(QStringLiteral("gnomeNewHex"));
    QVERIFY(compare_swatch != nullptr);
    QVERIFY(original_hex != nullptr);
    QVERIFY(new_hex != nullptr);
    QCOMPARE(original_hex->text(), nanovna::colorToHex(QColor(0x99, 0xc1, 0xf1)));
    QCOMPARE(new_hex->text(), nanovna::colorToHex(QColor(0x99, 0xc1, 0xf1)));
    QCOMPARE(picker.originalColor().rgb(), QColor(0x99, 0xc1, 0xf1).rgb());
    QVERIFY(picker.paletteGrid() != nullptr);
    QVERIFY(picker.paletteGrid()->hasTwoToneSelectionBorder());
}

void TestPopoutTraceStyle::colorPickerPaletteDropdownSwitchesAndPersists()
{
    QSettings settings;
    settings.clear();

    const QColor initial(0x99, 0xc1, 0xf1);
    nanovna::GnomeColorPickerDialog picker(initial);
    QCOMPARE(picker.selectedColor().rgb(), initial.rgb());
    QCOMPARE(picker.colorPaletteId(), nanovna::ColorPaletteId::ClassicMaterial);

    auto *combo = picker.findChild<QComboBox *>(QStringLiteral("gnomePaletteCombo"));
    QVERIFY(combo != nullptr);
    auto *custom = picker.findChild<QPushButton *>(QStringLiteral("gnomeCustomColor"));
    auto *ok = picker.findChild<QPushButton *>(QStringLiteral("gnomeColorPickerOk"));
    auto *cancel = picker.findChild<QPushButton *>(QStringLiteral("gnomeColorPickerCancel"));
    QVERIFY(custom != nullptr);
    QVERIFY(ok != nullptr);
    QVERIFY(cancel != nullptr);

    auto *grid = picker.paletteGrid();
    QVERIFY(grid != nullptr);
    QCOMPARE(nanovna::colorToHex(grid->swatchColor(0, 0)), QStringLiteral("#90caf9"));
    QCOMPARE(nanovna::colorToHex(grid->swatchColor(3, 3)), QStringLiteral("#ffc107"));

    combo->setCurrentIndex(1);
    QApplication::processEvents();
    QCOMPARE(picker.colorPaletteId(), nanovna::ColorPaletteId::GnomeHig);
    QCOMPARE(picker.selectedColor().rgb(), initial.rgb());
    QCOMPARE(nanovna::loadColorPickerPalette(settings), nanovna::ColorPaletteId::GnomeHig);

    int gnome_count = 0;
    for (int column = 0; column < nanovna::kColorPaletteColumns; ++column) {
        for (int row = 0; row < nanovna::kColorPaletteRows; ++row) {
            auto *button = picker.findChild<QToolButton *>(
                QStringLiteral("gnomeSwatch_%1_%2").arg(column).arg(row));
            QVERIFY(button != nullptr);
            const QColor expected = nanovna::gnomeHigSwatch(column, row);
            QCOMPARE(picker.paletteGrid()->swatchColor(column, row), expected);
            QVERIFY(button->toolTip().contains(nanovna::colorToHex(expected)));
            ++gnome_count;
        }
    }
    QCOMPARE(gnome_count, 45);

    QVERIFY(picker.paletteGrid()->swatchSelected(0, 0));

    combo->setCurrentIndex(2);
    QApplication::processEvents();
    QCOMPARE(picker.colorPaletteId(), nanovna::ColorPaletteId::Scientific);
    QCOMPARE(picker.selectedColor().rgb(), initial.rgb());
    QCOMPARE(nanovna::colorToHex(picker.paletteGrid()->swatchColor(0, 2)), QStringLiteral("#56b4e9"));

    combo->setCurrentIndex(3);
    QApplication::processEvents();
    QCOMPARE(picker.colorPaletteId(), nanovna::ColorPaletteId::LabOscilloscope);
    QCOMPARE(picker.selectedColor().rgb(), initial.rgb());
    QCOMPARE(nanovna::colorToHex(picker.paletteGrid()->swatchColor(1, 1)), QStringLiteral("#4dffff"));

    combo->setCurrentIndex(0);
    QApplication::processEvents();
    QCOMPARE(picker.selectedColor().rgb(), initial.rgb());
    auto *amber = picker.findChild<QToolButton *>(QStringLiteral("gnomeSwatch_3_3"));
    QVERIFY(amber != nullptr);
    amber->click();
    QApplication::processEvents();
    QCOMPARE(picker.selectedColor(), QColor(0xff, 0xc1, 0x07));
    QVERIFY(picker.paletteGrid()->swatchSelected(3, 3));
    QVERIFY(picker.paletteGrid()->selectionOuterRingColor().isValid());
    QVERIFY(picker.paletteGrid()->selectionInnerRingColor().isValid());
    QVERIFY(picker.paletteGrid()->selectionOuterRingColor()
            != picker.paletteGrid()->selectionInnerRingColor());
    QCOMPARE(picker.findChild<QLabel *>(QStringLiteral("gnomeNewHex"))->text(),
             QStringLiteral("#ffc107"));
    QCOMPARE(picker.findChild<QLabel *>(QStringLiteral("gnomeOriginalHex"))->text(),
             nanovna::colorToHex(initial));
    QCOMPARE(picker.originalColor().rgb(), initial.rgb());

    auto *white = picker.findChild<QToolButton *>(QStringLiteral("gnomeSwatch_8_0"));
    QVERIFY(white != nullptr);
    white->click();
    QApplication::processEvents();
    QCOMPARE(picker.selectedColor(), QColor(0xff, 0xff, 0xff));
    QVERIFY(picker.paletteGrid()->swatchSelected(8, 0));

    QVERIFY(custom->styleSheet().isEmpty());
    QVERIFY(ok->styleSheet().isEmpty());
    QVERIFY(cancel->styleSheet().isEmpty());
    QVERIFY(!custom->styleSheet().contains(QStringLiteral("#ffc107")));
    QVERIFY(!ok->styleSheet().contains(QStringLiteral("#ffffff")));

    combo->setCurrentIndex(1);
    QApplication::processEvents();
    QCOMPARE(picker.selectedColor(), QColor(0xff, 0xff, 0xff));
    auto *gnome_white = picker.findChild<QToolButton *>(QStringLiteral("gnomeSwatch_7_0"));
    QVERIFY(gnome_white != nullptr);
    QCOMPARE(picker.paletteGrid()->swatchColor(7, 0), QColor(0xff, 0xff, 0xff));
    QVERIFY(picker.paletteGrid()->swatchSelected(7, 0));

    nanovna::GnomeColorPickerDialog restored(QColor(0x42, 0xa5, 0xf5));
    QCOMPARE(restored.colorPaletteId(), nanovna::ColorPaletteId::GnomeHig);
    auto *restored_combo = restored.findChild<QComboBox *>(QStringLiteral("gnomePaletteCombo"));
    QVERIFY(restored_combo != nullptr);
    QCOMPARE(restored_combo->currentText(), QStringLiteral("GNOME HIG"));
    auto *restored_blue = restored.findChild<QToolButton *>(QStringLiteral("gnomeSwatch_0_2"));
    QVERIFY(restored_blue != nullptr);
    QCOMPARE(restored.paletteGrid()->swatchColor(0, 2), QColor(0x35, 0x84, 0xe4));
}

void TestPopoutTraceStyle::reopenTraceStyleDialogCancelStillReverts()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::TraceStyleDialog *dialog = window.traceStyleDialog();
    QVERIFY(dialog != nullptr);
    QVERIFY(selectTraceNamed(dialog, QStringLiteral("Primary Trace")));
    auto *width = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth"));
    auto *apply = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleApply"));
    QVERIFY(width != nullptr);
    QVERIFY(apply != nullptr);
    width->setValue(4.0);
    apply->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, 4.0);

    width->setValue(1.2);
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, 1.2);
    window.showTraceStyleDialog();
    QApplication::processEvents();
    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, 4.0);
}

void TestPopoutTraceStyle::typingDecimalLineWidthKeepsFraction()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::TraceStyleDialog *dialog = window.traceStyleDialog();
    QVERIFY(dialog != nullptr);
    QVERIFY(selectTraceNamed(dialog, QStringLiteral("Primary Trace")));
    auto *width = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth"));
    QVERIFY(width != nullptr);
    const QString typed =
        nanovna::scenario::typeSpinKeys(width, QStringLiteral("3.5"), QStringLiteral("traceLineWidth"),
                                        nanovna::scenario::TypingCommit::None);
    QVERIFY2(typed.isEmpty(), qPrintable(typed));
    QCOMPARE(width->value(), 3.5);
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, 3.5);
}

void TestPopoutTraceStyle::themeSwitchUpdatesOpenTraceStyleDialog()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::TraceStyleDialog *dialog = window.traceStyleDialog();
    QVERIFY(dialog != nullptr);
    QAction *light = findAction(&window, QStringLiteral("Light theme"));
    QVERIFY(light != nullptr);
    light->trigger();
    QApplication::processEvents();

    QCOMPARE(window.currentTraceStyles().primary.lineColor, QColor(0x1a, 0x5f, 0xb4));
    QCOMPARE(dialog->styles().primary.lineColor, QColor(0x1a, 0x5f, 0xb4));
    auto *reset = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleReset"));
    QVERIFY(reset != nullptr);
    reset->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles(), nanovna::defaultTraceStyles(nanovna::ChartThemeMode::Light));
    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    QVERIFY(cancel != nullptr);
}

void TestPopoutTraceStyle::customizedWidthStillFollowsThemeColors()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::TraceStyleSet styles = window.currentTraceStyles();
    styles.primary.lineWidth = 3.5;
    window.setTraceStyles(styles);
    QAction *light = findAction(&window, QStringLiteral("Light theme"));
    QVERIFY(light != nullptr);
    light->trigger();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, 3.5);
    QCOMPARE(window.currentTraceStyles().primary.lineColor, QColor(0x1a, 0x5f, 0xb4));
    QCOMPARE(window.currentTraceStyles().reference.lineColor, QColor(0xe5, 0xa5, 0x0a));
}

void TestPopoutTraceStyle::themeOnlyDisplayChangeKeepsPopout()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();
    window.popOutChartPane(1);
    QApplication::processEvents();
    QVERIFY(window.isChartPanePoppedOut(1));

    nanovna::DisplayLayout layout = window.currentDisplayLayout();
    layout.theme = nanovna::ChartThemeMode::Light;
    window.setDisplayLayout(layout);
    QApplication::processEvents();
    QVERIFY(window.isChartPanePoppedOut(1));
    QVERIFY(window.chartPopoutWindow(1) != nullptr);
    QCOMPARE(window.chartPane(1)->theme().mode, nanovna::ChartThemeMode::Light);
}

void TestPopoutTraceStyle::closeRevertsUnconfirmedTracePreview()
{
    QSettings settings;
    settings.clear();

    auto *window = new nanovna::MainWindow();
    window->show();
    QApplication::processEvents();
    const nanovna::TraceStyleSet defaults = window->currentTraceStyles();
    nanovna::TraceStyleDialog *dialog = window->traceStyleDialog();
    QVERIFY(dialog != nullptr);
    QVERIFY(selectTraceNamed(dialog, QStringLiteral("Primary Trace")));
    auto *width = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth"));
    QVERIFY(width != nullptr);
    width->setValue(4.5);
    QApplication::processEvents();
    QCOMPARE(window->currentTraceStyles().primary.lineWidth, 4.5);
    window->close();
    QApplication::processEvents();
    delete window;
    QApplication::processEvents();

    const nanovna::TraceStyleSet loaded =
        nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark);
    QCOMPARE(loaded.primary.lineWidth, defaults.primary.lineWidth);
}

void TestPopoutTraceStyle::colorPickerButtonsStayThemed()
{
    QSettings settings;
    settings.clear();

    nanovna::TraceStyleDialog dialog(nanovna::defaultTraceStyles(nanovna::ChartThemeMode::Dark),
                                     nanovna::ChartThemeMode::Dark);
    auto *line = dialog.findChild<nanovna::ColorSwatchButton *>(QStringLiteral("traceLineColor"));
    auto *marker = dialog.findChild<nanovna::ColorSwatchButton *>(QStringLiteral("traceMarkerColor"));
    QVERIFY(line != nullptr);
    QVERIFY(marker != nullptr);
    QCOMPARE(line->objectName(), QStringLiteral("traceLineColor"));
    QVERIFY(line->styleSheet().contains(QStringLiteral("QPushButton {")));
    QVERIFY(line->styleSheet().contains(QStringLiteral("#99c1f1")));
    QVERIFY(!line->styleSheet().contains(QStringLiteral("#colorSwatchButton")));
    QVERIFY(marker->styleSheet().contains(QStringLiteral("#99c1f1")));

    nanovna::GnomeColorPickerDialog picker(QColor(0xff, 0xff, 0xff));
    auto *custom = picker.findChild<QPushButton *>(QStringLiteral("gnomeCustomColor"));
    auto *ok = picker.findChild<QPushButton *>(QStringLiteral("gnomeColorPickerOk"));
    auto *cancel = picker.findChild<QPushButton *>(QStringLiteral("gnomeColorPickerCancel"));
    QVERIFY(custom != nullptr);
    QVERIFY(ok != nullptr);
    QVERIFY(cancel != nullptr);
    QVERIFY(!custom->styleSheet().contains(QStringLiteral("#ff7800")));
    QVERIFY(custom->styleSheet().isEmpty());
    QVERIFY(ok->styleSheet().isEmpty());
    QVERIFY(cancel->styleSheet().isEmpty());
    auto *white = picker.findChild<QToolButton *>(QStringLiteral("gnomeSwatch_8_0"));
    QVERIFY(white != nullptr);
    QCOMPARE(picker.paletteGrid()->swatchColor(8, 0), QColor(0xff, 0xff, 0xff));
    QVERIFY(picker.paletteGrid()->swatchSelected(8, 0));
}

void TestPopoutTraceStyle::pointMarkerAndHalfPixelSize()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::TraceStyleDialog *dialog = window.traceStyleDialog();
    QVERIFY(dialog != nullptr);
    QVERIFY(selectTraceNamed(dialog, QStringLiteral("Primary Trace")));
    auto *shape = dialog->findChild<QComboBox *>(QStringLiteral("traceMarkerShape"));
    auto *size = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceMarkerSize"));
    QVERIFY(shape != nullptr);
    QVERIFY(size != nullptr);
    QCOMPARE(shape->itemText(0), QStringLiteral("None"));
    QCOMPARE(shape->itemText(1), QStringLiteral("Point"));
    QCOMPARE(shape->itemText(2), QStringLiteral("Open Circle"));
    QCOMPARE(shape->itemText(3), QStringLiteral("Filled Circle"));
    QCOMPARE(size->minimum(), nanovna::kTraceMarkerSizeMin);

    shape->setCurrentIndex(shape->findData(static_cast<int>(nanovna::PointMarkerShape::Point)));
    const QString typed =
        nanovna::scenario::typeSpinKeys(size, QStringLiteral("0.5"), QStringLiteral("traceMarkerSize"),
                                        nanovna::scenario::TypingCommit::None);
    QVERIFY2(typed.isEmpty(), qPrintable(typed));
    QCOMPARE(size->value(), 0.5);
    QCOMPARE(window.currentTraceStyles().primary.markerShape, nanovna::PointMarkerShape::Point);
    QCOMPARE(window.currentTraceStyles().primary.markerSize, 0.5);

    auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleOk"));
    QVERIFY(ok != nullptr);
    ok->click();
    QApplication::processEvents();
    const nanovna::TraceStyleSet loaded =
        nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark);
    QCOMPARE(loaded.primary.markerShape, nanovna::PointMarkerShape::Point);
    QCOMPARE(loaded.primary.markerSize, 0.5);
}

void TestPopoutTraceStyle::threeTraceChartListsTertiaryAndReverts()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    window.setChartPaneKind(1, nanovna::ChartKind::RealImagS11);
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    nanovna::PaneOverlaySettings overlay;
    overlay.signal = nanovna::OverlaySignal::S11Phase;
    overlay.axis = nanovna::OverlayAxis::RightY;
    chart->setOverlaySettings(overlay);
    chart->setPortSweeps(sampleS11(), sampleS21(), {}, {});
    chart->setLiveData(sampleS11());
    QApplication::processEvents();

    const auto entries = chart->traceStyleEntries();
    QCOMPARE(static_cast<int>(entries.size()), 3);
    QCOMPARE(entries[0].name, QStringLiteral("S11 Real (Left Y)"));
    QCOMPARE(entries[1].name, QStringLiteral("S11 Imag (Left Y)"));
    QCOMPARE(entries[2].name, QStringLiteral("S11 Phase (Right Y)"));
    QCOMPARE(entries[2].slot, nanovna::TraceStyleSlot::Tertiary);

    window.showTraceStyleDialogForChart(chart);
    QApplication::processEvents();
    nanovna::TraceStyleDialog *dialog = window.findChild<nanovna::TraceStyleDialog *>();
    QVERIFY(dialog != nullptr);
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    QVERIFY(list != nullptr);
    QCOMPARE(list->count(), 3);
    QCOMPARE(list->item(2)->text(), QStringLiteral("S11 Phase (Right Y)"));

    QVERIFY(selectTraceNamed(dialog, QStringLiteral("S11 Phase (Right Y)")));
    auto *width = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth"));
    QVERIFY(width != nullptr);
    width->setValue(4.0);
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().tertiary.lineWidth, 4.0);
    QCOMPARE(chart->traceStyles().tertiary.lineWidth, 4.0);

    auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleOk"));
    QVERIFY(ok != nullptr);
    ok->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().tertiary.lineWidth, 4.0);

    window.showTraceStyleDialogForChart(chart);
    QApplication::processEvents();
    dialog = window.findChild<nanovna::TraceStyleDialog *>();
    QVERIFY(dialog != nullptr);
    QVERIFY(selectTraceNamed(dialog, QStringLiteral("S11 Phase (Right Y)")));
    width = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth"));
    QVERIFY(width != nullptr);
    width->setValue(1.5);
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().tertiary.lineWidth, 1.5);
    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().tertiary.lineWidth, 4.0);
}

void TestPopoutTraceStyle::hideTraceToggleRevertsOnCancel()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::TraceStyleDialog *dialog = window.traceStyleDialog();
    QVERIFY(dialog != nullptr);
    QVERIFY(selectTraceNamed(dialog, QStringLiteral("Primary Trace")));
    auto *hidden = dialog->findChild<QCheckBox *>(QStringLiteral("traceHidden"));
    QVERIFY(hidden != nullptr);
    hidden->setChecked(true);
    QApplication::processEvents();
    QVERIFY(window.currentTraceStyles().primary.hidden);
    QVERIFY(window.chartPane(0)->traceStyles().primary.hidden);

    hidden->setChecked(false);
    QApplication::processEvents();
    QVERIFY(!window.currentTraceStyles().primary.hidden);

    hidden->setChecked(true);
    QApplication::processEvents();
    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QVERIFY(!window.currentTraceStyles().primary.hidden);
}

void TestPopoutTraceStyle::reopenFromAnotherChartUpdatesListWithoutClobberingCancel()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    window.setChartPaneKind(1, nanovna::ChartKind::RealImagS11);
    QApplication::processEvents();

    nanovna::ChartWidget *reim = window.chartPane(1);
    nanovna::ChartWidget *smith = window.chartPane(0);
    QVERIFY(reim != nullptr);
    QVERIFY(smith != nullptr);
    nanovna::PaneOverlaySettings overlay;
    overlay.signal = nanovna::OverlaySignal::S11Phase;
    overlay.axis = nanovna::OverlayAxis::RightY;
    reim->setOverlaySettings(overlay);
    reim->setPortSweeps(sampleS11(), sampleS21(), {}, {});
    reim->setLiveData(sampleS11());
    QApplication::processEvents();

    window.showTraceStyleDialogForChart(reim);
    QApplication::processEvents();
    nanovna::TraceStyleDialog *dialog = window.findChild<nanovna::TraceStyleDialog *>();
    QVERIFY(dialog != nullptr);
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    QVERIFY(list != nullptr);
    QCOMPARE(list->count(), 3);
    QCOMPARE(list->item(2)->text(), QStringLiteral("S11 Phase (Right Y)"));

    QVERIFY(selectTraceNamed(dialog, QStringLiteral("S11 Real (Left Y)")));
    auto *width = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth"));
    QVERIFY(width != nullptr);
    width->setValue(4.5);
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, 4.5);
    const nanovna::TraceStyleSet snapshot = dialog->originalStyles();

    window.showTraceStyleDialogForChart(smith);
    QApplication::processEvents();
    QCOMPARE(dialog->originalStyles(), snapshot);
    list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    QVERIFY(list != nullptr);
    QVERIFY(list->count() >= 1);
    QCOMPARE(list->item(0)->text(), QStringLiteral("S11"));

    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, snapshot.primary.lineWidth);
}

void TestPopoutTraceStyle::typingExtraDecimalDoesNotSnapToMinimum()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::TraceStyleDialog *dialog = window.traceStyleDialog();
    QVERIFY(dialog != nullptr);
    QVERIFY(selectTraceNamed(dialog, QStringLiteral("Primary Trace")));
    auto *width = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth"));
    auto *size = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceMarkerSize"));
    QVERIFY(width != nullptr);
    QVERIFY(size != nullptr);

    // The extra decimal is rejected by the one-decimal spin, so the visible
    // text never becomes "3.55 px". Type the keys without a prefix check and
    // keep the original value assertions.
    nanovna::scenario::TypingRequest width_request;
    width_request.field.widget = width;
    width_request.field.name = QStringLiteral("traceLineWidth");
    width_request.field.committed_updates_per_key = true;
    width_request.text = QStringLiteral("3.55");
    width_request.require_committed_unchanged = false;
    const QString typed_width = nanovna::scenario::typeOneKeyAtATime(width_request);
    QVERIFY2(typed_width.isEmpty(), qPrintable(typed_width));
    QCOMPARE(width->value(), 3.5);
    QVERIFY(width->value() != 0.5);
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, 3.5);

    nanovna::scenario::TypingRequest size_request;
    size_request.field.widget = size;
    size_request.field.name = QStringLiteral("traceMarkerSize");
    size_request.field.committed_updates_per_key = true;
    size_request.text = QStringLiteral("7.25");
    size_request.require_committed_unchanged = false;
    const QString typed_size = nanovna::scenario::typeOneKeyAtATime(size_request);
    QVERIFY2(typed_size.isEmpty(), qPrintable(typed_size));
    QCOMPARE(size->value(), 7.2);
    QVERIFY(size->value() != 0.5);
    QCOMPARE(window.currentTraceStyles().primary.markerSize, 7.2);
}

void TestPopoutTraceStyle::hiddenTraceOmitsHoverReadoutAndClearsStaleHover()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();

    nanovna::ChartWidget *logmag = window.chartPane(1);
    QVERIFY(logmag != nullptr);
    prepareChart(logmag);
    QVERIFY(logmag->liveData().size() >= 2);
    const nanovna::Datapoint sample = logmag->liveData()[1];
    const double logmag_db = 20.0 * std::log10(std::abs(sample.z()));
    const nanovna::PixelPoint logmag_pixel =
        logmag->viewport().dataToPixel(static_cast<double>(sample.freq_hz), logmag_db);
    QTest::mouseMove(logmag, QPoint(static_cast<int>(std::lround(logmag_pixel.x)),
                                    static_cast<int>(std::lround(logmag_pixel.y))));
    QApplication::processEvents();
    QVERIFY(logmag->currentHover().valid);
    QVERIFY(!logmag->currentHover().text.isEmpty());
    QVERIFY(logmag->currentHover().text.contains(QStringLiteral("S11 LogMag")));

    nanovna::TraceStyleSet styles = window.currentTraceStyles();
    styles.primary.hidden = true;
    window.setTraceStyles(styles);
    QApplication::processEvents();
    QVERIFY(!logmag->currentHover().valid);
    QVERIFY(logmag->currentHover().text.isEmpty());
}

void TestPopoutTraceStyle::smithAndLogMagTraceListEntries()
{
    nanovna::SmithChart smith;
    smith.setPortSweeps(sampleS11(), sampleS21(), {}, {});
    smith.setLiveData(sampleS11());
    auto smith_entries = smith.traceStyleEntries();
    QCOMPARE(static_cast<int>(smith_entries.size()), 1);
    QCOMPARE(smith_entries[0].name, QStringLiteral("S11"));

    smith.setOverlayS21(true);
    smith_entries = smith.traceStyleEntries();
    QCOMPARE(static_cast<int>(smith_entries.size()), 2);
    QCOMPARE(smith_entries[0].name, QStringLiteral("S11"));
    QCOMPARE(smith_entries[1].name, QStringLiteral("S21"));
    QCOMPARE(smith_entries[1].slot, nanovna::TraceStyleSlot::Overlay);

    nanovna::LogMagChart logmag;
    logmag.setChartKind(nanovna::ChartKind::LogMagS11);
    logmag.setPortSweeps(sampleS11(), sampleS21(), {}, {});
    logmag.setLiveData(sampleS11());
    nanovna::PaneOverlaySettings overlay;
    overlay.signal = nanovna::OverlaySignal::S11Phase;
    overlay.axis = nanovna::OverlayAxis::RightY;
    logmag.setOverlaySettings(overlay);
    const auto logmag_entries = logmag.traceStyleEntries();
    QCOMPARE(static_cast<int>(logmag_entries.size()), 2);
    QCOMPARE(logmag_entries[0].name, QStringLiteral("S11 LogMag (Left Y)"));
    QCOMPARE(logmag_entries[1].name, QStringLiteral("S11 Phase (Right Y)"));
    QCOMPARE(logmag_entries[1].slot, nanovna::TraceStyleSlot::Overlay);

    smith.setPortSweeps(sampleS11(), sampleS21(), sampleS11(), sampleS21());
    smith.setReferenceData(sampleS11());
    smith_entries = smith.traceStyleEntries();
    QCOMPARE(smith_entries.back().name, QStringLiteral("Reference"));
    logmag.setPortSweeps(sampleS11(), sampleS21(), sampleS11(), sampleS21());
    logmag.setReferenceData(sampleS11());
    const auto logmag_with_ref = logmag.traceStyleEntries();
    QCOMPARE(logmag_with_ref.back().name, QStringLiteral("Reference"));
}

void TestPopoutTraceStyle::overlayChangeRefreshesOpenTraceStyleList()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleS11(), sampleS21());
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    window.showTraceStyleDialogForChart(chart);
    QApplication::processEvents();
    nanovna::TraceStyleDialog *dialog = window.findChild<nanovna::TraceStyleDialog *>();
    QVERIFY(dialog != nullptr);
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    QVERIFY(list != nullptr);
    QCOMPARE(list->count(), 1);
    QCOMPARE(list->item(0)->text(), QStringLiteral("S11 LogMag"));

    QVERIFY(selectTraceNamed(dialog, QStringLiteral("S11 LogMag")));
    auto *width = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth"));
    QVERIFY(width != nullptr);
    width->setValue(4.5);
    QApplication::processEvents();
    const nanovna::TraceStyleSet snapshot = dialog->originalStyles();

    nanovna::PaneOverlaySettings overlay;
    overlay.signal = nanovna::OverlaySignal::S11Phase;
    overlay.axis = nanovna::OverlayAxis::RightY;
    chart->setOverlaySettings(overlay);
    QApplication::processEvents();

    list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    QVERIFY(list != nullptr);
    QCOMPARE(list->count(), 2);
    QCOMPARE(list->item(0)->text(), QStringLiteral("S11 LogMag (Left Y)"));
    QCOMPARE(list->item(1)->text(), QStringLiteral("S11 Phase (Right Y)"));
    QCOMPARE(dialog->originalStyles(), snapshot);

    auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
    QVERIFY(cancel != nullptr);
    cancel->click();
    QApplication::processEvents();
    QCOMPARE(window.currentTraceStyles().primary.lineWidth, snapshot.primary.lineWidth);
}

void TestPopoutTraceStyle::dialogNotesGlobalTraceStyleScope()
{
    nanovna::TraceStyleDialog dialog(nanovna::defaultTraceStyles(nanovna::ChartThemeMode::Dark),
                                     nanovna::ChartThemeMode::Dark);
    auto *note = dialog.findChild<QLabel *>(QStringLiteral("traceStyleScopeNote"));
    QVERIFY(note != nullptr);
    QCOMPARE(note->text(), QStringLiteral("Trace styles apply to all charts."));
}

QTEST_MAIN(TestPopoutTraceStyle)
#include "test_popout_trace_style.moc"
