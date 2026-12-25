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

#include "ui/charts/ChartViewport.hpp"

#include <cmath>
#include <cstdio>

int main()
{
    nanovna::ChartViewport viewport;
    nanovna::PlotRect plot;
    plot.x = 0.0;
    plot.y = 0.0;
    plot.width = 100.0;
    plot.height = 100.0;
    viewport.setPlotRect(plot);

    nanovna::DataBounds home;
    home.x_min = 0.0;
    home.x_max = 10.0;
    home.y_min = 0.0;
    home.y_max = 10.0;
    viewport.setHomeBounds(home);
    viewport.reset();

    const nanovna::ChartPoint before = viewport.pixelToData(25.0, 40.0);
    viewport.zoomAroundCursor(25.0, 40.0, 0.5);
    const nanovna::ChartPoint after = viewport.pixelToData(25.0, 40.0);
    std::printf("sizeof=%zu inline=%g/%g library=%g/%g before=%g after=%g\n",
                sizeof(nanovna::ChartViewport), viewport.xMin(), viewport.xMax(),
                viewport.libraryXMin(), viewport.libraryXMax(), before.x, after.x);

    if (std::abs(after.x - before.x) > 1e-9 || viewport.libraryXMin() >= viewport.libraryXMax()) {
        return 1;
    }

    nanovna::ChartViewport pan;
    pan.setPlotRect(plot);
    home.x_max = 100.0;
    home.y_min = -10.0;
    home.y_max = 10.0;
    pan.setHomeBounds(home);
    pan.reset();
    pan.panPixels(10.0, 0.0);
    std::printf("pan inline=%g/%g library=%g/%g\n", pan.xMin(), pan.xMax(), pan.libraryXMin(),
                pan.libraryXMax());
    if (!(pan.libraryXMin() < 0.0)) {
        return 1;
    }

    nanovna::ChartViewport deg;
    deg.setPlotRect(plot);
    nanovna::DataBounds point;
    point.x_min = 5.0;
    point.x_max = 5.0;
    point.y_min = 2.0;
    point.y_max = 2.0;
    deg.setDataBounds(point);
    std::printf("deg inline=%g/%g library=%g/%g\n", deg.xMin(), deg.xMax(), deg.libraryXMin(),
                deg.libraryXMax());
    if (!(deg.libraryXMax() > deg.libraryXMin())) {
        return 1;
    }
    return 0;
}
