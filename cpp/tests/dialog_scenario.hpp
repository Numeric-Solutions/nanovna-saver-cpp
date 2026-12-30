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

#pragma once

// Dialog scenario driver.
//
// Cancel sequences compare a control run (same setup, no dialog) with the
// full edit/Cancel sequence. After Cancel, close the MainWindow so
// ~MainWindow persists, then restore a fresh window from QSettings and
// compare again. Open dialogs through real QActions. Drive edits with mouse
// and key events. Helpers return error strings and never assert, so each
// test can end with one QVERIFY2.
//
// Modal helper: start a nested callback with QTimer::singleShot(0) before
// the triggering call. A repeating 30 s watchdog records an error and keeps
// closing leftover modals until stop(). stop() also cancels a pending
// singleShot if no dialog opened. Do not QVERIFY inside the nested callback.

#include "scenario_settings.hpp"
#include "session/VnaController.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/TraceStyle.hpp"
#include "ui/dialogs/GnomeColorPicker.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "ui/main_window.hpp"
#include "ui_snapshot.hpp"

#include <QAbstractSpinBox>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QSignalSpy>
#include <QTimer>
#include <QToolButton>
#include <QWidget>
#include <QtTest>

#include <functional>
#include <memory>
#include <utility>

namespace nanovna::scenario {

inline constexpr int kModalWatchdogMs = 30000;

inline QAction *findActionByText(QWidget *root, const QString &text)
{
    if (root == nullptr) {
        return nullptr;
    }
    for (QAction *action : root->findChildren<QAction *>()) {
        if (action != nullptr && action->text() == text) {
            return action;
        }
    }
    return nullptr;
}

inline QAction *findMenuAction(QMenu *menu, const QString &text)
{
    if (menu == nullptr) {
        return nullptr;
    }
    for (QAction *action : menu->actions()) {
        if (action != nullptr && action->text() == text) {
            return action;
        }
    }
    return nullptr;
}

inline void closeLeftoverModals()
{
    while (QWidget *modal = QApplication::activeModalWidget()) {
        modal->close();
        QApplication::processEvents();
        if (QApplication::activeModalWidget() == modal) {
            break;
        }
    }
}

class ModalScenarioWatch
{
public:
    bool ran = false;
    QString error;

    ModalScenarioWatch()
    {
        watchdog_.setSingleShot(false);
        QObject::connect(&watchdog_, &QTimer::timeout, &watchdog_, [this]() {
            if (error.isEmpty()) {
                error = QStringLiteral("modal watchdog fired");
            }
            closeLeftoverModals();
        });
    }

    ~ModalScenarioWatch() { stop(); }

    ModalScenarioWatch(const ModalScenarioWatch &) = delete;
    ModalScenarioWatch &operator=(const ModalScenarioWatch &) = delete;

    void start(std::function<void()> body)
    {
        ran = false;
        error.clear();
        action_.stop();
        QObject::disconnect(&action_, nullptr, nullptr, nullptr);
        action_.setSingleShot(true);
        QObject::connect(&action_, &QTimer::timeout, &action_,
                         [this, body = std::move(body)]() mutable {
                             ran = true;
                             if (QApplication::activeModalWidget() == nullptr) {
                                 if (error.isEmpty()) {
                                     error = QStringLiteral("modal dialog did not open");
                                 }
                                 return;
                             }
                             body();
                             if (QApplication::activeModalWidget() != nullptr) {
                                 if (error.isEmpty()) {
                                     error = QStringLiteral("modal still open after callback");
                                 }
                                 closeLeftoverModals();
                             }
                         });
        action_.start(0);
        watchdog_.start(kModalWatchdogMs);
    }

    void stop()
    {
        action_.stop();
        watchdog_.stop();
    }

    [[nodiscard]] QString finishError() const
    {
        if (!error.isEmpty()) {
            return error;
        }
        if (!ran) {
            return QStringLiteral("modal callback never ran");
        }
        return {};
    }

private:
    QTimer action_;
    QTimer watchdog_;
};

inline QString triggerEnabledAction(QAction *action, const QString &name)
{
    if (action == nullptr) {
        return QStringLiteral("missing action %1").arg(name);
    }
    if (!action->isEnabled()) {
        return QStringLiteral("action %1 is disabled").arg(name);
    }
    action->trigger();
    QApplication::processEvents();
    return {};
}

inline QString clickWidget(QWidget *widget, const QString &name)
{
    if (widget == nullptr) {
        return QStringLiteral("missing widget %1").arg(name);
    }
    if (!widget->isEnabled() || !widget->isVisible()) {
        return QStringLiteral("widget %1 is hidden or disabled").arg(name);
    }
    QTest::mouseClick(widget, Qt::LeftButton);
    QApplication::processEvents();
    return {};
}

inline QString setCheckBox(QCheckBox *box, bool checked, const QString &name)
{
    if (box == nullptr) {
        return QStringLiteral("missing checkbox %1").arg(name);
    }
    if (box->isChecked() == checked) {
        return {};
    }
    const QString click_error = clickWidget(box, name);
    if (!click_error.isEmpty()) {
        return click_error;
    }
    if (box->isChecked() != checked) {
        box->setFocus();
        QApplication::processEvents();
        QTest::keyClick(box, Qt::Key_Space);
        QApplication::processEvents();
    }
    if (box->isChecked() != checked) {
        return QStringLiteral("checkbox %1 did not become %2")
            .arg(name, checked ? QStringLiteral("checked") : QStringLiteral("unchecked"));
    }
    return {};
}

inline QString typeSpinValue(QDoubleSpinBox *spin, const QString &text, const QString &name)
{
    if (spin == nullptr) {
        return QStringLiteral("missing spin %1").arg(name);
    }
    auto *edit = spin->findChild<QLineEdit *>();
    if (edit == nullptr) {
        return QStringLiteral("spin %1 has no line edit").arg(name);
    }
    edit->setFocus();
    QApplication::processEvents();
    if (!edit->hasFocus()) {
        return QStringLiteral("spin %1 did not take focus").arg(name);
    }
    edit->selectAll();
    QTest::keyClicks(edit, text);
    QApplication::processEvents();
    QTest::keyClick(edit, Qt::Key_Tab);
    QApplication::processEvents();
    return {};
}

inline QString chooseComboData(QComboBox *combo, int data, const QString &name)
{
    if (combo == nullptr) {
        return QStringLiteral("missing combo %1").arg(name);
    }
    const int target = combo->findData(data);
    if (target < 0) {
        return QStringLiteral("combo %1 has no data %2").arg(name).arg(data);
    }
    combo->setFocus();
    QApplication::processEvents();
    const int count = combo->count();
    if (count <= 0) {
        return QStringLiteral("combo %1 is empty").arg(name);
    }
    for (int step = 0; step < count && combo->currentIndex() != target; ++step) {
        const Qt::Key key = combo->currentIndex() < target ? Qt::Key_Down : Qt::Key_Up;
        QTest::keyClick(combo, key);
        QApplication::processEvents();
    }
    if (combo->currentIndex() != target) {
        return QStringLiteral("combo %1 did not reach index %2").arg(name).arg(target);
    }
    return {};
}

inline QString selectTraceListRow(TraceStyleDialog *dialog, TraceStyleSlot slot)
{
    if (dialog == nullptr) {
        return QStringLiteral("trace style dialog missing");
    }
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    if (list == nullptr) {
        return QStringLiteral("traceStyleList missing");
    }
    for (int i = 0; i < list->count(); ++i) {
        QListWidgetItem *item = list->item(i);
        if (item == nullptr || item->data(Qt::UserRole).toInt() != static_cast<int>(slot)) {
            continue;
        }
        const QRect rect = list->visualItemRect(item);
        if (!rect.isValid()) {
            return QStringLiteral("trace list row %1 has no visual rect").arg(i);
        }
        QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());
        QApplication::processEvents();
        if (dialog->selectedSlot() != slot) {
            return QStringLiteral("failed to select trace slot %1").arg(static_cast<int>(slot));
        }
        return {};
    }
    return QStringLiteral("trace slot %1 is not in the list").arg(static_cast<int>(slot));
}

inline TraceStyleSet seededTraceStyles()
{
    TraceStyleSet styles = defaultTraceStyles(ChartThemeMode::Dark);
    styles.primary.lineColor = QColor(0x1c, 0x71, 0xd8);
    styles.primary.lineWidth = 1.5;
    styles.primary.lineStyle = LineStyle::Dashed;
    styles.primary.connected = true;
    styles.primary.markerShape = PointMarkerShape::Circle;
    styles.primary.markerSize = 6.5;
    styles.primary.markerUsesLineColor = false;
    styles.primary.markerColor = QColor(0xe0, 0x1b, 0x24);
    styles.primary.hidden = false;

    styles.reference.lineColor = QColor(0xe5, 0xa5, 0x0a);
    styles.reference.lineWidth = 2.5;
    styles.reference.lineStyle = LineStyle::Dotted;
    styles.reference.connected = true;
    styles.reference.markerShape = PointMarkerShape::Square;
    styles.reference.markerSize = 7.0;
    styles.reference.markerUsesLineColor = false;
    styles.reference.markerColor = QColor(0x26, 0xa2, 0x69);
    styles.reference.hidden = false;

    styles.overlay.lineColor = QColor(0xc6, 0x46, 0x00);
    styles.overlay.lineWidth = 3.5;
    styles.overlay.lineStyle = LineStyle::Solid;
    styles.overlay.connected = false;
    styles.overlay.markerShape = PointMarkerShape::Triangle;
    styles.overlay.markerSize = 8.5;
    styles.overlay.markerUsesLineColor = true;
    styles.overlay.markerColor = styles.overlay.lineColor;
    styles.overlay.hidden = false;

    styles.tertiary.lineColor = QColor(0x61, 0x35, 0x83);
    styles.tertiary.lineWidth = 4.5;
    styles.tertiary.lineStyle = LineStyle::Dashed;
    styles.tertiary.connected = true;
    styles.tertiary.markerShape = PointMarkerShape::Diamond;
    styles.tertiary.markerSize = 9.0;
    styles.tertiary.markerUsesLineColor = false;
    styles.tertiary.markerColor = QColor(0x1a, 0x5f, 0xb4);
    styles.tertiary.hidden = false;
    return styles;
}

inline AxisStyleSettings seededAxisStyle()
{
    AxisStyleSettings style;
    style.showHorizontalGrid = false;
    style.showVerticalGrid = true;
    style.showMinorTicksX = false;
    style.showMinorTicksY = true;
    style.minorTicksPerMajor = 3;
    style.axisFontSizePt = 12.0;
    return style;
}

inline QString seedDistinctScenarioState(MainWindow &window)
{
    window.setTraceStyles(seededTraceStyles());
    window.setAxisStyle(seededAxisStyle());
    QApplication::processEvents();
    if (window.currentTraceStyles() != seededTraceStyles()) {
        return QStringLiteral("seeded trace styles did not stick");
    }
    return {};
}

inline std::unique_ptr<MainWindow> makeSeededWindow(QString *error)
{
    auto window = std::make_unique<MainWindow>();
    window->show();
    QApplication::processEvents();
    const QString seed_error = seedDistinctScenarioState(*window);
    if (!seed_error.isEmpty() && error != nullptr) {
        *error = seed_error;
    }
    return window;
}

inline void closeAndDestroy(std::unique_ptr<MainWindow> &window)
{
    if (!window) {
        return;
    }
    window->close();
    QApplication::processEvents();
    window.reset();
    QApplication::processEvents();
}

struct SnapshotPair {
    UiSnapshot live;
    UiSnapshot restored;
    QString error;
};

inline SnapshotPair captureLiveThenRestore()
{
    SnapshotPair pair;
    auto restored = std::make_unique<MainWindow>();
    restored->show();
    QApplication::processEvents();
    pair.restored = captureUiSnapshot(*restored);
    closeAndDestroy(restored);
    return pair;
}

inline SnapshotPair captureThenCloseRestore(std::unique_ptr<MainWindow> &window)
{
    SnapshotPair pair;
    if (!window) {
        pair.error = QStringLiteral("window missing before capture");
        return pair;
    }
    pair.live = captureUiSnapshot(*window);
    closeAndDestroy(window);
    SnapshotPair restored = captureLiveThenRestore();
    pair.restored = restored.restored;
    return pair;
}

inline QString openTraceStyleFromView(MainWindow &window)
{
    QAction *action = findActionByText(&window, QStringLiteral("Trace Style…"));
    const QString error = triggerEnabledAction(action, QStringLiteral("View Trace Style…"));
    if (!error.isEmpty()) {
        return error;
    }
    auto *dialog = window.findChild<TraceStyleDialog *>();
    if (dialog == nullptr || !dialog->isVisible()) {
        return QStringLiteral("View Trace Style… did not open the dialog");
    }
    return {};
}

inline QString openTraceStyleFromChartMenu(MainWindow &window, int pane_index)
{
    ChartWidget *chart = window.chartPane(pane_index);
    if (chart == nullptr) {
        return QStringLiteral("chart pane %1 missing").arg(pane_index);
    }
    QMenu menu;
    chart->fillContextMenu(&menu);
    QAction *action = findMenuAction(&menu, QStringLiteral("Trace Style…"));
    const QString error = triggerEnabledAction(action, QStringLiteral("chart Trace Style…"));
    if (!error.isEmpty()) {
        return error;
    }
    auto *dialog = window.findChild<TraceStyleDialog *>();
    if (dialog == nullptr || !dialog->isVisible()) {
        return QStringLiteral("chart Trace Style… did not open the dialog");
    }
    return {};
}

inline QString openTraceStyleFromTraceMenu(MainWindow &window, int pane_index, TraceStyleSlot slot)
{
    ChartWidget *chart = window.chartPane(pane_index);
    if (chart == nullptr) {
        return QStringLiteral("chart pane %1 missing").arg(pane_index);
    }
    QMenu menu;
    chart->fillTraceContextMenu(&menu, slot);
    QAction *action = menu.findChild<QAction *>(QStringLiteral("traceContextModify"));
    if (action == nullptr) {
        action = findMenuAction(&menu, QStringLiteral("Modify %1…").arg(chart->traceContextTitle(slot)));
    }
    const QString error = triggerEnabledAction(action, QStringLiteral("trace Modify"));
    if (!error.isEmpty()) {
        return error;
    }
    auto *dialog = window.findChild<TraceStyleDialog *>();
    if (dialog == nullptr || !dialog->isVisible()) {
        return QStringLiteral("trace Modify did not open the dialog");
    }
    return {};
}

enum class TraceStyleClosePath {
    CancelButton,
    Escape,
    WindowClose,
};

inline QString closeTraceStyleDialog(TraceStyleDialog *dialog, TraceStyleClosePath path)
{
    if (dialog == nullptr) {
        return QStringLiteral("trace style dialog missing at close");
    }
    if (path == TraceStyleClosePath::CancelButton) {
        auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("traceStyleCancel"));
        const QString error = clickWidget(cancel, QStringLiteral("traceStyleCancel"));
        if (!error.isEmpty()) {
            return error;
        }
    } else if (path == TraceStyleClosePath::Escape) {
        QTest::keyClick(dialog, Qt::Key_Escape);
        QApplication::processEvents();
    } else {
        dialog->close();
        QApplication::processEvents();
    }
    if (dialog->isVisible()) {
        return QStringLiteral("trace style dialog still visible after close");
    }
    return {};
}

inline QString clickDialogButton(TraceStyleDialog *dialog, const QString &object_name)
{
    if (dialog == nullptr) {
        return QStringLiteral("trace style dialog missing");
    }
    auto *button = dialog->findChild<QPushButton *>(object_name);
    return clickWidget(button, object_name);
}

struct TraceStyleEdit {
    TraceStyleSlot slot = TraceStyleSlot::Primary;
    QString line_width;
    int line_style = -1;
    int marker_shape = -1;
    QString marker_size;
    int hidden = -1;
    int connected = -1;
    int match_line = -1;
    bool change_line_color = false;
    int color_column = 3;
    int color_row = 3;
};

inline QString applyTraceStyleEdit(TraceStyleDialog *dialog, const TraceStyleEdit &edit)
{
    QString error = selectTraceListRow(dialog, edit.slot);
    if (!error.isEmpty()) {
        return error;
    }
    if (!edit.line_width.isEmpty()) {
        error = typeSpinValue(dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth")),
                              edit.line_width, QStringLiteral("traceLineWidth"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.line_style >= 0) {
        error = chooseComboData(dialog->findChild<QComboBox *>(QStringLiteral("traceLineStyle")),
                                edit.line_style, QStringLiteral("traceLineStyle"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.marker_shape >= 0) {
        error = chooseComboData(dialog->findChild<QComboBox *>(QStringLiteral("traceMarkerShape")),
                                edit.marker_shape, QStringLiteral("traceMarkerShape"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (!edit.marker_size.isEmpty()) {
        error = typeSpinValue(dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceMarkerSize")),
                              edit.marker_size, QStringLiteral("traceMarkerSize"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.hidden >= 0) {
        error = setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("traceHidden")),
                            edit.hidden != 0, QStringLiteral("traceHidden"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.connected >= 0) {
        error = setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("traceConnected")),
                            edit.connected != 0, QStringLiteral("traceConnected"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.match_line >= 0) {
        error = setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("traceMatchLineColor")),
                            edit.match_line != 0, QStringLiteral("traceMatchLineColor"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.change_line_color) {
        auto *swatch = dialog->findChild<QWidget *>(QStringLiteral("traceLineColor"));
        if (swatch == nullptr) {
            return QStringLiteral("traceLineColor missing");
        }
        ModalScenarioWatch watch;
        watch.start([edit]() {
            auto *picker =
                qobject_cast<GnomeColorPickerDialog *>(QApplication::activeModalWidget());
            if (picker == nullptr) {
                return;
            }
            auto *button = picker->findChild<QToolButton *>(
                QStringLiteral("gnomeSwatch_%1_%2").arg(edit.color_column).arg(edit.color_row));
            if (button == nullptr) {
                picker->reject();
                return;
            }
            QTest::mouseClick(button, Qt::LeftButton);
            QApplication::processEvents();
            auto *ok = picker->findChild<QPushButton *>(QStringLiteral("gnomeColorPickerOk"));
            if (ok != nullptr) {
                QTest::mouseClick(ok, Qt::LeftButton);
            } else {
                picker->accept();
            }
        });
        QTest::mouseClick(swatch, Qt::LeftButton);
        watch.stop();
        QApplication::processEvents();
        error = watch.finishError();
        if (!error.isEmpty()) {
            return error;
        }
    }
    return {};
}

inline TraceStyle editedTraceStyle(TraceStyle style, const TraceStyleEdit &edit)
{
    if (!edit.line_width.isEmpty()) {
        style.lineWidth = edit.line_width.toDouble();
    }
    if (edit.line_style >= 0) {
        style.lineStyle = static_cast<LineStyle>(edit.line_style);
    }
    if (edit.marker_shape >= 0) {
        style.markerShape = static_cast<PointMarkerShape>(edit.marker_shape);
    }
    if (!edit.marker_size.isEmpty()) {
        style.markerSize = edit.marker_size.toDouble();
    }
    if (edit.hidden >= 0) {
        style.hidden = edit.hidden != 0;
    }
    if (edit.connected >= 0) {
        style.connected = edit.connected != 0;
    }
    if (edit.match_line >= 0) {
        style.markerUsesLineColor = edit.match_line != 0;
    }
    if (edit.change_line_color) {
        style.lineColor = colorPaletteSwatch(kDefaultColorPalette, edit.color_column, edit.color_row);
        if (style.markerUsesLineColor) {
            style.markerColor = style.lineColor;
        }
    }
    return sanitizeTraceStyle(style, style);
}

inline TraceStyleSet applyEditToSet(TraceStyleSet styles, const TraceStyleEdit &edit)
{
    setTraceStyleForSlot(styles, edit.slot, editedTraceStyle(traceStyleForSlot(styles, edit.slot), edit));
    return styles;
}

inline QString waitForNewSweep(VnaController *controller, int timeout_ms)
{
    if (controller == nullptr) {
        return QStringLiteral("controller missing for sweep wait");
    }
    QSignalSpy spy(controller, &VnaController::sweepFinished);
    if (!spy.isValid()) {
        return QStringLiteral("sweepFinished spy is invalid");
    }
    controller->startSweep();
    if (!spy.wait(timeout_ms)) {
        return QStringLiteral("timed out waiting for a new sweepFinished");
    }
    return {};
}

inline SnapshotPair runControlWithoutDialog()
{
    SnapshotPair pair;
    QString error;
    auto window = makeSeededWindow(&error);
    if (!error.isEmpty()) {
        pair.error = error;
        closeAndDestroy(window);
        return pair;
    }
    return captureThenCloseRestore(window);
}

}  // namespace nanovna::scenario
