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
#include "display_settings_scenario.hpp"
#include "scenario_settings.hpp"
#include "session/VnaController.hpp"
#include "ui/dialogs/DisplaySettingsDialog.hpp"
#include "ui/main_window.hpp"
#include "ui_snapshot.hpp"

#include <QApplication>
#include <QFile>
#include <QSignalSpy>
#include <QtTest>

using nanovna::DisplayLayout;
using nanovna::DisplaySettingsDialog;
using nanovna::MainWindow;
using nanovna::VnaController;
using nanovna::scenario::DisplayClosePath;
using nanovna::scenario::DisplayEntry;
using nanovna::scenario::SnapshotPair;
using nanovna::scenario::UiSnapshot;
using nanovna::scenario::captureThenCloseRestore;
using nanovna::scenario::captureUiSnapshot;
using nanovna::scenario::clearProcessSettings;
using nanovna::scenario::closeAndDestroy;
using nanovna::scenario::connectReplayForDisplay;
using nanovna::scenario::diffUiSnapshots;
using nanovna::scenario::diffUiSnapshotsPair;
using nanovna::scenario::diffUiSnapshotsPrefix;
using nanovna::scenario::editDisplayCombos;
using nanovna::scenario::editedDisplayLayout;
using nanovna::scenario::injectShiftedDisplaySweep;
using nanovna::scenario::isolatedSettingsPath;
using nanovna::scenario::isolateProcessSettings;
using nanovna::scenario::makeScenarioWindow;
using nanovna::scenario::closeDisplayDialog;
using nanovna::scenario::requireDisplayCombos;
using nanovna::scenario::requireDisplayLayout;
using nanovna::scenario::requireNonLayoutDisplaySettings;
using nanovna::scenario::runDisplayModal;
using nanovna::scenario::seedDisplayLayout;
using nanovna::scenario::seededDisplayAxisStyle;
using nanovna::scenario::seededDisplayOverlay;
using nanovna::scenario::seededDisplayLayout;
using nanovna::scenario::startDisplayReplaySweep;
using nanovna::scenario::waitForDisplaySweep;

class TestDialogDisplaySettings : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanupTestCase();
    void s1CancelFromViewRestoresControlState();
    void s1CancelFromToolbarRestoresControlState();
    void s1EscapeFromViewRestoresControlState();
    void s1TitleBarCloseRestoresControlState();
    void s8OkFromViewCommitsGridThemeAndChartCombos();
    void s8OkFromToolbarCommitsGridThemeAndChartCombos();
    void s6ReplaySweepWhileModalOpenDoesNotChangeLayout();
    void s2ReopenIsNotApplicable();
    void s3ResetIsNotApplicable();
    void s4QuickEditIsNotApplicable();
    void s5ThemePlotUnitsOverlayInterruptIsNotApplicable();
    void s7WindowCloseWhileModalIsNotApplicable();
    void s9ApplyIsNotApplicable();
};

namespace {

QString runDisplayCancel(DisplayEntry entry, DisplayClosePath path)
{
    SnapshotPair control;
    {
        QString error;
        auto window = makeScenarioWindow();
        error = seedDisplayLayout(*window);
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

    QString error;
    SnapshotPair actual;
    auto window = makeScenarioWindow();
    error = seedDisplayLayout(*window);
    if (error.isEmpty()) {
        const UiSnapshot seeded = captureUiSnapshot(*window);
        error = runDisplayModal(*window, entry, [&](MainWindow &live, DisplaySettingsDialog &dialog) {
            QString body = requireDisplayCombos(dialog, seededDisplayLayout());
            if (!body.isEmpty()) {
                return body;
            }
            body = editDisplayCombos(dialog, editedDisplayLayout());
            if (!body.isEmpty()) {
                return body;
            }
            body = requireDisplayLayout(live.currentDisplayLayout(), seededDisplayLayout(),
                                        QStringLiteral("live layout while Display settings is open"));
            if (!body.isEmpty()) {
                return body;
            }
            const UiSnapshot open_edit = captureUiSnapshot(live);
            body = diffUiSnapshotsPrefix(seeded, open_edit, QStringLiteral("settings."),
                                         QStringLiteral("settings while Display settings edits are uncommitted"));
            if (!body.isEmpty()) {
                return body;
            }
            return closeDisplayDialog(dialog, path);
        });
    }
    if (error.isEmpty()) {
        error = requireDisplayLayout(window->currentDisplayLayout(), seededDisplayLayout(),
                                     QStringLiteral("layout after Display Cancel"));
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
    return diffUiSnapshotsPair(control.live, actual.live, control.restored, actual.restored,
                               QStringLiteral("Display Cancel"));
}

QString runDisplayOk(DisplayEntry entry)
{
    QString error;
    UiSnapshot control_ok;
    {
        auto control = makeScenarioWindow();
        error = seedDisplayLayout(*control);
        if (error.isEmpty()) {
            control->setDisplayLayout(editedDisplayLayout());
            QApplication::processEvents();
            error = requireDisplayLayout(control->currentDisplayLayout(), editedDisplayLayout(),
                                         QStringLiteral("control layout after setDisplayLayout"));
        }
        if (error.isEmpty()) {
            control_ok = captureUiSnapshot(*control);
        }
        closeAndDestroy(control);
    }
    clearProcessSettings();

    auto window = makeScenarioWindow();
    if (error.isEmpty()) {
        error = seedDisplayLayout(*window);
    }
    if (error.isEmpty()) {
        error = runDisplayModal(*window, entry, [&](MainWindow &live, DisplaySettingsDialog &dialog) {
            QString body = requireDisplayCombos(dialog, seededDisplayLayout());
            if (!body.isEmpty()) {
                return body;
            }
            body = editDisplayCombos(dialog, editedDisplayLayout());
            if (!body.isEmpty()) {
                return body;
            }
            body = requireDisplayLayout(live.currentDisplayLayout(), seededDisplayLayout(),
                                        QStringLiteral("live layout before Display OK"));
            if (!body.isEmpty()) {
                return body;
            }
            body = requireNonLayoutDisplaySettings(live, QStringLiteral("before Display OK"));
            if (!body.isEmpty()) {
                return body;
            }
            return closeDisplayDialog(dialog, DisplayClosePath::OkButton);
        });
    }
    UiSnapshot after_ok;
    if (error.isEmpty()) {
        error = requireDisplayLayout(window->currentDisplayLayout(), editedDisplayLayout(),
                                     QStringLiteral("layout after Display OK"));
    }
    if (error.isEmpty()) {
        error = requireNonLayoutDisplaySettings(*window, QStringLiteral("after Display OK"));
    }
    if (error.isEmpty()) {
        after_ok = captureUiSnapshot(*window);
        if (window->currentAxisStyle() != seededDisplayAxisStyle()) {
            error = QStringLiteral("Display OK reset axis style");
        }
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPrefix(control_ok, after_ok, QStringLiteral("settings."),
                                      QStringLiteral("settings after Display OK"));
    }
    if (error.isEmpty()) {
        error = diffUiSnapshotsPrefix(control_ok, after_ok, QStringLiteral("live."),
                                      QStringLiteral("live after Display OK"));
    }
    if (error.isEmpty()) {
        window->close();
        QApplication::processEvents();
        error = requireDisplayLayout(window->currentDisplayLayout(), editedDisplayLayout(),
                                     QStringLiteral("layout after Display OK close"));
    }
    SnapshotPair restored;
    if (error.isEmpty()) {
        closeAndDestroy(window);
        auto next = makeScenarioWindow();
        error = requireDisplayLayout(next->currentDisplayLayout(), editedDisplayLayout(),
                                     QStringLiteral("layout in the restored window"));
        if (error.isEmpty()) {
            restored.live = captureUiSnapshot(*next);
            const DisplayLayout loaded = next->currentDisplayLayout();
            error = requireDisplayLayout(loaded, editedDisplayLayout(),
                                         QStringLiteral("restored live layout"));
        }
        if (error.isEmpty()) {
            error = requireNonLayoutDisplaySettings(*next, QStringLiteral("restored after Display OK"));
        }
        if (error.isEmpty()) {
            error = diffUiSnapshotsPrefix(after_ok, restored.live, QStringLiteral("live.axis."),
                                          QStringLiteral("axis style after Display OK restore"));
        }
        if (error.isEmpty()) {
            error = diffUiSnapshotsPrefix(after_ok, restored.live, QStringLiteral("settings.axis."),
                                          QStringLiteral("saved axis style after Display OK"));
        }
        if (error.isEmpty()) {
            error = diffUiSnapshotsPrefix(after_ok, restored.live, QStringLiteral("settings.overlay."),
                                          QStringLiteral("saved overlay after Display OK"));
        }
        if (error.isEmpty() && next->chartPane(0) != nullptr
            && next->chartPane(0)->overlaySettings() != seededDisplayOverlay()) {
            error = QStringLiteral("restored overlay after Display OK does not match the seed");
        }
        closeAndDestroy(next);
    } else {
        closeAndDestroy(window);
    }
    return error;
}

}  // namespace

void TestDialogDisplaySettings::initTestCase()
{
    isolateProcessSettings(QStringLiteral("test_dialog_display_settings"));
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
}

void TestDialogDisplaySettings::init()
{
    clearProcessSettings();
}

void TestDialogDisplaySettings::cleanupTestCase()
{
    const QString path = isolatedSettingsPath();
    QVERIFY2(!path.isEmpty(), "isolated settings path was not recorded");
    nanovna::scenario::removeIsolatedSettingsFiles();
    QVERIFY2(!QFile::exists(path), qPrintable(path));
}

void TestDialogDisplaySettings::s1CancelFromViewRestoresControlState()
{
    const QString error = runDisplayCancel(DisplayEntry::ViewMenu, DisplayClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogDisplaySettings::s1CancelFromToolbarRestoresControlState()
{
    const QString error = runDisplayCancel(DisplayEntry::Toolbar, DisplayClosePath::CancelButton);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogDisplaySettings::s1EscapeFromViewRestoresControlState()
{
    const QString error = runDisplayCancel(DisplayEntry::ViewMenu, DisplayClosePath::Escape);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogDisplaySettings::s1TitleBarCloseRestoresControlState()
{
    const QString error = runDisplayCancel(DisplayEntry::ViewMenu, DisplayClosePath::WindowClose);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogDisplaySettings::s8OkFromViewCommitsGridThemeAndChartCombos()
{
    const QString error = runDisplayOk(DisplayEntry::ViewMenu);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogDisplaySettings::s8OkFromToolbarCommitsGridThemeAndChartCombos()
{
    const QString error = runDisplayOk(DisplayEntry::Toolbar);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogDisplaySettings::s6ReplaySweepWhileModalOpenDoesNotChangeLayout()
{
    QString error;
    SnapshotPair control;
    {
        auto window = makeScenarioWindow();
        if (error.isEmpty()) {
            error = seedDisplayLayout(*window);
        }
        if (error.isEmpty()) {
            error = connectReplayForDisplay(*window);
        }
        auto *controller = window ? window->findChild<VnaController *>() : nullptr;
        QSignalSpy spy(controller, &VnaController::sweepFinished);
        if (error.isEmpty()) {
            error = startDisplayReplaySweep(*window, spy);
        }
        if (error.isEmpty() && controller != nullptr) {
            error = waitForDisplaySweep(*controller, spy, QStringLiteral("control"));
        }
        if (error.isEmpty()) {
            error = injectShiftedDisplaySweep(*window);
        }
        if (error.isEmpty()) {
            error = requireDisplayLayout(window->currentDisplayLayout(), seededDisplayLayout(),
                                         QStringLiteral("control layout after sweep"));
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
            error = seedDisplayLayout(*window);
        }
        if (error.isEmpty()) {
            error = connectReplayForDisplay(*window);
        }
        auto *controller = window ? window->findChild<VnaController *>() : nullptr;
        QSignalSpy spy(controller, &VnaController::sweepFinished);
        if (error.isEmpty()) {
            const UiSnapshot before_modal = captureUiSnapshot(*window);
            error = runDisplayModal(*window, DisplayEntry::ViewMenu,
                                    [&](MainWindow &live, DisplaySettingsDialog &dialog) {
                                        QString body = editDisplayCombos(dialog, editedDisplayLayout());
                                        if (!body.isEmpty()) {
                                            return body;
                                        }
                                        body = startDisplayReplaySweep(live, spy);
                                        if (!body.isEmpty()) {
                                            return body;
                                        }
                                        if (controller == nullptr) {
                                            return QStringLiteral("VnaController missing");
                                        }
                                        body = waitForDisplaySweep(*controller, spy,
                                                                   QStringLiteral("Display settings modal"));
                                        if (!body.isEmpty()) {
                                            return body;
                                        }
                                        body = injectShiftedDisplaySweep(live);
                                        if (!body.isEmpty()) {
                                            return body;
                                        }
                                        body = requireDisplayLayout(
                                            live.currentDisplayLayout(), seededDisplayLayout(),
                                            QStringLiteral("layout while Display settings stayed open during a sweep"));
                                        if (!body.isEmpty()) {
                                            return body;
                                        }
                                        body = requireDisplayCombos(dialog, editedDisplayLayout());
                                        if (!body.isEmpty()) {
                                            return body;
                                        }
                                        const UiSnapshot during = captureUiSnapshot(live);
                                        body = diffUiSnapshotsPrefix(
                                            before_modal, during, QStringLiteral("settings.layout."),
                                            QStringLiteral("settings.layout during Display modal sweep"));
                                        if (!body.isEmpty()) {
                                            return body;
                                        }
                                        return closeDisplayDialog(dialog, DisplayClosePath::CancelButton);
                                    });
        }
        if (error.isEmpty()) {
            error = requireDisplayLayout(window->currentDisplayLayout(), seededDisplayLayout(),
                                         QStringLiteral("layout after Display Cancel following a sweep"));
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
                                    QStringLiteral("Display sweep Cancel"));
    }
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void TestDialogDisplaySettings::s2ReopenIsNotApplicable()
{
    // N/A: Display settings is modal exec() and is destroyed when exec() returns.
    const QString reason =
        QStringLiteral("S2 N/A: Display settings is modal exec() and is destroyed after close");
    QVERIFY2(!reason.isEmpty(), "S2 needs a one-line N/A reason");
}

void TestDialogDisplaySettings::s3ResetIsNotApplicable()
{
    // N/A: Display settings has OK and Cancel only; there is no Reset.
    const QString reason = QStringLiteral("S3 N/A: Display settings has no Reset");
    QVERIFY2(!reason.isEmpty(), "S3 needs a one-line N/A reason");
}

void TestDialogDisplaySettings::s4QuickEditIsNotApplicable()
{
    // N/A: Display settings has no quick-edit menu.
    const QString reason = QStringLiteral("S4 N/A: Display settings has no quick-edit menu");
    QVERIFY2(!reason.isEmpty(), "S4 needs a one-line N/A reason");
}

void TestDialogDisplaySettings::s5ThemePlotUnitsOverlayInterruptIsNotApplicable()
{
    // N/A: the dialog itself edits theme and plot type; S8 covers that commit.
    const QString reason = QStringLiteral(
        "S5 N/A: Display settings is the theme and plot editor; S8 covers that commit");
    QVERIFY2(!reason.isEmpty(), "S5 needs a one-line N/A reason");
}

void TestDialogDisplaySettings::s7WindowCloseWhileModalIsNotApplicable()
{
    // N/A: exec() blocks the main window, so S1 covers close after Cancel.
    const QString reason = QStringLiteral(
        "S7 N/A: Display settings exec() blocks the main window; close after Cancel is covered");
    QVERIFY2(!reason.isEmpty(), "S7 needs a one-line N/A reason");
}

void TestDialogDisplaySettings::s9ApplyIsNotApplicable()
{
    // N/A: Display settings has no Apply button.
    const QString reason = QStringLiteral("S9 N/A: Display settings has no Apply");
    QVERIFY2(!reason.isEmpty(), "S9 needs a one-line N/A reason");
}

QTEST_MAIN(TestDialogDisplaySettings)
#include "test_dialog_display_settings.moc"
