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
#include <QWidget>
#include <array>

class QToolButton;

namespace nanovna {

class ColorPaletteGridWidget : public QWidget
{
    Q_OBJECT

public:
    explicit ColorPaletteGridWidget(QWidget *parent = nullptr);

    void setColorPaletteId(ColorPaletteId palette);
    [[nodiscard]] ColorPaletteId colorPaletteId() const noexcept { return palette_; }
    void setSelectedColor(const QColor &color);
    [[nodiscard]] QColor selectedColor() const noexcept { return selected_; }
    [[nodiscard]] QToolButton *swatchButton(int column, int row) const;
    [[nodiscard]] QColor swatchColor(int column, int row) const;
    [[nodiscard]] bool swatchSelected(int column, int row) const;
    [[nodiscard]] bool hasTwoToneSelectionBorder() const noexcept { return true; }
    [[nodiscard]] QColor selectionOuterRingColor() const;
    [[nodiscard]] QColor selectionInnerRingColor() const;

signals:
    void colorClicked(const QColor &color);

private:
    void refreshGrid();
    void refreshSelection();

    ColorPaletteId palette_ = kDefaultColorPalette;
    QColor selected_ = QColor(0x99, 0xc1, 0xf1);
    std::array<QToolButton *, kColorPaletteSwatchCount> swatches_{};
};

}  // namespace nanovna
