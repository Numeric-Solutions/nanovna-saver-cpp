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

#include <QColor>

namespace nanovna {

enum class ChartThemeMode {
    Dark,
    Light,
};

struct ChartTheme {
    ChartThemeMode mode = ChartThemeMode::Dark;
    QColor background;
    QColor plot_background;
    QColor foreground;
    QColor grid;
    QColor axis;
    QColor text;
    QColor live_trace;
    QColor live_trace_secondary;
    QColor reference_trace;
    QColor reference_trace_secondary;
    QColor marker;
    QColor marker_delta;
    QColor crosshair;
    QColor readout_background;
    QColor readout_text;
    QColor swr_reference;
    QColor admittance_grid;
    QColor zoom_box;

    [[nodiscard]] static ChartTheme dark();
    [[nodiscard]] static ChartTheme light();
    [[nodiscard]] static ChartTheme fromMode(ChartThemeMode mode);
};

}  // namespace nanovna
