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

#include "ui/charts/TDRChart.hpp"

#include "ui/charts/ChartData.hpp"
#include "ui/charts/HoverReadout.hpp"

#include <QAction>
#include <QActionGroup>
#include <QMenu>

#include <algorithm>
#include <exception>

namespace nanovna {

TDRChart::TDRChart(QWidget *parent)
    : FrequencyChart(parent)
{
    viewport_.setFrequencyAxisLimits(false);
    setXAxisTitle(QStringLiteral("Length (m)"));
    setYAxisTitle(QStringLiteral("Ω"));
    setTickKindX(TickKind::Linear);
}

void TDRChart::setXUnit(TdrXUnit unit)
{
    if (x_unit_ == unit) {
        return;
    }
    x_unit_ = unit;
    switch (x_unit_) {
    case TdrXUnit::Meters:
        setXAxisTitle(QStringLiteral("Length (m)"));
        break;
    case TdrXUnit::Feet:
        setXAxisTitle(QStringLiteral("Length (ft)"));
        break;
    case TdrXUnit::Nanoseconds:
        setXAxisTitle(QStringLiteral("Time (ns)"));
        break;
    }
    resetRangeForUnitChange();
    refreshSeriesFromCache();
    finishUnitChange();
}

void TDRChart::setYUnit(TdrYUnit unit)
{
    if (y_unit_ == unit) {
        return;
    }
    y_unit_ = unit;
    setYAxisTitle(y_unit_ == TdrYUnit::ImpedanceOhm ? QStringLiteral("Ω") : QStringLiteral("Γ"));
    resetRangeForUnitChange();
    refreshSeriesFromCache();
    finishUnitChange();
}

void TDRChart::setVelocityFactor(double velocity_factor)
{
    velocity_factor_ = velocity_factor;
    rebuildSeries();
    requestRepaint();
}

void TDRChart::setFftPoints(int fft_points)
{
    fft_points_ = fft_points >= 16384 ? 16384 : 4096;
    rebuildSeries();
    requestRepaint();
}

QString TDRChart::chartTitle() const
{
    return QStringLiteral("TDR");
}

double TDRChart::minimumYSpan() const
{
    return y_unit_ == TdrYUnit::ImpedanceOhm ? 1.0 : 0.05;
}

bool TDRChart::drawsFrequencyMarkers() const
{
    return false;
}

bool TDRChart::markerSlotVisible(MarkerTraceSlot slot) const
{
    static_cast<void>(slot);
    return false;
}

bool TDRChart::supportsFrequencyOverlay() const
{
    return false;
}

void TDRChart::recomputeTdr()
{
    tdr_ = {};
    tdr_reference_ = {};
    try {
        if (live_.size() >= 2) {
            const int fft_points = tdrFftPoints(live_.size(), fft_points_);
            tdr_ = computeTdrLowpass(live_, velocity_factor_, TdrWindow::Kaiser6, fft_points,
                                     TdrFormat::MagZLowpass);
        }
        if (reference_.size() >= 2) {
            const int fft_points = tdrFftPoints(reference_.size(), fft_points_);
            tdr_reference_ = computeTdrLowpass(reference_, velocity_factor_, TdrWindow::Kaiser6,
                                               fft_points, TdrFormat::MagZLowpass);
        }
    } catch (const std::exception &) {
        tdr_ = {};
        tdr_reference_ = {};
    }
}

void TDRChart::refreshSeriesFromCache()
{
    live_series_ = tdrSeries(tdr_, x_unit_, y_unit_);
    reference_series_ = tdrSeries(tdr_reference_, x_unit_, y_unit_);
    autoRangeFromSeries();
    finalizeFrequencySeries();
}

void TDRChart::rebuildSeries()
{
    recomputeTdr();
    refreshSeriesFromCache();
    emit viewportChanged();
}

void TDRChart::appendUnitMenus(QMenu *menu)
{
    if (menu == nullptr) {
        return;
    }
    QMenu *x_units = menu->addMenu(QStringLiteral("X Units"));
    x_units->setObjectName(QStringLiteral("chartContextXUnits"));
    auto *x_group = new QActionGroup(x_units);
    x_group->setExclusive(true);
    const auto add_x = [&](const QString &label, TdrXUnit unit) {
        QAction *action = x_units->addAction(label);
        action->setCheckable(true);
        action->setChecked(x_unit_ == unit);
        x_group->addAction(action);
        connect(action, &QAction::triggered, this, [this, unit]() { setXUnit(unit); });
    };
    add_x(QStringLiteral("Meters (m)"), TdrXUnit::Meters);
    add_x(QStringLiteral("Feet (ft)"), TdrXUnit::Feet);
    add_x(QStringLiteral("Nanoseconds (ns)"), TdrXUnit::Nanoseconds);

    QMenu *y_units = menu->addMenu(QStringLiteral("Y Units"));
    y_units->setObjectName(QStringLiteral("chartContextYUnits"));
    auto *y_group = new QActionGroup(y_units);
    y_group->setExclusive(true);
    QAction *ohm = y_units->addAction(QStringLiteral("Impedance (Ω)"));
    ohm->setCheckable(true);
    ohm->setChecked(y_unit_ == TdrYUnit::ImpedanceOhm);
    y_group->addAction(ohm);
    connect(ohm, &QAction::triggered, this, [this]() { setYUnit(TdrYUnit::ImpedanceOhm); });
    QAction *gamma = y_units->addAction(QStringLiteral("Reflection (Γ)"));
    gamma->setCheckable(true);
    gamma->setChecked(y_unit_ == TdrYUnit::ReflectionGamma);
    y_group->addAction(gamma);
    connect(gamma, &QAction::triggered, this, [this]() { setYUnit(TdrYUnit::ReflectionGamma); });
}

HoverHit TDRChart::hitTest(double pixel_x, double pixel_y) const
{
    if (trace_styles_.primary.hidden) {
        return {};
    }
    HoverHit hit = snapCartesianTrace(live_series_, {}, viewport_, pixel_x, pixel_y);
    if (hit.valid) {
        hit.freq_hz = 0;
        hit.text = formatTdrReadout(hit, x_unit_, y_axis_title_);
    }
    return hit;
}

}  // namespace nanovna
