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
#include "hardware/MockTransport.h"
#include "hardware/SweepSettings.h"
#include "hardware/VnaFactory.h"
#include "marker_style_scenario.hpp"
#include "mock_devices.hpp"
#include "scenario_settings.hpp"
#include "session/VnaController.hpp"
#include "trace_style_scenario.hpp"
#include "typing_scenario.hpp"
#include "ui/charts/AxisTicks.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/dialogs/AxisSettingsDialog.hpp"
#include "ui/dialogs/CalibrationDialog.hpp"
#include "ui/dialogs/MarkerStyleDialog.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "session/SessionSettings.hpp"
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
#include <QScrollArea>
#include <QSettings>
#include <QScrollBar>
#include <QSignalSpy>
#include <QSpinBox>
#include <QtTest>

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <thread>

using nanovna::AverageCombineMode;
using nanovna::AxisSettingsDialog;
using nanovna::CalibrationDialog;
using nanovna::MainWindow;
using nanovna::OverlayAxis;
using nanovna::OverlaySignal;
using nanovna::SweepControlWidget;
using nanovna::VnaController;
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
using nanovna::scenario::kAxisPaneTdr;
using nanovna::scenario::selectAxisChartPane;
using nanovna::scenario::selectAxisTab;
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
    void serialBandwidthStaleDeviceInfoRestoresOldValue();
    void serialBandwidthConfirmingReplyKeepsValue();
    void serialBandwidthLaterDeviceChangeIsShown();
    void serialBandwidthReplyKeepsTypedText();
    void serialBandwidthCommitThenTypeKeepsText();
    void serialBandwidthTwoQuickEditsKeepLast();
    void serialBandwidthUpAfterCommitKeepsNewValue();
    void serialBandwidthReplaySwitchClearsWait();
    void serialBandwidthRejectedValueReturnsToDevice();
    void serialBandwidthUnansweredSetReturnsToDevice();
    void serialBandwidthUnchangedCommitDoesNotWait();
    void serialBandwidthDisconnectClearsWait();
    void serialBandwidthCoalescedSweepEditsUseLastValue();
    void dialogNumericTyping_data();
    void dialogNumericTyping();
    void dialogSpinPartials_data();
    void dialogSpinPartials();
    void axisRangeTyping_data();
    void axisRangeTyping();
    void axisYMinSignedTypingLivePreview();
    void axisFrequencySiSuffixIsCaseStrict();
    void sweepFrequencyRejectsMilliAndBadPrefixes_data();
    void sweepFrequencyRejectsMilliAndBadPrefixes();
    void sweepFrequencyAcceptsStrictKilo();
    void markerFrequencyRejectsMilliAndBadPrefixes_data();
    void markerFrequencyRejectsMilliAndBadPrefixes();
    void markerFrequencyRejectionClearsOnRefresh();
    void sweepCenterSpanRejectsBadPrefixes_data();
    void sweepCenterSpanRejectsBadPrefixes();
    void axisFrequencyRejectsFiveKThenOkKeepsPreviousLimit();
    void axisSubHertzLimitsApplyExactly();
    void axisDistanceMetresAndMilliStayDistinct();
    void axisYRejectsUppercaseKAndKeepsMicro();
    void axisInvalidOneAxisDoesNotBlockTheOther();
    void axisFrequencyRejectsTrailingExponentOnCommit();
    void axisFrequencyMillimetresAreNotMilliHz();
    void axisRejectedEditKeepsZoomAndAppliedLimit();
    void axisYZoomKeepsRejectedXError();
    void axisReloadedRejectedFieldClearsError();
    void axisFocusedRejectedFieldKeepsErrorWhenOtherAxisMoves();
    void markerFrequencyErrorClearsWhenMarkerRemoved();
    void axisRightYRejectsUppercaseK();
    void axisYErrorClearsOnValidEditAndAutoRange();
    void axisRightYErrorClearsOnValidEditAndAutoRange();
    void axisYRejectedEditKeepsZoom();
    void axisRightYRejectedEditKeepsZoom();
    void axisRejectedOkShowsReasonAndSwitchesTab();
    void axisRejectedOkKeepsYRightYAndCancelRestores();
    void axisYRejectsTrailingExponentOnCommit();
    void axisSiblingEditClearsStalePrefixError();
    void axisMouseApplyKeepsRejectedReason();
    void axisDistanceRejectsTrailingExponentOnCommit();
    void axisRejectedOkRightYAndEnterRestore();
    void axisGeneralRejectMessageClearsOnValidEdit();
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

struct AxisDialogUi {
    std::unique_ptr<MainWindow> window;
    AxisSettingsDialog *dialog = nullptr;
    nanovna::ChartWidget *chart = nullptr;
};

QString openAxisDialogUi(AxisDialogUi *ui, int pane = kAxisPaneLogMag, bool right_y = false)
{
    if (ui == nullptr) {
        return QStringLiteral("axis dialog ui missing");
    }
    ui->window = makeScenarioWindow();
    auto *controller = ui->window ? controllerOf(*ui->window) : nullptr;
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
    QApplication::processEvents();
    if (right_y) {
        const QString overlay = setLogMagOverlay(*ui->window, OverlaySignal::S11Swr, OverlayAxis::RightY);
        if (!overlay.isEmpty()) {
            return overlay;
        }
    }
    QString error = openAxisSettingsFromView(*ui->window);
    if (!error.isEmpty()) {
        return error;
    }
    ui->dialog = ui->window->findChild<AxisSettingsDialog *>();
    if (pane != kAxisPaneLogMag) {
        error = selectAxisChartPane(ui->dialog, pane);
        if (!error.isEmpty()) {
            return error;
        }
    }
    ui->chart = ui->window->chartPane(pane);
    if (ui->dialog == nullptr || ui->chart == nullptr) {
        return QStringLiteral("Axis Settings dialog or chart missing");
    }
    return {};
}

QString typeAxisText(QLineEdit *edit, const QString &text, const QString &name)
{
    TypingRequest request;
    request.field.widget = edit;
    request.field.name = name;
    request.text = text;
    request.expected_visible = prefixVisibles(text);
    request.require_committed_unchanged = false;
    return typeOneKeyAtATime(request);
}

QString commitAxisText(QLineEdit *edit, const QString &text, const QString &name)
{
    const QString typed = typeAxisText(edit, text, name);
    if (!typed.isEmpty()) {
        return typed;
    }
    return commitTypedField(edit, TypingCommit::Tab, nullptr, name);
}

QString mouseClickNamed(QWidget *root, const QString &object_name)
{
    auto *widget = root != nullptr ? root->findChild<QWidget *>(object_name) : nullptr;
    if (widget == nullptr) {
        return QStringLiteral("missing widget %1").arg(object_name);
    }
    QTest::mouseClick(widget, Qt::LeftButton);
    QApplication::processEvents();
    return {};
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

QString connectMockV1(MainWindow &window, const std::shared_ptr<mock::V1Device> &device)
{
    auto *controller = controllerOf(window);
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    if (!device) {
        return QStringLiteral("mock V1 device missing");
    }
    controller->setTransportFactory([device](const QString &port_name) {
        auto transport = std::make_unique<nanovna::MockTransport>(port_name);
        device->attach(*transport);
        return transport;
    });
    controller->connectToPort(QStringLiteral("mock-v1"), nanovna::VnaDriverOverride::NanoVNA_V1);
    if (!QTest::qWaitFor([&]() { return controller->isConnected(); }, 5000)) {
        return QStringLiteral("mock V1 did not connect");
    }
    auto *bandwidth = window.findChild<QSpinBox *>(QStringLiteral("serialBandwidth"));
    if (bandwidth == nullptr) {
        return QStringLiteral("serialBandwidth missing");
    }
    if (!QTest::qWaitFor(
            [&]() {
                return controller->deviceInfo().bandwidth_hz == 4000 && bandwidth->value() == 4000;
            },
            5000)) {
        return QStringLiteral("mock V1 did not settle at 4000 Hz");
    }
    return {};
}

QString typeBandwidth(QSpinBox *bandwidth, const QString &text)
{
    TypingRequest request;
    request.field.widget = bandwidth;
    request.field.name = QStringLiteral("serialBandwidth");
    request.field.committed_updates_per_key = bandwidth->keyboardTracking();
    request.field.committed_text = [bandwidth]() { return QString::number(bandwidth->value()); };
    request.text = text;
    request.expected_visible = prefixVisibles(text, bandwidth->suffix());
    request.committed_before = QString::number(bandwidth->value());
    request.require_committed_unchanged = !bandwidth->keyboardTracking();
    return typeOneKeyAtATime(request);
}

struct ReleaseBandwidthHoldOnExit {
    std::shared_ptr<mock::V1Device> device;
    ~ReleaseBandwidthHoldOnExit()
    {
        if (device) {
            device->setHoldBandwidth(false);
        }
    }
};

struct ReleaseDataHoldOnExit {
    std::shared_ptr<mock::V1Device> device;
    ~ReleaseDataHoldOnExit()
    {
        if (device) {
            device->setHoldDataRead(false);
        }
    }
};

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
    if (!QTest::qWaitFor([&]() { return controller->deviceInfo().datapoints == next; }, 5000)) {
        return QStringLiteral("ConnectRefresh did not reach %1 points").arg(next);
    }
    return {};
}

QString markerFieldName(int marker_id)
{
    return QStringLiteral("markerFreq_M%1").arg(marker_id);
}

QString requireMarkerFieldShowsCommitted(QLineEdit *edit, VnaController *controller, int marker_id,
                                         const QString &name)
{
    if (edit == nullptr || controller == nullptr) {
        return QStringLiteral("%1 or controller missing after commit").arg(name);
    }
    const auto marker = controller->markers().marker(marker_id);
    if (!marker.has_value()) {
        return QStringLiteral("%1 marker missing after commit").arg(name);
    }
    const QString expected = nanovna::formatFrequencyInputs(static_cast<double>(marker->freq_hz));
    if (edit->text() != expected) {
        return QStringLiteral("%1 shows '%2' after commit, expected '%3'").arg(name, edit->text(), expected);
    }
    return {};
}

QString markerModelRefreshInterrupt(MainWindow &window, QLineEdit *edit, int marker_id,
                                    std::int64_t freq_before)
{
    auto *controller = controllerOf(window);
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    const int other_id = marker_id == 1 ? 2 : 1;
    const auto other = controller->markers().marker(other_id);
    if (!other.has_value()) {
        return QStringLiteral("marker M%1 missing").arg(other_id);
    }
    controller->markers().setVisible(other_id, !other->visible);
    emit controller->markersChanged();
    QApplication::processEvents();
    const QString sweep_error = sweepInterrupt(window);
    if (!sweep_error.isEmpty()) {
        return sweep_error;
    }
    const QString name = markerFieldName(marker_id);
    if (edit == nullptr || !edit->hasFocus()) {
        return QStringLiteral("%1 lost focus during marker model refresh").arg(name);
    }
    const auto marker = controller->markers().marker(marker_id);
    if (!marker.has_value() || marker->freq_hz != freq_before) {
        return QStringLiteral("%1 frequency changed during marker model refresh").arg(name);
    }
    return {};
}

QString refreshUnmodifiedMarkerField(MainWindow &window, int marker_id, std::int64_t freq_hz, bool keep_focus)
{
    auto *controller = controllerOf(window);
    const QString name = markerFieldName(marker_id);
    auto *edit = window.findChild<QLineEdit *>(name);
    if (controller == nullptr || edit == nullptr) {
        return QStringLiteral("%1 or controller missing").arg(name);
    }
    if (keep_focus) {
        edit->setFocus(Qt::OtherFocusReason);
        QApplication::processEvents();
        if (!edit->hasFocus()) {
            return QStringLiteral("%1 did not take focus before unmodified refresh").arg(name);
        }
        if (edit->isModified()) {
            return QStringLiteral("%1 was modified before unmodified refresh").arg(name);
        }
    } else if (edit->hasFocus()) {
        edit->clearFocus();
        QApplication::processEvents();
    }
    controller->markers().setFrequency(marker_id, freq_hz);
    emit controller->markersChanged();
    QApplication::processEvents();
    const QString expected = nanovna::formatFrequencyInputs(static_cast<double>(freq_hz));
    if (edit->text() != expected) {
        return QStringLiteral("%1 shows '%2' after unmodified refresh, expected '%3'")
            .arg(name, edit->text(), expected);
    }
    if (keep_focus && !edit->hasFocus()) {
        return QStringLiteral("%1 lost focus during unmodified refresh").arg(name);
    }
    return {};
}

QString abandonedMarkerEditShowsCurrentFrequency(MainWindow &window, TypingCommit commit)
{
    auto *controller = controllerOf(window);
    auto *edit = window.findChild<QLineEdit *>(QStringLiteral("markerFreq_M1"));
    if (controller == nullptr || edit == nullptr) {
        return QStringLiteral("markerFreq_M1 or controller missing");
    }
    controller->markers().setFrequency(1, 10000000);
    emit controller->markersChanged();
    QApplication::processEvents();
    TypingRequest request;
    request.field.widget = edit;
    request.field.name = QStringLiteral("markerFreq_M1");
    request.field.committed_text = [controller]() {
        const auto marker = controller->markers().marker(1);
        return marker.has_value() ? QString::number(marker->freq_hz) : QStringLiteral("<missing>");
    };
    request.text = QStringLiteral("abc");
    request.expected_visible = prefixVisibles(QStringLiteral("abc"));
    request.committed_before = QStringLiteral("10000000");
    QString error = typeOneKeyAtATime(request);
    if (!error.isEmpty()) {
        return error;
    }
    controller->markers().setFrequency(1, 15000000);
    emit controller->markersChanged();
    QApplication::processEvents();
    if (visibleTypedText(edit) != QStringLiteral("abc")) {
        return QStringLiteral("markerFreq_M1 shows '%1' after refresh while typing 'abc', expected 'abc'")
            .arg(visibleTypedText(edit));
    }
    const auto moved = controller->markers().marker(1);
    if (!moved.has_value() || moved->freq_hz != 15000000) {
        return QStringLiteral("markerFreq_M1 refresh did not move the marker to 15 MHz");
    }
    error = commitTypedField(edit, commit, nullptr, QStringLiteral("markerFreq_M1"));
    if (!error.isEmpty()) {
        return error;
    }
    if (edit->text() != QStringLiteral("15MHz")) {
        return QStringLiteral("markerFreq_M1 shows '%1' after abandoned 'abc' commit, expected '15MHz'")
            .arg(edit->text());
    }
    const auto after = controller->markers().marker(1);
    if (!after.has_value() || after->freq_hz != 15000000) {
        return QStringLiteral("markerFreq_M1 frequency is %1 after abandoned edit, expected 15000000")
            .arg(after.has_value() ? after->freq_hz : -1);
    }
    return {};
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
    QTest::newRow("5 M is mega") << QStringLiteral("5 M") << qint64{5000000};
    QTest::newRow("5m is milli") << QStringLiteral("5m") << qint64{-1};
    QTest::newRow("5k is kilo") << QStringLiteral("5k") << qint64{5000};
    QTest::newRow("5K rejected") << QStringLiteral("5K") << qint64{-1};
    QTest::newRow("5g rejected") << QStringLiteral("5g") << qint64{-1};
    QTest::newRow("0.7 rejected") << QStringLiteral("0.7") << qint64{-1};
    QTest::newRow("5T rejected") << QStringLiteral("5T") << qint64{-1};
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
    QTest::addColumn<QString>("visible_after");
    QTest::addColumn<int>("commit");

    QTest::newRow("sweepStart-4MHz-Return") << QStringLiteral("sweepStart") << QStringLiteral("start")
                                            << QStringLiteral("4 MHz") << QStringLiteral("4000000")
                                            << QStringLiteral("4MHz")
                                            << static_cast<int>(TypingCommit::Return);
    QTest::newRow("sweepStart-4MHz-Tab") << QStringLiteral("sweepStart") << QStringLiteral("start")
                                         << QStringLiteral("4 MHz") << QStringLiteral("4000000")
                                         << QStringLiteral("4MHz")
                                         << static_cast<int>(TypingCommit::Tab);
    QTest::newRow("sweepStop-20MHz-Return") << QStringLiteral("sweepStop") << QStringLiteral("stop")
                                            << QStringLiteral("20 MHz") << QStringLiteral("20000000")
                                            << QStringLiteral("20MHz")
                                            << static_cast<int>(TypingCommit::Return);
    QTest::newRow("sweepStop-20MHz-Tab") << QStringLiteral("sweepStop") << QStringLiteral("stop")
                                         << QStringLiteral("20 MHz") << QStringLiteral("20000000")
                                         << QStringLiteral("20MHz")
                                         << static_cast<int>(TypingCommit::Tab);
    QTest::newRow("sweepCenter-16MHz-Return") << QStringLiteral("sweepCenter") << QStringLiteral("center")
                                              << QStringLiteral("16 MHz") << QStringLiteral("16000000")
                                              << QStringLiteral("16MHz")
                                              << static_cast<int>(TypingCommit::Return);
    QTest::newRow("sweepCenter-16MHz-Tab") << QStringLiteral("sweepCenter") << QStringLiteral("center")
                                           << QStringLiteral("16 MHz") << QStringLiteral("16000000")
                                           << QStringLiteral("16MHz")
                                           << static_cast<int>(TypingCommit::Tab);
    QTest::newRow("sweepSpan-10MHz-Return") << QStringLiteral("sweepSpan") << QStringLiteral("span")
                                            << QStringLiteral("10 MHz") << QStringLiteral("10000000")
                                            << QStringLiteral("10MHz")
                                            << static_cast<int>(TypingCommit::Return);
    QTest::newRow("sweepSpan-10MHz-Tab") << QStringLiteral("sweepSpan") << QStringLiteral("span")
                                         << QStringLiteral("10 MHz") << QStringLiteral("10000000")
                                         << QStringLiteral("10MHz")
                                         << static_cast<int>(TypingCommit::Tab);
    QTest::newRow("sweepStop-1GHz") << QStringLiteral("sweepStop") << QStringLiteral("stop")
                                    << QStringLiteral("1GHz") << QStringLiteral("1000000000")
                                    << QStringLiteral("1GHz")
                                    << static_cast<int>(TypingCommit::Return);
    QTest::newRow("sweepStop-900M") << QStringLiteral("sweepStop") << QStringLiteral("stop")
                                    << QStringLiteral("900 M") << QStringLiteral("900000000")
                                    << QStringLiteral("900MHz")
                                    << static_cast<int>(TypingCommit::Tab);
    QTest::newRow("sweepStart-5M") << QStringLiteral("sweepStart") << QStringLiteral("start")
                                   << QStringLiteral("5 M") << QStringLiteral("5000000")
                                   << QStringLiteral("5MHz")
                                   << static_cast<int>(TypingCommit::Return);
    QTest::newRow("sweepStart-7.5MHz") << QStringLiteral("sweepStart") << QStringLiteral("start")
                                       << QStringLiteral("7.5 MHz") << QStringLiteral("7500000")
                                       << QStringLiteral("7.5MHz")
                                       << static_cast<int>(TypingCommit::Tab);
    QTest::newRow("sweepStart-0.5MHz") << QStringLiteral("sweepStart") << QStringLiteral("start")
                                       << QStringLiteral("0.5 MHz") << QStringLiteral("500000")
                                       << QStringLiteral("500kHz")
                                       << static_cast<int>(TypingCommit::Return);
}

void TestTypingScenarios::panelFrequencyTyping()
{
    QFETCH(QString, object_name);
    QFETCH(QString, which);
    QFETCH(QString, text);
    QFETCH(QString, committed_hz);
    QFETCH(QString, visible_after);
    QFETCH(int, commit);

    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = connectAndWait(*window);
    }
    if (error.isEmpty()) {
        error = typeFrequencyField(*window, object_name, text, which, static_cast<TypingCommit>(commit),
                                   committed_hz, visible_after);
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
    QTest::addColumn<QString>("visible_after");
    QTest::addColumn<int>("commit");
    QTest::newRow("M1-20MHz-Tab") << QStringLiteral("markerFreq_M1") << 1 << QStringLiteral("20 MHz")
                                  << qint64{20000000} << QStringLiteral("20MHz")
                                  << static_cast<int>(TypingCommit::Tab);
    QTest::newRow("M1-20MHz-Return") << QStringLiteral("markerFreq_M1") << 1 << QStringLiteral("20 MHz")
                                     << qint64{20000000} << QStringLiteral("20MHz")
                                     << static_cast<int>(TypingCommit::Return);
    QTest::newRow("M2-7.5MHz") << QStringLiteral("markerFreq_M2") << 2 << QStringLiteral("7.5 MHz")
                               << qint64{7500000} << QStringLiteral("7.5MHz")
                               << static_cast<int>(TypingCommit::Tab);
    QTest::newRow("M1-5M") << QStringLiteral("markerFreq_M1") << 1 << QStringLiteral("5 M") << qint64{5000000}
                           << QStringLiteral("5MHz") << static_cast<int>(TypingCommit::Tab);
    QTest::newRow("M1-5k") << QStringLiteral("markerFreq_M1") << 1 << QStringLiteral("5k") << qint64{5000}
                           << QStringLiteral("5kHz") << static_cast<int>(TypingCommit::Tab);
    QTest::newRow("M1-900M") << QStringLiteral("markerFreq_M1") << 1 << QStringLiteral("900 M")
                             << qint64{900000000} << QStringLiteral("900MHz")
                             << static_cast<int>(TypingCommit::Tab);
}

void TestTypingScenarios::markerFrequencyTyping()
{
    QFETCH(QString, object_name);
    QFETCH(int, marker_id);
    QFETCH(QString, text);
    QFETCH(qint64, hz);
    QFETCH(QString, visible_after);
    QFETCH(int, commit);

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
            error = commitTypedField(edit, static_cast<TypingCommit>(commit), nullptr, object_name);
        }
        const auto marker = controller->markers().marker(marker_id);
        if (error.isEmpty() && (!marker.has_value() || marker->freq_hz != hz)) {
            error = QStringLiteral("%1 committed %2, expected %3")
                        .arg(object_name)
                        .arg(marker.has_value() ? marker->freq_hz : -1)
                        .arg(hz);
        }
        if (error.isEmpty() && edit->text() != visible_after) {
            error = QStringLiteral("%1 shows '%2' after commit, expected '%3'")
                        .arg(object_name, edit->text(), visible_after);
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
    if (controller == nullptr) {
        setup_error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
        for (int marker_id : {1, 2}) {
            const QString name = markerFieldName(marker_id);
            auto *edit = window->findChild<QLineEdit *>(name);
            if (edit == nullptr) {
                setup_error = QStringLiteral("%1 missing").arg(name);
                break;
            }
            const auto before = controller->markers().marker(marker_id);
            TypingRequest request;
            request.field.widget = edit;
            request.field.name = name;
            request.field.committed_text = [controller, marker_id]() {
                const auto marker = controller->markers().marker(marker_id);
                return marker.has_value() ? QString::number(marker->freq_hz) : QStringLiteral("<missing>");
            };
            request.text = QStringLiteral("12.");
            request.expected_visible = prefixVisibles(QStringLiteral("12."));
            request.committed_before = before.has_value() ? QString::number(before->freq_hz) : QString();
            const std::int64_t freq_before = before.has_value() ? before->freq_hz : -1;
            request.require_focus = false;
            request.interrupt = [&, marker_id, freq_before, edit]() {
                return markerModelRefreshInterrupt(*window, edit, marker_id, freq_before);
            };
            error = typeOneKeyAtATime(request);
            if (error.isEmpty() && !edit->hasFocus()) {
                error = QStringLiteral("%1 lost focus during marker model refresh").arg(name);
            }
            const auto after = controller->markers().marker(marker_id);
            if (error.isEmpty() && (!after.has_value() || after->freq_hz != freq_before)) {
                error = QStringLiteral("%1 frequency changed during marker model refresh").arg(name);
            }
            if (error.isEmpty() && visibleTypedText(edit) != QStringLiteral("12.")) {
                error = QStringLiteral("%1 shows '%2' after typing '12.', expected '12.'")
                            .arg(name, visibleTypedText(edit));
            }
            if (error.isEmpty()) {
                error = commitTypedField(edit, TypingCommit::Tab, nullptr, name);
            }
            if (error.isEmpty()) {
                const auto committed = controller->markers().marker(marker_id);
                if (!committed.has_value() || committed->freq_hz != 12) {
                    error = QStringLiteral("%1 committed %2 after Tab, expected 12")
                                .arg(name)
                                .arg(committed.has_value() ? committed->freq_hz : -1);
                }
            }
            if (error.isEmpty()) {
                error = requireMarkerFieldShowsCommitted(edit, controller, marker_id, name);
            }
            if (!error.isEmpty()) {
                break;
            }
        }
        if (setup_error.isEmpty() && error.isEmpty()) {
            error = refreshUnmodifiedMarkerField(*window, 1, 15000000, false);
        }
        if (setup_error.isEmpty() && error.isEmpty()) {
            error = refreshUnmodifiedMarkerField(*window, 2, 25000000, false);
        }
        if (setup_error.isEmpty() && error.isEmpty()) {
            error = refreshUnmodifiedMarkerField(*window, 1, 18000000, true);
        }
        if (setup_error.isEmpty() && error.isEmpty()) {
            error = refreshUnmodifiedMarkerField(*window, 2, 28000000, true);
        }
        if (setup_error.isEmpty() && error.isEmpty()) {
            error = abandonedMarkerEditShowsCurrentFrequency(*window, TypingCommit::Tab);
        }
        if (setup_error.isEmpty() && error.isEmpty()) {
            error = abandonedMarkerEditShowsCurrentFrequency(*window, TypingCommit::Return);
        }
    }
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    QVERIFY2(error != QStringLiteral("markerFreq_M1 lost focus during marker model refresh"),
             qPrintable(error));
    QVERIFY2(error != QStringLiteral("markerFreq_M1 frequency changed during marker model refresh"),
             qPrintable(error));
    QVERIFY2(error != QStringLiteral("markerFreq_M2 lost focus during marker model refresh"),
             qPrintable(error));
    QVERIFY2(error != QStringLiteral("markerFreq_M2 frequency changed during marker model refresh"),
             qPrintable(error));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::markerFrequencyAltArrowKeepsTypedText()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        setup_error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
        for (int marker_id : {1, 2}) {
            const QString name = markerFieldName(marker_id);
            auto *edit = window->findChild<QLineEdit *>(name);
            if (edit == nullptr) {
                setup_error = QStringLiteral("%1 missing").arg(name);
                break;
            }
            const auto before = controller->markers().marker(marker_id);
            TypingRequest request;
            request.field.widget = edit;
            request.field.name = name;
            request.field.committed_text = [controller, marker_id]() {
                const auto marker = controller->markers().marker(marker_id);
                return marker.has_value() ? QString::number(marker->freq_hz) : QStringLiteral("<missing>");
            };
            request.text = QStringLiteral("12.");
            request.expected_visible = prefixVisibles(QStringLiteral("12."));
            request.committed_before = before.has_value() ? QString::number(before->freq_hz) : QString();
            request.require_committed_unchanged = true;
            setup_error = typeOneKeyAtATime(request);
            if (!setup_error.isEmpty()) {
                break;
            }
            QTest::keyClick(edit, Qt::Key_Right, Qt::AltModifier);
            QApplication::processEvents();
            if (!edit->hasFocus()) {
                setup_error = QStringLiteral("%1 lost focus after Alt+Right").arg(name);
                break;
            }
            if (visibleTypedText(edit) != QStringLiteral("12.")) {
                error = QStringLiteral("%1 shows '%2' after Alt+Right while typing '12.', expected '12.'")
                            .arg(name, visibleTypedText(edit));
                break;
            }
            if (before.has_value() && controller->markers().marker(marker_id)->freq_hz != before->freq_hz) {
                error = QStringLiteral("Alt+Right committed a marker nudge while %1 was focused").arg(name);
                break;
            }
            const auto m1_before = controller->markers().marker(1);
            const auto m2_before = controller->markers().marker(2);
            const Qt::Key keys[] = {Qt::Key_Left, Qt::Key_Right, Qt::Key_Up, Qt::Key_Down};
            const Qt::KeyboardModifiers mods[] = {Qt::AltModifier, Qt::AltModifier | Qt::ShiftModifier};
            for (Qt::Key key : keys) {
                for (Qt::KeyboardModifiers mod : mods) {
                    QTest::keyClick(edit, key, mod);
                    QApplication::processEvents();
                    if (!edit->hasFocus()) {
                        setup_error = QStringLiteral("%1 lost focus after Alt+Arrow").arg(name);
                        break;
                    }
                    if (visibleTypedText(edit) != QStringLiteral("12.")) {
                        error = QStringLiteral("%1 shows '%2' after Alt+Arrow while typing '12.', expected '12.'")
                                    .arg(name, visibleTypedText(edit));
                        break;
                    }
                    const auto m1_after = controller->markers().marker(1);
                    const auto m2_after = controller->markers().marker(2);
                    if (!m1_before.has_value() || !m2_before.has_value() || !m1_after.has_value()
                        || !m2_after.has_value() || m1_after->freq_hz != m1_before->freq_hz
                        || m2_after->freq_hz != m2_before->freq_hz) {
                        error = QStringLiteral(
                                    "Alt+Arrow committed a marker nudge while %1 was focused")
                                    .arg(name);
                        break;
                    }
                }
                if (!setup_error.isEmpty() || !error.isEmpty()) {
                    break;
                }
            }
            if (!setup_error.isEmpty() || !error.isEmpty()) {
                break;
            }
            setup_error = commitTypedField(edit, TypingCommit::Tab, nullptr, name);
            if (!setup_error.isEmpty()) {
                break;
            }
            error = requireMarkerFieldShowsCommitted(edit, controller, marker_id, name);
            if (!error.isEmpty()) {
                break;
            }
        }
        if (setup_error.isEmpty() && error.isEmpty()) {
            auto *edit = window->findChild<QLineEdit *>(QStringLiteral("markerFreq_M1"));
            auto *scroll = window->findChild<QScrollArea *>();
            if (edit == nullptr) {
                setup_error = QStringLiteral("markerFreq_M1 missing");
            } else if (scroll == nullptr || scroll->verticalScrollBar() == nullptr) {
                setup_error = QStringLiteral("left panel scroll area missing");
            } else {
                window->resize(640, 360);
                QApplication::processEvents();
                QScrollBar *bar = scroll->verticalScrollBar();
                if (bar->maximum() <= 0) {
                    setup_error = QStringLiteral("left panel did not become scrollable");
                } else {
                    TypingRequest request;
                    request.field.widget = edit;
                    request.field.name = QStringLiteral("markerFreq_M1");
                    request.field.committed_text = [controller]() {
                        const auto marker = controller->markers().marker(1);
                        return marker.has_value() ? QString::number(marker->freq_hz)
                                                  : QStringLiteral("<missing>");
                    };
                    request.text = QStringLiteral("12.");
                    request.expected_visible = prefixVisibles(QStringLiteral("12."));
                    const auto before = controller->markers().marker(1);
                    request.committed_before =
                        before.has_value() ? QString::number(before->freq_hz) : QString();
                    request.require_committed_unchanged = true;
                    setup_error = typeOneKeyAtATime(request);
                    if (setup_error.isEmpty()) {
                        bar->setValue(bar->maximum() / 2);
                        QApplication::processEvents();
                        const int scroll_before = bar->value();
                        QTest::keyClick(edit, Qt::Key_Down, Qt::AltModifier);
                        QApplication::processEvents();
                        if (bar->value() != scroll_before) {
                            error = QStringLiteral(
                                        "Alt+Down scrolled the left panel from %1 to %2 while "
                                        "markerFreq_M1 was modified")
                                        .arg(scroll_before)
                                        .arg(bar->value());
                        } else if (visibleTypedText(edit) != QStringLiteral("12.")) {
                            error = QStringLiteral(
                                        "markerFreq_M1 shows '%1' after Alt+Down while typing "
                                        "'12.', expected '12.'")
                                        .arg(visibleTypedText(edit));
                        } else {
                            bar->setValue(bar->maximum() / 2);
                            QApplication::processEvents();
                            const int scroll_before_up = bar->value();
                            QTest::keyClick(edit, Qt::Key_Up, Qt::AltModifier);
                            QApplication::processEvents();
                            if (bar->value() != scroll_before_up) {
                                error = QStringLiteral(
                                            "Alt+Up scrolled the left panel from %1 to %2 while "
                                            "markerFreq_M1 was modified")
                                            .arg(scroll_before_up)
                                            .arg(bar->value());
                            } else if (visibleTypedText(edit) != QStringLiteral("12.")) {
                                error = QStringLiteral(
                                            "markerFreq_M1 shows '%1' after Alt+Up while typing "
                                            "'12.', expected '12.'")
                                            .arg(visibleTypedText(edit));
                            } else {
                                setup_error = commitTypedField(edit, TypingCommit::Tab, nullptr,
                                                               QStringLiteral("markerFreq_M1"));
                            }
                        }
                    }
                }
            }
        }
        if (setup_error.isEmpty() && error.isEmpty()) {
            auto *edit = window->findChild<QLineEdit *>(QStringLiteral("markerFreq_M1"));
            if (edit == nullptr) {
                setup_error = QStringLiteral("markerFreq_M1 missing");
            } else {
                edit->setFocus(Qt::OtherFocusReason);
                QApplication::processEvents();
                if (!edit->hasFocus()) {
                    setup_error = QStringLiteral("markerFreq_M1 did not take focus before unmodified Alt+Right");
                } else if (edit->isModified()) {
                    setup_error = QStringLiteral("markerFreq_M1 was modified before unmodified Alt+Right");
                } else {
                    const auto before = controller->markers().marker(1);
                    QTest::keyClick(edit, Qt::Key_Right, Qt::AltModifier);
                    QApplication::processEvents();
                    const auto after = controller->markers().marker(1);
                    if (!before.has_value() || !after.has_value() || after->freq_hz == before->freq_hz) {
                        error = QStringLiteral("Alt+Right did not nudge markerFreq_M1 when the field was unmodified");
                    } else {
                        error = requireMarkerFieldShowsCommitted(edit, controller, 1,
                                                                QStringLiteral("markerFreq_M1"));
                    }
                }
            }
        }
    }
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    QVERIFY2(error != QStringLiteral("markerFreq_M1 lost focus after Alt+Right"), qPrintable(error));
    QVERIFY2(error != QStringLiteral("markerFreq_M2 lost focus after Alt+Right"), qPrintable(error));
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
        if (error.isEmpty()) {
            spin->setValue(2);
            QApplication::processEvents();
            if (spin->value() != 2) {
                error = QStringLiteral("sweepTruncates did not start at 2");
            }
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
        auto *controller = controllerOf(*window);
        if (controller == nullptr) {
            error = QStringLiteral("VnaController missing");
        } else {
            points->setValue(201);
            QMetaObject::invokeMethod(points, "editingFinished");
            if (!QTest::qWaitFor(
                    [&]() {
                        return controller->deviceInfo().datapoints == 201 && points->value() == 201;
                    },
                    5000)) {
                error = QStringLiteral("serialPoints did not start from 201");
            }
        }
    }
    if (error.isEmpty() && points->value() != 201) {
        error = QStringLiteral("serialPoints shows %1 before typing 101, expected 201").arg(points->value());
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
            if (!points->hasFocus()) {
                error = QStringLiteral("serialPoints did not take focus before Up");
            }
        }
        if (error.isEmpty()) {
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
        auto *controller = controllerOf(*window);
        if (error.isEmpty() && controller == nullptr) {
            error = QStringLiteral("VnaController missing");
        }
        if (error.isEmpty()
            && !QTest::qWaitFor(
                [&]() {
                    return bandwidth->value() == 2000 && controller->deviceInfo().bandwidth_hz == 2000;
                },
                5000)) {
            error = QStringLiteral("serialBandwidth settled at spin %1 device %2, expected 2000")
                        .arg(bandwidth->value())
                        .arg(controller->deviceInfo().bandwidth_hz);
        }
        if (error.isEmpty() && bandwidth->value() != 2000) {
            error = QStringLiteral("serialBandwidth value %1 after typing 2000").arg(bandwidth->value());
        }
        if (error.isEmpty() && controller->deviceInfo().bandwidth_hz != 2000) {
            error = QStringLiteral("device bandwidth %1 after typing 2000")
                        .arg(controller->deviceInfo().bandwidth_hz);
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

void TestTypingScenarios::serialBandwidthStaleDeviceInfoRestoresOldValue()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    if (setup_error.isEmpty()) {
        setup_error = connectAndWait(*window);
    }
    auto *controller = window ? controllerOf(*window) : nullptr;
    auto *bandwidth = window ? window->findChild<QSpinBox *>(QStringLiteral("serialBandwidth")) : nullptr;
    if (setup_error.isEmpty() && (controller == nullptr || bandwidth == nullptr)) {
        setup_error = QStringLiteral("serialBandwidth or controller missing");
    }
    if (setup_error.isEmpty()
        && !QTest::qWaitFor(
            [&]() {
                return controller->deviceInfo().datapoints == 101
                    && controller->deviceInfo().bandwidth_hz == 1000 && bandwidth->value() == 1000;
            },
            5000)) {
        setup_error = QStringLiteral("ReplayVNA did not settle at 101 points and 1000 Hz");
    }
    int spin_at_stale = -1;
    bool saw_stale = false;
    if (setup_error.isEmpty()) {
        TypingRequest request;
        request.field.widget = bandwidth;
        request.field.name = QStringLiteral("serialBandwidth");
        request.field.committed_updates_per_key = bandwidth->keyboardTracking();
        request.field.committed_text = [bandwidth]() { return QString::number(bandwidth->value()); };
        request.text = QStringLiteral("2000");
        request.expected_visible = prefixVisibles(QStringLiteral("2000"), bandwidth->suffix());
        request.committed_before = QString::number(bandwidth->value());
        request.require_committed_unchanged = !bandwidth->keyboardTracking();
        setup_error = typeOneKeyAtATime(request);
    }
    if (setup_error.isEmpty()) {
        QObject::connect(controller, &VnaController::deviceInfoChanged, window.get(), [&]() {
            if (!saw_stale && controller->deviceInfo().datapoints == 201
                && controller->deviceInfo().bandwidth_hz == 1000) {
                saw_stale = true;
                spin_at_stale = bandwidth->value();
            }
        });
        controller->setDevicePoints(201);
        setup_error = commitTypedField(bandwidth, TypingCommit::Tab, nullptr, QStringLiteral("serialBandwidth"));
        if (setup_error.isEmpty()
            && !QTest::qWaitFor([&]() { return saw_stale; }, 5000)) {
            setup_error = QStringLiteral("stale DeviceInfo with 201 points and 1000 Hz never arrived");
        }
        if (setup_error.isEmpty() && spin_at_stale != 1000 && spin_at_stale != 2000) {
            setup_error = QStringLiteral(
                              "serialBandwidth shows %1 when the stale 1000 Hz DeviceInfo arrives, "
                              "expected 1000")
                              .arg(spin_at_stale);
        }
        if (setup_error.isEmpty() && spin_at_stale != 2000) {
            error = QStringLiteral("serialBandwidth shows %1 when the stale 1000 Hz DeviceInfo arrives, expected 2000")
                        .arg(spin_at_stale);
        }
    }
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::serialBandwidthConfirmingReplyKeepsValue()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    if (setup_error.isEmpty()) {
        setup_error = connectAndWait(*window);
    }
    auto *controller = window ? controllerOf(*window) : nullptr;
    auto *bandwidth = window ? window->findChild<QSpinBox *>(QStringLiteral("serialBandwidth")) : nullptr;
    if (setup_error.isEmpty() && (controller == nullptr || bandwidth == nullptr)) {
        setup_error = QStringLiteral("serialBandwidth or controller missing");
    }
    if (setup_error.isEmpty()
        && !QTest::qWaitFor(
            [&]() {
                return controller->deviceInfo().bandwidth_hz == 1000 && bandwidth->value() == 1000;
            },
            5000)) {
        setup_error = QStringLiteral("ReplayVNA did not settle at 1000 Hz");
    }
    if (setup_error.isEmpty()) {
        TypingRequest request;
        request.field.widget = bandwidth;
        request.field.name = QStringLiteral("serialBandwidth");
        request.field.committed_updates_per_key = bandwidth->keyboardTracking();
        request.field.committed_text = [bandwidth]() { return QString::number(bandwidth->value()); };
        request.text = QStringLiteral("2000");
        request.expected_visible = prefixVisibles(QStringLiteral("2000"), bandwidth->suffix());
        request.committed_before = QString::number(bandwidth->value());
        request.require_committed_unchanged = !bandwidth->keyboardTracking();
        setup_error = typeOneKeyAtATime(request);
    }
    if (setup_error.isEmpty()) {
        setup_error = commitTypedField(bandwidth, TypingCommit::Tab, nullptr, QStringLiteral("serialBandwidth"));
    }
    if (setup_error.isEmpty()
        && !QTest::qWaitFor(
            [&]() {
                return controller->deviceInfo().bandwidth_hz == 2000 && bandwidth->value() == 2000;
            },
            5000)) {
        error = QStringLiteral("confirming 2000 Hz DeviceInfo left spin %1 device %2, expected 2000")
                    .arg(bandwidth->value())
                    .arg(controller->deviceInfo().bandwidth_hz);
    }
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::serialBandwidthLaterDeviceChangeIsShown()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    if (setup_error.isEmpty()) {
        setup_error = connectAndWait(*window);
    }
    auto *controller = window ? controllerOf(*window) : nullptr;
    auto *bandwidth = window ? window->findChild<QSpinBox *>(QStringLiteral("serialBandwidth")) : nullptr;
    if (setup_error.isEmpty() && (controller == nullptr || bandwidth == nullptr)) {
        setup_error = QStringLiteral("serialBandwidth or controller missing");
    }
    if (setup_error.isEmpty()
        && !QTest::qWaitFor(
            [&]() {
                return controller->deviceInfo().bandwidth_hz == 1000 && bandwidth->value() == 1000;
            },
            5000)) {
        setup_error = QStringLiteral("ReplayVNA did not settle at 1000 Hz");
    }
    if (setup_error.isEmpty()) {
        TypingRequest request;
        request.field.widget = bandwidth;
        request.field.name = QStringLiteral("serialBandwidth");
        request.field.committed_updates_per_key = bandwidth->keyboardTracking();
        request.field.committed_text = [bandwidth]() { return QString::number(bandwidth->value()); };
        request.text = QStringLiteral("2000");
        request.expected_visible = prefixVisibles(QStringLiteral("2000"), bandwidth->suffix());
        request.committed_before = QString::number(bandwidth->value());
        request.require_committed_unchanged = !bandwidth->keyboardTracking();
        setup_error = typeOneKeyAtATime(request);
    }
    if (setup_error.isEmpty()) {
        setup_error = commitTypedField(bandwidth, TypingCommit::Tab, nullptr, QStringLiteral("serialBandwidth"));
    }
    if (setup_error.isEmpty()
        && !QTest::qWaitFor([&]() { return controller->deviceInfo().bandwidth_hz == 2000; }, 5000)) {
        setup_error = QStringLiteral("device did not confirm 2000 Hz before the later change");
    }
    if (setup_error.isEmpty()) {
        bandwidth->clearFocus();
        QApplication::processEvents();
        controller->setDeviceBandwidth(4000);
        if (!QTest::qWaitFor(
                [&]() {
                    return controller->deviceInfo().bandwidth_hz == 4000 && bandwidth->value() == 4000;
                },
                5000)) {
            error = QStringLiteral("later device bandwidth 4000 Hz left spin %1 device %2")
                        .arg(bandwidth->value())
                        .arg(controller->deviceInfo().bandwidth_hz);
        }
    }
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::serialBandwidthReplyKeepsTypedText()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    if (setup_error.isEmpty()) {
        setup_error = connectAndWait(*window);
    }
    auto *controller = window ? controllerOf(*window) : nullptr;
    auto *bandwidth = window ? window->findChild<QSpinBox *>(QStringLiteral("serialBandwidth")) : nullptr;
    if (setup_error.isEmpty() && (controller == nullptr || bandwidth == nullptr)) {
        setup_error = QStringLiteral("serialBandwidth or controller missing");
    }
    if (setup_error.isEmpty()) {
        TypingRequest request;
        request.field.widget = bandwidth;
        request.field.name = QStringLiteral("serialBandwidth");
        request.field.committed_updates_per_key = bandwidth->keyboardTracking();
        request.field.committed_text = [bandwidth]() { return QString::number(bandwidth->value()); };
        request.text = QStringLiteral("2000");
        request.expected_visible = prefixVisibles(QStringLiteral("2000"), bandwidth->suffix());
        request.committed_before = QString::number(bandwidth->value());
        request.require_committed_unchanged = !bandwidth->keyboardTracking();
        setup_error = typeOneKeyAtATime(request);
    }
    if (setup_error.isEmpty()) {
        const int next = controller->deviceInfo().datapoints == 101 ? 201 : 101;
        controller->setDevicePoints(next);
        if (!QTest::qWaitFor([&]() { return controller->deviceInfo().datapoints == next; }, 5000)) {
            setup_error = QStringLiteral("DeviceInfo reply did not arrive while typing serialBandwidth");
        } else if (visibleTypedText(bandwidth) != QStringLiteral("2000 Hz")) {
            error = QStringLiteral("serialBandwidth shows '%1' after a DeviceInfo reply while typing, expected '2000 Hz'")
                        .arg(visibleTypedText(bandwidth));
        } else if (!bandwidth->hasFocus()) {
            error = QStringLiteral("serialBandwidth lost focus after a DeviceInfo reply while typing");
        }
    }
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::serialBandwidthCommitThenTypeKeepsText()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    auto device = std::make_shared<mock::V1Device>();
    ReleaseBandwidthHoldOnExit release_hold{device};
    if (setup_error.isEmpty()) {
        setup_error = connectMockV1(*window, device);
    }
    auto *controller = window ? controllerOf(*window) : nullptr;
    auto *bandwidth = window ? window->findChild<QSpinBox *>(QStringLiteral("serialBandwidth")) : nullptr;
    if (setup_error.isEmpty() && (controller == nullptr || bandwidth == nullptr)) {
        setup_error = QStringLiteral("serialBandwidth or controller missing");
    }
    if (setup_error.isEmpty()) {
        device->setHoldBandwidth(true);
        const int commands_before = device->bandwidth_commands.load();
        setup_error = typeBandwidth(bandwidth, QStringLiteral("2000"));
        if (setup_error.isEmpty()) {
            setup_error = commitTypedField(bandwidth, TypingCommit::Return, nullptr,
                                           QStringLiteral("serialBandwidth"));
        }
        if (setup_error.isEmpty()
            && !QTest::qWaitFor([&]() { return device->bandwidth_commands.load() > commands_before; },
                                5000)) {
            setup_error = QStringLiteral("mock V1 did not receive the 2000 Hz bandwidth command");
        }
    }
    if (setup_error.isEmpty()) {
        setup_error = typeBandwidth(bandwidth, QStringLiteral("3500"));
    }
    if (setup_error.isEmpty()) {
        device->releaseOneBandwidthReply();
        if (!QTest::qWaitFor([&]() { return controller->deviceInfo().bandwidth_hz == 2000; }, 5000)) {
            setup_error = QStringLiteral("device did not confirm 2000 Hz after the held reply");
        } else if (visibleTypedText(bandwidth) != QStringLiteral("3500 Hz")) {
            error = QStringLiteral(
                        "serialBandwidth shows '%1' after the 2000 Hz reply while typing 3500, "
                        "expected '3500 Hz'")
                        .arg(visibleTypedText(bandwidth));
        } else if (!bandwidth->hasFocus()) {
            error = QStringLiteral("serialBandwidth lost focus after the 2000 Hz reply while typing");
        }
    }
    device->setHoldBandwidth(false);
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::serialBandwidthTwoQuickEditsKeepLast()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    auto device = std::make_shared<mock::V1Device>();
    ReleaseBandwidthHoldOnExit release_hold{device};
    if (setup_error.isEmpty()) {
        setup_error = connectMockV1(*window, device);
    }
    auto *controller = window ? controllerOf(*window) : nullptr;
    auto *bandwidth = window ? window->findChild<QSpinBox *>(QStringLiteral("serialBandwidth")) : nullptr;
    if (setup_error.isEmpty() && (controller == nullptr || bandwidth == nullptr)) {
        setup_error = QStringLiteral("serialBandwidth or controller missing");
    }
    if (setup_error.isEmpty()) {
        device->setHoldBandwidth(true);
        const int commands_before = device->bandwidth_commands.load();
        setup_error = typeBandwidth(bandwidth, QStringLiteral("2000"));
        if (setup_error.isEmpty()) {
            setup_error = commitTypedField(bandwidth, TypingCommit::Return, nullptr,
                                           QStringLiteral("serialBandwidth"));
        }
        if (setup_error.isEmpty()
            && !QTest::qWaitFor([&]() { return device->bandwidth_commands.load() > commands_before; },
                                5000)) {
            setup_error = QStringLiteral("mock V1 did not receive the 2000 Hz bandwidth command");
        }
    }
    if (setup_error.isEmpty()) {
        setup_error = typeBandwidth(bandwidth, QStringLiteral("3000"));
        if (setup_error.isEmpty()) {
            setup_error = commitTypedField(bandwidth, TypingCommit::Return, nullptr,
                                           QStringLiteral("serialBandwidth"));
        }
    }
    if (setup_error.isEmpty()) {
        device->releaseOneBandwidthReply();
        if (!QTest::qWaitFor([&]() { return controller->deviceInfo().bandwidth_hz == 2000; }, 5000)) {
            setup_error = QStringLiteral("first held bandwidth reply did not arrive");
        } else if (bandwidth->value() != 3000) {
            error = QStringLiteral(
                        "serialBandwidth shows %1 after the first 2000 Hz reply, expected 3000")
                        .arg(bandwidth->value());
        }
    }
    if (setup_error.isEmpty() && error.isEmpty()) {
        device->releaseOneBandwidthReply();
        if (!QTest::qWaitFor(
                [&]() {
                    return controller->deviceInfo().bandwidth_hz == 3000 && bandwidth->value() == 3000;
                },
                5000)) {
            error = QStringLiteral("second bandwidth reply left spin %1 device %2, expected 3000")
                        .arg(bandwidth->value())
                        .arg(controller->deviceInfo().bandwidth_hz);
        }
    }
    device->setHoldBandwidth(false);
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::serialBandwidthUpAfterCommitKeepsNewValue()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    auto device = std::make_shared<mock::V1Device>();
    ReleaseBandwidthHoldOnExit release_hold{device};
    if (setup_error.isEmpty()) {
        setup_error = connectMockV1(*window, device);
    }
    auto *controller = window ? controllerOf(*window) : nullptr;
    auto *bandwidth = window ? window->findChild<QSpinBox *>(QStringLiteral("serialBandwidth")) : nullptr;
    if (setup_error.isEmpty() && (controller == nullptr || bandwidth == nullptr)) {
        setup_error = QStringLiteral("serialBandwidth or controller missing");
    }
    if (setup_error.isEmpty()) {
        device->setHoldBandwidth(true);
        const int commands_before = device->bandwidth_commands.load();
        setup_error = typeBandwidth(bandwidth, QStringLiteral("2000"));
        if (setup_error.isEmpty()) {
            setup_error = commitTypedField(bandwidth, TypingCommit::Return, nullptr,
                                           QStringLiteral("serialBandwidth"));
        }
        if (setup_error.isEmpty()
            && !QTest::qWaitFor([&]() { return device->bandwidth_commands.load() > commands_before; },
                                5000)) {
            setup_error = QStringLiteral("mock V1 did not receive the 2000 Hz bandwidth command");
        }
    }
    if (setup_error.isEmpty()) {
        bandwidth->setFocus(Qt::OtherFocusReason);
        QApplication::processEvents();
        QTest::keyClick(bandwidth, Qt::Key_Up);
        QApplication::processEvents();
        if (bandwidth->value() != 2001) {
            setup_error = QStringLiteral("serialBandwidth Up after 2000 left %1, expected 2001")
                              .arg(bandwidth->value());
        }
    }
    if (setup_error.isEmpty()) {
        device->releaseOneBandwidthReply();
        if (!QTest::qWaitFor([&]() { return controller->deviceInfo().bandwidth_hz == 2000; }, 5000)) {
            setup_error = QStringLiteral("held 2000 Hz reply did not arrive after Up");
        } else if (bandwidth->value() != 2001) {
            error = QStringLiteral("serialBandwidth shows %1 after the 2000 Hz reply following Up, "
                                   "expected 2001")
                        .arg(bandwidth->value());
        }
    }
    device->setHoldBandwidth(false);
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::serialBandwidthReplaySwitchClearsWait()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    auto device = std::make_shared<mock::V1Device>();
    ReleaseBandwidthHoldOnExit release_hold{device};
    if (setup_error.isEmpty()) {
        setup_error = connectMockV1(*window, device);
    }
    auto *controller = window ? controllerOf(*window) : nullptr;
    auto *bandwidth = window ? window->findChild<QSpinBox *>(QStringLiteral("serialBandwidth")) : nullptr;
    if (setup_error.isEmpty() && (controller == nullptr || bandwidth == nullptr)) {
        setup_error = QStringLiteral("serialBandwidth or controller missing");
    }
    if (setup_error.isEmpty()) {
        device->setHoldBandwidth(true);
        const int commands_before = device->bandwidth_commands.load();
        setup_error = typeBandwidth(bandwidth, QStringLiteral("2000"));
        if (setup_error.isEmpty()) {
            setup_error = commitTypedField(bandwidth, TypingCommit::Return, nullptr,
                                           QStringLiteral("serialBandwidth"));
        }
        if (setup_error.isEmpty()
            && !QTest::qWaitFor([&]() { return device->bandwidth_commands.load() > commands_before; },
                                5000)) {
            setup_error = QStringLiteral("mock V1 did not receive the 2000 Hz bandwidth command");
        }
    }
    if (setup_error.isEmpty()) {
        controller->connectReplay();
        QApplication::processEvents();
        device->setHoldBandwidth(false);
        if (!QTest::qWaitFor(
                [&]() {
                    return controller->isConnected() && controller->deviceInfo().replay
                        && controller->deviceInfo().bandwidth_hz == 1000;
                },
                5000)) {
            setup_error = QStringLiteral("ReplayVNA did not connect after the pending bandwidth request");
        } else if (bandwidth->value() != 1000) {
            error = QStringLiteral(
                        "serialBandwidth shows %1 after switching to ReplayVNA, expected 1000")
                        .arg(bandwidth->value());
        }
    }
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::serialBandwidthRejectedValueReturnsToDevice()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    auto device = std::make_shared<mock::V1Device>();
    device->reject_bandwidth_hz = 1500;
    if (setup_error.isEmpty()) {
        setup_error = connectMockV1(*window, device);
    }
    auto *controller = window ? controllerOf(*window) : nullptr;
    auto *bandwidth = window ? window->findChild<QSpinBox *>(QStringLiteral("serialBandwidth")) : nullptr;
    if (setup_error.isEmpty() && (controller == nullptr || bandwidth == nullptr)) {
        setup_error = QStringLiteral("serialBandwidth or controller missing");
    }
    if (setup_error.isEmpty()) {
        setup_error = typeBandwidth(bandwidth, QStringLiteral("1500"));
        if (setup_error.isEmpty()) {
            setup_error = commitTypedField(bandwidth, TypingCommit::Return, nullptr,
                                           QStringLiteral("serialBandwidth"));
        }
    }
    if (setup_error.isEmpty()) {
        bandwidth->clearFocus();
        QApplication::processEvents();
        if (!QTest::qWaitFor(
                [&]() {
                    return controller->deviceInfo().bandwidth_hz == 4000 && bandwidth->value() == 4000;
                },
                5000)) {
            error = QStringLiteral("rejected 1500 Hz left spin %1 device %2, expected 4000")
                        .arg(bandwidth->value())
                        .arg(controller->deviceInfo().bandwidth_hz);
        }
    }
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::serialBandwidthUnansweredSetReturnsToDevice()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    auto device = std::make_shared<mock::V1Device>();
    if (setup_error.isEmpty()) {
        setup_error = connectMockV1(*window, device);
    }
    auto *controller = window ? controllerOf(*window) : nullptr;
    auto *bandwidth = window ? window->findChild<QSpinBox *>(QStringLiteral("serialBandwidth")) : nullptr;
    if (setup_error.isEmpty() && (controller == nullptr || bandwidth == nullptr)) {
        setup_error = QStringLiteral("serialBandwidth or controller missing");
    }
    if (setup_error.isEmpty()) {
        device->silence_bandwidth.store(true);
        setup_error = typeBandwidth(bandwidth, QStringLiteral("2000"));
        if (setup_error.isEmpty()) {
            setup_error = commitTypedField(bandwidth, TypingCommit::Return, nullptr,
                                           QStringLiteral("serialBandwidth"));
        }
    }
    if (setup_error.isEmpty()) {
        bandwidth->clearFocus();
        QApplication::processEvents();
        if (!QTest::qWaitFor([&]() { return bandwidth->value() == 4000; }, 15000)) {
            error = QStringLiteral("unanswered 2000 Hz set left spin %1 device %2, expected 4000")
                        .arg(bandwidth->value())
                        .arg(controller->deviceInfo().bandwidth_hz);
        } else if (controller->deviceInfo().bandwidth_hz != 4000) {
            error = QStringLiteral("unanswered 2000 Hz set left device bandwidth %1, expected 4000")
                        .arg(controller->deviceInfo().bandwidth_hz);
        }
    }
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::serialBandwidthUnchangedCommitDoesNotWait()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    auto device = std::make_shared<mock::V1Device>();
    if (setup_error.isEmpty()) {
        setup_error = connectMockV1(*window, device);
    }
    auto *controller = window ? controllerOf(*window) : nullptr;
    auto *bandwidth = window ? window->findChild<QSpinBox *>(QStringLiteral("serialBandwidth")) : nullptr;
    if (setup_error.isEmpty() && (controller == nullptr || bandwidth == nullptr)) {
        setup_error = QStringLiteral("serialBandwidth or controller missing");
    }
    if (setup_error.isEmpty()) {
        bandwidth->setFocus(Qt::OtherFocusReason);
        QApplication::processEvents();
        const int request_id_before = controller->deviceInfo().bandwidth_request_id;
        QTest::keyClick(bandwidth, Qt::Key_Return);
        QApplication::processEvents();
        bandwidth->clearFocus();
        QApplication::processEvents();
        if (!QTest::qWaitFor(
                [&]() { return controller->deviceInfo().bandwidth_request_id > request_id_before; },
                5000)) {
            error = QStringLiteral(
                        "unchanged commit did not raise bandwidth_request_id from %1")
                        .arg(request_id_before);
        }
        if (error.isEmpty()) {
            controller->setDeviceBandwidth(2000);
            if (!QTest::qWaitFor(
                    [&]() {
                        return controller->deviceInfo().bandwidth_hz == 2000 && bandwidth->value() == 2000;
                    },
                    5000)) {
                error = QStringLiteral(
                            "unchanged commit left spin %1 device %2 after a later 2000 Hz change")
                            .arg(bandwidth->value())
                            .arg(controller->deviceInfo().bandwidth_hz);
            }
        }
    }
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::serialBandwidthDisconnectClearsWait()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    auto device = std::make_shared<mock::V1Device>();
    ReleaseBandwidthHoldOnExit release_hold{device};
    if (setup_error.isEmpty()) {
        setup_error = connectMockV1(*window, device);
    }
    auto *controller = window ? controllerOf(*window) : nullptr;
    auto *bandwidth = window ? window->findChild<QSpinBox *>(QStringLiteral("serialBandwidth")) : nullptr;
    if (setup_error.isEmpty() && (controller == nullptr || bandwidth == nullptr)) {
        setup_error = QStringLiteral("serialBandwidth or controller missing");
    }
    if (setup_error.isEmpty()) {
        device->setHoldBandwidth(true);
        const int commands_before = device->bandwidth_commands.load();
        setup_error = typeBandwidth(bandwidth, QStringLiteral("2000"));
        if (setup_error.isEmpty()) {
            setup_error = commitTypedField(bandwidth, TypingCommit::Return, nullptr,
                                           QStringLiteral("serialBandwidth"));
        }
        if (setup_error.isEmpty()
            && !QTest::qWaitFor([&]() { return device->bandwidth_commands.load() > commands_before; },
                                5000)) {
            setup_error = QStringLiteral("mock V1 did not receive the 2000 Hz bandwidth command");
        }
    }
    if (setup_error.isEmpty()) {
        std::atomic<bool> disconnect_started{false};
        std::thread releaser([device, &disconnect_started]() {
            while (!disconnect_started.load()) {
                std::this_thread::yield();
            }
            device->setHoldBandwidth(false);
        });
        disconnect_started.store(true);
        controller->disconnectDevice();
        releaser.join();
        if (!QTest::qWaitFor([&]() { return !controller->isConnected(); }, 5000)) {
            setup_error = QStringLiteral("disconnect did not finish while a bandwidth reply was pending");
        }
    }
    if (setup_error.isEmpty()) {
        setup_error = connectMockV1(*window, device);
        if (setup_error.isEmpty() && bandwidth->value() != 4000) {
            error = QStringLiteral("serialBandwidth shows %1 after reconnect, expected 4000")
                        .arg(bandwidth->value());
        }
    }
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::serialBandwidthCoalescedSweepEditsUseLastValue()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    auto device = std::make_shared<mock::V1Device>();
    device->reject_bandwidth_hz = 1500;
    ReleaseDataHoldOnExit release_hold{device};
    if (setup_error.isEmpty()) {
        setup_error = connectMockV1(*window, device);
    }
    auto *controller = window ? controllerOf(*window) : nullptr;
    auto *bandwidth = window ? window->findChild<QSpinBox *>(QStringLiteral("serialBandwidth")) : nullptr;
    if (setup_error.isEmpty() && (controller == nullptr || bandwidth == nullptr)) {
        setup_error = QStringLiteral("serialBandwidth or controller missing");
    }
    if (setup_error.isEmpty()) {
        device->setHoldDataRead(true);
        controller->startSweep();
        if (!QTest::qWaitFor([&]() { return device->in_data_read.load(); }, 5000)) {
            setup_error = QStringLiteral("mock V1 sweep did not reach the held data read");
        }
    }
    if (setup_error.isEmpty()) {
        setup_error = typeBandwidth(bandwidth, QStringLiteral("2000"));
        if (setup_error.isEmpty()) {
            setup_error = commitTypedField(bandwidth, TypingCommit::Return, nullptr,
                                           QStringLiteral("serialBandwidth"));
        }
        if (setup_error.isEmpty()) {
            setup_error = typeBandwidth(bandwidth, QStringLiteral("1500"));
        }
        if (setup_error.isEmpty()) {
            setup_error = commitTypedField(bandwidth, TypingCommit::Return, nullptr,
                                           QStringLiteral("serialBandwidth"));
        }
    }
    if (setup_error.isEmpty()) {
        bandwidth->clearFocus();
        QApplication::processEvents();
        device->setHoldDataRead(false);
        if (!QTest::qWaitFor([&]() { return !controller->isSweeping(); }, 8000)) {
            setup_error = QStringLiteral("held mock V1 sweep did not finish");
        } else {
            controller->startSweep();
            if (!QTest::qWaitFor(
                    [&]() {
                        return controller->deviceInfo().bandwidth_hz == 4000
                            && bandwidth->value() == 4000;
                    },
                    5000)) {
                error = QStringLiteral(
                            "coalesced sweep bandwidth edits left spin %1 device %2, expected 4000")
                            .arg(bandwidth->value())
                            .arg(controller->deviceInfo().bandwidth_hz);
            }
        }
    }
    device->setHoldDataRead(false);
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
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
        if (error.isEmpty() && root != nullptr) {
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
    QTest::addColumn<double>("committed");
    QTest::newRow("ymin-45.5") << QStringLiteral("axisYMin") << QStringLiteral("-45.5") << -45.5;
    QTest::newRow("ymax-12.5") << QStringLiteral("axisYMax") << QStringLiteral("12.5") << 12.5;
    QTest::newRow("xmin-100.5M") << QStringLiteral("axisXMin") << QStringLiteral("100.5M") << 100.5e6;
    QTest::newRow("xmax-100e6") << QStringLiteral("axisXMax") << QStringLiteral("100e6") << 100.0e6;
    QTest::newRow("rightymin-1.0") << QStringLiteral("axisRightYMin") << QStringLiteral("1.0") << 1.0;
    QTest::newRow("rightymax-3.0") << QStringLiteral("axisRightYMax") << QStringLiteral("3.0") << 3.0;
}

void TestTypingScenarios::axisRangeTyping()
{
    QFETCH(QString, object_name);
    QFETCH(QString, text);
    QFETCH(double, committed);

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
        // 100.5M is above the fitted X max, so raise the max first. Otherwise
        // the dialog rejects the range and the chart keeps the intermediate 100.5.
        if (error.isEmpty() && text == QLatin1String("100.5M")) {
            auto *xmax = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax"));
            if (xmax == nullptr) {
                error = QStringLiteral("axisXMax missing");
            } else {
                error = nanovna::scenario::typeLineEditKeys(xmax, QStringLiteral("200e6"),
                                                            QStringLiteral("axisXMax"),
                                                            TypingCommit::Tab);
            }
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
        nanovna::ChartWidget *chart = window->chartPane(kAxisPaneLogMag);
        if (error.isEmpty() && chart == nullptr) {
            error = QStringLiteral("log-mag chart missing");
        }
        if (error.isEmpty()) {
            double actual = 0.0;
            if (object_name == QLatin1String("axisYMin")) {
                actual = chart->viewport().yMin();
            } else if (object_name == QLatin1String("axisYMax")) {
                actual = chart->viewport().yMax();
            } else if (object_name == QLatin1String("axisXMin")) {
                actual = chart->viewport().xMin();
            } else if (object_name == QLatin1String("axisXMax")) {
                actual = chart->viewport().xMax();
            } else if (object_name == QLatin1String("axisRightYMin")) {
                actual = chart->viewport().rightYMin();
            } else {
                actual = chart->viewport().rightYMax();
            }
            if (actual != committed) {
                error = QStringLiteral("%1 chart limit %2 after commit, expected %3")
                            .arg(object_name)
                            .arg(actual, 0, 'g', 17)
                            .arg(committed, 0, 'g', 17);
            }
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisYMinSignedTypingLivePreview()
{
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
    nanovna::ChartWidget *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    const double open_ymin = chart != nullptr ? chart->viewport().yMin() : 0.0;
    const double open_ymax = chart != nullptr ? chart->viewport().yMax() : 0.0;
    if (error.isEmpty()) {
        error = nanovna::scenario::selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    }
    auto *auto_y = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY")) : nullptr;
    if (error.isEmpty() && auto_y != nullptr && auto_y->isChecked()) {
        error = nanovna::scenario::setCheckBox(auto_y, false, QStringLiteral("axisAutoRangeY"));
    }
    auto *edit = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin")) : nullptr;
    if (error.isEmpty() && (edit == nullptr || chart == nullptr)) {
        error = QStringLiteral("axisYMin or log-mag chart missing");
    }
    const double ymin_before = chart != nullptr ? chart->viewport().yMin() : 0.0;
    const double ymax_before = chart != nullptr ? chart->viewport().yMax() : 0.0;

    const auto type_key = [&](QChar key, bool select_all, const QString &visible) -> QString {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = QStringLiteral("axisYMin");
        request.text = QString(key);
        request.expected_visible = QStringList{visible};
        request.require_committed_unchanged = false;
        request.select_all = select_all;
        request.interrupt = [&]() { return sweepInterrupt(*window); };
        QString typed = typeOneKeyAtATime(request);
        if (typed.isEmpty() && edit->text() != visible) {
            typed = QStringLiteral("axisYMin shows '%1' after typing '%2'").arg(edit->text(), visible);
        }
        return typed;
    };
    const auto require_limits = [&](const QString &visible, double expected_ymin) -> QString {
        if (chart->viewport().yMin() != expected_ymin) {
            return QStringLiteral("axisYMin '%1' previewed Y min %2, expected %3")
                .arg(visible)
                .arg(chart->viewport().yMin(), 0, 'g', 17)
                .arg(expected_ymin, 0, 'g', 17);
        }
        if (!qFuzzyCompare(chart->viewport().yMax(), ymax_before)) {
            return QStringLiteral("axisYMin '%1' changed Y max from %2 to %3")
                .arg(visible)
                .arg(ymax_before, 0, 'g', 17)
                .arg(chart->viewport().yMax(), 0, 'g', 17);
        }
        return {};
    };

    if (error.isEmpty()) {
        error = type_key(QLatin1Char('-'), true, QStringLiteral("-"));
    }
    if (error.isEmpty()) {
        error = require_limits(QStringLiteral("-"), ymin_before);
    }
    if (error.isEmpty()) {
        error = type_key(QLatin1Char('.'), false, QStringLiteral("-."));
    }
    if (error.isEmpty()) {
        error = require_limits(QStringLiteral("-."), ymin_before);
    }
    if (error.isEmpty()) {
        error = type_key(QLatin1Char('-'), true, QStringLiteral("-"));
    }
    if (error.isEmpty()) {
        error = require_limits(QStringLiteral("-"), ymin_before);
    }
    if (error.isEmpty()) {
        error = type_key(QLatin1Char('4'), false, QStringLiteral("-4"));
    }
    if (error.isEmpty()) {
        // "-4" is not below the fitted log-mag Y max, so the live preview
        // leaves the limits unchanged.
        error = require_limits(QStringLiteral("-4"), ymin_before);
    }
    if (error.isEmpty()) {
        error = type_key(QLatin1Char('5'), false, QStringLiteral("-45"));
    }
    if (error.isEmpty()) {
        error = require_limits(QStringLiteral("-45"), -45.0);
    }
    if (error.isEmpty()) {
        error = type_key(QLatin1Char('.'), false, QStringLiteral("-45."));
    }
    if (error.isEmpty()) {
        error = require_limits(QStringLiteral("-45."), -45.0);
    }
    if (error.isEmpty()) {
        auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsCancel"));
        error = nanovna::scenario::clickWidget(cancel, QStringLiteral("axisSettingsCancel"));
    }
    if (error.isEmpty() && chart->viewport().yMin() != open_ymin) {
        error = QStringLiteral("Cancel left Y min %1, expected the pre-edit %2")
                    .arg(chart->viewport().yMin(), 0, 'g', 17)
                    .arg(open_ymin, 0, 'g', 17);
    }
    if (error.isEmpty() && !qFuzzyCompare(chart->viewport().yMax(), open_ymax)) {
        error = QStringLiteral("Cancel left Y max %1, expected the pre-edit %2")
                    .arg(chart->viewport().yMax(), 0, 'g', 17)
                    .arg(open_ymax, 0, 'g', 17);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisFrequencySiSuffixIsCaseStrict()
{
    QString setup_error;
    QString error;
    auto window = makeScenarioWindow();
    if (setup_error.isEmpty()) {
        auto *controller = controllerOf(*window);
        if (controller == nullptr) {
            setup_error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
    }
    if (setup_error.isEmpty()) {
        setup_error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (setup_error.isEmpty() && (dialog == nullptr || chart == nullptr)) {
        setup_error = QStringLiteral("Axis Settings or log-mag chart missing");
    }
    if (setup_error.isEmpty() && dialog->currentPaneIndex() != kAxisPaneLogMag) {
        setup_error = QStringLiteral("Axis Settings did not open on the first Cartesian chart");
    }
    auto *auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                     : nullptr;
    auto *xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
    auto *xmax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
    if (setup_error.isEmpty() && (auto_x == nullptr || xmin == nullptr || xmax == nullptr)) {
        setup_error = QStringLiteral("axis X editors missing");
    }
    if (setup_error.isEmpty() && auto_x->isChecked()) {
        setup_error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
    }

    const auto commit_x = [&](QLineEdit *edit, const QString &text, const QString &name) -> QString {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = name;
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        QString typed = typeOneKeyAtATime(request);
        if (!typed.isEmpty()) {
            return typed;
        }
        return commitTypedField(edit, TypingCommit::Tab, nullptr, name);
    };

    if (setup_error.isEmpty()) {
        setup_error = commit_x(xmax, QStringLiteral("40M"), QStringLiteral("axisXMax"));
    }
    if (setup_error.isEmpty()) {
        setup_error = commit_x(xmin, QStringLiteral("5M"), QStringLiteral("axisXMin"));
        if (setup_error.isEmpty() && chart->viewport().xMin() != 5.0e6) {
            error = QStringLiteral("axisXMin committed %1 Hz for '5M', expected 5000000")
                        .arg(chart->viewport().xMin(), 0, 'g', 17);
        }
    }
    if (setup_error.isEmpty() && error.isEmpty()) {
        setup_error = commit_x(xmin, QStringLiteral("5m"), QStringLiteral("axisXMin"));
        if (setup_error.isEmpty() && chart->viewport().xMin() != 0.005) {
            error = QStringLiteral("axisXMin committed %1 Hz for '5m', expected 0.005")
                        .arg(chart->viewport().xMin(), 0, 'g', 17);
        }
    }
    if (setup_error.isEmpty() && error.isEmpty()) {
        setup_error = commit_x(xmin, QStringLiteral("5 m"), QStringLiteral("axisXMin"));
        if (setup_error.isEmpty() && chart->viewport().xMin() != 0.005) {
            error = QStringLiteral("axisXMin committed %1 Hz for '5 m', expected 0.005")
                        .arg(chart->viewport().xMin(), 0, 'g', 17);
        }
    }
    if (setup_error.isEmpty() && error.isEmpty()) {
        setup_error = commit_x(xmin, QStringLiteral("-20M"), QStringLiteral("axisXMin"));
        if (setup_error.isEmpty() && chart->viewport().xMin() != -2.0e7) {
            error = QStringLiteral("axisXMin committed %1 Hz for '-20M', expected -20000000")
                        .arg(chart->viewport().xMin(), 0, 'g', 17);
        }
    }
    if (setup_error.isEmpty() && error.isEmpty()) {
        const auto ticks =
            nanovna::generateNiceTicks(chart->viewport().xMin(), chart->viewport().xMax(), 6,
                                       nanovna::TickKind::FrequencyHz);
        bool saw_negative = false;
        for (const nanovna::AxisTick &tick : ticks) {
            if (tick.value < 0.0 && tick.label.startsWith(QLatin1Char('-'))) {
                saw_negative = true;
            }
        }
        if (!saw_negative) {
            error = QStringLiteral("frequency tick labels did not include a negative value");
        }
    }
    if (setup_error.isEmpty() && error.isEmpty()) {
        setup_error = commit_x(xmin, QStringLiteral("5K"), QStringLiteral("axisXMin"));
        auto *range_error =
            dialog->findChild<QLabel *>(QStringLiteral("axisRangeError"));
        if (setup_error.isEmpty() && xmin->text() != QStringLiteral("5K")) {
            error = QStringLiteral("axisXMin shows '%1' after rejected '5K'").arg(xmin->text());
        }
        if (setup_error.isEmpty() && error.isEmpty() && chart->viewport().xMin() == 5000.0) {
            error = QStringLiteral("axisXMin treated '5K' as 5 kHz");
        }
        if (setup_error.isEmpty() && error.isEmpty() && chart->viewport().xMin() != -2.0e7) {
            error = QStringLiteral("axisXMin left %1 Hz after rejected '5K', expected -20000000")
                        .arg(chart->viewport().xMin(), 0, 'g', 17);
        }
        if (setup_error.isEmpty() && error.isEmpty()
            && (range_error == nullptr
                || range_error->text()
                    != QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo"))) {
            error = QStringLiteral("axisRangeError shows '%1' after '5K'")
                        .arg(range_error != nullptr ? range_error->text() : QStringLiteral("<missing>"));
        }
        if (setup_error.isEmpty() && error.isEmpty()) {
            setup_error = commit_x(xmin, QStringLiteral("-20M"), QStringLiteral("axisXMin"));
        }
    }
    if (setup_error.isEmpty() && error.isEmpty()) {
        auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsOk"));
        setup_error = nanovna::scenario::clickWidget(ok, QStringLiteral("axisSettingsOk"));
    }
    if (setup_error.isEmpty() && error.isEmpty()) {
        setup_error = openAxisSettingsFromView(*window);
        dialog = window->findChild<AxisSettingsDialog *>();
        xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
        if (xmin == nullptr) {
            setup_error = QStringLiteral("axisXMin missing after reopen");
        } else {
            double reopened = 0.0;
            if (!AxisSettingsDialog::parseAxisNumber(xmin->text(), &reopened) || reopened != -2.0e7) {
                error = QStringLiteral("reopened axisXMin shows '%1', expected -2e7").arg(xmin->text());
            }
        }
    }
    closeAndDestroy(window);
    QVERIFY2(setup_error.isEmpty(), qPrintable(setup_error));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::sweepFrequencyRejectsMilliAndBadPrefixes_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("message");
    QTest::newRow("5m") << QStringLiteral("5m") << QStringLiteral("Frequency is below 1 Hz");
    QTest::newRow("5 mHz") << QStringLiteral("5 mHz") << QStringLiteral("Frequency is below 1 Hz");
    QTest::newRow("5K") << QStringLiteral("5K")
                        << QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo");
    QTest::newRow("5g") << QStringLiteral("5g")
                        << QStringLiteral("'g' is not a recognized prefix; use 'G' for giga");
    QTest::newRow("0.7") << QStringLiteral("0.7") << QStringLiteral("Frequency is below 1 Hz");
    QTest::newRow("5T") << QStringLiteral("5T")
                        << QStringLiteral("'T' is not a recognized prefix; use k, M, G, or m");
}

void TestTypingScenarios::sweepFrequencyRejectsMilliAndBadPrefixes()
{
    QFETCH(QString, text);
    QFETCH(QString, message);

    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = connectAndWait(*window);
    }
    const QString before = window ? committedSweepHz(*window, QStringLiteral("start")) : QString();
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
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.committed_before = before;
        request.require_no_premature_error = false;
        request.interrupt = [&]() { return sweepInterrupt(*window); };
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            error = commitTypedField(edit, TypingCommit::Return, nullptr, QStringLiteral("sweepStart"));
        }
        if (error.isEmpty() && committedSweepHz(*window, QStringLiteral("start")) != before) {
            error = QStringLiteral("sweepStart committed %1 after '%2', expected previous %3")
                        .arg(committedSweepHz(*window, QStringLiteral("start")), text, before);
        }
        if (error.isEmpty() && sweepValidationError(*window) != message) {
            error = QStringLiteral("sweepStart '%1' showed '%2', expected '%3'")
                        .arg(text, sweepValidationError(*window), message);
        }
        if (error.isEmpty() && edit->text() != text) {
            error = QStringLiteral("sweepStart shows '%1' after rejected '%2'")
                        .arg(edit->text(), text);
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::sweepFrequencyAcceptsStrictKilo()
{
    QString error;
    auto window = makeScenarioWindow();
    // Leave Replay disconnected so the 1 Hz floor applies. Connected devices
    // still enforce their own minimum, which is above 5 kHz.
    error = typeFrequencyField(*window, QStringLiteral("sweepStart"), QStringLiteral("5k"),
                               QStringLiteral("start"), TypingCommit::Return, QStringLiteral("5000"),
                               QStringLiteral("5kHz"));
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::markerFrequencyRejectsMilliAndBadPrefixes_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("hint");
    QTest::newRow("5m") << QStringLiteral("5m") << QStringLiteral("Frequency is below 1 Hz");
    QTest::newRow("5 mHz") << QStringLiteral("5 mHz") << QStringLiteral("Frequency is below 1 Hz");
    QTest::newRow("5K") << QStringLiteral("5K")
                        << QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo");
    QTest::newRow("5g") << QStringLiteral("5g")
                        << QStringLiteral("'g' is not a recognized prefix; use 'G' for giga");
}

void TestTypingScenarios::markerFrequencyRejectsMilliAndBadPrefixes()
{
    QFETCH(QString, text);
    QFETCH(QString, hint);

    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    auto *edit = window ? window->findChild<QLineEdit *>(QStringLiteral("markerFreq_M1")) : nullptr;
    if (error.isEmpty() && edit == nullptr) {
        error = QStringLiteral("missing markerFreq_M1");
    }
    const auto before = controller != nullptr ? controller->markers().marker(1) : std::nullopt;
    const QString visible_before = edit != nullptr ? edit->text() : QString();
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = QStringLiteral("markerFreq_M1");
        request.field.committed_text = [controller]() {
            const auto marker = controller->markers().marker(1);
            return marker.has_value() ? QString::number(marker->freq_hz) : QStringLiteral("<missing>");
        };
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.committed_before = before.has_value() ? QString::number(before->freq_hz) : QString();
        request.interrupt = [&]() { return sweepInterrupt(*window); };
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            error = commitTypedField(edit, TypingCommit::Tab, nullptr, QStringLiteral("markerFreq_M1"));
        }
        const auto after = controller->markers().marker(1);
        if (error.isEmpty()
            && (!after.has_value() || !before.has_value() || after->freq_hz != before->freq_hz)) {
            error = QStringLiteral("markerFreq_M1 committed %1 after '%2', expected previous %3")
                        .arg(after.has_value() ? after->freq_hz : -1)
                        .arg(text)
                        .arg(before.has_value() ? before->freq_hz : -1);
        }
        if (error.isEmpty() && edit->text() != visible_before) {
            error = QStringLiteral("markerFreq_M1 shows '%1' after rejected '%2', expected '%3'")
                        .arg(edit->text(), text, visible_before);
        }
        if (error.isEmpty() && edit->toolTip() != hint) {
            error = QStringLiteral("markerFreq_M1 tooltip '%1' after '%2', expected '%3'")
                        .arg(edit->toolTip(), text, hint);
        }
        auto *marker_error =
            window->findChild<QLabel *>(QStringLiteral("markerFrequencyError"));
        if (error.isEmpty() && (marker_error == nullptr || marker_error->text() != hint)) {
            error = QStringLiteral("markerFrequencyError shows '%1' after '%2', expected '%3'")
                        .arg(marker_error != nullptr ? marker_error->text() : QStringLiteral("<missing>"),
                             text, hint);
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::markerFrequencyRejectionClearsOnRefresh()
{
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    auto *edit = window ? window->findChild<QLineEdit *>(QStringLiteral("markerFreq_M1")) : nullptr;
    auto *marker_error =
        window ? window->findChild<QLabel *>(QStringLiteral("markerFrequencyError")) : nullptr;
    if (error.isEmpty() && (edit == nullptr || marker_error == nullptr)) {
        error = QStringLiteral("marker frequency widgets missing");
    }
    const QString default_tip = edit != nullptr ? edit->toolTip() : QString();
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = QStringLiteral("markerFreq_M1");
        request.text = QStringLiteral("5K");
        request.expected_visible = prefixVisibles(QStringLiteral("5K"));
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            error = commitTypedField(edit, TypingCommit::Tab, nullptr, QStringLiteral("markerFreq_M1"));
        }
        if (error.isEmpty()
            && edit->toolTip()
                != QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo")) {
            error = QStringLiteral("markerFreq_M1 tooltip '%1' after '5K'").arg(edit->toolTip());
        }
        request.text = QStringLiteral("bogus");
        request.expected_visible = prefixVisibles(QStringLiteral("bogus"));
        if (error.isEmpty()) {
            error = typeOneKeyAtATime(request);
        }
        if (error.isEmpty()) {
            error = commitTypedField(edit, TypingCommit::Tab, nullptr, QStringLiteral("markerFreq_M1"));
        }
        if (error.isEmpty() && edit->toolTip().contains(QLatin1Char('K'))) {
            error = QStringLiteral("markerFreq_M1 tooltip still talks about K after 'bogus': '%1'")
                        .arg(edit->toolTip());
        }
        if (error.isEmpty() && marker_error->text() != QStringLiteral("Could not parse marker frequency")) {
            error = QStringLiteral("markerFrequencyError shows '%1' after 'bogus'")
                        .arg(marker_error->text());
        }
        if (error.isEmpty() && controller != nullptr) {
            controller->markers().setFrequency(1, 15000000);
            emit controller->markersChanged();
            QApplication::processEvents();
        }
        if (error.isEmpty() && edit->toolTip() != default_tip) {
            error = QStringLiteral("markerFreq_M1 tooltip '%1' after the marker moved, expected the default")
                        .arg(edit->toolTip());
        }
        if (error.isEmpty() && !marker_error->text().isEmpty()) {
            error = QStringLiteral("markerFrequencyError still shows '%1' after the marker moved")
                        .arg(marker_error->text());
        }
        if (error.isEmpty() && edit->styleSheet().contains(QLatin1String("c62828"))) {
            error = QStringLiteral("markerFreq_M1 stayed red after the marker moved");
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::sweepCenterSpanRejectsBadPrefixes_data()
{
    QTest::addColumn<QString>("object_name");
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("message");
    QTest::newRow("center-5K") << QStringLiteral("sweepCenter") << QStringLiteral("5K")
                               << QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo");
    QTest::newRow("span-5g") << QStringLiteral("sweepSpan") << QStringLiteral("5g")
                             << QStringLiteral("'g' is not a recognized prefix; use 'G' for giga");
    QTest::newRow("center-5T") << QStringLiteral("sweepCenter") << QStringLiteral("5T")
                               << QStringLiteral("'T' is not a recognized prefix; use k, M, G, or m");
    QTest::newRow("span-0.7") << QStringLiteral("sweepSpan") << QStringLiteral("0.7")
                              << QStringLiteral("Frequency is below 1 Hz");
}

void TestTypingScenarios::sweepCenterSpanRejectsBadPrefixes()
{
    QFETCH(QString, object_name);
    QFETCH(QString, text);
    QFETCH(QString, message);

    QString error;
    auto window = makeScenarioWindow();
    auto *edit = window ? window->findChild<QLineEdit *>(object_name) : nullptr;
    if (edit == nullptr) {
        error = QStringLiteral("missing %1").arg(object_name);
    }
    const QString before_center =
        window ? committedSweepHz(*window, QStringLiteral("center")) : QString();
    const QString before_span = window ? committedSweepHz(*window, QStringLiteral("span")) : QString();
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = object_name;
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            error = commitTypedField(edit, TypingCommit::Return, nullptr, object_name);
        }
        if (error.isEmpty() && sweepValidationError(*window) != message) {
            error = QStringLiteral("%1 '%2' showed '%3', expected '%4'")
                        .arg(object_name, text, sweepValidationError(*window), message);
        }
        if (error.isEmpty()
            && (committedSweepHz(*window, QStringLiteral("center")) != before_center
                || committedSweepHz(*window, QStringLiteral("span")) != before_span)) {
            error = QStringLiteral("%1 committed a rejected '%2'").arg(object_name, text);
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisFrequencyRejectsFiveKThenOkKeepsPreviousLimit()
{
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    auto *auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                     : nullptr;
    auto *xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
    auto *xmax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
    if (error.isEmpty() && (dialog == nullptr || chart == nullptr || auto_x == nullptr || xmin == nullptr
                            || xmax == nullptr)) {
        error = QStringLiteral("Axis Settings frequency editors missing");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
    }
    const auto commit_x = [&](QLineEdit *edit, const QString &text, const QString &name) -> QString {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = name;
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        QString typed = typeOneKeyAtATime(request);
        if (!typed.isEmpty()) {
            return typed;
        }
        return commitTypedField(edit, TypingCommit::Tab, nullptr, name);
    };
    if (error.isEmpty()) {
        error = commit_x(xmax, QStringLiteral("40M"), QStringLiteral("axisXMax"));
    }
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("-20M"), QStringLiteral("axisXMin"));
    }
    const double before = chart != nullptr ? chart->viewport().xMin() : 0.0;
    if (error.isEmpty() && before != -2.0e7) {
        error = QStringLiteral("axisXMin setup committed %1, expected -20000000")
                    .arg(before, 0, 'g', 17);
    }
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("5K"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty() && chart->viewport().xMin() != -2.0e7) {
        error = QStringLiteral("axisXMin preview after '5K' is %1, expected -20000000")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    if (error.isEmpty()) {
        auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsOk"));
        error = nanovna::scenario::clickWidget(ok, QStringLiteral("axisSettingsOk"));
    }
    if (error.isEmpty() && (dialog == nullptr || !dialog->isVisible())) {
        error = QStringLiteral("Axis Settings closed after OK rejected '5K'");
    }
    if (error.isEmpty() && chart->viewport().xMin() != -2.0e7) {
        error = QStringLiteral("OK committed %1 Hz after rejected '5K', expected -20000000")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisSubHertzLimitsApplyExactly()
{
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    auto *auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                     : nullptr;
    auto *xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
    auto *xmax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
    if (error.isEmpty() && (chart == nullptr || auto_x == nullptr || xmin == nullptr || xmax == nullptr)) {
        error = QStringLiteral("Axis Settings sub-hertz editors missing");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
    }
    const auto commit_x = [&](QLineEdit *edit, const QString &text, const QString &name) -> QString {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = name;
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        QString typed = typeOneKeyAtATime(request);
        if (!typed.isEmpty()) {
            return typed;
        }
        return commitTypedField(edit, TypingCommit::Tab, nullptr, name);
    };
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("-0.002"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty()) {
        error = commit_x(xmax, QStringLiteral("0.005"), QStringLiteral("axisXMax"));
    }
    if (error.isEmpty() && (chart->viewport().xMin() != -0.002 || chart->viewport().xMax() != 0.005)) {
        error = QStringLiteral("dialog sub-hertz limits are %1 .. %2, expected -0.002 .. 0.005")
                    .arg(chart->viewport().xMin(), 0, 'g', 17)
                    .arg(chart->viewport().xMax(), 0, 'g', 17);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisDistanceMetresAndMilliStayDistinct()
{
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    if (error.isEmpty()) {
        error = selectAxisChartPane(dialog, kAxisPaneTdr);
    }
    auto *chart = window ? window->chartPane(kAxisPaneTdr) : nullptr;
    auto *auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                     : nullptr;
    auto *xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
    auto *xmax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
    if (error.isEmpty() && (chart == nullptr || auto_x == nullptr || xmin == nullptr || xmax == nullptr)) {
        error = QStringLiteral("TDR axis editors missing");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
    }
    const auto commit_x = [&](QLineEdit *edit, const QString &text, const QString &name) -> QString {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = name;
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        QString typed = typeOneKeyAtATime(request);
        if (!typed.isEmpty()) {
            return typed;
        }
        return commitTypedField(edit, TypingCommit::Tab, nullptr, name);
    };
    if (error.isEmpty()) {
        error = commit_x(xmax, QStringLiteral("20K"), QStringLiteral("axisXMax"));
    }
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("5 m"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty() && chart->viewport().xMin() != 5.0) {
        error = QStringLiteral("TDR axisXMin committed %1 for '5 m', expected 5 metres")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("5m"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty() && chart->viewport().xMin() != 0.005) {
        error = QStringLiteral("TDR axisXMin committed %1 for '5m', expected 0.005")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("5K"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty() && chart->viewport().xMin() != 5000.0) {
        error = QStringLiteral("TDR axisXMin committed %1 for '5K', expected 5000")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisYRejectsUppercaseKAndKeepsMicro()
{
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    }
    auto *auto_y = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"))
                                     : nullptr;
    auto *ymin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin")) : nullptr;
    auto *ymax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMax")) : nullptr;
    auto *y_error =
        dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisYRangeError")) : nullptr;
    if (error.isEmpty()
        && (chart == nullptr || auto_y == nullptr || ymin == nullptr || ymax == nullptr
            || y_error == nullptr)) {
        error = QStringLiteral("Y axis editors missing");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_y, false, QStringLiteral("axisAutoRangeY"));
    }
    const auto commit_y = [&](QLineEdit *edit, const QString &text, const QString &name) -> QString {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = name;
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        QString typed = typeOneKeyAtATime(request);
        if (!typed.isEmpty()) {
            return typed;
        }
        return commitTypedField(edit, TypingCommit::Tab, nullptr, name);
    };
    if (error.isEmpty()) {
        error = commit_y(ymax, QStringLiteral("12.5"), QStringLiteral("axisYMax"));
    }
    if (error.isEmpty()) {
        error = commit_y(ymin, QStringLiteral("5u"), QStringLiteral("axisYMin"));
    }
    double expected_micro = 0.0;
    if (error.isEmpty()
        && (!AxisSettingsDialog::parseAxisNumber(QStringLiteral("5u"), &expected_micro)
            || chart->viewport().yMin() != expected_micro)) {
        error = QStringLiteral("axisYMin committed %1 for '5u', expected %2")
                    .arg(chart->viewport().yMin(), 0, 'g', 17)
                    .arg(expected_micro, 0, 'g', 17);
    }
    const double ymin_after_micro = chart != nullptr ? chart->viewport().yMin() : 0.0;
    if (error.isEmpty()) {
        error = commit_y(ymin, QStringLiteral("5K"), QStringLiteral("axisYMin"));
    }
    if (error.isEmpty() && chart->viewport().yMin() != ymin_after_micro) {
        error = QStringLiteral("axisYMin left %1 after rejected '5K', expected %2")
                    .arg(chart->viewport().yMin(), 0, 'g', 17)
                    .arg(ymin_after_micro, 0, 'g', 17);
    }
    if (error.isEmpty()
        && y_error->text()
            != QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo")) {
        error = QStringLiteral("axisYRangeError shows '%1' after Y '5K'").arg(y_error->text());
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisInvalidOneAxisDoesNotBlockTheOther()
{
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    auto *auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                     : nullptr;
    auto *auto_y = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"))
                                     : nullptr;
    auto *xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
    auto *xmax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
    auto *ymin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin")) : nullptr;
    auto *ymax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMax")) : nullptr;
    if (error.isEmpty()
        && (dialog == nullptr || chart == nullptr || auto_x == nullptr || auto_y == nullptr
            || xmin == nullptr || xmax == nullptr || ymin == nullptr || ymax == nullptr)) {
        error = QStringLiteral("axis editors missing");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
    }
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_y, false, QStringLiteral("axisAutoRangeY"));
    }
    if (error.isEmpty()) {
        ymin->setFocus();
        ymin->selectAll();
        QTest::keyClick(ymin, Qt::Key_Delete);
        QApplication::processEvents();
        if (!ymin->text().isEmpty()) {
            error = QStringLiteral("axisYMin shows '%1' after Delete, expected blank").arg(ymin->text());
        }
    }
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 0, QStringLiteral("X-Axis"));
    }
    const auto commit_field = [&](QLineEdit *edit, const QString &text, const QString &name) -> QString {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = name;
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        QString typed = typeOneKeyAtATime(request);
        if (!typed.isEmpty()) {
            return typed;
        }
        return commitTypedField(edit, TypingCommit::Tab, nullptr, name);
    };
    if (error.isEmpty()) {
        error = commit_field(xmax, QStringLiteral("40M"), QStringLiteral("axisXMax"));
    }
    if (error.isEmpty()) {
        error = commit_field(xmin, QStringLiteral("1M"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty() && chart->viewport().xMin() != 1.0e6) {
        error = QStringLiteral("blank Y Minimum blocked X Minimum '1M'; X min is %1")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    if (error.isEmpty()) {
        error = commit_field(xmin, QStringLiteral("5K"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    }
    if (error.isEmpty()) {
        error = commit_field(ymin, QStringLiteral("-40"), QStringLiteral("axisYMin"));
    }
    if (error.isEmpty() && chart->viewport().yMin() != -40.0) {
        error = QStringLiteral("rejected X '5K' blocked Y Minimum; Y min is %1")
                    .arg(chart->viewport().yMin(), 0, 'g', 17);
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_y, true, QStringLiteral("axisAutoRangeY"));
    }
    if (error.isEmpty() && !chart->viewport().autoRangeY()) {
        error = QStringLiteral("rejected X '5K' blocked turning Y Auto Range on");
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisFrequencyRejectsTrailingExponentOnCommit()
{
    const QString exponent_hint =
        QStringLiteral("'E' is not a recognized prefix; use k, M, G, or m");
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    auto *auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                     : nullptr;
    auto *xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
    auto *xmax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
    auto *range_error =
        dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRangeError")) : nullptr;
    if (error.isEmpty()
        && (chart == nullptr || auto_x == nullptr || xmin == nullptr || xmax == nullptr
            || range_error == nullptr)) {
        error = QStringLiteral("Axis Settings exponent editors missing");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
    }
    const auto commit_x = [&](QLineEdit *edit, const QString &text, const QString &name) -> QString {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = name;
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        QString typed = typeOneKeyAtATime(request);
        if (!typed.isEmpty()) {
            return typed;
        }
        return commitTypedField(edit, TypingCommit::Tab, nullptr, name);
    };
    if (error.isEmpty()) {
        error = commit_x(xmax, QStringLiteral("40M"), QStringLiteral("axisXMax"));
    }
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("-20M"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = xmin;
        request.field.name = QStringLiteral("axisXMin");
        request.text = QStringLiteral("5E");
        request.expected_visible = prefixVisibles(QStringLiteral("5E"));
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
    }
    if (error.isEmpty() && !range_error->text().isEmpty()) {
        error = QStringLiteral("axisRangeError shows '%1' while '5E' is still being typed")
                    .arg(range_error->text());
    }
    if (error.isEmpty()) {
        auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsOk"));
        error = nanovna::scenario::clickWidget(ok, QStringLiteral("axisSettingsOk"));
    }
    if (error.isEmpty() && (dialog == nullptr || !dialog->isVisible())) {
        error = QStringLiteral("Axis Settings closed after OK rejected '5E'");
    }
    if (error.isEmpty() && range_error->text() != exponent_hint) {
        error = QStringLiteral("axisRangeError shows '%1' after OK on '5E', expected the E hint")
                    .arg(range_error->text());
    }
    if (error.isEmpty() && (range_error == nullptr || !range_error->isVisible())) {
        error = QStringLiteral("axisRangeError was not visible after OK rejected '5E'");
    }
    if (error.isEmpty() && xmin->text() == QStringLiteral("5E")) {
        error = QStringLiteral("axisXMin still shows '5E' after OK rejected it");
    }
    if (error.isEmpty() && chart->viewport().xMin() != -2.0e7) {
        error = QStringLiteral("OK committed %1 Hz after '5E', expected -20000000")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    if (error.isEmpty()) {
        auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsOk"));
        error = nanovna::scenario::clickWidget(ok, QStringLiteral("axisSettingsOk"));
    }
    if (error.isEmpty() && dialog != nullptr && dialog->isVisible()) {
        error = QStringLiteral("second OK did not close Axis Settings after the restored field");
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
        dialog = window->findChild<AxisSettingsDialog *>();
        xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
        xmax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
        range_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRangeError")) : nullptr;
        auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                   : nullptr;
        if (xmin == nullptr || xmax == nullptr || range_error == nullptr || auto_x == nullptr) {
            error = QStringLiteral("Axis Settings exponent editors missing after reopen");
        }
    }
    if (error.isEmpty() && auto_x->isChecked()) {
        error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
    }
    if (error.isEmpty()) {
        error = commit_x(xmax, QStringLiteral("40M"), QStringLiteral("axisXMax"));
    }
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("-20M"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = xmin;
        request.field.name = QStringLiteral("axisXMin");
        request.text = QStringLiteral("5E");
        request.expected_visible = prefixVisibles(QStringLiteral("5E"));
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            error = commitTypedField(xmin, TypingCommit::Tab, nullptr, QStringLiteral("axisXMin"));
        }
    }
    if (error.isEmpty() && range_error->text() != exponent_hint) {
        error = QStringLiteral("axisRangeError shows '%1' after '5E', expected the E hint")
                    .arg(range_error->text());
    }
    if (error.isEmpty() && chart->viewport().xMin() != -2.0e7) {
        error = QStringLiteral("focus-out left %1 Hz after '5E', expected -20000000")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = xmin;
        request.field.name = QStringLiteral("axisXMin");
        request.text = QStringLiteral("5EHz");
        request.expected_visible = prefixVisibles(QStringLiteral("5EHz"));
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
    }
    if (error.isEmpty() && range_error->text() != exponent_hint) {
        error = QStringLiteral("axisRangeError shows '%1' after '5EHz', expected the E hint")
                    .arg(range_error->text());
    }
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("1E6"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty() && chart->viewport().xMin() != 1.0e6) {
        error = QStringLiteral("axisXMin committed %1 Hz for '1E6', expected 1000000")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("1e6"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty() && chart->viewport().xMin() != 1.0e6) {
        error = QStringLiteral("axisXMin committed %1 Hz for '1e6', expected 1000000")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("-20M"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = xmin;
        request.field.name = QStringLiteral("axisXMin");
        request.text = QStringLiteral("5E");
        request.expected_visible = prefixVisibles(QStringLiteral("5E"));
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
    }
    if (error.isEmpty()) {
        QTest::keyClick(xmin, Qt::Key_Return);
        QApplication::processEvents();
    }
    if (error.isEmpty() && (dialog == nullptr || !dialog->isVisible())) {
        error = QStringLiteral("Axis Settings closed after Enter rejected '5E'");
    }
    if (error.isEmpty() && range_error->text() != exponent_hint) {
        error = QStringLiteral("axisRangeError shows '%1' after Enter on '5E', expected the E hint")
                    .arg(range_error->text());
    }
    if (error.isEmpty() && chart->viewport().xMin() != -2.0e7) {
        error = QStringLiteral("Enter committed %1 Hz after '5E', expected -20000000")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    if (error.isEmpty() && xmin->text() == QStringLiteral("5E")) {
        error = QStringLiteral("axisXMin still shows '5E' after Enter rejected it");
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisFrequencyMillimetresAreNotMilliHz()
{
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    auto *auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                     : nullptr;
    auto *xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
    auto *xmax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
    auto *range_error =
        dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRangeError")) : nullptr;
    if (error.isEmpty()
        && (chart == nullptr || auto_x == nullptr || xmin == nullptr || xmax == nullptr
            || range_error == nullptr)) {
        error = QStringLiteral("Axis Settings millimetre editors missing");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
    }
    const auto commit_x = [&](QLineEdit *edit, const QString &text, const QString &name) -> QString {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = name;
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        QString typed = typeOneKeyAtATime(request);
        if (!typed.isEmpty()) {
            return typed;
        }
        return commitTypedField(edit, TypingCommit::Tab, nullptr, name);
    };
    if (error.isEmpty()) {
        error = commit_x(xmax, QStringLiteral("40M"), QStringLiteral("axisXMax"));
    }
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("-20M"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("5MM"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty() && chart->viewport().xMin() == 0.005) {
        error = QStringLiteral("frequency axisXMin treated '5MM' as 0.005 Hz");
    }
    if (error.isEmpty() && chart->viewport().xMin() != -2.0e7) {
        error = QStringLiteral("frequency axisXMin left %1 Hz after '5MM', expected -20000000")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    const QString millimetre_hint =
        QStringLiteral("'mm' is not a frequency unit; use m for milli or M for mega");
    if (error.isEmpty() && range_error->text() != millimetre_hint) {
        error = QStringLiteral("axisRangeError shows '%1' after '5MM', expected the mm hint")
                    .arg(range_error->text());
    }
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("5mm"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty() && chart->viewport().xMin() == 0.005) {
        error = QStringLiteral("frequency axisXMin treated '5mm' as 0.005 Hz");
    }
    if (error.isEmpty() && chart->viewport().xMin() != -2.0e7) {
        error = QStringLiteral("frequency axisXMin left %1 Hz after '5mm', expected -20000000")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    if (error.isEmpty() && range_error->text() != millimetre_hint) {
        error = QStringLiteral("axisRangeError shows '%1' after '5mm', expected the mm hint")
                    .arg(range_error->text());
    }
    if (error.isEmpty()) {
        error = selectAxisChartPane(dialog, kAxisPaneTdr);
    }
    chart = window ? window->chartPane(kAxisPaneTdr) : nullptr;
    auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX")) : nullptr;
    xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
    xmax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
    if (error.isEmpty() && (chart == nullptr || auto_x == nullptr || xmin == nullptr || xmax == nullptr)) {
        error = QStringLiteral("TDR millimetre editors missing");
    }
    if (error.isEmpty() && auto_x->isChecked()) {
        error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
    }
    if (error.isEmpty()) {
        error = commit_x(xmax, QStringLiteral("20"), QStringLiteral("axisXMax"));
    }
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("5 mm"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty() && chart->viewport().xMin() != 0.005) {
        error = QStringLiteral("TDR axisXMin committed %1 for '5 mm', expected 0.005 metres")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisRejectedEditKeepsZoomAndAppliedLimit()
{
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    auto *auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                     : nullptr;
    auto *xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
    auto *xmax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
    if (error.isEmpty() && (chart == nullptr || auto_x == nullptr || xmin == nullptr || xmax == nullptr)) {
        error = QStringLiteral("Axis Settings zoom editors missing");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
    }
    const auto type_x = [&](const QString &text) -> QString {
        TypingRequest request;
        request.field.widget = xmin;
        request.field.name = QStringLiteral("axisXMin");
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        return typeOneKeyAtATime(request);
    };
    if (error.isEmpty()) {
        error = type_x(QStringLiteral("5"));
    }
    const double before_zoom_min = chart != nullptr ? chart->viewport().xMin() : 0.0;
    const double before_zoom_max = chart != nullptr ? chart->viewport().xMax() : 0.0;
    if (error.isEmpty()) {
        error = nanovna::scenario::wheelZoomLogMag(*window);
    }
    const double zoom_min = chart != nullptr ? chart->viewport().xMin() : 0.0;
    const double zoom_max = chart != nullptr ? chart->viewport().xMax() : 0.0;
    if (error.isEmpty() && zoom_min == before_zoom_min && zoom_max == before_zoom_max) {
        error = QStringLiteral("wheel zoom did not change the X limits");
    }
    if (error.isEmpty() && (xmin == nullptr || !xmin->hasFocus())) {
        if (xmin != nullptr) {
            xmin->setFocus();
            QApplication::processEvents();
        }
    }
    if (error.isEmpty()) {
        error = type_x(QStringLiteral("5K"));
    }
    if (error.isEmpty()
        && (chart->viewport().xMin() != zoom_min || chart->viewport().xMax() != zoom_max)) {
        error = QStringLiteral("rejected '5K' restored %1 .. %2, expected the zoomed %3 .. %4")
                    .arg(chart->viewport().xMin(), 0, 'g', 17)
                    .arg(chart->viewport().xMax(), 0, 'g', 17)
                    .arg(zoom_min, 0, 'g', 17)
                    .arg(zoom_max, 0, 'g', 17);
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::closeAxisSettingsDialog(
            dialog, nanovna::scenario::AxisSettingsClosePath::CancelButton);
    }
    if (error.isEmpty() && chart->viewport().xMin() == 5.0) {
        error = QStringLiteral("Cancel left the rejected 5 Hz preview");
    }
    closeAndDestroy(window);

    if (error.isEmpty()) {
        window = makeScenarioWindow();
        controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX")) : nullptr;
    xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
    xmax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
    if (error.isEmpty() && (chart == nullptr || auto_x == nullptr || xmin == nullptr || xmax == nullptr)) {
        error = QStringLiteral("Axis Settings apply editors missing");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
    }
    const auto commit_x = [&](QLineEdit *edit, const QString &text, const QString &name) -> QString {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = name;
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        QString typed = typeOneKeyAtATime(request);
        if (!typed.isEmpty()) {
            return typed;
        }
        return commitTypedField(edit, TypingCommit::Tab, nullptr, name);
    };
    if (error.isEmpty()) {
        error = commit_x(xmax, QStringLiteral("40M"), QStringLiteral("axisXMax"));
    }
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("-20M"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = xmin;
        request.field.name = QStringLiteral("axisXMin");
        request.text = QStringLiteral("3M");
        request.expected_visible = prefixVisibles(QStringLiteral("3M"));
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
    }
    if (error.isEmpty()) {
        auto *apply = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsApply"));
        error = nanovna::scenario::clickWidget(apply, QStringLiteral("axisSettingsApply"));
    }
    if (error.isEmpty() && chart->viewport().xMin() != 3.0e6) {
        error = QStringLiteral("Apply committed %1 Hz for '3M', expected 3000000")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    if (error.isEmpty()) {
        xmin->setFocus();
        QApplication::processEvents();
        error = type_x(QStringLiteral("5K"));
    }
    if (error.isEmpty() && chart->viewport().xMin() != 3.0e6) {
        error = QStringLiteral("rejected '5K' after Apply left %1 Hz, expected 3000000")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::closeAxisSettingsDialog(
            dialog, nanovna::scenario::AxisSettingsClosePath::CancelButton);
    }
    if (error.isEmpty() && chart->viewport().xMin() != 3.0e6) {
        error = QStringLiteral("Cancel after Apply left %1 Hz, expected the applied 3000000")
                    .arg(chart->viewport().xMin(), 0, 'g', 17);
    }
    closeAndDestroy(window);

    const auto apply_keeping_focus = [&](const QString &rejected) -> QString {
        QString apply_error;
        window = makeScenarioWindow();
        controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            apply_error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        if (apply_error.isEmpty()) {
            apply_error = openAxisSettingsFromView(*window);
        }
        dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
        chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
        auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                   : nullptr;
        xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
        xmax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
        if (apply_error.isEmpty()
            && (chart == nullptr || auto_x == nullptr || xmin == nullptr || xmax == nullptr)) {
            apply_error = QStringLiteral("Axis Settings focused-Apply editors missing");
        }
        if (apply_error.isEmpty()) {
            apply_error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
        }
        const auto commit_focused = [&](QLineEdit *edit, const QString &text, const QString &name) -> QString {
            TypingRequest request;
            request.field.widget = edit;
            request.field.name = name;
            request.text = text;
            request.expected_visible = prefixVisibles(text);
            request.require_committed_unchanged = false;
            QString typed = typeOneKeyAtATime(request);
            if (!typed.isEmpty()) {
                return typed;
            }
            return commitTypedField(edit, TypingCommit::Tab, nullptr, name);
        };
        if (apply_error.isEmpty()) {
            apply_error = commit_focused(xmax, QStringLiteral("40M"), QStringLiteral("axisXMax"));
        }
        if (apply_error.isEmpty()) {
            apply_error = commit_focused(xmin, QStringLiteral("-20M"), QStringLiteral("axisXMin"));
        }
        if (apply_error.isEmpty()) {
            TypingRequest request;
            request.field.widget = xmin;
            request.field.name = QStringLiteral("axisXMin");
            request.text = QStringLiteral("3M");
            request.expected_visible = prefixVisibles(QStringLiteral("3M"));
            request.require_committed_unchanged = false;
            apply_error = typeOneKeyAtATime(request);
        }
        if (apply_error.isEmpty() && (xmin == nullptr || !xmin->hasFocus())) {
            apply_error = QStringLiteral("axisXMin lost focus before focused Apply");
        }
        if (apply_error.isEmpty()) {
            auto *apply = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsApply"));
            if (apply == nullptr) {
                apply_error = QStringLiteral("axisSettingsApply missing");
            } else {
                apply->click();
                QApplication::processEvents();
            }
        }
        if (apply_error.isEmpty() && (xmin == nullptr || !xmin->hasFocus())) {
            apply_error = QStringLiteral("axisXMin lost focus after apply->click()");
        }
        if (apply_error.isEmpty() && chart->viewport().xMin() != 3.0e6) {
            apply_error = QStringLiteral("focused Apply committed %1 Hz for '3M', expected 3000000")
                              .arg(chart->viewport().xMin(), 0, 'g', 17);
        }
        if (apply_error.isEmpty()) {
            TypingRequest request;
            request.field.widget = xmin;
            request.field.name = QStringLiteral("axisXMin");
            request.text = rejected;
            request.expected_visible = prefixVisibles(rejected);
            request.require_committed_unchanged = false;
            apply_error = typeOneKeyAtATime(request);
        }
        if (apply_error.isEmpty() && rejected == QStringLiteral("5E")) {
            auto *apply = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsApply"));
            if (apply == nullptr) {
                apply_error = QStringLiteral("axisSettingsApply missing for '5E'");
            } else {
                apply->click();
                QApplication::processEvents();
            }
        }
        if (apply_error.isEmpty() && rejected == QStringLiteral("5E")) {
            auto *range_error = dialog->findChild<QLabel *>(QStringLiteral("axisRangeError"));
            if (range_error == nullptr
                || range_error->text()
                    != QStringLiteral("'E' is not a recognized prefix; use k, M, G, or m")) {
                apply_error = QStringLiteral("focused Apply left axisRangeError '%1' after '5E'")
                                  .arg(range_error != nullptr ? range_error->text()
                                                              : QStringLiteral("<missing>"));
            }
        }
        if (apply_error.isEmpty() && chart->viewport().xMin() != 3.0e6) {
            apply_error = QStringLiteral("rejected '%1' after focused Apply left %2 Hz, expected 3000000")
                              .arg(rejected)
                              .arg(chart->viewport().xMin(), 0, 'g', 17);
        }
        if (apply_error.isEmpty()) {
            apply_error = nanovna::scenario::closeAxisSettingsDialog(
                dialog, nanovna::scenario::AxisSettingsClosePath::CancelButton);
        }
        if (apply_error.isEmpty() && chart->viewport().xMin() != 3.0e6) {
            apply_error = QStringLiteral("Cancel after focused Apply left %1 Hz, expected 3000000")
                              .arg(chart->viewport().xMin(), 0, 'g', 17);
        }
        closeAndDestroy(window);
        return apply_error;
    };
    if (error.isEmpty()) {
        error = apply_keeping_focus(QStringLiteral("5K"));
    }
    if (error.isEmpty()) {
        error = apply_keeping_focus(QStringLiteral("5E"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisYZoomKeepsRejectedXError()
{
    const QString kilo_hint =
        QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo");
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    auto *auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                     : nullptr;
    auto *xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
    auto *range_error =
        dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRangeError")) : nullptr;
    if (error.isEmpty() && (auto_x == nullptr || xmin == nullptr || range_error == nullptr)) {
        error = QStringLiteral("Axis Settings X error widgets missing");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = xmin;
        request.field.name = QStringLiteral("axisXMin");
        request.text = QStringLiteral("5K");
        request.expected_visible = prefixVisibles(QStringLiteral("5K"));
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            error = commitTypedField(xmin, TypingCommit::Tab, nullptr, QStringLiteral("axisXMin"));
        }
    }
    if (error.isEmpty() && range_error->text() != kilo_hint) {
        error = QStringLiteral("axisRangeError shows '%1' after '5K'").arg(range_error->text());
    }
    auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    const double x_min_before = chart != nullptr ? chart->viewport().xMin() : 0.0;
    const double x_max_before = chart != nullptr ? chart->viewport().xMax() : 0.0;
    if (error.isEmpty() && chart == nullptr) {
        error = QStringLiteral("logmag pane missing before the Y drag");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::dragLogMagYAxis(*window);
    }
    if (error.isEmpty()
        && (chart->viewport().xMin() != x_min_before || chart->viewport().xMax() != x_max_before)) {
        error = QStringLiteral("Y drag also changed the X limits");
    }
    if (error.isEmpty() && range_error->text() != kilo_hint) {
        error = QStringLiteral("Y drag cleared axisRangeError, now '%1'").arg(range_error->text());
    }
    if (error.isEmpty() && xmin->text() != QStringLiteral("5K")) {
        error = QStringLiteral("axisXMin shows '%1' after Y drag, expected '5K'").arg(xmin->text());
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisReloadedRejectedFieldClearsError()
{
    const QString kilo_hint =
        QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo");
    const QString exponent_hint =
        QStringLiteral("'E' is not a recognized prefix; use k, M, G, or m");
    QString error;

    const auto reload_x = [&](const QString &rejected, const QString &hint) -> QString {
        QString case_error;
        auto window = makeScenarioWindow();
        auto *controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            case_error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        if (case_error.isEmpty()) {
            case_error = openAxisSettingsFromView(*window);
        }
        auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
        auto *auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                         : nullptr;
        auto *xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
        auto *xmax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
        auto *range_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRangeError")) : nullptr;
        if (case_error.isEmpty()
            && (auto_x == nullptr || xmin == nullptr || xmax == nullptr || range_error == nullptr)) {
            case_error = QStringLiteral("Axis Settings X reload widgets missing");
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
        }
        if (case_error.isEmpty()) {
            TypingRequest request;
            request.field.widget = xmin;
            request.field.name = QStringLiteral("axisXMin");
            request.text = rejected;
            request.expected_visible = prefixVisibles(rejected);
            request.require_committed_unchanged = false;
            case_error = typeOneKeyAtATime(request);
            if (case_error.isEmpty()) {
                case_error = commitTypedField(xmin, TypingCommit::Tab, nullptr, QStringLiteral("axisXMin"));
            }
        }
        if (case_error.isEmpty() && range_error->text() != hint) {
            case_error = QStringLiteral("axisRangeError shows '%1' after '%2'")
                             .arg(range_error->text(), rejected);
        }
        if (case_error.isEmpty() && (xmax == nullptr || !xmax->hasFocus())) {
            case_error = QStringLiteral("Tab did not move focus to axisXMax");
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::wheelZoomLogMag(*window);
        }
        if (case_error.isEmpty() && xmin->text() == rejected) {
            case_error = QStringLiteral("axisXMin still shows '%1' after the X zoom reload").arg(rejected);
        }
        if (case_error.isEmpty() && !range_error->text().isEmpty()) {
            case_error = QStringLiteral("axisRangeError still shows '%1' after the rejected X field reloaded")
                             .arg(range_error->text());
        }
        closeAndDestroy(window);
        return case_error;
    };

    const auto reload_y = [&]() -> QString {
        QString case_error;
        auto window = makeScenarioWindow();
        auto *controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            case_error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        if (case_error.isEmpty()) {
            case_error = openAxisSettingsFromView(*window);
        }
        auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
        if (case_error.isEmpty()) {
            case_error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
        }
        auto *auto_y = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"))
                                         : nullptr;
        auto *ymin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin")) : nullptr;
        auto *ymax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMax")) : nullptr;
        auto *y_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisYRangeError")) : nullptr;
        if (case_error.isEmpty()
            && (auto_y == nullptr || ymin == nullptr || ymax == nullptr || y_error == nullptr)) {
            case_error = QStringLiteral("Axis Settings Y reload widgets missing");
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::setCheckBox(auto_y, false, QStringLiteral("axisAutoRangeY"));
        }
        if (case_error.isEmpty()) {
            TypingRequest request;
            request.field.widget = ymin;
            request.field.name = QStringLiteral("axisYMin");
            request.text = QStringLiteral("5K");
            request.expected_visible = prefixVisibles(QStringLiteral("5K"));
            request.require_committed_unchanged = false;
            case_error = typeOneKeyAtATime(request);
            if (case_error.isEmpty()) {
                case_error = commitTypedField(ymin, TypingCommit::Tab, nullptr, QStringLiteral("axisYMin"));
            }
        }
        if (case_error.isEmpty() && y_error->text() != kilo_hint) {
            case_error = QStringLiteral("axisYRangeError shows '%1' after Y '5K'").arg(y_error->text());
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::wheelZoomLogMagYAxis(*window);
        }
        if (case_error.isEmpty() && ymin->text() == QStringLiteral("5K")) {
            case_error = QStringLiteral("axisYMin still shows '5K' after the Y zoom reload");
        }
        if (case_error.isEmpty() && !y_error->text().isEmpty()) {
            case_error = QStringLiteral("axisYRangeError still shows '%1' after the rejected Y field reloaded")
                             .arg(y_error->text());
        }
        closeAndDestroy(window);
        return case_error;
    };

    const auto reload_right_y = [&]() -> QString {
        QString case_error;
        auto window = makeScenarioWindow();
        auto *controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            case_error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        if (case_error.isEmpty()) {
            case_error = setLogMagOverlay(*window, OverlaySignal::S11Swr, OverlayAxis::RightY);
        }
        if (case_error.isEmpty()) {
            case_error = openAxisSettingsFromView(*window);
        }
        auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
        if (case_error.isEmpty()) {
            case_error = selectAxisTab(dialog, 2, QStringLiteral("Right Y-Axis"));
        }
        auto *auto_right =
            dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY"))
                              : nullptr;
        auto *ymin =
            dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMin")) : nullptr;
        auto *ymax =
            dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMax")) : nullptr;
        auto *right_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRightYRangeError"))
                              : nullptr;
        if (case_error.isEmpty()
            && (auto_right == nullptr || ymin == nullptr || ymax == nullptr || right_error == nullptr)) {
            case_error = QStringLiteral("Right Y reload widgets missing");
        }
        if (case_error.isEmpty() && auto_right->isChecked()) {
            case_error =
                nanovna::scenario::setCheckBox(auto_right, false, QStringLiteral("axisAutoRangeRightY"));
        }
        if (case_error.isEmpty()) {
            TypingRequest request;
            request.field.widget = ymin;
            request.field.name = QStringLiteral("axisRightYMin");
            request.text = QStringLiteral("5K");
            request.expected_visible = prefixVisibles(QStringLiteral("5K"));
            request.require_committed_unchanged = false;
            case_error = typeOneKeyAtATime(request);
            if (case_error.isEmpty()) {
                case_error =
                    commitTypedField(ymin, TypingCommit::Tab, nullptr, QStringLiteral("axisRightYMin"));
            }
        }
        if (case_error.isEmpty() && right_error->text() != kilo_hint) {
            case_error = QStringLiteral("axisRightYRangeError shows '%1' after Right Y '5K'")
                             .arg(right_error->text());
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::wheelZoomLogMagRightYAxis(*window);
        }
        if (case_error.isEmpty() && ymin->text() == QStringLiteral("5K")) {
            case_error = QStringLiteral("axisRightYMin still shows '5K' after the Right Y zoom reload");
        }
        if (case_error.isEmpty() && !right_error->text().isEmpty()) {
            case_error =
                QStringLiteral("axisRightYRangeError still shows '%1' after the rejected Right Y field reloaded")
                    .arg(right_error->text());
        }
        closeAndDestroy(window);
        return case_error;
    };

    error = reload_x(QStringLiteral("5K"), kilo_hint);
    if (error.isEmpty()) {
        error = reload_x(QStringLiteral("5E"), exponent_hint);
    }
    if (error.isEmpty()) {
        error = reload_y();
    }
    if (error.isEmpty()) {
        error = reload_right_y();
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisFocusedRejectedFieldKeepsErrorWhenOtherAxisMoves()
{
    const QString kilo_hint =
        QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo");
    const QString exponent_hint =
        QStringLiteral("'E' is not a recognized prefix; use k, M, G, or m");
    QString error;

    const auto keep_y = [&]() -> QString {
        QString case_error;
        auto window = makeScenarioWindow();
        auto *controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            case_error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        if (case_error.isEmpty()) {
            case_error = openAxisSettingsFromView(*window);
        }
        auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
        if (case_error.isEmpty()) {
            case_error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
        }
        auto *auto_y = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"))
                                         : nullptr;
        auto *ymin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin")) : nullptr;
        auto *y_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisYRangeError")) : nullptr;
        if (case_error.isEmpty() && (auto_y == nullptr || ymin == nullptr || y_error == nullptr)) {
            case_error = QStringLiteral("Y keep-error widgets missing");
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::setCheckBox(auto_y, false, QStringLiteral("axisAutoRangeY"));
        }
        if (case_error.isEmpty()) {
            TypingRequest request;
            request.field.widget = ymin;
            request.field.name = QStringLiteral("axisYMin");
            request.text = QStringLiteral("5K");
            request.expected_visible = prefixVisibles(QStringLiteral("5K"));
            request.require_committed_unchanged = false;
            case_error = typeOneKeyAtATime(request);
        }
        if (case_error.isEmpty() && y_error->text() != kilo_hint) {
            case_error = QStringLiteral("axisYRangeError shows '%1' after Y '5K'").arg(y_error->text());
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::dragLogMagXAxis(*window);
        }
        if (case_error.isEmpty() && y_error->text() != kilo_hint) {
            case_error = QStringLiteral("X drag cleared axisYRangeError, now '%1'").arg(y_error->text());
        }
        if (case_error.isEmpty() && ymin->text() != QStringLiteral("5K")) {
            case_error = QStringLiteral("axisYMin shows '%1' after X drag, expected '5K'").arg(ymin->text());
        }
        closeAndDestroy(window);
        return case_error;
    };

    const auto keep_right_y = [&]() -> QString {
        QString case_error;
        auto window = makeScenarioWindow();
        auto *controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            case_error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        if (case_error.isEmpty()) {
            case_error = setLogMagOverlay(*window, OverlaySignal::S11Swr, OverlayAxis::RightY);
        }
        if (case_error.isEmpty()) {
            case_error = openAxisSettingsFromView(*window);
        }
        auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
        if (case_error.isEmpty()) {
            case_error = selectAxisTab(dialog, 2, QStringLiteral("Right Y-Axis"));
        }
        auto *auto_right =
            dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY"))
                              : nullptr;
        auto *ymin =
            dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMin")) : nullptr;
        auto *right_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRightYRangeError"))
                              : nullptr;
        if (case_error.isEmpty() && (auto_right == nullptr || ymin == nullptr || right_error == nullptr)) {
            case_error = QStringLiteral("Right Y keep-error widgets missing");
        }
        if (case_error.isEmpty() && auto_right->isChecked()) {
            case_error =
                nanovna::scenario::setCheckBox(auto_right, false, QStringLiteral("axisAutoRangeRightY"));
        }
        if (case_error.isEmpty()) {
            TypingRequest request;
            request.field.widget = ymin;
            request.field.name = QStringLiteral("axisRightYMin");
            request.text = QStringLiteral("5K");
            request.expected_visible = prefixVisibles(QStringLiteral("5K"));
            request.require_committed_unchanged = false;
            case_error = typeOneKeyAtATime(request);
        }
        if (case_error.isEmpty() && right_error->text() != kilo_hint) {
            case_error = QStringLiteral("axisRightYRangeError shows '%1' after Right Y '5K'")
                             .arg(right_error->text());
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::dragLogMagYAxis(*window);
        }
        if (case_error.isEmpty() && right_error->text() != kilo_hint) {
            case_error = QStringLiteral("Y drag cleared axisRightYRangeError, now '%1'")
                             .arg(right_error->text());
        }
        if (case_error.isEmpty() && ymin->text() != QStringLiteral("5K")) {
            case_error =
                QStringLiteral("axisRightYMin shows '%1' after Y drag, expected '5K'").arg(ymin->text());
        }
        closeAndDestroy(window);
        return case_error;
    };

    const auto keep_x_own_zoom = [&]() -> QString {
        QString case_error;
        auto window = makeScenarioWindow();
        auto *controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            case_error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        if (case_error.isEmpty()) {
            case_error = openAxisSettingsFromView(*window);
        }
        auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
        auto *auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                         : nullptr;
        auto *xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
        auto *range_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRangeError")) : nullptr;
        if (case_error.isEmpty() && (auto_x == nullptr || xmin == nullptr || range_error == nullptr)) {
            case_error = QStringLiteral("X keep-error widgets missing");
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
        }
        if (case_error.isEmpty()) {
            TypingRequest request;
            request.field.widget = xmin;
            request.field.name = QStringLiteral("axisXMin");
            request.text = QStringLiteral("5K");
            request.expected_visible = prefixVisibles(QStringLiteral("5K"));
            request.require_committed_unchanged = false;
            case_error = typeOneKeyAtATime(request);
        }
        if (case_error.isEmpty() && range_error->text() != kilo_hint) {
            case_error = QStringLiteral("axisRangeError shows '%1' after X '5K'").arg(range_error->text());
        }
        if (case_error.isEmpty() && (xmin == nullptr || !xmin->hasFocus())) {
            case_error = QStringLiteral("axisXMin lost focus before the X zoom");
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::wheelZoomLogMag(*window);
        }
        if (case_error.isEmpty() && (xmin == nullptr || !xmin->hasFocus())) {
            case_error = QStringLiteral("axisXMin lost focus after the X zoom");
        }
        if (case_error.isEmpty() && range_error->text() != kilo_hint) {
            case_error = QStringLiteral("X zoom cleared axisRangeError, now '%1'").arg(range_error->text());
        }
        if (case_error.isEmpty() && xmin->text() != QStringLiteral("5K")) {
            case_error = QStringLiteral("axisXMin shows '%1' after X zoom, expected '5K'").arg(xmin->text());
        }
        closeAndDestroy(window);
        return case_error;
    };

    const auto keep_y_own_zoom = [&]() -> QString {
        QString case_error;
        auto window = makeScenarioWindow();
        auto *controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            case_error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        if (case_error.isEmpty()) {
            case_error = openAxisSettingsFromView(*window);
        }
        auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
        if (case_error.isEmpty()) {
            case_error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
        }
        auto *auto_y = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"))
                                         : nullptr;
        auto *ymin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin")) : nullptr;
        auto *y_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisYRangeError")) : nullptr;
        if (case_error.isEmpty() && (auto_y == nullptr || ymin == nullptr || y_error == nullptr)) {
            case_error = QStringLiteral("Y keep-error widgets missing");
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::setCheckBox(auto_y, false, QStringLiteral("axisAutoRangeY"));
        }
        if (case_error.isEmpty()) {
            TypingRequest request;
            request.field.widget = ymin;
            request.field.name = QStringLiteral("axisYMin");
            request.text = QStringLiteral("5K");
            request.expected_visible = prefixVisibles(QStringLiteral("5K"));
            request.require_committed_unchanged = false;
            case_error = typeOneKeyAtATime(request);
        }
        if (case_error.isEmpty() && y_error->text() != kilo_hint) {
            case_error = QStringLiteral("axisYRangeError shows '%1' after Y '5K'").arg(y_error->text());
        }
        if (case_error.isEmpty() && (ymin == nullptr || !ymin->hasFocus())) {
            case_error = QStringLiteral("axisYMin lost focus before the Y zoom");
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::wheelZoomLogMagYAxis(*window);
        }
        if (case_error.isEmpty() && (ymin == nullptr || !ymin->hasFocus())) {
            case_error = QStringLiteral("axisYMin lost focus after the Y zoom");
        }
        if (case_error.isEmpty() && y_error->text() != kilo_hint) {
            case_error = QStringLiteral("Y zoom cleared axisYRangeError, now '%1'").arg(y_error->text());
        }
        if (case_error.isEmpty() && ymin->text() != QStringLiteral("5K")) {
            case_error = QStringLiteral("axisYMin shows '%1' after Y zoom, expected '5K'").arg(ymin->text());
        }
        closeAndDestroy(window);
        return case_error;
    };

    const auto keep_own_zoom_5e = [&](bool y_axis) -> QString {
        AxisDialogUi ui;
        QString case_error = openAxisDialogUi(&ui);
        if (case_error.isEmpty() && y_axis) {
            case_error = selectAxisTab(ui.dialog, 1, QStringLiteral("Y-Axis"));
        }
        auto *auto_box = ui.dialog != nullptr
                             ? ui.dialog->findChild<QCheckBox *>(y_axis ? QStringLiteral("axisAutoRangeY")
                                                                       : QStringLiteral("axisAutoRangeX"))
                             : nullptr;
        auto *edit = ui.dialog != nullptr
                         ? ui.dialog->findChild<QLineEdit *>(y_axis ? QStringLiteral("axisYMin")
                                                                   : QStringLiteral("axisXMin"))
                         : nullptr;
        auto *label = ui.dialog != nullptr
                          ? ui.dialog->findChild<QLabel *>(y_axis ? QStringLiteral("axisYRangeError")
                                                                 : QStringLiteral("axisRangeError"))
                          : nullptr;
        if (case_error.isEmpty() && (auto_box == nullptr || edit == nullptr || label == nullptr)) {
            case_error = QStringLiteral("5E own-zoom widgets missing");
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::setCheckBox(
                auto_box, false, y_axis ? QStringLiteral("axisAutoRangeY") : QStringLiteral("axisAutoRangeX"));
        }
        if (case_error.isEmpty()) {
            case_error = commitAxisText(edit, QStringLiteral("5E"),
                                        y_axis ? QStringLiteral("axisYMin") : QStringLiteral("axisXMin"));
        }
        if (case_error.isEmpty() && label->text() != exponent_hint) {
            case_error = QStringLiteral("%1 shows '%2' after '5E'")
                             .arg(y_axis ? QStringLiteral("axisYRangeError") : QStringLiteral("axisRangeError"),
                                  label->text());
        }
        if (case_error.isEmpty()) {
            QTest::keyClick(edit, Qt::Key_Backtab);
            QApplication::processEvents();
        }
        if (case_error.isEmpty() && (edit == nullptr || !edit->hasFocus())) {
            edit->setFocus();
            QApplication::processEvents();
        }
        if (case_error.isEmpty() && (edit == nullptr || !edit->hasFocus())) {
            case_error = QStringLiteral("%1 lost focus before the own-axis zoom")
                             .arg(y_axis ? QStringLiteral("axisYMin") : QStringLiteral("axisXMin"));
        }
        if (case_error.isEmpty()) {
            case_error = y_axis ? nanovna::scenario::wheelZoomLogMagYAxis(*ui.window)
                                : nanovna::scenario::wheelZoomLogMag(*ui.window);
        }
        if (case_error.isEmpty() && label->text() != exponent_hint) {
            case_error = QStringLiteral("own-axis zoom cleared the 5E message, now '%1'").arg(label->text());
        }
        if (case_error.isEmpty() && edit->text() != QStringLiteral("5E")) {
            case_error = QStringLiteral("%1 shows '%2' after own-axis zoom, expected '5E'")
                             .arg(y_axis ? QStringLiteral("axisYMin") : QStringLiteral("axisXMin"), edit->text());
        }
        closeAndDestroy(ui.window);
        return case_error;
    };

    const auto keep_right_y_own_zoom = [&]() -> QString {
        AxisDialogUi ui;
        QString case_error = openAxisDialogUi(&ui, kAxisPaneLogMag, true);
        if (case_error.isEmpty()) {
            case_error = selectAxisTab(ui.dialog, 2, QStringLiteral("Right Y-Axis"));
        }
        auto *auto_right =
            ui.dialog != nullptr ? ui.dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY"))
                                 : nullptr;
        auto *ymin =
            ui.dialog != nullptr ? ui.dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMin")) : nullptr;
        auto *right_error =
            ui.dialog != nullptr ? ui.dialog->findChild<QLabel *>(QStringLiteral("axisRightYRangeError"))
                                 : nullptr;
        if (case_error.isEmpty() && (auto_right == nullptr || ymin == nullptr || right_error == nullptr)) {
            case_error = QStringLiteral("Right Y own-zoom widgets missing");
        }
        if (case_error.isEmpty() && auto_right->isChecked()) {
            case_error =
                nanovna::scenario::setCheckBox(auto_right, false, QStringLiteral("axisAutoRangeRightY"));
        }
        if (case_error.isEmpty()) {
            case_error = typeAxisText(ymin, QStringLiteral("5K"), QStringLiteral("axisRightYMin"));
        }
        if (case_error.isEmpty() && right_error->text() != kilo_hint) {
            case_error = QStringLiteral("axisRightYRangeError shows '%1' after Right Y '5K'")
                             .arg(right_error->text());
        }
        if (case_error.isEmpty() && (ymin == nullptr || !ymin->hasFocus())) {
            case_error = QStringLiteral("axisRightYMin lost focus before the Right Y zoom");
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::wheelZoomLogMagRightYAxis(*ui.window);
        }
        if (case_error.isEmpty() && right_error->text() != kilo_hint) {
            case_error = QStringLiteral("Right Y zoom cleared axisRightYRangeError, now '%1'")
                             .arg(right_error->text());
        }
        if (case_error.isEmpty() && ymin->text() != QStringLiteral("5K")) {
            case_error =
                QStringLiteral("axisRightYMin shows '%1' after Right Y zoom, expected '5K'").arg(ymin->text());
        }
        closeAndDestroy(ui.window);
        return case_error;
    };

    error = keep_y();
    if (error.isEmpty()) {
        error = keep_right_y();
    }
    if (error.isEmpty()) {
        error = keep_x_own_zoom();
    }
    if (error.isEmpty()) {
        error = keep_y_own_zoom();
    }
    if (error.isEmpty()) {
        error = keep_own_zoom_5e(false);
    }
    if (error.isEmpty()) {
        error = keep_own_zoom_5e(true);
    }
    if (error.isEmpty()) {
        error = keep_right_y_own_zoom();
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::markerFrequencyErrorClearsWhenMarkerRemoved()
{
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    auto *edit = window ? window->findChild<QLineEdit *>(QStringLiteral("markerFreq_M2")) : nullptr;
    auto *marker_error =
        window ? window->findChild<QLabel *>(QStringLiteral("markerFrequencyError")) : nullptr;
    auto *remove = window ? window->findChild<QPushButton *>(QStringLiteral("markerRemove")) : nullptr;
    if (error.isEmpty() && (edit == nullptr || marker_error == nullptr || remove == nullptr)) {
        error = QStringLiteral("marker removal widgets missing");
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = QStringLiteral("markerFreq_M2");
        request.text = QStringLiteral("5K");
        request.expected_visible = prefixVisibles(QStringLiteral("5K"));
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            error = commitTypedField(edit, TypingCommit::Tab, nullptr, QStringLiteral("markerFreq_M2"));
        }
    }
    if (error.isEmpty() && marker_error->text().isEmpty()) {
        error = QStringLiteral("markerFrequencyError stayed empty after M2 '5K'");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::clickWidget(remove, QStringLiteral("markerRemove"));
    }
    if (error.isEmpty() && !marker_error->text().isEmpty()) {
        error = QStringLiteral("markerFrequencyError still shows '%1' after Remove")
                    .arg(marker_error->text());
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisRightYRejectsUppercaseK()
{
    const QString kilo_hint =
        QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo");
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        error = setLogMagOverlay(*window, OverlaySignal::S11Swr, OverlayAxis::RightY);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 2, QStringLiteral("Right Y-Axis"));
    }
    auto *auto_right =
        dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY"))
                          : nullptr;
    auto *ymin =
        dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMin")) : nullptr;
    auto *right_error =
        dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRightYRangeError"))
                          : nullptr;
    if (error.isEmpty() && (auto_right == nullptr || ymin == nullptr || right_error == nullptr)) {
        error = QStringLiteral("Right Y editors missing");
    }
    if (error.isEmpty() && auto_right->isChecked()) {
        error = nanovna::scenario::setCheckBox(auto_right, false, QStringLiteral("axisAutoRangeRightY"));
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = ymin;
        request.field.name = QStringLiteral("axisRightYMin");
        request.text = QStringLiteral("5K");
        request.expected_visible = prefixVisibles(QStringLiteral("5K"));
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            error = commitTypedField(ymin, TypingCommit::Tab, nullptr, QStringLiteral("axisRightYMin"));
        }
    }
    if (error.isEmpty() && right_error->text() != kilo_hint) {
        error = QStringLiteral("axisRightYRangeError shows '%1' after Right Y '5K'")
                    .arg(right_error->text());
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisYErrorClearsOnValidEditAndAutoRange()
{
    const QString kilo_hint =
        QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo");
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    }
    auto *auto_y = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"))
                                     : nullptr;
    auto *ymin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin")) : nullptr;
    auto *y_error =
        dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisYRangeError")) : nullptr;
    if (error.isEmpty() && (auto_y == nullptr || ymin == nullptr || y_error == nullptr)) {
        error = QStringLiteral("Y error widgets missing");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_y, false, QStringLiteral("axisAutoRangeY"));
    }
    const auto type_y = [&](const QString &text) -> QString {
        TypingRequest request;
        request.field.widget = ymin;
        request.field.name = QStringLiteral("axisYMin");
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        QString typed = typeOneKeyAtATime(request);
        if (!typed.isEmpty()) {
            return typed;
        }
        return commitTypedField(ymin, TypingCommit::Tab, nullptr, QStringLiteral("axisYMin"));
    };
    if (error.isEmpty()) {
        error = type_y(QStringLiteral("5K"));
    }
    if (error.isEmpty() && y_error->text() != kilo_hint) {
        error = QStringLiteral("axisYRangeError shows '%1' after Y '5K'").arg(y_error->text());
    }
    if (error.isEmpty()) {
        error = type_y(QStringLiteral("-12"));
    }
    if (error.isEmpty() && !y_error->text().isEmpty()) {
        error = QStringLiteral("axisYRangeError still shows '%1' after a valid Y edit")
                    .arg(y_error->text());
    }
    if (error.isEmpty()) {
        error = type_y(QStringLiteral("5K"));
    }
    if (error.isEmpty() && y_error->text() != kilo_hint) {
        error = QStringLiteral("axisYRangeError shows '%1' after the second Y '5K'")
                    .arg(y_error->text());
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_y, true, QStringLiteral("axisAutoRangeY"));
    }
    if (error.isEmpty() && !y_error->text().isEmpty()) {
        error = QStringLiteral("axisYRangeError still shows '%1' after Y Auto Range")
                    .arg(y_error->text());
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisRightYErrorClearsOnValidEditAndAutoRange()
{
    const QString kilo_hint =
        QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo");
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        error = setLogMagOverlay(*window, OverlaySignal::S11Swr, OverlayAxis::RightY);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 2, QStringLiteral("Right Y-Axis"));
    }
    auto *auto_right =
        dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY"))
                          : nullptr;
    auto *ymin =
        dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMin")) : nullptr;
    auto *right_error =
        dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRightYRangeError"))
                          : nullptr;
    if (error.isEmpty() && (auto_right == nullptr || ymin == nullptr || right_error == nullptr)) {
        error = QStringLiteral("Right Y error widgets missing");
    }
    if (error.isEmpty() && auto_right->isChecked()) {
        error = nanovna::scenario::setCheckBox(auto_right, false, QStringLiteral("axisAutoRangeRightY"));
    }
    const auto type_right = [&](const QString &text) -> QString {
        TypingRequest request;
        request.field.widget = ymin;
        request.field.name = QStringLiteral("axisRightYMin");
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        QString typed = typeOneKeyAtATime(request);
        if (!typed.isEmpty()) {
            return typed;
        }
        return commitTypedField(ymin, TypingCommit::Tab, nullptr, QStringLiteral("axisRightYMin"));
    };
    if (error.isEmpty()) {
        error = type_right(QStringLiteral("5K"));
    }
    if (error.isEmpty() && right_error->text() != kilo_hint) {
        error = QStringLiteral("axisRightYRangeError shows '%1' after Right Y '5K'")
                    .arg(right_error->text());
    }
    if (error.isEmpty()) {
        error = type_right(QStringLiteral("1.1"));
    }
    if (error.isEmpty() && !right_error->text().isEmpty()) {
        error = QStringLiteral("axisRightYRangeError still shows '%1' after a valid Right Y edit")
                    .arg(right_error->text());
    }
    if (error.isEmpty()) {
        error = type_right(QStringLiteral("5K"));
    }
    if (error.isEmpty() && right_error->text() != kilo_hint) {
        error = QStringLiteral("axisRightYRangeError shows '%1' after the second Right Y '5K'")
                    .arg(right_error->text());
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_right, true, QStringLiteral("axisAutoRangeRightY"));
    }
    if (error.isEmpty() && !right_error->text().isEmpty()) {
        error = QStringLiteral("axisRightYRangeError still shows '%1' after Right Y Auto Range")
                    .arg(right_error->text());
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisYRejectedEditKeepsZoom()
{
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    }
    auto *auto_y = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"))
                                     : nullptr;
    auto *ymin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin")) : nullptr;
    if (error.isEmpty() && (chart == nullptr || auto_y == nullptr || ymin == nullptr)) {
        error = QStringLiteral("Axis Settings Y zoom editors missing");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_y, false, QStringLiteral("axisAutoRangeY"));
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = ymin;
        request.field.name = QStringLiteral("axisYMin");
        request.text = QStringLiteral("-12");
        request.expected_visible = prefixVisibles(QStringLiteral("-12"));
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
    }
    const double before_zoom_min = chart != nullptr ? chart->viewport().yMin() : 0.0;
    const double before_zoom_max = chart != nullptr ? chart->viewport().yMax() : 0.0;
    if (error.isEmpty()) {
        error = nanovna::scenario::wheelZoomLogMagYAxis(*window);
    }
    const double zoom_min = chart != nullptr ? chart->viewport().yMin() : 0.0;
    const double zoom_max = chart != nullptr ? chart->viewport().yMax() : 0.0;
    if (error.isEmpty() && zoom_min == before_zoom_min && zoom_max == before_zoom_max) {
        error = QStringLiteral("wheel zoom did not change the Y limits");
    }
    if (error.isEmpty() && ymin != nullptr && !ymin->hasFocus()) {
        ymin->setFocus();
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = ymin;
        request.field.name = QStringLiteral("axisYMin");
        request.text = QStringLiteral("5K");
        request.expected_visible = prefixVisibles(QStringLiteral("5K"));
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
    }
    if (error.isEmpty()
        && (chart->viewport().yMin() != zoom_min || chart->viewport().yMax() != zoom_max)) {
        error = QStringLiteral("rejected Y '5K' restored %1 .. %2, expected the zoomed %3 .. %4")
                    .arg(chart->viewport().yMin(), 0, 'g', 17)
                    .arg(chart->viewport().yMax(), 0, 'g', 17)
                    .arg(zoom_min, 0, 'g', 17)
                    .arg(zoom_max, 0, 'g', 17);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisRightYRejectedEditKeepsZoom()
{
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        error = setLogMagOverlay(*window, OverlaySignal::S11Swr, OverlayAxis::RightY);
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 2, QStringLiteral("Right Y-Axis"));
    }
    auto *auto_right =
        dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY"))
                          : nullptr;
    auto *ymin =
        dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMin")) : nullptr;
    if (error.isEmpty() && (chart == nullptr || auto_right == nullptr || ymin == nullptr)) {
        error = QStringLiteral("Axis Settings Right Y zoom editors missing");
    }
    if (error.isEmpty() && auto_right->isChecked()) {
        error = nanovna::scenario::setCheckBox(auto_right, false, QStringLiteral("axisAutoRangeRightY"));
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = ymin;
        request.field.name = QStringLiteral("axisRightYMin");
        request.text = QStringLiteral("1.1");
        request.expected_visible = prefixVisibles(QStringLiteral("1.1"));
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
    }
    const double before_zoom_min = chart != nullptr ? chart->viewport().rightYMin() : 0.0;
    const double before_zoom_max = chart != nullptr ? chart->viewport().rightYMax() : 0.0;
    if (error.isEmpty()) {
        error = nanovna::scenario::wheelZoomLogMagRightYAxis(*window);
    }
    const double zoom_min = chart != nullptr ? chart->viewport().rightYMin() : 0.0;
    const double zoom_max = chart != nullptr ? chart->viewport().rightYMax() : 0.0;
    if (error.isEmpty() && zoom_min == before_zoom_min && zoom_max == before_zoom_max) {
        error = QStringLiteral("wheel zoom did not change the Right Y limits");
    }
    if (error.isEmpty() && ymin != nullptr && !ymin->hasFocus()) {
        ymin->setFocus();
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = ymin;
        request.field.name = QStringLiteral("axisRightYMin");
        request.text = QStringLiteral("5K");
        request.expected_visible = prefixVisibles(QStringLiteral("5K"));
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
    }
    if (error.isEmpty()
        && (chart->viewport().rightYMin() != zoom_min || chart->viewport().rightYMax() != zoom_max)) {
        error = QStringLiteral("rejected Right Y '5K' restored %1 .. %2, expected the zoomed %3 .. %4")
                    .arg(chart->viewport().rightYMin(), 0, 'g', 17)
                    .arg(chart->viewport().rightYMax(), 0, 'g', 17)
                    .arg(zoom_min, 0, 'g', 17)
                    .arg(zoom_max, 0, 'g', 17);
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
        if (error.isEmpty() && !controller->rawS11().empty()) {
            error = QStringLiteral("Replay sweep already had %1 live points before start")
                        .arg(controller->rawS11().size());
        }
        if (error.isEmpty()) {
            controller->startSweep();
            if (!QTest::qWaitFor([&]() { return finished.count() > 0 && !controller->isSweeping(); }, 5000)) {
                error = QStringLiteral("ReplayVNA sweep did not finish");
            }
        }
        if (error.isEmpty() && controller->rawS11().size() != 101) {
            error = QStringLiteral("Replay sweep reached %1 live points, expected 101")
                        .arg(controller->rawS11().size());
        }
        if (error.isEmpty() && !controller->hasCompletedRawSweep()) {
            error = QStringLiteral("Replay sweep did not complete");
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

void TestTypingScenarios::axisRejectedOkShowsReasonAndSwitchesTab()
{
    const QString general = QStringLiteral("Enter valid numbers with Minimum below Maximum");
    const QString kilo_hint =
        QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo");
    QString error;

    const auto commit_field = [&](QLineEdit *edit, const QString &text, const QString &name) -> QString {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = name;
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        QString typed = typeOneKeyAtATime(request);
        if (!typed.isEmpty()) {
            return typed;
        }
        return commitTypedField(edit, TypingCommit::Tab, nullptr, name);
    };
    const auto type_field = [&](QLineEdit *edit, const QString &text, const QString &name) -> QString {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = name;
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        return typeOneKeyAtATime(request);
    };
    const auto click_ok = [&](AxisSettingsDialog *dialog) -> QString {
        auto *ok = dialog != nullptr ? dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsOk"))
                                     : nullptr;
        return nanovna::scenario::clickWidget(ok, QStringLiteral("axisSettingsOk"));
    };

    const auto inverted_x = [&](const QString &typed) -> QString {
        QString case_error;
        auto window = makeScenarioWindow();
        auto *controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            case_error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        if (case_error.isEmpty()) {
            case_error = openAxisSettingsFromView(*window);
        }
        auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
        auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
        auto *auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                         : nullptr;
        auto *xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
        auto *xmax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
        auto *range_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRangeError")) : nullptr;
        if (case_error.isEmpty()
            && (chart == nullptr || auto_x == nullptr || xmin == nullptr || xmax == nullptr
                || range_error == nullptr)) {
            case_error = QStringLiteral("X inverted-limit widgets missing");
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
        }
        if (case_error.isEmpty()) {
            case_error = commit_field(xmax, QStringLiteral("40M"), QStringLiteral("axisXMax"));
        }
        if (case_error.isEmpty()) {
            case_error = commit_field(xmin, QStringLiteral("-20M"), QStringLiteral("axisXMin"));
        }
        if (case_error.isEmpty()) {
            case_error = type_field(xmin, typed, QStringLiteral("axisXMin"));
        }
        if (case_error.isEmpty()) {
            case_error = click_ok(dialog);
        }
        if (case_error.isEmpty() && (dialog == nullptr || !dialog->isVisible())) {
            case_error = QStringLiteral("Axis Settings closed after OK rejected X '%1'").arg(typed);
        }
        if (case_error.isEmpty() && range_error->text() != general) {
            case_error = QStringLiteral("axisRangeError shows '%1' after X '%2', expected the general reason")
                             .arg(range_error->text(), typed);
        }
        if (case_error.isEmpty() && (range_error == nullptr || !range_error->isVisible())) {
            case_error = QStringLiteral("axisRangeError was not visible after X '%1'").arg(typed);
        }
        if (case_error.isEmpty() && xmin->text() == typed) {
            case_error = QStringLiteral("axisXMin still shows '%1' after OK rejected it").arg(typed);
        }
        if (case_error.isEmpty() && chart->viewport().xMin() != -2.0e7) {
            case_error = QStringLiteral("OK committed %1 Hz after X '%2', expected -20000000")
                             .arg(chart->viewport().xMin(), 0, 'g', 17)
                             .arg(typed);
        }
        closeAndDestroy(window);
        return case_error;
    };

    const auto inverted_y = [&](const QString &typed) -> QString {
        QString case_error;
        auto window = makeScenarioWindow();
        auto *controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            case_error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        if (case_error.isEmpty()) {
            case_error = openAxisSettingsFromView(*window);
        }
        auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
        auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
        if (case_error.isEmpty()) {
            case_error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
        }
        auto *auto_y = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"))
                                         : nullptr;
        auto *ymin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin")) : nullptr;
        auto *ymax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMax")) : nullptr;
        auto *y_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisYRangeError")) : nullptr;
        if (case_error.isEmpty()
            && (chart == nullptr || auto_y == nullptr || ymin == nullptr || ymax == nullptr
                || y_error == nullptr)) {
            case_error = QStringLiteral("Y inverted-limit widgets missing");
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::setCheckBox(auto_y, false, QStringLiteral("axisAutoRangeY"));
        }
        if (case_error.isEmpty()) {
            case_error = commit_field(ymax, QStringLiteral("12.5"), QStringLiteral("axisYMax"));
        }
        if (case_error.isEmpty()) {
            case_error = commit_field(ymin, QStringLiteral("-40"), QStringLiteral("axisYMin"));
        }
        const double ymin_before = chart != nullptr ? chart->viewport().yMin() : 0.0;
        if (case_error.isEmpty()) {
            case_error = type_field(ymin, typed, QStringLiteral("axisYMin"));
        }
        if (case_error.isEmpty()) {
            case_error = click_ok(dialog);
        }
        if (case_error.isEmpty() && (dialog == nullptr || !dialog->isVisible())) {
            case_error = QStringLiteral("Axis Settings closed after OK rejected Y '%1'").arg(typed);
        }
        if (case_error.isEmpty() && y_error->text() != general) {
            case_error = QStringLiteral("axisYRangeError shows '%1' after Y '%2', expected the general reason")
                             .arg(y_error->text(), typed);
        }
        if (case_error.isEmpty() && (y_error == nullptr || !y_error->isVisible())) {
            case_error = QStringLiteral("axisYRangeError was not visible after Y '%1'").arg(typed);
        }
        if (case_error.isEmpty() && ymin->text() == typed) {
            case_error = QStringLiteral("axisYMin still shows '%1' after OK rejected it").arg(typed);
        }
        if (case_error.isEmpty() && chart->viewport().yMin() != ymin_before) {
            case_error = QStringLiteral("OK committed %1 after Y '%2', expected %3")
                             .arg(chart->viewport().yMin(), 0, 'g', 17)
                             .arg(typed)
                             .arg(ymin_before, 0, 'g', 17);
        }
        closeAndDestroy(window);
        return case_error;
    };

    const auto hidden_y_from_x = [&]() -> QString {
        QString case_error;
        auto window = makeScenarioWindow();
        auto *controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            case_error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        if (case_error.isEmpty()) {
            case_error = openAxisSettingsFromView(*window);
        }
        auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
        if (case_error.isEmpty()) {
            case_error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
        }
        auto *auto_y = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"))
                                         : nullptr;
        auto *ymin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin")) : nullptr;
        auto *y_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisYRangeError")) : nullptr;
        if (case_error.isEmpty() && (auto_y == nullptr || ymin == nullptr || y_error == nullptr)) {
            case_error = QStringLiteral("hidden Y-tab widgets missing");
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::setCheckBox(auto_y, false, QStringLiteral("axisAutoRangeY"));
        }
        if (case_error.isEmpty()) {
            case_error = type_field(ymin, QStringLiteral("5K"), QStringLiteral("axisYMin"));
        }
        if (case_error.isEmpty()) {
            case_error = selectAxisTab(dialog, 0, QStringLiteral("X-Axis"));
        }
        if (case_error.isEmpty()) {
            case_error = click_ok(dialog);
        }
        if (case_error.isEmpty() && (dialog == nullptr || !dialog->isVisible())) {
            case_error = QStringLiteral("Axis Settings closed after OK rejected hidden Y '5K'");
        }
        if (case_error.isEmpty() && dialog->currentTab() != 1) {
            case_error = QStringLiteral("OK left tab %1 after hidden Y '5K', expected Y-Axis")
                             .arg(dialog->currentTab());
        }
        if (case_error.isEmpty() && y_error->text() != kilo_hint) {
            case_error = QStringLiteral("axisYRangeError shows '%1' after hidden Y '5K'")
                             .arg(y_error->text());
        }
        if (case_error.isEmpty() && (y_error == nullptr || !y_error->isVisible())) {
            case_error = QStringLiteral("axisYRangeError was not visible after hidden Y '5K'");
        }
        closeAndDestroy(window);
        return case_error;
    };

    const auto hidden_x_from_style = [&]() -> QString {
        QString case_error;
        auto window = makeScenarioWindow();
        auto *controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            case_error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        if (case_error.isEmpty()) {
            case_error = openAxisSettingsFromView(*window);
        }
        auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
        auto *auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                         : nullptr;
        auto *xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
        auto *range_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRangeError")) : nullptr;
        if (case_error.isEmpty() && (auto_x == nullptr || xmin == nullptr || range_error == nullptr)) {
            case_error = QStringLiteral("hidden X-tab widgets missing");
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
        }
        if (case_error.isEmpty()) {
            case_error = type_field(xmin, QStringLiteral("5K"), QStringLiteral("axisXMin"));
        }
        if (case_error.isEmpty()) {
            case_error = selectAxisTab(dialog, 3, QStringLiteral("Style / Ticks"));
        }
        if (case_error.isEmpty()) {
            case_error = click_ok(dialog);
        }
        if (case_error.isEmpty() && (dialog == nullptr || !dialog->isVisible())) {
            case_error = QStringLiteral("Axis Settings closed after OK rejected hidden X '5K'");
        }
        if (case_error.isEmpty() && dialog->currentTab() != 0) {
            case_error = QStringLiteral("OK left tab %1 after hidden X '5K', expected X-Axis")
                             .arg(dialog->currentTab());
        }
        if (case_error.isEmpty() && range_error->text() != kilo_hint) {
            case_error = QStringLiteral("axisRangeError shows '%1' after hidden X '5K'")
                             .arg(range_error->text());
        }
        if (case_error.isEmpty() && (range_error == nullptr || !range_error->isVisible())) {
            case_error = QStringLiteral("axisRangeError was not visible after hidden X '5K'");
        }
        closeAndDestroy(window);
        return case_error;
    };

    error = inverted_x(QStringLiteral("50M"));
    if (error.isEmpty()) {
        error = inverted_x(QStringLiteral("40M"));
    }
    if (error.isEmpty()) {
        error = inverted_x(QStringLiteral("abc"));
    }
    if (error.isEmpty()) {
        error = inverted_y(QStringLiteral("500"));
    }
    if (error.isEmpty()) {
        error = inverted_y(QStringLiteral("5x"));
    }
    if (error.isEmpty()) {
        error = hidden_y_from_x();
    }
    if (error.isEmpty()) {
        error = hidden_x_from_style();
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisRejectedOkKeepsYRightYAndCancelRestores()
{
    const QString kilo_hint =
        QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo");
    QString error;

    const auto type_field = [&](QLineEdit *edit, const QString &text, const QString &name) -> QString {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = name;
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        return typeOneKeyAtATime(request);
    };

    const auto reject_y_ok = [&]() -> QString {
        QString case_error;
        auto window = makeScenarioWindow();
        auto *controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            case_error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        if (case_error.isEmpty()) {
            case_error = openAxisSettingsFromView(*window);
        }
        auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
        auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
        if (case_error.isEmpty()) {
            case_error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
        }
        auto *auto_y = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"))
                                         : nullptr;
        auto *ymin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin")) : nullptr;
        auto *y_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisYRangeError")) : nullptr;
        if (case_error.isEmpty()
            && (chart == nullptr || auto_y == nullptr || ymin == nullptr || y_error == nullptr)) {
            case_error = QStringLiteral("Y rejected-OK widgets missing");
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::setCheckBox(auto_y, false, QStringLiteral("axisAutoRangeY"));
        }
        const double ymin_before = chart != nullptr ? chart->viewport().yMin() : 0.0;
        if (case_error.isEmpty()) {
            case_error = type_field(ymin, QStringLiteral("5K"), QStringLiteral("axisYMin"));
        }
        if (case_error.isEmpty()) {
            auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsOk"));
            case_error = nanovna::scenario::clickWidget(ok, QStringLiteral("axisSettingsOk"));
        }
        if (case_error.isEmpty() && (dialog == nullptr || !dialog->isVisible())) {
            case_error = QStringLiteral("Axis Settings closed after OK rejected Y '5K'");
        }
        if (case_error.isEmpty() && y_error->text() != kilo_hint) {
            case_error = QStringLiteral("axisYRangeError shows '%1' after Y OK '5K'").arg(y_error->text());
        }
        if (case_error.isEmpty() && ymin->text() == QStringLiteral("5K")) {
            case_error = QStringLiteral("axisYMin still shows '5K' after OK rejected it");
        }
        if (case_error.isEmpty() && chart->viewport().yMin() != ymin_before) {
            case_error = QStringLiteral("Y OK committed %1 after '5K', expected %2")
                             .arg(chart->viewport().yMin(), 0, 'g', 17)
                             .arg(ymin_before, 0, 'g', 17);
        }
        closeAndDestroy(window);
        return case_error;
    };

    const auto reject_right_y_ok = [&]() -> QString {
        QString case_error;
        auto window = makeScenarioWindow();
        auto *controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            case_error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        if (case_error.isEmpty()) {
            case_error = setLogMagOverlay(*window, OverlaySignal::S11Swr, OverlayAxis::RightY);
        }
        if (case_error.isEmpty()) {
            case_error = openAxisSettingsFromView(*window);
        }
        auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
        auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
        if (case_error.isEmpty()) {
            case_error = selectAxisTab(dialog, 2, QStringLiteral("Right Y-Axis"));
        }
        auto *auto_right =
            dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY"))
                              : nullptr;
        auto *ymin =
            dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMin")) : nullptr;
        auto *right_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRightYRangeError"))
                              : nullptr;
        if (case_error.isEmpty()
            && (chart == nullptr || auto_right == nullptr || ymin == nullptr || right_error == nullptr)) {
            case_error = QStringLiteral("Right Y rejected-OK widgets missing");
        }
        if (case_error.isEmpty() && auto_right->isChecked()) {
            case_error =
                nanovna::scenario::setCheckBox(auto_right, false, QStringLiteral("axisAutoRangeRightY"));
        }
        const double ymin_before = chart != nullptr ? chart->viewport().rightYMin() : 0.0;
        if (case_error.isEmpty()) {
            case_error = type_field(ymin, QStringLiteral("5K"), QStringLiteral("axisRightYMin"));
        }
        if (case_error.isEmpty()) {
            auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsOk"));
            case_error = nanovna::scenario::clickWidget(ok, QStringLiteral("axisSettingsOk"));
        }
        if (case_error.isEmpty() && (dialog == nullptr || !dialog->isVisible())) {
            case_error = QStringLiteral("Axis Settings closed after OK rejected Right Y '5K'");
        }
        if (case_error.isEmpty() && right_error->text() != kilo_hint) {
            case_error = QStringLiteral("axisRightYRangeError shows '%1' after Right Y OK '5K'")
                             .arg(right_error->text());
        }
        if (case_error.isEmpty() && ymin->text() == QStringLiteral("5K")) {
            case_error = QStringLiteral("axisRightYMin still shows '5K' after OK rejected it");
        }
        if (case_error.isEmpty() && chart->viewport().rightYMin() != ymin_before) {
            case_error = QStringLiteral("Right Y OK committed %1 after '5K', expected %2")
                             .arg(chart->viewport().rightYMin(), 0, 'g', 17)
                             .arg(ymin_before, 0, 'g', 17);
        }
        closeAndDestroy(window);
        return case_error;
    };

    const auto cancel_after_reject = [&](nanovna::scenario::AxisSettingsClosePath path,
                                         const QString &path_name) -> QString {
        QString case_error;
        auto window = makeScenarioWindow();
        auto *controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            case_error = QStringLiteral("VnaController missing");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        if (case_error.isEmpty()) {
            case_error = openAxisSettingsFromView(*window);
        }
        auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
        auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
        auto *auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                         : nullptr;
        auto *xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
        auto *font =
            dialog != nullptr ? dialog->findChild<QDoubleSpinBox *>(QStringLiteral("axisFontSizePt"))
                              : nullptr;
        if (case_error.isEmpty()
            && (chart == nullptr || auto_x == nullptr || xmin == nullptr || font == nullptr
                || window == nullptr)) {
            case_error = QStringLiteral("Cancel-after-reject widgets missing");
        }
        const double x_min_before = chart != nullptr ? chart->viewport().xMin() : 0.0;
        const double x_max_before = chart != nullptr ? chart->viewport().xMax() : 0.0;
        const bool auto_x_before = chart != nullptr && chart->viewport().autoRangeX();
        const nanovna::AxisStyleSettings style_before =
            window ? window->currentAxisStyle() : nanovna::AxisStyleSettings{};
        QSettings settings;
        const nanovna::AxisStyleSettings saved_before = nanovna::loadAxisStyleSettings(settings);
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
        }
        if (case_error.isEmpty()) {
            font->setValue(12.5);
            QApplication::processEvents();
        }
        if (case_error.isEmpty()) {
            case_error = type_field(xmin, QStringLiteral("5K"), QStringLiteral("axisXMin"));
        }
        if (case_error.isEmpty()) {
            auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsOk"));
            case_error = nanovna::scenario::clickWidget(ok, QStringLiteral("axisSettingsOk"));
        }
        if (case_error.isEmpty() && (dialog == nullptr || !dialog->isVisible())) {
            case_error = QStringLiteral("Axis Settings closed after OK rejected '5K' before %1")
                             .arg(path_name);
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::closeAxisSettingsDialog(dialog, path);
        }
        if (case_error.isEmpty()
            && (chart->viewport().xMin() != x_min_before || chart->viewport().xMax() != x_max_before
                || chart->viewport().autoRangeX() != auto_x_before)) {
            case_error = QStringLiteral("%1 after rejected OK left X %2..%3 auto=%4, expected %5..%6 auto=%7")
                             .arg(path_name)
                             .arg(chart->viewport().xMin(), 0, 'g', 17)
                             .arg(chart->viewport().xMax(), 0, 'g', 17)
                             .arg(chart->viewport().autoRangeX())
                             .arg(x_min_before, 0, 'g', 17)
                             .arg(x_max_before, 0, 'g', 17)
                             .arg(auto_x_before);
        }
        if (case_error.isEmpty() && window->currentAxisStyle().axisFontSizePt != style_before.axisFontSizePt) {
            case_error = QStringLiteral("%1 after rejected OK left font %2, expected %3")
                             .arg(path_name)
                             .arg(window->currentAxisStyle().axisFontSizePt)
                             .arg(style_before.axisFontSizePt);
        }
        settings.sync();
        const nanovna::AxisStyleSettings saved_after = nanovna::loadAxisStyleSettings(settings);
        if (case_error.isEmpty() && saved_after.axisFontSizePt != saved_before.axisFontSizePt) {
            case_error = QStringLiteral("%1 after rejected OK saved font %2, expected %3")
                             .arg(path_name)
                             .arg(saved_after.axisFontSizePt)
                             .arg(saved_before.axisFontSizePt);
        }
        closeAndDestroy(window);
        return case_error;
    };

    error = reject_y_ok();
    if (error.isEmpty()) {
        error = reject_right_y_ok();
    }
    if (error.isEmpty()) {
        error = cancel_after_reject(nanovna::scenario::AxisSettingsClosePath::CancelButton,
                                    QStringLiteral("Cancel"));
    }
    if (error.isEmpty()) {
        error = cancel_after_reject(nanovna::scenario::AxisSettingsClosePath::Escape,
                                    QStringLiteral("Escape"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisYRejectsTrailingExponentOnCommit()
{
    const QString exponent_hint =
        QStringLiteral("'E' is not a recognized prefix; use k, M, G, or m");
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    auto *chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
    if (error.isEmpty()) {
        error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    }
    auto *auto_y = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"))
                                     : nullptr;
    auto *ymin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin")) : nullptr;
    auto *ymax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisYMax")) : nullptr;
    auto *y_error =
        dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisYRangeError")) : nullptr;
    if (error.isEmpty()
        && (chart == nullptr || auto_y == nullptr || ymin == nullptr || ymax == nullptr
            || y_error == nullptr)) {
        error = QStringLiteral("Y exponent editors missing");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_y, false, QStringLiteral("axisAutoRangeY"));
    }
    const auto commit_y = [&](QLineEdit *edit, const QString &text, const QString &name) -> QString {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = name;
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        QString typed = typeOneKeyAtATime(request);
        if (!typed.isEmpty()) {
            return typed;
        }
        return commitTypedField(edit, TypingCommit::Tab, nullptr, name);
    };
    if (error.isEmpty()) {
        error = commit_y(ymax, QStringLiteral("2000"), QStringLiteral("axisYMax"));
    }
    if (error.isEmpty()) {
        error = commit_y(ymin, QStringLiteral("-40"), QStringLiteral("axisYMin"));
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = ymin;
        request.field.name = QStringLiteral("axisYMin");
        request.text = QStringLiteral("5E");
        request.expected_visible = prefixVisibles(QStringLiteral("5E"));
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
    }
    if (error.isEmpty() && !y_error->text().isEmpty()) {
        error = QStringLiteral("axisYRangeError shows '%1' while Y '5E' is still being typed")
                    .arg(y_error->text());
    }
    if (error.isEmpty()) {
        auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsOk"));
        error = nanovna::scenario::clickWidget(ok, QStringLiteral("axisSettingsOk"));
    }
    if (error.isEmpty() && (dialog == nullptr || !dialog->isVisible())) {
        error = QStringLiteral("Axis Settings closed after OK rejected Y '5E'");
    }
    if (error.isEmpty() && y_error->text() != exponent_hint) {
        error = QStringLiteral("axisYRangeError shows '%1' after Y OK on '5E', expected the E hint")
                    .arg(y_error->text());
    }
    if (error.isEmpty() && ymin->text() == QStringLiteral("5E")) {
        error = QStringLiteral("axisYMin still shows '5E' after OK rejected it");
    }
    if (error.isEmpty() && chart->viewport().yMin() != -40.0) {
        error = QStringLiteral("Y OK committed %1 after '5E', expected -40")
                    .arg(chart->viewport().yMin(), 0, 'g', 17);
    }
    if (error.isEmpty()) {
        error = commit_y(ymin, QStringLiteral("1e3"), QStringLiteral("axisYMin"));
    }
    if (error.isEmpty() && chart->viewport().yMin() != 1.0e3) {
        error = QStringLiteral("axisYMin committed %1 for '1e3', expected 1000")
                    .arg(chart->viewport().yMin(), 0, 'g', 17);
    }
    if (error.isEmpty()) {
        error = commit_y(ymin, QStringLiteral("1E-3"), QStringLiteral("axisYMin"));
    }
    if (error.isEmpty() && chart->viewport().yMin() != 1.0e-3) {
        error = QStringLiteral("axisYMin committed %1 for '1E-3', expected 0.001")
                    .arg(chart->viewport().yMin(), 0, 'g', 17);
    }
    closeAndDestroy(window);
    if (error.isEmpty()) {
        window = makeScenarioWindow();
        controller = window ? controllerOf(*window) : nullptr;
        if (controller == nullptr) {
            error = QStringLiteral("VnaController missing for Right Y '5E'");
        } else {
            controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
            QApplication::processEvents();
        }
        if (error.isEmpty()) {
            error = setLogMagOverlay(*window, OverlaySignal::S11Swr, OverlayAxis::RightY);
        }
        if (error.isEmpty()) {
            error = openAxisSettingsFromView(*window);
        }
        dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
        chart = window ? window->chartPane(kAxisPaneLogMag) : nullptr;
        if (error.isEmpty()) {
            error = selectAxisTab(dialog, 2, QStringLiteral("Right Y-Axis"));
        }
        auto *auto_right =
            dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY"))
                              : nullptr;
        auto *right_min =
            dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMin")) : nullptr;
        auto *right_error =
            dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRightYRangeError"))
                              : nullptr;
        if (error.isEmpty()
            && (chart == nullptr || auto_right == nullptr || right_min == nullptr
                || right_error == nullptr)) {
            error = QStringLiteral("Right Y exponent editors missing");
        }
        if (error.isEmpty() && auto_right->isChecked()) {
            error = nanovna::scenario::setCheckBox(auto_right, false, QStringLiteral("axisAutoRangeRightY"));
        }
        const double right_before = chart != nullptr ? chart->viewport().rightYMin() : 0.0;
        if (error.isEmpty()) {
            TypingRequest request;
            request.field.widget = right_min;
            request.field.name = QStringLiteral("axisRightYMin");
            request.text = QStringLiteral("5E");
            request.expected_visible = prefixVisibles(QStringLiteral("5E"));
            request.require_committed_unchanged = false;
            error = typeOneKeyAtATime(request);
        }
        if (error.isEmpty()) {
            auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsOk"));
            error = nanovna::scenario::clickWidget(ok, QStringLiteral("axisSettingsOk"));
        }
        if (error.isEmpty() && (dialog == nullptr || !dialog->isVisible())) {
            error = QStringLiteral("Axis Settings closed after OK rejected Right Y '5E'");
        }
        if (error.isEmpty() && right_error->text() != exponent_hint) {
            error = QStringLiteral("axisRightYRangeError shows '%1' after Right Y OK on '5E'")
                        .arg(right_error->text());
        }
        if (error.isEmpty() && chart->viewport().rightYMin() != right_before) {
            error = QStringLiteral("Right Y OK committed %1 after '5E', expected %2")
                        .arg(chart->viewport().rightYMin(), 0, 'g', 17)
                        .arg(right_before, 0, 'g', 17);
        }
        closeAndDestroy(window);
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisSiblingEditClearsStalePrefixError()
{
    const QString kilo_hint =
        QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo");
    QString error;
    auto window = makeScenarioWindow();
    auto *controller = window ? controllerOf(*window) : nullptr;
    if (controller == nullptr) {
        error = QStringLiteral("VnaController missing");
    } else {
        controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
        QApplication::processEvents();
    }
    if (error.isEmpty()) {
        error = openAxisSettingsFromView(*window);
    }
    auto *dialog = window ? window->findChild<AxisSettingsDialog *>() : nullptr;
    auto *auto_x = dialog != nullptr ? dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                     : nullptr;
    auto *xmin = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
    auto *xmax = dialog != nullptr ? dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
    auto *range_error =
        dialog != nullptr ? dialog->findChild<QLabel *>(QStringLiteral("axisRangeError")) : nullptr;
    if (error.isEmpty()
        && (auto_x == nullptr || xmin == nullptr || xmax == nullptr || range_error == nullptr)) {
        error = QStringLiteral("sibling-edit widgets missing");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
    }
    const auto commit_x = [&](QLineEdit *edit, const QString &text, const QString &name) -> QString {
        TypingRequest request;
        request.field.widget = edit;
        request.field.name = name;
        request.text = text;
        request.expected_visible = prefixVisibles(text);
        request.require_committed_unchanged = false;
        QString typed = typeOneKeyAtATime(request);
        if (!typed.isEmpty()) {
            return typed;
        }
        return commitTypedField(edit, TypingCommit::Tab, nullptr, name);
    };
    if (error.isEmpty()) {
        error = commit_x(xmax, QStringLiteral("40M"), QStringLiteral("axisXMax"));
    }
    if (error.isEmpty()) {
        error = commit_x(xmin, QStringLiteral("-20M"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = xmin;
        request.field.name = QStringLiteral("axisXMin");
        request.text = QStringLiteral("5K");
        request.expected_visible = prefixVisibles(QStringLiteral("5K"));
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
        if (error.isEmpty()) {
            error = commitTypedField(xmin, TypingCommit::Tab, nullptr, QStringLiteral("axisXMin"));
        }
    }
    if (error.isEmpty() && range_error->text() != kilo_hint) {
        error = QStringLiteral("axisRangeError shows '%1' after X '5K'").arg(range_error->text());
    }
    if (error.isEmpty() && xmin->text() != QStringLiteral("5K")) {
        error = QStringLiteral("axisXMin shows '%1' after Tab, expected '5K'").arg(xmin->text());
    }
    if (error.isEmpty()) {
        TypingRequest request;
        request.field.widget = xmax;
        request.field.name = QStringLiteral("axisXMax");
        request.text = QStringLiteral("4");
        request.expected_visible = prefixVisibles(QStringLiteral("4"));
        request.require_committed_unchanged = false;
        error = typeOneKeyAtATime(request);
    }
    if (error.isEmpty() && xmin->text() == QStringLiteral("5K")) {
        error = QStringLiteral("axisXMin still shows '5K' after typing in axisXMax");
    }
    if (error.isEmpty() && !range_error->text().isEmpty()) {
        error = QStringLiteral("axisRangeError still shows '%1' after the rejected X Minimum reloaded")
                    .arg(range_error->text());
    }
    closeAndDestroy(window);
    if (error.isEmpty()) {
        const auto sibling_y = [&](bool right_y) -> QString {
            AxisDialogUi ui;
            QString case_error = openAxisDialogUi(&ui, kAxisPaneLogMag, right_y);
            if (case_error.isEmpty()) {
                case_error = selectAxisTab(ui.dialog, right_y ? 2 : 1,
                                           right_y ? QStringLiteral("Right Y-Axis") : QStringLiteral("Y-Axis"));
            }
            auto *auto_box = ui.dialog != nullptr
                                 ? ui.dialog->findChild<QCheckBox *>(
                                       right_y ? QStringLiteral("axisAutoRangeRightY")
                                               : QStringLiteral("axisAutoRangeY"))
                                 : nullptr;
            auto *ymin = ui.dialog != nullptr
                             ? ui.dialog->findChild<QLineEdit *>(right_y ? QStringLiteral("axisRightYMin")
                                                                        : QStringLiteral("axisYMin"))
                             : nullptr;
            auto *ymax = ui.dialog != nullptr
                             ? ui.dialog->findChild<QLineEdit *>(right_y ? QStringLiteral("axisRightYMax")
                                                                        : QStringLiteral("axisYMax"))
                             : nullptr;
            auto *label = ui.dialog != nullptr
                              ? ui.dialog->findChild<QLabel *>(right_y ? QStringLiteral("axisRightYRangeError")
                                                                      : QStringLiteral("axisYRangeError"))
                              : nullptr;
            if (case_error.isEmpty()
                && (auto_box == nullptr || ymin == nullptr || ymax == nullptr || label == nullptr)) {
                case_error = QStringLiteral("sibling-edit Y widgets missing");
            }
            if (case_error.isEmpty() && (right_y ? auto_box->isChecked() : true)) {
                if (!auto_box->isChecked()) {
                    // already manual
                } else {
                    case_error = nanovna::scenario::setCheckBox(
                        auto_box, false,
                        right_y ? QStringLiteral("axisAutoRangeRightY") : QStringLiteral("axisAutoRangeY"));
                }
            }
            if (case_error.isEmpty()) {
                case_error = commitAxisText(ymin, QStringLiteral("5K"),
                                            right_y ? QStringLiteral("axisRightYMin")
                                                    : QStringLiteral("axisYMin"));
            }
            if (case_error.isEmpty() && label->text() != kilo_hint) {
                case_error = QStringLiteral("Y error shows '%1' after '5K'").arg(label->text());
            }
            if (case_error.isEmpty()) {
                case_error = typeAxisText(ymax, QStringLiteral("4"),
                                          right_y ? QStringLiteral("axisRightYMax")
                                                  : QStringLiteral("axisYMax"));
            }
            if (case_error.isEmpty() && ymin->text() == QStringLiteral("5K")) {
                case_error = QStringLiteral("Y Minimum still shows '5K' after typing in Y Maximum");
            }
            if (case_error.isEmpty() && !label->text().isEmpty()) {
                case_error = QStringLiteral("Y error still shows '%1' after the rejected Minimum reloaded")
                                 .arg(label->text());
            }
            closeAndDestroy(ui.window);
            return case_error;
        };
        error = sibling_y(false);
        if (error.isEmpty()) {
            error = sibling_y(true);
        }
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisMouseApplyKeepsRejectedReason()
{
    const QString kilo_hint =
        QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo");
    const QString exponent_hint =
        QStringLiteral("'E' is not a recognized prefix; use k, M, G, or m");
    const QString millimetre_hint =
        QStringLiteral("'mm' is not a frequency unit; use m for milli or M for mega");
    const QString general = QStringLiteral("Enter valid numbers with Minimum below Maximum");
    QString error;

    const auto apply_rejected = [&](const QString &typed, const QString &expected) -> QString {
        AxisDialogUi ui;
        QString case_error = openAxisDialogUi(&ui);
        auto *auto_x =
            ui.dialog != nullptr ? ui.dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                 : nullptr;
        auto *xmin =
            ui.dialog != nullptr ? ui.dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
        auto *xmax =
            ui.dialog != nullptr ? ui.dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
        auto *range_error =
            ui.dialog != nullptr ? ui.dialog->findChild<QLabel *>(QStringLiteral("axisRangeError")) : nullptr;
        if (case_error.isEmpty()
            && (auto_x == nullptr || xmin == nullptr || xmax == nullptr || range_error == nullptr)) {
            case_error = QStringLiteral("mouse Apply widgets missing");
        }
        if (case_error.isEmpty()) {
            case_error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
        }
        if (case_error.isEmpty()) {
            case_error = commitAxisText(xmax, QStringLiteral("40M"), QStringLiteral("axisXMax"));
        }
        if (case_error.isEmpty()) {
            case_error = commitAxisText(xmin, QStringLiteral("-20M"), QStringLiteral("axisXMin"));
        }
        if (case_error.isEmpty()) {
            case_error = typeAxisText(xmin, typed, QStringLiteral("axisXMin"));
        }
        if (case_error.isEmpty()) {
            case_error = mouseClickNamed(ui.dialog, QStringLiteral("axisSettingsApply"));
        }
        if (case_error.isEmpty() && range_error->text() != expected) {
            case_error = QStringLiteral("axisRangeError shows '%1' after mouse Apply on '%2'")
                             .arg(range_error->text(), typed);
        }
        if (case_error.isEmpty() && xmin->text() == typed) {
            case_error = QStringLiteral("axisXMin still shows '%1' after mouse Apply").arg(typed);
        }
        if (case_error.isEmpty() && ui.chart->viewport().xMin() != -2.0e7) {
            case_error = QStringLiteral("mouse Apply committed %1 Hz after '%2', expected -20000000")
                             .arg(ui.chart->viewport().xMin(), 0, 'g', 17)
                             .arg(typed);
        }
        closeAndDestroy(ui.window);
        return case_error;
    };

    error = apply_rejected(QStringLiteral("5K"), kilo_hint);
    if (error.isEmpty()) {
        error = apply_rejected(QStringLiteral("5E"), exponent_hint);
    }
    if (error.isEmpty()) {
        error = apply_rejected(QStringLiteral("5mm"), millimetre_hint);
    }
    if (error.isEmpty()) {
        error = apply_rejected(QStringLiteral("50M"), general);
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisDistanceRejectsTrailingExponentOnCommit()
{
    const QString exponent_hint =
        QStringLiteral("'E' is not a recognized prefix; use k, M, G, or m");
    QString error;
    AxisDialogUi ui;
    error = openAxisDialogUi(&ui, kAxisPaneTdr);
    auto *auto_x =
        ui.dialog != nullptr ? ui.dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX")) : nullptr;
    auto *xmin = ui.dialog != nullptr ? ui.dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
    auto *xmax = ui.dialog != nullptr ? ui.dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
    auto *range_error =
        ui.dialog != nullptr ? ui.dialog->findChild<QLabel *>(QStringLiteral("axisRangeError")) : nullptr;
    if (error.isEmpty()
        && (auto_x == nullptr || xmin == nullptr || xmax == nullptr || range_error == nullptr)) {
        error = QStringLiteral("TDR exponent editors missing");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
    }
    if (error.isEmpty()) {
        error = commitAxisText(xmax, QStringLiteral("40"), QStringLiteral("axisXMax"));
    }
    if (error.isEmpty()) {
        error = commitAxisText(xmin, QStringLiteral("0"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty()) {
        error = typeAxisText(xmin, QStringLiteral("5E"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty()) {
        error = mouseClickNamed(ui.dialog, QStringLiteral("axisSettingsOk"));
    }
    if (error.isEmpty() && (ui.dialog == nullptr || !ui.dialog->isVisible())) {
        error = QStringLiteral("Axis Settings closed after OK rejected TDR '5E'");
    }
    if (error.isEmpty() && range_error->text() != exponent_hint) {
        error = QStringLiteral("axisRangeError shows '%1' after TDR OK on '5E'").arg(range_error->text());
    }
    if (error.isEmpty() && ui.chart->viewport().xMin() == 5.0) {
        error = QStringLiteral("TDR OK committed 5 metres after '5E'");
    }
    if (error.isEmpty() && ui.chart->viewport().xMin() != 0.0) {
        error = QStringLiteral("TDR OK left %1 metres after '5E', expected 0")
                    .arg(ui.chart->viewport().xMin(), 0, 'g', 17);
    }
    if (error.isEmpty()) {
        error = mouseClickNamed(ui.dialog, QStringLiteral("axisSettingsOk"));
    }
    if (error.isEmpty() && ui.dialog != nullptr && ui.dialog->isVisible()) {
        error = QStringLiteral("second OK did not close Axis Settings after restored TDR field");
    }
    if (error.isEmpty() && ui.chart->viewport().xMin() != 0.0) {
        error = QStringLiteral("second OK left TDR X min %1, expected 0")
                    .arg(ui.chart->viewport().xMin(), 0, 'g', 17);
    }
    closeAndDestroy(ui.window);
    if (error.isEmpty()) {
        error = openAxisDialogUi(&ui, kAxisPaneTdr);
        auto_x = ui.dialog != nullptr ? ui.dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"))
                                      : nullptr;
        xmin = ui.dialog != nullptr ? ui.dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
        xmax = ui.dialog != nullptr ? ui.dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
        range_error =
            ui.dialog != nullptr ? ui.dialog->findChild<QLabel *>(QStringLiteral("axisRangeError")) : nullptr;
        if (error.isEmpty()
            && (auto_x == nullptr || xmin == nullptr || xmax == nullptr || range_error == nullptr)) {
            error = QStringLiteral("TDR exponent editors missing after reopen");
        }
        if (error.isEmpty()) {
            error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
        }
        if (error.isEmpty()) {
            error = commitAxisText(xmax, QStringLiteral("40"), QStringLiteral("axisXMax"));
        }
        if (error.isEmpty()) {
            error = commitAxisText(xmin, QStringLiteral("0"), QStringLiteral("axisXMin"));
        }
        if (error.isEmpty()) {
            error = typeAxisText(xmin, QStringLiteral("5E"), QStringLiteral("axisXMin"));
        }
        if (error.isEmpty()) {
            error = mouseClickNamed(ui.dialog, QStringLiteral("axisSettingsApply"));
        }
        if (error.isEmpty() && range_error->text() != exponent_hint) {
            error = QStringLiteral("axisRangeError shows '%1' after TDR Apply on '5E'")
                        .arg(range_error->text());
        }
        if (error.isEmpty() && ui.chart->viewport().xMin() != 0.0) {
            error = QStringLiteral("TDR Apply left %1 metres after '5E', expected 0")
                        .arg(ui.chart->viewport().xMin(), 0, 'g', 17);
        }
        closeAndDestroy(ui.window);
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisRejectedOkRightYAndEnterRestore()
{
    const QString general = QStringLiteral("Enter valid numbers with Minimum below Maximum");
    QString error;

    const auto right_y_general = [&]() -> QString {
        AxisDialogUi ui;
        QString case_error = openAxisDialogUi(&ui, kAxisPaneLogMag, true);
        if (case_error.isEmpty()) {
            case_error = selectAxisTab(ui.dialog, 2, QStringLiteral("Right Y-Axis"));
        }
        auto *auto_right =
            ui.dialog != nullptr ? ui.dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY"))
                                 : nullptr;
        auto *ymin =
            ui.dialog != nullptr ? ui.dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMin")) : nullptr;
        auto *ymax =
            ui.dialog != nullptr ? ui.dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMax")) : nullptr;
        auto *right_error =
            ui.dialog != nullptr ? ui.dialog->findChild<QLabel *>(QStringLiteral("axisRightYRangeError"))
                                 : nullptr;
        if (case_error.isEmpty()
            && (auto_right == nullptr || ymin == nullptr || ymax == nullptr || right_error == nullptr)) {
            case_error = QStringLiteral("Right Y general-message widgets missing");
        }
        if (case_error.isEmpty() && auto_right->isChecked()) {
            case_error =
                nanovna::scenario::setCheckBox(auto_right, false, QStringLiteral("axisAutoRangeRightY"));
        }
        if (case_error.isEmpty()) {
            case_error = commitAxisText(ymax, QStringLiteral("3"), QStringLiteral("axisRightYMax"));
        }
        if (case_error.isEmpty()) {
            case_error = commitAxisText(ymin, QStringLiteral("1"), QStringLiteral("axisRightYMin"));
        }
        if (case_error.isEmpty()) {
            case_error = typeAxisText(ymin, QStringLiteral("5"), QStringLiteral("axisRightYMin"));
        }
        if (case_error.isEmpty()) {
            case_error = selectAxisTab(ui.dialog, 0, QStringLiteral("X-Axis"));
        }
        if (case_error.isEmpty()) {
            case_error = mouseClickNamed(ui.dialog, QStringLiteral("axisSettingsOk"));
        }
        if (case_error.isEmpty() && (ui.dialog == nullptr || !ui.dialog->isVisible())) {
            case_error = QStringLiteral("Axis Settings closed after OK rejected inverted Right Y");
        }
        if (case_error.isEmpty() && ui.dialog->currentTab() != 2) {
            case_error = QStringLiteral("OK left tab %1 after inverted Right Y, expected Right Y-Axis")
                             .arg(ui.dialog->currentTab());
        }
        if (case_error.isEmpty() && right_error->text() != general) {
            case_error = QStringLiteral("axisRightYRangeError shows '%1' after inverted Right Y")
                             .arg(right_error->text());
        }
        if (case_error.isEmpty() && (right_error == nullptr || !right_error->isVisible())) {
            case_error = QStringLiteral("axisRightYRangeError was not visible after inverted Right Y");
        }
        closeAndDestroy(ui.window);
        return case_error;
    };

    const auto enter_restores = [&](bool right_y) -> QString {
        AxisDialogUi ui;
        QString case_error = openAxisDialogUi(&ui, kAxisPaneLogMag, right_y);
        if (case_error.isEmpty()) {
            case_error = selectAxisTab(ui.dialog, right_y ? 2 : 1,
                                       right_y ? QStringLiteral("Right Y-Axis") : QStringLiteral("Y-Axis"));
        }
        auto *auto_box = ui.dialog != nullptr
                             ? ui.dialog->findChild<QCheckBox *>(right_y ? QStringLiteral("axisAutoRangeRightY")
                                                                        : QStringLiteral("axisAutoRangeY"))
                             : nullptr;
        auto *ymin = ui.dialog != nullptr
                         ? ui.dialog->findChild<QLineEdit *>(right_y ? QStringLiteral("axisRightYMin")
                                                                    : QStringLiteral("axisYMin"))
                         : nullptr;
        auto *label = ui.dialog != nullptr
                          ? ui.dialog->findChild<QLabel *>(right_y ? QStringLiteral("axisRightYRangeError")
                                                                  : QStringLiteral("axisYRangeError"))
                          : nullptr;
        if (case_error.isEmpty() && (auto_box == nullptr || ymin == nullptr || label == nullptr)) {
            case_error = QStringLiteral("Enter-restore widgets missing");
        }
        if (case_error.isEmpty() && auto_box->isChecked()) {
            case_error = nanovna::scenario::setCheckBox(
                auto_box, false,
                right_y ? QStringLiteral("axisAutoRangeRightY") : QStringLiteral("axisAutoRangeY"));
        }
        const double before =
            right_y ? ui.chart->viewport().rightYMin() : ui.chart->viewport().yMin();
        if (case_error.isEmpty()) {
            case_error = typeAxisText(ymin, QStringLiteral("5K"),
                                      right_y ? QStringLiteral("axisRightYMin") : QStringLiteral("axisYMin"));
        }
        if (case_error.isEmpty()) {
            QTest::keyClick(ymin, Qt::Key_Return);
            QApplication::processEvents();
        }
        if (case_error.isEmpty() && (ui.dialog == nullptr || !ui.dialog->isVisible())) {
            case_error = QStringLiteral("Axis Settings closed after Enter rejected Y '5K'");
        }
        if (case_error.isEmpty() && ymin->text() == QStringLiteral("5K")) {
            case_error = QStringLiteral("Y Minimum still shows '5K' after Enter rejected it");
        }
        if (case_error.isEmpty() && label->text().isEmpty()) {
            case_error = QStringLiteral("Y error stayed empty after Enter rejected '5K'");
        }
        const double after = right_y ? ui.chart->viewport().rightYMin() : ui.chart->viewport().yMin();
        if (case_error.isEmpty() && after != before) {
            case_error = QStringLiteral("Enter committed %1 after Y '5K', expected %2")
                             .arg(after, 0, 'g', 17)
                             .arg(before, 0, 'g', 17);
        }
        closeAndDestroy(ui.window);
        return case_error;
    };

    error = right_y_general();
    if (error.isEmpty()) {
        error = enter_restores(false);
    }
    if (error.isEmpty()) {
        error = enter_restores(true);
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestTypingScenarios::axisGeneralRejectMessageClearsOnValidEdit()
{
    const QString general = QStringLiteral("Enter valid numbers with Minimum below Maximum");
    QString error;
    AxisDialogUi ui;
    error = openAxisDialogUi(&ui);
    auto *auto_x =
        ui.dialog != nullptr ? ui.dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX")) : nullptr;
    auto *xmin = ui.dialog != nullptr ? ui.dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin")) : nullptr;
    auto *xmax = ui.dialog != nullptr ? ui.dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax")) : nullptr;
    auto *range_error =
        ui.dialog != nullptr ? ui.dialog->findChild<QLabel *>(QStringLiteral("axisRangeError")) : nullptr;
    if (error.isEmpty()
        && (auto_x == nullptr || xmin == nullptr || xmax == nullptr || range_error == nullptr)) {
        error = QStringLiteral("general-message widgets missing");
    }
    if (error.isEmpty()) {
        error = nanovna::scenario::setCheckBox(auto_x, false, QStringLiteral("axisAutoRangeX"));
    }
    if (error.isEmpty()) {
        error = commitAxisText(xmax, QStringLiteral("40M"), QStringLiteral("axisXMax"));
    }
    if (error.isEmpty()) {
        error = commitAxisText(xmin, QStringLiteral("-20M"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty()) {
        error = typeAxisText(xmin, QStringLiteral("50M"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty()) {
        error = mouseClickNamed(ui.dialog, QStringLiteral("axisSettingsOk"));
    }
    if (error.isEmpty() && range_error->text() != general) {
        error = QStringLiteral("axisRangeError shows '%1' after OK on '50M'").arg(range_error->text());
    }
    if (error.isEmpty()) {
        error = commitAxisText(xmin, QStringLiteral("-20M"), QStringLiteral("axisXMin"));
    }
    if (error.isEmpty() && !range_error->text().isEmpty()) {
        error = QStringLiteral("axisRangeError still shows '%1' after a valid X edit")
                    .arg(range_error->text());
    }
    closeAndDestroy(ui.window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

QTEST_MAIN(TestTypingScenarios)
#include "test_typing_scenarios.moc"
