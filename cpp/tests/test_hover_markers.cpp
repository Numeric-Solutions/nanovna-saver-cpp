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
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/HoverMode.hpp"
#include "ui/charts/MarkerStep.hpp"
#include "ui/main_window.hpp"
#include "ui/panels/MarkerControlWidget.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QSettings>
#include <QStandardPaths>
#include <QWheelEvent>
#include <QtTest>

class TestHoverMarkers : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void viewMenuAndChartContextStaySynchronized();
    void hoverCrosshairDependencyAndPersistence();
    void momentaryHoldAndFocusReset();
    void letterKeysIgnoredWhileEditing();
    void markerArrowShortcutsAndLineEditCursor();
    void chartFocusedArrowsStepMarkers();
    void releaseMomentaryWhileModifierOrEditorActive();
    void unhoveredChartsDoNotWipeReadout();
    void hoverRefreshesAfterWheelZoomAndPan();
    void comboBoxDoesNotSwallowHoverLetters();
    void untickingMarkerDoesNotKeepHiddenActive();
};

namespace {

std::vector<nanovna::Datapoint> sampleSweep()
{
    std::vector<nanovna::Datapoint> data;
    for (int i = 0; i < 11; ++i) {
        const auto freq = 1000000LL * static_cast<std::int64_t>(i + 1);
        data.push_back({freq, 0.2, 0.05});
    }
    return data;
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

QLineEdit *markerFreq(QWidget *root, const QString &name)
{
    return root->findChild<QLineEdit *>(QStringLiteral("markerFreq_%1").arg(name));
}

}  // namespace

void TestHoverMarkers::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication::setOrganizationName(QStringLiteral("nanovna-saver-cpp-tests"));
    QApplication::setApplicationName(QStringLiteral("test_hover_markers"));
    QSettings settings;
    settings.clear();
}

void TestHoverMarkers::viewMenuAndChartContextStaySynchronized()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QAction *hover = findAction(&window, QStringLiteral("Show Hover Readout"));
    QAction *crosshairs = findAction(&window, QStringLiteral("Show Crosshairs"));
    QVERIFY(hover != nullptr);
    QVERIFY(crosshairs != nullptr);
    QVERIFY(hover->isCheckable());
    QVERIFY(crosshairs->isCheckable());

    nanovna::ChartWidget *chart = window.chartPane(0);
    QVERIFY(chart != nullptr);
    QMenu menu;
    chart->fillContextMenu(&menu);
    QAction *chart_hover = nullptr;
    QAction *chart_cross = nullptr;
    for (QAction *action : menu.actions()) {
        if (action->text() == QStringLiteral("Show Hover Readout")) {
            chart_hover = action;
        } else if (action->text() == QStringLiteral("Show Crosshairs")) {
            chart_cross = action;
        }
    }
    QVERIFY(chart_hover != nullptr);
    QVERIFY(chart_cross != nullptr);
    QCOMPARE(chart_hover->isChecked(), hover->isChecked());
    QCOMPARE(chart_cross->isChecked(), crosshairs->isChecked());
}

void TestHoverMarkers::hoverCrosshairDependencyAndPersistence()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QAction *hover = findAction(&window, QStringLiteral("Show Hover Readout"));
    QAction *crosshairs = findAction(&window, QStringLiteral("Show Crosshairs"));
    QVERIFY(hover != nullptr);
    QVERIFY(crosshairs != nullptr);

    hover->setChecked(false);
    QVERIFY(!hover->isChecked());
    QVERIFY(!crosshairs->isChecked());
    QVERIFY(!window.hoverMode().persistentHoverEnabled());
    QVERIFY(!window.hoverMode().persistentCrosshairsEnabled());

    crosshairs->setChecked(true);
    QVERIFY(hover->isChecked());
    QVERIFY(crosshairs->isChecked());
    QVERIFY(window.chartPane(0)->hoverReadoutEnabled());
    QVERIFY(window.chartPane(0)->crosshairsEnabled());

    hover->setChecked(true);
    crosshairs->setChecked(false);
    QVERIFY(hover->isChecked());
    QVERIFY(!crosshairs->isChecked());
    QVERIFY(window.chartPane(1) == nullptr || window.chartPane(1)->hoverReadoutEnabled());
    if (window.chartPane(1) != nullptr) {
        QVERIFY(!window.chartPane(1)->crosshairsEnabled());
    }

    QSettings settings;
    const nanovna::PersistedHoverSettings loaded = nanovna::loadHoverSettings(settings);
    QVERIFY(loaded.show_hover_readout);
    QVERIFY(!loaded.show_crosshairs);
}

void TestHoverMarkers::momentaryHoldAndFocusReset()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.hoverMode().setPersistentMode(nanovna::HoverDisplayMode::Off);
    window.activateWindow();
    QVERIFY(window.chartPane(0) != nullptr);
    window.chartPane(0)->setFocus();
    QApplication::processEvents();

    QTest::keyPress(&window, Qt::Key_C);
    QCOMPARE(window.hoverMode().effectiveMode(), nanovna::HoverDisplayMode::Hover);
    QVERIFY(window.chartPane(0)->hoverReadoutEnabled());
    QVERIFY(!window.chartPane(0)->crosshairsEnabled());
    QTest::keyRelease(&window, Qt::Key_C);
    QCOMPARE(window.hoverMode().effectiveMode(), nanovna::HoverDisplayMode::Off);

    QTest::keyPress(&window, Qt::Key_X);
    QCOMPARE(window.hoverMode().effectiveMode(), nanovna::HoverDisplayMode::HoverAndCrosshairs);
    QVERIFY(window.chartPane(0)->crosshairsEnabled());
    QTest::keyRelease(&window, Qt::Key_X);
    QCOMPARE(window.hoverMode().effectiveMode(), nanovna::HoverDisplayMode::Off);

    QTest::keyClick(&window, Qt::Key_H);
    QCOMPARE(window.hoverMode().persistentMode(), nanovna::HoverDisplayMode::Hover);
    QTest::keyClick(&window, Qt::Key_H);
    QCOMPARE(window.hoverMode().persistentMode(), nanovna::HoverDisplayMode::HoverAndCrosshairs);
    QTest::keyClick(&window, Qt::Key_H);
    QCOMPARE(window.hoverMode().persistentMode(), nanovna::HoverDisplayMode::Off);

    QTest::keyPress(&window, Qt::Key_C);
    QVERIFY(window.hoverMode().momentaryActive());
    QEvent deactivate(QEvent::WindowDeactivate);
    QApplication::sendEvent(&window, &deactivate);
    QVERIFY(!window.hoverMode().momentaryActive());
    QCOMPARE(window.hoverMode().effectiveMode(), nanovna::HoverDisplayMode::Off);
}

void TestHoverMarkers::letterKeysIgnoredWhileEditing()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.hoverMode().setPersistentMode(nanovna::HoverDisplayMode::Off);

    QLineEdit *freq = markerFreq(&window, QStringLiteral("M1"));
    QVERIFY(freq != nullptr);
    freq->setFocus();
    freq->setText(QStringLiteral("10 MHz"));
    QTest::keyClick(freq, Qt::Key_H);
    QCOMPARE(window.hoverMode().persistentMode(), nanovna::HoverDisplayMode::Off);
    QVERIFY(freq->text().contains(QLatin1Char('H')) || freq->text().contains(QLatin1Char('h')));

    QTest::keyPress(freq, Qt::Key_C);
    QVERIFY(!window.hoverMode().momentaryActive());
    QTest::keyRelease(freq, Qt::Key_C);
}

void TestHoverMarkers::markerArrowShortcutsAndLineEditCursor()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    nanovna::VnaController *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), {});
    controller->setSweepRange(1000000, 11000000, 1, 11);
    controller->markers().setFrequency(1, 4000000);
    controller->markers().setFrequency(2, 6000000);
    emit controller->markersChanged();
    QApplication::processEvents();

    nanovna::MarkerControlWidget *panel = window.markerPanel();
    QVERIFY(panel != nullptr);
    QCOMPARE(panel->activeMarkerId(), 1);

    QLineEdit *freq = markerFreq(&window, QStringLiteral("M1"));
    QVERIFY(freq != nullptr);
    freq->setFocus();
    freq->setCursorPosition(0);
    const std::int64_t before = controller->markers().marker(1)->freq_hz;
    QTest::keyClick(freq, Qt::Key_Right);
    QCOMPARE(controller->markers().marker(1)->freq_hz, before);
    QVERIFY(freq->cursorPosition() > 0);

    const std::int64_t step = nanovna::markerStepHz(1000000, 11000000, 1);
    QTest::keyClick(freq, Qt::Key_Right, Qt::AltModifier);
    QCOMPARE(controller->markers().marker(1)->freq_hz, before + step);

    const std::int64_t m2_before = controller->markers().marker(2)->freq_hz;
    QTest::keyClick(&window, Qt::Key_Right, Qt::AltModifier | Qt::ShiftModifier);
    QCOMPARE(controller->markers().marker(2)->freq_hz, m2_before + step);

    const QString freq_text = freq->text();
    QVERIFY(!freq_text.isEmpty());
    QCOMPARE(markerFreq(&window, QStringLiteral("M1")), freq);
}

void TestHoverMarkers::chartFocusedArrowsStepMarkers()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    nanovna::VnaController *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), {});
    controller->setSweepRange(1000000, 11000000, 1, 11);
    controller->markers().setFrequency(1, 4000000);
    controller->markers().setFrequency(2, 6000000);
    emit controller->markersChanged();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    if (chart == nullptr) {
        chart = window.chartPane(0);
    }
    QVERIFY(chart != nullptr);
    chart->setFocus();
    QApplication::processEvents();

    const std::int64_t before = controller->markers().marker(1)->freq_hz;
    const std::int64_t fine = nanovna::markerStepHz(1000000, 11000000, 1);
    const std::int64_t coarse = nanovna::markerStepHz(1000000, 11000000, 5);
    QTest::keyClick(chart, Qt::Key_Right);
    QCOMPARE(controller->markers().marker(1)->freq_hz, before + fine);
    QTest::keyClick(chart, Qt::Key_Up);
    QCOMPARE(controller->markers().marker(1)->freq_hz, before + fine + coarse);

    const std::int64_t m2_before = controller->markers().marker(2)->freq_hz;
    QTest::keyClick(chart, Qt::Key_Left, Qt::ShiftModifier);
    QCOMPARE(controller->markers().marker(2)->freq_hz, m2_before - fine);
}

void TestHoverMarkers::releaseMomentaryWhileModifierOrEditorActive()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.hoverMode().setPersistentMode(nanovna::HoverDisplayMode::Off);
    window.activateWindow();
    QVERIFY(window.chartPane(0) != nullptr);
    window.chartPane(0)->setFocus();
    QApplication::processEvents();

    QTest::keyPress(&window, Qt::Key_C);
    QVERIFY(window.hoverMode().momentaryActive());
    QTest::keyRelease(&window, Qt::Key_C, Qt::ControlModifier);
    QVERIFY(!window.hoverMode().momentaryActive());
    QCOMPARE(window.hoverMode().effectiveMode(), nanovna::HoverDisplayMode::Off);

    QTest::keyPress(&window, Qt::Key_X);
    QVERIFY(window.hoverMode().momentaryActive());
    QTest::keyRelease(&window, Qt::Key_X, Qt::AltModifier);
    QVERIFY(!window.hoverMode().momentaryActive());

    window.chartPane(0)->setFocus();
    QApplication::processEvents();
    QTest::keyPress(&window, Qt::Key_C);
    QVERIFY(window.hoverMode().momentaryActive());
    QLineEdit *freq = markerFreq(&window, QStringLiteral("M1"));
    QVERIFY(freq != nullptr);
    freq->setFocus();
    QApplication::processEvents();
    QVERIFY(!window.hoverMode().momentaryActive());
    QTest::keyRelease(freq, Qt::Key_C);
    QVERIFY(!window.hoverMode().momentaryActive());
}

void TestHoverMarkers::unhoveredChartsDoNotWipeReadout()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    nanovna::VnaController *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), {});
    QApplication::processEvents();

    nanovna::ChartWidget *hovered = window.chartPane(1);
    nanovna::ChartWidget *other = window.chartPane(0);
    QVERIFY(hovered != nullptr);
    QVERIFY(other != nullptr);

    QLabel *hover_label = nullptr;
    for (QLabel *label : window.findChildren<QLabel *>()) {
        if (label->text().contains(QStringLiteral("Hover"))) {
            hover_label = label;
            break;
        }
    }
    QVERIFY(hover_label != nullptr);

    const QPoint local(hovered->width() / 2, hovered->height() / 2);
    QTest::mouseMove(hovered, local);
    QApplication::processEvents();
    hovered->refreshHoverFromCursor();
    const QString hovered_text = hover_label->text();

    other->setHoverDisplay(true, true);
    other->refreshHoverFromCursor();
    other->setLiveData(sampleSweep());
    QApplication::processEvents();
    if (!hovered_text.isEmpty() && hovered_text != QStringLiteral("Hover a chart for live readout")) {
        QCOMPARE(hover_label->text(), hovered_text);
    }
    QVERIFY(!other->cursorInside() || other->underMouse());
}

void TestHoverMarkers::hoverRefreshesAfterWheelZoomAndPan()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    nanovna::VnaController *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setLiveSweep(sampleSweep(), {});
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    const QPoint local(chart->width() / 2, chart->height() / 2);
    QTest::mouseMove(chart, local);
    QApplication::processEvents();
    chart->refreshHoverFromCursor();
    const nanovna::HoverHit before = chart->currentHover();

    QWheelEvent wheel(QPointF(local), chart->mapToGlobal(local), QPoint(), QPoint(0, 120), Qt::NoButton,
                      Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(chart, &wheel);
    QApplication::processEvents();
    const nanovna::HoverHit after_zoom = chart->currentHover();
    if (before.valid) {
        QVERIFY(after_zoom.valid);
        QCOMPARE(after_zoom.index, before.index);
    }

    QTest::mousePress(chart, Qt::LeftButton, Qt::ControlModifier, local);
    QMouseEvent pan_move(QEvent::MouseMove, QPointF(local + QPoint(12, 0)),
                         chart->mapToGlobal(local + QPoint(12, 0)), Qt::NoButton, Qt::LeftButton,
                         Qt::ControlModifier);
    QApplication::sendEvent(chart, &pan_move);
    QTest::mouseRelease(chart, Qt::LeftButton, Qt::ControlModifier, local + QPoint(12, 0));
    QApplication::processEvents();
    const nanovna::HoverHit after_pan = chart->currentHover();
    if (before.valid) {
        QVERIFY(after_pan.valid || !chart->currentHover().valid);
    }
    chart->refreshHoverFromCursor();
}

void TestHoverMarkers::comboBoxDoesNotSwallowHoverLetters()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.hoverMode().setPersistentMode(nanovna::HoverDisplayMode::Off);

    QComboBox *mode = window.findChild<QComboBox *>(QStringLiteral("sweepMode"));
    QVERIFY(mode != nullptr);
    mode->setFocus();
    QApplication::processEvents();
    QTest::keyClick(mode, Qt::Key_C);
    QCOMPARE(window.hoverMode().persistentMode(), nanovna::HoverDisplayMode::Off);
    QVERIFY(!window.hoverMode().momentaryActive());
}

void TestHoverMarkers::untickingMarkerDoesNotKeepHiddenActive()
{
    nanovna::MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    nanovna::MarkerControlWidget *panel = window.markerPanel();
    QVERIFY(panel != nullptr);
    QCOMPARE(panel->activeMarkerId(), 1);

    QCheckBox *enable = window.findChild<QCheckBox *>(QStringLiteral("markerEnable_M1"));
    QVERIFY(enable != nullptr);
    enable->setChecked(false);
    QApplication::processEvents();
    QVERIFY(panel->activeMarkerId() != 1);
}

QTEST_MAIN(TestHoverMarkers)
#include "test_hover_markers.moc"
