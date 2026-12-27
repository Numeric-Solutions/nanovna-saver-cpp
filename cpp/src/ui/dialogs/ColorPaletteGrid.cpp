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
#include <QPalette>
#include <QToolButton>

namespace nanovna {
namespace {

bool windowIsDark(const QWidget *widget)
{
    if (widget == nullptr) {
        return true;
    }
    return widget->palette().color(QPalette::Window).lightness() < 128;
}

QColor selectionOuterRing(const QWidget *widget)
{
    return windowIsDark(widget) ? QColor(0xf4, 0xf6, 0xf8) : QColor(0x1b, 0x1f, 0x24);
}

QColor selectionInnerRing(const QWidget *widget)
{
    return windowIsDark(widget) ? QColor(0x1b, 0x1f, 0x24) : QColor(0xf4, 0xf6, 0xf8);
}

class ColorSwatchToolButton : public QToolButton
{
public:
    explicit ColorSwatchToolButton(QWidget *parent = nullptr)
        : QToolButton(parent)
    {
        setFixedSize(28, 28);
        setAutoRaise(false);
        setFocusPolicy(Qt::NoFocus);
        setStyleSheet(QString());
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
        const QColor fill = color_.isValid() ? color_ : QColor(0x99, 0xc1, 0xf1);
        if (selected_) {
            painter.fillRect(rect(), selectionOuterRing(this));
            painter.fillRect(rect().adjusted(2, 2, -2, -2), selectionInnerRing(this));
            painter.fillRect(rect().adjusted(4, 4, -4, -4), fill);
        } else {
            painter.fillRect(rect(), fill);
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

QColor ColorPaletteGridWidget::swatchColor(int column, int row) const
{
    return colorPaletteSwatch(palette_, column, row);
}

bool ColorPaletteGridWidget::swatchSelected(int column, int row) const
{
    QToolButton *button = swatchButton(column, row);
    return button != nullptr && button->property("selected").toBool();
}

QColor ColorPaletteGridWidget::selectionOuterRingColor() const
{
    return selectionOuterRing(this);
}

QColor ColorPaletteGridWidget::selectionInnerRingColor() const
{
    return selectionInnerRing(this);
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
            button->setSelectedSwatch(selected_.isValid() && color.rgb() == selected_.rgb());
        }
    }
}

}  // namespace nanovna
