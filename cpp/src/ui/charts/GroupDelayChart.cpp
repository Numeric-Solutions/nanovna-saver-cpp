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

#include "ui/charts/GroupDelayChart.hpp"

#include "ui/charts/ChartData.hpp"

#include <QAction>
#include <QMenu>

namespace nanovna {

GroupDelayChart::GroupDelayChart(QWidget *parent)
    : FrequencyChart(parent)
{
    setYAxisTitle(QStringLiteral("ns"));
}

void GroupDelayChart::setReflective(bool reflective)
{
    reflective_ = reflective;
    rebuildSeries();
    requestRepaint();
}

void GroupDelayChart::setUnit(GroupDelayUnit unit)
{
    unit_ = unit;
    switch (unit_) {
    case GroupDelayUnit::Seconds:
        setYAxisTitle(QStringLiteral("s"));
        break;
    case GroupDelayUnit::Nanoseconds:
        setYAxisTitle(QStringLiteral("ns"));
        break;
    case GroupDelayUnit::Picoseconds:
        setYAxisTitle(QStringLiteral("ps"));
        break;
    }
    resetRangeForUnitChange();
    rebuildSeries();
    requestRepaint();
}

void GroupDelayChart::toggleUnits()
{
    if (unit_ == GroupDelayUnit::Seconds) {
        setUnit(GroupDelayUnit::Nanoseconds);
    } else if (unit_ == GroupDelayUnit::Nanoseconds) {
        setUnit(GroupDelayUnit::Picoseconds);
    } else {
        setUnit(GroupDelayUnit::Seconds);
    }
}

QString GroupDelayChart::chartTitle() const
{
    return reflective_ ? QStringLiteral("S11 Group Delay") : QStringLiteral("S21 Group Delay");
}

void GroupDelayChart::rebuildSeries()
{
    live_series_ = groupDelaySeries(live_, reflective_, unit_);
    reference_series_ = groupDelaySeries(reference_, reflective_, unit_);
    autoRangeFromSeries();
    finalizeFrequencySeries();
}

SignalUnit GroupDelayChart::primarySignalUnit() const
{
    switch (unit_) {
    case GroupDelayUnit::Seconds:
        return SignalUnit::GroupDelaySeconds;
    case GroupDelayUnit::Picoseconds:
        return SignalUnit::GroupDelayPicoseconds;
    case GroupDelayUnit::Nanoseconds:
        return SignalUnit::GroupDelayNanoseconds;
    }
    return SignalUnit::GroupDelayNanoseconds;
}

OverlayUnitContext GroupDelayChart::overlayUnitContext() const
{
    OverlayUnitContext context;
    context.group_delay = unit_;
    return context;
}

void GroupDelayChart::populateContextMenu(QMenu *menu)
{
    FrequencyChart::populateContextMenu(menu);
    QAction *seconds = menu->addAction(QStringLiteral("Units: s"));
    connect(seconds, &QAction::triggered, this, [this]() { setUnit(GroupDelayUnit::Seconds); });
    QAction *nanos = menu->addAction(QStringLiteral("Units: ns"));
    connect(nanos, &QAction::triggered, this, [this]() { setUnit(GroupDelayUnit::Nanoseconds); });
    QAction *picos = menu->addAction(QStringLiteral("Units: ps"));
    connect(picos, &QAction::triggered, this, [this]() { setUnit(GroupDelayUnit::Picoseconds); });
}

}  // namespace nanovna
