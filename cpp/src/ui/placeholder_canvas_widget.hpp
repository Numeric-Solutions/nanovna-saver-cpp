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

#include <QCanvasPainterWidget>

namespace nanovna {

// Phase 0 smoke-test subclass: proves Qt6::CanvasPainter links and that a
// QCanvasPainterWidget can be constructed inside MainWindow.
class PlaceholderCanvasWidget : public QCanvasPainterWidget
{
public:
    explicit PlaceholderCanvasWidget(QWidget *parent = nullptr);

protected:
    void paint(QCanvasPainter *painter) override;
};

}  // namespace nanovna
