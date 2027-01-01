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
#include "session/AnalysisReport.hpp"
#include "session/VnaController.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/dialogs/AboutDialog.hpp"
#include "ui/dialogs/AnalysisDialog.hpp"
#include "ui/main_window.hpp"
#include "ui_snapshot.hpp"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QToolBar>
#include <QtTest>

using nanovna::AboutDialog;
using nanovna::AnalysisDialog;
using nanovna::AnalysisKind;
using nanovna::MainWindow;
using nanovna::VnaController;
using nanovna::scenario::SnapshotPair;
using nanovna::scenario::UiSnapshot;
using nanovna::scenario::captureThenCloseRestore;
using nanovna::scenario::captureUiSnapshot;
using nanovna::scenario::chooseComboData;
using nanovna::scenario::clearProcessSettings;
using nanovna::scenario::clickWidget;
using nanovna::scenario::closeAndDestroy;
using nanovna::scenario::diffUiSnapshots;
using nanovna::scenario::diffUiSnapshotsPair;
using nanovna::scenario::isolateProcessSettings;
using nanovna::scenario::isolatedSettingsPath;
using nanovna::scenario::makeScenarioWindow;

class TestDialogAnalysisAbout : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanupTestCase();
    void analysisCloseAfterKindChangeLeavesSettingsUnchanged();
    void analysisCloseFromToolbarLeavesSettingsUnchanged();
    void analysisReopenKeepsKindAndLeavesSettingsUnchanged();
    void analysisSweepWithoutRunLeavesSettingsUnchanged();
    void analysisRunShowsResults();
    void analysisWindowCloseLeavesSettingsUnchanged();
    void analysisResetIsNotApplicable();
    void analysisQuickEditIsNotApplicable();
    void analysisThemeAndPlotKeepKindAndResults();
    void analysisOkIsNotApplicable();
    void analysisApplyIsNotApplicable();
    void aboutCloseLeavesSettingsUnchanged();
    void aboutReopenLeavesSettingsUnchanged();
    void aboutWindowCloseLeavesSettingsUnchanged();
    void aboutResetIsNotApplicable();
    void aboutQuickEditIsNotApplicable();
    void aboutThemePlotInterruptIsNotApplicable();
    void aboutSweepIsNotApplicable();
    void aboutOkIsNotApplicable();
    void aboutApplyIsNotApplicable();
};

namespace {

QString clickToolbarNamed(MainWindow &window, const QString &object_name)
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
    return clickWidget(toolbar->widgetForAction(action), object_name);
}

QString openAnalysisFromMenu(MainWindow &window)
{
    const QString error = nanovna::scenario::triggerEnabledAction(
        nanovna::scenario::findActionByText(&window, QStringLiteral("Sweep analysis…")),
        QStringLiteral("Sweep analysis…"));
    if (!error.isEmpty()) {
        return error;
    }
    AnalysisDialog *dialog = window.analysisDialog();
    if (dialog == nullptr || !dialog->isVisible()) {
        return QStringLiteral("Sweep analysis dialog did not open");
    }
    return {};
}

QString openAnalysisFromToolbar(MainWindow &window)
{
    const QString error = clickToolbarNamed(window, QStringLiteral("toolbarAnalysis"));
    if (!error.isEmpty()) {
        return error;
    }
    AnalysisDialog *dialog = window.findChild<AnalysisDialog *>();
    if (dialog == nullptr || !dialog->isVisible()) {
        return QStringLiteral("Sweep analysis dialog did not open from the toolbar");
    }
    return {};
}

QString analysisResultsText(AnalysisDialog &dialog)
{
    auto *results = dialog.findChild<QPlainTextEdit *>(QStringLiteral("analysisResults"));
    if (results == nullptr) {
        return QStringLiteral("analysisResults missing");
    }
    return results->toPlainText();
}

QString requireAnalysisResultsPrefix(AnalysisDialog &dialog, const QString &prefix, const QString &context)
{
    const QString text = analysisResultsText(dialog);
    if (text.startsWith(prefix)) {
        return {};
    }
    return QStringLiteral("%1: analysisResults '%2' does not start with '%3'").arg(context, text, prefix);
}

QString clickAnalysisRun(AnalysisDialog &dialog)
{
    return clickWidget(dialog.findChild<QPushButton *>(QStringLiteral("analysisRun")),
                       QStringLiteral("analysisRun"));
}

QString sweepReplayOnce(MainWindow &window, const QString &context)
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

QString closeAnalysisDialog(AnalysisDialog &dialog)
{
    auto *results = dialog.findChild<QPlainTextEdit *>(QStringLiteral("analysisResults"));
    if (results == nullptr) {
        return QStringLiteral("analysisResults missing");
    }
    const QString before = results->toPlainText();
    auto *box = dialog.findChild<QDialogButtonBox *>();
    if (box == nullptr) {
        return QStringLiteral("Sweep analysis has no button box");
    }
    const QString error = clickWidget(box->button(QDialogButtonBox::Close), QStringLiteral("Analysis Close"));
    if (!error.isEmpty()) {
        return error;
    }
    if (dialog.isVisible()) {
        return QStringLiteral("Sweep analysis stayed open after Close");
    }
    if (results->toPlainText() != before) {
        return QStringLiteral("Close changed analysisResults from '%1' to '%2'")
            .arg(before, results->toPlainText());
    }
    return {};
}

QString changeAnalysisKind(AnalysisDialog &dialog, AnalysisKind kind)
{
    auto *combo = dialog.findChild<QComboBox *>(QStringLiteral("analysisKind"));
    return chooseComboData(combo, static_cast<int>(kind), QStringLiteral("analysisKind"));
}

QString requireAnalysisKind(AnalysisDialog &dialog, AnalysisKind kind)
{
    auto *combo = dialog.findChild<QComboBox *>(QStringLiteral("analysisKind"));
    if (combo == nullptr) {
        return QStringLiteral("analysisKind missing");
    }
    if (combo->currentData().toInt() != static_cast<int>(kind)) {
        return QStringLiteral("analysisKind is %1, expected %2")
            .arg(combo->currentData().toInt())
            .arg(static_cast<int>(kind));
    }
    return {};
}

QString openAbout(MainWindow &window)
{
    auto *about = window.findChild<QAction *>(QStringLiteral("helpAbout"));
    const QString error = nanovna::scenario::triggerEnabledAction(about, QStringLiteral("About"));
    if (!error.isEmpty()) {
        return error;
    }
    auto *dialog = window.findChild<AboutDialog *>(QStringLiteral("aboutDialog"));
    if (dialog == nullptr || !dialog->isVisible()) {
        return QStringLiteral("About dialog did not open");
    }
    return {};
}

QString closeAbout(AboutDialog &dialog)
{
    auto *box = dialog.findChild<QDialogButtonBox *>();
    if (box == nullptr) {
        return QStringLiteral("About has no button box");
    }
    const QString error = clickWidget(box->button(QDialogButtonBox::Ok), QStringLiteral("About OK"));
    if (!error.isEmpty()) {
        return error;
    }
    if (dialog.isVisible()) {
        return QStringLiteral("About stayed open after OK");
    }
    return {};
}

QString connectReplay(MainWindow &window)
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

QString runControlCompare(const nanovna::scenario::ScenarioAction &seed,
                          const nanovna::scenario::ScenarioAction &actual_body, const QString &context)
{
    SnapshotPair control;
    {
        QString error;
        auto window = makeScenarioWindow();
        if (seed) {
            error = seed(*window);
        }
        if (!error.isEmpty()) {
            closeAndDestroy(window);
            return error;
        }
        control = captureThenCloseRestore(window);
        if (!control.error.isEmpty()) {
            return control.error;
        }
    }
    clearProcessSettings();

    SnapshotPair actual;
    QString error;
    auto window = makeScenarioWindow();
    if (seed) {
        error = seed(*window);
    }
    if (error.isEmpty() && actual_body) {
        error = actual_body(*window);
    }
    if (error.isEmpty()) {
        actual = captureThenCloseRestore(window);
        error = actual.error;
    } else {
        closeAndDestroy(window);
    }
    if (!error.isEmpty()) {
        return error;
    }
    return diffUiSnapshotsPair(control.live, actual.live, control.restored, actual.restored, context);
}

}  // namespace

void TestDialogAnalysisAbout::initTestCase()
{
    isolateProcessSettings(QStringLiteral("test_dialog_analysis_about"));
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
}

void TestDialogAnalysisAbout::init()
{
    clearProcessSettings();
}

void TestDialogAnalysisAbout::cleanupTestCase()
{
    const QString path = isolatedSettingsPath();
    QVERIFY2(!path.isEmpty(), "isolated settings path was not recorded");
    nanovna::scenario::removeIsolatedSettingsFiles();
    QVERIFY2(!QFile::exists(path), qPrintable(path));
}

void TestDialogAnalysisAbout::analysisCloseAfterKindChangeLeavesSettingsUnchanged()
{
    const QString error = runControlCompare(
        {},
        [](MainWindow &window) {
            QString body = openAnalysisFromMenu(window);
            AnalysisDialog *dialog = window.findChild<AnalysisDialog *>();
            if (body.isEmpty() && dialog == nullptr) {
                body = QStringLiteral("Sweep analysis dialog missing after open");
            }
            if (body.isEmpty()) {
                body = changeAnalysisKind(*dialog, AnalysisKind::CableLoss);
            }
            if (body.isEmpty()) {
                body = requireAnalysisKind(*dialog, AnalysisKind::CableLoss);
            }
            if (body.isEmpty()) {
                body = closeAnalysisDialog(*dialog);
            }
            return body;
        },
        QStringLiteral("Analysis Close"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAnalysisAbout::analysisCloseFromToolbarLeavesSettingsUnchanged()
{
    const QString error = runControlCompare(
        {},
        [](MainWindow &window) {
            QString body = openAnalysisFromToolbar(window);
            AnalysisDialog *dialog = window.findChild<AnalysisDialog *>();
            if (body.isEmpty() && dialog == nullptr) {
                body = QStringLiteral("Sweep analysis dialog missing after toolbar open");
            }
            if (body.isEmpty()) {
                body = changeAnalysisKind(*dialog, AnalysisKind::Vswr);
            }
            if (body.isEmpty()) {
                body = closeAnalysisDialog(*dialog);
            }
            return body;
        },
        QStringLiteral("Analysis toolbar Close"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAnalysisAbout::analysisReopenKeepsKindAndLeavesSettingsUnchanged()
{
    QString recorded;
    const QString error = runControlCompare(
        {},
        [&](MainWindow &window) {
            QString body = openAnalysisFromMenu(window);
            AnalysisDialog *dialog = window.findChild<AnalysisDialog *>();
            if (body.isEmpty() && dialog == nullptr) {
                body = QStringLiteral("Sweep analysis dialog missing after open");
            }
            if (body.isEmpty()) {
                body = changeAnalysisKind(*dialog, AnalysisKind::Resonance);
            }
            if (body.isEmpty()) {
                body = closeAnalysisDialog(*dialog);
            }
            if (body.isEmpty()) {
                body = openAnalysisFromMenu(window);
            }
            dialog = window.findChild<AnalysisDialog *>();
            if (body.isEmpty() && dialog == nullptr) {
                body = QStringLiteral("Sweep analysis dialog missing after reopen");
            }
            if (body.isEmpty()) {
                auto *combo = dialog->findChild<QComboBox *>(QStringLiteral("analysisKind"));
                if (combo == nullptr) {
                    body = QStringLiteral("analysisKind missing after reopen");
                } else if (combo->currentData().toInt() == static_cast<int>(AnalysisKind::Resonance)) {
                    recorded = QStringLiteral("reopen kept Resonance");
                } else if (combo->currentData().toInt() == static_cast<int>(AnalysisKind::PeakSearch)) {
                    recorded = QStringLiteral("reopen restored PeakSearch");
                } else {
                    body = QStringLiteral("analysisKind after reopen is %1").arg(combo->currentData().toInt());
                }
            }
            if (body.isEmpty()) {
                body = closeAnalysisDialog(*dialog);
            }
            return body;
        },
        QStringLiteral("Analysis reopen"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    // Intended: the dialog is reused after Close, so the last analysisKind
    // stays selected. Python keeps the same last analysis kind.
    QCOMPARE(recorded, QStringLiteral("reopen kept Resonance"));
}

void TestDialogAnalysisAbout::analysisSweepWithoutRunLeavesSettingsUnchanged()
{
    const auto sweep_once = [](MainWindow &window, const QString &context) {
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
        return QString();
    };

    QString error;
    SnapshotPair control;
    {
        auto window = makeScenarioWindow();
        error = connectReplay(*window);
        if (error.isEmpty()) {
            error = sweep_once(*window, QStringLiteral("control"));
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
        error = connectReplay(*window);
        if (error.isEmpty()) {
            error = openAnalysisFromMenu(*window);
        }
        AnalysisDialog *dialog = window ? window->findChild<AnalysisDialog *>() : nullptr;
        if (error.isEmpty() && dialog == nullptr) {
            error = QStringLiteral("Sweep analysis dialog missing after open");
        }
        if (error.isEmpty()) {
            error = sweep_once(*window, QStringLiteral("Sweep analysis"));
        }
        if (error.isEmpty()) {
            auto *results = dialog->findChild<QPlainTextEdit *>(QStringLiteral("analysisResults"));
            if (results == nullptr) {
                error = QStringLiteral("analysisResults missing");
            } else if (!results->toPlainText().isEmpty()) {
                error = QStringLiteral("analysisResults changed after a sweep without Run analysis");
            }
        }
        if (error.isEmpty()) {
            error = closeAnalysisDialog(*dialog);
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
                                    QStringLiteral("Analysis sweep Close"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAnalysisAbout::analysisRunShowsResults()
{
    QString error;
    auto window = makeScenarioWindow();
    error = connectReplay(*window);
    if (error.isEmpty()) {
        error = sweepReplayOnce(*window, QStringLiteral("before Run analysis"));
    }
    AnalysisDialog *dialog = nullptr;
    if (error.isEmpty()) {
        error = openAnalysisFromMenu(*window);
        dialog = window->findChild<AnalysisDialog *>();
        if (error.isEmpty() && dialog == nullptr) {
            error = QStringLiteral("Sweep analysis dialog missing after open");
        }
    }
    if (error.isEmpty()) {
        auto *results = dialog->findChild<QPlainTextEdit *>(QStringLiteral("analysisResults"));
        if (results == nullptr) {
            error = QStringLiteral("analysisResults missing");
        } else if (!results->toPlainText().isEmpty()) {
            error = QStringLiteral("analysisResults was not empty before Run analysis");
        } else {
            error = clickAnalysisRun(*dialog);
        }
        if (error.isEmpty()) {
            error = requireAnalysisResultsPrefix(*dialog, QStringLiteral("Peak search (11 points)"),
                                                 QStringLiteral("Peak search Run"));
        }
        if (error.isEmpty()) {
            error = changeAnalysisKind(*dialog, AnalysisKind::Vswr);
        }
        if (error.isEmpty()) {
            error = clickAnalysisRun(*dialog);
        }
        if (error.isEmpty()) {
            error = requireAnalysisResultsPrefix(*dialog, QStringLiteral("VSWR"),
                                                 QStringLiteral("VSWR Run"));
        }
    }
    if (error.isEmpty()) {
        error = closeAnalysisDialog(*dialog);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAnalysisAbout::analysisWindowCloseLeavesSettingsUnchanged()
{
    const QString error = runControlCompare(
        {},
        [](MainWindow &window) {
            QString body = openAnalysisFromMenu(window);
            AnalysisDialog *dialog = window.findChild<AnalysisDialog *>();
            if (body.isEmpty() && dialog == nullptr) {
                body = QStringLiteral("Sweep analysis dialog missing after open");
            }
            if (body.isEmpty()) {
                body = changeAnalysisKind(*dialog, AnalysisKind::BandPass);
            }
            return body;
        },
        QStringLiteral("Analysis window close"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAnalysisAbout::analysisResetIsNotApplicable()
{
    // N/A: Sweep analysis has Close only; there is no Reset.
    const QString reason = QStringLiteral("S3 N/A: Sweep analysis has no Reset");
    QVERIFY2(!reason.isEmpty(), "Analysis S3 needs a one-line N/A reason");
}

void TestDialogAnalysisAbout::analysisQuickEditIsNotApplicable()
{
    // N/A: Sweep analysis has no quick-edit menu.
    const QString reason = QStringLiteral("S4 N/A: Sweep analysis has no quick-edit menu");
    QVERIFY2(!reason.isEmpty(), "Analysis S4 needs a one-line N/A reason");
}

void TestDialogAnalysisAbout::analysisThemeAndPlotKeepKindAndResults()
{
    QString error;
    auto window = makeScenarioWindow();
    error = connectReplay(*window);
    if (error.isEmpty()) {
        error = sweepReplayOnce(*window, QStringLiteral("before Analysis theme interrupt"));
    }
    AnalysisDialog *dialog = nullptr;
    if (error.isEmpty()) {
        error = openAnalysisFromMenu(*window);
        dialog = window->findChild<AnalysisDialog *>();
        if (error.isEmpty() && dialog == nullptr) {
            error = QStringLiteral("Sweep analysis dialog missing after open");
        }
    }
    if (error.isEmpty()) {
        error = changeAnalysisKind(*dialog, AnalysisKind::CableLoss);
    }
    if (error.isEmpty()) {
        error = clickAnalysisRun(*dialog);
    }
    if (error.isEmpty() && analysisResultsText(*dialog).isEmpty()) {
        error = QStringLiteral("Run analysis left analysisResults empty before the theme change");
    }
    const QString results_before = dialog != nullptr ? analysisResultsText(*dialog) : QString();
    if (error.isEmpty()) {
        error = nanovna::scenario::triggerViewAction(*window, QStringLiteral("Light theme"));
    }
    if (error.isEmpty() && (dialog == nullptr || !dialog->isVisible())) {
        error = QStringLiteral("Sweep analysis closed after the theme change");
    }
    if (error.isEmpty()) {
        error = requireAnalysisKind(*dialog, AnalysisKind::CableLoss);
    }
    if (error.isEmpty() && analysisResultsText(*dialog) != results_before) {
        error = QStringLiteral("theme change rewrote analysisResults");
    }
    if (error.isEmpty()) {
        nanovna::ChartWidget *chart = window->chartPane(1);
        if (chart == nullptr) {
            error = QStringLiteral("logmag pane missing");
        } else {
            QMenu menu;
            chart->fillContextMenu(&menu);
            QMenu *plot_type = nanovna::scenario::findSubMenu(&menu, QStringLiteral("Plot Type"));
            error = nanovna::scenario::triggerEnabledAction(
                nanovna::scenario::findMenuAction(plot_type, QStringLiteral("S11 Phase")),
                QStringLiteral("Plot Type S11 Phase"));
        }
    }
    if (error.isEmpty() && (dialog == nullptr || !dialog->isVisible())) {
        error = QStringLiteral("Sweep analysis closed after the plot-type change");
    }
    if (error.isEmpty()) {
        error = requireAnalysisKind(*dialog, AnalysisKind::CableLoss);
    }
    if (error.isEmpty() && analysisResultsText(*dialog) != results_before) {
        error = QStringLiteral("plot-type change rewrote analysisResults");
    }
    if (error.isEmpty()) {
        error = closeAnalysisDialog(*dialog);
    }
    closeAndDestroy(window);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAnalysisAbout::analysisOkIsNotApplicable()
{
    // N/A: Sweep analysis has Close, not OK. Run analysis writes read-only results.
    const QString reason = QStringLiteral("S8 N/A: Sweep analysis has Close, not OK");
    QVERIFY2(!reason.isEmpty(), "Analysis S8 needs a one-line N/A reason");
}

void TestDialogAnalysisAbout::analysisApplyIsNotApplicable()
{
    // N/A: Sweep analysis has no Apply button.
    const QString reason = QStringLiteral("S9 N/A: Sweep analysis has no Apply");
    QVERIFY2(!reason.isEmpty(), "Analysis S9 needs a one-line N/A reason");
}

void TestDialogAnalysisAbout::aboutCloseLeavesSettingsUnchanged()
{
    const QString error = runControlCompare(
        {},
        [](MainWindow &window) {
            QString body = openAbout(window);
            auto *dialog = window.findChild<AboutDialog *>(QStringLiteral("aboutDialog"));
            if (body.isEmpty() && dialog == nullptr) {
                body = QStringLiteral("About dialog missing after open");
            }
            if (body.isEmpty()) {
                body = closeAbout(*dialog);
            }
            return body;
        },
        QStringLiteral("About Close"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAnalysisAbout::aboutReopenLeavesSettingsUnchanged()
{
    const QString error = runControlCompare(
        {},
        [](MainWindow &window) {
            QString body = openAbout(window);
            auto *dialog = window.findChild<AboutDialog *>(QStringLiteral("aboutDialog"));
            if (body.isEmpty() && dialog == nullptr) {
                body = QStringLiteral("About dialog missing after open");
            }
            if (body.isEmpty()) {
                body = closeAbout(*dialog);
            }
            if (body.isEmpty()) {
                body = openAbout(window);
            }
            dialog = window.findChild<AboutDialog *>(QStringLiteral("aboutDialog"));
            if (body.isEmpty() && (dialog == nullptr || !dialog->isVisible())) {
                body = QStringLiteral("About dialog did not reopen");
            }
            if (body.isEmpty()) {
                body = closeAbout(*dialog);
            }
            return body;
        },
        QStringLiteral("About reopen"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAnalysisAbout::aboutWindowCloseLeavesSettingsUnchanged()
{
    const QString error = runControlCompare(
        {},
        [](MainWindow &window) {
            return openAbout(window);
        },
        QStringLiteral("About window close"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogAnalysisAbout::aboutResetIsNotApplicable()
{
    // N/A: About has no editable settings and no Reset.
    const QString reason = QStringLiteral("S3 N/A: About has no editable settings and no Reset");
    QVERIFY2(!reason.isEmpty(), "About S3 needs a one-line N/A reason");
}

void TestDialogAnalysisAbout::aboutQuickEditIsNotApplicable()
{
    // N/A: About has no quick-edit menu.
    const QString reason = QStringLiteral("S4 N/A: About has no quick-edit menu");
    QVERIFY2(!reason.isEmpty(), "About S4 needs a one-line N/A reason");
}

void TestDialogAnalysisAbout::aboutThemePlotInterruptIsNotApplicable()
{
    // N/A: About is modal and does not own theme, plot, units, or overlay.
    const QString reason =
        QStringLiteral("S5 N/A: About is modal and does not own theme, plot, units, or overlay");
    QVERIFY2(!reason.isEmpty(), "About S5 needs a one-line N/A reason");
}

void TestDialogAnalysisAbout::aboutSweepIsNotApplicable()
{
    // N/A: About has no sweep-owned fields.
    const QString reason = QStringLiteral("S6 N/A: About has no sweep-owned fields");
    QVERIFY2(!reason.isEmpty(), "About S6 needs a one-line N/A reason");
}

void TestDialogAnalysisAbout::aboutOkIsNotApplicable()
{
    // N/A: About OK only closes the dialog; it commits no settings.
    const QString reason = QStringLiteral("S8 N/A: About OK only closes the dialog");
    QVERIFY2(!reason.isEmpty(), "About S8 needs a one-line N/A reason");
}

void TestDialogAnalysisAbout::aboutApplyIsNotApplicable()
{
    // N/A: About has no Apply button.
    const QString reason = QStringLiteral("S9 N/A: About has no Apply");
    QVERIFY2(!reason.isEmpty(), "About S9 needs a one-line N/A reason");
}

QTEST_MAIN(TestDialogAnalysisAbout)
#include "test_dialog_analysis_about.moc"
