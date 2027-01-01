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
#include "trace_style_scenario.hpp"
#include "ui/charts/TraceStyle.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "ui/main_window.hpp"
#include "ui_snapshot.hpp"

#include <QApplication>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFile>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QTimer>
#include <QtTest>

#include <functional>

using nanovna::LineStyle;
using nanovna::MainWindow;
using nanovna::PointMarkerShape;
using nanovna::TraceStyleDialog;
using nanovna::VnaController;
using nanovna::TraceStyleSet;
using nanovna::TraceStyleSlot;
using nanovna::scenario::ModalScenarioWatch;
using nanovna::scenario::SnapshotPair;
using nanovna::scenario::TraceStyleClosePath;
using nanovna::scenario::TraceStyleEdit;
using nanovna::scenario::applyEditToSet;
using nanovna::scenario::applyTraceStyleEdit;
using nanovna::scenario::captureThenCloseRestore;
using nanovna::scenario::captureUiSnapshot;
using nanovna::scenario::clearProcessSettings;
using nanovna::scenario::clickDialogButton;
using nanovna::scenario::closeAndDestroy;
using nanovna::scenario::closeTraceStyleDialog;
using nanovna::scenario::hidePrimaryTraceFromContextMenu;
using nanovna::scenario::diffUiSnapshots;
using nanovna::scenario::diffUiSnapshotsPair;
using nanovna::scenario::diffUiSnapshotsPrefix;
using nanovna::scenario::isolatedSettingsPath;
using nanovna::scenario::isolateProcessSettings;
using nanovna::scenario::makeScenarioWindow;
using nanovna::scenario::openTraceStyleFromChartMenu;
using nanovna::scenario::openTraceStyleFromTraceMenu;
using nanovna::scenario::openTraceStyleFromView;
using nanovna::scenario::putReal;
using nanovna::scenario::runCancelScenario;
using nanovna::scenario::saveLayoutTwoByTwo;
using nanovna::scenario::seedDistinctScenarioState;
using nanovna::scenario::seededTraceStyles;
using nanovna::scenario::typeSpinValue;
using nanovna::scenario::visibleTraceStyleDialog;
using nanovna::scenario::UiSnapshot;

class TestDialogTraceStyle : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanupTestCase();
    void snapshotSelfCheckDetectsOneField();
    void snapshotDetectsTinyRealChanges();
    void snapshotCapturesRawUnknownSettingsKey();
    void snapshotCapturesOpenDialogSwatches();
    void typedSpinRejectsValueThatDoesNotTake();
    void colorEditThenTypedEditKeepsFocus();
    void modalWatchReportsCallbackNeverRan();
    void modalWatchReportsDialogDidNotOpen();
    void modalWatchReportsStillOpen();
    void modalWatchReportsWatchdog();
    void modalWatchClosesPopupAlone();
    void modalWatchClosesPopupInsideModal();
    void closeMainWindowWhilePreviewOpenRestoresCommitted();
    void s1CancelFromViewRestoresControlState();
    void s1CancelFromChartMenuRestoresControlState();
    void s1EscapeRestoresControlState();
    void s1WindowCloseRestoresControlState();
    void s2ReopenSameViewKeepsOriginalAndCancelRestores();
    void s2ReopenFromChartMenuKeepsOriginalAndCancelRestores();
    void s2ReopenFromTraceModifyKeepsOriginalAndCancelRestores();
    void s3ResetThenCancelRestoresControlState();
    void s8OkCommitsEditedValues();
    void s9ApplyThenEditThenCancelKeepsAppliedState();
    void cancelScenarioRejectsMissingSteps();
    void cancelScenarioRejectsUnchangedEdit();
    void s4HideQuickEditDuringPreviewKeepsHideAndRestoresPreview();
    void s6ReplaySweepDuringPreviewThenCancelRestoresControlState();
};

namespace {

TraceStyleEdit primaryPreviewEdit()
{
    TraceStyleEdit edit;
    edit.slot = TraceStyleSlot::Primary;
    edit.line_width = QStringLiteral("4.5");
    edit.line_style = static_cast<int>(LineStyle::Dotted);
    edit.marker_shape = static_cast<int>(PointMarkerShape::FilledCircle);
    edit.marker_size = QStringLiteral("7.5");
    edit.hidden = 1;
    edit.connected = 0;
    edit.change_line_color = true;
    edit.color_column = 3;
    edit.color_row = 3;
    edit.change_marker_color = true;
    edit.marker_color_column = 1;
    edit.marker_color_row = 2;
    edit.match_line = 1;
    return edit;
}

TraceStyleEdit overlayPreviewEdit()
{
    TraceStyleEdit edit;
    edit.slot = TraceStyleSlot::Overlay;
    edit.line_width = QStringLiteral("5.5");
    edit.line_style = static_cast<int>(LineStyle::Dashed);
    edit.marker_shape = static_cast<int>(PointMarkerShape::Cross);
    edit.marker_size = QStringLiteral("3.5");
    edit.hidden = 1;
    edit.connected = 1;
    edit.change_line_color = true;
    edit.color_column = 2;
    edit.color_row = 4;
    edit.match_line = 0;
    edit.change_marker_color = true;
    edit.marker_color_column = 4;
    edit.marker_color_row = 1;
    return edit;
}

QString originalsMatchSeed(TraceStyleDialog *dialog)
{
    if (dialog == nullptr) {
        return QStringLiteral("dialog missing while checking originalStyles");
    }
    if (dialog->originalStyles() != seededTraceStyles()) {
        return QStringLiteral("dialog originalStyles changed after reopen");
    }
    return {};
}

QString connectReplayForTraceStyle(MainWindow &window)
{
    auto *connect = window.findChild<QPushButton *>(QStringLiteral("serialConnect"));
    const QString click_error = nanovna::scenario::clickWidget(connect, QStringLiteral("serialConnect"));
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

QString runTraceReplaySweep(MainWindow &window, const QString &context)
{
    auto *controller = window.findChild<VnaController *>();
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    QSignalSpy spy(controller, &VnaController::sweepFinished);
    controller->setSweepRange(1000000, 30000000, 1, 11);
    controller->setSweepMode(nanovna::SweepMode::Single);
    controller->startSweep();
    QApplication::processEvents();
    if (!QTest::qWaitFor([&]() { return spy.count() >= 1 && !controller->isSweeping(); }, 5000)) {
        return QStringLiteral("%1 sweepFinished did not arrive").arg(context);
    }
    return {};
}

QString runTraceCancel(const std::function<QString(MainWindow &)> &open_dialog,
                       TraceStyleClosePath close_path, const TraceStyleEdit &edit,
                       const std::function<QString(MainWindow &)> &after_edit = {},
                       const TraceStyleEdit *second_edit = nullptr)
{
    TraceStyleSet expected = seededTraceStyles();
    return runCancelScenario(
        [](MainWindow &window) { return seedDistinctScenarioState(window); },
        [](MainWindow &window) { return saveLayoutTwoByTwo(window); }, open_dialog,
        [&edit, second_edit, &expected](MainWindow &window) {
            auto *dialog = visibleTraceStyleDialog(window);
            QString error = applyTraceStyleEdit(window, dialog, edit, &expected);
            if (!error.isEmpty() || second_edit == nullptr) {
                return error;
            }
            return applyTraceStyleEdit(window, dialog, *second_edit, &expected);
        },
        after_edit,
        [close_path](MainWindow &window) {
            return closeTraceStyleDialog(visibleTraceStyleDialog(window), close_path);
        });
}

}  // namespace

void TestDialogTraceStyle::initTestCase()
{
    isolateProcessSettings(QStringLiteral("test_dialog_trace_style"));
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
}

void TestDialogTraceStyle::init()
{
    clearProcessSettings();
}

void TestDialogTraceStyle::cleanupTestCase()
{
    const QString path = isolatedSettingsPath();
    QVERIFY2(!path.isEmpty(), "isolated settings path was not recorded");
    nanovna::scenario::removeIsolatedSettingsFiles();
    QVERIFY2(!QFile::exists(path), qPrintable(path));
}

void TestDialogTraceStyle::snapshotSelfCheckDetectsOneField()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedDistinctScenarioState(*window);
    }
    if (error.isEmpty()) {
        const auto first = captureUiSnapshot(*window);
        const auto second = captureUiSnapshot(*window);
        error = diffUiSnapshots(first, second, QStringLiteral("identical capture"));
        if (error.isEmpty() && !first.fields.contains(QStringLiteral("settings.trace.primary.lineWidth"))) {
            error = QStringLiteral("snapshot is missing settings.trace.primary.lineWidth");
        }
        if (error.isEmpty() && !first.fields.contains(QStringLiteral("settings.raw.trace/primary/lineWidth"))) {
            error = QStringLiteral("snapshot is missing raw trace width");
        }
    }
    if (error.isEmpty()) {
        const SnapshotPair restored = captureThenCloseRestore(window);
        error = restored.error;
        if (error.isEmpty()
            && !restored.restored.fields.contains(QStringLiteral("settings.trace.primary.lineWidth"))) {
            error = QStringLiteral("restored snapshot is missing settings.trace.primary.lineWidth");
        }
        if (error.isEmpty()) {
            const auto restored_width =
                restored.restored.fields.constFind(QStringLiteral("settings.trace.primary.lineWidth"));
            if (restored_width == restored.restored.fields.cend()
                || restored_width->text != QStringLiteral("1.5")) {
                error = QStringLiteral("restored settings width was not the seeded 1.5");
            }
        }
    } else {
        closeAndDestroy(window);
    }
    if (error.isEmpty()) {
        clearProcessSettings();
        window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedDistinctScenarioState(*window);
        }
        if (error.isEmpty()) {
            const auto before = captureUiSnapshot(*window);
            TraceStyleSet styles = window->currentTraceStyles();
            styles.primary.lineWidth = 4.0;
            window->setTraceStyles(styles);
            QApplication::processEvents();
            const auto after = captureUiSnapshot(*window);
            const QString diff = diffUiSnapshots(before, after, QStringLiteral("width change"));
            if (!diff.contains(QStringLiteral("live.trace.primary.lineWidth"))) {
                error = diff.isEmpty() ? QStringLiteral("width change produced an empty diff") : diff;
            }
        }
        closeAndDestroy(window);
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::snapshotDetectsTinyRealChanges()
{
    UiSnapshot expected;
    UiSnapshot actual;
    putReal(expected, QStringLiteral("live.calibration.shortL0"), 5.7e-12);
    putReal(actual, QStringLiteral("live.calibration.shortL0"), 0.0);
    const QString cal = diffUiSnapshots(expected, actual, QStringLiteral("tiny cal"));
    QVERIFY2(cal.contains(QStringLiteral("live.calibration.shortL0")), qPrintable(cal));

    putReal(expected, QStringLiteral("drawn.pane[0].range.yMin"), 9e-10);
    putReal(actual, QStringLiteral("drawn.pane[0].range.yMin"), 1e-10);
    const QString delay = diffUiSnapshots(expected, actual, QStringLiteral("tiny delay"));
    QVERIFY2(delay.contains(QStringLiteral("drawn.pane[0].range.yMin")), qPrintable(delay));
}

void TestDialogTraceStyle::snapshotCapturesRawUnknownSettingsKey()
{
    QSettings settings;
    settings.setValue(QStringLiteral("scenario/unknownLeak"), QStringLiteral("preview"));
    settings.sync();

    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedDistinctScenarioState(*window);
    }
    if (error.isEmpty()) {
        const UiSnapshot snapshot = captureUiSnapshot(*window);
        const auto found = snapshot.fields.constFind(QStringLiteral("settings.raw.scenario/unknownLeak"));
        if (found == snapshot.fields.cend() || found->text != QStringLiteral("preview")) {
            error = QStringLiteral("raw unknown settings key was not captured");
        }
        const auto count = snapshot.fields.constFind(QStringLiteral("settings.markerCount"));
        const int stored = settings.value(QStringLiteral("marker/count"), 0).toInt();
        if (error.isEmpty() && (count == snapshot.fields.cend() || count->text != QString::number(stored))) {
            error = QStringLiteral("settings.markerCount did not come from QSettings");
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::snapshotCapturesOpenDialogSwatches()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedDistinctScenarioState(*window);
    }
    UiSnapshot closed;
    UiSnapshot opened;
    if (error.isEmpty()) {
        closed = captureUiSnapshot(*window);
        error = openTraceStyleFromView(*window);
    }
    if (error.isEmpty()) {
        opened = captureUiSnapshot(*window);
        const QString diff = diffUiSnapshots(closed, opened, QStringLiteral("dialog open"));
        if (!diff.contains(QStringLiteral("dialog.trace.lineSwatch"))
            || !opened.fields.contains(QStringLiteral("dialog.trace.markerSwatch"))) {
            error = diff.isEmpty() ? QStringLiteral("open dialog snapshot missed the swatches") : diff;
        }
        const auto swatch = opened.fields.constFind(QStringLiteral("dialog.trace.lineSwatch"));
        if (error.isEmpty()
            && (swatch == opened.fields.cend()
                || swatch->text != seededTraceStyles().primary.lineColor.name(QColor::HexRgb))) {
            error = QStringLiteral("open dialog line swatch did not match the seeded color");
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::typedSpinRejectsValueThatDoesNotTake()
{
    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedDistinctScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openTraceStyleFromView(*window);
    }
    if (error.isEmpty()) {
        auto *dialog = visibleTraceStyleDialog(*window);
        auto *width = dialog != nullptr
                          ? dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth"))
                          : nullptr;
        // 99 is above the line-width maximum, so the spin keeps the previous
        // visible text. Type those keys without a prefix check and require
        // that the rejected typing left the captured width unchanged. "0" can
        // be typed and is below the minimum, so typeSpinValue must report that
        // it did not take.
        if (width == nullptr) {
            error = QStringLiteral("missing spin traceLineWidth");
        } else {
            const double width_before = width->value();
            nanovna::scenario::TypingRequest request;
            request.field.widget = width;
            request.field.name = QStringLiteral("traceLineWidth");
            request.field.committed_updates_per_key = width->keyboardTracking();
            request.text = QStringLiteral("99");
            request.require_committed_unchanged = false;
            error = nanovna::scenario::typeOneKeyAtATime(request);
            if (error.isEmpty()) {
                error = nanovna::scenario::commitTypedField(
                    width, nanovna::scenario::TypingCommit::Tab, nullptr,
                    QStringLiteral("traceLineWidth"));
            }
            if (error.isEmpty() && width->value() != width_before) {
                error = QStringLiteral("rejected typing changed the line width from %1 to %2")
                            .arg(width_before)
                            .arg(width->value());
            }
            if (error.isEmpty()) {
                const QString typed =
                    typeSpinValue(width, QStringLiteral("0"), QStringLiteral("traceLineWidth"));
                if (!typed.contains(QStringLiteral("did not take"))) {
                    error = typed.isEmpty() ? QStringLiteral("width 0 was accepted") : typed;
                }
            }
        }
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::colorEditThenTypedEditKeepsFocus()
{
    TraceStyleEdit edit;
    edit.change_line_color = true;
    edit.color_column = 3;
    edit.color_row = 3;
    edit.line_width = QStringLiteral("4.5");

    QString error;
    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedDistinctScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openTraceStyleFromView(*window);
    }
    TraceStyleSet expected = seededTraceStyles();
    if (error.isEmpty()) {
        // Color first, then a typed width, which is the focus handoff under test.
        TraceStyleEdit color_only;
        color_only.change_line_color = true;
        color_only.color_column = edit.color_column;
        color_only.color_row = edit.color_row;
        error = applyTraceStyleEdit(*window, visibleTraceStyleDialog(*window), color_only, &expected);
    }
    if (error.isEmpty()) {
        TraceStyleEdit width_only;
        width_only.line_width = edit.line_width;
        error = applyTraceStyleEdit(*window, visibleTraceStyleDialog(*window), width_only, &expected);
    }
    if (error.isEmpty() && window->currentTraceStyles() != applyEditToSet(seededTraceStyles(), edit)) {
        error = QStringLiteral("color then typed width did not preview");
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::modalWatchReportsCallbackNeverRan()
{
    ModalScenarioWatch watch(200);
    watch.start([]() { return QString(); });
    watch.stop();
    QCOMPARE(watch.finishError(), QStringLiteral("modal callback never ran"));
}

void TestDialogTraceStyle::modalWatchReportsDialogDidNotOpen()
{
    ModalScenarioWatch watch(200);
    watch.start([]() { return QString(); });
    QTRY_VERIFY_WITH_TIMEOUT(watch.ran, 1000);
    watch.stop();
    QCOMPARE(watch.finishError(), QStringLiteral("modal dialog did not open"));
}

void TestDialogTraceStyle::modalWatchReportsStillOpen()
{
    ModalScenarioWatch watch(200);
    watch.start([]() { return QString(); });
    QDialog modal;
    modal.setModal(true);
    modal.show();
    QApplication::processEvents();
    QTRY_VERIFY_WITH_TIMEOUT(!modal.isVisible() || !watch.error.isEmpty(), 1000);
    watch.stop();
    QVERIFY2(watch.finishError().contains(QStringLiteral("modal still open after callback")),
             qPrintable(watch.finishError()));
}

void TestDialogTraceStyle::modalWatchReportsWatchdog()
{
    ModalScenarioWatch watch(40);
    watch.start([&watch]() {
        while (watch.error.isEmpty()) {
            QApplication::processEvents(QEventLoop::AllEvents, 10);
        }
        return watch.error;
    });
    QDialog modal;
    modal.setModal(true);
    modal.exec();
    watch.stop();
    QCOMPARE(watch.finishError(), QStringLiteral("modal watchdog fired"));
}

void TestDialogTraceStyle::modalWatchClosesPopupAlone()
{
    QMenu menu;
    menu.addAction(QStringLiteral("popup"));
    menu.popup(QPoint(8, 8));
    QApplication::processEvents();
    QVERIFY2(QApplication::activePopupWidget() != nullptr, "popup did not open");

    ModalScenarioWatch watch(40);
    watch.start([]() { return QString(); });
    QTRY_VERIFY_WITH_TIMEOUT(QApplication::activePopupWidget() == nullptr, 1000);
    watch.stop();
    QVERIFY2(QApplication::activePopupWidget() == nullptr, "watchdog left a popup open");
}

void TestDialogTraceStyle::modalWatchClosesPopupInsideModal()
{
    ModalScenarioWatch watch(40);
    watch.start([&watch]() {
        while (watch.error.isEmpty()) {
            QApplication::processEvents(QEventLoop::AllEvents, 10);
        }
        return watch.error;
    });
    QDialog modal;
    modal.setModal(true);
    QMenu menu(&modal);
    menu.addAction(QStringLiteral("popup"));
    QTimer::singleShot(0, &modal, [&menu, &modal]() { menu.popup(modal.mapToGlobal(QPoint(8, 8))); });
    modal.exec();
    watch.stop();
    QCOMPARE(watch.finishError(), QStringLiteral("modal watchdog fired"));
    QVERIFY2(QApplication::activePopupWidget() == nullptr, "watchdog left a popup open inside the modal");
    QVERIFY2(QApplication::activeModalWidget() == nullptr, "watchdog left the modal open");
}

void TestDialogTraceStyle::closeMainWindowWhilePreviewOpenRestoresCommitted()
{
    QString error;
    SnapshotPair control;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedDistinctScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = saveLayoutTwoByTwo(*window);
        }
        if (error.isEmpty()) {
            control = captureThenCloseRestore(window);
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
            error = seedDistinctScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = openTraceStyleFromView(*window);
        }
        TraceStyleSet expected = seededTraceStyles();
        if (error.isEmpty()) {
            TraceStyleEdit edit;
            edit.line_width = QStringLiteral("4.5");
            edit.hidden = 1;
            error = applyTraceStyleEdit(*window, visibleTraceStyleDialog(*window), edit, &expected);
        }
        if (error.isEmpty()) {
            const UiSnapshot edited = captureUiSnapshot(*window);
            error = diffUiSnapshotsPrefix(control.live, edited, QStringLiteral("settings.trace."),
                                          QStringLiteral("settings.trace after preview edit"));
        }
        if (error.isEmpty()) {
            error = saveLayoutTwoByTwo(*window);
        }
        if (error.isEmpty()) {
            const UiSnapshot preview = captureUiSnapshot(*window);
            error = diffUiSnapshotsPrefix(control.live, preview, QStringLiteral("settings.trace."),
                                          QStringLiteral("settings.trace while preview open"));
        }
        if (error.isEmpty()) {
            window->close();
            QApplication::processEvents();
            if (window->currentTraceStyles() != seededTraceStyles()) {
                error = QStringLiteral("closing the main window left the trace preview applied");
            }
        }
        if (error.isEmpty()) {
            actual = captureThenCloseRestore(window);
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshots(control.restored, actual.restored,
                                QStringLiteral("close during preview restored"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s1CancelFromViewRestoresControlState()
{
    const TraceStyleEdit overlay = overlayPreviewEdit();
    const QString error =
        runTraceCancel([](MainWindow &window) { return openTraceStyleFromView(window); },
                       TraceStyleClosePath::CancelButton, primaryPreviewEdit(), {}, &overlay);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s1CancelFromChartMenuRestoresControlState()
{
    const QString error =
        runTraceCancel([](MainWindow &window) { return openTraceStyleFromChartMenu(window, 1); },
                       TraceStyleClosePath::CancelButton, primaryPreviewEdit());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s1EscapeRestoresControlState()
{
    const QString error = runTraceCancel([](MainWindow &window) { return openTraceStyleFromView(window); },
                                         TraceStyleClosePath::Escape, primaryPreviewEdit());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s1WindowCloseRestoresControlState()
{
    const QString error = runTraceCancel(
        [](MainWindow &window) {
            return openTraceStyleFromTraceMenu(window, 1, TraceStyleSlot::Primary);
        },
        TraceStyleClosePath::WindowClose, primaryPreviewEdit());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s2ReopenSameViewKeepsOriginalAndCancelRestores()
{
    const QString error = runTraceCancel(
        [](MainWindow &window) { return openTraceStyleFromView(window); }, TraceStyleClosePath::Escape,
        primaryPreviewEdit(), [](MainWindow &window) {
            const QString reopen = openTraceStyleFromView(window);
            if (!reopen.isEmpty()) {
                return reopen;
            }
            return originalsMatchSeed(visibleTraceStyleDialog(window));
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s2ReopenFromChartMenuKeepsOriginalAndCancelRestores()
{
    const QString error = runTraceCancel(
        [](MainWindow &window) { return openTraceStyleFromView(window); },
        TraceStyleClosePath::CancelButton, primaryPreviewEdit(), [](MainWindow &window) {
            const QString reopen = openTraceStyleFromChartMenu(window, 1);
            if (!reopen.isEmpty()) {
                return reopen;
            }
            return originalsMatchSeed(visibleTraceStyleDialog(window));
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s2ReopenFromTraceModifyKeepsOriginalAndCancelRestores()
{
    const QString error = runTraceCancel(
        [](MainWindow &window) { return openTraceStyleFromChartMenu(window, 1); },
        TraceStyleClosePath::CancelButton, primaryPreviewEdit(), [](MainWindow &window) {
            const QString reopen = openTraceStyleFromTraceMenu(window, 1, TraceStyleSlot::Overlay);
            if (!reopen.isEmpty()) {
                return reopen;
            }
            return originalsMatchSeed(visibleTraceStyleDialog(window));
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s3ResetThenCancelRestoresControlState()
{
    const QString error = runTraceCancel(
        [](MainWindow &window) { return openTraceStyleFromView(window); },
        TraceStyleClosePath::WindowClose, primaryPreviewEdit(), [](MainWindow &window) {
            return clickDialogButton(visibleTraceStyleDialog(window), QStringLiteral("traceStyleReset"));
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s8OkCommitsEditedValues()
{
    const TraceStyleEdit edit = primaryPreviewEdit();
    const TraceStyleSet expected_styles = applyEditToSet(seededTraceStyles(), edit);

    QString error;
    SnapshotPair expected;
    {
        auto expected_window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedDistinctScenarioState(*expected_window);
        }
        if (error.isEmpty()) {
            expected_window->setTraceStyles(expected_styles);
            QApplication::processEvents();
            error = saveLayoutTwoByTwo(*expected_window);
        }
        if (error.isEmpty()) {
            expected = captureThenCloseRestore(expected_window);
            error = expected.error;
        } else {
            closeAndDestroy(expected_window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    TraceStyleSet preview = seededTraceStyles();
    if (error.isEmpty()) {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedDistinctScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = openTraceStyleFromView(*window);
        }
        if (error.isEmpty()) {
            error = applyTraceStyleEdit(*window, visibleTraceStyleDialog(*window), edit, &preview);
        }
        if (error.isEmpty()) {
            error = saveLayoutTwoByTwo(*window);
        }
        if (error.isEmpty()) {
            error = clickDialogButton(visibleTraceStyleDialog(*window), QStringLiteral("traceStyleOk"));
        }
        if (error.isEmpty() && window->currentTraceStyles() != expected_styles) {
            error = QStringLiteral("OK did not commit the edited trace styles");
        }
        if (error.isEmpty()) {
            actual = captureThenCloseRestore(window);
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(expected.live, actual.live, expected.restored, actual.restored,
                                    QStringLiteral("OK"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s9ApplyThenEditThenCancelKeepsAppliedState()
{
    const TraceStyleEdit applied = primaryPreviewEdit();
    TraceStyleEdit second;
    second.slot = TraceStyleSlot::Primary;
    second.line_width = QStringLiteral("0.5");
    second.line_style = static_cast<int>(LineStyle::Solid);
    second.marker_size = QStringLiteral("11.0");
    second.hidden = 0;
    second.connected = 1;

    QString error;
    SnapshotPair expected;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedDistinctScenarioState(*window);
        }
        if (error.isEmpty()) {
            window->setTraceStyles(applyEditToSet(seededTraceStyles(), applied));
            QApplication::processEvents();
            error = saveLayoutTwoByTwo(*window);
        }
        if (error.isEmpty()) {
            expected = captureThenCloseRestore(window);
            error = expected.error;
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedDistinctScenarioState(*window);
    }
    if (error.isEmpty()) {
        error = openTraceStyleFromChartMenu(*window, 1);
    }
    TraceStyleSet preview = seededTraceStyles();
    if (error.isEmpty()) {
        error = applyTraceStyleEdit(*window, visibleTraceStyleDialog(*window), applied, &preview);
    }
    if (error.isEmpty()) {
        error = clickDialogButton(visibleTraceStyleDialog(*window), QStringLiteral("traceStyleApply"));
    }
    if (error.isEmpty()) {
        error = applyTraceStyleEdit(*window, visibleTraceStyleDialog(*window), second, &preview);
    }
    if (error.isEmpty()) {
        error = saveLayoutTwoByTwo(*window);
    }
    if (error.isEmpty()) {
        error = closeTraceStyleDialog(visibleTraceStyleDialog(*window), TraceStyleClosePath::CancelButton);
    }
    SnapshotPair actual;
    if (error.isEmpty()) {
        actual = captureThenCloseRestore(window);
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

void TestDialogTraceStyle::cancelScenarioRejectsMissingSteps()
{
    const auto seed = [](MainWindow &window) { return seedDistinctScenarioState(window); };
    const auto open = [](MainWindow &window) { return openTraceStyleFromView(window); };
    const auto edit = [](MainWindow &) { return QString(); };
    const auto close = [](MainWindow &window) {
        return closeTraceStyleDialog(visibleTraceStyleDialog(window), TraceStyleClosePath::CancelButton);
    };
    const QString missing_open = runCancelScenario(seed, {}, {}, edit, {}, close);
    QVERIFY2(missing_open.contains(QStringLiteral("missing the open step")), qPrintable(missing_open));
    const QString missing_edit = runCancelScenario(seed, {}, open, {}, {}, close);
    QVERIFY2(missing_edit.contains(QStringLiteral("missing the edit step")), qPrintable(missing_edit));
    const QString missing_close = runCancelScenario(seed, {}, open, edit, {}, {});
    QVERIFY2(missing_close.contains(QStringLiteral("missing the close step")), qPrintable(missing_close));
}

void TestDialogTraceStyle::cancelScenarioRejectsUnchangedEdit()
{
    const auto seed = [](MainWindow &window) { return seedDistinctScenarioState(window); };
    const auto open = [](MainWindow &window) { return openTraceStyleFromView(window); };
    const auto edit = [](MainWindow &) { return QString(); };
    const auto close = [](MainWindow &window) {
        return closeTraceStyleDialog(visibleTraceStyleDialog(window), TraceStyleClosePath::CancelButton);
    };
    const QString unchanged = runCancelScenario(seed, {}, open, edit, {}, close);
    QVERIFY2(unchanged.contains(QStringLiteral("edit did not change the snapshot")), qPrintable(unchanged));
}

void TestDialogTraceStyle::s4HideQuickEditDuringPreviewKeepsHideAndRestoresPreview()
{
    TraceStyleEdit edit;
    edit.line_width = QStringLiteral("4.5");
    edit.line_style = static_cast<int>(LineStyle::Dotted);
    const QString error = runCancelScenario(
        [](MainWindow &window) { return seedDistinctScenarioState(window); },
        [](MainWindow &window) { return hidePrimaryTraceFromContextMenu(window, 1); },
        [](MainWindow &window) { return openTraceStyleFromView(window); },
        [&edit](MainWindow &window) {
            TraceStyleSet expected = seededTraceStyles();
            return applyTraceStyleEdit(window, visibleTraceStyleDialog(window), edit, &expected);
        },
        {},
        [](MainWindow &window) {
            return closeTraceStyleDialog(visibleTraceStyleDialog(window), TraceStyleClosePath::CancelButton);
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s6ReplaySweepDuringPreviewThenCancelRestoresControlState()
{
    QString error;
    SnapshotPair control;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedDistinctScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = saveLayoutTwoByTwo(*window);
        }
        if (error.isEmpty()) {
            error = connectReplayForTraceStyle(*window);
        }
        if (error.isEmpty()) {
            error = runTraceReplaySweep(*window, QStringLiteral("control"));
        }
        if (error.isEmpty()) {
            control = captureThenCloseRestore(window);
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
            error = seedDistinctScenarioState(*window);
        }
        if (error.isEmpty()) {
            error = saveLayoutTwoByTwo(*window);
        }
        if (error.isEmpty()) {
            error = connectReplayForTraceStyle(*window);
        }
        if (error.isEmpty()) {
            error = openTraceStyleFromView(*window);
        }
        TraceStyleSet expected = seededTraceStyles();
        if (error.isEmpty()) {
            error = applyTraceStyleEdit(*window, visibleTraceStyleDialog(*window), primaryPreviewEdit(),
                                        &expected);
        }
        if (error.isEmpty()) {
            error = runTraceReplaySweep(*window, QStringLiteral("Trace Style preview"));
        }
        if (error.isEmpty()) {
            auto *dialog = visibleTraceStyleDialog(*window);
            if (dialog == nullptr || !dialog->isVisible()) {
                error = QStringLiteral("Trace Style closed during the sweep");
            } else if (window->currentTraceStyles() == seededTraceStyles()) {
                error = QStringLiteral("sweep dropped the Trace Style preview");
            }
        }
        if (error.isEmpty()) {
            error = closeTraceStyleDialog(visibleTraceStyleDialog(*window),
                                          TraceStyleClosePath::CancelButton);
        }
        if (error.isEmpty()) {
            actual = captureThenCloseRestore(window);
            error = actual.error;
        } else {
            closeAndDestroy(window);
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPair(control.live, actual.live, control.restored, actual.restored,
                                    QStringLiteral("Trace Style sweep Cancel"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

QTEST_MAIN(TestDialogTraceStyle)
#include "test_dialog_trace_style.moc"
