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

// Axis Settings dialog scenario helpers.
//
// captureAxisUiSnapshot() records committed axis style, live currentAxisStyle(),
// per-pane cartesian ranges, viewport auto/manual flags and min/max, overlay
// settings, chart kind, theme, and units read from each chart. Overlay settings
// do not store units; bug #24 depends on the chart unit fields.
//
// Seeds every axis-style field with a distinct non-default value, opens the
// dialog through View, chart context menu, or axis double-click, and drives
// editors with mouse or key events. Return is never used to commit a field
// because OK is the default button.

#include "dialog_scenario.hpp"
#include "session/VnaController.hpp"
#include "trace_style_scenario.hpp"
#include "ui/charts/ChartTypes.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/FrequencyChart.hpp"
#include "ui/charts/LogMagChart.hpp"
#include "ui/charts/OverlaySignal.hpp"
#include "ui/charts/TDRChart.hpp"
#include "ui/dialogs/AxisSettingsDialog.hpp"
#include "ui/main_window.hpp"
#include "ui_snapshot.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPushButton>
#include <QSignalSpy>
#include <QSpinBox>
#include <QTabBar>
#include <QTabWidget>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace nanovna::scenario {

inline constexpr int kAxisPaneLogMag = 1;
inline constexpr int kAxisPaneTdr = 3;

inline AxisStyleSettings seededAxisScenarioStyle()
{
    return seededAxisStyle();
}

inline std::vector<Datapoint> axisSampleSweep()
{
    return {
        {1000000, 0.2, 0.1},
        {5000000, 0.4, -0.2},
        {10000000, 0.1, 0.3},
        {20000000, 0.6, 0.0},
        {30000000, 0.3, -0.1},
    };
}

inline std::vector<Datapoint> axisShiftedSweep()
{
    return {
        {2000000, 0.05, 0.02},
        {8000000, 0.15, -0.05},
        {16000000, 0.08, 0.12},
        {28000000, 0.25, 0.04},
        {45000000, 0.11, -0.03},
    };
}

inline void captureAxisDialogLayer(UiSnapshot &snapshot, MainWindow &window)
{
    auto *dialog = window.findChild<AxisSettingsDialog *>();
    const bool open = dialog != nullptr && dialog->isVisible();
    putBool(snapshot, QStringLiteral("dialog.axis.open"), open);
    if (!open) {
        return;
    }
    putAxisStyle(snapshot, QStringLiteral("dialog.axis.original"), dialog->originalStyle());
    putAxisStyle(snapshot, QStringLiteral("dialog.axis.current"), dialog->style());
    putInt(snapshot, QStringLiteral("dialog.axis.pane"), dialog->currentPaneIndex());
    putInt(snapshot, QStringLiteral("dialog.axis.tab"), dialog->currentTab());
    putAxisRange(snapshot, QStringLiteral("dialog.axis.range"), dialog->currentRange());
    auto *xmin = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin"));
    auto *xmax = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax"));
    auto *ymin = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin"));
    auto *ymax = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMax"));
    auto *right_min = dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMin"));
    auto *right_max = dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMax"));
    putText(snapshot, QStringLiteral("dialog.axis.xMinText"), xmin != nullptr ? xmin->text() : QString());
    putText(snapshot, QStringLiteral("dialog.axis.xMaxText"), xmax != nullptr ? xmax->text() : QString());
    putText(snapshot, QStringLiteral("dialog.axis.yMinText"), ymin != nullptr ? ymin->text() : QString());
    putText(snapshot, QStringLiteral("dialog.axis.yMaxText"), ymax != nullptr ? ymax->text() : QString());
    putText(snapshot, QStringLiteral("dialog.axis.rightYMinText"),
            right_min != nullptr ? right_min->text() : QString());
    putText(snapshot, QStringLiteral("dialog.axis.rightYMaxText"),
            right_max != nullptr ? right_max->text() : QString());
}

inline UiSnapshot captureAxisUiSnapshot(MainWindow &window)
{
    UiSnapshot snapshot = captureUiSnapshot(window);
    captureAxisDialogLayer(snapshot, window);
    return snapshot;
}

inline SnapshotHook axisSnapshotHook()
{
    return [](MainWindow &window) { return captureAxisUiSnapshot(window); };
}

inline QString prepareCartesianPane(MainWindow &window, int pane_index)
{
    ChartWidget *chart = window.chartPane(pane_index);
    if (chart == nullptr) {
        return QStringLiteral("chart pane %1 missing").arg(pane_index);
    }
    if (!chart->hasCartesianAxes()) {
        return QStringLiteral("chart pane %1 is not cartesian").arg(pane_index);
    }
    chart->resize(480, 320);
    chart->show();
    QApplication::processEvents();
    chart->update();
    QApplication::processEvents();
    if (chart->plotRect().width <= 30.0) {
        return QStringLiteral("chart pane %1 plot rect is too small").arg(pane_index);
    }
    return {};
}

inline QString seedAxisScenarioState(MainWindow &window)
{
    window.setAxisStyle(seededAxisScenarioStyle());
    QApplication::processEvents();
    if (window.currentAxisStyle() != seededAxisScenarioStyle()) {
        return QStringLiteral("seeded axis style did not stick");
    }
    auto *controller = window.findChild<VnaController *>();
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    controller->setLiveSweep(axisSampleSweep(), axisSampleSweep());
    QApplication::processEvents();
    for (int i = 0; i < 4; ++i) {
        ChartWidget *chart = window.chartPane(i);
        if (chart != nullptr && chart->hasCartesianAxes()) {
            const QString error = prepareCartesianPane(window, i);
            if (!error.isEmpty()) {
                return error;
            }
        }
    }
    return {};
}

inline AxisSettingsDialog *visibleAxisSettingsDialog(MainWindow &window)
{
    auto *dialog = window.findChild<AxisSettingsDialog *>();
    if (dialog == nullptr || !dialog->isVisible()) {
        return nullptr;
    }
    return dialog;
}

inline QString openAxisSettingsFromView(MainWindow &window)
{
    const QString error = triggerViewAction(window, QStringLiteral("Axis Settings…"));
    if (!error.isEmpty()) {
        return error;
    }
    if (visibleAxisSettingsDialog(window) == nullptr) {
        return QStringLiteral("View Axis Settings… did not open the dialog");
    }
    return {};
}

inline QString openAxisSettingsFromChartMenu(MainWindow &window, int pane_index)
{
    ChartWidget *chart = window.chartPane(pane_index);
    if (chart == nullptr) {
        return QStringLiteral("chart pane %1 missing").arg(pane_index);
    }
    QMenu menu;
    chart->fillContextMenu(&menu);
    QAction *action = findMenuAction(&menu, QStringLiteral("Axis Settings…"));
    const QString error = triggerEnabledAction(action, QStringLiteral("chart Axis Settings…"));
    if (!error.isEmpty()) {
        return error;
    }
    if (visibleAxisSettingsDialog(window) == nullptr) {
        return QStringLiteral("chart Axis Settings… did not open the dialog");
    }
    return {};
}

inline QString openAxisSettingsFromAxisDoubleClick(MainWindow &window, int pane_index, int axis)
{
    const QString prepared = prepareCartesianPane(window, pane_index);
    if (!prepared.isEmpty()) {
        return prepared;
    }
    ChartWidget *chart = window.chartPane(pane_index);
    const PlotRect plot = chart->plotRect();
    QPoint pos;
    if (axis == 0) {
        pos = QPoint(static_cast<int>(plot.x + plot.width * 0.5),
                     static_cast<int>(plot.y + plot.height + 8.0));
    } else if (axis == 2) {
        pos = QPoint(static_cast<int>(plot.x + plot.width + 8.0),
                     static_cast<int>(plot.y + plot.height * 0.5));
    } else {
        pos = QPoint(static_cast<int>(plot.x - 8.0), static_cast<int>(plot.y + plot.height * 0.5));
    }
    QTest::mousePress(chart, Qt::LeftButton, Qt::NoModifier, pos);
    QTest::mouseRelease(chart, Qt::LeftButton, Qt::NoModifier, pos);
    QTest::mouseDClick(chart, Qt::LeftButton, Qt::NoModifier, pos);
    QTest::mouseRelease(chart, Qt::LeftButton, Qt::NoModifier, pos);
    QApplication::processEvents();
    auto *dialog = visibleAxisSettingsDialog(window);
    if (dialog == nullptr) {
        return QStringLiteral("axis double-click did not open the dialog");
    }
    if (dialog->currentPaneIndex() != pane_index) {
        return QStringLiteral("axis double-click focused pane %1, expected %2")
            .arg(dialog->currentPaneIndex())
            .arg(pane_index);
    }
    return {};
}

enum class AxisSettingsClosePath {
    CancelButton,
    Escape,
    WindowClose,
};

inline QString closeAxisSettingsDialog(AxisSettingsDialog *dialog, AxisSettingsClosePath path)
{
    if (dialog == nullptr) {
        return QStringLiteral("axis settings dialog missing at close");
    }
    if (path == AxisSettingsClosePath::CancelButton) {
        auto *cancel = dialog->findChild<QPushButton *>(QStringLiteral("axisSettingsCancel"));
        const QString error = clickWidget(cancel, QStringLiteral("axisSettingsCancel"));
        if (!error.isEmpty()) {
            return error;
        }
    } else if (path == AxisSettingsClosePath::Escape) {
        const QString error = sendEscapeToFocusedControl(dialog);
        if (!error.isEmpty()) {
            return error;
        }
    } else {
        dialog->close();
        QApplication::processEvents();
    }
    if (dialog->isVisible()) {
        return QStringLiteral("axis settings dialog still visible after close");
    }
    return {};
}

inline QString clickAxisDialogButton(AxisSettingsDialog *dialog, const QString &object_name)
{
    if (dialog == nullptr) {
        return QStringLiteral("axis settings dialog missing");
    }
    return clickWidget(dialog->findChild<QPushButton *>(object_name), object_name);
}

inline QString selectAxisTab(AxisSettingsDialog *dialog, int tab, const QString &name)
{
    if (dialog == nullptr) {
        return QStringLiteral("axis settings dialog missing");
    }
    auto *tabs = dialog->findChild<QTabWidget *>(QStringLiteral("axisSettingsTabs"));
    if (tabs == nullptr) {
        return QStringLiteral("axisSettingsTabs missing");
    }
    if (!tabs->isTabEnabled(tab)) {
        return QStringLiteral("axis tab %1 is disabled").arg(name);
    }
    QTabBar *bar = tabs->tabBar();
    if (bar == nullptr) {
        return QStringLiteral("axis tab bar missing");
    }
    const QRect rect = bar->tabRect(tab);
    if (!rect.isValid()) {
        return QStringLiteral("axis tab %1 has no visual rect").arg(name);
    }
    QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, rect.center());
    QApplication::processEvents();
    if (tabs->currentIndex() != tab) {
        return QStringLiteral("axis tab %1 did not become current").arg(name);
    }
    return {};
}

inline QString selectAxisChartPane(AxisSettingsDialog *dialog, int pane_index)
{
    if (dialog == nullptr) {
        return QStringLiteral("axis settings dialog missing");
    }
    auto *combo = dialog->findChild<QComboBox *>(QStringLiteral("axisChartCombo"));
    return chooseComboData(combo, pane_index, QStringLiteral("axisChartCombo"));
}

inline QString typeAxisLineEdit(QLineEdit *edit, const QString &text, const QString &name)
{
    if (edit == nullptr) {
        return QStringLiteral("missing line edit %1").arg(name);
    }
    if (QWidget *window = edit->window()) {
        reactivateDialog(window);
    }
    if (!edit->isEnabled() || !edit->isVisible()) {
        return QStringLiteral("line edit %1 is hidden or disabled").arg(name);
    }
    TypingRequest request;
    request.field.widget = edit;
    request.field.name = name;
    request.text = text;
    request.require_committed_unchanged = false;
    for (qsizetype i = 1; i <= text.size(); ++i) {
        request.expected_visible.append(text.left(i));
    }
    QString error = typeOneKeyAtATime(request);
    if (!error.isEmpty()) {
        return error;
    }
    if (edit->text() != text) {
        return QStringLiteral("line edit %1 shows %2 after typing %3").arg(name, edit->text(), text);
    }
    error = commitTypedField(edit, TypingCommit::Tab, nullptr, name);
    if (!error.isEmpty()) {
        return error;
    }
    if (edit->text() != text) {
        return QStringLiteral("line edit %1 changed to %2 after Tab, typed %3")
            .arg(name, edit->text(), text);
    }
    return {};
}

inline QString typeSpinIntValue(QSpinBox *spin, const QString &text, const QString &name)
{
    if (spin == nullptr) {
        return QStringLiteral("missing spin %1").arg(name);
    }
    if (QWidget *window = spin->window()) {
        reactivateDialog(window);
    }
    auto *edit = spin->findChild<QLineEdit *>();
    if (edit == nullptr) {
        return QStringLiteral("spin %1 has no line edit").arg(name);
    }
    const QString typed_error = typeSpinKeys(spin, text, name, TypingCommit::Tab);
    if (!typed_error.isEmpty()) {
        return typed_error;
    }
    bool ok = false;
    const int typed = text.toInt(&ok);
    if (!ok) {
        return QStringLiteral("spin %1 typed text %2 is not an integer").arg(name, text);
    }
    if (spin->value() != typed) {
        return QStringLiteral("spin %1 did not take %2 (value %3)").arg(name, text).arg(spin->value());
    }
    return {};
}

inline QString requireTypedAxisNumber(QLineEdit *edit, const QString &typed, double expected,
                                      const QString &name)
{
    if (edit == nullptr) {
        return QStringLiteral("missing line edit %1").arg(name);
    }
    if (edit->text() != typed) {
        return QStringLiteral("%1 text is %2, expected typed %3").arg(name, edit->text(), typed);
    }
    double parsed = 0.0;
    if (!AxisSettingsDialog::parseAxisNumber(typed, &parsed)) {
        return QStringLiteral("%1 typed text %2 did not parse").arg(name, typed);
    }
    if (parsed != expected) {
        return QStringLiteral("%1 parsed %2, expected %3")
            .arg(name, QString::number(parsed, 'g', 17), QString::number(expected, 'g', 17));
    }
    return {};
}

struct AxisPreviewEdit {
    int pane_index = kAxisPaneLogMag;
    bool select_pane = true;
    int uncheck_auto_x = -1;
    int uncheck_auto_y = -1;
    int uncheck_auto_right_y = -1;
    QString x_min;
    QString x_max;
    QString y_min;
    QString y_max;
    QString right_y_min;
    QString right_y_max;
    bool has_x_min_value = false;
    bool has_x_max_value = false;
    bool has_y_min_value = false;
    bool has_y_max_value = false;
    bool has_right_y_min_value = false;
    bool has_right_y_max_value = false;
    double x_min_value = 0.0;
    double x_max_value = 0.0;
    double y_min_value = 0.0;
    double y_max_value = 0.0;
    double right_y_min_value = 0.0;
    double right_y_max_value = 0.0;
    int show_vertical_grid = -1;
    int show_horizontal_grid = -1;
    int show_minor_x = -1;
    int show_minor_y = -1;
    QString minor_ticks;
    QString font_size;
};

inline void setAxisEditNumber(QString &text, bool &has_value, double &value, const QString &typed,
                              double expected)
{
    text = typed;
    has_value = true;
    value = expected;
}

inline QString applyAxisPreviewEdit(MainWindow &window, AxisSettingsDialog *dialog, const AxisPreviewEdit &edit)
{
    if (dialog == nullptr) {
        return QStringLiteral("axis settings dialog missing during edit");
    }
    reactivateDialog(dialog);
    QString error;
    if (edit.select_pane) {
        if (dialog->currentPaneIndex() != edit.pane_index) {
            error = selectAxisChartPane(dialog, edit.pane_index);
            if (!error.isEmpty()) {
                return error;
            }
        }
    }
    ChartWidget *chart = window.chartPane(edit.pane_index);
    if (chart == nullptr) {
        return QStringLiteral("chart pane %1 missing during axis edit").arg(edit.pane_index);
    }

    if (edit.uncheck_auto_x >= 0 || !edit.x_min.isEmpty() || !edit.x_max.isEmpty()
        || edit.show_vertical_grid >= 0 || edit.show_minor_x >= 0) {
        error = selectAxisTab(dialog, 0, QStringLiteral("X-Axis"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.uncheck_auto_x == 1) {
        error = setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX")), false,
                            QStringLiteral("axisAutoRangeX"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (!edit.x_min.isEmpty()) {
        if (!edit.has_x_min_value) {
            return QStringLiteral("axisXMin is missing the expected numeric value");
        }
        auto *xmin = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin"));
        error = typeAxisLineEdit(xmin, edit.x_min, QStringLiteral("axisXMin"));
        if (!error.isEmpty()) {
            return error;
        }
        error = requireTypedAxisNumber(xmin, edit.x_min, edit.x_min_value, QStringLiteral("axisXMin"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (!edit.x_max.isEmpty()) {
        if (!edit.has_x_max_value) {
            return QStringLiteral("axisXMax is missing the expected numeric value");
        }
        auto *xmax = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax"));
        error = typeAxisLineEdit(xmax, edit.x_max, QStringLiteral("axisXMax"));
        if (!error.isEmpty()) {
            return error;
        }
        error = requireTypedAxisNumber(xmax, edit.x_max, edit.x_max_value, QStringLiteral("axisXMax"));
        if (!error.isEmpty()) {
            return error;
        }
        if (!edit.x_min.isEmpty()
            && (chart->viewport().xMin() != edit.x_min_value || chart->viewport().xMax() != edit.x_max_value)) {
            return QStringLiteral("typed X range did not preview on the chart");
        }
    }
    if (edit.show_vertical_grid >= 0) {
        error = setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisShowVerticalGrid")),
                            edit.show_vertical_grid != 0, QStringLiteral("axisShowVerticalGrid"));
        if (!error.isEmpty()) {
            return error;
        }
        if (window.currentAxisStyle().showVerticalGrid != (edit.show_vertical_grid != 0)) {
            return QStringLiteral("vertical grid preview did not apply");
        }
    }
    if (edit.show_minor_x >= 0) {
        error = setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisShowMinorTicksX")),
                            edit.show_minor_x != 0, QStringLiteral("axisShowMinorTicksX"));
        if (!error.isEmpty()) {
            return error;
        }
        if (window.currentAxisStyle().showMinorTicksX != (edit.show_minor_x != 0)) {
            return QStringLiteral("X minor ticks preview did not apply");
        }
    }

    if (edit.uncheck_auto_y >= 0 || !edit.y_min.isEmpty() || !edit.y_max.isEmpty()
        || edit.show_horizontal_grid >= 0 || edit.show_minor_y >= 0) {
        error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.uncheck_auto_y == 1) {
        error = setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY")), false,
                            QStringLiteral("axisAutoRangeY"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (!edit.y_min.isEmpty()) {
        if (!edit.has_y_min_value) {
            return QStringLiteral("axisYMin is missing the expected numeric value");
        }
        auto *ymin = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin"));
        error = typeAxisLineEdit(ymin, edit.y_min, QStringLiteral("axisYMin"));
        if (!error.isEmpty()) {
            return error;
        }
        error = requireTypedAxisNumber(ymin, edit.y_min, edit.y_min_value, QStringLiteral("axisYMin"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (!edit.y_max.isEmpty()) {
        if (!edit.has_y_max_value) {
            return QStringLiteral("axisYMax is missing the expected numeric value");
        }
        auto *ymax = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMax"));
        error = typeAxisLineEdit(ymax, edit.y_max, QStringLiteral("axisYMax"));
        if (!error.isEmpty()) {
            return error;
        }
        error = requireTypedAxisNumber(ymax, edit.y_max, edit.y_max_value, QStringLiteral("axisYMax"));
        if (!error.isEmpty()) {
            return error;
        }
        if (!edit.y_min.isEmpty()
            && (chart->viewport().yMin() != edit.y_min_value || chart->viewport().yMax() != edit.y_max_value)) {
            return QStringLiteral("typed Y range did not preview on the chart");
        }
    }
    if (edit.show_horizontal_grid >= 0) {
        error = setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisShowHorizontalGrid")),
                            edit.show_horizontal_grid != 0, QStringLiteral("axisShowHorizontalGrid"));
        if (!error.isEmpty()) {
            return error;
        }
        if (window.currentAxisStyle().showHorizontalGrid != (edit.show_horizontal_grid != 0)) {
            return QStringLiteral("horizontal grid preview did not apply");
        }
    }
    if (edit.show_minor_y >= 0) {
        error = setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisShowMinorTicksY")),
                            edit.show_minor_y != 0, QStringLiteral("axisShowMinorTicksY"));
        if (!error.isEmpty()) {
            return error;
        }
        if (window.currentAxisStyle().showMinorTicksY != (edit.show_minor_y != 0)) {
            return QStringLiteral("Y minor ticks preview did not apply");
        }
    }

    if (edit.uncheck_auto_right_y >= 0 || !edit.right_y_min.isEmpty() || !edit.right_y_max.isEmpty()) {
        error = selectAxisTab(dialog, 2, QStringLiteral("Right Y-Axis"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (edit.uncheck_auto_right_y == 1) {
        error = setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY")), false,
                            QStringLiteral("axisAutoRangeRightY"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (!edit.right_y_min.isEmpty()) {
        if (!edit.has_right_y_min_value) {
            return QStringLiteral("axisRightYMin is missing the expected numeric value");
        }
        auto *right_min = dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMin"));
        error = typeAxisLineEdit(right_min, edit.right_y_min, QStringLiteral("axisRightYMin"));
        if (!error.isEmpty()) {
            return error;
        }
        error = requireTypedAxisNumber(right_min, edit.right_y_min, edit.right_y_min_value,
                                       QStringLiteral("axisRightYMin"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (!edit.right_y_max.isEmpty()) {
        if (!edit.has_right_y_max_value) {
            return QStringLiteral("axisRightYMax is missing the expected numeric value");
        }
        auto *right_max = dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMax"));
        error = typeAxisLineEdit(right_max, edit.right_y_max, QStringLiteral("axisRightYMax"));
        if (!error.isEmpty()) {
            return error;
        }
        error = requireTypedAxisNumber(right_max, edit.right_y_max, edit.right_y_max_value,
                                       QStringLiteral("axisRightYMax"));
        if (!error.isEmpty()) {
            return error;
        }
        if (!edit.right_y_min.isEmpty()
            && (chart->viewport().rightYMin() != edit.right_y_min_value
                || chart->viewport().rightYMax() != edit.right_y_max_value)) {
            return QStringLiteral("typed Right Y range did not preview on the chart");
        }
    }

    if (!edit.minor_ticks.isEmpty() || !edit.font_size.isEmpty()) {
        error = selectAxisTab(dialog, 3, QStringLiteral("Style / Ticks"));
        if (!error.isEmpty()) {
            return error;
        }
    }
    if (!edit.minor_ticks.isEmpty()) {
        error = typeSpinIntValue(dialog->findChild<QSpinBox *>(QStringLiteral("axisMinorTicksPerMajor")),
                                 edit.minor_ticks, QStringLiteral("axisMinorTicksPerMajor"));
        if (!error.isEmpty()) {
            return error;
        }
        if (window.currentAxisStyle().minorTicksPerMajor != edit.minor_ticks.toInt()) {
            return QStringLiteral("minor ticks preview did not apply");
        }
    }
    if (!edit.font_size.isEmpty()) {
        error = typeSpinValue(dialog->findChild<QDoubleSpinBox *>(QStringLiteral("axisFontSizePt")),
                              edit.font_size, QStringLiteral("axisFontSizePt"));
        if (!error.isEmpty()) {
            return error;
        }
        if (window.currentAxisStyle().axisFontSizePt != edit.font_size.toDouble()) {
            return QStringLiteral("axis font size preview did not apply");
        }
    }
    return {};
}

inline AxisPreviewEdit defaultAxisPreviewEdit()
{
    AxisPreviewEdit edit;
    edit.pane_index = kAxisPaneLogMag;
    edit.uncheck_auto_y = 1;
    setAxisEditNumber(edit.y_min, edit.has_y_min_value, edit.y_min_value, QStringLiteral("-45.5"), -45.5);
    setAxisEditNumber(edit.y_max, edit.has_y_max_value, edit.y_max_value, QStringLiteral("12.5"), 12.5);
    edit.show_vertical_grid = 0;
    edit.show_horizontal_grid = 1;
    edit.show_minor_x = 1;
    edit.show_minor_y = 0;
    edit.minor_ticks = QStringLiteral("5");
    edit.font_size = QStringLiteral("13.5");
    return edit;
}

inline AxisPreviewEdit styleOnlyAxisPreviewEdit()
{
    AxisPreviewEdit edit;
    edit.pane_index = kAxisPaneLogMag;
    edit.uncheck_auto_y = -1;
    edit.show_vertical_grid = 0;
    edit.show_horizontal_grid = 1;
    edit.show_minor_x = 1;
    edit.show_minor_y = 0;
    edit.minor_ticks = QStringLiteral("5");
    edit.font_size = QStringLiteral("13.5");
    return edit;
}

inline AxisPreviewEdit layoutStableAxisPreviewEdit()
{
    AxisPreviewEdit edit = styleOnlyAxisPreviewEdit();
    edit.font_size.clear();
    return edit;
}

inline AxisPreviewEdit manualYRangePreviewEdit()
{
    AxisPreviewEdit edit;
    edit.pane_index = kAxisPaneLogMag;
    setAxisEditNumber(edit.y_min, edit.has_y_min_value, edit.y_min_value, QStringLiteral("-45.5"), -45.5);
    setAxisEditNumber(edit.y_max, edit.has_y_max_value, edit.y_max_value, QStringLiteral("12.5"), 12.5);
    return edit;
}

inline AxisPreviewEdit typedXRangePreviewEdit()
{
    AxisPreviewEdit edit;
    edit.pane_index = kAxisPaneLogMag;
    edit.uncheck_auto_x = 1;
    setAxisEditNumber(edit.x_min, edit.has_x_min_value, edit.x_min_value, QStringLiteral("2e6"), 2.0e6);
    setAxisEditNumber(edit.x_max, edit.has_x_max_value, edit.x_max_value, QStringLiteral("1.2e7"), 1.2e7);
    return edit;
}

inline AxisPreviewEdit typedYRangePreviewEdit(const QString &y_min, double y_min_value, const QString &y_max,
                                              double y_max_value)
{
    AxisPreviewEdit edit;
    edit.pane_index = kAxisPaneLogMag;
    setAxisEditNumber(edit.y_min, edit.has_y_min_value, edit.y_min_value, y_min, y_min_value);
    setAxisEditNumber(edit.y_max, edit.has_y_max_value, edit.y_max_value, y_max, y_max_value);
    return edit;
}

inline AxisPreviewEdit typedRightYRangePreviewEdit()
{
    AxisPreviewEdit edit;
    edit.pane_index = kAxisPaneLogMag;
    setAxisEditNumber(edit.right_y_min, edit.has_right_y_min_value, edit.right_y_min_value,
                      QStringLiteral("-10"), -10.0);
    setAxisEditNumber(edit.right_y_max, edit.has_right_y_max_value, edit.right_y_max_value,
                      QStringLiteral("10"), 10.0);
    return edit;
}

inline QString errorBeyondLostDrag(const QString &error, const QString &axis)
{
    if (error.isEmpty()) {
        return {};
    }
    if (!error.startsWith(QStringLiteral("Cancel live:"))) {
        return error;
    }
    QStringList allowed;
    if (axis == QLatin1String("X")) {
        allowed = {QStringLiteral("drawn.pane[1].range.autoRangeX"),
                   QStringLiteral("drawn.pane[1].range.xMin"),
                   QStringLiteral("drawn.pane[1].range.xMax"),
                   QStringLiteral("drawn.pane[1].viewport.autoX"),
                   QStringLiteral("drawn.pane[1].viewport.xMin"),
                   QStringLiteral("drawn.pane[1].viewport.xMax")};
    } else if (axis == QLatin1String("Y")) {
        allowed = {QStringLiteral("drawn.pane[1].range.autoRangeY"),
                   QStringLiteral("drawn.pane[1].range.yMin"),
                   QStringLiteral("drawn.pane[1].range.yMax"),
                   QStringLiteral("drawn.pane[1].viewport.autoY"),
                   QStringLiteral("drawn.pane[1].viewport.yMin"),
                   QStringLiteral("drawn.pane[1].viewport.yMax")};
    } else {
        return error;
    }
    const QStringList lines = error.split(QLatin1Char('\n'));
    if (lines.size() < 2) {
        return error;
    }
    for (int i = 1; i < lines.size(); ++i) {
        const QString line = lines.at(i).trimmed();
        const qsizetype colon = line.indexOf(QLatin1Char(':'));
        if (colon <= 0 || !allowed.contains(line.left(colon))) {
            return error;
        }
    }
    return {};
}

inline QString originalsMatchSeededAxisStyle(AxisSettingsDialog *dialog)
{
    if (dialog == nullptr) {
        return QStringLiteral("dialog missing while checking originalStyle");
    }
    if (dialog->originalStyle() != seededAxisScenarioStyle()) {
        return QStringLiteral("dialog originalStyle changed after reopen");
    }
    return {};
}

inline void dragChart(QWidget *widget, const QPoint &from, const QPoint &to)
{
    QTest::mousePress(widget, Qt::LeftButton, Qt::NoModifier, from);
    QMouseEvent move(QEvent::MouseMove, QPointF(to), widget->mapToGlobal(to), Qt::NoButton, Qt::LeftButton,
                     Qt::NoModifier);
    QApplication::sendEvent(widget, &move);
    QTest::mouseRelease(widget, Qt::LeftButton, Qt::NoModifier, to);
    QApplication::processEvents();
}

inline void sendChartWheel(QWidget *widget, const QPoint &pos, int angle_y)
{
    const QPointF local(pos);
    const QPointF global(widget->mapToGlobal(pos));
    QWheelEvent event(local, global, QPoint(), QPoint(0, angle_y), Qt::NoButton, Qt::NoModifier,
                      Qt::NoScrollPhase, false);
    QApplication::sendEvent(widget, &event);
    QApplication::processEvents();
}

inline QString dragCartesianXAxis(MainWindow &window, int pane_index)
{
    const QString prepared = prepareCartesianPane(window, pane_index);
    if (!prepared.isEmpty()) {
        return prepared;
    }
    ChartWidget *chart = window.chartPane(pane_index);
    const bool auto_before = chart->viewport().autoRangeX();
    const double min_before = chart->viewport().xMin();
    const double max_before = chart->viewport().xMax();
    const PlotRect plot = chart->plotRect();
    const QPoint start(static_cast<int>(plot.x + plot.width * 0.5),
                       static_cast<int>(plot.y + plot.height + 8.0));
    const QPoint end(start.x() + 40, start.y());
    dragChart(chart, start, end);
    if (auto_before && chart->viewport().autoRangeX()) {
        return QStringLiteral("X-axis drag did not switch the axis to manual");
    }
    if (chart->viewport().xMin() == min_before && chart->viewport().xMax() == max_before) {
        return QStringLiteral("X-axis drag did not change the X range");
    }
    return {};
}

inline QString dragCartesianYAxis(MainWindow &window, int pane_index)
{
    const QString prepared = prepareCartesianPane(window, pane_index);
    if (!prepared.isEmpty()) {
        return prepared;
    }
    ChartWidget *chart = window.chartPane(pane_index);
    const bool auto_before = chart->viewport().autoRangeY();
    const double min_before = chart->viewport().yMin();
    const double max_before = chart->viewport().yMax();
    const PlotRect plot = chart->plotRect();
    const QPoint start(static_cast<int>(plot.x - 8.0), static_cast<int>(plot.y + plot.height * 0.5));
    const QPoint end(start.x(), start.y() - 40);
    dragChart(chart, start, end);
    if (auto_before && chart->viewport().autoRangeY()) {
        return QStringLiteral("Y-axis drag did not switch the axis to manual");
    }
    if (chart->viewport().yMin() == min_before && chart->viewport().yMax() == max_before) {
        return QStringLiteral("Y-axis drag did not change the Y range");
    }
    return {};
}

inline QString dragLogMagXAxis(MainWindow &window)
{
    return dragCartesianXAxis(window, kAxisPaneLogMag);
}

inline QString dragLogMagYAxis(MainWindow &window)
{
    return dragCartesianYAxis(window, kAxisPaneLogMag);
}

inline QString dragLogMagRightYAxis(MainWindow &window)
{
    const QString prepared = prepareCartesianPane(window, kAxisPaneLogMag);
    if (!prepared.isEmpty()) {
        return prepared;
    }
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr || !chart->hasRightYAxis()) {
        return QStringLiteral("logmag pane has no Right Y axis");
    }
    const bool auto_before = chart->viewport().autoRangeRightY();
    const double min_before = chart->viewport().rightYMin();
    const double max_before = chart->viewport().rightYMax();
    const PlotRect plot = chart->plotRect();
    const QPoint start(static_cast<int>(plot.x + plot.width + 8.0),
                       static_cast<int>(plot.y + plot.height * 0.5));
    const QPoint end(start.x(), start.y() - 40);
    dragChart(chart, start, end);
    if (auto_before && chart->viewport().autoRangeRightY()) {
        return QStringLiteral("Right Y-axis drag did not switch the axis to manual");
    }
    if (chart->viewport().rightYMin() == min_before && chart->viewport().rightYMax() == max_before) {
        return QStringLiteral("Right Y-axis drag did not change the Right Y range");
    }
    return {};
}

inline QString dragTdrXAxis(MainWindow &window)
{
    return dragCartesianXAxis(window, kAxisPaneTdr);
}

inline QString dragTdrYAxis(MainWindow &window)
{
    return dragCartesianYAxis(window, kAxisPaneTdr);
}

inline QString focusAxisXMinWithoutEditing(MainWindow &window)
{
    auto *dialog = visibleAxisSettingsDialog(window);
    if (dialog == nullptr) {
        return QStringLiteral("axis settings dialog missing while focusing X Minimum");
    }
    QString error = selectAxisTab(dialog, 0, QStringLiteral("X-Axis"));
    if (!error.isEmpty()) {
        return error;
    }
    auto *xmin = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin"));
    if (xmin == nullptr) {
        return QStringLiteral("axisXMin missing");
    }
    if (!xmin->isEnabled() || !xmin->isVisible()) {
        return QStringLiteral("axisXMin is hidden or disabled");
    }
    if (QWidget *owner = xmin->window()) {
        reactivateDialog(owner);
    }
    QTest::mouseClick(xmin, Qt::LeftButton);
    QApplication::processEvents();
    xmin->setFocus();
    QApplication::processEvents();
    if (!xmin->hasFocus()) {
        return QStringLiteral("axisXMin did not take focus");
    }
    return {};
}

inline QString wheelZoomLogMag(MainWindow &window)
{
    const QString prepared = prepareCartesianPane(window, kAxisPaneLogMag);
    if (!prepared.isEmpty()) {
        return prepared;
    }
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    const PlotRect plot = chart->plotRect();
    const QPoint pos(static_cast<int>(plot.x + plot.width * 0.5),
                     static_cast<int>(plot.y + plot.height * 0.5));
    const double span_before = chart->viewport().xSpan();
    sendChartWheel(chart, pos, 120);
    if (chart->viewport().autoRangeX() && chart->viewport().autoRangeY()) {
        return QStringLiteral("wheel zoom left both axes on auto range");
    }
    if (chart->viewport().xSpan() == span_before && chart->viewport().autoRangeX()) {
        return QStringLiteral("wheel zoom did not change the X span");
    }
    return {};
}

inline QString wheelZoomLogMagYAxis(MainWindow &window)
{
    const QString prepared = prepareCartesianPane(window, kAxisPaneLogMag);
    if (!prepared.isEmpty()) {
        return prepared;
    }
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    const PlotRect plot = chart->plotRect();
    const QPoint pos(static_cast<int>(plot.x - 8.0), static_cast<int>(plot.y + plot.height * 0.5));
    const double span_before = chart->viewport().ySpan();
    const bool auto_before = chart->viewport().autoRangeY();
    sendChartWheel(chart, pos, 120);
    if (auto_before && chart->viewport().autoRangeY()) {
        return QStringLiteral("Y-axis wheel zoom did not switch the axis to manual");
    }
    if (chart->viewport().ySpan() == span_before) {
        return QStringLiteral("Y-axis wheel zoom did not change the Y span");
    }
    return {};
}

inline QString wheelZoomLogMagRightYAxis(MainWindow &window)
{
    const QString prepared = prepareCartesianPane(window, kAxisPaneLogMag);
    if (!prepared.isEmpty()) {
        return prepared;
    }
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr || !chart->hasRightYAxis()) {
        return QStringLiteral("logmag pane has no Right Y axis");
    }
    const PlotRect plot = chart->plotRect();
    const QPoint pos(static_cast<int>(plot.x + plot.width + 8.0),
                     static_cast<int>(plot.y + plot.height * 0.5));
    const double span_before = chart->viewport().rightYMax() - chart->viewport().rightYMin();
    const bool auto_before = chart->viewport().autoRangeRightY();
    sendChartWheel(chart, pos, 120);
    if (auto_before && chart->viewport().autoRangeRightY()) {
        return QStringLiteral("Right Y-axis wheel zoom did not switch the axis to manual");
    }
    if (chart->viewport().rightYMax() - chart->viewport().rightYMin() == span_before) {
        return QStringLiteral("Right Y-axis wheel zoom did not change the Right Y span");
    }
    return {};
}

inline QString resetLogMagZoomFromMenu(MainWindow &window)
{
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing");
    }
    QMenu menu;
    chart->fillContextMenu(&menu);
    return triggerEnabledAction(findMenuAction(&menu, QStringLiteral("Reset zoom")),
                                QStringLiteral("Reset zoom"));
}

inline QString resetAllZoomsFromView(MainWindow &window)
{
    return triggerViewAction(window, QStringLiteral("Reset All Zooms"));
}

inline QString switchToLightTheme(MainWindow &window)
{
    return triggerViewAction(window, QStringLiteral("Light theme"));
}

inline QString changeLogMagPlotTypeToPhase(MainWindow &window)
{
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing");
    }
    QMenu menu;
    chart->fillContextMenu(&menu);
    QMenu *plot_type = findSubMenu(&menu, QStringLiteral("Plot Type"));
    return triggerEnabledAction(findMenuAction(plot_type, QStringLiteral("S11 Phase")),
                                QStringLiteral("Plot Type S11 Phase"));
}

inline QString changeTdrPlotTypeToSmith(MainWindow &window)
{
    ChartWidget *chart = window.chartPane(kAxisPaneTdr);
    if (chart == nullptr) {
        return QStringLiteral("TDR pane missing");
    }
    QMenu menu;
    chart->fillContextMenu(&menu);
    QMenu *plot_type = findSubMenu(&menu, QStringLiteral("Plot Type"));
    const QString error =
        triggerEnabledAction(findMenuAction(plot_type, QStringLiteral("Smith")), QStringLiteral("Plot Type Smith"));
    if (!error.isEmpty()) {
        return error;
    }
    QApplication::processEvents();
    ChartWidget *replaced = window.chartPane(kAxisPaneTdr);
    if (replaced == nullptr || replaced->hasCartesianAxes()) {
        return QStringLiteral("pane 3 did not change to Smith");
    }
    return {};
}

inline QString changeLogMagYUnitsToLinear(MainWindow &window)
{
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing");
    }
    QMenu menu;
    chart->fillContextMenu(&menu);
    QMenu *y_units = menu.findChild<QMenu *>(QStringLiteral("chartContextYUnits"));
    if (y_units == nullptr) {
        y_units = findSubMenu(&menu, QStringLiteral("Y Units"));
    }
    const QString error =
        triggerEnabledAction(findMenuAction(y_units, QStringLiteral("Linear (|S|)")),
                             QStringLiteral("Y Units Linear"));
    if (!error.isEmpty()) {
        return error;
    }
    auto *logmag = qobject_cast<LogMagChart *>(window.chartPane(kAxisPaneLogMag));
    if (logmag == nullptr || logmag->unit() != LogMagUnit::Linear) {
        return QStringLiteral("Y Units Linear did not stick");
    }
    return {};
}

inline QString changeTdrXUnitsToFeet(MainWindow &window)
{
    ChartWidget *chart = window.chartPane(kAxisPaneTdr);
    if (chart == nullptr) {
        return QStringLiteral("TDR pane missing");
    }
    QMenu menu;
    chart->fillContextMenu(&menu);
    QMenu *x_units = menu.findChild<QMenu *>(QStringLiteral("chartContextXUnits"));
    if (x_units == nullptr) {
        x_units = findSubMenu(&menu, QStringLiteral("X Units"));
    }
    const QString error = triggerEnabledAction(findMenuAction(x_units, QStringLiteral("Feet (ft)")),
                                               QStringLiteral("X Units Feet"));
    if (!error.isEmpty()) {
        return error;
    }
    auto *tdr = qobject_cast<TDRChart *>(window.chartPane(kAxisPaneTdr));
    if (tdr == nullptr || tdr->xUnit() != TdrXUnit::Feet) {
        return QStringLiteral("X Units Feet did not stick");
    }
    return {};
}

inline QString setLogMagOverlay(MainWindow &window, OverlaySignal signal, OverlayAxis axis)
{
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    if (chart == nullptr) {
        return QStringLiteral("logmag pane missing");
    }
    QMenu menu;
    chart->fillContextMenu(&menu);
    QMenu *signal_menu = findSubMenu(&menu, QStringLiteral("Overlay Signal"));
    QString error = triggerEnabledAction(findMenuAction(signal_menu, overlaySignalName(signal)),
                                         overlaySignalName(signal));
    if (!error.isEmpty()) {
        return error;
    }
    QMenu axis_menu_holder;
    chart->fillContextMenu(&axis_menu_holder);
    QMenu *axis_menu = findSubMenu(&axis_menu_holder, QStringLiteral("Overlay Axis"));
    error = triggerEnabledAction(findMenuAction(axis_menu, overlayAxisName(axis)), overlayAxisName(axis));
    if (!error.isEmpty()) {
        return error;
    }
    if (chart->overlaySettings().signal != signal) {
        return QStringLiteral("overlay signal did not stick");
    }
    return {};
}

inline QString requireAxisDialogMatchesChart(MainWindow &window, int pane_index)
{
    auto *dialog = visibleAxisSettingsDialog(window);
    if (dialog == nullptr) {
        return QStringLiteral("axis dialog missing while checking unit refresh");
    }
    if (dialog->currentPaneIndex() != pane_index) {
        const QString selected = selectAxisChartPane(dialog, pane_index);
        if (!selected.isEmpty()) {
            return selected;
        }
    }
    ChartWidget *chart = window.chartPane(pane_index);
    if (chart == nullptr) {
        return QStringLiteral("chart pane %1 missing while checking unit refresh").arg(pane_index);
    }
    const ChartAxisRange range = chart->cartesianAxisRange();
    auto *auto_x = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX"));
    auto *auto_y = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY"));
    auto *xmin = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMin"));
    auto *xmax = dialog->findChild<QLineEdit *>(QStringLiteral("axisXMax"));
    auto *ymin = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMin"));
    auto *ymax = dialog->findChild<QLineEdit *>(QStringLiteral("axisYMax"));
    auto *auto_right_y = dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeRightY"));
    auto *right_min = dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMin"));
    auto *right_max = dialog->findChild<QLineEdit *>(QStringLiteral("axisRightYMax"));
    auto *tabs = dialog->findChild<QTabWidget *>(QStringLiteral("axisSettingsTabs"));
    if (auto_x == nullptr || auto_y == nullptr || xmin == nullptr || xmax == nullptr || ymin == nullptr
        || ymax == nullptr || auto_right_y == nullptr || right_min == nullptr || right_max == nullptr
        || tabs == nullptr) {
        return QStringLiteral("axis dialog range editors missing after chart refresh");
    }
    if (auto_x->isChecked() != range.autoRangeX || auto_y->isChecked() != range.autoRangeY
        || auto_right_y->isChecked() != range.autoRangeRightY) {
        return QStringLiteral("axis dialog auto-range checkboxes did not refresh to the chart");
    }
    if (tabs->isTabEnabled(2) != range.hasRightY) {
        return QStringLiteral("axis dialog Right Y tab enabled=%1, chart hasRightY=%2")
            .arg(tabs->isTabEnabled(2) ? QStringLiteral("true") : QStringLiteral("false"),
                 range.hasRightY ? QStringLiteral("true") : QStringLiteral("false"));
    }
    const auto matches = [](QLineEdit *edit, double value) {
        double parsed = 0.0;
        if (!AxisSettingsDialog::parseAxisNumber(edit->text(), &parsed)) {
            return false;
        }
        const double scale = std::max(1.0, std::abs(value));
        return std::abs(parsed - value) <= 1e-9 * scale;
    };
    if (!matches(xmin, range.xMin) || !matches(xmax, range.xMax) || !matches(ymin, range.yMin)
        || !matches(ymax, range.yMax)) {
        return QStringLiteral("axis dialog range editors did not refresh to the chart: "
                              "dialog %1..%2 / %3..%4 chart %5..%6 / %7..%8")
            .arg(xmin->text(), xmax->text(), ymin->text(), ymax->text(),
                 QString::number(range.xMin, 'g', 17), QString::number(range.xMax, 'g', 17),
                 QString::number(range.yMin, 'g', 17), QString::number(range.yMax, 'g', 17));
    }
    if (range.hasRightY
        && (!matches(right_min, range.rightYMin) || !matches(right_max, range.rightYMax))) {
        return QStringLiteral("axis dialog Right Y editors did not refresh to the chart: "
                              "dialog %1..%2 chart %3..%4")
            .arg(right_min->text(), right_max->text(), QString::number(range.rightYMin, 'g', 17),
                 QString::number(range.rightYMax, 'g', 17));
    }
    return {};
}

inline QString seedManualRightYRange(MainWindow &window, int pane_index, double right_y_min,
                                     double right_y_max)
{
    ChartWidget *chart = window.chartPane(pane_index);
    if (chart == nullptr) {
        return QStringLiteral("chart pane %1 missing").arg(pane_index);
    }
    if (!chart->hasRightYAxis()) {
        return QStringLiteral("chart pane %1 has no Right Y axis").arg(pane_index);
    }
    ChartAxisRange range = chart->cartesianAxisRange();
    range.autoRangeRightY = false;
    range.rightYMin = right_y_min;
    range.rightYMax = right_y_max;
    range.hasRightY = true;
    chart->applyCartesianAxisRange(range);
    QApplication::processEvents();
    if (chart->viewport().autoRangeRightY() || chart->viewport().rightYMin() != right_y_min
        || chart->viewport().rightYMax() != right_y_max) {
        return QStringLiteral("manual Right Y range did not stick on pane %1").arg(pane_index);
    }
    return {};
}

inline QString seedManualXRange(MainWindow &window, int pane_index, double x_min, double x_max)
{
    ChartWidget *chart = window.chartPane(pane_index);
    if (chart == nullptr) {
        return QStringLiteral("chart pane %1 missing").arg(pane_index);
    }
    ChartAxisRange range = chart->cartesianAxisRange();
    range.autoRangeX = false;
    range.xMin = x_min;
    range.xMax = x_max;
    chart->applyCartesianAxisRange(range);
    QApplication::processEvents();
    if (chart->viewport().autoRangeX() || chart->viewport().xMin() != x_min
        || chart->viewport().xMax() != x_max) {
        return QStringLiteral("manual X range did not stick on pane %1").arg(pane_index);
    }
    return {};
}

inline QString seedManualYRange(MainWindow &window, int pane_index, double y_min, double y_max)
{
    ChartWidget *chart = window.chartPane(pane_index);
    if (chart == nullptr) {
        return QStringLiteral("chart pane %1 missing").arg(pane_index);
    }
    ChartAxisRange range = chart->cartesianAxisRange();
    range.autoRangeY = false;
    range.yMin = y_min;
    range.yMax = y_max;
    chart->applyCartesianAxisRange(range);
    QApplication::processEvents();
    if (chart->viewport().autoRangeY() || chart->viewport().yMin() != y_min
        || chart->viewport().yMax() != y_max) {
        return QStringLiteral("manual Y range did not stick on pane %1").arg(pane_index);
    }
    return {};
}

inline QString injectShiftedLiveSweep(MainWindow &window)
{
    auto *controller = window.findChild<VnaController *>();
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    ChartWidget *chart = window.chartPane(kAxisPaneLogMag);
    const double xmin_before = chart != nullptr ? chart->viewport().xMin() : 0.0;
    const double xmax_before = chart != nullptr ? chart->viewport().xMax() : 0.0;
    controller->setLiveSweep(axisShiftedSweep(), axisShiftedSweep());
    QApplication::processEvents();
    if (chart != nullptr && chart->viewport().autoRangeX()
        && chart->viewport().xMin() == xmin_before && chart->viewport().xMax() == xmax_before) {
        return QStringLiteral("shifted live sweep did not auto-fit the X axis");
    }
    return {};
}

inline QString startReplaySingleSweep(MainWindow &window, QSignalSpy *spy)
{
    auto *controller = window.findChild<VnaController *>();
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    if (!controller->isConnected()) {
        return QStringLiteral("ReplayVNA is not connected");
    }
    if (spy == nullptr || !spy->isValid()) {
        return QStringLiteral("sweepFinished spy is invalid");
    }
    controller->setSweepRange(1000000, 30000000, 1, 11);
    controller->setSweepMode(SweepMode::Single);
    controller->startSweep();
    QApplication::processEvents();
    return {};
}

inline QString popOutLogMagPane(MainWindow &window)
{
    window.popOutChartPane(kAxisPaneLogMag);
    QApplication::processEvents();
    if (!window.isChartPanePoppedOut(kAxisPaneLogMag)) {
        return QStringLiteral("logmag pane did not pop out");
    }
    return prepareCartesianPane(window, kAxisPaneLogMag);
}

inline QString tickAxisAutoRangeY(MainWindow &window)
{
    auto *dialog = visibleAxisSettingsDialog(window);
    if (dialog == nullptr) {
        return QStringLiteral("axis dialog missing while ticking Auto Range");
    }
    QString error = selectAxisTab(dialog, 1, QStringLiteral("Y-Axis"));
    if (!error.isEmpty()) {
        return error;
    }
    error = setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeY")), true,
                        QStringLiteral("axisAutoRangeY"));
    if (!error.isEmpty()) {
        return error;
    }
    ChartWidget *chart = window.chartPane(dialog->currentPaneIndex() >= 0 ? dialog->currentPaneIndex()
                                                                         : kAxisPaneLogMag);
    if (chart != nullptr && !chart->viewport().autoRangeY()) {
        return QStringLiteral("Auto Range Y did not preview");
    }
    return {};
}

inline QString tickAxisAutoRangeX(MainWindow &window)
{
    auto *dialog = visibleAxisSettingsDialog(window);
    if (dialog == nullptr) {
        return QStringLiteral("axis dialog missing while ticking Auto Range X");
    }
    QString error = selectAxisTab(dialog, 0, QStringLiteral("X-Axis"));
    if (!error.isEmpty()) {
        return error;
    }
    error = setCheckBox(dialog->findChild<QCheckBox *>(QStringLiteral("axisAutoRangeX")), true,
                        QStringLiteral("axisAutoRangeX"));
    if (!error.isEmpty()) {
        return error;
    }
    ChartWidget *chart = window.chartPane(dialog->currentPaneIndex() >= 0 ? dialog->currentPaneIndex()
                                                                         : kAxisPaneTdr);
    if (chart != nullptr && !chart->viewport().autoRangeX()) {
        return QStringLiteral("Auto Range X did not preview");
    }
    return {};
}

}  // namespace nanovna::scenario
