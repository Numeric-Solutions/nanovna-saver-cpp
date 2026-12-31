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
#include "core/Formatting.hpp"
#include "session/VnaController.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/main_window.hpp"
#include "ui/panels/MarkerControlWidget.hpp"
#include "ui/panels/SerialControlWidget.hpp"
#include "ui/panels/SweepControlWidget.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QtTest>
#include <QtTest/qtestmouse.h>

class TestMarkerPanel : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void readoutRefreshesAfterAddAndPeakSearch();
    void savedPointsSurviveConnect();
    void f5SingleSweepIgnoresContinuousMode();
    void toggleM1OffAndOnWithDefaultMarkers();
    void toggleM1WithSingleMarkerAndEmptySweep();
    void toggleM2ThroughM4();
    void editMarkerFrequency();
    void peakSearchButtons();
    void addAndRemoveMarkersIncludingM1();
    void mainWindowM1ToggleUpdatesCharts();
    void toggleM1DuringLiveSweep();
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

QCheckBox *markerEnable(QWidget *root, const QString &name)
{
    return root->findChild<QCheckBox *>(QStringLiteral("markerEnable_%1").arg(name));
}

QLineEdit *markerFreq(QWidget *root, const QString &name)
{
    return root->findChild<QLineEdit *>(QStringLiteral("markerFreq_%1").arg(name));
}

QLabel *markerReadout(QWidget *root, const QString &name)
{
    return root->findChild<QLabel *>(QStringLiteral("markerReadout_%1").arg(name));
}

QLabel *markerDelta(QWidget *root)
{
    return root->findChild<QLabel *>(QStringLiteral("markerDelta"));
}

QPushButton *markerButton(QWidget *root, const QString &object_name)
{
    return root->findChild<QPushButton *>(object_name);
}

bool clickWidget(QWidget *widget)
{
    if (widget == nullptr) {
        return false;
    }
    widget->show();
    QTest::mouseClick(widget, Qt::LeftButton);
    QApplication::processEvents();
    return true;
}

bool toggleMarker(QWidget *root, const QString &name)
{
    return clickWidget(markerEnable(root, name));
}

}  // namespace

void TestMarkerPanel::initTestCase()
{
    nanovna::scenario::isolateProcessSettings(QStringLiteral("test_marker_panel"));
}

void TestMarkerPanel::readoutRefreshesAfterAddAndPeakSearch()
{
    nanovna::VnaController controller;
    controller.setLiveSweep(sampleS11(), sampleS21());

    nanovna::MarkerControlWidget panel(&controller);
    QPushButton *add = markerButton(&panel, QStringLiteral("markerAdd"));
    QPushButton *min_s11 = markerButton(&panel, QStringLiteral("markerMinS11"));
    QVERIFY(add != nullptr);
    QVERIFY(min_s11 != nullptr);
    add->click();
    QApplication::processEvents();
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

void TestMarkerPanel::toggleM1OffAndOnWithDefaultMarkers()
{
    nanovna::VnaController controller;
    controller.setLiveSweep(sampleS11(), sampleS21());
    nanovna::MarkerControlWidget panel(&controller);
    panel.show();

    QCheckBox *m1 = markerEnable(&panel, QStringLiteral("M1"));
    QLabel *readout = markerReadout(&panel, QStringLiteral("M1"));
    QLabel *delta = markerDelta(&panel);
    QVERIFY(m1 != nullptr);
    QVERIFY(readout != nullptr);
    QVERIFY(delta != nullptr);
    QVERIFY(m1->isChecked());
    QVERIFY(readout->text().contains(QStringLiteral("S11")));
    QVERIFY(delta->text().contains(QStringLiteral("Δ = M2 − M1")));

    QVERIFY(clickWidget(m1));
    m1 = markerEnable(&panel, QStringLiteral("M1"));
    QVERIFY(m1 != nullptr);
    QVERIFY(!m1->isChecked());
    QVERIFY(!controller.markers().marker(1)->visible);
    QCOMPARE(markerReadout(&panel, QStringLiteral("M1"))->text(), QStringLiteral("M1 disabled"));
    QCOMPARE(markerDelta(&panel)->text(), QStringLiteral("Δ needs M1 and M2 enabled"));

    QVERIFY(clickWidget(m1));
    m1 = markerEnable(&panel, QStringLiteral("M1"));
    QVERIFY(m1 != nullptr);
    QVERIFY(m1->isChecked());
    QVERIFY(controller.markers().marker(1)->visible);
    QVERIFY(markerReadout(&panel, QStringLiteral("M1"))->text().contains(QStringLiteral("S11")));
    QVERIFY(markerDelta(&panel)->text().contains(QStringLiteral("Δ = M2 − M1")));
}

void TestMarkerPanel::toggleM1WithSingleMarkerAndEmptySweep()
{
    nanovna::VnaController controller;
    nanovna::MarkerControlWidget panel(&controller);
    panel.show();

    QPushButton *remove = markerButton(&panel, QStringLiteral("markerRemove"));
    QVERIFY(remove != nullptr);
    QVERIFY(clickWidget(remove));
    QCOMPARE(controller.markers().markers().size(), std::size_t{1});
    QCOMPARE(controller.markers().markers().front().name, QStringLiteral("M1"));

    QCheckBox *m1 = markerEnable(&panel, QStringLiteral("M1"));
    QVERIFY(m1 != nullptr);
    QCOMPARE(markerReadout(&panel, QStringLiteral("M1"))->text(), QStringLiteral("M1: no data"));
    QCOMPARE(markerDelta(&panel)->text(), QStringLiteral("Δ needs M1 and M2"));

    QVERIFY(clickWidget(m1));
    m1 = markerEnable(&panel, QStringLiteral("M1"));
    QVERIFY(m1 != nullptr);
    QVERIFY(!m1->isChecked());
    QCOMPARE(markerReadout(&panel, QStringLiteral("M1"))->text(), QStringLiteral("M1 disabled"));

    QVERIFY(clickWidget(m1));
    m1 = markerEnable(&panel, QStringLiteral("M1"));
    QVERIFY(m1 != nullptr);
    QVERIFY(m1->isChecked());
    QCOMPARE(markerReadout(&panel, QStringLiteral("M1"))->text(), QStringLiteral("M1: no data"));
}

void TestMarkerPanel::toggleM2ThroughM4()
{
    nanovna::VnaController controller;
    controller.setLiveSweep(sampleS11(), sampleS21());
    nanovna::MarkerControlWidget panel(&controller);
    panel.show();

    QPushButton *add = markerButton(&panel, QStringLiteral("markerAdd"));
    QVERIFY(add != nullptr);
    QVERIFY(clickWidget(add));
    QVERIFY(clickWidget(add));
    QCOMPARE(controller.markers().markers().size(), std::size_t{4});

    for (const QString &name : {QStringLiteral("M2"), QStringLiteral("M3"), QStringLiteral("M4")}) {
        QCheckBox *box = markerEnable(&panel, name);
        QVERIFY(box != nullptr);
        QVERIFY(box->isChecked());
        QVERIFY(clickWidget(box));
        box = markerEnable(&panel, name);
        QVERIFY(box != nullptr);
        QVERIFY(!box->isChecked());
        QCOMPARE(markerReadout(&panel, name)->text(), QStringLiteral("%1 disabled").arg(name));
        QVERIFY(clickWidget(box));
        box = markerEnable(&panel, name);
        QVERIFY(box != nullptr);
        QVERIFY(box->isChecked());
        QVERIFY(markerReadout(&panel, name)->text().contains(QStringLiteral("S11")));
    }

    QVERIFY(toggleMarker(&panel, QStringLiteral("M2")));
    QCOMPARE(markerDelta(&panel)->text(), QStringLiteral("Δ needs M1 and M2 enabled"));
    QVERIFY(toggleMarker(&panel, QStringLiteral("M2")));
    QVERIFY(markerDelta(&panel)->text().contains(QStringLiteral("Δ = M2 − M1")));
}

void TestMarkerPanel::editMarkerFrequency()
{
    nanovna::VnaController controller;
    controller.setLiveSweep(sampleS11(), sampleS21());
    nanovna::MarkerControlWidget panel(&controller);
    panel.show();

    QLineEdit *freq = markerFreq(&panel, QStringLiteral("M1"));
    QVERIFY(freq != nullptr);
    const QString typed = nanovna::scenario::typeLineEditKeys(
        freq, QStringLiteral("2 MHz"), QStringLiteral("markerFreq_M1"), nanovna::scenario::TypingCommit::Tab);
    QVERIFY2(typed.isEmpty(), qPrintable(typed));
    QApplication::processEvents();

    QCOMPARE(controller.markers().marker(1)->freq_hz, std::int64_t{2000000});
    freq = markerFreq(&panel, QStringLiteral("M1"));
    QVERIFY(freq != nullptr);
    QCOMPARE(nanovna::parseFrequency(freq->text()), std::int64_t{2000000});
    QVERIFY(markerReadout(&panel, QStringLiteral("M1"))->text().contains(QStringLiteral("S11")));
    QVERIFY(markerDelta(&panel)->text().contains(QStringLiteral("Δ = M2 − M1")));

    const QString invalid = nanovna::scenario::typeLineEditKeys(
        freq, QStringLiteral("not-a-frequency"), QStringLiteral("markerFreq_M1"),
        nanovna::scenario::TypingCommit::Tab);
    QVERIFY2(invalid.isEmpty(), qPrintable(invalid));
    QCOMPARE(controller.markers().marker(1)->freq_hz, std::int64_t{2000000});
    QCOMPARE(nanovna::parseFrequency(markerFreq(&panel, QStringLiteral("M1"))->text()),
             std::int64_t{2000000});
}

void TestMarkerPanel::peakSearchButtons()
{
    nanovna::VnaController controller;
    controller.setLiveSweep(sampleS11(), sampleS21());
    nanovna::MarkerControlWidget panel(&controller);
    panel.show();

    QPushButton *min_s11 = markerButton(&panel, QStringLiteral("markerMinS11"));
    QPushButton *max_s21 = markerButton(&panel, QStringLiteral("markerMaxS21"));
    QPushButton *min_swr = markerButton(&panel, QStringLiteral("markerMinSwr"));
    QVERIFY(min_s11 != nullptr);
    QVERIFY(max_s21 != nullptr);
    QVERIFY(min_swr != nullptr);

    QVERIFY(clickWidget(min_s11));
    QCOMPARE(controller.markers().markers().front().freq_hz, std::int64_t{2000000});
    QCOMPARE(nanovna::parseFrequency(markerFreq(&panel, QStringLiteral("M1"))->text()),
             std::int64_t{2000000});

    controller.markers().setFrequency(1, 1000000);
    emit controller.markersChanged();
    QVERIFY(clickWidget(max_s21));
    QCOMPARE(controller.markers().markers().front().freq_hz, std::int64_t{2000000});

    controller.markers().setFrequency(1, 3000000);
    emit controller.markersChanged();
    QVERIFY(clickWidget(min_swr));
    QCOMPARE(controller.markers().markers().front().freq_hz, std::int64_t{2000000});
    QVERIFY(markerReadout(&panel, QStringLiteral("M1"))->text().contains(QStringLiteral("S11")));
}

void TestMarkerPanel::addAndRemoveMarkersIncludingM1()
{
    nanovna::VnaController controller;
    controller.setLiveSweep(sampleS11(), sampleS21());
    nanovna::MarkerControlWidget panel(&controller);
    panel.show();

    QPushButton *add = markerButton(&panel, QStringLiteral("markerAdd"));
    QPushButton *remove = markerButton(&panel, QStringLiteral("markerRemove"));
    QVERIFY(add != nullptr);
    QVERIFY(remove != nullptr);

    QVERIFY(clickWidget(add));
    QCOMPARE(controller.markers().markers().size(), std::size_t{3});
    QVERIFY(markerEnable(&panel, QStringLiteral("M3")) != nullptr);

    QVERIFY(clickWidget(remove));
    QCOMPARE(controller.markers().markers().size(), std::size_t{2});
    QVERIFY(markerEnable(&panel, QStringLiteral("M3")) == nullptr);

    QVERIFY(clickWidget(remove));
    QCOMPARE(controller.markers().markers().size(), std::size_t{1});
    QCOMPARE(controller.markers().markers().front().name, QStringLiteral("M1"));
    QCOMPARE(markerDelta(&panel)->text(), QStringLiteral("Δ needs M1 and M2"));

    QVERIFY(clickWidget(remove));
    QVERIFY(controller.markers().markers().empty());
    QVERIFY(markerEnable(&panel, QStringLiteral("M1")) == nullptr);
    QCOMPARE(markerDelta(&panel)->text(), QStringLiteral("Δ needs M1 and M2"));

    QVERIFY(clickWidget(remove));
    QVERIFY(controller.markers().markers().empty());

    QVERIFY(clickWidget(add));
    QCOMPARE(controller.markers().markers().size(), std::size_t{1});
    QVERIFY(markerEnable(&panel, controller.markers().markers().front().name) != nullptr);
    QVERIFY(toggleMarker(&panel, controller.markers().markers().front().name));
    QVERIFY(!controller.markers().markers().front().visible);
}

void TestMarkerPanel::mainWindowM1ToggleUpdatesCharts()
{
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::MarkerControlWidget *panel = window.findChild<nanovna::MarkerControlWidget *>();
    QVERIFY(panel != nullptr);
    QCheckBox *m1 = markerEnable(panel, QStringLiteral("M1"));
    QVERIFY(m1 != nullptr);
    QVERIFY(m1->isChecked());

    QVERIFY(clickWidget(m1));
    m1 = markerEnable(panel, QStringLiteral("M1"));
    QVERIFY(m1 != nullptr);
    QVERIFY(!m1->isChecked());
    QCOMPARE(markerReadout(panel, QStringLiteral("M1"))->text(), QStringLiteral("M1 disabled"));

    const auto charts = window.findChildren<nanovna::ChartWidget *>();
    QVERIFY(!charts.isEmpty());
    for (nanovna::ChartWidget *chart : charts) {
        const auto marker = chart->markers().marker(1);
        QVERIFY(marker.has_value());
        QVERIFY(!marker->visible);
    }

    QVERIFY(clickWidget(m1));
    m1 = markerEnable(panel, QStringLiteral("M1"));
    QVERIFY(m1 != nullptr);
    QVERIFY(m1->isChecked());
    for (nanovna::ChartWidget *chart : window.findChildren<nanovna::ChartWidget *>()) {
        const auto marker = chart->markers().marker(1);
        QVERIFY(marker.has_value());
        QVERIFY(marker->visible);
    }
}

void TestMarkerPanel::toggleM1DuringLiveSweep()
{
    nanovna::VnaController controller;
    controller.setSweepRange(1000000, 3000000, 1, 11);
    controller.connectReplay();
    QSignalSpy connected(&controller, &nanovna::VnaController::connectionChanged);
    QVERIFY(connected.wait(5000));
    QVERIFY(controller.isConnected());

    nanovna::MarkerControlWidget panel(&controller);
    panel.show();
    QSignalSpy updated(&controller, &nanovna::VnaController::liveDataChanged);
    controller.startSweep();
    QVERIFY(updated.wait(8000));

    QCheckBox *m1 = markerEnable(&panel, QStringLiteral("M1"));
    QVERIFY(m1 != nullptr);
    QVERIFY(clickWidget(m1));
    m1 = markerEnable(&panel, QStringLiteral("M1"));
    QVERIFY(m1 != nullptr);
    QVERIFY(!m1->isChecked());
    QCOMPARE(markerReadout(&panel, QStringLiteral("M1"))->text(), QStringLiteral("M1 disabled"));

    QTRY_VERIFY(!controller.liveS11().empty());
    QVERIFY(clickWidget(m1));
    m1 = markerEnable(&panel, QStringLiteral("M1"));
    QVERIFY(m1 != nullptr);
    QVERIFY(m1->isChecked());
    QVERIFY(markerReadout(&panel, QStringLiteral("M1"))->text().contains(QStringLiteral("S11")));

    controller.stopSweep();
    controller.disconnectDevice();
}

QTEST_MAIN(TestMarkerPanel)
#include "test_marker_panel.moc"
