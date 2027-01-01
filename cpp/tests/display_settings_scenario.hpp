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

// Display settings scenario helpers.
//
// Display settings is a modal exec() dialog. Open it through View or the
// toolbar, drive every combo with key events, and close it from the nested
// ModalScenarioWatch callback. Helpers return error strings and never assert.

#include "dialog_scenario.hpp"
#include "session/DisplayLayout.hpp"
#include "session/VnaController.hpp"
#include "ui/charts/AxisStyle.hpp"
#include "ui/charts/ChartTheme.hpp"
#include "ui/charts/ChartTypes.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/OverlaySignal.hpp"
#include "ui/dialogs/DisplaySettingsDialog.hpp"
#include "ui/main_window.hpp"
#include "ui_snapshot.hpp"

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QSignalSpy>
#include <QToolBar>
#include <QtTest>

#include <functional>

namespace nanovna::scenario {

enum class DisplayEntry {
    ViewMenu,
    Toolbar,
};

enum class DisplayClosePath {
    CancelButton,
    OkButton,
    Escape,
    WindowClose,
};

inline AxisStyleSettings seededDisplayAxisStyle()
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

inline PaneOverlaySettings seededDisplayOverlay()
{
    PaneOverlaySettings overlay;
    overlay.signal = OverlaySignal::S11Swr;
    overlay.axis = OverlayAxis::RightY;
    return overlay;
}

inline DisplayLayout seededDisplayLayout()
{
    DisplayLayout layout;
    layout.grid = ChartGridLayout::OneByTwo;
    layout.theme = ChartThemeMode::Light;
    layout.chart_kinds = {ChartKind::PhaseS11, ChartKind::Swr, ChartKind::Smith, ChartKind::Tdr};
    return layout;
}

inline DisplayLayout editedDisplayLayout()
{
    DisplayLayout layout;
    layout.grid = ChartGridLayout::TwoByOne;
    layout.theme = ChartThemeMode::Dark;
    layout.chart_kinds = {ChartKind::LogMagS21, ChartKind::PhaseS21, ChartKind::GroupDelayS11,
                          ChartKind::RealImagS11};
    return layout;
}

inline QString requireDisplayLayout(const DisplayLayout &actual, const DisplayLayout &expected,
                                    const QString &context)
{
    if (actual.grid != expected.grid) {
        return QStringLiteral("%1 grid: expected %2 got %3")
            .arg(context)
            .arg(static_cast<int>(expected.grid))
            .arg(static_cast<int>(actual.grid));
    }
    if (actual.theme != expected.theme) {
        return QStringLiteral("%1 theme: expected %2 got %3")
            .arg(context)
            .arg(static_cast<int>(expected.theme))
            .arg(static_cast<int>(actual.theme));
    }
    for (int i = 0; i < 4; ++i) {
        if (actual.chart_kinds[static_cast<std::size_t>(i)]
            != expected.chart_kinds[static_cast<std::size_t>(i)]) {
            return QStringLiteral("%1 chart %2: expected %3 got %4")
                .arg(context)
                .arg(i + 1)
                .arg(static_cast<int>(expected.chart_kinds[static_cast<std::size_t>(i)]))
                .arg(static_cast<int>(actual.chart_kinds[static_cast<std::size_t>(i)]));
        }
    }
    return {};
}

inline QString requireDisplayAxisStyle(const AxisStyleSettings &actual, const AxisStyleSettings &expected,
                                      const QString &context)
{
    if (actual == expected) {
        return {};
    }
    return QStringLiteral("%1 axis style changed").arg(context);
}

inline QString requireDisplayOverlay(const PaneOverlaySettings &actual, const PaneOverlaySettings &expected,
                                     const QString &context)
{
    if (actual == expected) {
        return {};
    }
    return QStringLiteral("%1 overlay changed: signal %2 axis %3")
        .arg(context)
        .arg(static_cast<int>(actual.signal))
        .arg(static_cast<int>(actual.axis));
}

inline QString requireNonLayoutDisplaySettings(MainWindow &window, const QString &context)
{
    QString error = requireDisplayAxisStyle(window.currentAxisStyle(), seededDisplayAxisStyle(), context);
    ChartWidget *chart = window.chartPane(0);
    if (chart == nullptr) {
        return appendError(error, QStringLiteral("%1 chart pane 0 missing").arg(context));
    }
    error = appendError(error, requireDisplayOverlay(chart->overlaySettings(), seededDisplayOverlay(), context));
    return error;
}

inline QString seedDisplayLayout(MainWindow &window)
{
    window.setDisplayLayout(seededDisplayLayout());
    window.setAxisStyle(seededDisplayAxisStyle());
    ChartWidget *chart = window.chartPane(0);
    if (chart == nullptr) {
        return QStringLiteral("chart pane 0 missing while seeding Display settings");
    }
    chart->setOverlaySettings(seededDisplayOverlay());
    QApplication::processEvents();
    QString error = requireDisplayLayout(window.currentDisplayLayout(), seededDisplayLayout(),
                                         QStringLiteral("seeded display layout"));
    error = appendError(error, requireNonLayoutDisplaySettings(window, QStringLiteral("seeded")));
    return error;
}

inline DisplaySettingsDialog *activeDisplaySettingsDialog()
{
    return qobject_cast<DisplaySettingsDialog *>(QApplication::activeModalWidget());
}

inline QString clickToolbarAction(MainWindow &window, const QString &object_name)
{
    auto *toolbar = window.findChild<QToolBar *>(QStringLiteral("mainToolbar"));
    if (toolbar == nullptr) {
        return QStringLiteral("missing mainToolbar");
    }
    QAction *action = nullptr;
    for (QAction *candidate : toolbar->actions()) {
        if (candidate != nullptr && candidate->objectName() == object_name) {
            action = candidate;
            break;
        }
    }
    if (action == nullptr) {
        return QStringLiteral("missing toolbar action %1").arg(object_name);
    }
    if (!action->isEnabled()) {
        return QStringLiteral("toolbar action %1 is disabled").arg(object_name);
    }
    QWidget *button = toolbar->widgetForAction(action);
    return clickWidget(button, object_name);
}

inline QString requireComboData(QComboBox *combo, int data, const QString &name)
{
    if (combo == nullptr) {
        return QStringLiteral("missing combo %1").arg(name);
    }
    if (combo->currentData().toInt() != data) {
        return QStringLiteral("combo %1 is data %2, expected %3")
            .arg(name)
            .arg(combo->currentData().toInt())
            .arg(data);
    }
    return {};
}

inline QString requireDisplayCombos(DisplaySettingsDialog &dialog, const DisplayLayout &layout)
{
    QString error = requireComboData(dialog.findChild<QComboBox *>(QStringLiteral("displayGrid")),
                                     static_cast<int>(layout.grid), QStringLiteral("displayGrid"));
    error = appendError(error, requireComboData(dialog.findChild<QComboBox *>(QStringLiteral("displayTheme")),
                                               static_cast<int>(layout.theme),
                                               QStringLiteral("displayTheme")));
    for (int i = 0; i < 4; ++i) {
        const QString name = QStringLiteral("displayChart%1").arg(i + 1);
        error = appendError(error, requireComboData(dialog.findChild<QComboBox *>(name),
                                                   static_cast<int>(layout.chart_kinds[static_cast<std::size_t>(i)]),
                                                   name));
    }
    return error;
}

inline QString editDisplayCombos(DisplaySettingsDialog &dialog, const DisplayLayout &layout)
{
    QString error = chooseComboData(dialog.findChild<QComboBox *>(QStringLiteral("displayGrid")),
                                    static_cast<int>(layout.grid), QStringLiteral("displayGrid"));
    error = appendError(error, chooseComboData(dialog.findChild<QComboBox *>(QStringLiteral("displayTheme")),
                                              static_cast<int>(layout.theme), QStringLiteral("displayTheme")));
    for (int i = 0; i < 4; ++i) {
        const QString name = QStringLiteral("displayChart%1").arg(i + 1);
        error = appendError(error, chooseComboData(dialog.findChild<QComboBox *>(name),
                                                  static_cast<int>(layout.chart_kinds[static_cast<std::size_t>(i)]),
                                                  name));
    }
    if (!error.isEmpty()) {
        return error;
    }
    return requireDisplayCombos(dialog, layout);
}

inline QString clickDisplayButton(DisplaySettingsDialog &dialog, QDialogButtonBox::StandardButton which,
                                  const QString &name)
{
    auto *box = dialog.findChild<QDialogButtonBox *>();
    if (box == nullptr) {
        return QStringLiteral("Display settings has no button box");
    }
    return clickWidget(box->button(which), name);
}

inline QString closeDisplayDialog(DisplaySettingsDialog &dialog, DisplayClosePath path)
{
    if (path == DisplayClosePath::OkButton) {
        return clickDisplayButton(dialog, QDialogButtonBox::Ok, QStringLiteral("Display OK"));
    }
    if (path == DisplayClosePath::Escape) {
        return sendEscapeToFocusedControl(&dialog);
    }
    if (path == DisplayClosePath::WindowClose) {
        dialog.close();
        QApplication::processEvents();
        if (dialog.isVisible()) {
            return QStringLiteral("Display settings stayed open after the title-bar close");
        }
        return {};
    }
    return clickDisplayButton(dialog, QDialogButtonBox::Cancel, QStringLiteral("Display Cancel"));
}

inline QString triggerDisplaySettings(MainWindow &window, DisplayEntry entry)
{
    if (entry == DisplayEntry::Toolbar) {
        return clickToolbarAction(window, QStringLiteral("toolbarDisplay"));
    }
    return triggerViewAction(window, QStringLiteral("Display settings…"));
}

inline QString runDisplayModal(MainWindow &window, DisplayEntry entry,
                               const std::function<QString(MainWindow &, DisplaySettingsDialog &)> &body)
{
    if (!body) {
        return QStringLiteral("Display settings modal body is missing");
    }
    ModalScenarioWatch watch;
    watch.start([&]() -> QString {
        DisplaySettingsDialog *dialog = activeDisplaySettingsDialog();
        if (dialog == nullptr) {
            return QStringLiteral("Display settings dialog did not open");
        }
        QString error = body(window, *dialog);
        if (dialog->isVisible()) {
            const QString close_error =
                clickDisplayButton(*dialog, QDialogButtonBox::Cancel, QStringLiteral("Display Cancel"));
            error = appendError(error, close_error);
            if (dialog->isVisible()) {
                dialog->reject();
                QApplication::processEvents();
            }
        }
        return error;
    });
    const QString trigger_error = triggerDisplaySettings(window, entry);
    watch.stop();
    QApplication::processEvents();
    return appendError(trigger_error, watch.finishError());
}

inline QString connectReplayForDisplay(MainWindow &window)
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

inline QString startDisplayReplaySweep(MainWindow &window, QSignalSpy &spy)
{
    auto *controller = window.findChild<VnaController *>();
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    if (!controller->isConnected()) {
        return QStringLiteral("ReplayVNA is not connected");
    }
    if (!spy.isValid()) {
        return QStringLiteral("sweepFinished spy is invalid");
    }
    controller->setSweepRange(1000000, 30000000, 1, 11);
    controller->setSweepMode(SweepMode::Single);
    controller->startSweep();
    QApplication::processEvents();
    return {};
}

inline QString waitForDisplaySweep(VnaController &controller, QSignalSpy &spy, const QString &context)
{
    if (!QTest::qWaitFor([&]() { return spy.count() >= 1 && !controller.isSweeping(); }, 5000)) {
        return QStringLiteral("%1 sweepFinished did not arrive").arg(context);
    }
    return {};
}

inline QString injectShiftedDisplaySweep(MainWindow &window)
{
    auto *controller = window.findChild<VnaController *>();
    if (controller == nullptr) {
        return QStringLiteral("VnaController missing");
    }
    controller->setLiveSweep({{2000000, 0.05, 0.02},
                              {8000000, 0.15, -0.05},
                              {16000000, 0.08, 0.12},
                              {28000000, 0.25, 0.04},
                              {45000000, 0.11, -0.03}},
                             {{2000000, 0.05, 0.02},
                              {8000000, 0.15, -0.05},
                              {16000000, 0.08, 0.12},
                              {28000000, 0.25, 0.04},
                              {45000000, 0.11, -0.03}});
    QApplication::processEvents();
    return {};
}

}  // namespace nanovna::scenario
