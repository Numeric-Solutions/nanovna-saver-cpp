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

#include "ui/dialogs/ColorPaletteGrid.hpp"

#include <QGridLayout>
#include <QPainter>
#include <QPaintEvent>
#include <QToolButton>

namespace nanovna {
namespace {

class ColorSwatchToolButton : public QToolButton
{
public:
    explicit ColorSwatchToolButton(QWidget *parent = nullptr)
        : QToolButton(parent)
    {
        setFixedSize(28, 28);
        setAutoRaise(false);
        setFocusPolicy(Qt::NoFocus);
    }

    void setSwatchColor(const QColor &color)
    {
        color_ = color;
        update();
    }

    void setSelectedSwatch(bool selected)
    {
        selected_ = selected;
        setProperty("selected", selected);
        update();
    }

    [[nodiscard]] QColor swatchColor() const noexcept { return color_; }
    [[nodiscard]] bool selectedSwatch() const noexcept { return selected_; }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        static_cast<void>(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, false);
        painter.fillRect(rect(), color_.isValid() ? color_ : QColor(0x99, 0xc1, 0xf1));
        if (selected_) {
            painter.setPen(QPen(QColor(0x12, 0x14, 0x18), 2));
            painter.drawRect(rect().adjusted(1, 1, -2, -2));
            painter.setPen(QPen(QColor(0xf4, 0xf6, 0xf8), 2));
            painter.drawRect(rect().adjusted(3, 3, -4, -4));
        } else {
            painter.setPen(QPen(QColor(0x5e, 0x5c, 0x64), 1));
            painter.drawRect(rect().adjusted(0, 0, -1, -1));
        }
    }

private:
    QColor color_ = QColor(0x99, 0xc1, 0xf1);
    bool selected_ = false;
};

}  // namespace

ColorPaletteGridWidget::ColorPaletteGridWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("colorPaletteGrid"));
    auto *grid = new QGridLayout(this);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(4);
    for (int column = 0; column < kColorPaletteColumns; ++column) {
        for (int row = 0; row < kColorPaletteRows; ++row) {
            const int index = column * kColorPaletteRows + row;
            auto *button = new ColorSwatchToolButton(this);
            button->setObjectName(QStringLiteral("gnomeSwatch_%1_%2").arg(column).arg(row));
            grid->addWidget(button, row, column);
            swatches_[static_cast<std::size_t>(index)] = button;
            connect(button, &QToolButton::clicked, this, [this, column, row]() {
                const QColor color = colorPaletteSwatch(palette_, column, row);
                selected_ = color;
                refreshSelection();
                emit colorClicked(color);
            });
        }
    }
    refreshGrid();
    refreshSelection();
}

void ColorPaletteGridWidget::setColorPaletteId(ColorPaletteId palette)
{
    palette_ = sanitizeColorPalette(palette);
    refreshGrid();
    refreshSelection();
}

void ColorPaletteGridWidget::setSelectedColor(const QColor &color)
{
    if (color.isValid()) {
        selected_ = color;
        refreshSelection();
    }
}

QToolButton *ColorPaletteGridWidget::swatchButton(int column, int row) const
{
    if (column < 0 || column >= kColorPaletteColumns || row < 0 || row >= kColorPaletteRows) {
        return nullptr;
    }
    return swatches_[static_cast<std::size_t>(column * kColorPaletteRows + row)];
}

void ColorPaletteGridWidget::refreshGrid()
{
    for (int column = 0; column < kColorPaletteColumns; ++column) {
        for (int row = 0; row < kColorPaletteRows; ++row) {
            auto *button =
                static_cast<ColorSwatchToolButton *>(swatches_[static_cast<std::size_t>(
                    column * kColorPaletteRows + row)]);
            if (button == nullptr) {
                continue;
            }
            const QColor color = colorPaletteSwatch(palette_, column, row);
            button->setSwatchColor(color);
            button->setToolTip(QStringLiteral("%1 (%2)").arg(colorPaletteSwatchName(palette_, column, row),
                                                            colorToHex(color)));
            button->setStyleSheet(
                QStringLiteral("QToolButton { background-color: %1; border: 1px solid #5e5c64; }")
                    .arg(colorToHex(color)));
        }
    }
}

void ColorPaletteGridWidget::refreshSelection()
{
    for (int column = 0; column < kColorPaletteColumns; ++column) {
        for (int row = 0; row < kColorPaletteRows; ++row) {
            auto *button =
                static_cast<ColorSwatchToolButton *>(swatches_[static_cast<std::size_t>(
                    column * kColorPaletteRows + row)]);
            if (button == nullptr) {
                continue;
            }
            const QColor color = colorPaletteSwatch(palette_, column, row);
            const bool selected = selected_.isValid() && color.rgb() == selected_.rgb();
            button->setSelectedSwatch(selected);
            if (selected) {
                button->setStyleSheet(
                    QStringLiteral("QToolButton { background-color: %1; border: 2px solid #121418; "
                                   "outline: 2px solid #f4f6f8; }")
                        .arg(colorToHex(color)));
            } else {
                button->setStyleSheet(
                    QStringLiteral("QToolButton { background-color: %1; border: 1px solid #5e5c64; }")
                        .arg(colorToHex(color)));
            }
        }
    }
}

}  // namespace nanovna
