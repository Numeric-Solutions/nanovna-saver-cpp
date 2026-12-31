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

#include "dialog_scenario.hpp"
#include "scenario_settings.hpp"
#include "session/VnaController.hpp"
#include "ui/dialogs/CalibrationDialog.hpp"
#include "ui/main_window.hpp"
#include "ui_snapshot.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolBar>
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

using nanovna::Calibration;
using nanovna::CalibrationDialog;
using nanovna::MainWindow;
using nanovna::VnaController;
using nanovna::scenario::ModalScenarioWatch;
using nanovna::scenario::UiSnapshot;
using nanovna::scenario::captureUiSnapshot;
using nanovna::scenario::chooseComboData;
using nanovna::scenario::clickWidget;
using nanovna::scenario::closeAndDestroy;
using nanovna::scenario::diffUiSnapshots;
using nanovna::scenario::diffUiSnapshotsPrefix;
using nanovna::scenario::isolateProcessSettings;
using nanovna::scenario::makeScenarioWindow;
using nanovna::scenario::setCheckBox;

class TestDialogCalibration : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void saveCalCancelLeavesWorkingCalibrationUnchanged();
    void saveCalWritesLiteralFileAndWorkingState();
    void saveCalFailureLeavesWorkingCalibrationAndExistingFile();
    void saveCalFirstFailureLeavesUncalculatedCalibration();
    void saveCalDeclineOverwriteLeavesStateAndFile();
    void saveCalIncompleteStandardsLeavesWorkingCalibration();
    void applyDuringContinuousSweepLeavesCalibrationUnchanged();
    void applyWhileSweepStillStoppingLeavesCalibrationUnchanged();
    void stopApplyLoopNeverAppliesPreviousParameters();
    void resetRestoresShortDelayPicoseconds();
    void calSaveLoadRoundTripsShortDelaySeconds();
    void oldCalFileLoadsWithoutStoredDelay();
    void resetRestoresOpenDelayDefault();
};

namespace {

constexpr double kTypedShortL0 = 1.25e-12;
constexpr double kTypedShortL1 = 1.1e-20;
constexpr double kTypedShortL2 = 2.2e-30;
constexpr double kTypedShortL3 = 3.3e-40;
constexpr double kTypedOpenC0 = 4.4e-14;
constexpr double kTypedOpenC1 = 5.5e-23;
constexpr double kTypedOpenC2 = 6.6e-32;
constexpr double kTypedOpenC3 = 7.7e-41;
constexpr double kTypedLoadR = 49.25;
constexpr double kTypedLoadL = 1.5e-9;
constexpr double kTypedLoadC = 2.5e-12;
constexpr double kTypedShortDelayPs = 12.5;
constexpr double kTypedOpenDelayPs = 3.25;
constexpr double kTypedLoadDelayPs = 4.5;
constexpr double kTypedThroughDelayPs = 6.75;

constexpr double kRetryShortL0 = 2.5e-12;
constexpr double kRetryLoadR = 51.5;
constexpr double kRetryShortDelayPs = 8.0;

// Literal 1-port terms after a successful Save .cal with the typed PARAMS
// models above and the ideal SOL measurements below. Values are the
// in-memory result of applying those parameters and then calculating,
// which is the successful-save behaviour on main.
constexpr double kSavedE00Re1MHz = 0.0075568735419880191;
constexpr double kSavedE00Im1MHz = 0.00029153768272842362;
constexpr double kSavedE11Re1MHz = -0.007556835534901751;
constexpr double kSavedE11Im1MHz = -0.00033682891579780359;
constexpr double kSavedDeltaERe1MHz = -0.99999997963961518;
constexpr double kSavedDeltaEIm1MHz = -0.00011329474564192839;
constexpr double kSavedE00Re2MHz = 0.0075574689571987989;
constexpr double kSavedE00Im2MHz = 0.00058307519582724001;
constexpr double kSavedE11Re2MHz = -0.0075573169108813596;
constexpr double kSavedE11Im2MHz = -0.00067362614880350877;
constexpr double kSavedDeltaERe2MHz = -0.99999991857147841;
constexpr double kSavedDeltaEIm2MHz = -0.00022662674061514639;

const QByteArray kLiteralCalFile =
    QByteArrayLiteral("# Calibration data for NanoVNA-Saver\n"
                      "# Hz ShortR ShortI OpenR OpenI LoadR LoadI\n"
                      "1000000 -1 0 1 0 0 0\n"
                      "2000000 -1 0 1 0 0 0\n");

QByteArray normalizedNewlines(QByteArray bytes)
{
    bytes.replace("\r\n", "\n");
    return bytes;
}

QByteArray readAllBytes(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return file.readAll();
}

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

class RestoreCurrentDir
{
public:
    RestoreCurrentDir()
        : previous_(QDir::currentPath())
    {
    }

    ~RestoreCurrentDir() { QDir::setCurrent(previous_); }

    RestoreCurrentDir(const RestoreCurrentDir &) = delete;
    RestoreCurrentDir &operator=(const RestoreCurrentDir &) = delete;

    bool enter(const QString &path) { return QDir::setCurrent(path); }

private:
    QString previous_;
};

QString realText(double value)
{
    return QString::number(value, 'g', 17);
}

bool sameReal(double actual, double expected)
{
    if (std::isnan(actual) || std::isnan(expected)) {
        return std::isnan(actual) && std::isnan(expected);
    }
    return actual == expected;
}

QString requireReal(double actual, double expected, const QString &name)
{
    if (sameReal(actual, expected)) {
        return {};
    }
    return QStringLiteral("%1: expected %2 got %3").arg(name, realText(expected), realText(actual));
}

QString requireNearReal(double actual, double expected, const QString &name)
{
    // Same error-term tolerance as test_calibration.cpp: 1e-12 absolute and
    // 1e-10 relative. That is the documented calibration tolerance, and it
    // still rejects the ideal terms from saving before applying parameters.
    constexpr double kAbsTol = 1e-12;
    constexpr double kRelTol = 1e-10;
    if (std::isnan(actual) || std::isnan(expected)) {
        return requireReal(actual, expected, name);
    }
    const double diff = std::abs(actual - expected);
    if (diff <= kAbsTol || diff <= kRelTol * std::max(std::abs(actual), std::abs(expected))) {
        return {};
    }
    return QStringLiteral("%1: expected %2 got %3").arg(name, realText(expected), realText(actual));
}

QString requireText(const QString &actual, const QString &expected, const QString &name)
{
    if (actual == expected) {
        return {};
    }
    return QStringLiteral("%1: expected %2 got %3").arg(name, expected, actual);
}

QString requireBool(bool actual, bool expected, const QString &name)
{
    if (actual == expected) {
        return {};
    }
    return QStringLiteral("%1: expected %2 got %3")
        .arg(name, expected ? QStringLiteral("true") : QStringLiteral("false"),
             actual ? QStringLiteral("true") : QStringLiteral("false"));
}

QString appendCheck(const QString &first, const QString &second)
{
    if (first.isEmpty()) {
        return second;
    }
    if (second.isEmpty()) {
        return first;
    }
    return first + QLatin1Char('\n') + second;
}

QString workingCalibrationFingerprint(const Calibration &cal)
{
    QStringList lines;
    const auto add_text = [&](const QString &name, const QString &value) {
        lines.append(name + QLatin1Char('=') + value);
    };
    const auto add_real = [&](const QString &name, double value) {
        lines.append(name + QLatin1Char('=') + realText(value));
    };
    const auto add_bool = [&](const QString &name, bool value) {
        lines.append(name + QLatin1Char('=') + (value ? QStringLiteral("true") : QStringLiteral("false")));
    };
    const auto add_complex = [&](const QString &name, const nanovna::Complex &value) {
        add_real(name + QStringLiteral(".re"), value.real());
        add_real(name + QStringLiteral(".im"), value.imag());
    };
    add_bool(QStringLiteral("is_calculated"), cal.is_calculated);
    add_text(QStringLiteral("source"), cal.source);
    add_text(QStringLiteral("notes"), cal.notes.join(QLatin1Char('|')));
    add_text(QStringLiteral("short_state"), cal.cal_element.short_state);
    add_bool(QStringLiteral("short_is_ideal"), cal.cal_element.short_is_ideal);
    add_real(QStringLiteral("short_l0"), cal.cal_element.short_l0);
    add_real(QStringLiteral("short_l1"), cal.cal_element.short_l1);
    add_real(QStringLiteral("short_l2"), cal.cal_element.short_l2);
    add_real(QStringLiteral("short_l3"), cal.cal_element.short_l3);
    add_real(QStringLiteral("short_length"), cal.cal_element.short_length);
    add_text(QStringLiteral("open_state"), cal.cal_element.open_state);
    add_bool(QStringLiteral("open_is_ideal"), cal.cal_element.open_is_ideal);
    add_real(QStringLiteral("open_c0"), cal.cal_element.open_c0);
    add_real(QStringLiteral("open_c1"), cal.cal_element.open_c1);
    add_real(QStringLiteral("open_c2"), cal.cal_element.open_c2);
    add_real(QStringLiteral("open_c3"), cal.cal_element.open_c3);
    add_real(QStringLiteral("open_length"), cal.cal_element.open_length);
    add_text(QStringLiteral("load_state"), cal.cal_element.load_state);
    add_bool(QStringLiteral("load_is_ideal"), cal.cal_element.load_is_ideal);
    add_real(QStringLiteral("load_r"), cal.cal_element.load_r);
    add_real(QStringLiteral("load_l"), cal.cal_element.load_l);
    add_real(QStringLiteral("load_c"), cal.cal_element.load_c);
    add_real(QStringLiteral("load_length"), cal.cal_element.load_length);
    add_bool(QStringLiteral("through_is_ideal"), cal.cal_element.through_is_ideal);
    add_real(QStringLiteral("through_length"), cal.cal_element.through_length);
    add_text(QStringLiteral("shortCount"), QString::number(cal.dataSize(QStringLiteral("short"))));
    add_text(QStringLiteral("openCount"), QString::number(cal.dataSize(QStringLiteral("open"))));
    add_text(QStringLiteral("loadCount"), QString::number(cal.dataSize(QStringLiteral("load"))));
    for (const auto freq : cal.dataset.frequencies()) {
        const nanovna::CalData &point = cal.dataset.at(freq);
        const QString prefix = QStringLiteral("pt %1 ").arg(freq);
        add_complex(prefix + QStringLiteral("short"), point.short_m);
        add_complex(prefix + QStringLiteral("open"), point.open_m);
        add_complex(prefix + QStringLiteral("load"), point.load_m);
        add_complex(prefix + QStringLiteral("through"), point.through);
        add_complex(prefix + QStringLiteral("thrurefl"), point.thrurefl);
        add_complex(prefix + QStringLiteral("isolation"), point.isolation);
        add_complex(prefix + QStringLiteral("e00"), point.e00);
        add_complex(prefix + QStringLiteral("e11"), point.e11);
        add_complex(prefix + QStringLiteral("delta_e"), point.delta_e);
        add_complex(prefix + QStringLiteral("e10e01"), point.e10e01);
        add_complex(prefix + QStringLiteral("e30"), point.e30);
        add_complex(prefix + QStringLiteral("e22"), point.e22);
        add_complex(prefix + QStringLiteral("e10e32"), point.e10e32);
        add_bool(prefix + QStringLiteral("has_short"), point.has_short);
        add_bool(prefix + QStringLiteral("has_open"), point.has_open);
        add_bool(prefix + QStringLiteral("has_load"), point.has_load);
        add_bool(prefix + QStringLiteral("has_through"), point.has_through);
        add_bool(prefix + QStringLiteral("has_thrurefl"), point.has_thrurefl);
        add_bool(prefix + QStringLiteral("has_isolation"), point.has_isolation);
    }
    return lines.join(QLatin1Char('\n'));
}

QString typeLineEdit(QLineEdit *edit, const QString &text, const QString &name)
{
    if (edit == nullptr) {
        return QStringLiteral("missing line edit %1").arg(name);
    }
    if (QWidget *window = edit->window()) {
        nanovna::scenario::reactivateDialog(window);
    }
    edit->setFocus();
    QApplication::processEvents();
    if (!edit->hasFocus()) {
        return QStringLiteral("line edit %1 did not take focus").arg(name);
    }
    edit->selectAll();
    QTest::keyClicks(edit, text);
    QApplication::processEvents();
    QTest::keyClick(edit, Qt::Key_Tab);
    QApplication::processEvents();
    if (edit->text() != text) {
        return QStringLiteral("line edit %1 did not take %2 (text %3)").arg(name, text, edit->text());
    }
    return {};
}

QString requireLineEditText(CalibrationDialog &dialog, const QString &object_name, const QString &expected)
{
    auto *edit = dialog.findChild<QLineEdit *>(object_name);
    if (edit == nullptr) {
        return QStringLiteral("missing line edit %1").arg(object_name);
    }
    return requireText(edit->text(), expected, object_name);
}

QString requireCheckBox(CalibrationDialog &dialog, const QString &object_name, bool expected)
{
    auto *box = dialog.findChild<QCheckBox *>(object_name);
    if (box == nullptr) {
        return QStringLiteral("missing checkbox %1").arg(object_name);
    }
    return requireBool(box->isChecked(), expected, object_name);
}

QString requirePrimaryTypedFields(CalibrationDialog &dialog)
{
    QString error = requireCheckBox(dialog, QStringLiteral("calIdealShort"), false);
    error = appendCheck(error, requireCheckBox(dialog, QStringLiteral("calIdealOpen"), false));
    error = appendCheck(error, requireCheckBox(dialog, QStringLiteral("calIdealLoad"), false));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calShortL0"), QStringLiteral("1.25e-12")));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calShortL1"), QStringLiteral("1.1e-20")));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calShortL2"), QStringLiteral("2.2e-30")));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calShortL3"), QStringLiteral("3.3e-40")));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calOpenC0"), QStringLiteral("4.4e-14")));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calOpenC1"), QStringLiteral("5.5e-23")));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calOpenC2"), QStringLiteral("6.6e-32")));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calOpenC3"), QStringLiteral("7.7e-41")));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calLoadR"), QStringLiteral("49.25")));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calLoadL"), QStringLiteral("1.5e-9")));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calLoadC"), QStringLiteral("2.5e-12")));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calShortDelay"), QStringLiteral("12.5")));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calOpenDelay"), QStringLiteral("3.25")));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calLoadDelay"), QStringLiteral("4.5")));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calThroughDelay"), QStringLiteral("6.75")));
    return error;
}

QString requireRetryTypedFields(CalibrationDialog &dialog)
{
    QString error = requireLineEditText(dialog, QStringLiteral("calShortL0"), QStringLiteral("2.5e-12"));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calLoadR"), QStringLiteral("51.5")));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calShortDelay"), QStringLiteral("8")));
    error = appendCheck(error, requireLineEditText(dialog, QStringLiteral("calOpenC0"), QStringLiteral("4.4e-14")));
    error = appendCheck(error, requireCheckBox(dialog, QStringLiteral("calIdealShort"), false));
    return error;
}

QString clickNamedButton(QWidget &root, const QString &object_name)
{
    return clickWidget(root.findChild<QPushButton *>(object_name), object_name);
}

QString startContinuousSweep(MainWindow &window)
{
    auto *mode = window.findChild<QComboBox *>(QStringLiteral("sweepMode"));
    QString error = chooseComboData(mode, static_cast<int>(nanovna::SweepMode::Continuous),
                                    QStringLiteral("sweepMode"));
    if (!error.isEmpty()) {
        return error;
    }
    error = clickNamedButton(window, QStringLiteral("sweepStartButton"));
    if (!error.isEmpty()) {
        return error;
    }
    auto *controller = window.findChild<VnaController *>();
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    if (!QTest::qWaitFor([&]() { return controller->isSweeping(); }, 5000)) {
        return QStringLiteral("Continuous sweep did not start");
    }
    return {};
}

QString stopSweepAndWait(MainWindow &window)
{
    const QString error = clickNamedButton(window, QStringLiteral("sweepStopButton"));
    if (!error.isEmpty()) {
        return error;
    }
    auto *controller = window.findChild<VnaController *>();
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    if (!QTest::qWaitFor([&]() { return !controller->isSweeping(); }, 5000)) {
        return QStringLiteral("sweep did not stop");
    }
    QApplication::processEvents();
    return {};
}

QString clickToolbarCalibration(MainWindow &window)
{
    auto *toolbar = window.findChild<QToolBar *>(QStringLiteral("mainToolbar"));
    if (toolbar == nullptr) {
        return QStringLiteral("missing mainToolbar");
    }
    QAction *action = nullptr;
    for (QAction *candidate : toolbar->actions()) {
        if (candidate != nullptr && candidate->objectName() == QLatin1String("toolbarCalibration")) {
            action = candidate;
            break;
        }
    }
    if (action == nullptr) {
        return QStringLiteral("missing toolbarCalibration");
    }
    QWidget *button = toolbar->widgetForAction(action);
    return clickWidget(button, QStringLiteral("toolbarCalibration"));
}

QString connectReplay(MainWindow &window)
{
    auto *connect = window.findChild<QPushButton *>(QStringLiteral("serialConnect"));
    const QString click_error = clickWidget(connect, QStringLiteral("serialConnect"));
    if (!click_error.isEmpty()) {
        return click_error;
    }
    auto *controller = window.findChild<VnaController *>();
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    if (!QTest::qWaitFor([&]() { return controller->isConnected(); }, 5000)) {
        return QStringLiteral("ReplayVNA did not connect");
    }
    return {};
}

QString runSingleSweep(VnaController &controller)
{
    controller.setSweepRange(1000000, 2000000, 1, 2);
    controller.setSweepMode(nanovna::SweepMode::Single);
    controller.startSweep();
    if (!QTest::qWaitFor([&]() { return controller.hasCompletedRawSweep() && !controller.isSweeping(); },
                         5000)) {
        return QStringLiteral("single sweep did not finish");
    }
    return {};
}

void insertLiteralSol(VnaController &controller)
{
    controller.workingCalibration() = Calibration{};
    controller.workingCalibration().insert(QStringLiteral("short"),
                                           {{1000000, -1.0, 0.0}, {2000000, -1.0, 0.0}});
    controller.workingCalibration().insert(QStringLiteral("open"),
                                           {{1000000, 1.0, 0.0}, {2000000, 1.0, 0.0}});
    controller.workingCalibration().insert(QStringLiteral("load"),
                                           {{1000000, 0.0, 0.0}, {2000000, 0.0, 0.0}});
}

QString prepareCalibrationDialog(MainWindow &window, bool insert_sol)
{
    QString error = connectReplay(window);
    if (!error.isEmpty()) {
        return error;
    }
    auto *controller = window.findChild<VnaController *>();
    error = runSingleSweep(*controller);
    if (!error.isEmpty()) {
        return error;
    }
    if (insert_sol) {
        insertLiteralSol(*controller);
    } else {
        controller->workingCalibration() = Calibration{};
    }
    error = clickToolbarCalibration(window);
    if (!error.isEmpty()) {
        return error;
    }
    CalibrationDialog *dialog = window.calibrationDialog();
    if (dialog == nullptr || !dialog->isVisible()) {
        return QStringLiteral("Calibration dialog did not open");
    }
    return {};
}

QString typePrimaryParameters(CalibrationDialog &dialog)
{
    QString error = setCheckBox(dialog.findChild<QCheckBox *>(QStringLiteral("calIdealShort")), false,
                                QStringLiteral("calIdealShort"));
    error = appendCheck(error, setCheckBox(dialog.findChild<QCheckBox *>(QStringLiteral("calIdealOpen")),
                                           false, QStringLiteral("calIdealOpen")));
    error = appendCheck(error, setCheckBox(dialog.findChild<QCheckBox *>(QStringLiteral("calIdealLoad")),
                                           false, QStringLiteral("calIdealLoad")));
    error = appendCheck(error, typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calShortL0")),
                                            QStringLiteral("1.25e-12"), QStringLiteral("calShortL0")));
    error = appendCheck(error, typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calShortL1")),
                                            QStringLiteral("1.1e-20"), QStringLiteral("calShortL1")));
    error = appendCheck(error, typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calShortL2")),
                                            QStringLiteral("2.2e-30"), QStringLiteral("calShortL2")));
    error = appendCheck(error, typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calShortL3")),
                                            QStringLiteral("3.3e-40"), QStringLiteral("calShortL3")));
    error = appendCheck(error, typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calOpenC0")),
                                            QStringLiteral("4.4e-14"), QStringLiteral("calOpenC0")));
    error = appendCheck(error, typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calOpenC1")),
                                            QStringLiteral("5.5e-23"), QStringLiteral("calOpenC1")));
    error = appendCheck(error, typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calOpenC2")),
                                            QStringLiteral("6.6e-32"), QStringLiteral("calOpenC2")));
    error = appendCheck(error, typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calOpenC3")),
                                            QStringLiteral("7.7e-41"), QStringLiteral("calOpenC3")));
    error = appendCheck(error, typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calLoadR")),
                                            QStringLiteral("49.25"), QStringLiteral("calLoadR")));
    error = appendCheck(error, typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calLoadL")),
                                            QStringLiteral("1.5e-9"), QStringLiteral("calLoadL")));
    error = appendCheck(error, typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calLoadC")),
                                            QStringLiteral("2.5e-12"), QStringLiteral("calLoadC")));
    error = appendCheck(error, typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calShortDelay")),
                                            QStringLiteral("12.5"), QStringLiteral("calShortDelay")));
    error = appendCheck(error, typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calOpenDelay")),
                                            QStringLiteral("3.25"), QStringLiteral("calOpenDelay")));
    error = appendCheck(error, typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calLoadDelay")),
                                            QStringLiteral("4.5"), QStringLiteral("calLoadDelay")));
    error = appendCheck(error,
                        typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calThroughDelay")),
                                     QStringLiteral("6.75"), QStringLiteral("calThroughDelay")));
    return error;
}

QString typeRetryParameters(CalibrationDialog &dialog)
{
    QString error = typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calShortL0")),
                                 QStringLiteral("2.5e-12"), QStringLiteral("calShortL0"));
    error = appendCheck(error, typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calLoadR")),
                                            QStringLiteral("51.5"), QStringLiteral("calLoadR")));
    error = appendCheck(error, typeLineEdit(dialog.findChild<QLineEdit *>(QStringLiteral("calShortDelay")),
                                            QStringLiteral("8"), QStringLiteral("calShortDelay")));
    return error;
}

QString setSaveDialogFileName(QFileDialog *file_dialog, const QString &directory, const QString &file_name)
{
    file_dialog->setDirectory(directory);
    auto *name_edit = file_dialog->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
    if (name_edit == nullptr) {
        return QStringLiteral("save file dialog has no fileNameEdit");
    }
    name_edit->setText(file_name);
    QApplication::processEvents();
    if (name_edit->text() != file_name) {
        return QStringLiteral("fileNameEdit did not take %1 (text %2)").arg(file_name, name_edit->text());
    }
    return {};
}

QString answerOverwritePrompt()
{
    auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
    if (box == nullptr) {
        return QStringLiteral("overwrite prompt did not open");
    }
    if (!box->text().contains(QStringLiteral("already exists. Overwrite?"))) {
        return QStringLiteral("overwrite prompt text was %1").arg(box->text());
    }
    QAbstractButton *button = box->button(QMessageBox::No);
    if (button == nullptr) {
        box->reject();
        QApplication::processEvents();
        return QStringLiteral("overwrite prompt has no No button");
    }
    button->click();
    QApplication::processEvents();
    if (QApplication::activeModalWidget() != nullptr) {
        return QStringLiteral("overwrite prompt stayed open");
    }
    return {};
}

enum class SaveDialogAction {
    Cancel,
    Accept,
    DeclineOverwrite,
};

QString clickSaveCal(CalibrationDialog &dialog, SaveDialogAction action, const QString &directory,
                     const QString &file_name)
{
    auto *save = dialog.findChild<QPushButton *>(QStringLiteral("calSave"));
    // QFileDialog is a modal QDialog, not a popup. ModalScenarioWatch's
    // default modal target is the one that can see it; popup mode reports
    // that the dialog did not open.
    QString prompt_error;
    QTimer prompt_timer;
    prompt_timer.setSingleShot(true);
    QObject::connect(&prompt_timer, &QTimer::timeout, &prompt_timer, [&]() {
        if (!QTest::qWaitFor(
                []() {
                    return qobject_cast<QMessageBox *>(QApplication::activeModalWidget()) != nullptr;
                },
                5000)) {
            prompt_error = QStringLiteral("overwrite prompt did not open");
            return;
        }
        prompt_error = answerOverwritePrompt();
    });
    ModalScenarioWatch watch;
    watch.start([&]() -> QString {
        auto *file_dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        if (file_dialog == nullptr) {
            return QStringLiteral("save file dialog did not open");
        }
        const QString name_error = setSaveDialogFileName(file_dialog, directory, file_name);
        if (!name_error.isEmpty()) {
            return name_error;
        }
        if (action == SaveDialogAction::Cancel) {
            if (!QMetaObject::invokeMethod(file_dialog, "reject", Qt::DirectConnection)) {
                return QStringLiteral("could not cancel the save file dialog");
            }
            QApplication::processEvents();
            return {};
        }
        file_dialog->setOption(QFileDialog::DontConfirmOverwrite, true);
        if (!QMetaObject::invokeMethod(file_dialog, "accept", Qt::DirectConnection)) {
            return QStringLiteral("could not accept the save file dialog");
        }
        QApplication::processEvents();
        if (action == SaveDialogAction::DeclineOverwrite) {
            // The app asks "already exists. Overwrite?" only after this
            // callback returns and the file dialog closes. Start the answer
            // timer last so it cannot run inside the processEvents above.
            prompt_timer.start(0);
        }
        return {};
    });
    const QString click_error = clickWidget(save, QStringLiteral("calSave"));
    watch.stop();
    prompt_timer.stop();
    QApplication::processEvents();
    if (!click_error.isEmpty()) {
        return click_error;
    }
    if (!prompt_error.isEmpty()) {
        return prompt_error;
    }
    return watch.finishError();
}

QString clickLoadCal(CalibrationDialog &dialog, const QString &path)
{
    auto *load = dialog.findChild<QPushButton *>(QStringLiteral("calLoad"));
    ModalScenarioWatch watch;
    watch.start([&]() -> QString {
        auto *file_dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        if (file_dialog == nullptr) {
            return QStringLiteral("load file dialog did not open");
        }
        file_dialog->setDirectory(QFileInfo(path).absolutePath());
        auto *name_edit = file_dialog->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
        if (name_edit == nullptr) {
            return QStringLiteral("load file dialog has no fileNameEdit");
        }
        name_edit->setText(QFileInfo(path).fileName());
        QApplication::processEvents();
        if (!QMetaObject::invokeMethod(file_dialog, "accept", Qt::DirectConnection)) {
            return QStringLiteral("could not accept the load file dialog");
        }
        QApplication::processEvents();
        return {};
    });
    const QString click_error = clickWidget(load, QStringLiteral("calLoad"));
    watch.stop();
    QApplication::processEvents();
    if (!click_error.isEmpty()) {
        return click_error;
    }
    return watch.finishError();
}

QString requireDefaultWorkingCalibration(const Calibration &cal)
{
    QString error = requireBool(cal.is_calculated, false, QStringLiteral("is_calculated"));
    error = appendCheck(error, requireText(cal.cal_element.short_state, QString(),
                                           QStringLiteral("short_state")));
    error = appendCheck(error, requireBool(cal.cal_element.short_is_ideal, true,
                                           QStringLiteral("short_is_ideal")));
    error = appendCheck(error, requireReal(cal.cal_element.short_l0, 5.7e-12, QStringLiteral("short_l0")));
    error = appendCheck(error, requireReal(cal.cal_element.short_length, -34.2e-12,
                                           QStringLiteral("short_length")));
    error = appendCheck(error, requireBool(cal.cal_element.open_is_ideal, true,
                                           QStringLiteral("open_is_ideal")));
    error = appendCheck(error, requireReal(cal.cal_element.open_c0, 2.1e-14, QStringLiteral("open_c0")));
    error = appendCheck(error, requireBool(cal.cal_element.load_is_ideal, true,
                                           QStringLiteral("load_is_ideal")));
    error = appendCheck(error, requireReal(cal.cal_element.load_r, 50.0, QStringLiteral("load_r")));
    error = appendCheck(error, requireBool(cal.cal_element.through_is_ideal, true,
                                           QStringLiteral("through_is_ideal")));
    error = appendCheck(error, requireReal(cal.cal_element.through_length, 0.0,
                                           QStringLiteral("through_length")));
    error = appendCheck(error, requireText(QString::number(cal.dataSize(QStringLiteral("short"))),
                                           QStringLiteral("2"), QStringLiteral("shortCount")));
    return error;
}

QString requirePrimaryWorkingCalibration(const Calibration &cal)
{
    QString error = requireBool(cal.is_calculated, true, QStringLiteral("is_calculated"));
    error = appendCheck(error, requireText(cal.cal_element.short_state, QStringLiteral("PARAMS"),
                                           QStringLiteral("short_state")));
    error = appendCheck(error, requireBool(cal.cal_element.short_is_ideal, false,
                                           QStringLiteral("short_is_ideal")));
    error = appendCheck(error, requireReal(cal.cal_element.short_l0, kTypedShortL0, QStringLiteral("short_l0")));
    error = appendCheck(error, requireReal(cal.cal_element.short_l1, kTypedShortL1, QStringLiteral("short_l1")));
    error = appendCheck(error, requireReal(cal.cal_element.short_l2, kTypedShortL2, QStringLiteral("short_l2")));
    error = appendCheck(error, requireReal(cal.cal_element.short_l3, kTypedShortL3, QStringLiteral("short_l3")));
    error = appendCheck(error, requireReal(cal.cal_element.short_length, kTypedShortDelayPs / 1.0e12,
                                           QStringLiteral("short_length")));
    error = appendCheck(error, requireText(cal.cal_element.open_state, QStringLiteral("PARAMS"),
                                           QStringLiteral("open_state")));
    error = appendCheck(error, requireBool(cal.cal_element.open_is_ideal, false,
                                           QStringLiteral("open_is_ideal")));
    error = appendCheck(error, requireReal(cal.cal_element.open_c0, kTypedOpenC0, QStringLiteral("open_c0")));
    error = appendCheck(error, requireReal(cal.cal_element.open_c1, kTypedOpenC1, QStringLiteral("open_c1")));
    error = appendCheck(error, requireReal(cal.cal_element.open_c2, kTypedOpenC2, QStringLiteral("open_c2")));
    error = appendCheck(error, requireReal(cal.cal_element.open_c3, kTypedOpenC3, QStringLiteral("open_c3")));
    error = appendCheck(error, requireReal(cal.cal_element.open_length, kTypedOpenDelayPs / 1.0e12,
                                           QStringLiteral("open_length")));
    error = appendCheck(error, requireText(cal.cal_element.load_state, QStringLiteral("PARAMS"),
                                           QStringLiteral("load_state")));
    error = appendCheck(error, requireBool(cal.cal_element.load_is_ideal, false,
                                           QStringLiteral("load_is_ideal")));
    error = appendCheck(error, requireReal(cal.cal_element.load_r, kTypedLoadR, QStringLiteral("load_r")));
    error = appendCheck(error, requireReal(cal.cal_element.load_l, kTypedLoadL, QStringLiteral("load_l")));
    error = appendCheck(error, requireReal(cal.cal_element.load_c, kTypedLoadC, QStringLiteral("load_c")));
    error = appendCheck(error, requireReal(cal.cal_element.load_length, kTypedLoadDelayPs / 1.0e12,
                                           QStringLiteral("load_length")));
    error = appendCheck(error, requireBool(cal.cal_element.through_is_ideal, false,
                                           QStringLiteral("through_is_ideal")));
    error = appendCheck(error, requireReal(cal.cal_element.through_length, kTypedThroughDelayPs / 1.0e12,
                                           QStringLiteral("through_length")));
    return error;
}

QString requireSavedErrorTerms(const Calibration &cal)
{
    if (!cal.dataset.contains(1000000) || !cal.dataset.contains(2000000)) {
        return QStringLiteral("saved calibration is missing a frequency");
    }
    const nanovna::CalData &low = cal.dataset.at(1000000);
    const nanovna::CalData &high = cal.dataset.at(2000000);
    QString error = requireNearReal(low.e00.real(), kSavedE00Re1MHz, QStringLiteral("e00.re 1 MHz"));
    error = appendCheck(error, requireNearReal(low.e00.imag(), kSavedE00Im1MHz, QStringLiteral("e00.im 1 MHz")));
    error = appendCheck(error, requireNearReal(low.e11.real(), kSavedE11Re1MHz, QStringLiteral("e11.re 1 MHz")));
    error = appendCheck(error, requireNearReal(low.e11.imag(), kSavedE11Im1MHz, QStringLiteral("e11.im 1 MHz")));
    error = appendCheck(
        error, requireNearReal(low.delta_e.real(), kSavedDeltaERe1MHz, QStringLiteral("delta_e.re 1 MHz")));
    error = appendCheck(
        error, requireNearReal(low.delta_e.imag(), kSavedDeltaEIm1MHz, QStringLiteral("delta_e.im 1 MHz")));
    error = appendCheck(error, requireNearReal(high.e00.real(), kSavedE00Re2MHz, QStringLiteral("e00.re 2 MHz")));
    error = appendCheck(error, requireNearReal(high.e00.imag(), kSavedE00Im2MHz, QStringLiteral("e00.im 2 MHz")));
    error = appendCheck(error, requireNearReal(high.e11.real(), kSavedE11Re2MHz, QStringLiteral("e11.re 2 MHz")));
    error = appendCheck(error, requireNearReal(high.e11.imag(), kSavedE11Im2MHz, QStringLiteral("e11.im 2 MHz")));
    error = appendCheck(
        error, requireNearReal(high.delta_e.real(), kSavedDeltaERe2MHz, QStringLiteral("delta_e.re 2 MHz")));
    error = appendCheck(
        error, requireNearReal(high.delta_e.imag(), kSavedDeltaEIm2MHz, QStringLiteral("delta_e.im 2 MHz")));
    return error;
}

QString makeDirectoryReadOnly(const QString &path)
{
    if (!QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::ExeOwner | QFileDevice::ReadGroup
                                         | QFileDevice::ExeGroup | QFileDevice::ReadOther
                                         | QFileDevice::ExeOther)) {
        return QStringLiteral("could not remove write permission from %1").arg(path);
    }
    return {};
}

}  // namespace

void TestDialogCalibration::initTestCase()
{
    isolateProcessSettings(QStringLiteral("test_dialog_calibration"));
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
}

void TestDialogCalibration::saveCalCancelLeavesWorkingCalibrationUnchanged()
{
    nanovna::scenario::clearProcessSettings();
    auto window = makeScenarioWindow();
    QString error = prepareCalibrationDialog(*window, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    CalibrationDialog *dialog = window->calibrationDialog();
    QVERIFY(dialog != nullptr);
    error = typePrimaryParameters(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    auto *controller = window->findChild<VnaController *>();
    QVERIFY(controller != nullptr);
    const QString before_cal = workingCalibrationFingerprint(controller->workingCalibration());
    const UiSnapshot before = captureUiSnapshot(*window);
    error = requireDefaultWorkingCalibration(controller->workingCalibration());
    QVERIFY2(error.isEmpty(), qPrintable(error));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QTemporaryDir cwd;
    QVERIFY(cwd.isValid());
    RestoreCurrentDir restore_cwd;
    QVERIFY2(restore_cwd.enter(cwd.path()), "could not enter an empty temporary working directory");
    QVERIFY2(QDir(cwd.path()).entryList(QDir::Files | QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot).isEmpty(),
             "temporary working directory was not empty");
    error = clickSaveCal(*dialog, SaveDialogAction::Cancel, dir.path(), QStringLiteral("cancelled.cal"));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    QCOMPARE(workingCalibrationFingerprint(controller->workingCalibration()), before_cal);
    error = requireDefaultWorkingCalibration(controller->workingCalibration());
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = requirePrimaryTypedFields(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    const UiSnapshot after = captureUiSnapshot(*window);
    error = diffUiSnapshots(before, after, QStringLiteral("Save .cal cancel"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = diffUiSnapshotsPrefix(before, after, QStringLiteral("settings."),
                                  QStringLiteral("settings after Save .cal cancel"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY2(QDir(dir.path()).entryList(QDir::Files | QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot).isEmpty(),
             "cancelled Save .cal wrote a file");
    QVERIFY2(QDir(cwd.path()).entryList(QDir::Files | QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot).isEmpty(),
             "cancelled Save .cal wrote a file in the working directory");

    closeAndDestroy(window);
}

void TestDialogCalibration::saveCalWritesLiteralFileAndWorkingState()
{
    nanovna::scenario::clearProcessSettings();
    auto window = makeScenarioWindow();
    QString error = prepareCalibrationDialog(*window, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    CalibrationDialog *dialog = window->calibrationDialog();
    QVERIFY(dialog != nullptr);
    error = typePrimaryParameters(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    error = clickSaveCal(*dialog, SaveDialogAction::Accept, dir.path(), QStringLiteral("typed.cal"));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    auto *error_label = dialog->findChild<QLabel *>(QStringLiteral("calError"));
    QVERIFY(error_label != nullptr);
    QVERIFY2(error_label->text().isEmpty(), qPrintable(error_label->text()));

    const QString path = dir.filePath(QStringLiteral("typed.cal"));
    QVERIFY2(QFile::exists(path), "successful Save .cal did not write typed.cal");
    QCOMPARE(normalizedNewlines(readAllBytes(path)), kLiteralCalFile);

    auto *controller = window->findChild<VnaController *>();
    QVERIFY(controller != nullptr);
    error = requirePrimaryWorkingCalibration(controller->workingCalibration());
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = requireSavedErrorTerms(controller->workingCalibration());
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(controller->workingCalibration().dataset.at(1000000).short_m.real(), -1.0);
    QCOMPARE(controller->workingCalibration().dataset.at(1000000).open_m.real(), 1.0);
    QCOMPARE(controller->workingCalibration().dataset.at(2000000).load_m.real(), 0.0);

    closeAndDestroy(window);
}

void TestDialogCalibration::saveCalFailureLeavesWorkingCalibrationAndExistingFile()
{
    nanovna::scenario::clearProcessSettings();
    auto window = makeScenarioWindow();
    QString error = prepareCalibrationDialog(*window, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    CalibrationDialog *dialog = window->calibrationDialog();
    QVERIFY(dialog != nullptr);
    error = typePrimaryParameters(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    error = clickSaveCal(*dialog, SaveDialogAction::Accept, dir.path(), QStringLiteral("keep.cal"));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    const QString keep = dir.filePath(QStringLiteral("keep.cal"));
    const QByteArray original = readAllBytes(keep);
    QCOMPARE(normalizedNewlines(original), kLiteralCalFile);

    auto *controller = window->findChild<VnaController *>();
    QVERIFY(controller != nullptr);
    error = requirePrimaryWorkingCalibration(controller->workingCalibration());
    QVERIFY2(error.isEmpty(), qPrintable(error));
    const QString before_fail_cal = workingCalibrationFingerprint(controller->workingCalibration());
    const UiSnapshot before_fail = captureUiSnapshot(*window);

    error = typeRetryParameters(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    const QFileDevice::Permissions writable_dir = QFile::permissions(dir.path());
    RestoreDirPermissions restore(dir.path(), writable_dir);
    error = makeDirectoryReadOnly(dir.path());
    QVERIFY2(error.isEmpty(), qPrintable(error));
    restore.arm();
    if (directoryStillWritable(dir.path())) {
        QVERIFY(restore.restore());
        closeAndDestroy(window);
        QSKIP("directory stayed writable after removing write permission");
    }

    error = clickSaveCal(*dialog, SaveDialogAction::Accept, dir.path(), QStringLiteral("keep.cal"));
    QVERIFY(restore.restore());
    QVERIFY2(error.isEmpty(), qPrintable(error));

    auto *error_label = dialog->findChild<QLabel *>(QStringLiteral("calError"));
    QVERIFY(error_label != nullptr);
    QVERIFY2(error_label->text().contains(QStringLiteral("failed to write calibration")),
             qPrintable(error_label->text()));
    QCOMPARE(workingCalibrationFingerprint(controller->workingCalibration()), before_fail_cal);
    error = requirePrimaryWorkingCalibration(controller->workingCalibration());
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = requireSavedErrorTerms(controller->workingCalibration());
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = requireRetryTypedFields(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(controller->workingCalibration().cal_element.short_l0 != kRetryShortL0);
    QVERIFY(controller->workingCalibration().cal_element.load_r != kRetryLoadR);
    QVERIFY(controller->workingCalibration().cal_element.short_length != kRetryShortDelayPs / 1.0e12);
    const UiSnapshot after_fail = captureUiSnapshot(*window);
    error = diffUiSnapshots(before_fail, after_fail, QStringLiteral("Save .cal failed write"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(normalizedNewlines(readAllBytes(keep)), kLiteralCalFile);
    QVERIFY(!readAllBytes(keep).isEmpty());

    closeAndDestroy(window);
}

void TestDialogCalibration::saveCalFirstFailureLeavesUncalculatedCalibration()
{
    nanovna::scenario::clearProcessSettings();
    auto window = makeScenarioWindow();
    QString error = prepareCalibrationDialog(*window, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    CalibrationDialog *dialog = window->calibrationDialog();
    QVERIFY(dialog != nullptr);
    error = typePrimaryParameters(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    auto *controller = window->findChild<VnaController *>();
    QVERIFY(controller != nullptr);
    error = requireDefaultWorkingCalibration(controller->workingCalibration());
    QVERIFY2(error.isEmpty(), qPrintable(error));
    const QString before_cal = workingCalibrationFingerprint(controller->workingCalibration());
    const UiSnapshot before = captureUiSnapshot(*window);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QFileDevice::Permissions writable_dir = QFile::permissions(dir.path());
    RestoreDirPermissions restore(dir.path(), writable_dir);
    error = makeDirectoryReadOnly(dir.path());
    QVERIFY2(error.isEmpty(), qPrintable(error));
    restore.arm();
    if (directoryStillWritable(dir.path())) {
        QVERIFY(restore.restore());
        closeAndDestroy(window);
        QSKIP("directory stayed writable after removing write permission");
    }

    error = clickSaveCal(*dialog, SaveDialogAction::Accept, dir.path(), QStringLiteral("first-fail.cal"));
    QVERIFY(restore.restore());
    QVERIFY2(error.isEmpty(), qPrintable(error));

    auto *error_label = dialog->findChild<QLabel *>(QStringLiteral("calError"));
    QVERIFY(error_label != nullptr);
    QVERIFY2(error_label->text().contains(QStringLiteral("failed to write calibration")),
             qPrintable(error_label->text()));
    QCOMPARE(workingCalibrationFingerprint(controller->workingCalibration()), before_cal);
    error = requireDefaultWorkingCalibration(controller->workingCalibration());
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = requirePrimaryTypedFields(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    const UiSnapshot after = captureUiSnapshot(*window);
    error = diffUiSnapshots(before, after, QStringLiteral("Save .cal first failed write"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("first-fail.cal"))));

    closeAndDestroy(window);
}

void TestDialogCalibration::saveCalDeclineOverwriteLeavesStateAndFile()
{
    nanovna::scenario::clearProcessSettings();
    auto window = makeScenarioWindow();
    QString error = prepareCalibrationDialog(*window, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    CalibrationDialog *dialog = window->calibrationDialog();
    QVERIFY(dialog != nullptr);
    error = typePrimaryParameters(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    auto *controller = window->findChild<VnaController *>();
    QVERIFY(controller != nullptr);
    error = requireDefaultWorkingCalibration(controller->workingCalibration());
    QVERIFY2(error.isEmpty(), qPrintable(error));
    const QString before_cal = workingCalibrationFingerprint(controller->workingCalibration());
    const UiSnapshot before = captureUiSnapshot(*window);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString keep = dir.filePath(QStringLiteral("keep.cal"));
    {
        QFile file(keep);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QCOMPARE(file.write(kLiteralCalFile), kLiteralCalFile.size());
        QVERIFY(file.flush());
    }
    const QByteArray original = readAllBytes(keep);
    QCOMPARE(normalizedNewlines(original), kLiteralCalFile);

    error = clickSaveCal(*dialog, SaveDialogAction::DeclineOverwrite, dir.path(), QStringLiteral("keep"));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    QCOMPARE(workingCalibrationFingerprint(controller->workingCalibration()), before_cal);
    error = requireDefaultWorkingCalibration(controller->workingCalibration());
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = requirePrimaryTypedFields(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    const UiSnapshot after = captureUiSnapshot(*window);
    error = diffUiSnapshots(before, after, QStringLiteral("Save .cal decline overwrite"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(normalizedNewlines(readAllBytes(keep)), kLiteralCalFile);
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("keep"))));

    closeAndDestroy(window);
}

void TestDialogCalibration::saveCalIncompleteStandardsLeavesWorkingCalibration()
{
    nanovna::scenario::clearProcessSettings();
    auto window = makeScenarioWindow();
    QString error = prepareCalibrationDialog(*window, false);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    CalibrationDialog *dialog = window->calibrationDialog();
    QVERIFY(dialog != nullptr);
    error = typePrimaryParameters(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    auto *controller = window->findChild<VnaController *>();
    QVERIFY(controller != nullptr);
    error = requireBool(controller->workingCalibration().is_calculated, false, QStringLiteral("is_calculated"));
    error = appendCheck(error, requireText(QString::number(controller->workingCalibration().dataSize(
                                               QStringLiteral("short"))),
                                           QStringLiteral("0"), QStringLiteral("shortCount")));
    error = appendCheck(error, requireReal(controller->workingCalibration().cal_element.short_length, -34.2e-12,
                                           QStringLiteral("short_length")));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    const QString before_cal = workingCalibrationFingerprint(controller->workingCalibration());
    const UiSnapshot before = captureUiSnapshot(*window);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    error = clickSaveCal(*dialog, SaveDialogAction::Accept, dir.path(), QStringLiteral("incomplete.cal"));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    auto *error_label = dialog->findChild<QLabel *>(QStringLiteral("calError"));
    QVERIFY(error_label != nullptr);
    QVERIFY2(error_label->text().contains(
                 QStringLiteral("All of short, open and load calibration steps must be completed")),
             qPrintable(error_label->text()));
    QCOMPARE(workingCalibrationFingerprint(controller->workingCalibration()), before_cal);
    error = requireBool(controller->workingCalibration().is_calculated, false, QStringLiteral("is_calculated"));
    error = appendCheck(error, requireText(controller->workingCalibration().cal_element.short_state, QString(),
                                           QStringLiteral("short_state")));
    error = appendCheck(error, requireReal(controller->workingCalibration().cal_element.short_l0, 5.7e-12,
                                           QStringLiteral("short_l0")));
    error = appendCheck(error, requireReal(controller->workingCalibration().cal_element.load_r, 50.0,
                                           QStringLiteral("load_r")));
    error = appendCheck(error, requireReal(controller->workingCalibration().cal_element.short_length, -34.2e-12,
                                           QStringLiteral("short_length")));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = requirePrimaryTypedFields(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    const UiSnapshot after = captureUiSnapshot(*window);
    error = diffUiSnapshots(before, after, QStringLiteral("Save .cal incomplete standards"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY2(QDir(dir.path()).entryList(QDir::Files | QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot).isEmpty(),
             "incomplete Save .cal wrote a file");

    closeAndDestroy(window);
}

void TestDialogCalibration::applyDuringContinuousSweepLeavesCalibrationUnchanged()
{
    nanovna::scenario::clearProcessSettings();
    auto window = makeScenarioWindow();
    QString error = prepareCalibrationDialog(*window, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    CalibrationDialog *dialog = window->calibrationDialog();
    QVERIFY(dialog != nullptr);
    error = clickNamedButton(*dialog, QStringLiteral("calApply"));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    auto *controller = window->findChild<VnaController *>();
    QVERIFY(controller != nullptr);
    QVERIFY(controller->activeCalibration() != nullptr);
    error = requireBool(controller->workingCalibration().is_calculated, true, QStringLiteral("is_calculated"));
    error = appendCheck(error, requireText(controller->workingCalibration().cal_element.short_state,
                                           QStringLiteral("IDEAL"), QStringLiteral("short_state")));
    error = appendCheck(error, requireReal(controller->workingCalibration().cal_element.short_l0, 5.7e-12,
                                           QStringLiteral("short_l0")));
    error = appendCheck(error, requireReal(controller->workingCalibration().cal_element.load_r, 50.0,
                                           QStringLiteral("load_r")));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    const QString before_working = workingCalibrationFingerprint(controller->workingCalibration());
    const QString before_active = workingCalibrationFingerprint(*controller->activeCalibration());
    QCOMPARE(before_active, before_working);

    error = typePrimaryParameters(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = requirePrimaryTypedFields(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    error = startContinuousSweep(*window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(controller->isSweeping());

    QSignalSpy errors(controller, &VnaController::errorOccurred);
    error = clickNamedButton(*dialog, QStringLiteral("calApply"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(errors.count(), 1);
    QCOMPARE(errors.at(0).at(0).toString(), QStringLiteral("Stop the sweep first"));

    auto *error_label = dialog->findChild<QLabel *>(QStringLiteral("calError"));
    QVERIFY(error_label != nullptr);
    QCOMPARE(error_label->text(), QStringLiteral("Stop the sweep first"));
    QCOMPARE(workingCalibrationFingerprint(controller->workingCalibration()), before_working);
    QVERIFY(controller->activeCalibration() != nullptr);
    QCOMPARE(workingCalibrationFingerprint(*controller->activeCalibration()), before_active);
    error = requireBool(controller->workingCalibration().is_calculated, true, QStringLiteral("is_calculated"));
    error = appendCheck(error, requireText(controller->workingCalibration().cal_element.short_state,
                                           QStringLiteral("IDEAL"), QStringLiteral("short_state")));
    error = appendCheck(error, requireReal(controller->workingCalibration().cal_element.short_l0, 5.7e-12,
                                           QStringLiteral("short_l0")));
    error = appendCheck(error, requireReal(controller->workingCalibration().cal_element.load_r, 50.0,
                                           QStringLiteral("load_r")));
    error = appendCheck(error, requireReal(controller->activeCalibration()->cal_element.short_l0, 5.7e-12,
                                           QStringLiteral("active short_l0")));
    error = appendCheck(error, requireReal(controller->activeCalibration()->cal_element.load_r, 50.0,
                                           QStringLiteral("active load_r")));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = requirePrimaryTypedFields(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(controller->isSweeping());

    error = stopSweepAndWait(*window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(!controller->isSweeping());

    error = clickNamedButton(*dialog, QStringLiteral("calApply"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error_label = dialog->findChild<QLabel *>(QStringLiteral("calError"));
    QVERIFY(error_label != nullptr);
    QCOMPARE(error_label->text(), QString());
    error = requirePrimaryWorkingCalibration(controller->workingCalibration());
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(controller->activeCalibration() != nullptr);
    error = requirePrimaryWorkingCalibration(*controller->activeCalibration());
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = requirePrimaryTypedFields(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(controller->calibrationSummary().contains(QStringLiteral("1-port SOL")), true);

    closeAndDestroy(window);
}

void TestDialogCalibration::applyWhileSweepStillStoppingLeavesCalibrationUnchanged()
{
    nanovna::scenario::clearProcessSettings();
    auto window = makeScenarioWindow();
    QString error = prepareCalibrationDialog(*window, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    CalibrationDialog *dialog = window->calibrationDialog();
    QVERIFY(dialog != nullptr);
    error = clickNamedButton(*dialog, QStringLiteral("calApply"));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    auto *controller = window->findChild<VnaController *>();
    QVERIFY(controller != nullptr);
    QVERIFY(controller->activeCalibration() != nullptr);
    const QString before_working = workingCalibrationFingerprint(controller->workingCalibration());
    const QString before_active = workingCalibrationFingerprint(*controller->activeCalibration());

    error = typePrimaryParameters(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = startContinuousSweep(*window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QSignalSpy updated(controller, &VnaController::sweepUpdated);
    QVERIFY(updated.wait(5000));
    QVERIFY(controller->isSweeping());

    QString apply_error;
    QString working_after;
    QString active_after;
    bool sweeping_during_apply = false;
    qsizetype error_count = 0;
    QString emitted;
    controller->setAfterCancelGenerationBumpHookForTest([&]() {
        sweeping_during_apply = controller->isSweeping();
        QSignalSpy errors(controller, &VnaController::errorOccurred);
        apply_error = clickNamedButton(*dialog, QStringLiteral("calApply"));
        error_count = errors.count();
        if (error_count > 0) {
            emitted = errors.at(0).at(0).toString();
        }
        working_after = workingCalibrationFingerprint(controller->workingCalibration());
        if (controller->activeCalibration() != nullptr) {
            active_after = workingCalibrationFingerprint(*controller->activeCalibration());
        }
    });
    error = clickNamedButton(*window, QStringLiteral("sweepStopButton"));
    controller->setAfterCancelGenerationBumpHookForTest({});
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY2(apply_error.isEmpty(), qPrintable(apply_error));
    QVERIFY2(sweeping_during_apply, "Stop left the worker idle before Apply");
    QCOMPARE(error_count, 1);
    QCOMPARE(emitted, QStringLiteral("The sweep is still stopping. Try again when it finishes."));
    QCOMPARE(working_after, before_working);
    QCOMPARE(active_after, before_active);
    error = requirePrimaryTypedFields(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    error = stopSweepAndWait(*window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = clickNamedButton(*dialog, QStringLiteral("calApply"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = requirePrimaryWorkingCalibration(controller->workingCalibration());
    QVERIFY2(error.isEmpty(), qPrintable(error));

    closeAndDestroy(window);
}

void TestDialogCalibration::stopApplyLoopNeverAppliesPreviousParameters()
{
    nanovna::scenario::clearProcessSettings();
    auto window = makeScenarioWindow();
    QString error = prepareCalibrationDialog(*window, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    CalibrationDialog *dialog = window->calibrationDialog();
    QVERIFY(dialog != nullptr);
    error = clickNamedButton(*dialog, QStringLiteral("calApply"));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    auto *controller = window->findChild<VnaController *>();
    QVERIFY(controller != nullptr);
    error = typePrimaryParameters(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    auto *mode = window->findChild<QComboBox *>(QStringLiteral("sweepMode"));
    error = chooseComboData(mode, static_cast<int>(nanovna::SweepMode::Continuous),
                            QStringLiteral("sweepMode"));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    int refused = 0;
    int applied = 0;
    for (int cycle = 0; cycle < 684; ++cycle) {
        if (controller->activeCalibration() == nullptr
            || controller->workingCalibration().cal_element.short_state != QLatin1String("IDEAL")) {
            error = clickNamedButton(*dialog, QStringLiteral("calReset"));
            QVERIFY2(error.isEmpty(), qPrintable(error));
            insertLiteralSol(*controller);
            error = clickNamedButton(*dialog, QStringLiteral("calApply"));
            QVERIFY2(error.isEmpty(), qPrintable(error));
            error = typePrimaryParameters(*dialog);
            QVERIFY2(error.isEmpty(), qPrintable(error));
        }
        const QString before_working = workingCalibrationFingerprint(controller->workingCalibration());
        QVERIFY(controller->activeCalibration() != nullptr);
        const QString before_active = workingCalibrationFingerprint(*controller->activeCalibration());

        error = clickNamedButton(*window, QStringLiteral("sweepStartButton"));
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QVERIFY2(QTest::qWaitFor([&]() { return controller->isSweeping(); }, 5000),
                 "Continuous sweep did not start");
        // Stop without draining the finish, then Apply on the same turn so
        // a sweep that ends between the two isSweeping() reads is visible.
        controller->stopSweep();
        auto *apply = dialog->findChild<QPushButton *>(QStringLiteral("calApply"));
        QVERIFY(apply != nullptr);
        QSignalSpy errors(controller, &VnaController::errorOccurred);
        QTest::mouseClick(apply, Qt::LeftButton);

        if (errors.isEmpty()) {
            ++applied;
            error = requirePrimaryWorkingCalibration(controller->workingCalibration());
            QVERIFY2(error.isEmpty(), qPrintable(error));
            QVERIFY(controller->activeCalibration() != nullptr);
            error = requirePrimaryWorkingCalibration(*controller->activeCalibration());
            QVERIFY2(error.isEmpty(), qPrintable(error));
        } else {
            ++refused;
            QCOMPARE(errors.count(), 1);
            const QString message = errors.at(0).at(0).toString();
            QVERIFY2(message == QStringLiteral("Stop the sweep first")
                         || message
                             == QStringLiteral("The sweep is still stopping. Try again when it finishes."),
                     qPrintable(message));
            QCOMPARE(workingCalibrationFingerprint(controller->workingCalibration()), before_working);
            QVERIFY(controller->activeCalibration() != nullptr);
            QCOMPARE(workingCalibrationFingerprint(*controller->activeCalibration()), before_active);
            error = requirePrimaryTypedFields(*dialog);
            QVERIFY2(error.isEmpty(), qPrintable(error));
        }
        error = stopSweepAndWait(*window);
        QVERIFY2(error.isEmpty(), qPrintable(error));
    }
    QVERIFY2(refused + applied == 684, "Stop/Apply loop did not finish every cycle");
    QVERIFY2(refused > 0, "Stop/Apply loop never refused Apply");

    closeAndDestroy(window);
}

void TestDialogCalibration::resetRestoresShortDelayPicoseconds()
{
    nanovna::scenario::clearProcessSettings();
    auto window = makeScenarioWindow();
    QString error = prepareCalibrationDialog(*window, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    CalibrationDialog *dialog = window->calibrationDialog();
    QVERIFY(dialog != nullptr);
    error = typeLineEdit(dialog->findChild<QLineEdit *>(QStringLiteral("calShortDelay")),
                         QStringLiteral("12.5"), QStringLiteral("calShortDelay"));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    error = clickNamedButton(*dialog, QStringLiteral("calReset"));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    auto *controller = window->findChild<VnaController *>();
    QVERIFY(controller != nullptr);
    error = requireReal(controller->workingCalibration().cal_element.short_length, -34.2e-12,
                        QStringLiteral("short_length"));
    error = appendCheck(error, requireLineEditText(*dialog, QStringLiteral("calShortDelay"),
                                                   QStringLiteral("-34.2")));
    error = appendCheck(error, requireBool(controller->workingCalibration().is_calculated, false,
                                           QStringLiteral("is_calculated")));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(controller->activeCalibration() == nullptr);

    closeAndDestroy(window);
}

void TestDialogCalibration::calSaveLoadRoundTripsShortDelaySeconds()
{
    nanovna::scenario::clearProcessSettings();
    auto window = makeScenarioWindow();
    QString error = prepareCalibrationDialog(*window, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    CalibrationDialog *dialog = window->calibrationDialog();
    QVERIFY(dialog != nullptr);
    error = typePrimaryParameters(*dialog);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = clickNamedButton(*dialog, QStringLiteral("calApply"));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    auto *controller = window->findChild<VnaController *>();
    QVERIFY(controller != nullptr);
    error = requireReal(controller->workingCalibration().cal_element.short_length, 12.5e-12,
                        QStringLiteral("short_length"));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    error = clickSaveCal(*dialog, SaveDialogAction::Accept, dir.path(), QStringLiteral("delay.cal"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    const QString path = dir.filePath(QStringLiteral("delay.cal"));
    QVERIFY2(QFile::exists(path), "Save .cal did not write delay.cal");
    QCOMPARE(normalizedNewlines(readAllBytes(path)), kLiteralCalFile);

    // .cal files store the measured standards, not the delays. Load keeps
    // the working delay, which Apply stored as 12.5 ps in seconds.
    error = clickLoadCal(*dialog, path);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = requireReal(controller->workingCalibration().cal_element.short_length, 12.5e-12,
                        QStringLiteral("short_length after Load .cal"));
    error = appendCheck(error, requireBool(controller->workingCalibration().is_calculated, true,
                                           QStringLiteral("is_calculated")));
    error = appendCheck(error, requireLineEditText(*dialog, QStringLiteral("calShortDelay"),
                                                   QStringLiteral("12.5")));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    closeAndDestroy(window);
}

void TestDialogCalibration::oldCalFileLoadsWithoutStoredDelay()
{
    nanovna::scenario::clearProcessSettings();
    auto window = makeScenarioWindow();
    QString error = prepareCalibrationDialog(*window, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    CalibrationDialog *dialog = window->calibrationDialog();
    QVERIFY(dialog != nullptr);
    auto *controller = window->findChild<VnaController *>();
    QVERIFY(controller != nullptr);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("old-default.cal"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
    QCOMPARE(file.write(kLiteralCalFile), static_cast<qint64>(kLiteralCalFile.size()));
    file.close();

    // A .cal file stores the measured standards, not the delays. Load keeps
    // the current in-memory short delay, here an ordinary 12.5 ps value.
    controller->workingCalibration().cal_element.short_length = 12.5e-12;
    error = clickLoadCal(*dialog, path);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = requireReal(controller->workingCalibration().cal_element.short_length, 12.5e-12,
                        QStringLiteral("short_length after loading an old .cal"));
    error = appendCheck(error, requireBool(controller->workingCalibration().is_calculated, true,
                                           QStringLiteral("is_calculated")));
    error = appendCheck(error, requireText(QString::number(controller->workingCalibration().dataSize(
                                               QStringLiteral("short"))),
                                           QStringLiteral("2"), QStringLiteral("shortCount")));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    error = clickNamedButton(*dialog, QStringLiteral("calReset"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = requireReal(controller->workingCalibration().cal_element.short_length, -34.2e-12,
                        QStringLiteral("short_length after Reset"));
    error = appendCheck(error, requireLineEditText(*dialog, QStringLiteral("calShortDelay"),
                                                   QStringLiteral("-34.2")));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    closeAndDestroy(window);
}

void TestDialogCalibration::resetRestoresOpenDelayDefault()
{
    nanovna::scenario::clearProcessSettings();
    auto window = makeScenarioWindow();
    QString error = prepareCalibrationDialog(*window, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    CalibrationDialog *dialog = window->calibrationDialog();
    QVERIFY(dialog != nullptr);
    auto *controller = window->findChild<VnaController *>();
    QVERIFY(controller != nullptr);
    error = requireReal(controller->workingCalibration().cal_element.open_length, 0.0,
                        QStringLiteral("open_length"));
    error = appendCheck(error, requireLineEditText(*dialog, QStringLiteral("calOpenDelay"),
                                                   QStringLiteral("0")));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    error = typeLineEdit(dialog->findChild<QLineEdit *>(QStringLiteral("calOpenDelay")),
                         QStringLiteral("3.25"), QStringLiteral("calOpenDelay"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = clickNamedButton(*dialog, QStringLiteral("calReset"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = requireReal(controller->workingCalibration().cal_element.open_length, 0.0,
                        QStringLiteral("open_length after Reset"));
    error = appendCheck(error, requireLineEditText(*dialog, QStringLiteral("calOpenDelay"),
                                                   QStringLiteral("0")));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    closeAndDestroy(window);
}

QTEST_MAIN(TestDialogCalibration)
#include "test_dialog_calibration.moc"
