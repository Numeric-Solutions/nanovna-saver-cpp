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

// Trace Style dialog scenario helpers.
//
// Seeds every trace field with a distinct non-default value, opens the dialog
// through View, chart, or trace actions, and drives each editor with mouse or
// key events. After every individual edit the live chart styles must match
// applyEditToSet() for the edits applied so far.

#include "dialog_scenario.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/TraceStyle.hpp"
#include "ui/dialogs/GnomeColorPicker.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "ui/main_window.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QListWidget>
#include <QPushButton>
#include <QToolButton>

namespace nanovna::scenario {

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

inline QString saveLayoutTwoByTwo(MainWindow &window)
{
    return triggerViewAction(window, QStringLiteral("Layout 2×2"));
}

inline QString hidePrimaryTraceFromContextMenu(MainWindow &window, int pane_index = 1)
{
    ChartWidget *chart = window.chartPane(pane_index);
    if (chart == nullptr) {
        return QStringLiteral("chart pane %1 missing").arg(pane_index);
    }
    QMenu menu;
    chart->fillTraceContextMenu(&menu, TraceStyleSlot::Primary);
    QAction *hide = menu.findChild<QAction *>(QStringLiteral("traceContextHide"));
    if (hide == nullptr) {
        hide = findMenuAction(&menu, QStringLiteral("Hide %1").arg(chart->traceContextTitle(TraceStyleSlot::Primary)));
    }
    return triggerEnabledAction(hide, QStringLiteral("trace Hide"));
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

inline QString openTraceStyleFromView(MainWindow &window)
{
    const QString error = triggerViewAction(window, QStringLiteral("Trace Style…"));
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
        const QString error = sendEscapeToFocusedControl(dialog);
        if (!error.isEmpty()) {
            return error;
        }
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
    bool change_marker_color = false;
    int marker_color_column = 1;
    int marker_color_row = 2;
};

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
    if (edit.change_line_color) {
        style.lineColor = colorPaletteSwatch(kDefaultColorPalette, edit.color_column, edit.color_row);
        if (style.markerUsesLineColor) {
            style.markerColor = style.lineColor;
        }
    }
    if (edit.change_marker_color) {
        style.markerUsesLineColor = false;
        style.markerColor =
            colorPaletteSwatch(kDefaultColorPalette, edit.marker_color_column, edit.marker_color_row);
    }
    if (edit.match_line >= 0) {
        style.markerUsesLineColor = edit.match_line != 0;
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

inline QString requireLivePreview(MainWindow &window, const TraceStyleSet &expected, const QString &field)
{
    if (window.currentTraceStyles() != expected) {
        return QStringLiteral("live preview did not match %1").arg(field);
    }
    return {};
}

inline QString pickPaletteColor(QWidget *swatch, int column, int row, const QString &name)
{
    if (swatch == nullptr) {
        return QStringLiteral("%1 missing").arg(name);
    }
    ModalScenarioWatch watch;
    watch.start([column, row, name]() -> QString {
        auto *picker = qobject_cast<GnomeColorPickerDialog *>(QApplication::activeModalWidget());
        if (picker == nullptr) {
            return QStringLiteral("color picker did not open for %1").arg(name);
        }
        auto *button =
            picker->findChild<QToolButton *>(QStringLiteral("gnomeSwatch_%1_%2").arg(column).arg(row));
        if (button == nullptr) {
            picker->reject();
            return QStringLiteral("missing swatch gnomeSwatch_%1_%2").arg(column).arg(row);
        }
        QTest::mouseClick(button, Qt::LeftButton);
        QApplication::processEvents();
        auto *ok = picker->findChild<QPushButton *>(QStringLiteral("gnomeColorPickerOk"));
        if (ok == nullptr) {
            picker->reject();
            return QStringLiteral("gnomeColorPickerOk missing");
        }
        QTest::mouseClick(ok, Qt::LeftButton);
        QApplication::processEvents();
        return {};
    });
    const QString click_error = clickWidget(swatch, name);
    watch.stop();
    QApplication::processEvents();
    if (!click_error.isEmpty()) {
        return click_error;
    }
    const QString watch_error = watch.finishError();
    if (!watch_error.isEmpty()) {
        return watch_error;
    }
    reactivateDialog(swatch->window());
    const QColor expected = colorPaletteSwatch(kDefaultColorPalette, column, row);
    auto *button = qobject_cast<QPushButton *>(swatch);
    if (button == nullptr || button->text() != expected.name(QColor::HexRgb)) {
        return QStringLiteral("%1 did not take %2").arg(name, expected.name(QColor::HexRgb));
    }
    return {};
}

inline QString applyTraceStyleEdit(MainWindow &window, TraceStyleDialog *dialog, const TraceStyleEdit &edit,
                                   TraceStyleSet *expected)
{
    reactivateDialog(dialog);
    QString error = selectTraceListRow(dialog, edit.slot);
    if (!error.isEmpty()) {
        return error;
    }
    TraceStyleSet running = expected != nullptr ? *expected : window.currentTraceStyles();

    const auto commit_field = [&](const TraceStyleEdit &step, const QString &field) -> QString {
        running = applyEditToSet(running, step);
        if (expected != nullptr) {
            *expected = running;
        }
        return requireLivePreview(window, running, field);
    };

    if (!edit.line_width.isEmpty()) {
        error = typeSpinValue(dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceLineWidth")),
                              edit.line_width, QStringLiteral("traceLineWidth"));
        if (error.isEmpty()) {
            TraceStyleEdit step;
            step.slot = edit.slot;
            step.line_width = edit.line_width;
            error = commit_field(step, QStringLiteral("line width"));
        }
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.line_style >= 0) {
        error = chooseComboData(dialog->findChild<QComboBox *>(QStringLiteral("traceLineStyle")),
                                edit.line_style, QStringLiteral("traceLineStyle"));
        if (error.isEmpty()) {
            TraceStyleEdit step;
            step.slot = edit.slot;
            step.line_style = edit.line_style;
            error = commit_field(step, QStringLiteral("line style"));
        }
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.marker_shape >= 0) {
        error = chooseComboData(dialog->findChild<QComboBox *>(QStringLiteral("traceMarkerShape")),
                                edit.marker_shape, QStringLiteral("traceMarkerShape"));
        if (error.isEmpty()) {
            TraceStyleEdit step;
            step.slot = edit.slot;
            step.marker_shape = edit.marker_shape;
            error = commit_field(step, QStringLiteral("marker shape"));
        }
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (!edit.marker_size.isEmpty()) {
        error = typeSpinValue(dialog->findChild<QDoubleSpinBox *>(QStringLiteral("traceMarkerSize")),
                              edit.marker_size, QStringLiteral("traceMarkerSize"));
        if (error.isEmpty()) {
            TraceStyleEdit step;
            step.slot = edit.slot;
            step.marker_size = edit.marker_size;
            error = commit_field(step, QStringLiteral("marker size"));
        }
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.hidden >= 0) {
        error = setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("traceHidden")), edit.hidden != 0,
                            QStringLiteral("traceHidden"));
        if (error.isEmpty()) {
            TraceStyleEdit step;
            step.slot = edit.slot;
            step.hidden = edit.hidden;
            error = commit_field(step, QStringLiteral("hide trace"));
        }
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.connected >= 0) {
        error = setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("traceConnected")),
                            edit.connected != 0, QStringLiteral("traceConnected"));
        if (error.isEmpty()) {
            TraceStyleEdit step;
            step.slot = edit.slot;
            step.connected = edit.connected;
            error = commit_field(step, QStringLiteral("connected"));
        }
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.change_line_color) {
        error = pickPaletteColor(dialog->findChild<QWidget *>(QStringLiteral("traceLineColor")),
                                 edit.color_column, edit.color_row, QStringLiteral("traceLineColor"));
        if (error.isEmpty()) {
            TraceStyleEdit step;
            step.slot = edit.slot;
            step.change_line_color = true;
            step.color_column = edit.color_column;
            step.color_row = edit.color_row;
            error = commit_field(step, QStringLiteral("line color"));
        }
        if (!error.isEmpty()) {
            return error;
        }
    }
    const auto apply_match = [&]() -> QString {
        if (edit.match_line < 0) {
            return {};
        }
        QString match_error =
            setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("traceMatchLineColor")),
                        edit.match_line != 0, QStringLiteral("traceMatchLineColor"));
        if (!match_error.isEmpty()) {
            return match_error;
        }
        TraceStyleEdit step;
        step.slot = edit.slot;
        step.match_line = edit.match_line;
        return commit_field(step, QStringLiteral("match line color"));
    };
    if (edit.match_line == 0) {
        error = apply_match();
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.change_marker_color) {
        error = pickPaletteColor(dialog->findChild<QWidget *>(QStringLiteral("traceMarkerColor")),
                                 edit.marker_color_column, edit.marker_color_row,
                                 QStringLiteral("traceMarkerColor"));
        if (error.isEmpty()) {
            TraceStyleEdit step;
            step.slot = edit.slot;
            step.change_marker_color = true;
            step.marker_color_column = edit.marker_color_column;
            step.marker_color_row = edit.marker_color_row;
            error = commit_field(step, QStringLiteral("marker color"));
        }
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.match_line == 1) {
        error = apply_match();
        if (!error.isEmpty()) {
            return error;
        }
    }
    return {};
}

inline TraceStyleDialog *visibleTraceStyleDialog(MainWindow &window)
{
    auto *dialog = window.findChild<TraceStyleDialog *>();
    if (dialog == nullptr || !dialog->isVisible()) {
        return nullptr;
    }
    return dialog;
}

}  // namespace nanovna::scenario
