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
#include "ui/charts/TraceStyle.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "ui/main_window.hpp"
#include "ui_snapshot.hpp"

#include <QApplication>
#include <QtTest>

#include <functional>

using nanovna::ChartThemeMode;
using nanovna::LineStyle;
using nanovna::MainWindow;
using nanovna::PointMarkerShape;
using nanovna::TraceStyleDialog;
using nanovna::TraceStyleSet;
using nanovna::TraceStyleSlot;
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
using nanovna::scenario::diffUiSnapshots;
using nanovna::scenario::diffUiSnapshotsPair;
using nanovna::scenario::isolateProcessSettings;
using nanovna::scenario::makeSeededWindow;
using nanovna::scenario::openTraceStyleFromChartMenu;
using nanovna::scenario::openTraceStyleFromTraceMenu;
using nanovna::scenario::openTraceStyleFromView;
using nanovna::scenario::runControlWithoutDialog;
using nanovna::scenario::seededTraceStyles;

class TestDialogTraceStyle : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void snapshotSelfCheckDetectsOneField();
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
    edit.hidden = 0;
    edit.connected = 0;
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
    edit.connected = 1;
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

QString runCancelSequence(const std::function<QString(MainWindow &)> &open_dialog,
                          TraceStyleClosePath close_path, const TraceStyleEdit &edit,
                          const std::function<QString(MainWindow &, TraceStyleDialog *)> &after_edit,
                          const TraceStyleEdit *second_edit = nullptr)
{
    const SnapshotPair control = runControlWithoutDialog();
    if (!control.error.isEmpty()) {
        return control.error;
    }
    clearProcessSettings();

    QString error;
    auto window = makeSeededWindow(&error);
    if (!error.isEmpty()) {
        closeAndDestroy(window);
        return error;
    }
    error = open_dialog(*window);
    if (!error.isEmpty()) {
        closeAndDestroy(window);
        return error;
    }
    auto *dialog = window->findChild<TraceStyleDialog *>();
    error = applyTraceStyleEdit(dialog, edit);
    if (!error.isEmpty()) {
        closeAndDestroy(window);
        return error;
    }
    if (second_edit != nullptr) {
        error = applyTraceStyleEdit(dialog, *second_edit);
        if (!error.isEmpty()) {
            closeAndDestroy(window);
            return error;
        }
    }
    if (window->currentTraceStyles() == seededTraceStyles()) {
        closeAndDestroy(window);
        return QStringLiteral("trace style edit did not preview on the live charts");
    }
    QString extra;
    if (after_edit) {
        extra = after_edit(*window, dialog);
        dialog = window->findChild<TraceStyleDialog *>();
    }
    error = closeTraceStyleDialog(dialog, close_path);
    if (!error.isEmpty()) {
        closeAndDestroy(window);
        return extra.isEmpty() ? error : extra + QLatin1Char('\n') + error;
    }
    const SnapshotPair actual = captureThenCloseRestore(window);
    if (!actual.error.isEmpty()) {
        return extra.isEmpty() ? actual.error : extra + QLatin1Char('\n') + actual.error;
    }
    const QString diff = diffUiSnapshotsPair(control.live, actual.live, control.restored,
                                             actual.restored, QStringLiteral("Cancel"));
    if (extra.isEmpty()) {
        return diff;
    }
    if (diff.isEmpty()) {
        return extra;
    }
    return extra + QLatin1Char('\n') + diff;
}

}  // namespace

void TestDialogTraceStyle::initTestCase()
{
    nanovna::scenario::isolateProcessSettings(QStringLiteral("test_dialog_trace_style"));
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
}

void TestDialogTraceStyle::init()
{
    clearProcessSettings();
}

void TestDialogTraceStyle::snapshotSelfCheckDetectsOneField()
{
    QString error;
    auto window = makeSeededWindow(&error);
    if (error.isEmpty()) {
        const auto first = captureUiSnapshot(*window);
        const auto second = captureUiSnapshot(*window);
        error = diffUiSnapshots(first, second, QStringLiteral("identical capture"));
        if (error.isEmpty() && !first.fields.contains(QStringLiteral("settings.trace.primary.lineWidth"))) {
            error = QStringLiteral("snapshot is missing settings.trace.primary.lineWidth");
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
        window = makeSeededWindow(&error);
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

void TestDialogTraceStyle::s1CancelFromViewRestoresControlState()
{
    const TraceStyleEdit overlay = overlayPreviewEdit();
    const QString error = runCancelSequence(
        [](MainWindow &window) { return openTraceStyleFromView(window); },
        TraceStyleClosePath::CancelButton, primaryPreviewEdit(), {}, &overlay);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s1CancelFromChartMenuRestoresControlState()
{
    const QString error = runCancelSequence(
        [](MainWindow &window) { return openTraceStyleFromChartMenu(window, 1); },
        TraceStyleClosePath::CancelButton, primaryPreviewEdit(), {});
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s1EscapeRestoresControlState()
{
    const QString error = runCancelSequence(
        [](MainWindow &window) { return openTraceStyleFromView(window); },
        TraceStyleClosePath::Escape, primaryPreviewEdit(), {});
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s1WindowCloseRestoresControlState()
{
    const QString error = runCancelSequence(
        [](MainWindow &window) { return openTraceStyleFromTraceMenu(window, 1, TraceStyleSlot::Primary); },
        TraceStyleClosePath::WindowClose, primaryPreviewEdit(), {});
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s2ReopenSameViewKeepsOriginalAndCancelRestores()
{
    const QString error = runCancelSequence(
        [](MainWindow &window) { return openTraceStyleFromView(window); },
        TraceStyleClosePath::Escape, primaryPreviewEdit(),
        [](MainWindow &window, TraceStyleDialog *dialog) {
            QString reopen = openTraceStyleFromView(window);
            if (!reopen.isEmpty()) {
                return reopen;
            }
            return originalsMatchSeed(dialog);
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s2ReopenFromChartMenuKeepsOriginalAndCancelRestores()
{
    const QString error = runCancelSequence(
        [](MainWindow &window) { return openTraceStyleFromView(window); },
        TraceStyleClosePath::CancelButton, primaryPreviewEdit(),
        [](MainWindow &window, TraceStyleDialog *dialog) {
            QString reopen = openTraceStyleFromChartMenu(window, 1);
            if (!reopen.isEmpty()) {
                return reopen;
            }
            return originalsMatchSeed(dialog);
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s2ReopenFromTraceModifyKeepsOriginalAndCancelRestores()
{
    const QString error = runCancelSequence(
        [](MainWindow &window) { return openTraceStyleFromChartMenu(window, 1); },
        TraceStyleClosePath::CancelButton, primaryPreviewEdit(),
        [](MainWindow &window, TraceStyleDialog *dialog) {
            QString reopen = openTraceStyleFromTraceMenu(window, 1, TraceStyleSlot::Overlay);
            if (!reopen.isEmpty()) {
                return reopen;
            }
            return originalsMatchSeed(dialog);
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s3ResetThenCancelRestoresControlState()
{
    const QString error = runCancelSequence(
        [](MainWindow &window) { return openTraceStyleFromView(window); },
        TraceStyleClosePath::WindowClose, primaryPreviewEdit(),
        [](MainWindow &, TraceStyleDialog *dialog) {
            return clickDialogButton(dialog, QStringLiteral("traceStyleReset"));
        });
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogTraceStyle::s8OkCommitsEditedValues()
{
    TraceStyleEdit edit = primaryPreviewEdit();
    edit.change_line_color = true;
    edit.color_column = 3;
    edit.color_row = 3;
    const TraceStyleSet expected_styles = applyEditToSet(seededTraceStyles(), edit);

    QString error;
    SnapshotPair expected;
    {
        auto expected_window = makeSeededWindow(&error);
        if (error.isEmpty()) {
            expected_window->setTraceStyles(expected_styles);
            QApplication::processEvents();
            expected = captureThenCloseRestore(expected_window);
            error = expected.error;
        } else {
            closeAndDestroy(expected_window);
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    if (error.isEmpty()) {
        auto window = makeSeededWindow(&error);
        if (error.isEmpty()) {
            error = openTraceStyleFromView(*window);
        }
        if (error.isEmpty()) {
            auto *dialog = window->findChild<TraceStyleDialog *>();
            error = applyTraceStyleEdit(dialog, edit);
            if (error.isEmpty()) {
                error = clickDialogButton(dialog, QStringLiteral("traceStyleOk"));
            }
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

    QString error;
    SnapshotPair expected;
    {
        auto window = makeSeededWindow(&error);
        if (error.isEmpty()) {
            window->setTraceStyles(applyEditToSet(seededTraceStyles(), applied));
            QApplication::processEvents();
            expected = captureThenCloseRestore(window);
        } else {
            closeAndDestroy(window);
        }
    }
    clearProcessSettings();

    auto window = makeSeededWindow(&error);
    if (error.isEmpty()) {
        error = openTraceStyleFromChartMenu(*window, 1);
    }
    auto *dialog = window ? window->findChild<TraceStyleDialog *>() : nullptr;
    if (error.isEmpty()) {
        error = applyTraceStyleEdit(dialog, applied);
    }
    if (error.isEmpty()) {
        error = clickDialogButton(dialog, QStringLiteral("traceStyleApply"));
    }
    if (error.isEmpty()) {
        error = applyTraceStyleEdit(dialog, second);
    }
    if (error.isEmpty()) {
        error = closeTraceStyleDialog(dialog, TraceStyleClosePath::CancelButton);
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

QTEST_MAIN(TestDialogTraceStyle)
#include "test_dialog_trace_style.moc"
