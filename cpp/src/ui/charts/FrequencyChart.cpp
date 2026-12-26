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

#include "ui/charts/FrequencyChart.hpp"

#include "ui/charts/AxisTicks.hpp"
#include "ui/charts/ChartData.hpp"

#include <QAction>
#include <QCanvasPainter>
#include <QFont>
#include <QMenu>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace nanovna {

FrequencyChart::FrequencyChart(QWidget *parent)
    : ChartWidget(parent)
{
    viewport_.setFrequencyAxisLimits(true);
    left_margin_ = 82.0;
    top_margin_ = 42.0;
    bottom_margin_ = 42.0;
}

void FrequencyChart::setYAxisTitle(QString title)
{
    y_axis_title_ = std::move(title);
    requestRepaint();
}

void FrequencyChart::setXAxisTitle(QString title)
{
    x_axis_title_ = std::move(title);
    requestRepaint();
}

void FrequencyChart::setHorizontalReferences(std::vector<double> values)
{
    horizontal_refs_ = std::move(values);
    requestRepaint();
}

void FrequencyChart::setTickKindX(TickKind kind)
{
    x_tick_kind_ = kind;
    requestRepaint();
}

void FrequencyChart::rebuildSeries()
{
    ChartWidget::rebuildSeries();
    autoRangeFromSeries();
}

double FrequencyChart::minimumYSpan() const
{
    return 0.0;
}

bool FrequencyChart::drawsFrequencyMarkers() const
{
    return true;
}

void FrequencyChart::resetRangeForUnitChange()
{
    viewport_.resetForUnitChange();
    refreshHover();
}

void FrequencyChart::autoRangeFromSeries()
{
    std::vector<ChartPoint> combined = live_series_;
    combined.insert(combined.end(), reference_series_.begin(), reference_series_.end());
    if (combined.empty()) {
        return;
    }
    DataBounds bounds = seriesBounds(combined, 0.05, minimumYSpan());
    if (viewport_.autoRangeX() || viewport_.autoRangeY()) {
        DataBounds home = viewport_.homeBounds();
        if (viewport_.autoRangeX()) {
            home.x_min = bounds.x_min;
            home.x_max = bounds.x_max;
        }
        if (viewport_.autoRangeY()) {
            home.y_min = bounds.y_min;
            home.y_max = bounds.y_max;
        }
        viewport_.setHomeBounds(home);
    } else {
        viewport_.setHomeBounds(viewport_.homeBounds());
    }
    if (viewport_.autoRangeX() && viewport_.autoRangeY()) {
        viewport_.reset();
        viewport_.setHomeBounds(bounds);
    }
}

void FrequencyChart::updateLayout()
{
    ChartWidget::updateLayout();
}

void FrequencyChart::paintChart(QCanvasPainter *painter)
{
    drawBackground(painter);
    painter->setFillStyle(theme_.text);
    painter->setFont(QFont(QStringLiteral("Sans Serif"), 10));
    painter->setTextAlign(QCanvasPainter::TextAlign::Left);
    painter->setTextBaseline(QCanvasPainter::TextBaseline::Top);
    painter->fillText(chartTitle(), 8.0, 6.0);
    drawGrid(painter);
    drawAxisTitles(painter);
    drawReferenceLines(painter);

    const PlotRect plot = viewport_.plotRect();
    painter->save();
    painter->setClipRect(plot.x, plot.y, plot.width, plot.height);
    drawStyledTrace(painter, reference_series_, trace_styles_.reference);
    drawStyledTrace(painter, live_series_, trace_styles_.primary);
    painter->restore();
    painter->resetClipping();
    if (drawsFrequencyMarkers()) {
        drawMarkersCartesian(painter, live_series_);
    }
    if (boxing_) {
        painter->setStrokeStyle(theme_.zoom_box);
        painter->setLineWidth(1.0);
        painter->strokeRect(std::min(box_start_.x(), box_end_.x()),
                            std::min(box_start_.y(), box_end_.y()),
                            std::abs(box_end_.x() - box_start_.x()),
                            std::abs(box_end_.y() - box_start_.y()));
    }
    drawCrosshair(painter);
    drawSnapHighlight(painter);
    drawReadoutPill(painter);
}

HoverHit FrequencyChart::hitTest(double pixel_x, double pixel_y) const
{
    HoverHit hit = snapCartesianTrace(live_series_, live_, viewport_, pixel_x, pixel_y);
    if (hit.valid) {
        hit.text = formatHoverReadout(hit, y_axis_title_);
    }
    return hit;
}

void FrequencyChart::populateContextMenu(QMenu *menu)
{
    ChartWidget::populateContextMenu(menu);
}

void FrequencyChart::drawGrid(QCanvasPainter *painter) const
{
    const PlotRect plot = viewport_.plotRect();
    const DataBounds bounds = viewport_.dataBounds();
    const int x_ticks = std::max(2, static_cast<int>(plot.width / 90.0));
    const int y_ticks = std::max(2, static_cast<int>(plot.height / 50.0));
    const auto xticks = generateNiceTicks(bounds.x_min, bounds.x_max, x_ticks, x_tick_kind_);
    const auto yticks = generateNiceTicks(bounds.y_min, bounds.y_max, y_ticks, TickKind::Linear);

    painter->setFont(QFont(QStringLiteral("Sans Serif"), 8));
    painter->setStrokeStyle(theme_.grid);
    painter->setLineWidth(1.0);
    for (const AxisTick &tick : xticks) {
        const PixelPoint pixel = viewport_.dataToPixel(tick.value, bounds.y_min);
        painter->beginPath();
        painter->moveTo(pixel.x, plot.y);
        painter->lineTo(pixel.x, plot.y + plot.height);
        painter->stroke();
        painter->setFillStyle(theme_.text);
        painter->setTextAlign(QCanvasPainter::TextAlign::Center);
        painter->setTextBaseline(QCanvasPainter::TextBaseline::Top);
        painter->fillText(tick.label, pixel.x, plot.y + plot.height + 4.0);
    }
    for (const AxisTick &tick : yticks) {
        const PixelPoint pixel = viewport_.dataToPixel(bounds.x_min, tick.value);
        painter->setStrokeStyle(theme_.grid);
        painter->beginPath();
        painter->moveTo(plot.x, pixel.y);
        painter->lineTo(plot.x + plot.width, pixel.y);
        painter->stroke();
        painter->setFillStyle(theme_.text);
        painter->setTextAlign(QCanvasPainter::TextAlign::Right);
        painter->setTextBaseline(QCanvasPainter::TextBaseline::Middle);
        painter->fillText(tick.label, plot.x - 6.0, pixel.y);
    }

    painter->setStrokeStyle(theme_.axis);
    painter->setLineWidth(1.2);
    painter->strokeRect(plot.x, plot.y, plot.width, plot.height);
}

void FrequencyChart::drawAxisTitles(QCanvasPainter *painter) const
{
    const PlotRect plot = viewport_.plotRect();
    painter->setFillStyle(theme_.axis);
    painter->setFont(QFont(QStringLiteral("Sans Serif"), 8));
    painter->setTextAlign(QCanvasPainter::TextAlign::Center);
    painter->setTextBaseline(QCanvasPainter::TextBaseline::Bottom);
    painter->fillText(x_axis_title_, plot.x + plot.width * 0.5, static_cast<double>(height()) - 4.0);
    if (y_axis_title_.isEmpty()) {
        return;
    }

    // Rotate 90° counter-clockwise and center the unit label in the left margin,
    // clear of both the Y tick numbers and the plot title at the top.
    const double label_x = 14.0;
    const double label_y = plot.y + plot.height * 0.5;
    painter->save();
    painter->translate(label_x, label_y);
    painter->rotate(-std::numbers::pi / 2.0);
    painter->setTextAlign(QCanvasPainter::TextAlign::Center);
    painter->setTextBaseline(QCanvasPainter::TextBaseline::Middle);
    painter->fillText(y_axis_title_, 0.0, 0.0);
    painter->restore();
}

void FrequencyChart::drawReferenceLines(QCanvasPainter *painter) const
{
    const PlotRect plot = viewport_.plotRect();
    const DataBounds bounds = viewport_.dataBounds();
    painter->setStrokeStyle(theme_.swr_reference);
    painter->setLineWidth(1.0);
    painter->setFillStyle(theme_.swr_reference);
    painter->setFont(QFont(QStringLiteral("Sans Serif"), 8));
    painter->setTextAlign(QCanvasPainter::TextAlign::Left);
    painter->setTextBaseline(QCanvasPainter::TextBaseline::Bottom);
    for (const double value : horizontal_refs_) {
        if (value < bounds.y_min || value > bounds.y_max) {
            continue;
        }
        const PixelPoint pixel = viewport_.dataToPixel(bounds.x_min, value);
        painter->beginPath();
        painter->moveTo(plot.x, pixel.y);
        painter->lineTo(plot.x + plot.width, pixel.y);
        painter->stroke();
        painter->fillText(QString::number(value, 'f', 1), plot.x + 4.0, pixel.y - 1.0);
    }
}

}  // namespace nanovna
