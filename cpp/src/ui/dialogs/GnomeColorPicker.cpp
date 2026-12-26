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

#include "ui/dialogs/GnomeColorPicker.hpp"

#include <QColorDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

namespace nanovna {
namespace {

int colorLuminance(const QColor &color)
{
    return (color.red() * 299 + color.green() * 587 + color.blue() * 114) / 1000;
}

QString contrastText(const QColor &color)
{
    return colorLuminance(color) > 140 ? QStringLiteral("#1b1f24") : QStringLiteral("#f5f7fa");
}

QString swatchBorder(const QColor &color, bool selected)
{
    if (!selected) {
        return QStringLiteral("1px solid #5e5c64");
    }
    return colorLuminance(color) > 140 ? QStringLiteral("2px solid #1b1f24")
                                       : QStringLiteral("2px solid #ffffff");
}

}  // namespace

GnomeColorPickerDialog::GnomeColorPickerDialog(QColor initial, QWidget *parent)
    : QDialog(parent)
    , selected_(initial.isValid() ? initial : QColor(0x99, 0xc1, 0xf1))
{
    setObjectName(QStringLiteral("gnomeColorPicker"));
    setWindowTitle(QStringLiteral("GNOME HIG colors"));
    auto *root = new QVBoxLayout(this);
    root->addWidget(new QLabel(QStringLiteral("Adwaita 9×5 palette"), this));

    auto *grid = new QGridLayout();
    grid->setSpacing(4);
    for (int column = 0; column < kGnomeHigColumns; ++column) {
        for (int row = 0; row < kGnomeHigRows; ++row) {
            const int index = column * kGnomeHigRows + row;
            const QColor color = gnomeHigSwatch(column, row);
            auto *button = new QToolButton(this);
            button->setObjectName(QStringLiteral("gnomeSwatch_%1_%2").arg(column).arg(row));
            button->setFixedSize(28, 28);
            button->setToolTip(QStringLiteral("%1 (%2)").arg(gnomeHigSwatchName(column, row),
                                                            colorToHex(color)));
            button->setStyleSheet(QStringLiteral("QToolButton { background-color: %1; border: 1px solid #5e5c64; }")
                                      .arg(colorToHex(color)));
            grid->addWidget(button, row, column);
            swatches_[static_cast<std::size_t>(index)] = button;
            connect(button, &QToolButton::clicked, this, [this, color]() { chooseColor(color); });
        }
    }
    root->addLayout(grid);

    auto *custom = new QPushButton(QStringLiteral("Custom…"), this);
    custom->setObjectName(QStringLiteral("gnomeCustomColor"));
    custom->setToolTip(QStringLiteral("Pick an arbitrary RGB or HSV color"));
    root->addWidget(custom);
    connect(custom, &QPushButton::clicked, this, &GnomeColorPickerDialog::openCustomDialog);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    if (QPushButton *ok_btn = buttons->button(QDialogButtonBox::Ok)) {
        ok_btn->setToolTip(QStringLiteral("Use the selected color"));
    }
    if (QPushButton *cancel_btn = buttons->button(QDialogButtonBox::Cancel)) {
        cancel_btn->setToolTip(QStringLiteral("Keep the previous color"));
    }
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    refreshSelection();
}

void GnomeColorPickerDialog::setSelectedColor(const QColor &color)
{
    if (color.isValid()) {
        selected_ = color;
        refreshSelection();
    }
}

void GnomeColorPickerDialog::chooseColor(const QColor &color)
{
    selected_ = color;
    refreshSelection();
}

void GnomeColorPickerDialog::openCustomDialog()
{
    const QColor chosen = QColorDialog::getColor(selected_, this, QStringLiteral("Custom color"));
    if (chosen.isValid()) {
        chooseColor(chosen);
    }
}

void GnomeColorPickerDialog::refreshSelection()
{
    for (int column = 0; column < kGnomeHigColumns; ++column) {
        for (int row = 0; row < kGnomeHigRows; ++row) {
            const int index = column * kGnomeHigRows + row;
            QToolButton *button = swatches_[static_cast<std::size_t>(index)];
            if (button == nullptr) {
                continue;
            }
            const QColor color = gnomeHigSwatch(column, row);
            const bool selected = color.rgb() == selected_.rgb();
            button->setStyleSheet(
                QStringLiteral("QToolButton { background-color: %1; border: %2; }")
                    .arg(colorToHex(color), swatchBorder(color, selected)));
        }
    }
}

ColorSwatchButton::ColorSwatchButton(QWidget *parent)
    : QPushButton(parent)
{
    setObjectName(QStringLiteral("colorSwatchButton"));
    setFixedSize(48, 24);
    setToolTip(QStringLiteral("Choose a GNOME HIG or custom color"));
    connect(this, &QPushButton::clicked, this, &ColorSwatchButton::openPicker);
    refreshAppearance();
}

void ColorSwatchButton::setColor(const QColor &color)
{
    if (!color.isValid()) {
        return;
    }
    color_ = color;
    refreshAppearance();
}

void ColorSwatchButton::openPicker()
{
    QWidget *host = window() != nullptr ? window() : parentWidget();
    GnomeColorPickerDialog dialog(color_, host);
    if (dialog.exec() == QDialog::Accepted) {
        setColor(dialog.selectedColor());
        emit colorChanged(color_);
    }
}

void ColorSwatchButton::refreshAppearance()
{
    setText(colorToHex(color_));
    setStyleSheet(
        QStringLiteral("QPushButton#colorSwatchButton { background-color: %1; color: %2; border: 1px solid #5e5c64; }")
            .arg(colorToHex(color_), contrastText(color_)));
}

}  // namespace nanovna
