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

#include "ui/placeholder_canvas_widget.hpp"

#include <QCanvasPainter>
#include <QColor>
#include <QPointF>

namespace nanovna {

PlaceholderCanvasWidget::PlaceholderCanvasWidget(QWidget *parent)
    : QCanvasPainterWidget(parent)
{
    setFillColor(QColor(0x1e, 0x1e, 0x1e));
    setMinimumSize(320, 240);
}

void PlaceholderCanvasWidget::paint(QCanvasPainter *painter)
{
    const qreal w = width();
    const qreal h = height();
    const qreal cx = w / 2.0;
    const qreal cy = h / 2.0;
    const qreal radius = qMin(w, h) * 0.35;

    painter->setFillStyle(QColor(0x1e, 0x1e, 0x1e));
    painter->fillRect(0, 0, w, h);

    painter->beginPath();
    painter->circle(QPointF(cx, cy), radius);
    painter->setFillStyle(QColor(0x2e, 0x7d, 0x32));
    painter->fill();
    painter->setStrokeStyle(QColor(0xc8, 0xe6, 0xc9));
    painter->setLineWidth(2.0);
    painter->stroke();
}

}  // namespace nanovna
