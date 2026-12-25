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

#include "ui/charts/ChartTheme.hpp"

namespace nanovna {

ChartTheme ChartTheme::dark()
{
    ChartTheme theme;
    theme.mode = ChartThemeMode::Dark;
    theme.background = QColor(0x12, 0x14, 0x18);
    theme.plot_background = QColor(0x1a, 0x1d, 0x23);
    theme.foreground = QColor(0x4a, 0x52, 0x60);
    theme.grid = QColor(0x3a, 0x41, 0x4d);
    theme.axis = QColor(0x8a, 0x93, 0xa3);
    theme.text = QColor(0xe6, 0xea, 0xf0);
    theme.live_trace = QColor(0xff, 0xc1, 0x07);
    theme.live_trace_secondary = QColor(0xce, 0x93, 0xd8);
    theme.reference_trace = QColor(0x42, 0xa5, 0xf5, 0xb0);
    theme.reference_trace_secondary = QColor(0x64, 0xb5, 0xf6, 0x90);
    theme.marker = QColor(0xff, 0x70, 0x43);
    theme.marker_delta = QColor(0x26, 0xc6, 0xda);
    theme.crosshair = QColor(0xf5, 0xf7, 0xfa, 0xe6);
    theme.readout_background = QColor(0x0d, 0x11, 0x17, 0xdc);
    theme.readout_text = QColor(0xf5, 0xf7, 0xfa);
    theme.swr_reference = QColor(0xef, 0x53, 0x50, 0xc0);
    theme.admittance_grid = QColor(0x66, 0xbb, 0x6a, 0xa0);
    theme.zoom_box = QColor(0x90, 0xca, 0xf9, 0x80);
    return theme;
}

ChartTheme ChartTheme::light()
{
    ChartTheme theme;
    theme.mode = ChartThemeMode::Light;
    theme.background = QColor(0xf4, 0xf6, 0xf8);
    theme.plot_background = QColor(0xff, 0xff, 0xff);
    theme.foreground = QColor(0xc5, 0xcb, 0xd3);
    theme.grid = QColor(0xd5, 0xdb, 0xe3);
    theme.axis = QColor(0x54, 0x5c, 0x68);
    theme.text = QColor(0x1b, 0x1f, 0x24);
    theme.live_trace = QColor(0xb2, 0x86, 0x00);
    theme.live_trace_secondary = QColor(0x8e, 0x24, 0xaa);
    theme.reference_trace = QColor(0x15, 0x65, 0xc0, 0xb0);
    theme.reference_trace_secondary = QColor(0x19, 0x76, 0xd2, 0x90);
    theme.marker = QColor(0xd8, 0x43, 0x15);
    theme.marker_delta = QColor(0x00, 0x83, 0x8f);
    theme.crosshair = QColor(0x26, 0x32, 0x38, 0xc0);
    theme.readout_background = QColor(0xff, 0xff, 0xff, 0xe6);
    theme.readout_text = QColor(0x1b, 0x1f, 0x24);
    theme.swr_reference = QColor(0xc6, 0x28, 0x28, 0xc0);
    theme.admittance_grid = QColor(0x2e, 0x7d, 0x32, 0xa0);
    theme.zoom_box = QColor(0x15, 0x65, 0xc0, 0x70);
    return theme;
}

ChartTheme ChartTheme::fromMode(ChartThemeMode mode)
{
    return mode == ChartThemeMode::Light ? light() : dark();
}

}  // namespace nanovna
