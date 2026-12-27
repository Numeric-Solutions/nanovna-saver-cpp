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
    requestRepaint();
}

void TDRChart::setYUnit(TdrYUnit unit)
{
    y_unit_ = unit;
    setYAxisTitle(y_unit_ == TdrYUnit::ImpedanceOhm ? QStringLiteral("Ω") : QStringLiteral("Γ"));
    resetRangeForUnitChange();
    refreshSeriesFromCache();
    requestRepaint();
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

void TDRChart::toggleUnits()
{
    if (x_unit_ == TdrXUnit::Meters) {
        setXUnit(TdrXUnit::Feet);
    } else if (x_unit_ == TdrXUnit::Feet) {
        setXUnit(TdrXUnit::Nanoseconds);
    } else {
        setXUnit(TdrXUnit::Meters);
        setYUnit(y_unit_ == TdrYUnit::ImpedanceOhm ? TdrYUnit::ReflectionGamma
                                                   : TdrYUnit::ImpedanceOhm);
    }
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

void TDRChart::populateContextMenu(QMenu *menu)
{
    FrequencyChart::populateContextMenu(menu);
    QAction *meters = menu->addAction(QStringLiteral("X: meters"));
    connect(meters, &QAction::triggered, this, [this]() { setXUnit(TdrXUnit::Meters); });
    QAction *feet = menu->addAction(QStringLiteral("X: feet"));
    connect(feet, &QAction::triggered, this, [this]() { setXUnit(TdrXUnit::Feet); });
    QAction *nanos = menu->addAction(QStringLiteral("X: nanoseconds"));
    connect(nanos, &QAction::triggered, this, [this]() { setXUnit(TdrXUnit::Nanoseconds); });
    QAction *ohm = menu->addAction(QStringLiteral("Y: impedance Ω"));
    connect(ohm, &QAction::triggered, this, [this]() { setYUnit(TdrYUnit::ImpedanceOhm); });
    QAction *gamma = menu->addAction(QStringLiteral("Y: reflection Γ"));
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
