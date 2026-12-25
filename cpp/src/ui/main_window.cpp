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

#include "ui/main_window.hpp"

#include "core/version.hpp"
#include "ui/placeholder_canvas_widget.hpp"

#include <QLabel>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QWidget>

namespace nanovna {

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("NanoVNA-Saver C++ (Phase 0)"));
    resize(800, 600);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);

    auto *banner = new QLabel(
        QStringLiteral("Qt 6 / C++20 port skeleton — Python reference remains under src/NanoVNASaver/"),
        central);
    banner->setWordWrap(true);

    canvas_ = new PlaceholderCanvasWidget(central);
    layout->addWidget(banner);
    layout->addWidget(canvas_, 1);
    setCentralWidget(central);

    statusBar()->showMessage(
        QStringLiteral("%1  |  %2").arg(coreVersion(), coreLicense()));
}

}  // namespace nanovna
