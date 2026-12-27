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

#include "ui/charts/SWRChart.hpp"

#include "ui/charts/ChartData.hpp"

#include <QAction>
#include <QMenu>

#include <cmath>

namespace nanovna {

SWRChart::SWRChart(QWidget *parent)
    : FrequencyChart(parent)
{
    setYAxisTitle(QStringLiteral("VSWR"));
    setHorizontalReferences({1.5, 2.0, 3.0});
}

void SWRChart::setDisplayClamp(double clamp_max)
{
    clamp_max_ = clamp_max;
    rebuildSeries();
    requestRepaint();
}

void SWRChart::setReferenceSwr(std::vector<double> values)
{
    setHorizontalReferences(std::move(values));
}

QString SWRChart::chartTitle() const
{
    return QStringLiteral("SWR");
}

void SWRChart::rebuildSeries()
{
    live_series_ = swrSeries(live_, clamp_max_);
    reference_series_ = swrSeries(reference_, clamp_max_);
    autoRangeFromSeries();
    DataBounds bounds = viewport_.homeBounds();
    floorAutoSwrYMin(bounds.y_min);
    if (bounds.y_max < 3.0) {
        bounds.y_max = 3.0;
    }
    if (bounds.y_max > clamp_max_) {
        bounds.y_max = clamp_max_;
    }
    viewport_.setHomeBounds(bounds);
    finalizeFrequencySeries();
    emit viewportChanged();
}

SignalUnit SWRChart::primarySignalUnit() const
{
    return SignalUnit::Swr;
}

void SWRChart::adjustAutoLeftYBounds(double &y_min, double &y_max) const
{
    floorAutoSwrYMin(y_min);
    if (y_max < 3.0) {
        y_max = 3.0;
    }
    if (y_max > clamp_max_) {
        y_max = clamp_max_;
    }
}

bool SWRChart::leftOverlayHasValueBelow(double threshold) const
{
    if (resolvedOverlayAxis() != ResolvedOverlayAxis::LeftY) {
        return false;
    }
    const auto series_has_below = [threshold](const std::vector<ChartPoint> &series) {
        for (const ChartPoint &point : series) {
            if (std::isfinite(point.y) && point.y < threshold) {
                return true;
            }
        }
        return false;
    };
    return series_has_below(overlay_series_) || series_has_below(overlay_reference_series_);
}

void SWRChart::floorAutoSwrYMin(double &y_min) const
{
    if (!leftOverlayHasValueBelow(1.0)) {
        y_min = 1.0;
    }
}

void SWRChart::populateContextMenu(QMenu *menu)
{
    FrequencyChart::populateContextMenu(menu);
    QAction *refs = menu->addAction(QStringLiteral("SWR refs 1.5 / 2.0 / 3.0"));
    connect(refs, &QAction::triggered, this, [this]() { setReferenceSwr({1.5, 2.0, 3.0}); });
}

}  // namespace nanovna
