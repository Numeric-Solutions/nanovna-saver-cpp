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
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/GroupDelayChart.hpp"
#include "ui/charts/LogMagChart.hpp"
#include "ui/charts/PhaseChart.hpp"
#include "ui/charts/RealImagChart.hpp"
#include "ui/charts/SWRChart.hpp"
#include "ui/charts/SmithChart.hpp"
#include "ui/charts/TDRChart.hpp"
#include "ui/charts/TraceStyle.hpp"
#include "ui/dialogs/CalibrationDialog.hpp"
#include "ui/main_window.hpp"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QFileDialog>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#include <utility>

class TestMenuToolTips : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void mainWindowMenusShowToolTips();
    void chartContextMenusShowToolTips();
    void chartRightClickShowsToolTips();
    void menuTooltipTextsMatchBehavior();
    void failedCalibrationSaveShowsDialogError();
    void successfulCalibrationSaveClearsDialogError();
};

namespace {

void requireMenuToolTips(QMenu *menu, const QString &path)
{
    QVERIFY2(menu != nullptr, qPrintable(path));
    QVERIFY2(menu->toolTipsVisible(), qPrintable(path));
    for (QAction *action : menu->actions()) {
        if (action != nullptr && action->menu() != nullptr) {
            requireMenuToolTips(action->menu(), path + QLatin1Char('/') + action->text());
        }
    }
}

QAction *actionNamed(QMenu *menu, const QString &title)
{
    if (menu == nullptr) {
        return nullptr;
    }
    for (QAction *action : menu->actions()) {
        if (action != nullptr && action->text() == title) {
            return action;
        }
    }
    return nullptr;
}

QMenu *popupMenu(QWidget *owner)
{
    if (owner == nullptr) {
        return nullptr;
    }
    for (QMenu *candidate : owner->findChildren<QMenu *>()) {
        if (candidate != nullptr && !candidate->actions().isEmpty()) {
            return candidate;
        }
    }
    return nullptr;
}

void sendContextMenu(nanovna::ChartWidget &chart, const QPoint &local)
{
    QContextMenuEvent event(QContextMenuEvent::Mouse, local, chart.mapToGlobal(local));
    QApplication::sendEvent(&chart, &event);
    QApplication::processEvents();
}

class SaveDialogWatch
{
public:
    bool ran = false;
    QString error;

    SaveDialogWatch()
    {
        watchdog_.setSingleShot(false);
        QObject::connect(&watchdog_, &QTimer::timeout, &watchdog_, [this]() {
            if (error.isEmpty()) {
                error = QStringLiteral("save dialog watchdog fired");
            }
            if (QWidget *modal = QApplication::activeModalWidget()) {
                modal->close();
            }
        });
        watchdog_.start(4000);
    }

    ~SaveDialogWatch() { stop(); }

    SaveDialogWatch(const SaveDialogWatch &) = delete;
    SaveDialogWatch &operator=(const SaveDialogWatch &) = delete;

    void acceptWhenShown(const QString &directory, const QString &file_name)
    {
        ran = false;
        error.clear();
        action_.stop();
        QObject::disconnect(&action_, nullptr, nullptr, nullptr);
        action_.setSingleShot(true);
        QObject::connect(&action_, &QTimer::timeout, &action_, [this, directory, file_name]() {
            ran = true;
            auto *file_dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
            if (file_dialog == nullptr) {
                if (error.isEmpty()) {
                    error = QStringLiteral("save file dialog did not open");
                }
                return;
            }
            file_dialog->setDirectory(directory);
            file_dialog->selectFile(file_name);
            QMetaObject::invokeMethod(file_dialog, "accept", Qt::QueuedConnection);
        });
        action_.start(0);
    }

    void stop()
    {
        action_.stop();
        watchdog_.stop();
    }

private:
    QTimer action_;
    QTimer watchdog_;
};

class RestoreDirPermissions
{
public:
    RestoreDirPermissions(QString path, QFileDevice::Permissions permissions)
        : path_(std::move(path))
        , permissions_(permissions)
    {
    }

    ~RestoreDirPermissions() { restore(); }

    RestoreDirPermissions(const RestoreDirPermissions &) = delete;
    RestoreDirPermissions &operator=(const RestoreDirPermissions &) = delete;

    void arm() { armed_ = true; }

    bool restore()
    {
        if (!armed_) {
            return true;
        }
        armed_ = false;
        return QFile::setPermissions(path_, permissions_);
    }

private:
    QString path_;
    QFileDevice::Permissions permissions_;
    bool armed_ = false;
};

bool directoryStillWritable(const QString &dir_path)
{
    const QString probe_path = QDir(dir_path).filePath(QStringLiteral("write-probe"));
    QFile probe(probe_path);
    if (!probe.open(QIODevice::WriteOnly)) {
        return false;
    }
    probe.close();
    QFile::remove(probe_path);
    return true;
}

void insertIdealSol(nanovna::VnaController &controller)
{
    std::vector<nanovna::Datapoint> short_dp;
    std::vector<nanovna::Datapoint> open_dp;
    std::vector<nanovna::Datapoint> load_dp;
    for (const nanovna::Datapoint &dp : controller.liveS11()) {
        short_dp.push_back({dp.freq_hz, -1.0, 0.0});
        open_dp.push_back({dp.freq_hz, 1.0, 0.0});
        load_dp.push_back({dp.freq_hz, 0.0, 0.0});
    }
    controller.workingCalibration() = nanovna::Calibration{};
    controller.workingCalibration().insert(QStringLiteral("short"), short_dp);
    controller.workingCalibration().insert(QStringLiteral("open"), open_dp);
    controller.workingCalibration().insert(QStringLiteral("load"), load_dp);
}

}  // namespace

void TestMenuToolTips::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication::setOrganizationName(QStringLiteral("nanovna-saver-cpp-tests"));
    QApplication::setApplicationName(QStringLiteral("test_menu_tooltips"));
    QSettings settings;
    settings.clear();
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
}

void TestMenuToolTips::mainWindowMenusShowToolTips()
{
    nanovna::MainWindow window;
    QMenuBar *bar = window.menuBar();
    QVERIFY(bar != nullptr);
    QVERIFY(!bar->actions().isEmpty());
    for (QAction *action : bar->actions()) {
        QVERIFY(action != nullptr);
        requireMenuToolTips(action->menu(), action->text());
    }
}

void TestMenuToolTips::chartContextMenusShowToolTips()
{
    const auto check_chart = [](nanovna::ChartWidget &chart, const QString &name) {
        QMenu menu;
        chart.fillContextMenu(&menu);
        requireMenuToolTips(&menu, name);

        nanovna::TraceStyleSet styles = chart.traceStyles();
        styles.primary.hidden = true;
        styles.reference.hidden = true;
        chart.setTraceStyles(styles);
        chart.setReferenceData({{1000000, 0.2, 0.0}, {2000000, 0.3, 0.0}});
        QMenu hidden_menu;
        chart.fillContextMenu(&hidden_menu);
        requireMenuToolTips(&hidden_menu, name + QStringLiteral(" hidden"));

        QMenu trace_menu;
        chart.fillTraceContextMenu(&trace_menu, nanovna::TraceStyleSlot::Primary);
        requireMenuToolTips(&trace_menu, name + QStringLiteral(" trace"));
    };

    nanovna::SmithChart smith;
    smith.setChartKind(nanovna::ChartKind::Smith);
    check_chart(smith, QStringLiteral("Smith"));

    nanovna::LogMagChart logmag;
    logmag.setChartKind(nanovna::ChartKind::LogMagS11);
    check_chart(logmag, QStringLiteral("S11 LogMag"));

    nanovna::SWRChart swr;
    swr.setChartKind(nanovna::ChartKind::Swr);
    check_chart(swr, QStringLiteral("SWR"));

    nanovna::PhaseChart phase;
    phase.setChartKind(nanovna::ChartKind::PhaseS11);
    check_chart(phase, QStringLiteral("S11 Phase"));

    nanovna::GroupDelayChart delay;
    delay.setChartKind(nanovna::ChartKind::GroupDelayS11);
    check_chart(delay, QStringLiteral("S11 Group Delay"));

    nanovna::TDRChart tdr;
    tdr.setChartKind(nanovna::ChartKind::Tdr);
    check_chart(tdr, QStringLiteral("TDR"));

    nanovna::RealImagChart realimag;
    realimag.setChartKind(nanovna::ChartKind::RealImagS11);
    check_chart(realimag, QStringLiteral("S11 Real / Imag"));
}

void TestMenuToolTips::chartRightClickShowsToolTips()
{
    const auto check_right_click = [](nanovna::ChartWidget &chart, const QString &name) {
        chart.resize(480, 320);
        chart.show();
        QApplication::processEvents();
        const QPoint local = chart.rect().topLeft() + QPoint(2, 2);
        sendContextMenu(chart, local);
        QMenu *menu = popupMenu(&chart);
        requireMenuToolTips(menu, name + QStringLiteral(" right-click"));
        if (menu != nullptr) {
            menu->close();
            QApplication::processEvents();
        }
    };

    nanovna::SmithChart smith;
    smith.setChartKind(nanovna::ChartKind::Smith);
    check_right_click(smith, QStringLiteral("Smith"));

    nanovna::LogMagChart logmag;
    logmag.setChartKind(nanovna::ChartKind::LogMagS11);
    check_right_click(logmag, QStringLiteral("S11 LogMag"));

    nanovna::SWRChart swr;
    swr.setChartKind(nanovna::ChartKind::Swr);
    check_right_click(swr, QStringLiteral("SWR"));

    nanovna::PhaseChart phase;
    phase.setChartKind(nanovna::ChartKind::PhaseS11);
    check_right_click(phase, QStringLiteral("S11 Phase"));

    nanovna::GroupDelayChart delay;
    delay.setChartKind(nanovna::ChartKind::GroupDelayS11);
    check_right_click(delay, QStringLiteral("S11 Group Delay"));

    nanovna::TDRChart tdr;
    tdr.setChartKind(nanovna::ChartKind::Tdr);
    check_right_click(tdr, QStringLiteral("TDR"));

    nanovna::RealImagChart realimag;
    realimag.setChartKind(nanovna::ChartKind::RealImagS11);
    check_right_click(realimag, QStringLiteral("S11 Real / Imag"));
}

void TestMenuToolTips::menuTooltipTextsMatchBehavior()
{
    nanovna::MainWindow window;
    QMenu *view = nullptr;
    for (QAction *action : window.menuBar()->actions()) {
        if (action != nullptr && action->menu() != nullptr
            && action->text().contains(QStringLiteral("View"))) {
            view = action->menu();
            break;
        }
    }
    QVERIFY(view != nullptr);
    QAction *hover = actionNamed(view, QStringLiteral("Show Hover Readout"));
    QAction *crosshairs = actionNamed(view, QStringLiteral("Show Crosshairs"));
    QVERIFY(hover != nullptr);
    QVERIFY(crosshairs != nullptr);
    QCOMPARE(hover->toolTip(),
             QStringLiteral("Show snapped hover values. Tap H to cycle, hold C for momentary hover."));
    QCOMPARE(crosshairs->toolTip(),
             QStringLiteral(
                 "Show thin crosshair hairlines. Hold X for momentary hover with crosshairs."));

    nanovna::SmithChart smith;
    QMenu smith_menu;
    smith.fillContextMenu(&smith_menu);
    QAction *overlay = actionNamed(&smith_menu, QStringLiteral("Overlay S21"));
    QVERIFY(overlay != nullptr);
    QCOMPARE(overlay->toolTip(), QStringLiteral("Draw S21 on the same Smith chart as S11"));
    QAction *chart_crosshairs = actionNamed(&smith_menu, QStringLiteral("Show Crosshairs"));
    QVERIFY(chart_crosshairs != nullptr);
    QCOMPARE(chart_crosshairs->toolTip(),
             QStringLiteral("Show thin crosshair hairlines with hover (hold X)"));
}

void TestMenuToolTips::failedCalibrationSaveShowsDialogError()
{
    nanovna::VnaController controller;
    controller.connectReplay();
    QTRY_VERIFY_WITH_TIMEOUT(controller.isConnected(), 5000);
    controller.setSweepRange(1000000, 2000000, 1, 11);
    controller.setSweepMode(nanovna::SweepMode::Single);
    controller.startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(controller.hasCompletedRawSweep() && !controller.isSweeping(), 5000);
    insertIdealSol(controller);
    QString error;
    QVERIFY2(controller.applyCalibration(&error), qPrintable(error));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString keep = dir.filePath(QStringLiteral("keep.cal"));
    QVERIFY2(controller.saveCalibration(keep, &error), qPrintable(error));
    QFile original_file(keep);
    QVERIFY(original_file.open(QIODevice::ReadOnly));
    const QByteArray original = original_file.readAll();
    original_file.close();
    QVERIFY(!original.isEmpty());

    const QFileDevice::Permissions writable_dir = QFile::permissions(dir.path());
    RestoreDirPermissions restore(dir.path(), writable_dir);
    QVERIFY(QFile::setPermissions(dir.path(), QFileDevice::ReadOwner | QFileDevice::ExeOwner
                                                   | QFileDevice::ReadGroup | QFileDevice::ExeGroup
                                                   | QFileDevice::ReadOther | QFileDevice::ExeOther));
    restore.arm();
    if (directoryStillWritable(dir.path())) {
        QVERIFY(restore.restore());
        controller.disconnectDevice();
        QSKIP("directory stayed writable after removing write permission");
    }

    nanovna::CalibrationDialog dialog(&controller);
    dialog.show();
    QLabel *error_label = dialog.findChild<QLabel *>(QStringLiteral("calError"));
    QPushButton *save = dialog.findChild<QPushButton *>(QStringLiteral("calSave"));
    QVERIFY(error_label != nullptr);
    QVERIFY(save != nullptr);

    SaveDialogWatch watch;
    watch.acceptWhenShown(dir.path(), QStringLiteral("fresh.cal"));
    save->click();
    watch.stop();
    QVERIFY(restore.restore());
    QVERIFY2(watch.ran, "save dialog callback never ran");
    QVERIFY2(watch.error.isEmpty(), qPrintable(watch.error));
    QVERIFY2(error_label->text().contains(QStringLiteral("failed to write calibration")),
             qPrintable(error_label->text()));

    QFile check(keep);
    QVERIFY(check.open(QIODevice::ReadOnly));
    QCOMPARE(check.readAll(), original);
    controller.disconnectDevice();
}

void TestMenuToolTips::successfulCalibrationSaveClearsDialogError()
{
    nanovna::MainWindow window;
    window.show();
    QApplication::processEvents();

    auto *connect = window.findChild<QPushButton *>(QStringLiteral("serialConnect"));
    QVERIFY(connect != nullptr);
    connect->click();
    QTRY_VERIFY_WITH_TIMEOUT(connect->text() == QStringLiteral("Disconnect"), 5000);

    auto *controller = window.findChild<nanovna::VnaController *>();
    QVERIFY(controller != nullptr);
    controller->setSweepRange(1000000, 2000000, 1, 11);
    controller->setSweepMode(nanovna::SweepMode::Single);
    controller->startSweep();
    QTRY_VERIFY_WITH_TIMEOUT(controller->hasCompletedRawSweep() && !controller->isSweeping(), 5000);
    insertIdealSol(*controller);
    QString error;
    QVERIFY2(controller->applyCalibration(&error), qPrintable(error));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QFileDevice::Permissions writable_dir = QFile::permissions(dir.path());
    RestoreDirPermissions restore(dir.path(), writable_dir);
    QVERIFY(QFile::setPermissions(dir.path(), QFileDevice::ReadOwner | QFileDevice::ExeOwner
                                                   | QFileDevice::ReadGroup | QFileDevice::ExeGroup
                                                   | QFileDevice::ReadOther | QFileDevice::ExeOther));
    restore.arm();
    if (directoryStillWritable(dir.path())) {
        QVERIFY(restore.restore());
        QSKIP("directory stayed writable after removing write permission");
    }

    nanovna::CalibrationDialog *dialog = window.calibrationDialog();
    QVERIFY(dialog != nullptr);
    dialog->show();
    QLabel *error_label = dialog->findChild<QLabel *>(QStringLiteral("calError"));
    QPushButton *save = dialog->findChild<QPushButton *>(QStringLiteral("calSave"));
    QVERIFY(error_label != nullptr);
    QVERIFY(save != nullptr);

    SaveDialogWatch failed_watch;
    failed_watch.acceptWhenShown(dir.path(), QStringLiteral("fresh.cal"));
    save->click();
    failed_watch.stop();
    QVERIFY(restore.restore());
    QVERIFY2(failed_watch.ran, "failed save dialog callback never ran");
    QVERIFY2(failed_watch.error.isEmpty(), qPrintable(failed_watch.error));
    QVERIFY2(error_label->text().contains(QStringLiteral("failed to write calibration")),
             qPrintable(error_label->text()));

    SaveDialogWatch retry_watch;
    retry_watch.acceptWhenShown(dir.path(), QStringLiteral("retry.cal"));
    save->click();
    retry_watch.stop();
    QVERIFY2(retry_watch.ran, "retry save dialog callback never ran");
    QVERIFY2(retry_watch.error.isEmpty(), qPrintable(retry_watch.error));
    QVERIFY2(error_label->text().isEmpty(), qPrintable(error_label->text()));
    QVERIFY2(window.statusBar()->currentMessage().contains(QStringLiteral("Saved")),
             qPrintable(window.statusBar()->currentMessage()));
    QVERIFY(QFile::exists(dir.filePath(QStringLiteral("retry.cal"))));
}

QTEST_MAIN(TestMenuToolTips)
#include "test_menu_tooltips.moc"
