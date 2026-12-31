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

#include "axis_settings_scenario.hpp"
#include "core/Formatting.hpp"
#include "dialog_scenario.hpp"
#include "marker_style_scenario.hpp"
#include "scenario_settings.hpp"
#include "session/VnaController.hpp"
#include "trace_style_scenario.hpp"
#include "typing_scenario.hpp"
#include "hardware/SweepSettings.h"
#include "ui/dialogs/AxisSettingsDialog.hpp"
#include "ui/dialogs/CalibrationDialog.hpp"
#include "ui/dialogs/MarkerStyleDialog.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "ui/main_window.hpp"
#include "ui/panels/SweepControlWidget.hpp"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QSignalSpy>
#include <QSpinBox>
#include <QtTest>

#include <cstdint>
#include <memory>

using nanovna::AverageCombineMode;
using nanovna::AxisSettingsDialog;
using nanovna::CalibrationDialog;
using nanovna::MainWindow;
using nanovna::OverlayAxis;
using nanovna::OverlaySignal;
using nanovna::SweepControlWidget;
using nanovna::VnaController;
using nanovna::formatFrequencyInputs;
using nanovna::parseFrequency;
using nanovna::scenario::TypingCommit;
using nanovna::scenario::TypingRequest;
using nanovna::scenario::axisSampleSweep;
using nanovna::scenario::axisShiftedSweep;
using nanovna::scenario::clearProcessSettings;
using nanovna::scenario::closeAndDestroy;
using nanovna::scenario::commitTypedField;
using nanovna::scenario::chooseComboData;
using nanovna::scenario::connectReplay;
using nanovna::scenario::isolateProcessSettings;
using nanovna::scenario::kAxisPaneLogMag;
using nanovna::scenario::makeScenarioWindow;
using nanovna::scenario::openAxisSettingsFromView;
using nanovna::scenario::setLogMagOverlay;
using nanovna::scenario::openMarkerStyleFromView;
using nanovna::scenario::openTraceStyleFromView;
using nanovna::scenario::typeOneKeyAtATime;
using nanovna::scenario::visibleTypedText;

class TestTypingScenarios : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanupTestCase();
    void parserFrequencyTable_data();
    void parserFrequencyTable();
    void panelFrequencyTyping_data();
    void panelFrequencyTyping();
    void panelFrequencyPartialsStayUncommitted_data();
    void panelFrequencyPartialsStayUncommitted();
    void panelFrequencyInvalidCommitKeepsPrevious();
    void panelFrequencyAltArrowKeepsTypedText();
    void markerFrequencyTyping_data();
    void markerFrequencyTyping();
    void markerFrequencyMarkerModelRefreshKeepsTypedText();
    void markerFrequencyAltArrowKeepsTypedText();
    void panelSpinTypingAndArrows_data();
    void panelSpinTypingAndArrows();
    void serialPointsArrowsWhileConnected();
    void serialBandwidthTypingAndArrows();
    void dialogNumericTyping_data();
    void dialogNumericTyping();
    void dialogSpinPartials_data();
    void dialogSpinPartials();
    void axisRangeTyping_data();
    void axisRangeTyping();
    void axisSignedPartialsStayUncommitted();
    void calibrationTyping_data();
    void calibrationTyping();
    void replaySweepDoesNotClobberTypedStart();
};

namespace {

QStringList prefixVisibles(const QString &text, const QString &suffix = {})
{
    QStringList visibles;
    for (qsizetype i = 1; i <= text.size(); ++i) {
        visibles.append(text.left(i) + suffix);
    }
    return visibles;
}

VnaController *controllerOf(MainWindow &window)
{
    return window.findChild<VnaController *>();
}

SweepControlWidget *sweepPanel(MainWindow &window)
{
    return window.findChild<SweepControlWidget *>();
}

QString connectAndWait(MainWindow &window)
{
    QString error = connectReplay(window);
    if (!error.isEmpty()) {
        return error;
    }
    auto *controller = controllerOf(window);
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    if (!QTest::qWaitFor([&]() { return controller->isConnected(); }, 5000)) {
        return QStringLiteral("ReplayVNA did not connect");
    }
    return {};
}

QString sweepInterrupt(MainWindow &window)
{
    auto *controller = controllerOf(window);
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    controller->setLiveSweep(axisShiftedSweep(), axisShiftedSweep());
    QApplication::processEvents();
    controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
    QApplication::processEvents();
    return {};
}

QString connectRefreshInterrupt(MainWindow &window)
{
    auto *controller = controllerOf(window);
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    if (!controller->isConnected()) {
        return QStringLiteral("ConnectRefresh needs a connected ReplayVNA");
    }
    const int next = controller->deviceInfo().datapoints == 101 ? 201 : 101;
    controller->setDevicePoints(next);
    QApplication::processEvents();
    return {};
}

QString markerModelRefreshInterrupt(MainWindow &window)
{
    auto *enable = window.findChild<QCheckBox *>(QStringLiteral("markerEnable_M2"));
    if (enable == nullptr) {
        return QStringLiteral("markerEnable_M2 missing");
    }
    QTest::mouseClick(enable, Qt::LeftButton);
    QApplication::processEvents();
    return {};
}

QString errorBeyondMarkerFreqRewrite(const QString &error)
{
    if (error.isEmpty()) {
        return {};
    }
    if (error.startsWith(QStringLiteral("markerFreq_M1 shows '"))
        && error.contains(QStringLiteral("expected '"))) {
        return {};
    }
    if (error == QStringLiteral("Alt+Right committed a marker nudge while markerFreq_M1 was focused")) {
        return {};
    }
    return error;
}

QString sweepValidationError(MainWindow &window)
{
    auto *panel = sweepPanel(window);
    if (panel == nullptr) {
        return QStringLiteral("sweep panel missing");
    }
    for (QLabel *label : panel->findChildren<QLabel *>()) {
        if (label->styleSheet().contains(QLatin1String("c62828")) && !label->text().trimmed().isEmpty()) {
            return label->text();
        }
    }
    auto *start = window.findChild<QLineEdit *>(QStringLiteral("sweepStart"));
    if (start != nullptr && start->styleSheet().contains(QLatin1String("c62828"))) {
        return QStringLiteral("sweepStart error stylesheet");
    }
    return {};
}

QString committedCalField(VnaController *controller, const QString &object_name)
{
    if (controller == nullptr) {
        return QStringLiteral("<missing>");
    }
    const auto &el = controller->workingCalibration().cal_element;
    if (object_name == QLatin1String("calLoadR")) {
        return QString::number(el.load_r, 'g', 17);
    }
    if (object_name == QLatin1String("calShortDelay")) {
        return QString::number(el.short_length, 'g', 17);
    }
    if (object_name == QLatin1String("calShortL0")) {
        return QString::number(el.short_l0, 'g', 17);
    }
    return QStringLiteral("<unknown>");
}

QString expectedCalCommitted(const QString &object_name, const QString &typed)
{
    bool ok = false;
    const double value = typed.toDouble(&ok);
    if (!ok) {
        return QStringLiteral("<invalid>");
    }
    if (object_name == QLatin1String("calShortDelay")) {
        return QString::number(value / 1.0e12, 'g', 17);
    }
    return QString::number(value, 'g', 17);
}

QString committedSweepHz(MainWindow &window, const QString &which)
{
    auto *panel = sweepPanel(window);
    if (panel == nullptr) {
        return QStringLiteral("<missing>");
    }
    const auto settings = panel->persistedSettings();
    if (which == QLatin1String("start")) {
        return QString::number(settings.start_hz);
    }
    if (which == QLatin1String("stop")) {
        return QString::number(settings.stop_hz);
    }
    const auto range = panel->currentRange();
    if (which == QLatin1String("center")) {
        return QString::number(range.centerHz());
    }
    return QString::number(range.spanHz());
}

QString typeFrequencyField(MainWindow &window, const QString &object_name, const QString &text,
                           const QString &committed_which, TypingCommit commit,
                           const QString &expected_committed_hz, const QString &expected_visible_after)
{
    auto *edit = window.findChild<QLineEdit *>(object_name);
    if (edit == nullptr) {
        return QStringLiteral("missing %1").arg(object_name);
    }
    TypingRequest request;
    request.field.widget = edit;
    request.field.name = object_name;
    request.field.committed_text = [&window, committed_which]() {
        return committedSweepHz(window, committed_which);
    };
    request.field.premature_error = [&window]() { return sweepValidationError(window); };
    request.text = text;
    request.expected_visible = prefixVisibles(text);
    request.committed_before = committedSweepHz(window, committed_which);
    request.interrupt = [&window]() { return sweepInterrupt(window); };
    QString error = typeOneKeyAtATime(request);
    if (!error.isEmpty()) {
        return error;
    }
    error = commitTypedField(edit, commit, nullptr, object_name);
    if (!error.isEmpty()) {
        return error;
    }
    if (!expected_visible_after.isNull() && edit->text() != expected_visible_after) {
        return QStringLiteral("%1 shows '%2' after commit, expected '%3'")
            .arg(object_name, edit->text(), expected_visible_after);
    }
    if (!expected_committed_hz.isNull()
        && committedSweepHz(window, committed_which) != expected_committed_hz) {
        return QStringLiteral("%1 committed %2 Hz, expected %3")
            .arg(object_name, committedSweepHz(window, committed_which), expected_committed_hz);
    }
    return {};
}

}  // namespace

void TestTypingScenarios::initTestCase()
{
    isolateProcessSettings(QStringLiteral("test_typing_scenarios"));
    QLocale::setDefault(QLocale::c());
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
}

void TestTypingScenarios::init()
{
    clearProcessSettings();
}

void TestTypingScenarios::cleanupTestCase()
{
    clearProcessSettings();
}

void TestTypingScenarios::parserFrequencyTable_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<qint64>("hz");
    QTest::newRow("4 MHz") << QStringLiteral("4 MHz") << qint64{4000000};
    QTest::newRow("7.5 MHz") << QStringLiteral("7.5 MHz") << qint64{7500000};
    QTest::newRow("0.5 MHz") << QStringLiteral("0.5 MHz") << qint64{500000};
    QTest::newRow("3.5 Hz rounds") << QStringLiteral("3.5") << qint64{4};
    QTest::newRow("7.5 Hz rounds") << QStringLiteral("7.5") << qint64{8};
    QTest::newRow("1GHz") << QStringLiteral("1GHz") << qint64{1000000000};
    QTest::newRow("900 M") << QStringLiteral("900 M") << qint64{900000000};
    QTest::newRow("5 m is mega") << QStringLiteral("5 m") << qint64{5000000};
    QTest::newRow("0,5 rejected") << QStringLiteral("0,5") << qint64{-1};
    QTest::newRow("not-a-frequency") << QStringLiteral("not-a-frequency") << qint64{-1};
}

void TestTypingScenarios::parserFrequencyTable()
{
    QFETCH(QString, text);
    QFETCH(qint64, hz);
    QCOMPARE(parseFrequency(text), static_cast<std::int64_t>(hz));
}

void TestTypingScenarios::panelFrequencyTyping_data()
{
    QTest::addColumn<QString>("object_name");
    QTest::addColumn<QString>("which");
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("committed_hz");
    QTest::addColumn<int>("commit");

    QTest::newRow("sweepStart-4MHz-Return") << QStringLiteral("sweepStart") << QStringLiteral("start")
                                            << QStringLiteral("4 MHz") << QStringLiteral("4000000")
                                            << static_cast<int>(TypingCommit::Return);
    QTest::newRow("sweepStart-4MHz-Tab") << QStringLiteral("sweepStart") << QStringLiteral("start")
                                         << QStringLiteral("4 MHz") << QStringLiteral("4000000")
                                         << static_cast<int>(TypingCommit::Tab);
    QTest::newRow("sweepStop-20MHz-Return") << QStringLiteral("sweepStop") << QStringLiteral("stop")
                                            << QStringLiteral("20 MHz") << QStringLiteral("20000000")
                                            << static_cast<int>(TypingCommit::Return);
    QTest::newRow("sweepStop-20MHz-Tab") << QStringLiteral("sweepStop") << QStringLiteral("stop")
                                         << QStringLiteral("20 MHz") << QStringLiteral("20000000")
                                         << static_cast<int>(TypingCommit::Tab);
    QTest::newRow("sweepCenter-16MHz-Return") << QStringLiteral("sweepCenter") << QStringLiteral("center")
                                              << QStringLiteral("16 MHz") << QStringLiteral("16000000")
                                              << static_cast<int>(TypingCommit::Return);
    QTest::newRow("sweepCenter-16MHz-Tab") << QStringLiteral("sweepCenter") << QStringLiteral("center")
                                           << QStringLiteral("16 MHz") << QStringLiteral("16000000")
                                           << static_cast<int>(TypingCommit::Tab);
    QTest::newRow("sweepSpan-10MHz-Return") << QStringLiteral("sweepSpan") << QStringLiteral("span")
                                            << QStringLiteral("10 MHz") << QStringLiteral("10000000")
                                            << static_cast<int>(TypingCommit::Return);
    QTest::newRow("sweepSpan-10MHz-Tab") << QStringLiteral("sweepSpan") << QStringLiteral("span")
                                         << QStringLiteral("10 MHz") << QStringLiteral("10000000")
                                         << static_cast<int>(TypingCommit::Tab);
    QTest::newRow("sweepStop-1GHz") << QStringLiteral("sweepStop") << QStringLiteral("stop")
                                    << QStringLiteral("1GHz") << QStringLiteral("1000000000")
                                    << static_cast<int>(TypingCommit::Return);
    QTest::newRow("sweepStop-900M") << QStringLiteral("sweepStop") << QStringLiteral("stop")
                                    << QStringLiteral("900 M") << QStringLiteral("900000000")
                                    << static_cast<int>(TypingCommit::Tab);
    QTest::newRow("sweepStart-5m") << QStringLiteral("sweepStart") << QStringLiteral("start")
                                   << QStringLiteral("5 m") << QStringLiteral("5000000")
                                   << static_cast<int>(TypingCommit::Return);
    QTest::newRow("sweepStart-7.5MHz") << QStringLiteral("sweepStart") << QStringLiteral("start")
                                       << QStringLiteral("7.5 MHz") << QStringLiteral("7500000")
                                       << static_cast<int>(TypingCommit::Tab);
    QTest::newRow("sweepStart-0.5MHz") << QStringLiteral("sweepStart") << QStringLiteral("start")
                                       << QStringLiteral("0.5 MHz") << QStringLiteral("500000")
                                       << static_cast<int>(TypingCommit::Return);
}

void TestTypingScenarios::panelFrequencyTyping()
{
    QFETCH(QString, object_name);
    QFETCH(QString, which);
    QFETCH(QString, text);
    QFETCH(QString, committed_hz);
    QFETCH(int, commit);

    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = connectAndWait(*window);
    }
    QString expected_hz = committed_hz;
    QString expected_visible;
    if (error.isEmpty() && expected_hz.isEmpty()) {
        expected_hz = QString::number(parseFrequency(text));
    }
    if (error.isEmpty()) {
        expected_visible = formatFrequencyInputs(static_cast<double>(expected_hz.toLongLong()));
        error = typeFrequencyField(*window, object_name, text, which, static_cast<TypingCommit>(commit),
                                   expected_hz, expected_visible);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::panelFrequencyPartialsStayUncommitted_data()
{
    QTest::addColumn<QString>("object_name");
    QTest::addColumn<QString>("which");
    QTest::addColumn<QString>("partial");
    const QStringList partials = {QStringLiteral("3."), QStringLiteral("0."), QStringLiteral("7."),
                                  QStringLiteral("."), QStringLiteral("1e"), QStringLiteral("1e-"),
                                  QStringLiteral("5."), QStringLiteral("900 "), QStringLiteral("1G"),
                                  QStringLiteral("5 ")};
    const QStringList fields = {QStringLiteral("sweepStart"), QStringLiteral("sweepStop"),
                                QStringLiteral("sweepCenter"), QStringLiteral("sweepSpan")};
    const QStringList whichs = {QStringLiteral("start"), QStringLiteral("stop"), QStringLiteral("center"),
                                QStringLiteral("span")};
    for (int i = 0; i < fields.size(); ++i) {
        for (const QString &partial : partials) {
            QTest::newRow(qPrintable(fields.at(i) + QLatin1Char('-') + partial))
                << fields.at(i) << whichs.at(i) << partial;
        }
    }
}

void TestTypingScenarios::panelFrequencyPartialsStayUncommitted()
{
    QFETCH(QString, object_name);
    QFETCH(QString, which);
    QFETCH(QString, partial);

    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = connectAndWait(*window);
    }
    auto *edit = window ? window->findChild<QLineEdit *>(object_name) : nullptr;
    if (error.isEmpty() && edit == nullptr) {
        error = QStringLiteral("missing %1").arg(object_name);
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = object_name;
        request.field.committed_text = [&]() { return committedSweepHz(*window, which); };
        request.field.premature_error = [&]() { return sweepValidationError(*window); };
        request.text = partial;
        request.expected_visible = prefixVisibles(partial);
        request.committed_before = committedSweepHz(*window, which);
        request.interrupt = [&]() -> QString {
            const QString sweep_error = sweepInterrupt(*window);
            if (!sweep_error.isEmpty()) {
                return sweep_error;
            }
            return connectRefreshInterrupt(*window);
        };
        error = typeOneKeyAtATime(request);
        if (error.isEmpty() && edit->text() != partial) {
            error = QStringLiteral("%1 shows '%2' after partial '%3'").arg(object_name, edit->text(), partial);
        }
        if (error.isEmpty() && committedSweepHz(*window, which) != request.committed_before) {
            error = QStringLiteral("%1 committed value changed before editingFinished").arg(object_name);
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::panelFrequencyInvalidCommitKeepsPrevious()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = connectAndWait(*window);
    }
    const QString before = window ? committedSweepHz(*window, QStringLiteral("start")) : QString();
    if (error.isEmpty()) {
        error = typeFrequencyField(*window, QStringLiteral("sweepStart"), QStringLiteral("not-a-frequency"),
                                   QStringLiteral("start"), TypingCommit::Return, before, QString());
    }
    if (error.isEmpty() && committedSweepHz(*window, QStringLiteral("start")) != before) {
        error = QStringLiteral("invalid start commit changed the committed frequency");
    }
    if (error.isEmpty()) {
        auto *edit = window->findChild<QLineEdit *>(QStringLiteral("sweepStart"));
        if (edit == nullptr) {
            error = QStringLiteral("missing sweepStart");
        } else {
            TypingRequest request;
            request.field.widget = edit;
            request.field.name = QStringLiteral("sweepStart");
            request.field.committed_text = [&]() {
                return committedSweepHz(*window, QStringLiteral("start"));
            };
            request.text = QStringLiteral("0,5");
            request.expected_visible = prefixVisibles(QStringLiteral("0,5"));
            request.committed_before = before;
            request.require_no_premature_error = false;
            request.interrupt = [&]() { return sweepInterrupt(*window); };
            error = typeOneKeyAtATime(request);
            if (error.isEmpty()) {
                error = commitTypedField(edit, TypingCommit::Tab, nullptr, QStringLiteral("sweepStart"));
            }
            if (error.isEmpty() && committedSweepHz(*window, QStringLiteral("start")) != before) {
                error = QStringLiteral("comma start commit changed the committed frequency");
            }
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::panelFrequencyAltArrowKeepsTypedText()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = connectAndWait(*window);
    }
    auto *edit = window ? window->findChild<QLineEdit *>(QStringLiteral("sweepStart")) : nullptr;
    if (error.isEmpty() && edit == nullptr) {
        error = QStringLiteral("missing sweepStart");
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = QStringLiteral("sweepStart");
        request.field.committed_text = [&]() {
            return committedSweepHz(*window, QStringLiteral("start"));
        };
        request.field.premature_error = [&]() { return sweepValidationError(*window); };
        request.text = QStringLiteral("4.");
        request.expected_visible = prefixVisibles(QStringLiteral("4."));
        request.committed_before = committedSweepHz(*window, QStringLiteral("start"));
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            QTest::keyClick(edit, Qt::Key_Right, Qt::AltModifier);
            QApplication::processEvents();
            if (edit->text() != QStringLiteral("4.")) {
                error = QStringLiteral("sweepStart shows '%1' after Alt+Right while typing '4.', expected '4.'")
                            .arg(edit->text());
            } else if (committedSweepHz(*window, QStringLiteral("start")) != request.committed_before) {
                error = QStringLiteral("Alt+Right committed the partial start frequency");
            }
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::markerFrequencyTyping_data()
{
    QTest::addColumn<QString>("object_name");
    QTest::addColumn<int>("marker_id");
    QTest::addColumn<QString>("text");
    QTest::addColumn<qint64>("hz");
    QTest::newRow("M1-20MHz") << QStringLiteral("markerFreq_M1") << 1 << QStringLiteral("20 MHz")
                              << qint64{20000000};
    QTest::newRow("M2-7.5MHz") << QStringLiteral("markerFreq_M2") << 2 << QStringLiteral("7.5 MHz")
                               << qint64{7500000};
    QTest::newRow("M1-5m") << QStringLiteral("markerFreq_M1") << 1 << QStringLiteral("5 m") << qint64{5000000};
    QTest::newRow("M1-900M") << QStringLiteral("markerFreq_M1") << 1 << QStringLiteral("900 M")
                             << qint64{900000000};
}

void TestTypingScenarios::markerFrequencyTyping()
{
    QFETCH(QString, object_name);
    QFETCH(int, marker_id);
    QFETCH(QString, text);
    QFETCH(qint64, hz);

    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    auto *edit = window ? window->findChild<QLineEdit *>(object_name) : nullptr;
    if (error.isEmpty() && edit == nullptr) {
        error = QStringLiteral("missing %1").arg(object_name);
    }
    if (error.isEmpty()) {
        const auto before = controller->markers().marker(marker_id);
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = object_name;
        request.field.committed_text = [controller, marker_id]() {
            const auto marker = controller->markers().marker(marker_id);
            return marker.has_value() ? QString::number(marker->freq_hz) : QStringLiteral("<missing>");
        };
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.committed_before = before.has_value() ? QString::number(before->freq_hz) : QString();
        request.interrupt = [&]() { return sweepInterrupt(*window); };
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            error = commitTypedField(edit, TypingCommit::Tab, nullptr, object_name);
        }
        const auto marker = controller->markers().marker(marker_id);
        if (error.isEmpty() && (!marker.has_value() || marker->freq_hz != hz)) {
            error = QStringLiteral("%1 committed %2, expected %3")
                        .arg(object_name)
                        .arg(marker.has_value() ? marker->freq_hz : -1)
                        .arg(hz);
        }
        if (error.isEmpty()
            && edit->text() != formatFrequencyInputs(static_cast<double>(hz))) {
            error = QStringLiteral("%1 shows '%2' after commit, expected '%3'")
                        .arg(object_name, edit->text(), formatFrequencyInputs(static_cast<double>(hz)));
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::markerFrequencyMarkerModelRefreshKeepsTypedText()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    auto *edit = window ? window->findChild<QLineEdit *>(QStringLiteral("markerFreq_M1")) : nullptr;
    if (controller == nullptr || edit == nullptr) {
        setup_error = QStringLiteral("markerFreq_M1 or controller missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
        const auto before = controller->markers().marker(1);
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = QStringLiteral("markerFreq_M1");
        request.field.committed_text = [controller]() {
            const auto marker = controller->markers().marker(1);
            return marker.has_value() ? QString::number(marker->freq_hz) : QStringLiteral("<missing>");
        };
        request.text = QStringLiteral("12.");
        request.expected_visible = prefixVisibles(QStringLiteral("12."));
        request.committed_before = before.has_value() ? QString::number(before->freq_hz) : QString();
        request.interrupt = [&]() { return markerModelRefreshInterrupt(*window); };
        error = typeOneKeyAtATime(request);
    }
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    const QString other = errorBeyondMarkerFreqRewrite(error);
    QVERIFY2(other.isEmpty(), qPrintable(other));
    // Confirmed: MarkerControlWidget::updateRowsInPlace() setTexts every
    // markerFreq_* field and does not skip the focused editor.
    QEXPECT_FAIL("",
                 "TODO: MarkerControlWidget::updateRowsInPlace rewrites markerFreq_M1 while it "
                 "has focus after markersChanged. The fix PR must delete this QEXPECT_FAIL and "
                 "keep the QVERIFY2.",
                 Continue);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::markerFrequencyAltArrowKeepsTypedText()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    auto *edit = window ? window->findChild<QLineEdit *>(QStringLiteral("markerFreq_M1")) : nullptr;
    if (controller == nullptr || edit == nullptr) {
        setup_error = QStringLiteral("markerFreq_M1 or controller missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
        const auto before = controller->markers().marker(1);
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = QStringLiteral("markerFreq_M1");
        request.field.committed_text = [controller]() {
            const auto marker = controller->markers().marker(1);
            return marker.has_value() ? QString::number(marker->freq_hz) : QStringLiteral("<missing>");
        };
        request.text = QStringLiteral("12.");
        request.expected_visible = prefixVisibles(QStringLiteral("12."));
        request.committed_before = before.has_value() ? QString::number(before->freq_hz) : QString();
        request.require_committed_unchanged = true;
        setup_error = typeOneKeyAtATime(request);
        if (setup_error.isEmpty()) {
            QTest::keyClick(edit, Qt::Key_Right, Qt::AltModifier);
            QApplication::processEvents();
            if (visibleTypedText(edit) != QStringLiteral("12.")) {
                error = QStringLiteral("markerFreq_M1 shows '%1' after Alt+Right while typing '12.', expected '12.'")
                            .arg(visibleTypedText(edit));
            } else if (before.has_value() && controller->markers().marker(1)->freq_hz != before->freq_hz) {
                error = QStringLiteral("Alt+Right committed a marker nudge while markerFreq_M1 was focused");
            }
        }
    }
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    const QString other = errorBeyondMarkerFreqRewrite(error);
    QVERIFY2(other.isEmpty(), qPrintable(other));
    // Confirmed: MainWindow::handleMarkerShortcut nudges the marker on Alt+Arrow
    // even while markerFreq_M1 has focus, and the panel then rewrites the field.
    QEXPECT_FAIL("",
                 "TODO: Alt+Arrow while typing in markerFreq_M1 nudges the marker and rewrites "
                 "the focused frequency text. The fix PR must delete this QEXPECT_FAIL and keep "
                 "the QVERIFY2.",
                 Continue);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::panelSpinTypingAndArrows_data()
{
    QTest::addColumn<QString>("object_name");
    QTest::addColumn<QString>("typed");
    QTest::addColumn<int>("committed");
    QTest::newRow("segments-3") << QStringLiteral("sweepSegments") << QStringLiteral("3") << 3;
    QTest::newRow("averages-5") << QStringLiteral("sweepAverages") << QStringLiteral("5") << 5;
    QTest::newRow("truncates-1") << QStringLiteral("sweepTruncates") << QStringLiteral("1") << 1;
}

void TestTypingScenarios::panelSpinTypingAndArrows()
{
    QFETCH(QString, object_name);
    QFETCH(QString, typed);
    QFETCH(int, committed);

    QString error;
    auto window = makeScenarioWindow();
    auto *spin = window ? window->findChild<QSpinBox *>(object_name) : nullptr;
    if (spin == nullptr) {
        error = QStringLiteral("missing %1").arg(object_name);
    } else if (object_name == QLatin1String("sweepTruncates")) {
        auto *combine = window->findChild<QComboBox *>(QStringLiteral("sweepCombineMode"));
        error = chooseComboData(combine, static_cast<int>(AverageCombineMode::TrimmedMean),
                                QStringLiteral("sweepCombineMode"));
        if (error.isEmpty() && (!spin->isVisible() || !spin->isEnabled())) {
            error = QStringLiteral("sweepTruncates stayed hidden after Trimmed Mean");
        }
    }
    if (error.isEmpty() && spin != nullptr) {
        TypingRequest request;
        request.field.widget = spin;
        request.field.name = object_name;
        request.field.committed_updates_per_key = spin->keyboardTracking();
        request.field.committed_text = [spin]() { return QString::number(spin->value()); };
        request.text = typed;
        request.expected_visible = prefixVisibles(typed);
        request.committed_before = QString::number(spin->value());
        request.require_committed_unchanged = !spin->keyboardTracking();
        request.interrupt = [&]() { return sweepInterrupt(*window); };
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            error = commitTypedField(spin, TypingCommit::Tab, nullptr, object_name);
        }
        if (error.isEmpty() && spin->value() != committed) {
            error = QStringLiteral("%1 value %2, expected %3").arg(object_name).arg(spin->value()).arg(committed);
        }
        if (error.isEmpty()) {
            spin->setFocus();
            QApplication::processEvents();
            const int before_up = spin->value();
            QTest::keyClick(spin, Qt::Key_Up);
            QApplication::processEvents();
            if (spin->value() != before_up + spin->singleStep()) {
                error = QStringLiteral("%1 Up moved to %2, expected %3")
                            .arg(object_name)
                            .arg(spin->value())
                            .arg(before_up + spin->singleStep());
            }
        }
        if (error.isEmpty()) {
            const int before_down = spin->value();
            QTest::keyClick(spin, Qt::Key_Down);
            QApplication::processEvents();
            if (spin->value() != before_down - spin->singleStep()) {
                error = QStringLiteral("%1 Down moved to %2, expected %3")
                            .arg(object_name)
                            .arg(spin->value())
                            .arg(before_down - spin->singleStep());
            }
        }
        if (error.isEmpty()) {
            const int before_page = spin->value();
            QTest::keyClick(spin, Qt::Key_PageUp);
            QApplication::processEvents();
            if (spin->value() <= before_page) {
                error = QStringLiteral("%1 PageUp did not increase from %2").arg(object_name).arg(before_page);
            }
        }
        if (error.isEmpty()) {
            const int before_page = spin->value();
            QTest::keyClick(spin, Qt::Key_PageDown);
            QApplication::processEvents();
            if (spin->value() >= before_page) {
                error = QStringLiteral("%1 PageDown did not decrease from %2").arg(object_name).arg(before_page);
            }
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::serialPointsArrowsWhileConnected()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = connectAndWait(*window);
    }
    auto *points = window ? window->findChild<QSpinBox *>(QStringLiteral("serialPoints")) : nullptr;
    if (error.isEmpty() && points == nullptr) {
        error = QStringLiteral("serialPoints missing");
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = points;
        request.field.name = QStringLiteral("serialPoints");
        request.field.committed_updates_per_key = points->keyboardTracking();
        request.field.committed_text = [points]() { return QString::number(points->value()); };
        request.text = QStringLiteral("101");
        request.expected_visible = prefixVisibles(QStringLiteral("101"));
        request.committed_before = QString::number(points->value());
        request.require_committed_unchanged = !points->keyboardTracking();
        request.interrupt = [&]() { return connectRefreshInterrupt(*window); };
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            error = commitTypedField(points, TypingCommit::Tab, nullptr, QStringLiteral("serialPoints"));
        }
        if (error.isEmpty() && points->value() != 101) {
            error = QStringLiteral("serialPoints value %1 after typing 101").arg(points->value());
        }
        if (error.isEmpty()) {
            points->setFocus();
            QApplication::processEvents();
            QVERIFY(points->hasFocus());
            QTest::keyClick(points, Qt::Key_Up);
            QApplication::processEvents();
            if (points->value() != 201) {
                error = QStringLiteral("serialPoints Up from typed 101 went to %1, expected 201")
                            .arg(points->value());
            }
        }
        if (error.isEmpty()) {
            QTest::keyClick(points, Qt::Key_PageDown);
            QApplication::processEvents();
            const int after_page = points->value();
            const bool legal = after_page == 11 || after_page == 51 || after_page == 101 || after_page == 201
                || after_page == 401;
            if (!legal || after_page >= 201) {
                error = QStringLiteral("serialPoints PageDown went to %1, expected a legal value below 201")
                            .arg(after_page);
            }
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::serialBandwidthTypingAndArrows()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = connectAndWait(*window);
    }
    auto *bandwidth = window ? window->findChild<QSpinBox *>(QStringLiteral("serialBandwidth")) : nullptr;
    if (error.isEmpty() && bandwidth == nullptr) {
        error = QStringLiteral("serialBandwidth missing");
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = bandwidth;
        request.field.name = QStringLiteral("serialBandwidth");
        request.field.committed_updates_per_key = bandwidth->keyboardTracking();
        request.field.committed_text = [bandwidth]() { return QString::number(bandwidth->value()); };
        request.text = QStringLiteral("2000");
        request.expected_visible = prefixVisibles(QStringLiteral("2000"), bandwidth->suffix());
        request.committed_before = QString::number(bandwidth->value());
        request.require_committed_unchanged = !bandwidth->keyboardTracking();
        request.interrupt = [&]() { return connectRefreshInterrupt(*window); };
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            error = commitTypedField(bandwidth, TypingCommit::Tab, nullptr, QStringLiteral("serialBandwidth"));
        }
        if (error.isEmpty() && bandwidth->value() != 2000) {
            error = QStringLiteral("serialBandwidth value %1 after typing 2000").arg(bandwidth->value());
        }
        if (error.isEmpty()) {
            bandwidth->setFocus();
            QApplication::processEvents();
            const int before_up = bandwidth->value();
            QTest::keyClick(bandwidth, Qt::Key_Up);
            QApplication::processEvents();
            if (bandwidth->value() != before_up + bandwidth->singleStep()) {
                error = QStringLiteral("serialBandwidth Up moved to %1, expected %2")
                            .arg(bandwidth->value())
                            .arg(before_up + bandwidth->singleStep());
            }
        }
        if (error.isEmpty()) {
            const int before_down = bandwidth->value();
            QTest::keyClick(bandwidth, Qt::Key_Down);
            QApplication::processEvents();
            if (bandwidth->value() != before_down - bandwidth->singleStep()) {
                error = QStringLiteral("serialBandwidth Down moved to %1, expected %2")
                            .arg(bandwidth->value())
                            .arg(before_down - bandwidth->singleStep());
            }
        }
        if (error.isEmpty()) {
            const int before_page = bandwidth->value();
            QTest::keyClick(bandwidth, Qt::Key_PageUp);
            QApplication::processEvents();
            if (bandwidth->value() <= before_page) {
                error = QStringLiteral("serialBandwidth PageUp did not increase from %1").arg(before_page);
            }
        }
        if (error.isEmpty()) {
            const int before_page = bandwidth->value();
            QTest::keyClick(bandwidth, Qt::Key_PageDown);
            QApplication::processEvents();
            if (bandwidth->value() >= before_page) {
                error = QStringLiteral("serialBandwidth PageDown did not decrease from %1").arg(before_page);
            }
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::dialogNumericTyping_data()
{
    QTest::addColumn<QString>("dialog");
    QTest::addColumn<QString>("object_name");
    QTest::addColumn<QString>("typed");
    QTest::addColumn<QString>("suffix");
    QTest::addColumn<double>("value");
    QTest::newRow("trace-width-3.5") << QStringLiteral("trace") << QStringLiteral("traceLineWidth")
                                     << QStringLiteral("3.5") << QStringLiteral(" px") << 3.5;
    QTest::newRow("trace-width-0.5") << QStringLiteral("trace") << QStringLiteral("traceLineWidth")
                                     << QStringLiteral("0.5") << QStringLiteral(" px") << 0.5;
    QTest::newRow("trace-size-7.5") << QStringLiteral("trace") << QStringLiteral("traceMarkerSize")
                                    << QStringLiteral("7.5") << QStringLiteral(" px") << 7.5;
    QTest::newRow("trace-size-0.5") << QStringLiteral("trace") << QStringLiteral("traceMarkerSize")
                                    << QStringLiteral("0.5") << QStringLiteral(" px") << 0.5;
    QTest::newRow("marker-size-7.5") << QStringLiteral("marker") << QStringLiteral("markerStyleSize")
                                     << QStringLiteral("7.5") << QStringLiteral(" px") << 7.5;
    QTest::newRow("axis-font-7.5") << QStringLiteral("axis") << QStringLiteral("axisFontSizePt")
                                   << QStringLiteral("7.5") << QStringLiteral(" pt") << 7.5;
    QTest::newRow("axis-ticks-3") << QStringLiteral("axis") << QStringLiteral("axisMinorTicksPerMajor")
                                  << QStringLiteral("3") << QString() << 3.0;
}

void TestTypingScenarios::dialogNumericTyping()
{
    QFETCH(QString, dialog);
    QFETCH(QString, object_name);
    QFETCH(QString, typed);
    QFETCH(QString, suffix);
    QFETCH(double, value);

    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        if (dialog == QLatin1String("trace")) {
            error = openTraceStyleFromView(*window);
        } else if (dialog == QLatin1String("marker")) {
            error = openMarkerStyleFromView(*window);
        } else {
            error = openAxisSettingsFromView(*window);
        }
    }
    QWidget *root = window.get();
    if (dialog == QLatin1String("trace")) {
        root = window->findChild<nanovna::TraceStyleDialog *>();
    } else if (dialog == QLatin1String("marker")) {
        root = window->findChild<nanovna::MarkerStyleDialog *>();
    } else {
        root = window->findChild<AxisSettingsDialog *>();
    }
    auto *spin = root != nullptr ? root->findChild<QAbstractSpinBox *>(object_name) : nullptr;
    if (error.isEmpty() && spin == nullptr) {
        error = QStringLiteral("missing %1").arg(object_name);
    }
    if (error.isEmpty() && dialog == QLatin1String("axis")) {
        auto *axis = window->findChild<AxisSettingsDialog *>();
        if (axis != nullptr) {
            error = nanovna::scenario::selectAxisTab(axis, 3, QStringLiteral("Style / Ticks"));
        }
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = spin;
        request.field.name = object_name;
        request.field.committed_updates_per_key = true;
        request.text = typed;
        request.expected_visible = prefixVisibles(typed, suffix);
        request.require_committed_unchanged = false;
        request.interrupt = [&]() { return sweepInterrupt(*window); };
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            error = commitTypedField(spin, TypingCommit::Tab, nullptr, object_name);
        }
        if (error.isEmpty()) {
            if (auto *dspin = qobject_cast<QDoubleSpinBox *>(spin)) {
                if (dspin->value() != value) {
                    error = QStringLiteral("%1 value %2, expected %3")
                                .arg(object_name)
                                .arg(dspin->value())
                                .arg(value);
                }
            } else if (auto *ispin = qobject_cast<QSpinBox *>(spin)) {
                if (ispin->value() != static_cast<int>(value)) {
                    error = QStringLiteral("%1 value %2, expected %3")
                                .arg(object_name)
                                .arg(ispin->value())
                                .arg(static_cast<int>(value));
                }
            }
        }
        if (error.isEmpty() && object_name == QLatin1String("axisMinorTicksPerMajor")) {
            auto *ispin = qobject_cast<QSpinBox *>(spin);
            if (ispin == nullptr) {
                error = QStringLiteral("axisMinorTicksPerMajor is not a spin box");
            } else {
                ispin->setFocus();
                QApplication::processEvents();
                const int before_up = ispin->value();
                QTest::keyClick(ispin, Qt::Key_Up);
                QApplication::processEvents();
                if (ispin->value() != before_up + ispin->singleStep()) {
                    error = QStringLiteral("axisMinorTicksPerMajor Up moved to %1, expected %2")
                                .arg(ispin->value())
                                .arg(before_up + ispin->singleStep());
                }
                if (error.isEmpty()) {
                    const int before_down = ispin->value();
                    QTest::keyClick(ispin, Qt::Key_Down);
                    QApplication::processEvents();
                    if (ispin->value() != before_down - ispin->singleStep()) {
                        error = QStringLiteral("axisMinorTicksPerMajor Down moved to %1, expected %2")
                                    .arg(ispin->value())
                                    .arg(before_down - ispin->singleStep());
                    }
                }
                if (error.isEmpty()) {
                    const int before_page = ispin->value();
                    QTest::keyClick(ispin, Qt::Key_PageUp);
                    QApplication::processEvents();
                    if (ispin->value() <= before_page) {
                        error = QStringLiteral("axisMinorTicksPerMajor PageUp did not increase from %1")
                                    .arg(before_page);
                    }
                }
                if (error.isEmpty()) {
                    const int before_page = ispin->value();
                    QTest::keyClick(ispin, Qt::Key_PageDown);
                    QApplication::processEvents();
                    if (ispin->value() >= before_page) {
                        error = QStringLiteral("axisMinorTicksPerMajor PageDown did not decrease from %1")
                                    .arg(before_page);
                    }
                }
            }
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::dialogSpinPartials_data()
{
    QTest::addColumn<QString>("dialog");
    QTest::addColumn<QString>("object_name");
    QTest::addColumn<QString>("partial");
    QTest::addColumn<QString>("suffix");
    QTest::newRow("trace-width-3.") << QStringLiteral("trace") << QStringLiteral("traceLineWidth")
                                    << QStringLiteral("3.") << QStringLiteral(" px");
    QTest::newRow("trace-width-0.") << QStringLiteral("trace") << QStringLiteral("traceLineWidth")
                                    << QStringLiteral("0.") << QStringLiteral(" px");
    QTest::newRow("marker-size-7.") << QStringLiteral("marker") << QStringLiteral("markerStyleSize")
                                    << QStringLiteral("7.") << QStringLiteral(" px");
    QTest::newRow("axis-font-7.") << QStringLiteral("axis") << QStringLiteral("axisFontSizePt")
                                  << QStringLiteral("7.") << QStringLiteral(" pt");
}

void TestTypingScenarios::dialogSpinPartials()
{
    QFETCH(QString, dialog);
    QFETCH(QString, object_name);
    QFETCH(QString, partial);
    QFETCH(QString, suffix);

    QString error;
    auto window = makeScenarioWindow();
    if (dialog == QLatin1String("trace")) {
        error = openTraceStyleFromView(*window);
    } else if (dialog == QLatin1String("marker")) {
        error = openMarkerStyleFromView(*window);
    } else {
        error = openAxisSettingsFromView(*window);
    }
    QWidget *root = window.get();
    if (dialog == QLatin1String("trace")) {
        root = window->findChild<nanovna::TraceStyleDialog *>();
    } else if (dialog == QLatin1String("marker")) {
        root = window->findChild<nanovna::MarkerStyleDialog *>();
    } else {
        root = window->findChild<AxisSettingsDialog *>();
        if (root != nullptr) {
            error = nanovna::scenario::selectAxisTab(qobject_cast<AxisSettingsDialog *>(root), 3,
                                                     QStringLiteral("Style / Ticks"));
        }
    }
    auto *spin = root != nullptr ? root->findChild<QAbstractSpinBox *>(object_name) : nullptr;
    if (error.isEmpty() && spin == nullptr) {
        error = QStringLiteral("missing %1").arg(object_name);
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = spin;
        request.field.name = object_name;
        request.field.committed_updates_per_key = true;
        request.text = partial;
        request.expected_visible = prefixVisibles(partial, suffix);
        request.require_committed_unchanged = false;
        request.interrupt = [&]() { return sweepInterrupt(*window); };
        error = typeOneKeyAtATime(request);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisRangeTyping_data()
{
    QTest::addColumn<QString>("object_name");
    QTest::addColumn<QString>("text");
    QTest::newRow("ymin-3.5") << QStringLiteral("axisYMin") << QStringLiteral("-45.5");
    QTest::newRow("ymax-7.5") << QStringLiteral("axisYMax") << QStringLiteral("12.5");
    QTest::newRow("xmin-100.5M") << QStringLiteral("axisXMin") << QStringLiteral("100.5M");
    QTest::newRow("xmax-100e6") << QStringLiteral("axisXMax") << QStringLiteral("100e6");
    QTest::newRow("xmin-5m") << QStringLiteral("axisXMin") << QStringLiteral("5 m");
    QTest::newRow("rightymin-1.0") << QStringLiteral("axisRightYMin") << QStringLiteral("1.0");
    QTest::newRow("rightymax-3.0") << QStringLiteral("axisRightYMax") << QStringLiteral("3.0");
}

void TestTypingScenarios::axisRangeTyping()
{
    QFETCH(QString, object_name);
    QFETCH(QString, text);

    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        auto *controller = controllerOf(*window);
        if (controller == nullptr) {
            error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
    }
    if (error.isEmpty() && object_name.startsWith(QLatin1String("axisRightY"))) {
        error = setLogMagOverlay(*window, OverlaySignal::S11Swr, OverlayAxis::RightY);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    if (error.isEmpty() && object_name.startsWith(QLatin1String("axisRightY"))) {
        error = nanovna::scenario::selectAxisTab(dialog, 2, QStringLiteral("Right Y-Axis"));
        auto *auto_right =
            dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY"))
                              : nullptr;
        if (error.isEmpty() && auto_right != nullptr && auto_right->isChecked()) {
            error = nanovna::scenario::setCheckBox(auto_right, false, QStringLiteral("axisAutoRangeRightY"));
        }
    } else if (error.isEmpty() && object_name.startsWith(QLatin1String("axisY"))) {
        error = nanovna::scenario::selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
        auto *auto_y = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"));
        if (error.isEmpty() && auto_y != nullptr && auto_y->isChecked()) {
            error = nanovna::scenario::setCheckBox(auto_y, false, QStringLiteral("axisAutoRangeY"));
        }
    } else if (error.isEmpty()) {
        auto *auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                         : nullptr;
        if (auto_x != nullptr && auto_x->isChecked()) {
            error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
        }
    }
    auto *edit = dialog != nullptr ? dialog->findChild<QLineEdit *>(object_name) : nullptr;
    if (error.isEmpty() && edit == nullptr) {
        error = QStringLiteral("missing %1").arg(object_name);
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = object_name;
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        request.interrupt = [&]() { return sweepInterrupt(*window); };
        error = typeOneKeyAtATime(request);
        if (error.isEmpty() && edit->text() != text) {
            error = QStringLiteral("%1 shows '%2' after typing '%3'").arg(object_name, edit->text(), text);
        }
        if (error.isEmpty()) {
            error = commitTypedField(edit, TypingCommit::Tab, nullptr, object_name);
        }
        if (error.isEmpty() && edit->text() != text) {
            error = QStringLiteral("%1 changed to '%2' after Tab, typed '%3'")
                        .arg(object_name, edit->text(), text);
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisSignedPartialsStayUncommitted()
{
    const QStringList partials = {QStringLiteral("-"), QStringLiteral("-."), QStringLiteral("-45.")};
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        auto *controller = controllerOf(*window);
        if (controller != nullptr) {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    if (error.isEmpty()) {
        error = nanovna::scenario::selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    }
    auto *auto_y = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY")) : nullptr;
    if (error.isEmpty() && auto_y != nullptr && auto_y->isChecked()) {
        error = nanovna::scenario::setCheckBox(auto_y, false, QStringLiteral("axisAutoRangeY"));
    }
    auto *edit = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin")) : nullptr;
    for (const QString &partial : partials) {
        if (!error.isEmpty()) {
            break;
        }
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = QStringLiteral("axisYMin");
        request.text = partial;
        request.expected_visible = prefixVisibles(partial);
        request.require_committed_unchanged = false;
        request.interrupt = [&]() { return sweepInterrupt(*window); };
        error = typeOneKeyAtATime(request);
        if (error.isEmpty() && edit->text() != partial) {
            error = QStringLiteral("axisYMin shows '%1' after partial '%2'").arg(edit->text(), partial);
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::calibrationTyping_data()
{
    QTest::addColumn<QString>("object_name");
    QTest::addColumn<QString>("typed");
    QTest::addColumn<QString>("partial");
    QTest::newRow("loadR") << QStringLiteral("calLoadR") << QStringLiteral("49.25") << QStringLiteral("5.");
    QTest::newRow("shortDelay") << QStringLiteral("calShortDelay") << QStringLiteral("12.5")
                                << QStringLiteral("1e");
    QTest::newRow("shortL0") << QStringLiteral("calShortL0") << QStringLiteral("1.25e-12")
                             << QStringLiteral("0.5");
}

void TestTypingScenarios::calibrationTyping()
{
    QFETCH(QString, object_name);
    QFETCH(QString, typed);
    QFETCH(QString, partial);

    QString error;
    auto window = makeScenarioWindow();
    CalibrationDialog *dialog = window ? window->calibrationDialog() : nullptr;
    if (dialog == nullptr || !dialog->isVisible()) {
        error = QStringLiteral("Calibration dialog did not open");
    }
    auto *edit = dialog != nullptr ? dialog->findChild<QLineEdit *>(object_name) : nullptr;
    auto *apply = dialog != nullptr ? dialog->findChild<QPushButton *>(QStringLiteral("calApply")) : nullptr;
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (error.isEmpty() && (edit == nullptr || apply == nullptr || controller == nullptr)) {
        error = QStringLiteral("missing calibration field %1").arg(object_name);
    }
    const QString committed_before = controller != nullptr ? committedCalField(controller, object_name)
                                                          : QString();
    if (error.isEmpty()) {
        TypingRequest partial_request;
        partial_request.field.widget = edit;
        partial_request.field.name = object_name;
        partial_request.field.committed_text = [controller, object_name]() {
            return committedCalField(controller, object_name);
        };
        partial_request.text = partial;
        partial_request.expected_visible = prefixVisibles(partial);
        partial_request.committed_before = committed_before;
        partial_request.interrupt = [&]() { return sweepInterrupt(*window); };
        error = typeOneKeyAtATime(partial_request);
        if (error.isEmpty() && edit->text() != partial) {
            error = QStringLiteral("%1 shows '%2' after partial '%3'").arg(object_name, edit->text(), partial);
        }
        if (error.isEmpty() && committedCalField(controller, object_name) != committed_before) {
            error = QStringLiteral("%1 committed value changed before Apply").arg(object_name);
        }
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = object_name;
        request.field.committed_text = [controller, object_name]() {
            return committedCalField(controller, object_name);
        };
        request.text = typed;
        request.expected_visible = prefixVisibles(typed);
        request.committed_before = committed_before;
        request.interrupt = [&]() { return sweepInterrupt(*window); };
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            error = commitTypedField(edit, TypingCommit::Apply, apply, object_name);
        }
        if (error.isEmpty() && edit->text() != typed) {
            error = QStringLiteral("%1 shows '%2' after Apply, expected '%3'")
                        .arg(object_name, edit->text(), typed);
        }
        const QString expected_committed = expectedCalCommitted(object_name, typed);
        if (error.isEmpty() && committedCalField(controller, object_name) != expected_committed) {
            error = QStringLiteral("%1 committed '%2' after Apply, expected '%3'")
                        .arg(object_name, committedCalField(controller, object_name), expected_committed);
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::replaySweepDoesNotClobberTypedStart()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = connectAndWait(*window);
    }
    auto *controller = window ? controllerOf(*window) : nullptr;
    auto *edit = window ? window->findChild<QLineEdit *>(QStringLiteral("sweepStart")) : nullptr;
    if (error.isEmpty() && (controller == nullptr || edit == nullptr)) {
        error = QStringLiteral("sweepStart or controller missing");
    }
    if (error.isEmpty()) {
        controller->setSweepMode(nanovna::SweepMode::Single);
        QSignalSpy finished(controller, &VnaController::sweepFinished);
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = QStringLiteral("sweepStart");
        request.field.committed_text = [&]() { return committedSweepHz(*window, QStringLiteral("start")); };
        request.field.premature_error = [&]() { return sweepValidationError(*window); };
        request.text = QStringLiteral("4.");
        request.expected_visible = prefixVisibles(QStringLiteral("4."));
        request.committed_before = committedSweepHz(*window, QStringLiteral("start"));
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            controller->startSweep();
            if (!QTest::qWaitFor([&]() { return finished.count() > 0 && !controller->isSweeping(); }, 5000)) {
                error = QStringLiteral("ReplayVNA sweep did not finish");
            }
        }
        if (error.isEmpty() && edit->text() != QStringLiteral("4.")) {
            error = QStringLiteral("sweepStart shows '%1' after a Replay sweep, expected '4.'").arg(edit->text());
        }
        if (error.isEmpty()
            && committedSweepHz(*window, QStringLiteral("start")) != request.committed_before) {
            error = QStringLiteral("Replay sweep committed the partial start frequency");
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

QTEST_MAIN(TestTypingScenarios)
#include "test_typing_scenarios.moc"
