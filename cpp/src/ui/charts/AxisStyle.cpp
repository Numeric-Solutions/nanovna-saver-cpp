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

#include "ui/charts/AxisStyle.hpp"

#include "ui/charts/ChartTypes.hpp"

#include <algorithm>
#include <cmath>

namespace nanovna {

AxisStyleSettings defaultAxisStyleSettings()
{
    return AxisStyleSettings{};
}

int clampMinorTicksPerMajor(int value)
{
    return std::clamp(value, kMinorTicksPerMajorMin, kMinorTicksPerMajorMax);
}

double clampAxisFontSizePt(double value)
{
    if (!std::isfinite(value)) {
        return kAxisFontSizePtDefault;
    }
    return std::clamp(value, kAxisFontSizePtMin, kAxisFontSizePtMax);
}

AxisStyleSettings sanitizeAxisStyleSettings(AxisStyleSettings settings)
{
    settings.minorTicksPerMajor = clampMinorTicksPerMajor(settings.minorTicksPerMajor);
    settings.axisFontSizePt = clampAxisFontSizePt(settings.axisFontSizePt);
    return settings;
}

ChartAxisRange sanitizeChartAxisRange(ChartAxisRange range)
{
    DataBounds bounds;
    bounds.x_min = range.xMin;
    bounds.x_max = range.xMax;
    bounds.y_min = range.yMin;
    bounds.y_max = range.yMax;
    bounds = sanitizedBounds(bounds);
    range.xMin = bounds.x_min;
    range.xMax = bounds.x_max;
    range.yMin = bounds.y_min;
    range.yMax = bounds.y_max;
    DataBounds right;
    right.x_min = 0.0;
    right.x_max = 1.0;
    right.y_min = range.rightYMin;
    right.y_max = range.rightYMax;
    right = sanitizedBounds(right);
    range.rightYMin = right.y_min;
    range.rightYMax = right.y_max;
    return range;
}

}  // namespace nanovna
