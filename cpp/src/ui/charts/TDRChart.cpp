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

#include <QAction>
#include <QMenu>

#include <algorithm>

namespace nanovna {
namespace {

TdrFormat formatForY(TdrYUnit unit)
{
    return unit == TdrYUnit::ReflectionGamma ? TdrFormat::ReflLowpass : TdrFormat::MagZLowpass;
}

}  // namespace

TDRChart::TDRChart(QWidget *parent)
    : FrequencyChart(parent)
{
    setXAxisTitle(QStringLiteral("Length"));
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
    rebuildSeries();
    requestRepaint();
}

void TDRChart::setYUnit(TdrYUnit unit)
{
    y_unit_ = unit;
    setYAxisTitle(y_unit_ == TdrYUnit::ImpedanceOhm ? QStringLiteral("Ω") : QStringLiteral("Γ"));
    rebuildSeries();
    requestRepaint();
}

void TDRChart::setVelocityFactor(double velocity_factor)
{
    velocity_factor_ = velocity_factor;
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

void TDRChart::rebuildSeries()
{
    live_series_.clear();
    reference_series_.clear();
    tdr_ = {};
    tdr_reference_ = {};
    const TdrFormat format = formatForY(y_unit_);
    try {
        if (live_.size() >= 2) {
            int fft_points = 256;
            const int needed = static_cast<int>(2 * live_.size() - 1);
            while (fft_points < needed) {
                fft_points *= 2;
            }
            tdr_ = computeTdrLowpass(live_, velocity_factor_, TdrWindow::Kaiser6, fft_points, format);
            live_series_ = tdrSeries(tdr_, x_unit_, y_unit_);
        }
        if (reference_.size() >= 2) {
            int fft_points = 256;
            const int needed = static_cast<int>(2 * reference_.size() - 1);
            while (fft_points < needed) {
                fft_points *= 2;
            }
            tdr_reference_ = computeTdrLowpass(reference_, velocity_factor_, TdrWindow::Kaiser6,
                                               fft_points, format);
            reference_series_ = tdrSeries(tdr_reference_, x_unit_, y_unit_);
        }
    } catch (const std::exception &) {
        live_series_.clear();
        reference_series_.clear();
    }
    autoRangeFromSeries();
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
    HoverHit hit = FrequencyChart::hitTest(pixel_x, pixel_y);
    if (hit.valid && hit.index >= 0 && static_cast<std::size_t>(hit.index) < live_.size()) {
        hit.freq_hz = live_.front().freq_hz;
    }
    if (hit.valid) {
        hit.text = formatHoverReadout(hit, y_axis_title_);
    }
    return hit;
}

}  // namespace nanovna
