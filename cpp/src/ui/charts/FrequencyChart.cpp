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
#include <QApplication>
#include <QCanvasPainter>
#include <QEnterEvent>
#include <QEvent>
#include <QFont>
#include <QMenu>
#include <QMouseEvent>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace nanovna {
namespace {

QFont axisLabelFont(double point_size)
{
    QFont font(QStringLiteral("Sans Serif"));
    font.setPointSizeF(point_size);
    return font;
}

}  // namespace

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
    emit viewportChanged();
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
    emit viewportChanged();
    emit axisContextChanged();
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
    const double font = axis_style_.axisFontSizePt;
    left_margin_ = std::max(82.0, 22.0 + font * 6.0);
    right_margin_ = 16.0;
    top_margin_ = std::max(42.0, 22.0 + font * 2.0);
    bottom_margin_ = std::max(42.0, 18.0 + font * 2.8);
    ChartWidget::updateLayout();
}

void FrequencyChart::paintChart(QCanvasPainter *painter)
{
    drawBackground(painter);
    painter->setFillStyle(theme_.text);
    painter->setFont(axisLabelFont(10.0));
    painter->setTextAlign(QCanvasPainter::TextAlign::Left);
    painter->setTextBaseline(QCanvasPainter::TextBaseline::Top);
    painter->fillText(chartTitle(), 8.0, 6.0);
    drawGrid(painter);
    drawAxisHoverHighlight(painter);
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
    QAction *axis = menu->addAction(QStringLiteral("Axis Settings…"));
    axis->setToolTip(QStringLiteral("Edit axis ranges, gridlines, minor ticks, and axis font size"));
    connect(axis, &QAction::triggered, this, [this]() { emit axisSettingsRequested(-1); });
}

AxisRegion FrequencyChart::axisRegionAt(double pixel_x, double pixel_y) const
{
    const PlotRect plot = viewport_.plotRect();
    return hitTestAxisRegion(pixel_x, pixel_y, plot.x, plot.y, plot.width, plot.height,
                             static_cast<double>(width()), static_cast<double>(height()));
}

void FrequencyChart::updateAxisCursor(AxisRegion region, bool dragging)
{
    switch (region) {
    case AxisRegion::XAxisMiddle:
    case AxisRegion::YAxisMiddle:
        setCursor(dragging ? Qt::ClosedHandCursor : Qt::OpenHandCursor);
        break;
    case AxisRegion::XAxisLower:
    case AxisRegion::XAxisUpper:
        setCursor(Qt::SizeHorCursor);
        break;
    case AxisRegion::YAxisLower:
    case AxisRegion::YAxisUpper:
        setCursor(Qt::SizeVerCursor);
        break;
    case AxisRegion::None:
        unsetCursor();
        break;
    }
}

void FrequencyChart::applyAxisDrag(double pixel_x, double pixel_y)
{
    if (!axis_dragging_ || drag_axis_region_ == AxisRegion::None) {
        return;
    }
    const PlotRect plot = viewport_.plotRect();
    const AxisDragZone zone = axisRegionZone(drag_axis_region_);
    if (axisRegionIsX(drag_axis_region_)) {
        const double delta = pixel_x - axis_drag_start_.x();
        const AxisLimits next =
            applyAxisZoneDrag(axis_drag_start_range_.xMin, axis_drag_start_range_.xMax, zone, delta,
                              plot.width);
        double xmin = next.min;
        double xmax = next.max;
        if (zone == AxisDragZone::Lower && xmin < 0.0) {
            xmin = 0.0;
            xmax = axis_drag_start_range_.xMax;
            if (!(xmax > xmin)) {
                xmax = xmin + 1.0;
            }
        }
        viewport_.setXBounds(xmin, xmax);
        emit viewportChanged();
    } else if (axisRegionIsY(drag_axis_region_)) {
        const double delta = axis_drag_start_.y() - pixel_y;
        const AxisLimits next =
            applyAxisZoneDrag(axis_drag_start_range_.yMin, axis_drag_start_range_.yMax, zone, delta,
                              plot.height);
        viewport_.setYBounds(next.min, next.max);
        emit viewportChanged();
    }
}

void FrequencyChart::clearAxisPress()
{
    axis_pressed_ = false;
    axis_dragging_ = false;
    drag_axis_region_ = AxisRegion::None;
}

bool FrequencyChart::exceededDragThreshold(const QPointF &pos) const
{
    const double distance = std::hypot(pos.x() - axis_drag_start_.x(), pos.y() - axis_drag_start_.y());
    const double threshold = std::max(4.0, static_cast<double>(QApplication::startDragDistance()));
    return distance >= threshold;
}

void FrequencyChart::restoreAxisDragStart()
{
    viewport_.setAutoRange(axis_drag_start_range_.autoRangeX, axis_drag_start_range_.autoRangeY);
    if (!axis_drag_start_range_.autoRangeX) {
        viewport_.setXBounds(axis_drag_start_range_.xMin, axis_drag_start_range_.xMax);
    }
    if (!axis_drag_start_range_.autoRangeY) {
        viewport_.setYBounds(axis_drag_start_range_.yMin, axis_drag_start_range_.yMax);
    }
    emit viewportChanged();
}

void FrequencyChart::mouseMoveEvent(QMouseEvent *event)
{
    updateLayout();
    const QPointF pos = event->position();
    if (axis_pressed_ && !(event->buttons() & Qt::LeftButton)) {
        clearAxisPress();
    }
    if (axis_pressed_) {
        if (!axis_dragging_ && exceededDragThreshold(pos)) {
            axis_dragging_ = true;
        }
        if (axis_dragging_) {
            applyAxisDrag(pos.x(), pos.y());
            hover_pos_ = pos;
            hover_axis_region_ = drag_axis_region_;
            updateAxisCursor(drag_axis_region_, true);
            refreshHover();
            requestRepaint();
        }
        event->accept();
        return;
    }

    if (panning_ || boxing_) {
        hover_axis_region_ = AxisRegion::None;
        unsetCursor();
        ChartWidget::mouseMoveEvent(event);
        return;
    }

    hover_axis_region_ = axisRegionAt(pos.x(), pos.y());
    updateAxisCursor(hover_axis_region_, false);
    ChartWidget::mouseMoveEvent(event);
}

void FrequencyChart::mousePressEvent(QMouseEvent *event)
{
    updateLayout();
    if (event->button() == Qt::LeftButton && !event->modifiers().testFlag(Qt::ControlModifier)) {
        const AxisRegion region = axisRegionAt(event->position().x(), event->position().y());
        if (region != AxisRegion::None) {
            setFocus(Qt::MouseFocusReason);
            axis_pressed_ = true;
            axis_dragging_ = false;
            drag_axis_region_ = region;
            hover_axis_region_ = region;
            axis_drag_start_ = event->position();
            axis_drag_start_range_ = cartesianAxisRange();
            updateAxisCursor(region, false);
            event->accept();
            return;
        }
    }
    ChartWidget::mousePressEvent(event);
}

void FrequencyChart::mouseReleaseEvent(QMouseEvent *event)
{
    if (axis_pressed_ && event->button() == Qt::LeftButton) {
        if (axis_dragging_ && exceededDragThreshold(event->position())) {
            applyAxisDrag(event->position().x(), event->position().y());
        } else if (axis_dragging_) {
            restoreAxisDragStart();
        }
        clearAxisPress();
        hover_axis_region_ = axisRegionAt(event->position().x(), event->position().y());
        updateAxisCursor(hover_axis_region_, false);
        refreshHover();
        requestRepaint();
        event->accept();
        return;
    }
    ChartWidget::mouseReleaseEvent(event);
}

void FrequencyChart::mouseDoubleClickEvent(QMouseEvent *event)
{
    updateLayout();
    if (event->button() == Qt::LeftButton) {
        const AxisRegion region = axisRegionAt(event->position().x(), event->position().y());
        if (region != AxisRegion::None) {
            if (axis_dragging_) {
                restoreAxisDragStart();
            }
            clearAxisPress();
            hover_axis_region_ = region;
            updateAxisCursor(region, false);
            refreshHover();
            requestRepaint();
            emit axisSettingsRequested(axisRegionIsX(region) ? 0 : 1);
            event->accept();
            return;
        }
    }
    ChartWidget::mouseDoubleClickEvent(event);
}

void FrequencyChart::leaveEvent(QEvent *event)
{
    hover_axis_region_ = AxisRegion::None;
    if (!axis_pressed_) {
        unsetCursor();
    }
    ChartWidget::leaveEvent(event);
}

void FrequencyChart::enterEvent(QEnterEvent *event)
{
    updateLayout();
    hover_axis_region_ = axisRegionAt(event->position().x(), event->position().y());
    updateAxisCursor(hover_axis_region_, false);
    ChartWidget::enterEvent(event);
}

void FrequencyChart::drawGrid(QCanvasPainter *painter) const
{
    const PlotRect plot = viewport_.plotRect();
    const DataBounds bounds = viewport_.dataBounds();
    const double font_scale = std::max(1.0, axis_style_.axisFontSizePt / 10.0);
    const int x_ticks = std::max(2, static_cast<int>(plot.width / (90.0 * font_scale)));
    const int y_ticks = std::max(2, static_cast<int>(plot.height / (50.0 * font_scale)));
    const auto xticks = generateNiceTicks(bounds.x_min, bounds.x_max, x_ticks, x_tick_kind_);
    const auto yticks = generateNiceTicks(bounds.y_min, bounds.y_max, y_ticks, TickKind::Linear);
    const auto xminor =
        generateMinorTicks(bounds.x_min, bounds.x_max, xticks, axis_style_.minorTicksPerMajor,
                           niceTickStep(bounds.x_min, bounds.x_max, x_ticks));
    const auto yminor =
        generateMinorTicks(bounds.y_min, bounds.y_max, yticks, axis_style_.minorTicksPerMajor,
                           niceTickStep(bounds.y_min, bounds.y_max, y_ticks));

    painter->setFont(axisLabelFont(axis_style_.axisFontSizePt));
    painter->setStrokeStyle(theme_.grid);
    painter->setLineWidth(1.0);
    for (const AxisTick &tick : xticks) {
        const PixelPoint pixel = viewport_.dataToPixel(tick.value, bounds.y_min);
        if (axis_style_.showVerticalGrid) {
            painter->setStrokeStyle(theme_.grid);
            painter->beginPath();
            painter->moveTo(pixel.x, plot.y);
            painter->lineTo(pixel.x, plot.y + plot.height);
            painter->stroke();
        }
        painter->setStrokeStyle(theme_.axis);
        painter->beginPath();
        painter->moveTo(pixel.x, plot.y + plot.height);
        painter->lineTo(pixel.x, plot.y + plot.height + 5.0);
        painter->stroke();
        painter->setFillStyle(theme_.text);
        painter->setTextAlign(QCanvasPainter::TextAlign::Center);
        painter->setTextBaseline(QCanvasPainter::TextBaseline::Top);
        painter->fillText(tick.label, pixel.x, plot.y + plot.height + 6.0);
    }
    if (axis_style_.showMinorTicksX) {
        painter->setStrokeStyle(theme_.axis);
        painter->setLineWidth(1.0);
        for (const double value : xminor) {
            const PixelPoint pixel = viewport_.dataToPixel(value, bounds.y_min);
            painter->beginPath();
            painter->moveTo(pixel.x, plot.y + plot.height);
            painter->lineTo(pixel.x, plot.y + plot.height + 3.0);
            painter->stroke();
        }
    }
    for (const AxisTick &tick : yticks) {
        const PixelPoint pixel = viewport_.dataToPixel(bounds.x_min, tick.value);
        if (axis_style_.showHorizontalGrid) {
            painter->setStrokeStyle(theme_.grid);
            painter->beginPath();
            painter->moveTo(plot.x, pixel.y);
            painter->lineTo(plot.x + plot.width, pixel.y);
            painter->stroke();
        }
        painter->setStrokeStyle(theme_.axis);
        painter->beginPath();
        painter->moveTo(plot.x - 5.0, pixel.y);
        painter->lineTo(plot.x, pixel.y);
        painter->stroke();
        painter->setFillStyle(theme_.text);
        painter->setTextAlign(QCanvasPainter::TextAlign::Right);
        painter->setTextBaseline(QCanvasPainter::TextBaseline::Middle);
        painter->fillText(tick.label, plot.x - 6.0, pixel.y);
    }
    if (axis_style_.showMinorTicksY) {
        painter->setStrokeStyle(theme_.axis);
        painter->setLineWidth(1.0);
        for (const double value : yminor) {
            const PixelPoint pixel = viewport_.dataToPixel(bounds.x_min, value);
            painter->beginPath();
            painter->moveTo(plot.x - 3.0, pixel.y);
            painter->lineTo(plot.x, pixel.y);
            painter->stroke();
        }
    }

    painter->setStrokeStyle(theme_.axis);
    painter->setLineWidth(1.2);
    painter->strokeRect(plot.x, plot.y, plot.width, plot.height);
}

void FrequencyChart::drawAxisHoverHighlight(QCanvasPainter *painter) const
{
    const AxisRegion region = axis_dragging_ ? drag_axis_region_ : hover_axis_region_;
    if (region == AxisRegion::None) {
        return;
    }
    const PlotRect plot = viewport_.plotRect();
    QColor highlight = theme_.axis;
    highlight.setAlpha(70);
    painter->setFillStyle(highlight);
    const double third_w = plot.width / 3.0;
    const double third_h = plot.height / 3.0;
    switch (region) {
    case AxisRegion::XAxisLower:
        painter->fillRect(plot.x, plot.y + plot.height, third_w, 4.0);
        break;
    case AxisRegion::XAxisMiddle:
        painter->fillRect(plot.x + third_w, plot.y + plot.height, third_w, 4.0);
        break;
    case AxisRegion::XAxisUpper:
        painter->fillRect(plot.x + 2.0 * third_w, plot.y + plot.height, third_w, 4.0);
        break;
    case AxisRegion::YAxisUpper:
        painter->fillRect(plot.x - 4.0, plot.y, 4.0, third_h);
        break;
    case AxisRegion::YAxisMiddle:
        painter->fillRect(plot.x - 4.0, plot.y + third_h, 4.0, third_h);
        break;
    case AxisRegion::YAxisLower:
        painter->fillRect(plot.x - 4.0, plot.y + 2.0 * third_h, 4.0, third_h);
        break;
    case AxisRegion::None:
        break;
    }
}

void FrequencyChart::drawAxisTitles(QCanvasPainter *painter) const
{
    const PlotRect plot = viewport_.plotRect();
    painter->setFillStyle(theme_.axis);
    painter->setFont(axisLabelFont(axis_style_.axisFontSizePt));
    painter->setTextAlign(QCanvasPainter::TextAlign::Center);
    painter->setTextBaseline(QCanvasPainter::TextBaseline::Bottom);
    painter->fillText(x_axis_title_, plot.x + plot.width * 0.5, static_cast<double>(height()) - 4.0);
    if (y_axis_title_.isEmpty()) {
        return;
    }

    const double label_x = std::max(12.0, axis_style_.axisFontSizePt + 4.0);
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
    painter->setFont(axisLabelFont(std::max(kAxisFontSizePtMin, axis_style_.axisFontSizePt - 1.0)));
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
        const double label_dx = 4.0 + std::max(0.0, axis_style_.axisFontSizePt - 10.0);
        painter->fillText(QString::number(value, 'f', 1), plot.x + label_dx,
                          pixel.y - 1.0 - std::max(0.0, axis_style_.axisFontSizePt - 10.0) * 0.15);
    }
}

}  // namespace nanovna
