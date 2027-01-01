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
#include "ui/main_window.hpp"
#include "ui/panels/SerialControlWidget.hpp"
#include "ui/panels/SweepControlWidget.hpp"

#include <QApplication>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QtTest>

class TestSweepPanel : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void pointsPerSegAndTotalUpdateAcrossEdits();
    void totalUpdatesOnSettingsRestore();
    void medianOddCountEnforcement();
    void combineModeSettingsRoundTrip();
    void freezeHiddenInSingleAndClearedWhenEnteringSingle();
    void switchingToSingleStopsRunningContinuousSweep();
    void destroyWhileAveragesFocused();
    void totalUsesSnappedDevicePointsWhenConnected();
    void pointsSegStepsThroughValidDeviceCounts();
    void destroyMainWindowWhilePointsFocused();
};

namespace {

QLabel *formLabelFor(QWidget *root, QWidget *field)
{
    for (QFormLayout *form : root->findChildren<QFormLayout *>()) {
        if (QWidget *label = form->labelForField(field)) {
            return qobject_cast<QLabel *>(label);
        }
    }
    return nullptr;
}

}  // namespace

void TestSweepPanel::initTestCase()
{
    nanovna::scenario::isolateProcessSettings(QStringLiteral("test_sweep_panel"));
}

void TestSweepPanel::pointsPerSegAndTotalUpdateAcrossEdits()
{
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *points = window.findChild<QSpinBox *>(QStringLiteral("serialPoints"));
    auto *segments = window.findChild<QSpinBox *>(QStringLiteral("sweepSegments"));
    auto *total = window.findChild<QLabel *>(QStringLiteral("sweepTotalPoints"));
    QVERIFY(points != nullptr);
    QVERIFY(segments != nullptr);
    QVERIFY(total != nullptr);

    QLabel *points_label = formLabelFor(&window, points);
    QVERIFY(points_label != nullptr);
    QCOMPARE(points_label->text(), QStringLiteral("Points/Seg"));
    QVERIFY(points->toolTip().contains(QStringLiteral("Points per hardware sweep segment")));
    QVERIFY(points->toolTip().contains(QStringLiteral("PLL")));

    QCOMPARE(total->text(), QStringLiteral("101 pts"));
    QLabel *total_label = formLabelFor(&window, total);
    QVERIFY(total_label != nullptr);
    QCOMPARE(total_label->text(), QStringLiteral("Total"));
    points->setValue(201);
    QCOMPARE(total->text(), QStringLiteral("201 pts"));
    segments->setValue(3);
    QCOMPARE(total->text(), QStringLiteral("603 pts"));
    points->setValue(101);
    segments->setValue(2);
    QCOMPARE(total->text(), QStringLiteral("202 pts"));
}

void TestSweepPanel::totalUpdatesOnSettingsRestore()
{
    QSettings settings;
    settings.clear();
    nanovna::PersistedSweepSettings sweep;
    sweep.points = 201;
    sweep.segments = 4;
    sweep.mode = nanovna::SweepMode::Continuous;
    nanovna::saveSweepSettings(settings, sweep);
    settings.sync();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *points = window.findChild<QSpinBox *>(QStringLiteral("serialPoints"));
    auto *segments = window.findChild<QSpinBox *>(QStringLiteral("sweepSegments"));
    auto *total = window.findChild<QLabel *>(QStringLiteral("sweepTotalPoints"));
    QVERIFY(points != nullptr);
    QVERIFY(segments != nullptr);
    QVERIFY(total != nullptr);
    QCOMPARE(points->value(), 201);
    QCOMPARE(segments->value(), 4);
    QCOMPARE(total->text(), QStringLiteral("804 pts"));
}

void TestSweepPanel::medianOddCountEnforcement()
{
    nanovna::VnaController controller;
    nanovna::SweepControlWidget panel(&controller);
    panel.show();

    auto *combine = panel.findChild<QComboBox *>(QStringLiteral("sweepCombineMode"));
    auto *averages = panel.findChild<QSpinBox *>(QStringLiteral("sweepAverages"));
    QVERIFY(combine != nullptr);
    QVERIFY(averages != nullptr);
    QCOMPARE(combine->currentText(), QStringLiteral("Mean"));
    QCOMPARE(averages->minimum(), 1);
    QCOMPARE(averages->singleStep(), 1);

    averages->setValue(4);
    combine->setCurrentIndex(combine->findText(QStringLiteral("Median")));
    QCOMPARE(averages->minimum(), 3);
    QCOMPARE(averages->maximum(), 63);
    QCOMPARE(averages->singleStep(), 2);
    QCOMPARE(averages->value(), 3);

    averages->stepUp();
    QCOMPARE(averages->value(), 5);
    averages->setValue(8);
    QMetaObject::invokeMethod(averages, "editingFinished");
    QCOMPARE(averages->value(), 7);
    averages->setValue(2);
    QCOMPARE(averages->value(), 3);

    combine->setCurrentIndex(combine->findText(QStringLiteral("Trimmed Mean")));
    QCOMPARE(averages->minimum(), 3);
    QCOMPARE(averages->singleStep(), 1);
    QVERIFY(averages->value() >= 3);

    combine->setCurrentIndex(combine->findText(QStringLiteral("Mean")));
    QCOMPARE(averages->minimum(), 1);
    QCOMPARE(averages->maximum(), 64);
    QCOMPARE(averages->singleStep(), 1);

    nanovna::PersistedSweepSettings saved;
    saved.combine_mode = nanovna::AverageCombineMode::Median;
    saved.avg_count = 4;
    panel.applyPersisted(saved);
    QCOMPARE(combine->currentText(), QStringLiteral("Median"));
    QCOMPARE(averages->value(), 3);
    QCOMPARE(averages->singleStep(), 2);
}

void TestSweepPanel::combineModeSettingsRoundTrip()
{
    QSettings settings;
    settings.clear();
    nanovna::PersistedSweepSettings sweep;
    sweep.combine_mode = nanovna::AverageCombineMode::Median;
    sweep.avg_count = 5;
    sweep.mode = nanovna::SweepMode::Average;
    nanovna::saveSweepSettings(settings, sweep);
    settings.sync();

    nanovna::MainWindow window;
    auto *combine = window.findChild<QComboBox *>(QStringLiteral("sweepCombineMode"));
    auto *averages = window.findChild<QSpinBox *>(QStringLiteral("sweepAverages"));
    QVERIFY(combine != nullptr);
    QVERIFY(averages != nullptr);
    QCOMPARE(combine->currentText(), QStringLiteral("Median"));
    QCOMPARE(averages->value(), 5);
    QCOMPARE(averages->singleStep(), 2);
}

void TestSweepPanel::freezeHiddenInSingleAndClearedWhenEnteringSingle()
{
    nanovna::VnaController controller;
    nanovna::SweepControlWidget panel(&controller);
    panel.show();

    auto *mode = panel.findChild<QComboBox *>(QStringLiteral("sweepMode"));
    auto *freeze = panel.findChild<QPushButton *>(QStringLiteral("sweepFreeze"));
    QVERIFY(mode != nullptr);
    QVERIFY(freeze != nullptr);
    QCOMPARE(mode->currentText(), QStringLiteral("Single"));
    QVERIFY(freeze->isHidden());

    mode->setCurrentIndex(mode->findText(QStringLiteral("Continuous")));
    QVERIFY(!freeze->isHidden());
    freeze->setChecked(true);
    QVERIFY(controller.isFrozen());
    QVERIFY(controller.isPaused());

    mode->setCurrentIndex(mode->findText(QStringLiteral("Single")));
    QVERIFY(freeze->isHidden());
    QVERIFY(!freeze->isChecked());
    QVERIFY(!controller.isFrozen());
    QVERIFY(!controller.isPaused());

    mode->setCurrentIndex(mode->findText(QStringLiteral("Averaged")));
    QVERIFY(!freeze->isHidden());
    panel.toggleFreezePause();
    QVERIFY(freeze->isChecked());
    mode->setCurrentIndex(mode->findText(QStringLiteral("Single")));
    panel.toggleFreezePause();
    QVERIFY(!controller.isPaused());
    QVERIFY(freeze->isHidden());
}

void TestSweepPanel::switchingToSingleStopsRunningContinuousSweep()
{
    nanovna::VnaController controller;
    nanovna::SerialControlWidget serial(&controller);
    nanovna::SweepControlWidget panel(&controller);
    serial.show();
    panel.show();

    auto *mode = panel.findChild<QComboBox *>(QStringLiteral("sweepMode"));
    auto *freeze = panel.findChild<QPushButton *>(QStringLiteral("sweepFreeze"));
    QVERIFY(mode != nullptr);
    QVERIFY(freeze != nullptr);

    controller.connectReplay();
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    serial.refresh();
    panel.refresh();

    mode->setCurrentIndex(mode->findText(QStringLiteral("Continuous")));
    panel.startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(controller.isSweeping(), 5000);
    QVERIFY(!freeze->isHidden());

    freeze->setChecked(true);
    QVERIFY(controller.isPaused());
    mode->setCurrentIndex(mode->findText(QStringLiteral("Single")));
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    QVERIFY(freeze->isHidden());
    QVERIFY(!controller.isPaused());
    QVERIFY(!controller.isFrozen());

    mode->setCurrentIndex(mode->findText(QStringLiteral("Continuous")));
    panel.startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(controller.isSweeping(), 5000);
    mode->setCurrentIndex(mode->findText(QStringLiteral("Single")));
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    QVERIFY(freeze->isHidden());
    controller.disconnectDevice();
}

void TestSweepPanel::destroyWhileAveragesFocused()
{
    nanovna::VnaController controller;
    auto *panel = new nanovna::SweepControlWidget(&controller);
    panel->show();
    QApplication::processEvents();
    auto *averages = panel->findChild<QSpinBox *>(QStringLiteral("sweepAverages"));
    QVERIFY(averages != nullptr);
    averages->setFocus();
    QApplication::processEvents();
    delete panel;
}

void TestSweepPanel::totalUsesSnappedDevicePointsWhenConnected()
{
    nanovna::VnaController controller;
    nanovna::SerialControlWidget serial(&controller);
    nanovna::SweepControlWidget panel(&controller);
    QObject::connect(&serial, &nanovna::SerialControlWidget::pointsChanged, &panel,
                     &nanovna::SweepControlWidget::setPointsPerSeg);
    serial.show();
    panel.show();

    controller.connectReplay();
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    serial.refresh();
    panel.setPointsPerSeg(serial.points());

    auto *points = serial.findChild<QSpinBox *>(QStringLiteral("serialPoints"));
    auto *total = panel.findChild<QLabel *>(QStringLiteral("sweepTotalPoints"));
    QVERIFY(points != nullptr);
    QVERIFY(total != nullptr);

    points->setValue(150);
    QMetaObject::invokeMethod(points, "editingFinished");
    QCOMPARE(serial.points(), 101);
    QCOMPARE(panel.pointsPerSeg(), 101);
    QCOMPARE(total->text(), QStringLiteral("101 pts"));
    QTRY_COMPARE_WITH_TIMEOUT(controller.sweepSettings().points(), 101, 5000);

    points->setValue(201);
    QMetaObject::invokeMethod(points, "editingFinished");
    QCOMPARE(serial.points(), 201);
    points->setValue(202);
    QMetaObject::invokeMethod(points, "editingFinished");
    QCOMPARE(serial.points(), 201);
    QCOMPARE(panel.pointsPerSeg(), 201);
    QCOMPARE(total->text(), QStringLiteral("201 pts"));
    QTRY_COMPARE_WITH_TIMEOUT(controller.sweepSettings().points(), 201, 5000);

    controller.disconnectDevice();
    serial.refresh();
    controller.connectReplay();
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    serial.refresh();
    panel.setPointsPerSeg(serial.points());
    QCOMPARE(total->text(), QStringLiteral("%1 pts").arg(serial.points()));
    controller.disconnectDevice();
}

void TestSweepPanel::pointsSegStepsThroughValidDeviceCounts()
{
    nanovna::VnaController controller;
    nanovna::SerialControlWidget serial(&controller);
    nanovna::SweepControlWidget panel(&controller);
    QObject::connect(&serial, &nanovna::SerialControlWidget::pointsChanged, &panel,
                     &nanovna::SweepControlWidget::setPointsPerSeg);
    serial.show();
    panel.show();

    controller.connectReplay();
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    serial.refresh();
    panel.setPointsPerSeg(serial.points());

    auto *points = serial.findChild<QSpinBox *>(QStringLiteral("serialPoints"));
    auto *total = panel.findChild<QLabel *>(QStringLiteral("sweepTotalPoints"));
    QVERIFY(points != nullptr);
    QVERIFY(total != nullptr);
    points->setValue(101);
    QMetaObject::invokeMethod(points, "editingFinished");
    QCOMPARE(serial.points(), 101);

    points->stepUp();
    QCOMPARE(serial.points(), 201);
    QCOMPARE(panel.pointsPerSeg(), 201);
    QCOMPARE(total->text(), QStringLiteral("201 pts"));

    points->stepDown();
    QCOMPARE(serial.points(), 101);
    QCOMPARE(total->text(), QStringLiteral("101 pts"));

    points->setValue(201);
    QMetaObject::invokeMethod(points, "editingFinished");
    QCOMPARE(serial.points(), 201);
    const QString typed_points = nanovna::scenario::typeSpinKeys(
        points, QStringLiteral("101"), QStringLiteral("serialPoints"), nanovna::scenario::TypingCommit::Tab);
    QVERIFY2(typed_points.isEmpty(), qPrintable(typed_points));
    QCOMPARE(serial.points(), 101);
    points->setFocus();
    QVERIFY(points->hasFocus());
    QTest::keyClick(points, Qt::Key_PageUp);
    QVERIFY(serial.points() > 101);
    QCOMPARE(panel.pointsPerSeg(), serial.points());
    QCOMPARE(total->text(), QStringLiteral("%1 pts").arg(serial.points()));

    points->setValue(401);
    QMetaObject::invokeMethod(points, "editingFinished");
    QCOMPARE(serial.points(), 401);
    points->stepUp();
    QCOMPARE(serial.points(), 401);
    points->setValue(11);
    QMetaObject::invokeMethod(points, "editingFinished");
    QCOMPARE(serial.points(), 11);
    points->stepDown();
    QCOMPARE(serial.points(), 11);

    controller.disconnectDevice();
}

void TestSweepPanel::destroyMainWindowWhilePointsFocused()
{
    auto *window = new nanovna::MainWindow();
    window->show();
    QApplication::processEvents();

    auto *connect = window->findChild<QPushButton *>(QStringLiteral("serialConnect"));
    QVERIFY(connect != nullptr);
    connect->click();
    QTRY_VERIFY_WITH_TIMEOUT(connect->text() == QStringLiteral("Disconnect"), 5000);

    auto *points = window->findChild<QSpinBox *>(QStringLiteral("serialPoints"));
    QVERIFY(points != nullptr);
    points->setFocus();
    QApplication::processEvents();
    QVERIFY(points->hasFocus());
    delete window;
}

QTEST_MAIN(TestSweepPanel)
#include "test_sweep_panel.moc"
