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

// Marker Style dialog, color-picker, and trace/marker quick-edit helpers.
//
// captureMarkerUiSnapshot() records committed loadMarkerStyles(), live
// controller marker visual fields, chart-drawn resolvedFrequencyMarkerColor,
// the color-picker palette, raw marker/* QSettings keys, and the open Marker
// Style dialog list, swatch, and originalMarkers(). Frequency, visibility,
// and name stay in the live marker data fields so Cancel can restore style
// without freezing a sweep-moved frequency.
//
// The color-picker palette is written as soon as the Palette combo changes,
// even if the picker is later cancelled. Sequences that change the palette
// must repeat that change in the control run.

#include "axis_settings_scenario.hpp"
#include "dialog_scenario.hpp"
#include "session/SessionSettings.hpp"
#include "session/VnaController.hpp"
#include "trace_style_scenario.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/MarkerModel.hpp"
#include "ui/charts/MarkerStyle.hpp"
#include "ui/charts/TraceStyle.hpp"
#include "ui/dialogs/ColorPaletteGrid.hpp"
#include "ui/dialogs/GnomeColorPicker.hpp"
#include "ui/dialogs/MarkerStyleDialog.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "ui/main_window.hpp"
#include "ui_snapshot.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QToolButton>

namespace nanovna::scenario {

inline constexpr int kMarkerPaneLogMag = 1;

inline MarkerVisualStyle seededMarkerStyle(int index)
{
    MarkerVisualStyle style;
    if (index == 0) {
        style.color = QColor(0xe0, 0x1b, 0x24);
        style.shape = MarkerShape::Circle;
        style.size = 11.5;
        style.colorCustomized = true;
        style.matchLineColor = false;
    } else {
        style.color = QColor(0x1a, 0x5f, 0xb4);
        style.shape = MarkerShape::Square;
        style.size = 13.0;
        style.colorCustomized = true;
        style.matchLineColor = false;
    }
    return style;
}

inline void captureMarkerDialogLayer(UiSnapshot &snapshot, MainWindow &window)
{
    auto *dialog = window.findChild<MarkerStyleDialog *>();
    const bool open = dialog != nullptr && dialog->isVisible();
    putBool(snapshot, QStringLiteral("dialog.marker.open"), open);
    if (!open) {
        return;
    }
    const auto originals = dialog->originalMarkers();
    putInt(snapshot, QStringLiteral("dialog.marker.originalCount"), static_cast<int>(originals.size()));
    for (std::size_t i = 0; i < originals.size(); ++i) {
        putMarkerVisual(snapshot, QStringLiteral("dialog.marker.original[%1]").arg(static_cast<int>(i)),
                        originals[i]);
    }
    const auto current = dialog->markers();
    putInt(snapshot, QStringLiteral("dialog.marker.currentCount"), static_cast<int>(current.size()));
    for (std::size_t i = 0; i < current.size(); ++i) {
        putMarkerVisual(snapshot, QStringLiteral("dialog.marker.current[%1]").arg(static_cast<int>(i)),
                        current[i]);
    }
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("markerStyleList"));
    putInt(snapshot, QStringLiteral("dialog.marker.listCount"), list != nullptr ? list->count() : -1);
    if (list != nullptr) {
        for (int i = 0; i < list->count(); ++i) {
            const QListWidgetItem *item = list->item(i);
            putText(snapshot, QStringLiteral("dialog.marker.list[%1]").arg(i),
                    item != nullptr ? item->text() : QString());
        }
    }
    auto *color = dialog->findChild<QPushButton *>(QStringLiteral("markerStyleColor"));
    auto *shape = dialog->findChild<QComboBox *>(QStringLiteral("markerStyleShape"));
    auto *size = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("markerStyleSize"));
    auto *match = dialog->findChild<QCheckBox *>(QStringLiteral("markerMatchLineColor"));
    putText(snapshot, QStringLiteral("dialog.marker.swatch"),
            color != nullptr ? color->text() : QStringLiteral("missing"));
    putBool(snapshot, QStringLiteral("dialog.marker.swatchEnabled"), color != nullptr && color->isEnabled());
    putInt(snapshot, QStringLiteral("dialog.marker.shape"),
           shape != nullptr ? shape->currentData().toInt() : -1);
    putReal(snapshot, QStringLiteral("dialog.marker.size"), size != nullptr ? size->value() : -1.0);
    putBool(snapshot, QStringLiteral("dialog.marker.matchLine"), match != nullptr && match->isChecked());
}

inline UiSnapshot captureMarkerUiSnapshot(MainWindow &window)
{
    UiSnapshot snapshot = captureUiSnapshot(window);
    captureMarkerDialogLayer(snapshot, window);
    QSettings settings;
    settings.sync();
    const QStringList keys = settings.allKeys();
    int marker_keys = 0;
    for (const QString &key : keys) {
        if (key.startsWith(QStringLiteral("marker/"))) {
            ++marker_keys;
            putText(snapshot, QStringLiteral("settings.markerRaw.") + key, settingsValueText(settings.value(key)));
        }
    }
    putInt(snapshot, QStringLiteral("settings.markerRawCount"), marker_keys);
    return snapshot;
}

inline SnapshotHook markerSnapshotHook()
{
    return [](MainWindow &window) { return captureMarkerUiSnapshot(window); };
}

inline MarkerStyleDialog *visibleMarkerStyleDialog(MainWindow &window)
{
    auto *dialog = window.findChild<MarkerStyleDialog *>();
    if (dialog == nullptr || !dialog->isVisible()) {
        return nullptr;
    }
    return dialog;
}

inline QString openMarkerStyleFromView(MainWindow &window)
{
    const QString error = triggerViewAction(window, QStringLiteral("Marker Style…"));
    if (!error.isEmpty()) {
        return error;
    }
    if (visibleMarkerStyleDialog(window) == nullptr) {
        return QStringLiteral("View Marker Style… did not open the dialog");
    }
    return {};
}

inline QString openMarkerStyleFromPanel(MainWindow &window)
{
    auto *button = window.findChild<QPushButton *>(QStringLiteral("markerStyle"));
    const QString error = clickWidget(button, QStringLiteral("markerStyle"));
    if (!error.isEmpty()) {
        return error;
    }
    if (visibleMarkerStyleDialog(window) == nullptr) {
        return QStringLiteral("panel Marker Style… did not open the dialog");
    }
    return {};
}

inline QString openMarkerStyleFromChartMenu(MainWindow &window, int pane_index)
{
    ChartWidget *chart = window.chartPane(pane_index);
    if (chart == nullptr) {
        return QStringLiteral("chart pane %1 missing").arg(pane_index);
    }
    QMenu menu;
    chart->fillContextMenu(&menu);
    QAction *action = findMenuAction(&menu, QStringLiteral("Marker Style…"));
    const QString error = triggerEnabledAction(action, QStringLiteral("chart Marker Style…"));
    if (!error.isEmpty()) {
        return error;
    }
    if (visibleMarkerStyleDialog(window) == nullptr) {
        return QStringLiteral("chart Marker Style… did not open the dialog");
    }
    return {};
}

enum class MarkerStyleClosePath {
    CancelButton,
    Escape,
    WindowClose,
};

inline QString closeMarkerStyleDialog(MarkerStyleDialog *dialog, MarkerStyleClosePath path)
{
    if (dialog == nullptr) {
        return QStringLiteral("marker style dialog missing at close");
    }
    if (path == MarkerStyleClosePath::CancelButton) {
        auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("markerStyleCancel"));
        const QString error = clickWidget(cancel, QStringLiteral("markerStyleCancel"));
        if (!error.isEmpty()) {
            return error;
        }
    } else if (path == MarkerStyleClosePath::Escape) {
        const QString error = sendEscapeToFocusedControl(dialog);
        if (!error.isEmpty()) {
            return error;
        }
    } else {
        dialog->close();
        QApplication::processEvents();
    }
    if (dialog->isVisible()) {
        return QStringLiteral("marker style dialog still visible after close");
    }
    return {};
}

inline QString clickMarkerDialogButton(MarkerStyleDialog *dialog, const QString &object_name)
{
    if (dialog == nullptr) {
        return QStringLiteral("marker style dialog missing");
    }
    return clickWidget(dialog->findChild<QPushButton *>(object_name), object_name);
}

inline QString selectMarkerListRow(MarkerStyleDialog *dialog, int marker_id)
{
    if (dialog == nullptr) {
        return QStringLiteral("marker style dialog missing");
    }
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("markerStyleList"));
    if (list == nullptr) {
        return QStringLiteral("markerStyleList missing");
    }
    for (int i = 0; i < list->count(); ++i) {
        QListWidgetItem *item = list->item(i);
        if (item == nullptr || item->data(Qt::UserRole).toInt() != marker_id) {
            continue;
        }
        const QRect rect = list->visualItemRect(item);
        if (!rect.isValid()) {
            return QStringLiteral("marker list row %1 has no visual rect").arg(i);
        }
        QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());
        QApplication::processEvents();
        if (list->currentItem() == nullptr || list->currentItem()->data(Qt::UserRole).toInt() != marker_id) {
            return QStringLiteral("failed to select marker id %1").arg(marker_id);
        }
        return {};
    }
    return QStringLiteral("marker id %1 is not in the list").arg(marker_id);
}

enum class PickerClosePath {
    CancelButton,
    Escape,
    WindowClose,
};

inline QString closeColorPicker(GnomeColorPickerDialog *picker, PickerClosePath path)
{
    if (picker == nullptr) {
        return QStringLiteral("color picker missing at close");
    }
    if (path == PickerClosePath::CancelButton) {
        auto *cancel = picker->findChild<QPushButton *>(QStringLiteral("gnomeColorPickerCancel"));
        const QString error = clickWidget(cancel, QStringLiteral("gnomeColorPickerCancel"));
        if (!error.isEmpty()) {
            return error;
        }
    } else if (path == PickerClosePath::Escape) {
        const QString error = sendEscapeToFocusedControl(picker);
        if (!error.isEmpty()) {
            return error;
        }
    } else {
        picker->close();
        QApplication::processEvents();
    }
    if (QApplication::activeModalWidget() != nullptr) {
        return QStringLiteral("color picker still open after close");
    }
    return {};
}

inline QString clickPickerSwatch(GnomeColorPickerDialog *picker, int column, int row)
{
    if (picker == nullptr) {
        return QStringLiteral("color picker missing");
    }
    auto *button =
        picker->findChild<QToolButton *>(QStringLiteral("gnomeSwatch_%1_%2").arg(column).arg(row));
    if (button == nullptr) {
        return QStringLiteral("missing swatch gnomeSwatch_%1_%2").arg(column).arg(row);
    }
    QTest::mouseClick(button, Qt::LeftButton);
    QApplication::processEvents();
    return {};
}

inline QString choosePickerPalette(GnomeColorPickerDialog *picker, ColorPaletteId palette)
{
    if (picker == nullptr) {
        return QStringLiteral("color picker missing");
    }
    auto *combo = picker->findChild<QComboBox *>(QStringLiteral("gnomePaletteCombo"));
    return chooseComboData(combo, static_cast<int>(palette), QStringLiteral("gnomePaletteCombo"));
}

inline QString requireNoLeakedPickerTimers()
{
    if (QApplication::activeModalWidget() != nullptr) {
        return QStringLiteral("a modal dialog was left open after the picker closed");
    }
    if (QApplication::activePopupWidget() != nullptr) {
        return QStringLiteral("a popup was left open after the picker closed");
    }
    if (QApplication::instance()->findChild<GnomeColorPickerDialog *>() != nullptr) {
        return QStringLiteral("a Gnome color picker was left alive after close");
    }
    return {};
}

struct MarkerStyleEdit {
    int marker_id = 1;
    int shape = -1;
    QString size;
    int match_line = -1;
    bool change_color = false;
    int color_column = 3;
    int color_row = 3;
};

inline QString requireLiveMarkerPreview(MainWindow &window, int marker_id, const MarkerVisualStyle &expected,
                                        const QString &field)
{
    auto *controller = window.findChild<VnaController *>();
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    const auto marker = controller->markers().marker(marker_id);
    if (!marker.has_value()) {
        return QStringLiteral("marker %1 missing during preview").arg(marker_id);
    }
    if (marker->visualStyle() != expected) {
        return QStringLiteral("live marker preview did not match %1").arg(field);
    }
    return {};
}

inline MarkerVisualStyle editedMarkerStyle(MarkerVisualStyle style, const MarkerStyleEdit &edit,
                                           ChartThemeMode theme, int index)
{
    if (edit.shape >= 0) {
        style.shape = static_cast<MarkerShape>(edit.shape);
    }
    if (!edit.size.isEmpty()) {
        style.size = edit.size.toDouble();
    }
    if (edit.change_color) {
        style.matchLineColor = false;
        style.color = colorPaletteSwatch(kDefaultColorPalette, edit.color_column, edit.color_row);
        style.colorCustomized = style.color.rgb() != defaultFrequencyMarkerColor(theme, index).rgb();
    }
    if (edit.match_line >= 0) {
        style.matchLineColor = edit.match_line != 0;
    }
    return sanitizeMarkerVisualStyle(style, style);
}

inline QString applyMarkerStyleEdit(MainWindow &window, MarkerStyleDialog *dialog, const MarkerStyleEdit &edit)
{
    if (dialog == nullptr) {
        return QStringLiteral("marker style dialog missing during edit");
    }
    reactivateDialog(dialog);
    QString error = selectMarkerListRow(dialog, edit.marker_id);
    if (!error.isEmpty()) {
        return error;
    }
    auto *controller = window.findChild<VnaController *>();
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing during marker edit");
    }
    const auto before = controller->markers().marker(edit.marker_id);
    if (!before.has_value()) {
        return QStringLiteral("marker %1 missing before edit").arg(edit.marker_id);
    }
    int index = 0;
    const auto &markers = controller->markers().markers();
    for (std::size_t i = 0; i < markers.size(); ++i) {
        if (markers[i].id == edit.marker_id) {
            index = static_cast<int>(i);
            break;
        }
    }
    MarkerVisualStyle expected = before->visualStyle();
    const ChartThemeMode theme = window.currentDisplayLayout().theme;

    if (edit.match_line == 0) {
        error = setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("markerMatchLineColor")), false,
                            QStringLiteral("markerMatchLineColor"));
        if (!error.isEmpty()) {
            return error;
        }
        expected.matchLineColor = false;
        error = requireLiveMarkerPreview(window, edit.marker_id, expected, QStringLiteral("match line off"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.change_color) {
        auto *swatch = dialog->findChild<QWidget *>(QStringLiteral("markerStyleColor"));
        error = pickPaletteColor(swatch, edit.color_column, edit.color_row, QStringLiteral("markerStyleColor"));
        if (!error.isEmpty()) {
            return error;
        }
        expected = editedMarkerStyle(expected, edit, theme, index);
        expected.shape = before->shape;
        expected.size = before->size;
        if (edit.shape >= 0) {
            expected.shape = before->shape;
        }
        const auto live = controller->markers().marker(edit.marker_id);
        if (!live.has_value() || live->color.rgb() != expected.color.rgb() || live->match_line_color) {
            return QStringLiteral("marker color preview did not apply");
        }
        expected = live->visualStyle();
    }
    if (edit.shape >= 0) {
        error = chooseComboData(dialog->findChild<QComboBox *>(QStringLiteral("markerStyleShape")), edit.shape,
                                QStringLiteral("markerStyleShape"));
        if (!error.isEmpty()) {
            return error;
        }
        expected.shape = static_cast<MarkerShape>(edit.shape);
        error = requireLiveMarkerPreview(window, edit.marker_id, expected, QStringLiteral("shape"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (!edit.size.isEmpty()) {
        error = typeSpinValue(dialog->findChild<QDoubleSpinBox *>(QStringLiteral("markerStyleSize")), edit.size,
                              QStringLiteral("markerStyleSize"));
        if (!error.isEmpty()) {
            return error;
        }
        expected.size = edit.size.toDouble();
        error = requireLiveMarkerPreview(window, edit.marker_id, expected, QStringLiteral("size"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.match_line == 1) {
        error = setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("markerMatchLineColor")), true,
                            QStringLiteral("markerMatchLineColor"));
        if (!error.isEmpty()) {
            return error;
        }
        expected.matchLineColor = true;
        const auto live = controller->markers().marker(edit.marker_id);
        if (!live.has_value() || !live->match_line_color) {
            return QStringLiteral("match line color preview did not apply");
        }
    }
    return {};
}

inline MarkerStyleEdit defaultMarkerPreviewEdit()
{
    MarkerStyleEdit edit;
    edit.marker_id = 1;
    edit.shape = static_cast<int>(MarkerShape::Diamond);
    edit.size = QStringLiteral("15.5");
    edit.change_color = true;
    edit.color_column = 2;
    edit.color_row = 1;
    return edit;
}

inline MarkerStyleEdit secondMarkerPreviewEdit()
{
    MarkerStyleEdit edit;
    edit.marker_id = 2;
    edit.shape = static_cast<int>(MarkerShape::Cross);
    edit.size = QStringLiteral("9.5");
    edit.match_line = 1;
    return edit;
}

inline QString commitSeededMarkerStyles(MainWindow &window)
{
    auto *controller = window.findChild<VnaController *>();
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing while seeding markers");
    }
    for (int id = 1; id <= 2; ++id) {
        controller->markers().setVisualStyle(id, seededMarkerStyle(id - 1));
    }
    QApplication::processEvents();
    QString error = openMarkerStyleFromView(window);
    if (!error.isEmpty()) {
        return error;
    }
    error = clickMarkerDialogButton(visibleMarkerStyleDialog(window), QStringLiteral("markerStyleOk"));
    if (!error.isEmpty()) {
        return error;
    }
    for (int id = 1; id <= 2; ++id) {
        const auto marker = controller->markers().marker(id);
        if (!marker.has_value() || marker->visualStyle() != seededMarkerStyle(id - 1)) {
            return QStringLiteral("seeded marker %1 style did not stick").arg(id);
        }
    }
    return {};
}

inline QString seedMarkerScenarioState(MainWindow &window)
{
    QString error = seedDistinctScenarioState(window);
    if (!error.isEmpty()) {
        return error;
    }
    auto *controller = window.findChild<VnaController *>();
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
    QApplication::processEvents();
    return commitSeededMarkerStyles(window);
}

inline QString originalsMatchSeededMarkers(MarkerStyleDialog *dialog)
{
    if (dialog == nullptr) {
        return QStringLiteral("dialog missing while checking originalMarkers");
    }
    const auto originals = dialog->originalMarkers();
    if (originals.size() < 2) {
        return QStringLiteral("originalMarkers is missing seeded markers");
    }
    if (originals[0].visualStyle() != seededMarkerStyle(0) || originals[1].visualStyle() != seededMarkerStyle(1)) {
        return QStringLiteral("dialog originalMarkers changed after reopen");
    }
    return {};
}

inline QString hidePrimaryThenShowFromChartMenu(MainWindow &window, int pane_index = kMarkerPaneLogMag)
{
    QString error = hidePrimaryTraceFromContextMenu(window, pane_index);
    if (!error.isEmpty()) {
        return error;
    }
    ChartWidget *chart = window.chartPane(pane_index);
    if (chart == nullptr) {
        return QStringLiteral("chart pane %1 missing").arg(pane_index);
    }
    QMenu menu;
    chart->fillContextMenu(&menu);
    QAction *show = menu.findChild<QAction *>(QStringLiteral("chartContextShowHiddenTrace"));
    if (show == nullptr) {
        show = findMenuAction(&menu, QStringLiteral("Show %1").arg(chart->traceContextTitle(TraceStyleSlot::Primary)));
    }
    return triggerEnabledAction(show, QStringLiteral("Show hidden primary"));
}

inline QString clickTraceColorPaletteSwatch(MainWindow &window, int pane_index, TraceStyleSlot slot,
                                            int column, int row)
{
    ChartWidget *chart = window.chartPane(pane_index);
    if (chart == nullptr) {
        return QStringLiteral("chart pane %1 missing").arg(pane_index);
    }
    QMenu menu;
    chart->fillTraceContextMenu(&menu, slot);
    QMenu *color = findSubMenu(&menu, QStringLiteral("Color"));
    QMenu *palette = color != nullptr
                         ? color->findChild<QMenu *>(QStringLiteral("traceContextPalette_%1")
                                                         .arg(colorPaletteKey(kDefaultColorPalette)))
                         : nullptr;
    if (palette == nullptr) {
        return QStringLiteral("trace Color palette menu missing");
    }
    auto *grid = palette->findChild<ColorPaletteGridWidget *>();
    if (grid == nullptr) {
        return QStringLiteral("trace Color palette grid missing");
    }
    QToolButton *swatch = grid->swatchButton(column, row);
    if (swatch == nullptr) {
        return QStringLiteral("trace Color palette swatch %1,%2 missing").arg(column).arg(row);
    }
    const QColor before = window.currentTraceStyles().primary.lineColor;
    const QColor chosen = grid->swatchColor(column, row);
    QTest::mouseClick(swatch, Qt::LeftButton);
    QApplication::processEvents();
    if (slot == TraceStyleSlot::Primary && window.currentTraceStyles().primary.lineColor.rgb() != chosen.rgb()
        && window.currentTraceStyles().primary.lineColor.rgb() == before.rgb()) {
        return QStringLiteral("trace Color palette click did not change the line color");
    }
    return {};
}

inline QString triggerTraceMenuAction(MainWindow &window, int pane_index, TraceStyleSlot slot,
                                      const QString &object_name, const QString &text, bool require_enabled)
{
    ChartWidget *chart = window.chartPane(pane_index);
    if (chart == nullptr) {
        return QStringLiteral("chart pane %1 missing").arg(pane_index);
    }
    QMenu menu;
    chart->fillTraceContextMenu(&menu, slot);
    QAction *action = nullptr;
    if (!object_name.isEmpty()) {
        action = menu.findChild<QAction *>(object_name);
    }
    if (action == nullptr) {
        action = findMenuAction(&menu, text);
    }
    if (action == nullptr) {
        for (QAction *candidate : menu.actions()) {
            if (candidate == nullptr || candidate->menu() == nullptr) {
                continue;
            }
            action = findMenuAction(candidate->menu(), text);
            if (action != nullptr) {
                break;
            }
        }
    }
    if (action == nullptr) {
        return QStringLiteral("missing action %1").arg(text);
    }
    if (require_enabled && !action->isEnabled()) {
        return QStringLiteral("action %1 is disabled").arg(text);
    }
    if (!require_enabled) {
        if (action->isEnabled()) {
            return QStringLiteral("action %1 was enabled").arg(text);
        }
        action->trigger();
        QApplication::processEvents();
        return {};
    }
    return triggerEnabledAction(action, text);
}

inline QString setPrimaryMarkerOnlyTrace(MainWindow &window)
{
    TraceStyleSet styles = window.currentTraceStyles();
    styles.primary.connected = false;
    styles.primary.markerShape = PointMarkerShape::Circle;
    window.setTraceStyles(styles);
    QApplication::processEvents();
    if (traceDrawMode(window.currentTraceStyles().primary) != TraceDrawMode::Markers
        && traceDrawMode(window.currentTraceStyles().primary) != TraceDrawMode::Dots) {
        return QStringLiteral("primary trace did not become marker-only");
    }
    return {};
}

inline QString popOutMarkerPane(MainWindow &window)
{
    window.popOutChartPane(kMarkerPaneLogMag);
    QApplication::processEvents();
    if (!window.isChartPanePoppedOut(kMarkerPaneLogMag)) {
        return QStringLiteral("logmag pane did not pop out");
    }
    return {};
}

inline QString requirePopOutMarkerPreviewDrawn(MainWindow &window)
{
    ChartWidget *chart = window.chartPane(kMarkerPaneLogMag);
    if (chart == nullptr || !window.isChartPanePoppedOut(kMarkerPaneLogMag)) {
        return QStringLiteral("popped logmag pane missing");
    }
    const auto marker = chart->markers().marker(1);
    if (!marker.has_value()) {
        return QStringLiteral("popped chart is missing M1");
    }
    const QColor preview = colorPaletteSwatch(kDefaultColorPalette, 2, 1);
    if (chart->resolvedFrequencyMarkerColor(*marker).rgb() != preview.rgb()) {
        return QStringLiteral("popped chart did not draw the marker preview color");
    }
    return {};
}

inline QString injectMarkerLiveSweep(MainWindow &window)
{
    auto *controller = window.findChild<VnaController *>();
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    controller->setLiveSweep(axisShiftedSweep(), axisShiftedSweep());
    QApplication::processEvents();
    if (MarkerStyleDialog *dialog = visibleMarkerStyleDialog(window)) {
        dialog->syncLiveMarkers(controller->markers().markers());
        QApplication::processEvents();
    }
    return {};
}

inline QString connectReplay(MainWindow &window)
{
    auto *connect = window.findChild<QPushButton *>(QStringLiteral("serialConnect"));
    if (connect == nullptr) {
        return QStringLiteral("serialConnect missing");
    }
    connect->click();
    QApplication::processEvents();
    return {};
}

}  // namespace nanovna::scenario
