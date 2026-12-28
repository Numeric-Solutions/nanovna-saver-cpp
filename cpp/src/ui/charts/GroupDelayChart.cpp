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
#include <QActionGroup>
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
    if (unit_ == unit) {
        return;
    }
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
    finishUnitChange();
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

void GroupDelayChart::appendUnitMenus(QMenu *menu)
{
    if (menu == nullptr) {
        return;
    }
    QMenu *y_units = menu->addMenu(QStringLiteral("Y Units"));
    y_units->setObjectName(QStringLiteral("chartContextYUnits"));
    auto *group = new QActionGroup(y_units);
    group->setExclusive(true);

    const auto add_unit = [&](const QString &label, GroupDelayUnit unit) {
        QAction *action = y_units->addAction(label);
        action->setCheckable(true);
        action->setChecked(unit_ == unit);
        group->addAction(action);
        connect(action, &QAction::triggered, this, [this, unit]() { setUnit(unit); });
    };
    add_unit(QStringLiteral("Seconds (s)"), GroupDelayUnit::Seconds);
    add_unit(QStringLiteral("Nanoseconds (ns)"), GroupDelayUnit::Nanoseconds);
    add_unit(QStringLiteral("Picoseconds (ps)"), GroupDelayUnit::Picoseconds);
}

}  // namespace nanovna
