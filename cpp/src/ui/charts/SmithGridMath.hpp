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

#include "core/RFTools.hpp"
#include "ui/charts/ChartTypes.hpp"

#include <vector>

namespace nanovna {

struct SmithCircle {
    double cx = 0.0;
    double cy = 0.0;
    double radius = 0.0;
    bool valid = false;
};

struct SmithArc {
    SmithCircle circle;
    double start_rad = 0.0;
    double end_rad = 0.0;
    Complex start_gamma{};
    Complex end_gamma{};
    bool valid = false;
};

struct SmithView {
    double center_x = 0.0;
    double center_y = 0.0;
    double radius_px = 1.0;
    double zoom = 1.0;
    double pan_re = 0.0;
    double pan_im = 0.0;
};

enum class SmithGridMode {
    Impedance,
    Admittance,
    Both,
};

[[nodiscard]] constexpr bool smithGridShowsImpedance(SmithGridMode mode) noexcept
{
    return mode == SmithGridMode::Impedance || mode == SmithGridMode::Both;
}

[[nodiscard]] constexpr bool smithGridShowsAdmittance(SmithGridMode mode) noexcept
{
    return mode == SmithGridMode::Admittance || mode == SmithGridMode::Both;
}

[[nodiscard]] SmithCircle resistanceCircle(double r);
[[nodiscard]] SmithCircle reactanceCircle(double x);
[[nodiscard]] SmithCircle conductanceCircle(double g);
[[nodiscard]] SmithCircle susceptanceCircle(double b);
[[nodiscard]] SmithArc clipReactanceArcToUnitCircle(double x);
[[nodiscard]] SmithArc clipSusceptanceArcToUnitCircle(double b);
[[nodiscard]] double shortestSignedAngle(double start_rad, double end_rad);
[[nodiscard]] std::vector<Complex> sampleSmithArc(const SmithArc &arc, int steps);
[[nodiscard]] std::vector<double> defaultResistanceGrid();
[[nodiscard]] std::vector<double> defaultReactanceGrid();

[[nodiscard]] PixelPoint gammaToPixel(Complex gamma, const SmithView &view);
[[nodiscard]] Complex pixelToGamma(double pixel_x, double pixel_y, const SmithView &view);
void smithZoomAroundCursor(SmithView *view, double pixel_x, double pixel_y, double factor);
void smithPanPixels(SmithView *view, double delta_x, double delta_y);
void smithReset(SmithView *view);

}  // namespace nanovna
