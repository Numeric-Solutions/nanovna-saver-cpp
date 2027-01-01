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
#include "marker_style_scenario.hpp"
#include "typing_scenario.hpp"
#include "scenario_settings.hpp"
#include "session/SessionSettings.hpp"
#include "session/VnaController.hpp"
#include "trace_style_scenario.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/FrequencyChart.hpp"
#include "ui/charts/MarkerStyle.hpp"
#include "ui/charts/TraceStyle.hpp"
#include "ui/dialogs/ColorPaletteGrid.hpp"
#include "ui/dialogs/GnomeColorPicker.hpp"
#include "ui/dialogs/MarkerStyleDialog.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "ui/main_window.hpp"
#include "ui_snapshot.hpp"

#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QLineEdit>
#include <QMenu>
#include <QPoint>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QtTest>

#include <functional>
#include <optional>

using nanovna::ChartWidget;
using nanovna::ColorPaletteId;
using nanovna::FrequencyChart;
using nanovna::GnomeColorPickerDialog;
using nanovna::MainWindow;
using nanovna::MarkerShape;
using nanovna::MarkerStyleDialog;
using nanovna::MarkerVisualStyle;
using nanovna::OverlayAxis;
using nanovna::PointMarkerShape;
using nanovna::TraceDrawMode;
using nanovna::TraceStyleSet;
using nanovna::TraceStyleSlot;
using nanovna::VnaController;
using nanovna::kDefaultColorPalette;
using nanovna::scenario::MarkerStyleClosePath;
using nanovna::scenario::MarkerStyleEdit;
using nanovna::scenario::ModalScenarioWatch;
using nanovna::scenario::ModalWatchTarget;
using nanovna::scenario::PickerClosePath;
using nanovna::scenario::SnapshotPair;
using nanovna::scenario::TraceStyleClosePath;
using nanovna::scenario::TraceStyleEdit;
using nanovna::scenario::UiSnapshot;
using nanovna::scenario::applyMarkerStyleEdit;
using nanovna::scenario::applyTraceStyleEdit;
using nanovna::scenario::captureMarkerUiSnapshot;
using nanovna::scenario::captureThenCloseRestore;
using nanovna::scenario::choosePickerPalette;
using nanovna::scenario::clearProcessSettings;
using nanovna::scenario::clickMarkerDialogButton;
using nanovna::scenario::clickPickerSwatch;
using nanovna::scenario::clickTraceColorPaletteSwatch;
using nanovna::scenario::clickWidget;
using nanovna::scenario::closeAndDestroy;
using nanovna::scenario::closeColorPicker;
using nanovna::scenario::closeMarkerStyleDialog;
using nanovna::scenario::closeTraceStyleDialog;
using nanovna::scenario::connectReplay;
using nanovna::scenario::defaultMarkerPreviewEdit;
using nanovna::scenario::diffUiSnapshots;
using nanovna::scenario::diffUiSnapshotsPair;
using nanovna::scenario::diffUiSnapshotsPairPersistedRestore;
using nanovna::scenario::diffUiSnapshotsPrefix;
using nanovna::scenario::driveChartPopup;
using nanovna::scenario::findMenuAction;
using nanovna::scenario::findSubMenu;
using nanovna::scenario::firstVisibleTracePoint;
using nanovna::scenario::hidePrimaryThenShowFromChartMenu;
using nanovna::scenario::injectMarkerLiveSweep;
using nanovna::scenario::isolatedSettingsPath;
using nanovna::scenario::isolateProcessSettings;
using nanovna::scenario::kMarkerPaneLogMag;
using nanovna::scenario::makeScenarioWindow;
using nanovna::scenario::markerSnapshotHook;
using nanovna::scenario::openMarkerStyleFromChartMenu;
using nanovna::scenario::openMarkerStyleFromPanel;
using nanovna::scenario::openMarkerStyleFromView;
using nanovna::scenario::openTraceStyleFromView;
using nanovna::scenario::originalsMatchSeededMarkers;
using nanovna::scenario::popOutMarkerPane;
using nanovna::scenario::requireMarkerM1Frequency;
using nanovna::scenario::requireNoLeakedColorPickers;
using nanovna::scenario::requireSeededM1CustomColor;
using nanovna::scenario::runCancelScenario;
using nanovna::scenario::secondMarkerPreviewEdit;
using nanovna::scenario::seedMarkerScenarioState;
using nanovna::scenario::snapshotWithoutDialogFields;
using nanovna::scenario::seededMarkerStyle;
using nanovna::scenario::setPrimaryMarkerOnlyTrace;
using nanovna::scenario::startReplaySingleSweep;
using nanovna::scenario::switchToLightTheme;
using nanovna::scenario::triggerEnabledAction;
using nanovna::scenario::triggerTraceMenuAction;
using nanovna::scenario::typeMarkerM1Frequency;
using nanovna::scenario::visibleMarkerStyleDialog;
using nanovna::scenario::visibleTraceStyleDialog;
using nanovna::scenario::changeLogMagPlotTypeToPhase;
using nanovna::scenario::hidePrimaryTraceFromContextMenu;
using nanovna::scenario::setLogMagOverlay;
using nanovna::OverlaySignal;

class TestDialogMarkerStyle : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanupTestCase();
    void snapshotCapturesMarkerStylesAndDialogOriginal();
    void markerStyleSizeAcceptsTypedKeys();
    void modalWatchPopupModeDrivesMenuExec();
    void modalWatchReportsPopupDidNotOpen();
    void s1CancelFromViewRestoresControlState();
    void s1CancelFromPanelButtonRestoresControlState();
    void s1CancelFromChartMenuRestoresControlState();
    void s1EscapeRestoresControlState();
    void s1WindowCloseRestoresControlState();
    void s1PopOutCancelRestoresControlState();
    void s2ReopenSameViewKeepsOriginalAndCancelRestores();
    void s2ReopenFromPanelKeepsOriginalAndCancelRestores();
    void s2ReopenFromChartMenuKeepsOriginalAndCancelRestores();
    void s3ResetThenCancelRestoresControlState();
    void s4ModeQuickEditDuringPreviewKeepsModeAndRestoresMarkers();
    void s4ShowQuickEditDuringPreviewKeepsShowAndRestoresMarkers();
    void s4MoveOppositeAxisDuringPreviewKeepsAxisAndRestoresMarkers();
    void s4ColorQuickEditDuringPreviewKeepsColorAndRestoresMarkers();
    void s4ShapeQuickEditDuringPreviewKeepsShapeAndRestoresMarkers();
    void s4SizeQuickEditDuringPreviewKeepsSizeAndRestoresMarkers();
    void s4DisabledLineActionsOnMarkerOnlyTraceDoNothing();
    void s5aThemeChangeThenCancelKeepsThemeRetargetedDefaults();
    void s5bPlotTypeChangeThenCancelKeepsPlotType();
    void s6LiveSweepWhileOpenThenCancelRestoresStyleNotFrequency();
    void s6ReplaySweepWhileOpenThenCancelRestoresStyle();
    void s7WindowCloseDuringPreviewRestoresCommitted();
    void s7PopOutWindowCloseDuringPreviewRestoresCommitted();
    void s8OkCommitsEditedValues();
    void s9ApplyThenEditThenCancelKeepsAppliedState();
    void traceStylePickerCancelEscapeAndCloseRestorePreview();
    void markerStylePickerCancelEscapeAndCloseRestorePreview();
    void pickerPaletteChangePersistsAfterCancel();
    void traceContextOtherCancelKeepsCustomMarkerOnlyColor();
    void pickerCloseLeavesNoLeakedColorPickers();
};

namespace {

QString runMarkerCancel(const std::function<QString(MainWindow &)> &open_dialog, MarkerStyleClosePath close_path,
                        const MarkerStyleEdit &edit, const std::function<QString(MainWindow &)> &common = {},
                        const std::function<QString(MainWindow &)> &after_edit = {})
{
    return runCancelScenario(
        [](MainWindow &window) { return seedMarkerScenarioState(window); }, common, open_dialog,
        [&edit](MainWindow &window) {
            QString error = applyMarkerStyleEdit(window, visibleMarkerStyleDialog(window), edit);
            if (!error.isEmpty()) {
                return error;
            }
            return applyMarkerStyleEdit(window, visibleMarkerStyleDialog(window), secondMarkerPreviewEdit());
        },
        after_edit,
        [close_path](MainWindow &window) {
            return closeMarkerStyleDialog(visibleMarkerStyleDialog(window), close_path);
        },
        markerSnapshotHook());
}

QString openPickerFromSwatch(QWidget *swatch, const QString &name)
{
    return clickWidget(swatch, name);
}

QString runPickerPreviewCancel(QWidget *swatch, const QString &name, PickerClosePath path,
                               const std::function<QColor()> &live_color, const QColor &committed)
{
    ModalScenarioWatch watch;
    QString body_error;
    bool previewed = false;
    watch.start([&]() -> QString {
        auto *picker = qobject_cast<GnomeColorPickerDialog *>(QApplication::activeModalWidget());
        if (picker == nullptr) {
            return QStringLiteral("color picker did not open for %1").arg(name);
        }
        QString error = clickPickerSwatch(picker, 3, 3);
        if (!error.isEmpty()) {
            closeColorPicker(picker, PickerClosePath::CancelButton);
            return error;
        }
        previewed = live_color().rgb() == nanovna::colorPaletteSwatch(kDefaultColorPalette, 3, 3).rgb();
        return closeColorPicker(picker, path);
    });
    const QString click_error = openPickerFromSwatch(swatch, name);
    watch.stop();
    QApplication::processEvents();
    if (!click_error.isEmpty()) {
        return click_error;
    }
    const QString watch_error = watch.finishError();
    if (!watch_error.isEmpty()) {
        return watch_error;
    }
    if (!previewed) {
        return QStringLiteral("%1 picker did not preview the amber swatch").arg(name);
    }
    if (live_color().rgb() != committed.rgb()) {
        return QStringLiteral("%1 picker close did not restore %2")
            .arg(name, committed.name(QColor::HexRgb));
    }
    return requireNoLeakedColorPickers();
}

QString compareCloseDuringMarkerPreview(bool pop_out)
{
    QString error;
    SnapshotPair control;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedMarkerScenarioState(*window);
        }
        if (error.isEmpty() && pop_out) {
            error = popOutMarkerPane(*window);
        }
        if (error.isEmpty()) {
            window->close();
            QApplication::processEvents();
            control = captureThenCloseRestore(window, markerSnapshotHook());
            error = control.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedMarkerScenarioState(*window);
        }
        if (error.isEmpty() && pop_out) {
            error = popOutMarkerPane(*window);
        }
        if (error.isEmpty()) {
            error = openMarkerStyleFromView(*window);
        }
        if (error.isEmpty()) {
            error = applyMarkerStyleEdit(*window, visibleMarkerStyleDialog(*window), defaultMarkerPreviewEdit());
        }
        if (error.isEmpty() && pop_out) {
            error = nanovna::scenario::requirePopOutMarkerPreviewDrawn(*window);
        }
        if (error.isEmpty()) {
            window->close();
            QApplication::processEvents();
        }
        if (error.isEmpty()) {
            actual = captureThenCloseRestore(window, markerSnapshotHook());
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPairPersistedRestore(snapshotWithoutDialogFields(control.live),
                                                    snapshotWithoutDialogFields(actual.live), control.restored,
                                                    actual.restored, QStringLiteral("close during marker preview"));
    }
    return error;
}

QString requirePrimaryMode(MainWindow &window, TraceDrawMode expected, const QString &when)
{
    if (nanovna::traceDrawMode(window.currentTraceStyles().primary) != expected) {
        return QStringLiteral("primary Mode was not %1 %2")
            .arg(nanovna::traceDrawModeName(expected), when);
    }
    return {};
}

QString requirePrimaryShown(MainWindow &window, const QString &when)
{
    if (window.currentTraceStyles().primary.hidden) {
        return QStringLiteral("primary trace stayed hidden %1").arg(when);
    }
    return {};
}

QString requirePrimaryLineColor(MainWindow &window, const QColor &expected, const QString &when)
{
    if (window.currentTraceStyles().primary.lineColor.rgb() != expected.rgb()) {
        return QStringLiteral("primary Color was %1, expected %2 %3")
            .arg(window.currentTraceStyles().primary.lineColor.name(QColor::HexRgb),
                 expected.name(QColor::HexRgb), when);
    }
    return {};
}

QString requirePrimaryMarkerShape(MainWindow &window, PointMarkerShape expected, const QString &when)
{
    if (window.currentTraceStyles().primary.markerShape != expected) {
        return QStringLiteral("primary Shape was not %1 %2")
            .arg(nanovna::pointMarkerShapeUiName(expected), when);
    }
    return {};
}

QString requirePrimaryMarkerSize(MainWindow &window, double expected, const QString &when)
{
    if (window.currentTraceStyles().primary.markerSize != expected) {
        return QStringLiteral("primary Size was %1 px, expected %2 px %3")
            .arg(window.currentTraceStyles().primary.markerSize)
            .arg(expected)
            .arg(when);
    }
    return {};
}

QString requireLogMagOverlayAxis(MainWindow &window, OverlayAxis expected, const QString &when)
{
    auto *chart = qobject_cast<FrequencyChart *>(window.chartPane(kMarkerPaneLogMag));
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing %1").arg(when);
    }
    if (chart->overlayAxisPreference() != expected) {
        return QStringLiteral("overlay axis was not the quick-edit value %1").arg(when);
    }
    return {};
}

QString requireCommittedMarkerLiterals(MainWindow &window, const QString &when)
{
    auto *controller = window.findChild<VnaController *>();
    const auto m1 = controller != nullptr ? controller->markers().marker(1) : std::nullopt;
    const auto m2 = controller != nullptr ? controller->markers().marker(2) : std::nullopt;
    const QColor m1_color = nanovna::colorPaletteSwatch(kDefaultColorPalette, 2, 1);
    if (!m1.has_value() || !m2.has_value() || m1->color.rgb() != m1_color.rgb()
        || m1->shape != MarkerShape::Diamond || m1->size != 15.5 || m1->match_line_color
        || m2->shape != MarkerShape::Cross || m2->size != 9.5 || !m2->match_line_color) {
        return QStringLiteral("committed marker color, shape, size, or match-line was wrong %1").arg(when);
    }
    return {};
}

QString requireSavedMarkerLiterals(const QString &when)
{
    QSettings settings;
    settings.sync();
    const QColor m1_color = nanovna::colorPaletteSwatch(kDefaultColorPalette, 2, 1);
    const QString saved_color = settings.value(QStringLiteral("marker/0/color")).toString();
    const QString saved_shape = settings.value(QStringLiteral("marker/0/shape")).toString();
    const double saved_size = settings.value(QStringLiteral("marker/0/size")).toDouble();
    const bool saved_match = settings.value(QStringLiteral("marker/0/matchLineColor")).toBool();
    const QString saved_m2_shape = settings.value(QStringLiteral("marker/1/shape")).toString();
    const double saved_m2_size = settings.value(QStringLiteral("marker/1/size")).toDouble();
    const bool saved_m2_match = settings.value(QStringLiteral("marker/1/matchLineColor")).toBool();
    if (saved_color.compare(m1_color.name(QColor::HexRgb), Qt::CaseInsensitive) != 0
        || saved_shape != QStringLiteral("Diamond") || saved_size != 15.5 || saved_match
        || saved_m2_shape != QStringLiteral("Cross") || saved_m2_size != 9.5 || !saved_m2_match) {
        return QStringLiteral("QSettings marker color, shape, size, or match-line was wrong %1").arg(when);
    }
    return {};
}

QString requireOpenDialogSettingsMatchControl(const UiSnapshot &control_live, MainWindow &window,
                                              const QString &when)
{
    return diffUiSnapshotsPrefix(control_live, captureMarkerUiSnapshot(window), QStringLiteral("settings."),
                                 when);
}

QString runS4QuickEditCancel(const std::function<QString(MainWindow &)> &seed,
                             const std::function<QString(MainWindow &)> &quick_edit,
                             const std::function<QString(MainWindow &, const QString &)> &require_literal)
{
    clearProcessSettings();
    QString error;
    SnapshotPair control;
    {
        auto window = makeScenarioWindow();
        if (seed) {
            error = seed(*window);
        }
        if (error.isEmpty() && quick_edit) {
            error = quick_edit(*window);
        }
        if (error.isEmpty()) {
            error = require_literal(*window, QStringLiteral("on the control run"));
        }
        if (error.isEmpty()) {
            control = captureThenCloseRestore(window, markerSnapshotHook());
            error = control.error;
        } else {
            closeAndDestroy(window);
        }
        if (error.isEmpty()) {
            auto restored = makeScenarioWindow();
            error = require_literal(*restored, QStringLiteral("after the control close/restore"));
            closeAndDestroy(restored);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        if (seed) {
            error = seed(*window);
        }
        if (error.isEmpty()) {
            error = openMarkerStyleFromView(*window);
        }
        if (error.isEmpty()) {
            error = applyMarkerStyleEdit(*window, visibleMarkerStyleDialog(*window), defaultMarkerPreviewEdit());
        }
        if (error.isEmpty()) {
            error = applyMarkerStyleEdit(*window, visibleMarkerStyleDialog(*window), secondMarkerPreviewEdit());
        }
        if (error.isEmpty() && quick_edit) {
            error = quick_edit(*window);
        }
        if (error.isEmpty()) {
            error = requireOpenDialogSettingsMatchControl(
                control.live, *window, QStringLiteral("settings after S4 quick edit"));
        }
        if (error.isEmpty()) {
            error = closeMarkerStyleDialog(visibleMarkerStyleDialog(*window), MarkerStyleClosePath::CancelButton);
        }
        if (error.isEmpty()) {
            error = require_literal(*window, QStringLiteral("after Cancel"));
        }
        if (error.isEmpty()) {
            auto *controller = window->findChild<VnaController *>();
            const auto m1 = controller != nullptr ? controller->markers().marker(1) : std::nullopt;
            if (!m1.has_value() || m1->visualStyle() != seededMarkerStyle(0)) {
                error = QStringLiteral("Cancel did not restore the seeded M1 style");
            }
        }
        if (error.isEmpty()) {
            actual = captureThenCloseRestore(window, markerSnapshotHook());
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
        if (error.isEmpty()) {
            auto restored = makeScenarioWindow();
            error = require_literal(*restored, QStringLiteral("after close/restore"));
            closeAndDestroy(restored);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(control.live, actual.live, control.restored, actual.restored,
                                    QStringLiteral("S4 quick edit Cancel"));
    }
    return error;
}

QString seedMarkerLinesAndMarkers(MainWindow &window)
{
    QString error = seedMarkerScenarioState(window);
    if (!error.isEmpty()) {
        return error;
    }
    return triggerTraceMenuAction(window, kMarkerPaneLogMag, TraceStyleSlot::Primary, {},
                                  QStringLiteral("Lines and markers"), true);
}

}  // namespace

void TestDialogMarkerStyle::initTestCase()
{
    isolateProcessSettings(QStringLiteral("test_dialog_marker_style"));
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
}

void TestDialogMarkerStyle::init()
{
    clearProcessSettings();
}

void TestDialogMarkerStyle::cleanupTestCase()
{
    const QString path = isolatedSettingsPath();
    QVERIFY2(!path.isEmpty(), "isolated settings path was not recorded");
    nanovna::scenario::removeIsolatedSettingsFiles();
    QVERIFY2(!QFile::exists(path), qPrintable(path));
}

void TestDialogMarkerStyle::snapshotCapturesMarkerStylesAndDialogOriginal()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedMarkerScenarioState(*window);
    }
    if (error.isEmpty()) {
        const UiSnapshot snapshot = captureMarkerUiSnapshot(*window);
        if (!snapshot.fields.contains(QStringLiteral("settings.marker[0].color"))
            || !snapshot.fields.contains(QStringLiteral("live.marker[0].color"))
            || !snapshot.fields.contains(QStringLiteral("drawn.pane[1].marker[1].resolvedColor"))
            || !snapshot.fields.contains(QStringLiteral("settings.colorPalette"))
            || !snapshot.fields.contains(QStringLiteral("settings.raw.marker/0/color"))) {
            error = QStringLiteral("marker snapshot missed a required style, drawn, palette, or raw key field");
        }
        const auto color = snapshot.fields.constFind(QStringLiteral("live.marker[0].color"));
        if (error.isEmpty()
            && (color == snapshot.fields.cend()
                || color->text != seededMarkerStyle(0).color.name(QColor::HexRgb))) {
            error = QStringLiteral("seeded M1 color was not captured");
        }
    }
    if (error.isEmpty()) {
        error = openMarkerStyleFromView(*window);
    }
    if (error.isEmpty()) {
        const UiSnapshot opened = captureMarkerUiSnapshot(*window);
        if (!opened.fields.contains(QStringLiteral("dialog.marker.original[0].color"))
            || !opened.fields.contains(QStringLiteral("dialog.marker.swatch"))) {
            error = QStringLiteral("open Marker Style snapshot missed originalMarkers or the swatch");
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::markerStyleSizeAcceptsTypedKeys()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedMarkerScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openMarkerStyleFromView(*window);
    }
    if (error.isEmpty()) {
        auto *dialog = visibleMarkerStyleDialog(*window);
        auto *size = dialog != nullptr ? dialog->findChild<QDoubleSpinBox *>(QStringLiteral("markerStyleSize"))
                                       : nullptr;
        auto *edit = size != nullptr ? size->findChild<QLineEdit *>() : nullptr;
        if (edit == nullptr) {
            error = QStringLiteral("markerStyleSize line edit missing");
        } else {
            nanovna::scenario::TypingRequest request;
            request.field.widget = size;
            request.field.name = QStringLiteral("markerStyleSize");
            request.field.committed_updates_per_key = true;
            request.text = QStringLiteral("7.5");
            request.require_committed_unchanged = false;
            error = nanovna::scenario::typeOneKeyAtATime(request);
            if (error.isEmpty()) {
                error = nanovna::scenario::commitTypedField(size, nanovna::scenario::TypingCommit::Tab,
                                                            nullptr, QStringLiteral("markerStyleSize"));
            }
            if (error.isEmpty() && size->value() != 7.5) {
                error = QStringLiteral("markerStyleSize did not take typed 7.5 (value %1)").arg(size->value());
            }
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::modalWatchPopupModeDrivesMenuExec()
{
    QMenu menu;
    QAction *action = menu.addAction(QStringLiteral("popup-item"));
    bool triggered = false;
    QObject::connect(action, &QAction::triggered, action, [&triggered]() { triggered = true; });

    ModalScenarioWatch watch;
    watch.start(
        [&]() -> QString {
            auto *popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (popup == nullptr) {
                return QStringLiteral("popup menu missing in callback");
            }
            QAction *item = findMenuAction(popup, QStringLiteral("popup-item"));
            const QString error = triggerEnabledAction(item, QStringLiteral("popup-item"));
            popup->close();
            QApplication::processEvents();
            return error;
        },
        ModalWatchTarget::Popup);
    menu.exec(QPoint(12, 12));
    watch.stop();
    QVERIFY2(watch.finishError().isEmpty(), qPrintable(watch.finishError()));
    QVERIFY2(triggered, "popup action did not trigger");
}

void TestDialogMarkerStyle::modalWatchReportsPopupDidNotOpen()
{
    ModalScenarioWatch watch(200);
    watch.start([]() { return QString(); }, ModalWatchTarget::Popup);
    QTRY_VERIFY_WITH_TIMEOUT(watch.ran, 1000);
    watch.stop();
    QCOMPARE(watch.finishError(), QStringLiteral("popup menu did not open"));
}

void TestDialogMarkerStyle::s1CancelFromViewRestoresControlState()
{
    const QString error = runMarkerCancel([](MainWindow &window) { return openMarkerStyleFromView(window); },
                                          MarkerStyleClosePath::CancelButton, defaultMarkerPreviewEdit());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s1CancelFromPanelButtonRestoresControlState()
{
    const QString error = runMarkerCancel([](MainWindow &window) { return openMarkerStyleFromPanel(window); },
                                          MarkerStyleClosePath::CancelButton, defaultMarkerPreviewEdit());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s1CancelFromChartMenuRestoresControlState()
{
    const QString error =
        runMarkerCancel([](MainWindow &window) { return openMarkerStyleFromChartMenu(window, kMarkerPaneLogMag); },
                        MarkerStyleClosePath::CancelButton, defaultMarkerPreviewEdit());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s1EscapeRestoresControlState()
{
    const QString error = runMarkerCancel([](MainWindow &window) { return openMarkerStyleFromView(window); },
                                          MarkerStyleClosePath::Escape, defaultMarkerPreviewEdit());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s1WindowCloseRestoresControlState()
{
    const QString error = runMarkerCancel([](MainWindow &window) { return openMarkerStyleFromPanel(window); },
                                          MarkerStyleClosePath::WindowClose, defaultMarkerPreviewEdit());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s1PopOutCancelRestoresControlState()
{
    const QString error = runCancelScenario(
        [](MainWindow &window) {
            QString seed = seedMarkerScenarioState(window);
            if (!seed.isEmpty()) {
                return seed;
            }
            return popOutMarkerPane(window);
        },
        {}, [](MainWindow &window) { return openMarkerStyleFromChartMenu(window, kMarkerPaneLogMag); },
        [](MainWindow &window) {
            QString edit_error = applyMarkerStyleEdit(window, visibleMarkerStyleDialog(window),
                                                      defaultMarkerPreviewEdit());
            if (!edit_error.isEmpty()) {
                return edit_error;
            }
            edit_error = applyMarkerStyleEdit(window, visibleMarkerStyleDialog(window), secondMarkerPreviewEdit());
            if (!edit_error.isEmpty()) {
                return edit_error;
            }
            return nanovna::scenario::requirePopOutMarkerPreviewDrawn(window);
        },
        {},
        [](MainWindow &window) {
            return closeMarkerStyleDialog(visibleMarkerStyleDialog(window), MarkerStyleClosePath::CancelButton);
        },
        markerSnapshotHook());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s2ReopenSameViewKeepsOriginalAndCancelRestores()
{
    const QString error = runMarkerCancel(
        [](MainWindow &window) { return openMarkerStyleFromView(window); }, MarkerStyleClosePath::CancelButton,
        defaultMarkerPreviewEdit(), {}, [](MainWindow &window) {
            const QString reopen = openMarkerStyleFromView(window);
            if (!reopen.isEmpty()) {
                return reopen;
            }
            return originalsMatchSeededMarkers(visibleMarkerStyleDialog(window));
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s2ReopenFromPanelKeepsOriginalAndCancelRestores()
{
    const QString error = runMarkerCancel(
        [](MainWindow &window) { return openMarkerStyleFromView(window); }, MarkerStyleClosePath::CancelButton,
        defaultMarkerPreviewEdit(), {}, [](MainWindow &window) {
            const QString reopen = openMarkerStyleFromPanel(window);
            if (!reopen.isEmpty()) {
                return reopen;
            }
            return originalsMatchSeededMarkers(visibleMarkerStyleDialog(window));
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s2ReopenFromChartMenuKeepsOriginalAndCancelRestores()
{
    const QString error = runMarkerCancel(
        [](MainWindow &window) { return openMarkerStyleFromPanel(window); }, MarkerStyleClosePath::CancelButton,
        defaultMarkerPreviewEdit(), {}, [](MainWindow &window) {
            const QString reopen = openMarkerStyleFromChartMenu(window, kMarkerPaneLogMag);
            if (!reopen.isEmpty()) {
                return reopen;
            }
            return originalsMatchSeededMarkers(visibleMarkerStyleDialog(window));
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s3ResetThenCancelRestoresControlState()
{
    const QString error = runMarkerCancel(
        [](MainWindow &window) { return openMarkerStyleFromView(window); }, MarkerStyleClosePath::CancelButton,
        defaultMarkerPreviewEdit(), {}, [](MainWindow &window) {
            return clickMarkerDialogButton(visibleMarkerStyleDialog(window), QStringLiteral("markerStyleReset"));
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s4ModeQuickEditDuringPreviewKeepsModeAndRestoresMarkers()
{
    const QString error = runS4QuickEditCancel(
        [](MainWindow &window) { return seedMarkerScenarioState(window); },
        [](MainWindow &window) {
            return triggerTraceMenuAction(window, kMarkerPaneLogMag, TraceStyleSlot::Primary, {},
                                          QStringLiteral("Markers"), true);
        },
        [](MainWindow &window, const QString &when) {
            return requirePrimaryMode(window, TraceDrawMode::Markers, when);
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s4ShowQuickEditDuringPreviewKeepsShowAndRestoresMarkers()
{
    const QString error = runS4QuickEditCancel(
        [](MainWindow &window) { return seedMarkerScenarioState(window); },
        [](MainWindow &window) { return hidePrimaryThenShowFromChartMenu(window); },
        [](MainWindow &window, const QString &when) { return requirePrimaryShown(window, when); });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s4MoveOppositeAxisDuringPreviewKeepsAxisAndRestoresMarkers()
{
    const QString error = runS4QuickEditCancel(
        [](MainWindow &window) {
            QString seed = seedMarkerScenarioState(window);
            if (!seed.isEmpty()) {
                return seed;
            }
            return setLogMagOverlay(window, OverlaySignal::S21LogMag, OverlayAxis::LeftY);
        },
        [](MainWindow &window) {
            return triggerTraceMenuAction(window, kMarkerPaneLogMag, TraceStyleSlot::Overlay,
                                          QStringLiteral("traceContextMoveAxis"),
                                          QStringLiteral("Move to Opposite Axis"), true);
        },
        [](MainWindow &window, const QString &when) {
            return requireLogMagOverlayAxis(window, OverlayAxis::RightY, when);
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s4ColorQuickEditDuringPreviewKeepsColorAndRestoresMarkers()
{
    const QColor chosen = nanovna::colorPaletteSwatch(kDefaultColorPalette, 1, 1);
    const QString error = runS4QuickEditCancel(
        [](MainWindow &window) { return seedMarkerScenarioState(window); },
        [](MainWindow &window) {
            return clickTraceColorPaletteSwatch(window, kMarkerPaneLogMag, TraceStyleSlot::Primary, 1, 1);
        },
        [chosen](MainWindow &window, const QString &when) {
            return requirePrimaryLineColor(window, chosen, when);
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s4ShapeQuickEditDuringPreviewKeepsShapeAndRestoresMarkers()
{
    const QString error = runS4QuickEditCancel(
        [](MainWindow &window) { return seedMarkerLinesAndMarkers(window); },
        [](MainWindow &window) {
            return triggerTraceMenuAction(window, kMarkerPaneLogMag, TraceStyleSlot::Primary, {},
                                          QStringLiteral("Square"), true);
        },
        [](MainWindow &window, const QString &when) {
            return requirePrimaryMarkerShape(window, PointMarkerShape::Square, when);
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s4SizeQuickEditDuringPreviewKeepsSizeAndRestoresMarkers()
{
    const QString error = runS4QuickEditCancel(
        [](MainWindow &window) { return seedMarkerLinesAndMarkers(window); },
        [](MainWindow &window) {
            return triggerTraceMenuAction(window, kMarkerPaneLogMag, TraceStyleSlot::Primary, {},
                                          QStringLiteral("7.0 px"), true);
        },
        [](MainWindow &window, const QString &when) {
            return requirePrimaryMarkerSize(window, 7.0, when);
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s4DisabledLineActionsOnMarkerOnlyTraceDoNothing()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedMarkerScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = setPrimaryMarkerOnlyTrace(*window);
    }
    const TraceStyleSet before = window ? window->currentTraceStyles() : TraceStyleSet{};
    ChartWidget *chart = window ? window->chartPane(kMarkerPaneLogMag) : nullptr;
    if (error.isEmpty() && chart == nullptr) {
        error = QStringLiteral("logmag pane missing");
    }
    if (error.isEmpty()) {
        const QPoint local = firstVisibleTracePoint(chart, TraceStyleSlot::Primary);
        error = driveChartPopup(chart, local, [&](QMenu *popup) -> QString {
            if (popup->objectName() != QStringLiteral("traceContextMenu")
                && findSubMenu(popup, QStringLiteral("Mode")) == nullptr) {
                return QStringLiteral("context menu was not the trace menu");
            }
            QMenu *line_style = findSubMenu(popup, QStringLiteral("Line Style"));
            QMenu *line_size = findSubMenu(popup, QStringLiteral("Line Size"));
            QAction *dashed = findMenuAction(line_style, QStringLiteral("Dashed"));
            QAction *size = findMenuAction(line_size, QStringLiteral("3.0 px"));
            if (dashed == nullptr || size == nullptr) {
                return QStringLiteral("marker-only Line Style or Line Size action missing");
            }
            if (dashed->isEnabled() || size->isEnabled() || (line_style != nullptr && line_style->isEnabled())
                || (line_size != nullptr && line_size->isEnabled())) {
                return QStringLiteral("line actions stayed enabled on a marker-only trace");
            }
            dashed->trigger();
            size->trigger();
            QApplication::processEvents();
            return {};
        });
    }
    if (error.isEmpty() && window->currentTraceStyles() != before) {
        error = QStringLiteral("triggering a disabled line action changed the marker-only trace");
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s5aThemeChangeThenCancelKeepsThemeRetargetedDefaults()
{
    const auto seed = [](MainWindow &window) -> QString {
        QString seed_error = seedMarkerScenarioState(window);
        if (!seed_error.isEmpty()) {
            return seed_error;
        }
        auto *controller = window.findChild<VnaController *>();
        if (controller == nullptr) {
            return QStringLiteral("VnaController missing");
        }
        MarkerVisualStyle defaults = nanovna::defaultMarkerVisualStyle(nanovna::ChartThemeMode::Dark, 1);
        controller->markers().setVisualStyle(2, defaults);
        QApplication::processEvents();
        QString open = openMarkerStyleFromView(window);
        if (!open.isEmpty()) {
            return open;
        }
        return clickMarkerDialogButton(visibleMarkerStyleDialog(window), QStringLiteral("markerStyleOk"));
    };

    QString error;
    SnapshotPair control;
    {
        auto window = makeScenarioWindow();
        error = seed(*window);
        if (error.isEmpty()) {
            error = switchToLightTheme(*window);
        }
        if (error.isEmpty()) {
            error = requireSeededM1CustomColor(*window, QStringLiteral("after the theme change"));
        }
        if (error.isEmpty()) {
            control = captureThenCloseRestore(window, markerSnapshotHook());
            error = control.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        error = seed(*window);
        if (error.isEmpty()) {
            error = openMarkerStyleFromView(*window);
        }
        if (error.isEmpty()) {
            error = applyMarkerStyleEdit(*window, visibleMarkerStyleDialog(*window), defaultMarkerPreviewEdit());
        }
        if (error.isEmpty()) {
            error = switchToLightTheme(*window);
        }
        if (error.isEmpty()) {
            error = requireOpenDialogSettingsMatchControl(
                control.live, *window, QStringLiteral("settings after theme change"));
        }
        if (error.isEmpty()) {
            error = closeMarkerStyleDialog(visibleMarkerStyleDialog(*window), MarkerStyleClosePath::CancelButton);
        }
        if (error.isEmpty()) {
            error = requireSeededM1CustomColor(*window, QStringLiteral("after Cancel"));
        }
        if (error.isEmpty()) {
            actual = captureThenCloseRestore(window, markerSnapshotHook());
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
        if (error.isEmpty()) {
            auto restored = makeScenarioWindow();
            error = requireSeededM1CustomColor(*restored, QStringLiteral("after close/restore"));
            closeAndDestroy(restored);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(control.live, actual.live, control.restored, actual.restored,
                                    QStringLiteral("theme Cancel"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s5bPlotTypeChangeThenCancelKeepsPlotType()
{
    const QString error = runMarkerCancel(
        [](MainWindow &window) { return openMarkerStyleFromView(window); }, MarkerStyleClosePath::CancelButton,
        defaultMarkerPreviewEdit(), [](MainWindow &window) { return changeLogMagPlotTypeToPhase(window); });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s6LiveSweepWhileOpenThenCancelRestoresStyleNotFrequency()
{
    QString error;
    SnapshotPair control;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedMarkerScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = typeMarkerM1Frequency(*window);
        }
        if (error.isEmpty()) {
            error = injectMarkerLiveSweep(*window);
        }
        if (error.isEmpty()) {
            error = requireMarkerM1Frequency(*window, QStringLiteral("on the control run"));
        }
        if (error.isEmpty()) {
            control = captureThenCloseRestore(window, markerSnapshotHook());
            error = control.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedMarkerScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = openMarkerStyleFromView(*window);
        }
        if (error.isEmpty()) {
            error = applyMarkerStyleEdit(*window, visibleMarkerStyleDialog(*window), defaultMarkerPreviewEdit());
        }
        if (error.isEmpty()) {
            error = applyMarkerStyleEdit(*window, visibleMarkerStyleDialog(*window), secondMarkerPreviewEdit());
        }
        if (error.isEmpty()) {
            error = typeMarkerM1Frequency(*window);
        }
        if (error.isEmpty()) {
            error = injectMarkerLiveSweep(*window);
        }
        if (error.isEmpty()) {
            error = requireMarkerM1Frequency(*window, QStringLiteral("while Marker Style was open"));
        }
        if (error.isEmpty()) {
            error = requireOpenDialogSettingsMatchControl(
                control.live, *window, QStringLiteral("settings after live sweep"));
        }
        if (error.isEmpty()) {
            error = closeMarkerStyleDialog(visibleMarkerStyleDialog(*window), MarkerStyleClosePath::CancelButton);
        }
        if (error.isEmpty()) {
            error = requireMarkerM1Frequency(*window, QStringLiteral("after Cancel"));
        }
        if (error.isEmpty()) {
            auto *controller = window->findChild<VnaController *>();
            const auto m1 = controller != nullptr ? controller->markers().marker(1) : std::nullopt;
            if (!m1.has_value() || m1->visualStyle() != seededMarkerStyle(0)) {
                error = QStringLiteral("Cancel did not restore the seeded M1 style");
            }
        }
        if (error.isEmpty()) {
            actual = captureThenCloseRestore(window, markerSnapshotHook());
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(control.live, actual.live, control.restored, actual.restored,
                                    QStringLiteral("typed frequency Cancel"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s6ReplaySweepWhileOpenThenCancelRestoresStyle()
{
    QString error;
    SnapshotPair control;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedMarkerScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = connectReplay(*window);
        }
        auto *controller = window ? window->findChild<VnaController *>() : nullptr;
        if (error.isEmpty()) {
            QTRY_VERIFY_WITH_TIMEOUT(controller != nullptr && controller->isConnected(), 5000);
            if (controller == nullptr || !controller->isConnected()) {
                error = QStringLiteral("ReplayVNA did not connect");
            }
        }
        QSignalSpy spy(controller, &VnaController::sweepFinished);
        if (error.isEmpty()) {
            error = startReplaySingleSweep(*window, &spy);
        }
        if (error.isEmpty()) {
            QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 1 && controller != nullptr && !controller->isSweeping(), 5000);
            if (spy.count() < 1) {
                error = QStringLiteral("control ReplayVNA sweepFinished did not arrive");
            }
        }
        if (error.isEmpty()) {
            error = typeMarkerM1Frequency(*window);
        }
        if (error.isEmpty()) {
            error = requireMarkerM1Frequency(*window, QStringLiteral("on the control Replay run"));
        }
        if (error.isEmpty()) {
            control = captureThenCloseRestore(window, markerSnapshotHook());
            error = control.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedMarkerScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = openMarkerStyleFromView(*window);
        }
        if (error.isEmpty()) {
            error = applyMarkerStyleEdit(*window, visibleMarkerStyleDialog(*window), defaultMarkerPreviewEdit());
        }
        if (error.isEmpty()) {
            error = applyMarkerStyleEdit(*window, visibleMarkerStyleDialog(*window), secondMarkerPreviewEdit());
        }
        if (error.isEmpty()) {
            error = typeMarkerM1Frequency(*window);
        }
        if (error.isEmpty()) {
            error = connectReplay(*window);
        }
        auto *controller = window ? window->findChild<VnaController *>() : nullptr;
        if (error.isEmpty()) {
            QTRY_VERIFY_WITH_TIMEOUT(controller != nullptr && controller->isConnected(), 5000);
            if (controller == nullptr || !controller->isConnected()) {
                error = QStringLiteral("ReplayVNA did not connect");
            }
        }
        QSignalSpy spy(controller, &VnaController::sweepFinished);
        if (error.isEmpty()) {
            error = startReplaySingleSweep(*window, &spy);
        }
        if (error.isEmpty()) {
            QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 1 && controller != nullptr && !controller->isSweeping(), 5000);
            if (spy.count() < 1) {
                error = QStringLiteral("ReplayVNA sweepFinished did not arrive while Marker Style was open");
            }
        }
        if (error.isEmpty()) {
            error = requireMarkerM1Frequency(*window, QStringLiteral("while Marker Style was open"));
        }
        if (error.isEmpty()) {
            error = requireOpenDialogSettingsMatchControl(
                control.live, *window, QStringLiteral("settings after Replay sweep"));
        }
        if (error.isEmpty()) {
            error = closeMarkerStyleDialog(visibleMarkerStyleDialog(*window), MarkerStyleClosePath::CancelButton);
        }
        if (error.isEmpty()) {
            error = requireMarkerM1Frequency(*window, QStringLiteral("after Replay Cancel"));
        }
        if (error.isEmpty()) {
            actual = captureThenCloseRestore(window, markerSnapshotHook());
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(control.live, actual.live, control.restored, actual.restored,
                                    QStringLiteral("Replay sweep Cancel"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s7WindowCloseDuringPreviewRestoresCommitted()
{
    const QString error = compareCloseDuringMarkerPreview(false);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s7PopOutWindowCloseDuringPreviewRestoresCommitted()
{
    const QString error = compareCloseDuringMarkerPreview(true);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s8OkCommitsEditedValues()
{
    const MarkerStyleEdit first = defaultMarkerPreviewEdit();
    const MarkerStyleEdit second = secondMarkerPreviewEdit();

    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedMarkerScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openMarkerStyleFromView(*window);
    }
    if (error.isEmpty()) {
        error = applyMarkerStyleEdit(*window, visibleMarkerStyleDialog(*window), first);
    }
    if (error.isEmpty()) {
        error = applyMarkerStyleEdit(*window, visibleMarkerStyleDialog(*window), second);
    }
    if (error.isEmpty()) {
        error = clickMarkerDialogButton(visibleMarkerStyleDialog(*window), QStringLiteral("markerStyleOk"));
    }
    if (error.isEmpty()) {
        error = requireCommittedMarkerLiterals(*window, QStringLiteral("after OK"));
    }
    if (error.isEmpty()) {
        window->close();
        QApplication::processEvents();
        error = requireSavedMarkerLiterals(QStringLiteral("after OK close"));
    }
    closeAndDestroy(window);
    if (error.isEmpty()) {
        auto restored = makeScenarioWindow();
        error = requireCommittedMarkerLiterals(*restored, QStringLiteral("in the restored window"));
        if (error.isEmpty()) {
            error = requireSavedMarkerLiterals(QStringLiteral("in the restored QSettings"));
        }
        closeAndDestroy(restored);
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::s9ApplyThenEditThenCancelKeepsAppliedState()
{
    const MarkerStyleEdit applied = defaultMarkerPreviewEdit();
    MarkerStyleEdit second;
    second.marker_id = 1;
    second.size = QStringLiteral("6.5");
    second.shape = static_cast<int>(MarkerShape::Triangle);

    QString error;
    SnapshotPair expected;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedMarkerScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = openMarkerStyleFromView(*window);
        }
        if (error.isEmpty()) {
            error = applyMarkerStyleEdit(*window, visibleMarkerStyleDialog(*window), applied);
        }
        if (error.isEmpty()) {
            error = clickMarkerDialogButton(visibleMarkerStyleDialog(*window), QStringLiteral("markerStyleOk"));
        }
        if (error.isEmpty()) {
            expected = captureThenCloseRestore(window, markerSnapshotHook());
            error = expected.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedMarkerScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openMarkerStyleFromChartMenu(*window, kMarkerPaneLogMag);
    }
    if (error.isEmpty()) {
        error = applyMarkerStyleEdit(*window, visibleMarkerStyleDialog(*window), applied);
    }
    if (error.isEmpty()) {
        error = clickMarkerDialogButton(visibleMarkerStyleDialog(*window), QStringLiteral("markerStyleApply"));
    }
    if (error.isEmpty()) {
        error = applyMarkerStyleEdit(*window, visibleMarkerStyleDialog(*window), second);
    }
    if (error.isEmpty()) {
        error = closeMarkerStyleDialog(visibleMarkerStyleDialog(*window), MarkerStyleClosePath::CancelButton);
    }
    SnapshotPair actual;
    if (error.isEmpty()) {
        actual = captureThenCloseRestore(window, markerSnapshotHook());
        error = actual.error;
    } else {
        closeAndDestroy(window);
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(expected.live, actual.live, expected.restored, actual.restored,
                                    QStringLiteral("Apply then Cancel"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::traceStylePickerCancelEscapeAndCloseRestorePreview()
{
    const PickerClosePath paths[] = {PickerClosePath::CancelButton, PickerClosePath::Escape,
                                     PickerClosePath::WindowClose};
    QString error;
    for (const PickerClosePath path : paths) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedMarkerScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = openTraceStyleFromView(*window);
        }
        const QColor committed = window ? window->currentTraceStyles().primary.lineColor : QColor();
        if (error.isEmpty()) {
            auto *dialog = visibleTraceStyleDialog(*window);
            error = runPickerPreviewCancel(
                dialog != nullptr ? dialog->findChild<QWidget *>(QStringLiteral("traceLineColor")) : nullptr,
                QStringLiteral("traceLineColor"), path,
                [&window]() { return window->currentTraceStyles().primary.lineColor; }, committed);
        }
        if (error.isEmpty()) {
            error = closeTraceStyleDialog(visibleTraceStyleDialog(*window), TraceStyleClosePath::CancelButton);
        }
        closeAndDestroy(window);
        clearProcessSettings();
        if (!error.isEmpty()) {
            break;
        }
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::markerStylePickerCancelEscapeAndCloseRestorePreview()
{
    const PickerClosePath paths[] = {PickerClosePath::CancelButton, PickerClosePath::Escape,
                                     PickerClosePath::WindowClose};
    QString error;
    for (const PickerClosePath path : paths) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedMarkerScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = openMarkerStyleFromView(*window);
        }
        const QColor committed = seededMarkerStyle(0).color;
        if (error.isEmpty()) {
            auto *dialog = visibleMarkerStyleDialog(*window);
            error = runPickerPreviewCancel(
                dialog != nullptr ? dialog->findChild<QWidget *>(QStringLiteral("markerStyleColor")) : nullptr,
                QStringLiteral("markerStyleColor"), path,
                [&window]() {
                    auto *controller = window->findChild<VnaController *>();
                    const auto marker = controller != nullptr ? controller->markers().marker(1) : std::nullopt;
                    return marker.has_value() ? marker->color : QColor();
                },
                committed);
        }
        if (error.isEmpty()) {
            error = closeMarkerStyleDialog(visibleMarkerStyleDialog(*window), MarkerStyleClosePath::CancelButton);
        }
        closeAndDestroy(window);
        clearProcessSettings();
        if (!error.isEmpty()) {
            break;
        }
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::pickerPaletteChangePersistsAfterCancel()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedMarkerScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openMarkerStyleFromView(*window);
    }
    const QColor committed = seededMarkerStyle(0).color;
    if (error.isEmpty()) {
        ModalScenarioWatch watch;
        watch.start([&]() -> QString {
            auto *picker = qobject_cast<GnomeColorPickerDialog *>(QApplication::activeModalWidget());
            if (picker == nullptr) {
                return QStringLiteral("color picker did not open for palette change");
            }
            QString palette_error = choosePickerPalette(picker, ColorPaletteId::GnomeHig);
            if (!palette_error.isEmpty()) {
                closeColorPicker(picker, PickerClosePath::CancelButton);
                return palette_error;
            }
            QSettings settings;
            settings.sync();
            if (nanovna::loadColorPickerPalette(settings) != ColorPaletteId::GnomeHig) {
                closeColorPicker(picker, PickerClosePath::CancelButton);
                return QStringLiteral("palette change was not written immediately");
            }
            return closeColorPicker(picker, PickerClosePath::CancelButton);
        });
        auto *dialog = visibleMarkerStyleDialog(*window);
        const QString click_error =
            clickWidget(dialog != nullptr ? dialog->findChild<QWidget *>(QStringLiteral("markerStyleColor")) : nullptr,
                        QStringLiteral("markerStyleColor"));
        watch.stop();
        QApplication::processEvents();
        if (!click_error.isEmpty()) {
            error = click_error;
        } else {
            error = watch.finishError();
        }
    }
    if (error.isEmpty()) {
        QSettings settings;
        settings.sync();
        if (nanovna::loadColorPickerPalette(settings) != ColorPaletteId::GnomeHig) {
            error = QStringLiteral("cancelled picker did not keep the palette change");
        }
        auto *controller = window->findChild<VnaController *>();
        const auto marker = controller != nullptr ? controller->markers().marker(1) : std::nullopt;
        if (error.isEmpty() && (!marker.has_value() || marker->color.rgb() != committed.rgb())) {
            error = QStringLiteral("palette Cancel changed the marker preview color");
        }
    }
    if (error.isEmpty()) {
        error = requireNoLeakedColorPickers();
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::traceContextOtherCancelKeepsCustomMarkerOnlyColor()
{
    const PickerClosePath paths[] = {PickerClosePath::CancelButton, PickerClosePath::Escape,
                                     PickerClosePath::WindowClose};
    QString error;
    for (const PickerClosePath path : paths) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedMarkerScenarioState(*window);
        }
        const QColor custom_marker(0xe0, 0x1b, 0x24);
        QColor original_line;
        if (error.isEmpty()) {
            TraceStyleSet styles = window->currentTraceStyles();
            original_line = styles.primary.lineColor;
            styles.primary.connected = false;
            styles.primary.markerShape = PointMarkerShape::Point;
            styles.primary.markerUsesLineColor = false;
            styles.primary.markerColor = custom_marker;
            window->setTraceStyles(styles);
            QApplication::processEvents();
        }
        ChartWidget *chart = window ? window->chartPane(kMarkerPaneLogMag) : nullptr;
        if (error.isEmpty() && chart == nullptr) {
            error = QStringLiteral("logmag pane missing");
        }
        if (error.isEmpty()) {
            ModalScenarioWatch watch;
            bool started_at_marker = false;
            bool previewed = false;
            const QPoint local = firstVisibleTracePoint(chart, TraceStyleSlot::Primary);
            const QString trigger = driveChartPopup(chart, local, [&](QMenu *popup) -> QString {
                if (popup->objectName() != QStringLiteral("traceContextMenu")
                    && findSubMenu(popup, QStringLiteral("Mode")) == nullptr) {
                    return QStringLiteral("context menu was not the trace menu");
                }
                QMenu *color_menu = findSubMenu(popup, QStringLiteral("Color"));
                if (color_menu == nullptr) {
                    return QStringLiteral("trace Color menu missing");
                }
                color_menu->popup(popup->mapToGlobal(QPoint(8, 8)));
                QApplication::processEvents();
                QAction *other = findMenuAction(color_menu, QStringLiteral("Other…"));
                watch.start([&]() -> QString {
                    auto *picker = qobject_cast<GnomeColorPickerDialog *>(QApplication::activeModalWidget());
                    if (picker == nullptr) {
                        return QStringLiteral("Other… color picker did not open");
                    }
                    started_at_marker = picker->originalColor().rgb() == custom_marker.rgb();
                    QString swatch_error = clickPickerSwatch(picker, 3, 3);
                    if (!swatch_error.isEmpty()) {
                        closeColorPicker(picker, PickerClosePath::CancelButton);
                        return swatch_error;
                    }
                    previewed = window->currentTraceStyles().primary.resolvedMarkerColor().rgb()
                        == nanovna::colorPaletteSwatch(kDefaultColorPalette, 3, 3).rgb();
                    return closeColorPicker(picker, path);
                });
                const QString other_error = triggerEnabledAction(other, QStringLiteral("Other…"));
                watch.stop();
                QApplication::processEvents();
                if (!other_error.isEmpty()) {
                    return other_error;
                }
                return watch.finishError();
            });
            if (!trigger.isEmpty()) {
                error = trigger;
            }
            if (error.isEmpty() && !started_at_marker) {
                error = QStringLiteral("Other… picker did not start at the custom marker color");
            }
            if (error.isEmpty() && !previewed) {
                error = QStringLiteral("Other… picker did not preview the amber swatch");
            }
        }
        if (error.isEmpty()) {
            const auto live = window->currentTraceStyles().primary;
            if (live.lineColor.rgb() != original_line.rgb() || live.markerColor.rgb() != custom_marker.rgb()
                || live.markerUsesLineColor) {
                error = QStringLiteral("Other… close wiped the custom marker-only color");
            }
            QSettings settings;
            const auto stored = nanovna::loadTraceStyles(settings, window->currentDisplayLayout().theme);
            if (error.isEmpty()
                && (stored.primary.markerColor.rgb() != custom_marker.rgb() || stored.primary.markerUsesLineColor)) {
                error = QStringLiteral("Other… close changed the committed custom marker color");
            }
        }
        if (error.isEmpty()) {
            error = requireNoLeakedColorPickers();
        }
        closeAndDestroy(window);
        clearProcessSettings();
        if (!error.isEmpty()) {
            break;
        }
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogMarkerStyle::pickerCloseLeavesNoLeakedColorPickers()
{
    const PickerClosePath paths[] = {PickerClosePath::CancelButton, PickerClosePath::Escape,
                                     PickerClosePath::WindowClose};
    QString error;
    for (const PickerClosePath path : paths) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedMarkerScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = openMarkerStyleFromView(*window);
        }
        if (error.isEmpty()) {
            auto *dialog = visibleMarkerStyleDialog(*window);
            error = runPickerPreviewCancel(
                dialog != nullptr ? dialog->findChild<QWidget *>(QStringLiteral("markerStyleColor")) : nullptr,
                QStringLiteral("markerStyleColor"), path,
                [&window]() {
                    auto *controller = window->findChild<VnaController *>();
                    const auto marker = controller != nullptr ? controller->markers().marker(1) : std::nullopt;
                    return marker.has_value() ? marker->color : QColor();
                },
                seededMarkerStyle(0).color);
        }
        closeAndDestroy(window);
        clearProcessSettings();
        if (!error.isEmpty()) {
            break;
        }
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

QTEST_MAIN(TestDialogMarkerStyle)
#include "test_dialog_marker_style.moc"
