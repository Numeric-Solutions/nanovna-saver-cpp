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
#include "session/DisplayLayout.hpp"
#include "session/VnaController.hpp"
#include "ui/FileExtension.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/SmithChart.hpp"
#include "ui/dialogs/AnalysisDialog.hpp"
#include "ui/dialogs/CalibrationDialog.hpp"
#include "ui/dialogs/DisplaySettingsDialog.hpp"
#include "ui/main_window.hpp"
#include "ui/panels/MarkerControlWidget.hpp"
#include "ui/panels/SerialControlWidget.hpp"
#include "ui/panels/SweepControlWidget.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolBar>
#include <QtTest>

class TestUiPolish : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void ensureFileExtensionCases();
    void resolveSaveFilePathOverwritePrompt();
    void smithGridModeStateAndMenu();
    void plotTypeSwitchPreservesDataAndSettings();
    void plotTypeContextMenuSwitchesPane();
    void contextMenuEventPlotTypeSwitchDoesNotCrash();
    void tooltipsOnKeyControls();
    void sweepRevalidatePreservesCenterSpanErrorsAndHalfTypedInput();
    void calibrationDialogClearsErrorOnSweepFinished();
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

QMenu *submenuNamed(QMenu *menu, const QString &title)
{
    if (menu == nullptr) {
        return nullptr;
    }
    for (QAction *action : menu->actions()) {
        if (action->menu() != nullptr && action->text() == title) {
            return action->menu();
        }
    }
    return nullptr;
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

void requireTooltip(QWidget *widget, const char *name)
{
    QVERIFY2(widget != nullptr, name);
    QVERIFY2(!widget->toolTip().trimmed().isEmpty(), name);
}

}  // namespace

void TestUiPolish::initTestCase()
{
    nanovna::scenario::isolateProcessSettings(QStringLiteral("test_ui_polish"));
}

void TestUiPolish::ensureFileExtensionCases()
{
    QCOMPARE(nanovna::ensureFileExtension(QString(), QStringLiteral(".csv")), QString());
    QCOMPARE(nanovna::ensureFileExtension(QStringLiteral("foo.CSV"), QStringLiteral(".csv")),
             QStringLiteral("foo.CSV"));
    QCOMPARE(nanovna::ensureFileExtension(QStringLiteral("foo"), QStringLiteral(".csv")),
             QStringLiteral("foo.csv"));
    QCOMPARE(nanovna::ensureFileExtension(QStringLiteral("my.measurement"), QStringLiteral("csv")),
             QStringLiteral("my.measurement.csv"));
    QCOMPARE(nanovna::ensureFileExtension(QStringLiteral("sweep.s1p"), QStringLiteral(".s1p")),
             QStringLiteral("sweep.s1p"));
    QCOMPARE(nanovna::ensureFileExtension(QStringLiteral("cal"), QStringLiteral(".cal")),
             QStringLiteral("cal.cal"));
    QCOMPARE(nanovna::ensureFileExtension(QStringLiteral("grid.PNG"), QStringLiteral(".png")),
             QStringLiteral("grid.PNG"));
}

void TestUiPolish::resolveSaveFilePathOverwritePrompt()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString existing = dir.filePath(QStringLiteral("keep.csv"));
    QFile file(existing);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("keep");
    file.close();

    QCOMPARE(nanovna::resolveSaveFilePath(nullptr, QString(), QStringLiteral(".csv"),
                                          QStringLiteral("Export CSV")),
             QString());
    QCOMPARE(nanovna::resolveSaveFilePath(nullptr, dir.filePath(QStringLiteral("fresh")),
                                          QStringLiteral(".csv"), QStringLiteral("Export CSV")),
             dir.filePath(QStringLiteral("fresh.csv")));
    QCOMPARE(nanovna::resolveSaveFilePath(nullptr, existing, QStringLiteral(".csv"),
                                          QStringLiteral("Export CSV")),
             existing);

    struct OverwritePromptWatch {
        bool ran = false;
        QString error;
        QTimer action;
        QTimer watchdog;

        OverwritePromptWatch()
        {
            watchdog.setSingleShot(false);
            QObject::connect(&watchdog, &QTimer::timeout, &watchdog, [this]() {
                if (error.isEmpty()) {
                    error = QStringLiteral("overwrite prompt watchdog fired");
                }
                if (QWidget *modal = QApplication::activeModalWidget()) {
                    modal->close();
                }
            });
            watchdog.start(2500);
        }

        ~OverwritePromptWatch() { stop(); }

        void answer(QMessageBox::StandardButton button)
        {
            ran = false;
            error.clear();
            action.stop();
            QObject::disconnect(&action, nullptr, nullptr, nullptr);
            action.setSingleShot(true);
            QObject::connect(&action, &QTimer::timeout, &action, [this, button]() {
                ran = true;
                auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if (box == nullptr) {
                    error = QStringLiteral("overwrite prompt did not open");
                    return;
                }
                if (QAbstractButton *choice = box->button(button)) {
                    choice->click();
                } else {
                    error = QStringLiteral("overwrite prompt button missing");
                }
            });
            action.start(0);
        }

        void stop()
        {
            action.stop();
            watchdog.stop();
        }
    };

    OverwritePromptWatch reject_watch;
    reject_watch.answer(QMessageBox::No);
    const QString rejected = nanovna::resolveSaveFilePath(
        nullptr, dir.filePath(QStringLiteral("keep")), QStringLiteral(".csv"),
        QStringLiteral("Export CSV"));
    reject_watch.stop();
    QVERIFY2(reject_watch.ran, "overwrite reject callback never ran");
    QVERIFY2(reject_watch.error.isEmpty(), qPrintable(reject_watch.error));
    QCOMPARE(rejected, QString());

    OverwritePromptWatch accept_watch;
    accept_watch.answer(QMessageBox::Yes);
    const QString accepted = nanovna::resolveSaveFilePath(
        nullptr, dir.filePath(QStringLiteral("keep")), QStringLiteral(".csv"),
        QStringLiteral("Export CSV"));
    accept_watch.stop();
    QVERIFY2(accept_watch.ran, "overwrite accept callback never ran");
    QVERIFY2(accept_watch.error.isEmpty(), qPrintable(accept_watch.error));
    QCOMPARE(accepted, existing);
}

void TestUiPolish::smithGridModeStateAndMenu()
{
    nanovna::SmithChart chart;
    QCOMPARE(chart.gridMode(), nanovna::SmithGridMode::Impedance);

    QMenu menu;
    chart.fillContextMenu(&menu);
    QMenu *grid = submenuNamed(&menu, QStringLiteral("Grid"));
    QVERIFY(grid != nullptr);
    QAction *impedance = actionNamed(grid, QStringLiteral("Impedance"));
    QAction *admittance = actionNamed(grid, QStringLiteral("Admittance"));
    QAction *both = actionNamed(grid, QStringLiteral("Both"));
    QVERIFY(impedance != nullptr);
    QVERIFY(admittance != nullptr);
    QVERIFY(both != nullptr);
    QVERIFY(impedance->isCheckable());
    QVERIFY(admittance->isCheckable());
    QVERIFY(both->isCheckable());
    QVERIFY(impedance->isChecked());
    QVERIFY(!admittance->isChecked());
    QVERIFY(!both->isChecked());

    admittance->trigger();
    QCOMPARE(chart.gridMode(), nanovna::SmithGridMode::Admittance);
    QVERIFY(nanovna::smithGridShowsAdmittance(chart.gridMode()));
    QVERIFY(!nanovna::smithGridShowsImpedance(chart.gridMode()));

    QMenu menu_after;
    chart.fillContextMenu(&menu_after);
    QMenu *grid_after = submenuNamed(&menu_after, QStringLiteral("Grid"));
    QVERIFY(grid_after != nullptr);
    QVERIFY(actionNamed(grid_after, QStringLiteral("Admittance"))->isChecked());
    QVERIFY(!actionNamed(grid_after, QStringLiteral("Impedance"))->isChecked());

    both->trigger();
    QCOMPARE(chart.gridMode(), nanovna::SmithGridMode::Both);
    QVERIFY(nanovna::smithGridShowsImpedance(chart.gridMode()));
    QVERIFY(nanovna::smithGridShowsAdmittance(chart.gridMode()));
}

void TestUiPolish::plotTypeSwitchPreservesDataAndSettings()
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

    nanovna::ChartWidget *pane0_before = window.chartPane(0);
    nanovna::ChartWidget *pane1_before = window.chartPane(1);
    QVERIFY(pane0_before != nullptr);
    QVERIFY(pane1_before != nullptr);
    QCOMPARE(pane1_before->chartKind(), nanovna::ChartKind::LogMagS11);

    window.setChartPaneKind(1, nanovna::ChartKind::PhaseS11);
    QApplication::processEvents();

    QCOMPARE(window.chartPane(0), pane0_before);
    nanovna::ChartWidget *pane1 = window.chartPane(1);
    QVERIFY(pane1 != nullptr);
    QVERIFY(pane1 != pane1_before);
    QCOMPARE(pane1->chartKind(), nanovna::ChartKind::PhaseS11);
    QCOMPARE(pane1->chartTitle(), QStringLiteral("S11 Phase"));
    QCOMPARE(pane1->liveData().size(), sampleS11().size());
    QCOMPARE(pane1->referenceData().size(), sampleS11().size());
    QVERIFY(pane1->markers().marker(1).has_value());
    QCOMPARE(pane1->theme().mode, nanovna::ChartThemeMode::Dark);
    QCOMPARE(window.currentDisplayLayout().chart_kinds[1], nanovna::ChartKind::PhaseS11);

    const nanovna::DisplayLayout stored = nanovna::loadDisplayLayout(settings);
    QCOMPARE(stored.chart_kinds[1], nanovna::ChartKind::PhaseS11);

    window.setChartPaneKind(1, nanovna::ChartKind::LogMagS21);
    QApplication::processEvents();
    nanovna::ChartWidget *s21 = window.chartPane(1);
    QVERIFY(s21 != nullptr);
    QCOMPARE(s21->chartKind(), nanovna::ChartKind::LogMagS21);
    QCOMPARE(s21->chartTitle(), QStringLiteral("S21 LogMag"));
    QCOMPARE(s21->liveData().size(), sampleS21().size());
    QCOMPARE(s21->liveData().front().re, sampleS21().front().re);
}

void TestUiPolish::plotTypeContextMenuSwitchesPane()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(2);
    QVERIFY(chart != nullptr);
    QCOMPARE(chart->chartKind(), nanovna::ChartKind::Swr);

    QMenu menu;
    chart->fillContextMenu(&menu);
    QMenu *plot_type = submenuNamed(&menu, QStringLiteral("Plot Type"));
    QVERIFY(plot_type != nullptr);
    const QStringList expected{
        QStringLiteral("Smith"),
        QStringLiteral("S11 LogMag"),
        QStringLiteral("S21 LogMag"),
        QStringLiteral("S11 SWR"),
        QStringLiteral("S11 Phase"),
        QStringLiteral("S21 Phase"),
        QStringLiteral("S11 Group Delay"),
        QStringLiteral("S21 Group Delay"),
        QStringLiteral("TDR"),
        QStringLiteral("S11 Real / Imag"),
        QStringLiteral("S21 Real / Imag"),
    };
    QCOMPARE(plot_type->actions().size(), expected.size());
    for (int i = 0; i < expected.size(); ++i) {
        QCOMPARE(plot_type->actions().at(i)->text(), expected.at(i));
        QVERIFY(plot_type->actions().at(i)->isCheckable());
    }
    QVERIFY(actionNamed(plot_type, QStringLiteral("S11 SWR"))->isChecked());

    actionNamed(plot_type, QStringLiteral("TDR"))->trigger();
    QApplication::processEvents();
    nanovna::ChartWidget *switched = window.chartPane(2);
    QVERIFY(switched != nullptr);
    QCOMPARE(switched->chartKind(), nanovna::ChartKind::Tdr);
    QCOMPARE(window.currentDisplayLayout().chart_kinds[2], nanovna::ChartKind::Tdr);
    QCOMPARE(nanovna::loadDisplayLayout(settings).chart_kinds[2], nanovna::ChartKind::Tdr);
}

void TestUiPolish::contextMenuEventPlotTypeSwitchDoesNotCrash()
{
    QSettings settings;
    settings.clear();

    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    nanovna::ChartWidget *chart = window.chartPane(1);
    QVERIFY(chart != nullptr);
    QCOMPARE(chart->chartKind(), nanovna::ChartKind::LogMagS11);
    QCOMPARE(chart->chartTitle(), QStringLiteral("S11 LogMag"));

    const QPoint local = chart->rect().center();
    QContextMenuEvent event(QContextMenuEvent::Mouse, local, chart->mapToGlobal(local));
    QApplication::sendEvent(chart, &event);
    QApplication::processEvents();

    QMenu *menu = nullptr;
    for (QMenu *candidate : chart->findChildren<QMenu *>()) {
        if (candidate->isVisible() || !candidate->actions().isEmpty()) {
            menu = candidate;
            break;
        }
    }
    QVERIFY(menu != nullptr);
    QVERIFY(menu->testAttribute(Qt::WA_DeleteOnClose));
    QMenu *plot_type = submenuNamed(menu, QStringLiteral("Plot Type"));
    QVERIFY(plot_type != nullptr);
    QAction *group_delay = actionNamed(plot_type, QStringLiteral("S21 Group Delay"));
    QVERIFY(group_delay != nullptr);
    group_delay->trigger();
    QApplication::processEvents();
    QTRY_COMPARE(window.chartPane(1) != nullptr ? window.chartPane(1)->chartKind()
                                                : nanovna::ChartKind::Smith,
                 nanovna::ChartKind::GroupDelayS21);
    QCOMPARE(window.chartPane(1)->chartTitle(), QStringLiteral("S21 Group Delay"));
}

void TestUiPolish::tooltipsOnKeyControls()
{
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    requireTooltip(window.findChild<QComboBox *>(QStringLiteral("serialPort")), "serialPort");
    QComboBox *serial_model = window.findChild<QComboBox *>(QStringLiteral("serialModel"));
    requireTooltip(serial_model, "serialModel");
    QVERIFY(serial_model->toolTip().contains(QStringLiteral("Auto-detect")));
    QVERIFY(serial_model->toolTip().contains(QStringLiteral("VNA6000")));
    requireTooltip(window.findChild<QPushButton *>(QStringLiteral("serialRescan")), "serialRescan");
    requireTooltip(window.findChild<QPushButton *>(QStringLiteral("serialConnect")), "serialConnect");
    QSpinBox *serial_points = window.findChild<QSpinBox *>(QStringLiteral("serialPoints"));
    requireTooltip(serial_points, "serialPoints");
    QVERIFY(serial_points->toolTip().contains(QStringLiteral("segment")));
    requireTooltip(window.findChild<QComboBox *>(QStringLiteral("sweepCombineMode")), "sweepCombineMode");
    requireTooltip(window.findChild<QLabel *>(QStringLiteral("sweepTotalPoints")), "sweepTotalPoints");
    requireTooltip(window.findChild<QLineEdit *>(QStringLiteral("sweepStart")), "sweepStart");
    requireTooltip(window.findChild<QComboBox *>(QStringLiteral("sweepMode")), "sweepMode");
    QPushButton *freeze = window.findChild<QPushButton *>(QStringLiteral("sweepFreeze"));
    requireTooltip(freeze, "sweepFreeze");
    QVERIFY(freeze->toolTip().contains(QStringLiteral("Space")));
    QVERIFY(freeze->toolTip().contains(QStringLiteral("sweep")));
    QSpinBox *truncates = window.findChild<QSpinBox *>(QStringLiteral("sweepTruncates"));
    requireTooltip(truncates, "sweepTruncates");
    QVERIFY(truncates->toolTip().contains(QStringLiteral("furthest from the average")));
    requireTooltip(window.findChild<QPushButton *>(QStringLiteral("markerAdd")), "markerAdd");
    requireTooltip(window.findChild<QCheckBox *>(QStringLiteral("markerEnable_M1")), "markerEnable_M1");
    requireTooltip(window.findChild<QLineEdit *>(QStringLiteral("markerFreq_M1")), "markerFreq_M1");

    QToolBar *toolbar = window.findChild<QToolBar *>(QStringLiteral("mainToolbar"));
    QVERIFY(toolbar != nullptr);
    QVERIFY(!toolbar->actions().isEmpty());
    for (QAction *action : toolbar->actions()) {
        QVERIFY2(!action->toolTip().trimmed().isEmpty(), qPrintable(action->text()));
    }

    nanovna::VnaController controller;
    nanovna::CalibrationDialog calibration(&controller);
    requireTooltip(calibration.findChild<QPushButton *>(QStringLiteral("calApply")), "calApply");
    requireTooltip(calibration.findChild<QCheckBox *>(QStringLiteral("calIdealShort")), "calIdealShort");
    requireTooltip(calibration.findChild<QLineEdit *>(QStringLiteral("calShortL0")), "calShortL0");

    nanovna::AnalysisDialog analysis(&controller);
    requireTooltip(analysis.findChild<QComboBox *>(QStringLiteral("analysisKind")), "analysisKind");
    requireTooltip(analysis.findChild<QPushButton *>(QStringLiteral("analysisRun")), "analysisRun");
    requireTooltip(analysis.findChild<QPlainTextEdit *>(QStringLiteral("analysisResults")),
                   "analysisResults");

    nanovna::DisplaySettingsDialog display(nanovna::DisplayLayout{});
    requireTooltip(display.findChild<QComboBox *>(QStringLiteral("displayGrid")), "displayGrid");
    requireTooltip(display.findChild<QComboBox *>(QStringLiteral("displayTheme")), "displayTheme");
    requireTooltip(display.findChild<QComboBox *>(QStringLiteral("displayChart1")), "displayChart1");

    const auto buttons = window.findChildren<QAbstractButton *>();
    QVERIFY(!buttons.isEmpty());
    for (QAbstractButton *button : buttons) {
        if (qobject_cast<QScrollBar *>(button->parentWidget()) != nullptr) {
            continue;
        }
        if (button->objectName().startsWith(QLatin1String("qt_"))) {
            continue;
        }
        QVERIFY2(!button->toolTip().trimmed().isEmpty(),
                 qPrintable(button->objectName() + QLatin1Char(' ') + button->text()));
    }
}

void TestUiPolish::sweepRevalidatePreservesCenterSpanErrorsAndHalfTypedInput()
{
    nanovna::VnaController controller;
    nanovna::SweepControlWidget sweep(&controller);
    sweep.show();
    controller.connectReplay();
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);

    auto *center = sweep.findChild<QLineEdit *>(QStringLiteral("sweepCenter"));
    auto *span = sweep.findChild<QLineEdit *>(QStringLiteral("sweepSpan"));
    auto *start = sweep.findChild<QLineEdit *>(QStringLiteral("sweepStart"));
    QVERIFY(center != nullptr);
    QVERIFY(span != nullptr);
    QVERIFY(start != nullptr);

    center->setText(QStringLiteral("not-a-frequency"));
    QVERIFY(QMetaObject::invokeMethod(center, "editingFinished"));
    QLabel *validation = nullptr;
    for (QLabel *label : sweep.findChildren<QLabel *>()) {
        if (!label->text().trimmed().isEmpty()
            && label->styleSheet().contains(QLatin1String("c62828"))) {
            validation = label;
            break;
        }
    }
    QVERIFY(validation != nullptr);
    const QString center_error = validation->text();
    QVERIFY(!center_error.isEmpty());

    controller.setDevicePoints(201);
    QTRY_COMPARE_WITH_TIMEOUT(controller.deviceInfo().datapoints, 201, 5000);
    QCOMPARE(validation->text(), center_error);
    QVERIFY(center->styleSheet().contains(QLatin1String("c62828")));

    center->setText(QStringLiteral("1.5 MHz"));
    span->setText(QStringLiteral("1 MHz"));
    QVERIFY(QMetaObject::invokeMethod(center, "editingFinished"));
    QVERIFY(validation->text().isEmpty());

    const auto committed = sweep.persistedSettings();
    const QString typed_partial = nanovna::scenario::typeLineEditKeys(
        start, QStringLiteral("1."), QStringLiteral("sweepStart"), nanovna::scenario::TypingCommit::None);
    QVERIFY2(typed_partial.isEmpty(), qPrintable(typed_partial));
    controller.setDevicePoints(101);
    QTRY_COMPARE_WITH_TIMEOUT(controller.deviceInfo().datapoints, 101, 5000);
    QCOMPARE(start->text(), QStringLiteral("1."));
    QVERIFY(!start->styleSheet().contains(QLatin1String("c62828")));
    QCOMPARE(sweep.persistedSettings().start_hz, committed.start_hz);

    controller.disconnectDevice();
    controller.connectReplay();
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    QCOMPARE(start->text(), QStringLiteral("1."));
    QVERIFY(!start->styleSheet().contains(QLatin1String("c62828")));
    QCOMPARE(sweep.persistedSettings().start_hz, committed.start_hz);
    controller.disconnectDevice();
}

void TestUiPolish::calibrationDialogClearsErrorOnSweepFinished()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Continuous);
    controller.startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(controller.hasCompletedRawSweep() && controller.isSweeping(), 5000);

    nanovna::CalibrationDialog dialog(&controller);
    QPushButton *reset = dialog.findChild<QPushButton *>(QStringLiteral("calReset"));
    QPushButton *apply = dialog.findChild<QPushButton *>(QStringLiteral("calApply"));
    QPushButton *load = dialog.findChild<QPushButton *>(QStringLiteral("calLoad"));
    QLabel *error = dialog.findChild<QLabel *>(QStringLiteral("calError"));
    QVERIFY(reset != nullptr);
    QVERIFY(apply != nullptr);
    QVERIFY(load != nullptr);
    QVERIFY(error != nullptr);
    QVERIFY(apply->toolTip().contains(QStringLiteral("Stop the sweep first.")));
    QVERIFY(load->toolTip().contains(QStringLiteral("Stop the sweep first.")));
    reset->click();
    QVERIFY2(error->text().contains(QStringLiteral("Stop the sweep")), qPrintable(error->text()));

    controller.stopSweep();
    QTRY_VERIFY_WITH_TIMEOUT(!controller.isSweeping(), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(error->text().isEmpty(), 5000);
    controller.disconnectDevice();
}

QTEST_MAIN(TestUiPolish)
#include "test_ui_polish.moc"
