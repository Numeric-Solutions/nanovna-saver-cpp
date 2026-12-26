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
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/FrequencyChart.hpp"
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
#include <QTabWidget>
#include <QtTest>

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

}  // namespace

void TestAxisDialog::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication::setOrganizationName(QStringLiteral("nanovna-saver-cpp-tests"));
    QApplication::setApplicationName(QStringLiteral("test_axis_dialog"));
    QSettings settings;
    settings.clear();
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
    auto *auto_y = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"));
    auto *ymin = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin"));
    auto *ymax = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMax"));
    QVERIFY(auto_y != nullptr);
    QVERIFY(ymin != nullptr);
    QVERIFY(ymax != nullptr);
    auto_y->setChecked(false);
    QApplication::processEvents();
    ymin->setFocus();
    ymin->selectAll();
    QTest::keyClicks(ymin, QStringLiteral("-45.5"));
    ymax->setFocus();
    ymax->selectAll();
    QTest::keyClicks(ymax, QStringLiteral("12.5"));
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
    QTest::mousePress(chart, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(chart, end);
    QTest::mouseRelease(chart, Qt::LeftButton, Qt::NoModifier, end);
    QApplication::processEvents();
    QVERIFY(!chart->viewport().autoRangeX());
    chart->resetZoom();
    QVERIFY(chart->viewport().autoRangeX());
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

QTEST_MAIN(TestAxisDialog)
#include "test_axis_dialog.moc"
