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

// Key-at-a-time typing helper for QLineEdit and QAbstractSpinBox fields.
//
// typeOneKeyAtATime() focuses the inner line edit, selects the current text,
// and sends one key per character. After every key it runs the interrupt hook,
// then checks the visible text (including a spin-box suffix), that the field
// still has focus, that no premature error appeared, and, when the field
// commits only on editingFinished / Apply, that the committed value is still
// the pre-edit value. commitTypedField() then sends Return, Tab, a focus-out
// click, or an Apply click. Helpers return an error string and never assert,
// so a test can end with one QVERIFY2. QEXPECT_FAIL must wrap only the
// remaining known-bug check.
//
// Never use QTest::keyClicks(whole string) as the only path: that helper
// sends keys back-to-back and misses a rewrite between keystrokes.

#include <QAbstractSpinBox>
#include <QApplication>
#include <QChar>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QSpinBox>
#include <QString>
#include <QStringList>
#include <QKeyEvent>
#include <QWidget>
#include <QtTest>

#include <functional>

namespace nanovna::scenario {

enum class TypingInterrupt {
    None,
    ProcessEvents,
    SweepUpdate,
    MarkerModelRefresh,
    ConnectRefresh,
};

enum class TypingCommit {
    None,
    Return,
    Tab,
    FocusOut,
    Apply,
};

using TypingHook = std::function<QString()>;

struct TypedField {
    QWidget *widget = nullptr;
    QString name;
    TypingHook committed_text;
    TypingHook premature_error;
    bool committed_updates_per_key = false;
};

struct TypingRequest {
    TypedField field;
    QString text;
    QStringList expected_visible;
    QString committed_before;
    TypingHook interrupt;
    bool select_all = true;
    bool require_focus = true;
    bool require_no_premature_error = true;
    bool require_committed_unchanged = true;
};

inline QLineEdit *typingLineEdit(QWidget *field)
{
    if (field == nullptr) {
        return nullptr;
    }
    if (auto *edit = qobject_cast<QLineEdit *>(field)) {
        return edit;
    }
    if (qobject_cast<QAbstractSpinBox *>(field) != nullptr) {
        return field->findChild<QLineEdit *>();
    }
    return nullptr;
}

inline QString visibleTypedText(QWidget *field)
{
    QLineEdit *edit = typingLineEdit(field);
    return edit != nullptr ? edit->text() : QString();
}

inline QString typingFieldName(const TypedField &field)
{
    if (!field.name.isEmpty()) {
        return field.name;
    }
    if (field.widget != nullptr && !field.widget->objectName().isEmpty()) {
        return field.widget->objectName();
    }
    return QStringLiteral("<unnamed field>");
}

inline QString focusTypedField(QWidget *field, const QString &name)
{
    QLineEdit *edit = typingLineEdit(field);
    if (edit == nullptr) {
        return QStringLiteral("missing line edit %1").arg(name);
    }
    if (!edit->isEnabled() || !edit->isVisible()) {
        return QStringLiteral("line edit %1 is hidden or disabled").arg(name);
    }
    if (QWidget *window = edit->window()) {
        window->raise();
        window->activateWindow();
        QApplication::processEvents();
    }
    QTest::mouseClick(edit, Qt::LeftButton);
    QApplication::processEvents();
    edit->setFocus(Qt::OtherFocusReason);
    QApplication::processEvents();
    if (!edit->hasFocus()) {
        return QStringLiteral("line edit %1 did not take focus").arg(name);
    }
    return {};
}

inline QString clickTypedChar(QLineEdit *edit, QChar ch, const QString &name)
{
    if (edit == nullptr) {
        return QStringLiteral("missing line edit %1").arg(name);
    }
    if (ch == QLatin1Char(' ')) {
        QTest::keyClick(edit, Qt::Key_Space);
    } else if (ch.isLetter() && ch.isUpper()) {
        // Offscreen QTest::keyClick drops Shift and inserts the lowercase
        // letter. A KeyPress that carries the uppercase text is still one key.
        const Qt::Key key = static_cast<Qt::Key>(ch.unicode());
        QKeyEvent press(QEvent::KeyPress, key, Qt::ShiftModifier, QString(ch));
        QKeyEvent release(QEvent::KeyRelease, key, Qt::ShiftModifier, QString(ch));
        QApplication::sendEvent(edit, &press);
        QApplication::sendEvent(edit, &release);
    } else if (ch.unicode() < 128) {
        const char latin = ch.toLatin1();
        if (latin == 0) {
            return QStringLiteral("line edit %1 cannot type U+%2")
                .arg(name)
                .arg(static_cast<int>(ch.unicode()), 4, 16, QLatin1Char('0'));
        }
        QTest::keyClick(edit, latin);
    } else {
        return QStringLiteral("line edit %1 cannot type U+%2")
            .arg(name)
            .arg(static_cast<int>(ch.unicode()), 4, 16, QLatin1Char('0'));
    }
    QApplication::processEvents();
    return {};
}

inline QString runTypingInterrupt(const TypingHook &interrupt)
{
    if (interrupt) {
        const QString error = interrupt();
        if (!error.isEmpty()) {
            return error;
        }
    } else {
        QApplication::processEvents();
    }
    return {};
}

inline QString checkTypedVisible(QWidget *field, const QString &expected, const QString &name,
                                 const QString &typed_so_far)
{
    const QString visible = visibleTypedText(field);
    if (visible != expected) {
        return QStringLiteral("%1 shows '%2' after typing '%3', expected '%4'")
            .arg(name, visible, typed_so_far, expected);
    }
    return {};
}

inline QString checkTypedFocus(QWidget *field, const QString &name)
{
    QLineEdit *edit = typingLineEdit(field);
    if (edit == nullptr || !edit->hasFocus()) {
        return QStringLiteral("%1 lost focus while typing").arg(name);
    }
    return {};
}

inline QString checkNoPrematureError(const TypedField &field)
{
    if (!field.premature_error) {
        return {};
    }
    const QString error = field.premature_error();
    if (!error.isEmpty()) {
        return QStringLiteral("%1 reported a premature error: %2").arg(typingFieldName(field), error);
    }
    return {};
}

inline QString checkCommittedUnchanged(const TypedField &field, const QString &committed_before)
{
    if (!field.committed_text) {
        return {};
    }
    const QString now = field.committed_text();
    if (now != committed_before) {
        return QStringLiteral("%1 committed value changed to '%2' before commit, expected '%3'")
            .arg(typingFieldName(field), now, committed_before);
    }
    return {};
}

inline QString typeOneKeyAtATime(const TypingRequest &request)
{
    const QString name = typingFieldName(request.field);
    QLineEdit *edit = typingLineEdit(request.field.widget);
    if (edit == nullptr) {
        return QStringLiteral("missing line edit %1").arg(name);
    }
    if (!request.expected_visible.isEmpty()
        && request.expected_visible.size() != request.text.size()) {
        return QStringLiteral("%1 expected_visible has %2 entries for %3 keys")
            .arg(name)
            .arg(request.expected_visible.size())
            .arg(request.text.size());
    }
    QString error = focusTypedField(request.field.widget, name);
    if (!error.isEmpty()) {
        return error;
    }
    if (request.select_all) {
        edit->selectAll();
        QApplication::processEvents();
    }
    QString typed;
    for (qsizetype i = 0; i < request.text.size(); ++i) {
        error = clickTypedChar(edit, request.text.at(i), name);
        if (!error.isEmpty()) {
            return error;
        }
        typed.append(request.text.at(i));
        error = runTypingInterrupt(request.interrupt);
        if (!error.isEmpty()) {
            return error;
        }
        if (!request.expected_visible.isEmpty()) {
            error = checkTypedVisible(request.field.widget, request.expected_visible.at(i), name, typed);
            if (!error.isEmpty()) {
                return error;
            }
        }
        if (request.require_focus) {
            error = checkTypedFocus(request.field.widget, name);
            if (!error.isEmpty()) {
                return error;
            }
        }
        if (request.require_no_premature_error) {
            error = checkNoPrematureError(request.field);
            if (!error.isEmpty()) {
                return error;
            }
        }
        const bool unchanged = request.require_committed_unchanged
            && !request.field.committed_updates_per_key;
        if (unchanged) {
            error = checkCommittedUnchanged(request.field, request.committed_before);
            if (!error.isEmpty()) {
                return error;
            }
        }
    }
    return {};
}

inline QString commitTypedField(QWidget *field, TypingCommit commit, QWidget *target, const QString &name)
{
    QLineEdit *edit = typingLineEdit(field);
    if (edit == nullptr) {
        return QStringLiteral("missing line edit %1").arg(name);
    }
    switch (commit) {
    case TypingCommit::None:
        return {};
    case TypingCommit::Return:
        QTest::keyClick(edit, Qt::Key_Return);
        QApplication::processEvents();
        return {};
    case TypingCommit::Tab:
        QTest::keyClick(edit, Qt::Key_Tab);
        QApplication::processEvents();
        return {};
    case TypingCommit::FocusOut:
        if (target == nullptr) {
            return QStringLiteral("%1 has no focus-out target").arg(name);
        }
        QTest::mouseClick(target, Qt::LeftButton);
        QApplication::processEvents();
        return {};
    case TypingCommit::Apply:
        if (target == nullptr) {
            return QStringLiteral("%1 has no Apply button").arg(name);
        }
        if (!target->isEnabled() || !target->isVisible()) {
            return QStringLiteral("Apply target for %1 is hidden or disabled").arg(name);
        }
        QTest::mouseClick(target, Qt::LeftButton);
        QApplication::processEvents();
        return {};
    }
    return QStringLiteral("%1 has an unknown commit path").arg(name);
}

inline QString typeAndCommit(const TypingRequest &request, TypingCommit commit, QWidget *target,
                             const QString &expected_committed, const QString &expected_visible_after)
{
    QString error = typeOneKeyAtATime(request);
    if (!error.isEmpty()) {
        return error;
    }
    const QString name = typingFieldName(request.field);
    error = commitTypedField(request.field.widget, commit, target, name);
    if (!error.isEmpty()) {
        return error;
    }
    if (!expected_visible_after.isNull()
        && visibleTypedText(request.field.widget) != expected_visible_after) {
        return QStringLiteral("%1 shows '%2' after commit, expected '%3'")
            .arg(name, visibleTypedText(request.field.widget), expected_visible_after);
    }
    if (request.field.committed_text && !expected_committed.isNull()) {
        const QString now = request.field.committed_text();
        if (now != expected_committed) {
            return QStringLiteral("%1 committed '%2' after commit, expected '%3'")
                .arg(name, now, expected_committed);
        }
    }
    return {};
}

inline QString clickTypedSpecialKey(QWidget *field, Qt::Key key, const QString &name,
                                    Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    QLineEdit *edit = typingLineEdit(field);
    QWidget *target = edit != nullptr ? static_cast<QWidget *>(edit) : field;
    if (target == nullptr) {
        return QStringLiteral("missing field %1").arg(name);
    }
    QTest::keyClick(target, key, modifiers);
    QApplication::processEvents();
    return {};
}

inline QString typeSpinKeys(QAbstractSpinBox *spin, const QString &text, const QString &name,
                            TypingCommit commit = TypingCommit::Tab)
{
    if (spin == nullptr) {
        return QStringLiteral("missing spin %1").arg(name);
    }
    TypingRequest request;
    request.field.widget = spin;
    request.field.name = name;
    request.field.committed_updates_per_key = spin->keyboardTracking();
    request.text = text;
    request.require_committed_unchanged = !spin->keyboardTracking();
    QString error = typeOneKeyAtATime(request);
    if (!error.isEmpty()) {
        return error;
    }
    return commitTypedField(spin, commit, nullptr, name);
}

inline QString typeLineEditKeys(QLineEdit *edit, const QString &text, const QString &name,
                                TypingCommit commit = TypingCommit::Tab)
{
    if (edit == nullptr) {
        return QStringLiteral("missing line edit %1").arg(name);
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
    return commitTypedField(edit, commit, nullptr, name);
}

}  // namespace nanovna::scenario
