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
#include "ui/panels/MarkerControlWidget.hpp"
#include "ui/panels/SerialControlWidget.hpp"
#include "ui/panels/SweepControlWidget.hpp"

#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QtTest>

class TestMarkerPanel : public QObject
{
    Q_OBJECT

private slots:
    void readoutRefreshesAfterAddAndPeakSearch();
    void savedPointsSurviveConnect();
    void f5SingleSweepIgnoresContinuousMode();
};

void TestMarkerPanel::readoutRefreshesAfterAddAndPeakSearch()
{
    nanovna::VnaController controller;
    std::vector<nanovna::Datapoint> s11 = {
        {1000000, 0.8, 0.0},
        {2000000, 0.1, 0.0},
        {3000000, 0.4, 0.0},
    };
    std::vector<nanovna::Datapoint> s21 = {
        {1000000, 0.2, 0.0},
        {2000000, 0.9, 0.0},
        {3000000, 0.3, 0.0},
    };
    controller.setLiveSweep(s11, s21);

    nanovna::MarkerControlWidget panel(&controller);
    const auto buttons = panel.findChildren<QPushButton *>();
    QPushButton *add = nullptr;
    QPushButton *min_s11 = nullptr;
    for (QPushButton *button : buttons) {
        if (button->text() == QStringLiteral("Add")) {
            add = button;
        }
        if (button->text() == QStringLiteral("Min S11")) {
            min_s11 = button;
        }
    }
    QVERIFY(add != nullptr);
    QVERIFY(min_s11 != nullptr);
    add->click();
    panel.refresh();
    bool saw_readout = false;
    for (QLabel *label : panel.findChildren<QLabel *>()) {
        if (label->text().contains(QStringLiteral("S11"))) {
            saw_readout = true;
        }
    }
    QVERIFY(saw_readout);
    min_s11->click();
    panel.refresh();
    saw_readout = false;
    for (QLabel *label : panel.findChildren<QLabel *>()) {
        if (label->text().contains(QStringLiteral("S11"))
            && !label->text().contains(QStringLiteral("no data"))) {
            saw_readout = true;
        }
    }
    QVERIFY(saw_readout);
}

void TestMarkerPanel::savedPointsSurviveConnect()
{
    nanovna::VnaController controller;
    controller.setSweepRange(1000000, 2000000, 1, 201);
    nanovna::SerialControlWidget serial(&controller);
    serial.setPoints(201);
    QCOMPARE(serial.points(), 201);
    controller.connectReplay();
    QSignalSpy spy(&controller, &nanovna::VnaController::connectionChanged);
    QVERIFY(spy.wait(5000));
    QVERIFY(controller.isConnected());
    serial.refresh();
    QCOMPARE(serial.points(), 201);
    QCOMPARE(controller.sweepSettings().points(), 201);
}

void TestMarkerPanel::f5SingleSweepIgnoresContinuousMode()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QSignalSpy connected(&controller, &nanovna::VnaController::connectionChanged);
    QVERIFY(connected.wait(5000));
    nanovna::SweepControlWidget sweep(&controller);
    nanovna::PersistedSweepSettings settings;
    settings.start_hz = 1000000;
    settings.stop_hz = 2000000;
    settings.mode = nanovna::SweepMode::Continuous;
    sweep.applyPersisted(settings);
    QCOMPARE(controller.sweepSettings().properties().mode, nanovna::SweepMode::Continuous);
    QSignalSpy finished(&controller, &nanovna::VnaController::sweepFinished);
    sweep.startSingleSweep();
    QVERIFY(finished.wait(8000));
    QCOMPARE(controller.sweepSettings().properties().mode, nanovna::SweepMode::Single);
    QVERIFY(!controller.isSweeping());
}

QTEST_MAIN(TestMarkerPanel)
#include "test_marker_panel.moc"
