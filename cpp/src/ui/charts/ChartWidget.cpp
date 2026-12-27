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

#include "ui/charts/ChartWidget.hpp"

#include "ui/charts/MarkerModel.hpp"
#include "ui/charts/MarkerStep.hpp"
#include "ui/charts/TraceDash.hpp"

#include <QAction>
#include <QActionGroup>
#include <QCanvasPainter>
#include <QContextMenuEvent>
#include <QCursor>
#include <QEnterEvent>
#include <QFont>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QStringList>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace nanovna {

ChartWidget::ChartWidget(QWidget *parent)
    : QCanvasPainterWidget(parent)
{
    setFillColor(theme_.background);
    setMinimumSize(240, 180);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setContextMenuPolicy(Qt::DefaultContextMenu);
}

void ChartWidget::setTheme(const ChartTheme &theme)
{
    theme_ = theme;
    setFillColor(theme_.background);
    requestRepaint();
}

void ChartWidget::setTraceStyles(const TraceStyleSet &styles)
{
    trace_styles_ = styles;
    refreshHover();
    requestRepaint();
}

void ChartWidget::setAxisStyle(const AxisStyleSettings &style)
{
    axis_style_ = sanitizeAxisStyleSettings(style);
    updateLayout();
    requestRepaint();
}

ChartAxisRange ChartWidget::cartesianAxisRange() const
{
    ChartAxisRange range;
    range.autoRangeX = viewport_.autoRangeX();
    range.autoRangeY = viewport_.autoRangeY();
    range.xMin = viewport_.xMin();
    range.xMax = viewport_.xMax();
    range.yMin = viewport_.yMin();
    range.yMax = viewport_.yMax();
    range.autoRangeRightY = viewport_.autoRangeRightY();
    range.rightYMin = viewport_.rightYMin();
    range.rightYMax = viewport_.rightYMax();
    range.hasRightY = hasRightYAxis();
    return range;
}

void ChartWidget::applyCartesianAxisRange(const ChartAxisRange &range)
{
    const ChartAxisRange clean = sanitizeChartAxisRange(range);
    viewport_.setAutoRange(clean.autoRangeX, clean.autoRangeY);
    if (!clean.autoRangeX) {
        viewport_.setXBounds(clean.xMin, clean.xMax);
    }
    if (!clean.autoRangeY) {
        viewport_.setYBounds(clean.yMin, clean.yMax);
    }
    viewport_.setAutoRangeRightY(clean.autoRangeRightY);
    if (!clean.autoRangeRightY) {
        viewport_.setRightYBounds(clean.rightYMin, clean.rightYMax);
    }
    rebuildSeries();
    refreshHover();
    requestRepaint();
    emit viewportChanged();
}

void ChartWidget::setPoppedOut(bool popped_out)
{
    popped_out_ = popped_out;
}

void ChartWidget::setLiveData(std::vector<Datapoint> sweep)
{
    live_ = std::move(sweep);
    rebuildSeries();
    refreshHover();
    requestRepaint();
}

void ChartWidget::setReferenceData(std::vector<Datapoint> sweep)
{
    reference_ = std::move(sweep);
    rebuildSeries();
    refreshHover();
    requestRepaint();
}

void ChartWidget::setPortSweeps(std::vector<Datapoint> live_s11, std::vector<Datapoint> live_s21,
                                std::vector<Datapoint> reference_s11,
                                std::vector<Datapoint> reference_s21)
{
    live_s11_ = std::move(live_s11);
    live_s21_ = std::move(live_s21);
    reference_s11_ = std::move(reference_s11);
    reference_s21_ = std::move(reference_s21);
}

void ChartWidget::setOverlaySettings(const PaneOverlaySettings &settings)
{
    static_cast<void>(settings);
}

void ChartWidget::resetZoom()
{
    viewport_.reset();
    rebuildSeries();
    refreshHover();
    requestRepaint();
    emit viewportChanged();
}

void ChartWidget::toggleUnits()
{
}

QString ChartWidget::chartTitle() const
{
    return QStringLiteral("Chart");
}

std::vector<TraceStyleListEntry> ChartWidget::traceStyleEntries() const
{
    return {
        {chartKindPlotTypeName(chart_kind_), TraceStyleSlot::Primary},
        {QStringLiteral("Reference"), TraceStyleSlot::Reference},
    };
}

void ChartWidget::setChartKind(ChartKind kind)
{
    chart_kind_ = kind;
}

void ChartWidget::fillContextMenu(QMenu *menu)
{
    populateContextMenu(menu);
}

void ChartWidget::setHoverDisplay(bool show_hover, bool show_crosshairs)
{
    const bool hover = show_hover || show_crosshairs;
    const bool crosshairs = show_crosshairs && hover;
    if (show_hover_readout_ == hover && show_crosshairs_ == crosshairs) {
        refreshHoverFromCursor();
        return;
    }
    show_hover_readout_ = hover;
    show_crosshairs_ = crosshairs;
    refreshHoverFromCursor();
}

void ChartWidget::setHoverMenuState(bool persistent_hover, bool persistent_crosshairs)
{
    menu_hover_readout_ = persistent_hover || persistent_crosshairs;
    menu_crosshairs_ = persistent_crosshairs && menu_hover_readout_;
}

void ChartWidget::refreshHoverFromCursor()
{
    refreshHover();
    requestRepaint();
}

void ChartWidget::rebuildSeries()
{
    live_series_.clear();
    reference_series_.clear();
    live_series_.reserve(live_.size());
    for (const Datapoint &point : live_) {
        live_series_.push_back(
            ChartPoint{static_cast<double>(point.freq_hz), point.gain(), point.freq_hz});
    }
    for (const Datapoint &point : reference_) {
        reference_series_.push_back(
            ChartPoint{static_cast<double>(point.freq_hz), point.gain(), point.freq_hz});
    }
}

void ChartWidget::updateLayout()
{
    PlotRect plot;
    plot.x = left_margin_;
    plot.y = top_margin_;
    plot.width = std::max(1.0, static_cast<double>(width()) - left_margin_ - right_margin_);
    plot.height = std::max(1.0, static_cast<double>(height()) - top_margin_ - bottom_margin_);
    viewport_.setPlotRect(plot);
}

void ChartWidget::paint(QCanvasPainter *painter)
{
    updateLayout();
    paintChart(painter);
}

void ChartWidget::paintChart(QCanvasPainter *painter)
{
    drawBackground(painter);
    painter->setFillStyle(theme_.text);
    painter->setFont(QFont(QStringLiteral("Sans Serif"), 10));
    painter->setTextAlign(QCanvasPainter::TextAlign::Left);
    painter->setTextBaseline(QCanvasPainter::TextBaseline::Top);
    painter->fillText(chartTitle(), 8.0, 6.0);

    painter->save();
    painter->setClipRect(viewport_.plotRect().x, viewport_.plotRect().y, viewport_.plotRect().width,
                         viewport_.plotRect().height);
    drawStyledTrace(painter, reference_series_, trace_styles_.reference);
    drawStyledTrace(painter, live_series_, trace_styles_.primary);
    painter->restore();
    painter->resetClipping();
    drawMarkersCartesian(painter, live_series_);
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

HoverHit ChartWidget::hitTest(double pixel_x, double pixel_y) const
{
    if (trace_styles_.primary.hidden) {
        return {};
    }
    return snapCartesianTrace(live_series_, live_, viewport_, pixel_x, pixel_y);
}

void ChartWidget::populateContextMenu(QMenu *menu)
{
    QAction *reset = menu->addAction(QStringLiteral("Reset zoom"));
    connect(reset, &QAction::triggered, this, &ChartWidget::resetZoom);
    QAction *units = menu->addAction(QStringLiteral("Toggle units"));
    connect(units, &QAction::triggered, this, [this]() {
        toggleUnits();
        requestRepaint();
    });

    QMenu *plot_type = menu->addMenu(QStringLiteral("Plot Type"));
    auto *group = new QActionGroup(plot_type);
    group->setExclusive(true);
    for (int i = 0; i <= static_cast<int>(lastChartKind()); ++i) {
        const auto kind = static_cast<ChartKind>(i);
        QAction *action = plot_type->addAction(chartKindPlotTypeName(kind));
        action->setCheckable(true);
        action->setChecked(kind == chart_kind_);
        action->setData(i);
        group->addAction(action);
        connect(action, &QAction::triggered, this, [this, kind]() {
            if (kind != chart_kind_) {
                emit plotTypeRequested(kind);
            }
        });
    }

    menu->addSeparator();
    QAction *hover = menu->addAction(QStringLiteral("Show Hover Readout"));
    hover->setCheckable(true);
    hover->setChecked(menu_hover_readout_);
    hover->setToolTip(QStringLiteral("Show the snapped hover readout (H cycles modes, hold C)"));
    connect(hover, &QAction::toggled, this, [this](bool enabled) { emit hoverReadoutToggled(enabled); });
    QAction *crosshairs = menu->addAction(QStringLiteral("Show Crosshairs"));
    crosshairs->setCheckable(true);
    crosshairs->setChecked(menu_crosshairs_);
    crosshairs->setToolTip(QStringLiteral("Show thin crosshair hairlines (hold X)"));
    connect(crosshairs, &QAction::toggled, this,
            [this](bool enabled) { emit crosshairsToggled(enabled); });

    menu->addSeparator();
    QAction *style = menu->addAction(QStringLiteral("Trace Style…"));
    style->setToolTip(QStringLiteral("Edit trace colors, lines, markers, and visibility"));
    connect(style, &QAction::triggered, this, [this]() { emit traceStyleRequested(); });
    QAction *pop = menu->addAction(popped_out_ ? QStringLiteral("Dock Back to Main Window")
                                               : QStringLiteral("Pop Out Chart"));
    pop->setToolTip(popped_out_ ? QStringLiteral("Return this chart to its grid slot")
                                : QStringLiteral("Open this chart in a floating window"));
    connect(pop, &QAction::triggered, this, [this]() { emit popOutToggleRequested(); });
}

void ChartWidget::applyZoomAround(double pixel_x, double pixel_y, double factor)
{
    viewport_.zoomAroundCursor(pixel_x, pixel_y, factor);
    emit viewportChanged();
}

void ChartWidget::applyPan(double delta_x, double delta_y)
{
    viewport_.panPixels(delta_x, delta_y);
    emit viewportChanged();
}

void ChartWidget::applyBoxZoom(double x1, double y1, double x2, double y2)
{
    viewport_.zoomToBox(x1, y1, x2, y2);
    emit viewportChanged();
}

void ChartWidget::drawBackground(QCanvasPainter *painter) const
{
    painter->setFillStyle(theme_.background);
    painter->fillRect(0.0, 0.0, static_cast<double>(width()), static_cast<double>(height()));
    const PlotRect plot = viewport_.plotRect();
    painter->setFillStyle(theme_.plot_background);
    painter->fillRect(plot.x, plot.y, plot.width, plot.height);
}

void ChartWidget::drawCrosshair(QCanvasPainter *painter) const
{
    if (!hover_active_ || !show_crosshairs_) {
        return;
    }
    painter->resetClipping();
    painter->resetTransform();
    const PlotRect plot = viewport_.plotRect();
    QColor hair = theme_.crosshair;
    hair.setAlpha(std::min(hair.alpha(), 96));
    painter->setStrokeStyle(hair);
    painter->setLineWidth(1.0);
    const double hair_x = std::floor(hover_pos_.x()) + 0.5;
    const double hair_y = std::floor(hover_pos_.y()) + 0.5;
    painter->beginPath();
    painter->moveTo(hair_x, plot.y);
    painter->lineTo(hair_x, plot.y + plot.height);
    painter->moveTo(plot.x, hair_y);
    painter->lineTo(plot.x + plot.width, hair_y);
    painter->stroke();
}

void ChartWidget::drawSnapHighlight(QCanvasPainter *painter) const
{
    if (!hover_active_ || !show_hover_readout_ || !hover_.valid) {
        return;
    }
    painter->resetClipping();
    painter->resetTransform();
    QColor fill = trace_styles_.primary.lineColor;
    fill.setAlpha(210);
    painter->setFillStyle(fill);
    painter->beginPath();
    painter->circle(hover_.pixel_x, hover_.pixel_y, 3.5);
    painter->fill();
    painter->setStrokeStyle(theme_.text);
    painter->setLineWidth(1.0);
    painter->beginPath();
    painter->circle(hover_.pixel_x, hover_.pixel_y, 3.5);
    painter->stroke();
}

void ChartWidget::drawReadoutPill(QCanvasPainter *painter) const
{
    if (!hover_active_ || !show_hover_readout_ || hover_.text.isEmpty()) {
        return;
    }
    painter->resetClipping();
    painter->resetTransform();
    painter->setFont(QFont(QStringLiteral("Sans Serif"), 9));
    painter->setTextAlign(QCanvasPainter::TextAlign::Left);
    painter->setTextBaseline(QCanvasPainter::TextBaseline::Middle);
    QRectF text_box = painter->textBoundingBox(hover_.text, 0.0, 0.0);
    if (text_box.width() < 8.0 || text_box.height() < 8.0) {
        text_box.setWidth(std::max(48.0, 7.2 * static_cast<double>(hover_.text.size())));
        text_box.setHeight(16.0);
    }
    const PlotRect plot = viewport_.plotRect();
    const double pad_x = 8.0;
    const double pad_y = 5.0;
    QString text = hover_.text;
    const double max_text_w = std::max(32.0, plot.width - 16.0);
    if (text_box.width() > max_text_w) {
        const int mid = std::max(1, static_cast<int>(text.size() / 2));
        const qsizetype split_at = text.lastIndexOf(QLatin1Char(' '), mid);
        const qsizetype split = split_at < 0 ? static_cast<qsizetype>(mid) : split_at;
        text.replace(split, 1, QLatin1Char('\n'));
        text_box = painter->textBoundingBox(text, 0.0, 0.0);
        if (text_box.width() < 8.0) {
            text_box.setWidth(max_text_w);
            text_box.setHeight(32.0);
        }
    }
    const double w = std::min(text_box.width() + pad_x * 2.0, std::max(32.0, plot.width - 8.0));
    const double h = text_box.height() + pad_y * 2.0;
    const double x = plot.x + 6.0;
    const double y = plot.y + 6.0;
    painter->setFillStyle(theme_.readout_background);
    painter->beginPath();
    painter->roundRect(x, y, w, h, 6.0);
    painter->fill();
    painter->setFillStyle(theme_.readout_text);
    const QStringList lines = text.split(QLatin1Char('\n'));
    if (lines.size() <= 1) {
        painter->fillText(text, x + pad_x, y + h * 0.5);
    } else {
        const double line_h = h / static_cast<double>(lines.size());
        for (int i = 0; i < lines.size(); ++i) {
            painter->fillText(lines[i], x + pad_x, y + line_h * (static_cast<double>(i) + 0.5));
        }
    }
}

void ChartWidget::drawMarkersCartesian(QCanvasPainter *painter,
                                       const std::vector<ChartPoint> &series) const
{
    if (series.empty() || trace_styles_.primary.hidden) {
        return;
    }
    for (const ChartMarker &marker : markers_.markers()) {
        if (!marker.visible) {
            continue;
        }
        const int index = MarkerModel::nearestIndex(live_, marker.freq_hz);
        if (index < 0 || static_cast<std::size_t>(index) >= series.size()) {
            continue;
        }
        const ChartPoint &point = series[static_cast<std::size_t>(index)];
        const PixelPoint pixel = viewport_.dataToPixel(point.x, point.y);
        painter->setFillStyle(marker.color);
        painter->beginPath();
        painter->moveTo(pixel.x, pixel.y + 7.0);
        painter->lineTo(pixel.x - 6.0, pixel.y - 5.0);
        painter->lineTo(pixel.x + 6.0, pixel.y - 5.0);
        painter->closePath();
        painter->fill();
        painter->setFillStyle(theme_.text);
        painter->setFont(QFont(QStringLiteral("Sans Serif"), 8));
        painter->setTextAlign(QCanvasPainter::TextAlign::Center);
        painter->setTextBaseline(QCanvasPainter::TextBaseline::Bottom);
        painter->fillText(marker.name, pixel.x, pixel.y - 8.0);
    }
}

void ChartWidget::drawStyledTrace(QCanvasPainter *painter, const std::vector<ChartPoint> &series,
                                  const TraceStyle &style) const
{
    std::vector<PixelPoint> pixels;
    std::vector<char> valid;
    pixels.reserve(series.size());
    valid.reserve(series.size());
    for (const ChartPoint &point : series) {
        const bool ok = std::isfinite(point.x) && std::isfinite(point.y);
        valid.push_back(ok ? 1 : 0);
        pixels.push_back(ok ? viewport_.dataToPixel(point.x, point.y) : PixelPoint{});
    }
    drawStyledPixels(painter, pixels, valid, style);
}

void ChartWidget::drawStyledTraceRightY(QCanvasPainter *painter, const std::vector<ChartPoint> &series,
                                        const TraceStyle &style) const
{
    std::vector<PixelPoint> pixels;
    std::vector<char> valid;
    pixels.reserve(series.size());
    valid.reserve(series.size());
    for (const ChartPoint &point : series) {
        const bool ok = std::isfinite(point.x) && std::isfinite(point.y);
        valid.push_back(ok ? 1 : 0);
        pixels.push_back(ok ? viewport_.dataToPixelRightY(point.x, point.y) : PixelPoint{});
    }
    drawStyledPixels(painter, pixels, valid, style);
}

void ChartWidget::drawStyledPixels(QCanvasPainter *painter, const std::vector<PixelPoint> &pixels,
                                   const std::vector<char> &valid, const TraceStyle &style) const
{
    if (pixels.empty() || pixels.size() != valid.size()) {
        return;
    }
    const TraceStyle sanitized = sanitizeTraceStyle(style, style);
    if (sanitized.hidden) {
        return;
    }
    const PlotRect plot = viewport_.plotRect();
    const bool draw_line = sanitized.connected && sanitized.lineStyle != LineStyle::None;
    int finite_points = 0;
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        if (valid[i] != 0) {
            ++finite_points;
        }
    }
    if (draw_line) {
        painter->setStrokeStyle(sanitized.lineColor);
        painter->setLineWidth(sanitized.lineWidth);
        painter->setLineJoin(QCanvasPainter::LineJoin::Round);
        painter->setLineCap(sanitized.lineStyle == LineStyle::Dotted ? QCanvasPainter::LineCap::Round
                                                                    : QCanvasPainter::LineCap::Butt);
        const std::vector<double> dash = lineDashPattern(sanitized.lineStyle, sanitized.lineWidth);
        painter->beginPath();
        if (dash.empty()) {
            bool started = false;
            for (std::size_t i = 0; i < pixels.size(); ++i) {
                if (valid[i] == 0) {
                    started = false;
                    continue;
                }
                if (!started) {
                    painter->moveTo(pixels[i].x, pixels[i].y);
                    started = true;
                } else {
                    painter->lineTo(pixels[i].x, pixels[i].y);
                }
            }
        } else {
            const std::vector<DashSegment> dashes =
                generateClippedDashes(pixels, valid, plot, sanitized.lineStyle, sanitized.lineWidth);
            for (const DashSegment &segment : dashes) {
                painter->moveTo(segment.start.x, segment.start.y);
                painter->lineTo(segment.end.x, segment.end.y);
            }
        }
        painter->stroke();
    }

    PointMarkerShape shape = sanitized.markerShape;
    if (shape == PointMarkerShape::None && !sanitized.connected) {
        shape = PointMarkerShape::Point;
    }
    const bool fallback_dot = cartesianTraceNeedsFallbackDot(finite_points, sanitized);
    if (fallback_dot) {
        shape = PointMarkerShape::Point;
    }
    if (shape == PointMarkerShape::None) {
        return;
    }

    const double size = clampTraceMarkerSize(sanitized.markerSize);
    const double half = size * 0.5;
    const double cull = std::max(half, fallback_dot ? 2.0 : 0.0) + 1.0;
    const QColor color = sanitized.resolvedMarkerColor();
    painter->setFillStyle(color);
    painter->setStrokeStyle(color);
    painter->setLineWidth(std::max(1.0, sanitized.lineWidth * 0.75));
    painter->setLineCap(QCanvasPainter::LineCap::Round);

    std::vector<PixelPoint> visible;
    visible.reserve(pixels.size());
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        if (valid[i] == 0) {
            continue;
        }
        const PixelPoint &pixel = pixels[i];
        if (pixel.x < plot.x - cull || pixel.x > plot.x + plot.width + cull || pixel.y < plot.y - cull
            || pixel.y > plot.y + plot.height + cull) {
            continue;
        }
        visible.push_back(pixel);
    }
    if (visible.empty()) {
        return;
    }

    painter->beginPath();
    switch (shape) {
    case PointMarkerShape::Point: {
        const double radius = fallback_dot ? std::max(2.0, half) : half;
        for (const PixelPoint &pixel : visible) {
            painter->circle(pixel.x, pixel.y, radius);
        }
        painter->fill();
        break;
    }
    case PointMarkerShape::Circle:
        painter->setLineWidth(std::max(1.0, sanitized.lineWidth * 0.6));
        for (const PixelPoint &pixel : visible) {
            painter->circle(pixel.x, pixel.y, half);
        }
        painter->stroke();
        break;
    case PointMarkerShape::Square:
        for (const PixelPoint &pixel : visible) {
            painter->rect(pixel.x - half, pixel.y - half, size, size);
        }
        painter->fill();
        break;
    case PointMarkerShape::Triangle:
        for (const PixelPoint &pixel : visible) {
            painter->moveTo(pixel.x, pixel.y - half);
            painter->lineTo(pixel.x - half, pixel.y + half);
            painter->lineTo(pixel.x + half, pixel.y + half);
            painter->closePath();
        }
        painter->fill();
        break;
    case PointMarkerShape::Cross:
        for (const PixelPoint &pixel : visible) {
            painter->moveTo(pixel.x - half, pixel.y);
            painter->lineTo(pixel.x + half, pixel.y);
            painter->moveTo(pixel.x, pixel.y - half);
            painter->lineTo(pixel.x, pixel.y + half);
        }
        painter->stroke();
        break;
    case PointMarkerShape::Diamond:
        for (const PixelPoint &pixel : visible) {
            painter->moveTo(pixel.x, pixel.y - half);
            painter->lineTo(pixel.x + half, pixel.y);
            painter->lineTo(pixel.x, pixel.y + half);
            painter->lineTo(pixel.x - half, pixel.y);
            painter->closePath();
        }
        painter->fill();
        break;
    case PointMarkerShape::None:
        break;
    }
}

void ChartWidget::requestRepaint()
{
    update();
}

void ChartWidget::syncHoverFromCursor()
{
    if (!underMouse()) {
        return;
    }
    const QPoint local = mapFromGlobal(QCursor::pos());
    hover_pos_ = QPointF(local);
    const PlotRect plot = viewport_.plotRect();
    hover_active_ = local.x() >= plot.x && local.x() <= plot.x + plot.width && local.y() >= plot.y
        && local.y() <= plot.y + plot.height;
}

void ChartWidget::refreshHover()
{
    syncHoverFromCursor();
    if (!hover_active_) {
        hover_ = {};
        if (hover_reported_) {
            hover_reported_ = false;
            emit hoverChanged(QString());
        }
        return;
    }
    hover_reported_ = true;
    if (!show_hover_readout_) {
        hover_ = {};
        emit hoverChanged(QString());
        return;
    }
    hover_ = hitTest(hover_pos_.x(), hover_pos_.y());
    emit hoverChanged(hover_.valid ? hover_.text : QString());
}

void ChartWidget::mouseMoveEvent(QMouseEvent *event)
{
    const QPointF pos = event->position();
    hover_pos_ = pos;
    if (panning_ && !(event->buttons() & Qt::LeftButton)) {
        panning_ = false;
    }
    if (panning_) {
        applyPan(pos.x() - drag_last_.x(), pos.y() - drag_last_.y());
        drag_last_ = pos;
        refreshHover();
        requestRepaint();
        event->accept();
        return;
    }
    if (boxing_) {
        box_end_ = pos;
        requestRepaint();
        event->accept();
        return;
    }
    hover_active_ = true;
    refreshHover();
    requestRepaint();
    event->accept();
}

void ChartWidget::mousePressEvent(QMouseEvent *event)
{
    setFocus(Qt::MouseFocusReason);
    if (event->button() == Qt::LeftButton) {
        if (event->modifiers().testFlag(Qt::ControlModifier)) {
            boxing_ = true;
            box_start_ = event->position();
            box_end_ = box_start_;
        } else {
            panning_ = true;
            drag_last_ = event->position();
        }
        event->accept();
        return;
    }
    QCanvasPainterWidget::mousePressEvent(event);
}

void ChartWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (boxing_ && event->button() == Qt::LeftButton) {
        boxing_ = false;
        if (std::hypot(box_end_.x() - box_start_.x(), box_end_.y() - box_start_.y()) > 6.0) {
            applyBoxZoom(box_start_.x(), box_start_.y(), box_end_.x(), box_end_.y());
        }
        refreshHover();
        requestRepaint();
        event->accept();
        return;
    }
    if (panning_) {
        panning_ = false;
        refreshHover();
        requestRepaint();
    }
    QCanvasPainterWidget::mouseReleaseEvent(event);
}

void ChartWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        resetZoom();
        event->accept();
        return;
    }
    QCanvasPainterWidget::mouseDoubleClickEvent(event);
}

void ChartWidget::wheelEvent(QWheelEvent *event)
{
    const double delta = static_cast<double>(event->angleDelta().y());
    if (delta == 0.0) {
        event->ignore();
        return;
    }
    const double factor = wheelZoomFactor(delta);
    applyZoomAround(event->position().x(), event->position().y(), factor);
    hover_pos_ = event->position();
    hover_active_ = true;
    refreshHover();
    requestRepaint();
    event->accept();
}

void ChartWidget::leaveEvent(QEvent *event)
{
    hover_active_ = false;
    hover_ = {};
    if (hover_reported_) {
        hover_reported_ = false;
        emit hoverChanged(QString());
    }
    requestRepaint();
    QCanvasPainterWidget::leaveEvent(event);
}

void ChartWidget::enterEvent(QEnterEvent *event)
{
    hover_pos_ = event->position();
    hover_active_ = true;
    refreshHover();
    requestRepaint();
    QCanvasPainterWidget::enterEvent(event);
}

void ChartWidget::keyPressEvent(QKeyEvent *event)
{
    if (event->modifiers() == Qt::NoModifier || event->modifiers() == Qt::ShiftModifier) {
        const bool all = event->modifiers().testFlag(Qt::ShiftModifier);
        int direction = 0;
        int percent = kMarkerStepFinePercent;
        switch (event->key()) {
        case Qt::Key_Left:
            direction = -1;
            percent = kMarkerStepFinePercent;
            break;
        case Qt::Key_Right:
            direction = 1;
            percent = kMarkerStepFinePercent;
            break;
        case Qt::Key_Down:
            direction = -1;
            percent = kMarkerStepCoarsePercent;
            break;
        case Qt::Key_Up:
            direction = 1;
            percent = kMarkerStepCoarsePercent;
            break;
        default:
            break;
        }
        if (direction != 0) {
            emit markerNudgeRequested(percent, direction, all);
            event->accept();
            return;
        }
    }
    QCanvasPainterWidget::keyPressEvent(event);
}

void ChartWidget::resizeEvent(QResizeEvent *event)
{
    QCanvasPainterWidget::resizeEvent(event);
    updateLayout();
    refreshHover();
}

void ChartWidget::contextMenuEvent(QContextMenuEvent *event)
{
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    populateContextMenu(menu);
    connect(menu, &QMenu::aboutToHide, this, &ChartWidget::refreshHoverFromCursor);
    menu->popup(event->globalPos());
    event->accept();
}

}  // namespace nanovna
