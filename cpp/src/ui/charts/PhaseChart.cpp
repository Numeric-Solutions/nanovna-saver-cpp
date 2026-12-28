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

#include "ui/charts/PhaseChart.hpp"

#include "ui/charts/ChartData.hpp"

#include <QAction>
#include <QActionGroup>
#include <QMenu>

namespace nanovna {

PhaseChart::PhaseChart(QWidget *parent)
    : FrequencyChart(parent)
{
    setYAxisTitle(QStringLiteral("deg"));
}

void PhaseChart::setUnwrap(bool unwrap)
{
    if (unwrap_ == unwrap) {
        return;
    }
    unwrap_ = unwrap;
    resetRangeForUnitChange();
    rebuildSeries();
    finishUnitChange();
}

void PhaseChart::setUnit(PhaseUnit unit)
{
    if (unit_ == unit) {
        return;
    }
    unit_ = unit;
    setYAxisTitle(unit_ == PhaseUnit::Degrees ? QStringLiteral("deg") : QStringLiteral("rad"));
    resetRangeForUnitChange();
    rebuildSeries();
    finishUnitChange();
}

QString PhaseChart::chartTitle() const
{
    const QString port =
        chartKind() == ChartKind::PhaseS21 ? QStringLiteral("S21") : QStringLiteral("S11");
    if (unwrap_) {
        return port + QStringLiteral(" Phase (unwrapped)");
    }
    return port + QStringLiteral(" Phase");
}

void PhaseChart::rebuildSeries()
{
    live_series_ = phaseSeries(live_, unwrap_, unit_);
    reference_series_ = phaseSeries(reference_, unwrap_, unit_);
    autoRangeFromSeries();
    if (!unwrap_ && viewport_.autoRangeY()) {
        DataBounds bounds = viewport_.homeBounds();
        if (unit_ == PhaseUnit::Degrees) {
            bounds.y_min = -180.0;
            bounds.y_max = 180.0;
        } else {
            bounds.y_min = -3.14159265358979323846;
            bounds.y_max = 3.14159265358979323846;
        }
        viewport_.setHomeBounds(bounds);
    }
    finalizeFrequencySeries();
    emit viewportChanged();
}

SignalUnit PhaseChart::primarySignalUnit() const
{
    return unit_ == PhaseUnit::Radians ? SignalUnit::Radians : SignalUnit::Degrees;
}

OverlayUnitContext PhaseChart::overlayUnitContext() const
{
    OverlayUnitContext context;
    context.phase = unit_;
    context.unwrap_phase = unwrap_;
    return context;
}

void PhaseChart::adjustAutoLeftYBounds(double &y_min, double &y_max) const
{
    if (unwrap_) {
        return;
    }
    if (unit_ == PhaseUnit::Degrees) {
        y_min = -180.0;
        y_max = 180.0;
    } else {
        y_min = -3.14159265358979323846;
        y_max = 3.14159265358979323846;
    }
}

void PhaseChart::populateContextMenu(QMenu *menu)
{
    FrequencyChart::populateContextMenu(menu);
    QAction *unwrap = menu->addAction(QStringLiteral("Unwrap phase"));
    unwrap->setCheckable(true);
    unwrap->setChecked(unwrap_);
    connect(unwrap, &QAction::triggered, this, [this](bool checked) { setUnwrap(checked); });
}

void PhaseChart::appendUnitMenus(QMenu *menu)
{
    if (menu == nullptr) {
        return;
    }
    QMenu *y_units = menu->addMenu(QStringLiteral("Y Units"));
    y_units->setObjectName(QStringLiteral("chartContextYUnits"));
    auto *group = new QActionGroup(y_units);
    group->setExclusive(true);

    QAction *deg = y_units->addAction(QStringLiteral("Degrees (°)"));
    deg->setCheckable(true);
    deg->setChecked(unit_ == PhaseUnit::Degrees);
    group->addAction(deg);
    connect(deg, &QAction::triggered, this, [this]() { setUnit(PhaseUnit::Degrees); });

    QAction *rad = y_units->addAction(QStringLiteral("Radians (rad)"));
    rad->setCheckable(true);
    rad->setChecked(unit_ == PhaseUnit::Radians);
    group->addAction(rad);
    connect(rad, &QAction::triggered, this, [this]() { setUnit(PhaseUnit::Radians); });
}

}  // namespace nanovna
