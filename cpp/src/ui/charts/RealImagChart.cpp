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

#include "ui/charts/RealImagChart.hpp"

#include "ui/charts/ChartData.hpp"

namespace nanovna {

RealImagChart::RealImagChart(QWidget *parent)
    : FrequencyChart(parent)
{
    setYAxisTitle(QStringLiteral("Γ"));
}

QString RealImagChart::chartTitle() const
{
    return chartKind() == ChartKind::RealImagS21 ? QStringLiteral("S21 Real / Imag")
                                                 : QStringLiteral("S11 Real / Imag");
}

double RealImagChart::minimumYSpan() const
{
    return 0.05;
}

SignalUnit RealImagChart::primarySignalUnit() const
{
    return SignalUnit::Gamma;
}

QString RealImagChart::primaryLegendName() const
{
    return QStringLiteral("Re");
}

QString RealImagChart::secondaryLegendName() const
{
    return QStringLiteral("Im");
}

bool RealImagChart::usesSecondaryLeftTrace() const
{
    return true;
}

void RealImagChart::rebuildSeries()
{
    live_series_ = realSeries(live_);
    reference_series_ = realSeries(reference_);
    secondary_series_ = imagSeries(live_);
    secondary_reference_series_ = imagSeries(reference_);
    autoRangeFromSeries();
    finalizeFrequencySeries();
}

}  // namespace nanovna
