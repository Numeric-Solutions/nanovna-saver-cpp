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
#include "ui/dialogs/ColorPaletteGrid.hpp"

#include <QColor>
#include <QDialog>
#include <QPushButton>

class QComboBox;
class QEvent;
class QLabel;
class QObject;
class QWidget;

namespace nanovna {

class GnomeColorPickerDialog : public QDialog
{
    Q_OBJECT

public:
    explicit GnomeColorPickerDialog(QColor initial, QWidget *parent = nullptr);

    [[nodiscard]] QColor selectedColor() const noexcept { return selected_; }
    [[nodiscard]] QColor originalColor() const noexcept { return original_; }
    void setSelectedColor(const QColor &color);
    [[nodiscard]] ColorPaletteId colorPaletteId() const noexcept { return palette_; }
    void setColorPaletteId(ColorPaletteId palette);
    [[nodiscard]] ColorPaletteGridWidget *paletteGrid() const noexcept { return grid_; }
    [[nodiscard]] QWidget *compareSwatch() const noexcept { return compare_swatch_; }

signals:
    void colorPreviewChanged(const QColor &color);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void chooseColor(const QColor &color);
    void restoreOriginalColor();
    void openCustomDialog();
    void applyPalette(ColorPaletteId palette, bool persist);
    void refreshCurrentPreview();

    QColor original_;
    QColor selected_;
    ColorPaletteId palette_ = kDefaultColorPalette;
    QComboBox *palette_combo_ = nullptr;
    QLabel *palette_caption_ = nullptr;
    ColorPaletteGridWidget *grid_ = nullptr;
    QWidget *compare_swatch_ = nullptr;
    QLabel *original_hex_ = nullptr;
    QLabel *new_hex_ = nullptr;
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
    void colorPreviewChanged(const QColor &color);

private:
    void openPicker();
    void refreshAppearance();

    QColor color_ = QColor(0x99, 0xc1, 0xf1);
};

}  // namespace nanovna
