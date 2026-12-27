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

#include "session/SessionSettings.hpp"

#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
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

int comboIndexForPalette(const QComboBox *combo, ColorPaletteId palette)
{
    if (combo == nullptr) {
        return 0;
    }
    const int index = combo->findData(static_cast<int>(sanitizeColorPalette(palette)));
    return index >= 0 ? index : 0;
}

}  // namespace

GnomeColorPickerDialog::GnomeColorPickerDialog(QColor initial, QWidget *parent)
    : QDialog(parent)
    , selected_(initial.isValid() ? initial : QColor(0x99, 0xc1, 0xf1))
{
    setObjectName(QStringLiteral("gnomeColorPicker"));
    setWindowTitle(QStringLiteral("Colors"));
    auto *root = new QVBoxLayout(this);

    auto *palette_row = new QHBoxLayout();
    auto *palette_label = new QLabel(QStringLiteral("Palette:"), this);
    palette_label->setObjectName(QStringLiteral("gnomePaletteLabel"));
    palette_combo_ = new QComboBox(this);
    palette_combo_->setObjectName(QStringLiteral("gnomePaletteCombo"));
    palette_combo_->setToolTip(QStringLiteral("Choose a 9×5 color palette"));
    for (const ColorPaletteId id : colorPaletteIds()) {
        palette_combo_->addItem(colorPaletteName(id), static_cast<int>(id));
    }
    palette_row->addWidget(palette_label);
    palette_row->addWidget(palette_combo_, 1);
    root->addLayout(palette_row);

    palette_caption_ = new QLabel(this);
    palette_caption_->setObjectName(QStringLiteral("gnomePaletteCaption"));
    root->addWidget(palette_caption_);

    auto *grid = new QGridLayout();
    grid->setSpacing(4);
    for (int column = 0; column < kColorPaletteColumns; ++column) {
        for (int row = 0; row < kColorPaletteRows; ++row) {
            const int index = column * kColorPaletteRows + row;
            auto *button = new QToolButton(this);
            button->setObjectName(QStringLiteral("gnomeSwatch_%1_%2").arg(column).arg(row));
            button->setFixedSize(28, 28);
            grid->addWidget(button, row, column);
            swatches_[static_cast<std::size_t>(index)] = button;
            connect(button, &QToolButton::clicked, this, [this, column, row]() {
                chooseColor(colorPaletteSwatch(palette_, column, row));
            });
        }
    }
    root->addLayout(grid);

    auto *custom = new QPushButton(QStringLiteral("Custom…"), this);
    custom->setObjectName(QStringLiteral("gnomeCustomColor"));
    custom->setToolTip(QStringLiteral("Pick an arbitrary RGB or HSV color"));
    root->addWidget(custom);
    connect(custom, &QPushButton::clicked, this, &GnomeColorPickerDialog::openCustomDialog);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->setObjectName(QStringLiteral("gnomeColorPickerButtons"));
    if (QPushButton *ok_btn = buttons->button(QDialogButtonBox::Ok)) {
        ok_btn->setObjectName(QStringLiteral("gnomeColorPickerOk"));
        ok_btn->setToolTip(QStringLiteral("Use the selected color"));
    }
    if (QPushButton *cancel_btn = buttons->button(QDialogButtonBox::Cancel)) {
        cancel_btn->setObjectName(QStringLiteral("gnomeColorPickerCancel"));
        cancel_btn->setToolTip(QStringLiteral("Keep the previous color"));
    }
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    QSettings settings;
    applyPalette(loadColorPickerPalette(settings), false);
    connect(palette_combo_, &QComboBox::currentIndexChanged, this, [this](int) {
        if (palette_combo_ == nullptr) {
            return;
        }
        applyPalette(static_cast<ColorPaletteId>(palette_combo_->currentData().toInt()), true);
    });
}

void GnomeColorPickerDialog::setSelectedColor(const QColor &color)
{
    if (color.isValid()) {
        selected_ = color;
        refreshSelection();
    }
}

void GnomeColorPickerDialog::setPalette(ColorPaletteId palette)
{
    applyPalette(palette, true);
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

void GnomeColorPickerDialog::applyPalette(ColorPaletteId palette, bool persist)
{
    palette_ = sanitizeColorPalette(palette);
    if (palette_combo_ != nullptr) {
        const bool blocked = palette_combo_->blockSignals(true);
        palette_combo_->setCurrentIndex(comboIndexForPalette(palette_combo_, palette_));
        palette_combo_->blockSignals(blocked);
    }
    if (palette_caption_ != nullptr) {
        palette_caption_->setText(QStringLiteral("%1 9×5 palette").arg(colorPaletteName(palette_)));
    }
    refreshPaletteGrid();
    refreshSelection();
    if (persist) {
        QSettings settings;
        saveColorPickerPalette(settings, palette_);
    }
}

void GnomeColorPickerDialog::refreshPaletteGrid()
{
    for (int column = 0; column < kColorPaletteColumns; ++column) {
        for (int row = 0; row < kColorPaletteRows; ++row) {
            const int index = column * kColorPaletteRows + row;
            QToolButton *button = swatches_[static_cast<std::size_t>(index)];
            if (button == nullptr) {
                continue;
            }
            const QColor color = colorPaletteSwatch(palette_, column, row);
            button->setToolTip(QStringLiteral("%1 (%2)").arg(colorPaletteSwatchName(palette_, column, row),
                                                            colorToHex(color)));
            button->setStyleSheet(
                QStringLiteral("QToolButton { background-color: %1; border: 1px solid #5e5c64; }")
                    .arg(colorToHex(color)));
        }
    }
}

void GnomeColorPickerDialog::refreshSelection()
{
    for (int column = 0; column < kColorPaletteColumns; ++column) {
        for (int row = 0; row < kColorPaletteRows; ++row) {
            const int index = column * kColorPaletteRows + row;
            QToolButton *button = swatches_[static_cast<std::size_t>(index)];
            if (button == nullptr) {
                continue;
            }
            const QColor color = colorPaletteSwatch(palette_, column, row);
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
    setToolTip(QStringLiteral("Choose a palette or custom color"));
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
    setStyleSheet(QStringLiteral("QPushButton { background-color: %1; color: %2; border: 1px solid #5e5c64; }")
                      .arg(colorToHex(color_), contrastText(color_)));
}

}  // namespace nanovna
