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

#include "core/TDR.hpp"
#include "ui/charts/FrequencyChart.hpp"

namespace nanovna {

class TDRChart : public FrequencyChart
{
    Q_OBJECT

public:
    explicit TDRChart(QWidget *parent = nullptr);

    void setXUnit(TdrXUnit unit);
    void setYUnit(TdrYUnit unit);
    [[nodiscard]] TdrXUnit xUnit() const noexcept { return x_unit_; }
    [[nodiscard]] TdrYUnit yUnit() const noexcept { return y_unit_; }
    void setVelocityFactor(double velocity_factor);
    void setFftPoints(int fft_points);
    [[nodiscard]] QString chartTitle() const override;

protected:
    void rebuildSeries() override;
    void appendUnitMenus(QMenu *menu) override;
    HoverHit hitTest(double pixel_x, double pixel_y) const override;
    [[nodiscard]] double minimumYSpan() const override;
    [[nodiscard]] bool drawsFrequencyMarkers() const override;
    [[nodiscard]] bool markerSlotVisible(MarkerTraceSlot slot) const override;
    [[nodiscard]] bool supportsFrequencyOverlay() const override;

private:
    void recomputeTdr();
    void refreshSeriesFromCache();

    TdrXUnit x_unit_ = TdrXUnit::Meters;
    TdrYUnit y_unit_ = TdrYUnit::ImpedanceOhm;
    double velocity_factor_ = 0.66;
    int fft_points_ = 4096;
    TdrResult tdr_{};
    TdrResult tdr_reference_{};
};

}  // namespace nanovna
