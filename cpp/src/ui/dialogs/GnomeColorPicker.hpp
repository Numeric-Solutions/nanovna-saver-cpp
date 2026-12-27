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

#include "ui/charts/TraceStyle.hpp"

#include <QColor>
#include <QDialog>
#include <QPushButton>
#include <array>

class QComboBox;
class QGridLayout;
class QLabel;
class QToolButton;

namespace nanovna {

class GnomeColorPickerDialog : public QDialog
{
    Q_OBJECT

public:
    explicit GnomeColorPickerDialog(QColor initial, QWidget *parent = nullptr);

    [[nodiscard]] QColor selectedColor() const noexcept { return selected_; }
    void setSelectedColor(const QColor &color);
    [[nodiscard]] ColorPaletteId palette() const noexcept { return palette_; }
    void setPalette(ColorPaletteId palette);

private:
    void chooseColor(const QColor &color);
    void openCustomDialog();
    void applyPalette(ColorPaletteId palette, bool persist);
    void refreshPaletteGrid();
    void refreshSelection();

    QColor selected_;
    ColorPaletteId palette_ = kDefaultColorPalette;
    QComboBox *palette_combo_ = nullptr;
    QLabel *palette_caption_ = nullptr;
    std::array<QToolButton *, kColorPaletteSwatchCount> swatches_{};
};

class ColorSwatchButton : public QPushButton
{
    Q_OBJECT

public:
    explicit ColorSwatchButton(QWidget *parent = nullptr);

    void setColor(const QColor &color);
    [[nodiscard]] QColor color() const noexcept { return color_; }

signals:
    void colorChanged(const QColor &color);

private:
    void openPicker();
    void refreshAppearance();

    QColor color_ = QColor(0x99, 0xc1, 0xf1);
};

}  // namespace nanovna
