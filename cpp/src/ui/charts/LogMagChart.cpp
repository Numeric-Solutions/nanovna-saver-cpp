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

#include "ui/charts/LogMagChart.hpp"

#include "ui/charts/ChartData.hpp"
#include "ui/charts/OverlaySignal.hpp"

#include <QAction>
#include <QActionGroup>
#include <QMenu>

namespace nanovna {

LogMagChart::LogMagChart(QWidget *parent)
    : FrequencyChart(parent)
{
    setYAxisTitle(QStringLiteral("dB"));
}

void LogMagChart::setUnit(LogMagUnit unit)
{
    if (unit_ == unit) {
        return;
    }
    unit_ = unit;
    setYAxisTitle(unit_ == LogMagUnit::Decibel ? QStringLiteral("dB") : QStringLiteral("|S|"));
    resetRangeForUnitChange();
    rebuildSeries();
    finishUnitChange();
}

void LogMagChart::setInverted(bool inverted)
{
    inverted_ = inverted;
    rebuildSeries();
    requestRepaint();
}

QString LogMagChart::chartTitle() const
{
    const QString port =
        chartKind() == ChartKind::LogMagS21 ? QStringLiteral("S21") : QStringLiteral("S11");
    if (unit_ == LogMagUnit::Decibel) {
        return port + QStringLiteral(" LogMag");
    }
    return port + QStringLiteral(" Magnitude");
}

double LogMagChart::minimumYSpan() const
{
    return unit_ == LogMagUnit::Decibel ? 1.0 : 0.05;
}

SignalUnit LogMagChart::primarySignalUnit() const
{
    return unit_ == LogMagUnit::Linear ? SignalUnit::LinearMagnitude : SignalUnit::Decibel;
}

OverlayUnitContext LogMagChart::overlayUnitContext() const
{
    OverlayUnitContext context;
    context.logmag = unit_;
    return context;
}

void LogMagChart::rebuildSeries()
{
    live_series_ = logMagSeries(live_, unit_, inverted_);
    reference_series_ = logMagSeries(reference_, unit_, inverted_);
    autoRangeFromSeries();
    finalizeFrequencySeries();
}

void LogMagChart::appendUnitMenus(QMenu *menu)
{
    if (menu == nullptr) {
        return;
    }
    QMenu *y_units = menu->addMenu(QStringLiteral("Y Units"));
    y_units->setObjectName(QStringLiteral("chartContextYUnits"));
    auto *group = new QActionGroup(y_units);
    group->setExclusive(true);

    QAction *db = y_units->addAction(QStringLiteral("dB"));
    db->setCheckable(true);
    db->setChecked(unit_ == LogMagUnit::Decibel);
    group->addAction(db);
    connect(db, &QAction::triggered, this, [this]() { setUnit(LogMagUnit::Decibel); });

    QAction *linear = y_units->addAction(QStringLiteral("Linear (|S|)"));
    linear->setCheckable(true);
    linear->setChecked(unit_ == LogMagUnit::Linear);
    group->addAction(linear);
    connect(linear, &QAction::triggered, this, [this]() { setUnit(LogMagUnit::Linear); });
}

}  // namespace nanovna
