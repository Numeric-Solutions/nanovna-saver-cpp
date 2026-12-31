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

// Generic dialog scenario driver.
//
// runCancelScenario(seed, commonActions, open, edit, afterEdit, close) compares
// a control run with the full edit/Cancel sequence. The control run repeats
// non-dialog actions such as Layout 2x2. Settings are checked while the
// preview is open, after the dialog opens and again after the edits. After
// commonActions the whole settings. prefix is compared with the control.
// After Cancel, close the MainWindow so ~MainWindow persists, then restore a
// fresh window from QSettings. Live and restored snapshots compare in full.
// S7 close-and-restore comparisons filter non-persisted fields, because axis
// ranges and marker frequencies are not saved. After edit, the snapshot must
// change unless the caller opts out. Helpers return error strings and never
// assert, so each test can end with one QVERIFY2.
//
// Modal helper: start a nested callback with QTimer::singleShot(0) before
// the triggering call. The callback returns an error string. A repeating
// watchdog records an error and keeps closing leftover modals until stop().
// stop() also cancels a pending singleShot if no dialog opened. Do not
// QVERIFY inside the nested callback. The default watchdog is 30 s; tests of
// the error paths may pass a shorter timeout.
//
// Popup mode is for QMenu::exec / context menus. A plain popup is not a
// modal widget, so the default modal check would report that the dialog did
// not open. The watchdog still closes activePopupWidget().

#include "scenario_settings.hpp"
#include "ui/main_window.hpp"
#include "ui_snapshot.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QTimer>
#include <QWidget>
#include <QtTest>

#include <functional>
#include <memory>
#include <utility>

namespace nanovna::scenario {

inline constexpr int kModalWatchdogMs = 30000;

using ScenarioAction = std::function<QString(MainWindow &)>;
using SnapshotHook = std::function<UiSnapshot(MainWindow &)>;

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

inline QMenu *findSubMenu(QMenu *menu, const QString &text)
{
    QAction *action = findMenuAction(menu, text);
    return action != nullptr ? action->menu() : nullptr;
}

inline void closeLeftoverPopups()
{
    while (QWidget *popup = QApplication::activePopupWidget()) {
        popup->close();
        QApplication::processEvents();
        if (QApplication::activePopupWidget() == popup) {
            break;
        }
    }
}

inline void closeLeftoverModals()
{
    closeLeftoverPopups();
    while (QWidget *modal = QApplication::activeModalWidget()) {
        modal->close();
        QApplication::processEvents();
        if (QApplication::activeModalWidget() == modal) {
            break;
        }
    }
    closeLeftoverPopups();
}

enum class ModalWatchTarget {
    Modal,
    Popup,
};

class ModalScenarioWatch
{
public:
    bool ran = false;
    QString error;

    explicit ModalScenarioWatch(int watchdog_ms = kModalWatchdogMs)
        : watchdog_ms_(watchdog_ms)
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

    void start(std::function<QString()> body, ModalWatchTarget target = ModalWatchTarget::Modal)
    {
        ran = false;
        error.clear();
        target_ = target;
        action_.stop();
        QObject::disconnect(&action_, nullptr, nullptr, nullptr);
        action_.setSingleShot(true);
        QObject::connect(&action_, &QTimer::timeout, &action_,
                         [this, body = std::move(body)]() mutable {
                             ran = true;
                             if (target_ == ModalWatchTarget::Popup) {
                                 if (QApplication::activePopupWidget() == nullptr) {
                                     if (error.isEmpty()) {
                                         error = QStringLiteral("popup menu did not open");
                                     }
                                     return;
                                 }
                             } else if (QApplication::activeModalWidget() == nullptr) {
                                 if (error.isEmpty()) {
                                     error = QStringLiteral("modal dialog did not open");
                                 }
                                 return;
                             }
                             const QString body_error = body();
                             if (!body_error.isEmpty() && error.isEmpty()) {
                                 error = body_error;
                             }
                             if (target_ == ModalWatchTarget::Popup) {
                                 if (QApplication::activePopupWidget() != nullptr) {
                                     if (error.isEmpty()) {
                                         error = QStringLiteral("popup still open after callback");
                                     }
                                     closeLeftoverPopups();
                                 }
                             } else if (QApplication::activeModalWidget() != nullptr) {
                                 if (error.isEmpty()) {
                                     error = QStringLiteral("modal still open after callback");
                                 }
                                 closeLeftoverModals();
                             }
                         });
        action_.start(0);
        watchdog_.start(watchdog_ms_);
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
    int watchdog_ms_ = kModalWatchdogMs;
    ModalWatchTarget target_ = ModalWatchTarget::Modal;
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

inline QString triggerViewAction(MainWindow &window, const QString &text)
{
    return triggerEnabledAction(findActionByText(&window, text), text);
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

inline void reactivateDialog(QWidget *dialog)
{
    if (dialog == nullptr) {
        return;
    }
    dialog->raise();
    dialog->activateWindow();
    QApplication::processEvents();
}

inline QString setCheckBox(QCheckBox *box, bool checked, const QString &name)
{
    if (box == nullptr) {
        return QStringLiteral("missing checkbox %1").arg(name);
    }
    if (box->isChecked() == checked) {
        return QStringLiteral("checkbox %1 was already %2")
            .arg(name, checked ? QStringLiteral("checked") : QStringLiteral("unchecked"));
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
    if (QWidget *window = spin->window()) {
        reactivateDialog(window);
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
    bool ok = false;
    const double typed = text.toDouble(&ok);
    if (!ok) {
        return QStringLiteral("spin %1 typed text %2 is not a number").arg(name, text);
    }
    if (spin->value() != typed) {
        return QStringLiteral("spin %1 did not take %2 (value %3)")
            .arg(name, text, QString::number(spin->value(), 'g', 17));
    }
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
    if (combo->currentIndex() == target) {
        return QStringLiteral("combo %1 was already at data %2").arg(name).arg(data);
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

inline QString sendEscapeToFocusedControl(QWidget *fallback)
{
    QWidget *target = QApplication::focusWidget();
    if (target == nullptr) {
        target = fallback;
    }
    if (target == nullptr) {
        return QStringLiteral("no focused control for Escape");
    }
    QTest::keyClick(target, Qt::Key_Escape);
    QApplication::processEvents();
    return {};
}

inline std::unique_ptr<MainWindow> makeScenarioWindow()
{
    auto window = std::make_unique<MainWindow>();
    window->show();
    QApplication::processEvents();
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
    UiSnapshot seeded;
    QString error;
};

inline UiSnapshot captureWithHook(MainWindow &window, const SnapshotHook &snapshot)
{
    if (snapshot) {
        return snapshot(window);
    }
    return captureUiSnapshot(window);
}

inline SnapshotPair captureLiveThenRestore(const SnapshotHook &snapshot)
{
    SnapshotPair pair;
    auto restored = std::make_unique<MainWindow>();
    restored->show();
    QApplication::processEvents();
    pair.restored = captureWithHook(*restored, snapshot);
    closeAndDestroy(restored);
    return pair;
}

inline SnapshotPair captureThenCloseRestore(std::unique_ptr<MainWindow> &window,
                                            const SnapshotHook &snapshot = {})
{
    SnapshotPair pair;
    if (!window) {
        pair.error = QStringLiteral("window missing before capture");
        return pair;
    }
    pair.live = captureWithHook(*window, snapshot);
    closeAndDestroy(window);
    SnapshotPair restored = captureLiveThenRestore(snapshot);
    pair.restored = restored.restored;
    return pair;
}

inline QString appendError(const QString &first, const QString &second)
{
    if (first.isEmpty()) {
        return second;
    }
    if (second.isEmpty()) {
        return first;
    }
    return first + QLatin1Char('\n') + second;
}

inline QString runCancelScenario(const ScenarioAction &seed, const ScenarioAction &commonActions,
                                 const ScenarioAction &open, const ScenarioAction &edit,
                                 const ScenarioAction &afterEdit, const ScenarioAction &close,
                                 const SnapshotHook &snapshot = {}, bool require_edit_change = true)
{
    clearProcessSettings();
    if (!open) {
        return QStringLiteral("cancel scenario is missing the open step");
    }
    if (!edit) {
        return QStringLiteral("cancel scenario is missing the edit step");
    }
    if (!close) {
        return QStringLiteral("cancel scenario is missing the close step");
    }
    SnapshotPair control;
    UiSnapshot seeded_control;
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
        seeded_control = captureWithHook(*window, snapshot);
        if (commonActions) {
            error = commonActions(*window);
            if (!error.isEmpty()) {
                closeAndDestroy(window);
                return error;
            }
        }
        control = captureThenCloseRestore(window, snapshot);
        if (!control.error.isEmpty()) {
            return control.error;
        }
    }
    clearProcessSettings();

    QString error;
    auto window = makeScenarioWindow();
    if (seed) {
        error = seed(*window);
    }
    if (!error.isEmpty()) {
        closeAndDestroy(window);
        return error;
    }
    error = open(*window);
    if (!error.isEmpty()) {
        closeAndDestroy(window);
        return error;
    }
    const UiSnapshot after_open = captureWithHook(*window, snapshot);
    error = diffUiSnapshotsPrefix(seeded_control, after_open, QStringLiteral("settings."),
                                  QStringLiteral("settings after open"));
    if (!error.isEmpty()) {
        closeAndDestroy(window);
        return error;
    }
    error = edit(*window);
    if (!error.isEmpty()) {
        closeAndDestroy(window);
        return error;
    }
    const UiSnapshot after_edit = captureWithHook(*window, snapshot);
    if (require_edit_change
        && diffUiSnapshots(snapshotWithoutDialogFields(after_open), snapshotWithoutDialogFields(after_edit),
                           QStringLiteral("snapshot after edit"))
               .isEmpty()) {
        closeAndDestroy(window);
        return QStringLiteral("edit did not change the snapshot");
    }
    error = diffUiSnapshotsPrefix(seeded_control, after_edit, QStringLiteral("settings."),
                                  QStringLiteral("settings after edit"));
    if (!error.isEmpty()) {
        closeAndDestroy(window);
        return error;
    }
    if (commonActions) {
        error = commonActions(*window);
        if (!error.isEmpty()) {
            closeAndDestroy(window);
            return error;
        }
        const UiSnapshot after_common = captureWithHook(*window, snapshot);
        error = diffUiSnapshotsPrefix(control.live, after_common, QStringLiteral("settings."),
                                      QStringLiteral("settings after common actions"));
        if (!error.isEmpty()) {
            closeAndDestroy(window);
            return error;
        }
    }
    QString extra;
    if (afterEdit) {
        extra = afterEdit(*window);
    }
    error = close(*window);
    if (!error.isEmpty()) {
        closeAndDestroy(window);
        return appendError(extra, error);
    }
    const SnapshotPair actual = captureThenCloseRestore(window, snapshot);
    if (!actual.error.isEmpty()) {
        return appendError(extra, actual.error);
    }
    return appendError(extra, diffUiSnapshotsPair(control.live, actual.live, control.restored,
                                                  actual.restored, QStringLiteral("Cancel")));
}

}  // namespace nanovna::scenario
