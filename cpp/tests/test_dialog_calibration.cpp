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

#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTemporaryDir>
#include <QToolBar>
#include <QtTest>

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
        lines.append(QStringLiteral("pt %1 short=%2,%3 open=%4,%5 load=%6,%7 e00=%8,%9")
                         .arg(freq)
                         .arg(realText(point.short_m.real()), realText(point.short_m.imag()),
                              realText(point.open_m.real()), realText(point.open_m.imag()),
                              realText(point.load_m.real()), realText(point.load_m.imag()),
                              realText(point.e00.real()), realText(point.e00.imag())));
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

QString prepareCalibrationDialog(MainWindow &window)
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
    insertLiteralSol(*controller);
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

QString dismissOverwritePromptIfPresent()
{
    auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
    if (box == nullptr) {
        return {};
    }
    QAbstractButton *yes = box->button(QMessageBox::Yes);
    if (yes == nullptr) {
        box->reject();
        QApplication::processEvents();
        return QStringLiteral("overwrite prompt has no Yes button");
    }
    yes->click();
    QApplication::processEvents();
    return {};
}

enum class SaveDialogAction {
    Cancel,
    Accept,
};

QString clickSaveCal(CalibrationDialog &dialog, SaveDialogAction action, const QString &directory,
                     const QString &file_name)
{
    auto *save = dialog.findChild<QPushButton *>(QStringLiteral("calSave"));
    // QFileDialog is a modal QDialog, not a popup. ModalScenarioWatch's
    // default modal target is the one that can see it; popup mode reports
    // that the dialog did not open.
    ModalScenarioWatch watch;
    watch.start([&]() -> QString {
        auto *file_dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        if (file_dialog == nullptr) {
            return QStringLiteral("save file dialog did not open");
        }
        if (action == SaveDialogAction::Cancel) {
            if (!QMetaObject::invokeMethod(file_dialog, "reject", Qt::DirectConnection)) {
                return QStringLiteral("could not cancel the save file dialog");
            }
            QApplication::processEvents();
            return {};
        }
        file_dialog->setOption(QFileDialog::DontConfirmOverwrite, true);
        file_dialog->setDirectory(directory);
        file_dialog->selectFile(file_name);
        if (!QMetaObject::invokeMethod(file_dialog, "accept", Qt::DirectConnection)) {
            return QStringLiteral("could not accept the save file dialog");
        }
        QApplication::processEvents();
        return dismissOverwritePromptIfPresent();
    });
    const QString click_error = clickWidget(save, QStringLiteral("calSave"));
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
    error = appendCheck(error, requireReal(cal.cal_element.short_length, -34.2,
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
    QString error = prepareCalibrationDialog(*window);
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
    error = clickSaveCal(*dialog, SaveDialogAction::Cancel, dir.path(), QStringLiteral("cancelled.cal"));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    QCOMPARE(workingCalibrationFingerprint(controller->workingCalibration()), before_cal);
    error = requireDefaultWorkingCalibration(controller->workingCalibration());
    QVERIFY2(error.isEmpty(), qPrintable(error));
    const UiSnapshot after = captureUiSnapshot(*window);
    error = diffUiSnapshots(before, after, QStringLiteral("Save .cal cancel"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    error = diffUiSnapshotsPrefix(before, after, QStringLiteral("settings."),
                                  QStringLiteral("settings after Save .cal cancel"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY2(QDir(dir.path()).entryList(QDir::Files | QDir::NoDotAndDotDot).isEmpty(),
             "cancelled Save .cal wrote a file");
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("cancelled.cal"))));

    closeAndDestroy(window);
}

void TestDialogCalibration::saveCalWritesLiteralFileAndWorkingState()
{
    nanovna::scenario::clearProcessSettings();
    auto window = makeScenarioWindow();
    QString error = prepareCalibrationDialog(*window);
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
    QCOMPARE(controller->workingCalibration().dataset.at(1000000).short_m.real(), -1.0);
    QCOMPARE(controller->workingCalibration().dataset.at(1000000).open_m.real(), 1.0);
    QCOMPARE(controller->workingCalibration().dataset.at(2000000).load_m.real(), 0.0);

    closeAndDestroy(window);
}

void TestDialogCalibration::saveCalFailureLeavesWorkingCalibrationAndExistingFile()
{
    nanovna::scenario::clearProcessSettings();
    auto window = makeScenarioWindow();
    QString error = prepareCalibrationDialog(*window);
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
    QVERIFY(QFile::setPermissions(dir.path(), QFileDevice::ReadOwner | QFileDevice::ExeOwner
                                                   | QFileDevice::ReadGroup | QFileDevice::ExeGroup
                                                   | QFileDevice::ReadOther | QFileDevice::ExeOther));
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

QTEST_MAIN(TestDialogCalibration)
#include "test_dialog_calibration.moc"
