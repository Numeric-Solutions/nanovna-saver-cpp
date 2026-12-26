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
#include "ui/charts/ChartPopoutWindow.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/TraceStyle.hpp"
#include "ui/dialogs/GnomeColorPicker.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "ui/main_window.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QToolButton>
#include <QtTest>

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

}  // namespace

void TestPopoutTraceStyle::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication::setOrganizationName(QStringLiteral("nanovna-saver-cpp-tests"));
    QApplication::setApplicationName(QStringLiteral("test_popout_trace_style"));
    QSettings settings;
    settings.clear();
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

    auto *width = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("primaryLineWidth"));
    auto *style = dialog->findChild<QComboBox *>(QStringLiteral("primaryLineStyle"));
    auto *connected = dialog->findChild<QCheckBox *>(QStringLiteral("primaryConnected"));
    auto *shape = dialog->findChild<QComboBox *>(QStringLiteral("primaryMarkerShape"));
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
    shape->setCurrentIndex(static_cast<int>(nanovna::PointMarkerShape::Square));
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
}

void TestPopoutTraceStyle::gnomePickerHasFortyFiveSwatches()
{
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
}

QTEST_MAIN(TestPopoutTraceStyle)
#include "test_popout_trace_style.moc"
