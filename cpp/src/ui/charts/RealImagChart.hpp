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

#include "ui/charts/FrequencyChart.hpp"

namespace nanovna {

class RealImagChart : public FrequencyChart
{
    Q_OBJECT

public:
    explicit RealImagChart(QWidget *parent = nullptr);

    [[nodiscard]] QString chartTitle() const override;

protected:
    void rebuildSeries() override;
    [[nodiscard]] double minimumYSpan() const override;
    [[nodiscard]] SignalUnit primarySignalUnit() const override;
    [[nodiscard]] QString primaryLegendName() const override;
    [[nodiscard]] QString secondaryLegendName() const override;
    [[nodiscard]] bool usesSecondaryLeftTrace() const override;
};

}  // namespace nanovna
