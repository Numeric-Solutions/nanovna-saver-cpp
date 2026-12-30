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

#include "ui/charts/MarkerHit.hpp"
#include "ui/charts/MarkerModel.hpp"
#include "ui/charts/MarkerStep.hpp"
#include "ui/charts/MarkerStyle.hpp"
#include "ui/charts/TraceDash.hpp"
#include "ui/MenuToolTips.hpp"
#include "ui/dialogs/ColorPaletteGrid.hpp"
#include "ui/dialogs/GnomeColorPicker.hpp"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCanvasPainter>
#include <QContextMenuEvent>
#include <QCursor>
#include <QEnterEvent>
#include <QFont>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPointer>
#include <QResizeEvent>
#include <QStringList>
#include <QWheelEvent>
#include <QWidgetAction>

#include <algorithm>
#include <cmath>
#include <utility>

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

bool ChartWidget::hasReferenceSweep() const noexcept
{
    return !reference_s11_.empty() || !reference_s21_.empty() || !reference_.empty();
}

void ChartWidget::setOverlaySettings(const PaneOverlaySettings &settings)
{
    static_cast<void>(settings);
}

void ChartWidget::resetZoom()
{
    cancelRubberBand();
    viewport_.reset();
    rebuildSeries();
    refreshHover();
    requestRepaint();
    emit viewportChanged();
}

QString ChartWidget::chartTitle() const
{
    return QStringLiteral("Chart");
}

std::vector<TraceStyleListEntry> ChartWidget::traceStyleEntries() const
{
    std::vector<TraceStyleListEntry> entries{
        {chartKindPlotTypeName(chart_kind_), TraceStyleSlot::Primary},
    };
    if (hasReferenceSweep()) {
        entries.push_back({QStringLiteral("Reference"), TraceStyleSlot::Reference});
    }
    return entries;
}

void ChartWidget::setChartKind(ChartKind kind)
{
    chart_kind_ = kind;
}

void ChartWidget::fillContextMenu(QMenu *menu)
{
    populateContextMenu(menu);
    enableMenuToolTips(menu);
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
    drawFrequencyMarkers(painter);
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
    appendUnitMenus(menu);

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
    crosshairs->setToolTip(QStringLiteral("Show thin crosshair hairlines with hover (hold X)"));
    connect(crosshairs, &QAction::toggled, this,
            [this](bool enabled) { emit crosshairsToggled(enabled); });

    menu->addSeparator();
    QAction *style = menu->addAction(QStringLiteral("Trace Style…"));
    style->setToolTip(QStringLiteral("Edit trace colors, lines, markers, and visibility"));
    connect(style, &QAction::triggered, this, [this]() { emit traceStyleRequested(); });
    appendShowHiddenTraceActions(menu);
    QAction *marker_style = menu->addAction(QStringLiteral("Marker Style…"));
    marker_style->setToolTip(QStringLiteral("Edit frequency marker color, shape, and size"));
    connect(marker_style, &QAction::triggered, this, [this]() { emit markerStyleRequested(); });
    QAction *pop = menu->addAction(popped_out_ ? QStringLiteral("Dock Back to Main Window")
                                               : QStringLiteral("Pop Out Chart"));
    pop->setToolTip(popped_out_ ? QStringLiteral("Return this chart to its grid slot")
                                : QStringLiteral("Open this chart in a floating window"));
    connect(pop, &QAction::triggered, this, [this]() { emit popOutToggleRequested(); });
}

void ChartWidget::appendUnitMenus(QMenu *menu)
{
    static_cast<void>(menu);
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

bool ChartWidget::drawsFrequencyMarkers() const
{
    return true;
}

bool ChartWidget::markerSlotVisible(MarkerTraceSlot slot) const
{
    static_cast<void>(slot);
    return !trace_styles_.primary.hidden && !live_series_.empty();
}

TraceStyle ChartWidget::markerSlotTraceStyle(MarkerTraceSlot slot) const
{
    switch (sanitizeMarkerTraceSlot(slot)) {
    case MarkerTraceSlot::Secondary:
        return trace_styles_.overlay;
    case MarkerTraceSlot::Tertiary:
        return trace_styles_.tertiary;
    case MarkerTraceSlot::Primary:
        break;
    }
    return trace_styles_.primary;
}

QColor ChartWidget::resolvedFrequencyMarkerColor(const ChartMarker &marker) const
{
    if (!marker.match_line_color) {
        return marker.color;
    }
    const MarkerTraceSlot slot =
        resolveVisibleMarkerSlot(marker.trace_slot, markerSlotVisible(MarkerTraceSlot::Primary),
                                 markerSlotVisible(MarkerTraceSlot::Secondary),
                                 markerSlotVisible(MarkerTraceSlot::Tertiary));
    return resolvedVisibleTraceColor(markerSlotTraceStyle(slot));
}

QColor ChartWidget::resolvedFrequencyMarkerColor(int id) const
{
    if (const auto marker = markers_.marker(id)) {
        return resolvedFrequencyMarkerColor(*marker);
    }
    return {};
}

PixelPoint ChartWidget::markerAnchorPixel(const ChartMarker &marker) const
{
    if (live_.empty() || live_series_.empty()) {
        return {};
    }
    const int index = MarkerModel::nearestIndex(live_, marker.freq_hz);
    if (index < 0 || static_cast<std::size_t>(index) >= live_series_.size()) {
        return {};
    }
    const ChartPoint &point = live_series_[static_cast<std::size_t>(index)];
    return viewport_.dataToPixel(point.x, point.y);
}

bool ChartWidget::markerAnchorDrawable(const ChartMarker &marker) const
{
    if (!drawsFrequencyMarkers() || !marker.visible || live_.empty()) {
        return false;
    }
    const bool primary = markerSlotVisible(MarkerTraceSlot::Primary);
    const bool secondary = markerSlotVisible(MarkerTraceSlot::Secondary);
    const bool tertiary = markerSlotVisible(MarkerTraceSlot::Tertiary);
    if (!primary && !secondary && !tertiary) {
        return false;
    }
    const PixelPoint pixel = markerAnchorPixel(marker);
    return std::isfinite(pixel.x) && std::isfinite(pixel.y) && plotContains(pixel.x, pixel.y);
}

int ChartWidget::visibleMarkerSlotCount() const
{
    int count = 0;
    if (markerSlotVisible(MarkerTraceSlot::Primary)) {
        ++count;
    }
    if (markerSlotVisible(MarkerTraceSlot::Secondary)) {
        ++count;
    }
    if (markerSlotVisible(MarkerTraceSlot::Tertiary)) {
        ++count;
    }
    return count;
}

void ChartWidget::snapMarkerDrag(double pixel_x, double pixel_y, MarkerTraceSlot current,
                                 std::int64_t *freq_hz, MarkerTraceSlot *slot) const
{
    const std::int64_t freq = frequencyAtPixel(pixel_x, pixel_y);
    if (freq_hz != nullptr) {
        *freq_hz = freq;
    }
    if (slot != nullptr) {
        if (visibleMarkerSlotCount() < 2) {
            *slot = sanitizeMarkerTraceSlot(current);
        } else {
            *slot = nearestMarkerTraceSlot(freq > 0 ? freq : 0, pixel_x, pixel_y, current);
        }
    }
}

std::int64_t ChartWidget::frequencyAtPixel(double pixel_x, double pixel_y) const
{
    static_cast<void>(pixel_y);
    if (live_.empty()) {
        return 0;
    }
    const ChartPoint mapped = viewport_.pixelToData(pixel_x, viewport_.plotRect().y);
    return snapFrequencyHz(live_, mapped.x);
}

MarkerTraceSlot ChartWidget::nearestMarkerTraceSlot(std::int64_t freq_hz, double pixel_x, double pixel_y,
                                                    MarkerTraceSlot current) const
{
    static_cast<void>(freq_hz);
    static_cast<void>(pixel_x);
    static_cast<void>(pixel_y);
    return current;
}

void ChartWidget::drawFrequencyMarkerShape(QCanvasPainter *painter, const ChartMarker &marker,
                                           const PixelPoint &pixel, bool highlight) const
{
    const double size = clampFrequencyMarkerSize(marker.size);
    const double half = size * 0.5;
    if (highlight) {
        QColor halo = marker.color;
        halo.setAlpha(220);
        painter->setStrokeStyle(halo);
        painter->setLineWidth(2.0);
        painter->beginPath();
        painter->circle(pixel.x, pixel.y, half + 4.0);
        painter->stroke();
        painter->setStrokeStyle(theme_.text);
        painter->setLineWidth(1.0);
        painter->beginPath();
        painter->circle(pixel.x, pixel.y, half + 6.0);
        painter->stroke();
    }
    painter->setFillStyle(marker.color);
    painter->setStrokeStyle(marker.color);
    painter->setLineWidth(std::max(1.5, size * 0.18));
    painter->setLineCap(QCanvasPainter::LineCap::Round);
    painter->beginPath();
    switch (marker.shape) {
    case MarkerShape::Triangle:
        painter->moveTo(pixel.x, pixel.y + half);
        painter->lineTo(pixel.x - half, pixel.y - half);
        painter->lineTo(pixel.x + half, pixel.y - half);
        painter->closePath();
        painter->fill();
        break;
    case MarkerShape::InvertedTriangle:
        painter->moveTo(pixel.x, pixel.y - half);
        painter->lineTo(pixel.x - half, pixel.y + half);
        painter->lineTo(pixel.x + half, pixel.y + half);
        painter->closePath();
        painter->fill();
        break;
    case MarkerShape::Circle:
        painter->circle(pixel.x, pixel.y, half);
        painter->fill();
        break;
    case MarkerShape::Square:
        painter->rect(pixel.x - half, pixel.y - half, size, size);
        painter->fill();
        break;
    case MarkerShape::Diamond:
        painter->moveTo(pixel.x, pixel.y - half);
        painter->lineTo(pixel.x + half, pixel.y);
        painter->lineTo(pixel.x, pixel.y + half);
        painter->lineTo(pixel.x - half, pixel.y);
        painter->closePath();
        painter->fill();
        break;
    case MarkerShape::Cross:
        painter->moveTo(pixel.x - half, pixel.y);
        painter->lineTo(pixel.x + half, pixel.y);
        painter->moveTo(pixel.x, pixel.y - half);
        painter->lineTo(pixel.x, pixel.y + half);
        painter->stroke();
        break;
    }
    painter->setFillStyle(theme_.text);
    painter->setFont(QFont(QStringLiteral("Sans Serif"), 8));
    painter->setTextAlign(QCanvasPainter::TextAlign::Center);
    painter->setTextBaseline(QCanvasPainter::TextBaseline::Bottom);
    painter->fillText(marker.name, pixel.x, pixel.y - half - 2.0);
}

void ChartWidget::drawFrequencyMarkers(QCanvasPainter *painter) const
{
    if (!drawsFrequencyMarkers()) {
        return;
    }
    for (const ChartMarker &marker : markers_.markers()) {
        if (!markerAnchorDrawable(marker)) {
            continue;
        }
        const PixelPoint pixel = markerAnchorPixel(marker);
        const bool highlight =
            marker.id == hover_marker_id_ || (marker_dragging_ && marker.id == drag_marker_id_);
        ChartMarker drawn = marker;
        drawn.color = resolvedFrequencyMarkerColor(marker);
        drawFrequencyMarkerShape(painter, drawn, pixel, highlight);
    }
}

std::vector<MarkerAnchorSample> ChartWidget::markerAnchorSamples() const
{
    std::vector<MarkerAnchorSample> samples;
    samples.reserve(markers_.markers().size());
    for (const ChartMarker &marker : markers_.markers()) {
        MarkerAnchorSample sample;
        sample.id = marker.id;
        sample.visible = marker.visible;
        sample.drawable = markerAnchorDrawable(marker);
        sample.pixel = markerAnchorPixel(marker);
        samples.push_back(sample);
    }
    return samples;
}

MarkerHit ChartWidget::hoveredFrequencyMarker() const
{
    if (!hover_active_) {
        return {};
    }
    return hitTestVisibleMarkers(markerAnchorSamples(), hover_pos_.x(), hover_pos_.y());
}

PixelPoint ChartWidget::frequencyMarkerPixel(int id) const
{
    if (const auto marker = markers_.marker(id)) {
        return markerAnchorPixel(*marker);
    }
    return {};
}

bool ChartWidget::plotContains(double pixel_x, double pixel_y) const
{
    return viewport_.containsPixel(pixel_x, pixel_y);
}

void ChartWidget::updateMarkerHoverCursor()
{
    if (marker_dragging_ || panning_) {
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (!plotContains(hover_pos_.x(), hover_pos_.y())) {
        hover_marker_id_ = 0;
        return;
    }
    const MarkerHit hit = hoveredFrequencyMarker();
    hover_marker_id_ = hit.valid ? hit.id : 0;
    if (hit.valid) {
        setCursor(marker_pressed_ ? Qt::ClosedHandCursor : Qt::OpenHandCursor);
        return;
    }
    unsetCursor();
}

void ChartWidget::applyMarkerDrag(double pixel_x, double pixel_y)
{
    if (!marker_dragging_ || drag_marker_id_ <= 0) {
        return;
    }
    const auto current = markers_.marker(drag_marker_id_);
    if (!current.has_value()) {
        return;
    }
    std::int64_t freq = current->freq_hz;
    MarkerTraceSlot slot = current->trace_slot;
    snapMarkerDrag(pixel_x, pixel_y, current->trace_slot, &freq, &slot);
    if (freq <= 0) {
        freq = current->freq_hz;
    }
    if (freq == current->freq_hz && slot == current->trace_slot) {
        return;
    }
    markers_.setFrequency(drag_marker_id_, freq);
    markers_.setTraceSlot(drag_marker_id_, slot);
    emit markerDragRequested(drag_marker_id_, freq, static_cast<int>(slot));
}

void ChartWidget::cancelRubberBand()
{
    if (!boxing_) {
        return;
    }
    boxing_ = false;
    refreshHover();
    requestRepaint();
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
    case PointMarkerShape::FilledCircle:
        for (const PixelPoint &pixel : visible) {
            painter->circle(pixel.x, pixel.y, half);
        }
        painter->fill();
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
    if ((panning_ || boxing_ || marker_pressed_ || marker_dragging_) && !(event->buttons() & Qt::LeftButton)) {
        panning_ = false;
        boxing_ = false;
        marker_pressed_ = false;
        marker_dragging_ = false;
        drag_marker_id_ = 0;
    }
    if (marker_pressed_ || marker_dragging_) {
        const double threshold =
            std::max(kMarkerDragThresholdPx, static_cast<double>(QApplication::startDragDistance()));
        if (!marker_dragging_
            && std::hypot(pos.x() - marker_press_pos_.x(), pos.y() - marker_press_pos_.y()) >= threshold) {
            marker_dragging_ = true;
        }
        if (marker_dragging_) {
            applyMarkerDrag(pos.x(), pos.y());
        }
        setCursor(Qt::ClosedHandCursor);
        refreshHover();
        requestRepaint();
        event->accept();
        return;
    }
    if (panning_) {
        applyPan(pos.x() - drag_last_.x(), pos.y() - drag_last_.y());
        drag_last_ = pos;
        setCursor(Qt::ClosedHandCursor);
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
    updateMarkerHoverCursor();
    requestRepaint();
    event->accept();
}

void ChartWidget::mousePressEvent(QMouseEvent *event)
{
    setFocus(Qt::MouseFocusReason);
    if (event->button() == Qt::LeftButton) {
        hover_pos_ = event->position();
        hover_active_ = plotContains(hover_pos_.x(), hover_pos_.y());
        if (event->modifiers().testFlag(Qt::ControlModifier) && hover_active_) {
            panning_ = true;
            drag_last_ = event->position();
            setCursor(Qt::ClosedHandCursor);
            event->accept();
            return;
        }
        const MarkerHit hit =
            hitTestVisibleMarkers(markerAnchorSamples(), event->position().x(), event->position().y());
        if (hit.valid) {
            marker_pressed_ = true;
            marker_dragging_ = false;
            drag_marker_id_ = hit.id;
            hover_marker_id_ = hit.id;
            marker_press_pos_ = event->position();
            setCursor(Qt::ClosedHandCursor);
            emit markerActivated(hit.id);
            requestRepaint();
            event->accept();
            return;
        }
        if (hover_active_) {
            boxing_ = true;
            box_start_ = event->position();
            box_end_ = box_start_;
        }
        event->accept();
        return;
    }
    QCanvasPainterWidget::mousePressEvent(event);
}

void ChartWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && (marker_pressed_ || marker_dragging_)) {
        if (marker_dragging_) {
            applyMarkerDrag(event->position().x(), event->position().y());
        }
        marker_pressed_ = false;
        marker_dragging_ = false;
        drag_marker_id_ = 0;
        hover_pos_ = event->position();
        hover_active_ = plotContains(hover_pos_.x(), hover_pos_.y());
        updateMarkerHoverCursor();
        refreshHover();
        requestRepaint();
        event->accept();
        return;
    }
    if (boxing_ && event->button() == Qt::LeftButton) {
        boxing_ = false;
        if (rubberBandExceedsThreshold(box_start_.x(), box_start_.y(), box_end_.x(), box_end_.y())) {
            applyBoxZoom(box_start_.x(), box_start_.y(), box_end_.x(), box_end_.y());
        }
        refreshHover();
        updateMarkerHoverCursor();
        requestRepaint();
        event->accept();
        return;
    }
    if (panning_) {
        panning_ = false;
        updateMarkerHoverCursor();
        refreshHover();
        requestRepaint();
        event->accept();
        return;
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
    hover_marker_id_ = 0;
    if (!marker_dragging_ && !panning_) {
        unsetCursor();
    }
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
    if (event->key() == Qt::Key_Escape && boxing_) {
        cancelRubberBand();
        event->accept();
        return;
    }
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

void ChartWidget::seriesToHitPixels(const std::vector<ChartPoint> &series, bool right_y,
                                    std::vector<PixelPoint> *pixels, std::vector<char> *valid) const
{
    if (pixels == nullptr || valid == nullptr) {
        return;
    }
    pixels->clear();
    valid->clear();
    pixels->reserve(series.size());
    valid->reserve(series.size());
    for (const ChartPoint &point : series) {
        const bool ok = std::isfinite(point.x) && std::isfinite(point.y);
        valid->push_back(ok ? 1 : 0);
        pixels->push_back(ok ? (right_y ? viewport_.dataToPixelRightY(point.x, point.y)
                                       : viewport_.dataToPixel(point.x, point.y))
                             : PixelPoint{});
    }
}

std::vector<TraceHitPolyline> ChartWidget::traceHitPolylines() const
{
    std::vector<TraceHitPolyline> traces;
    const auto append = [&](TraceStyleSlot slot, const std::vector<ChartPoint> &series, bool right_y) {
        const TraceStyle &style = traceStyleForSlot(trace_styles_, slot);
        if (!traceStyleHasVisibleGeometry(style) || series.empty()) {
            return;
        }
        TraceHitPolyline poly;
        poly.slot = slot;
        poly.visible = true;
        poly.connected = style.connected && style.lineStyle != LineStyle::None;
        seriesToHitPixels(series, right_y, &poly.pixels, &poly.valid);
        traces.push_back(std::move(poly));
    };
    append(TraceStyleSlot::Reference, reference_series_, false);
    append(TraceStyleSlot::Primary, live_series_, false);
    return traces;
}

TraceContextHit ChartWidget::hitTestVisibleTrace(double pixel_x, double pixel_y) const
{
    const PlotRect plot = viewport_.plotRect();
    return hitTestVisibleTraces(traceHitPolylines(), pixel_x, pixel_y, kTraceContextHitRadiusPx, &plot);
}

bool ChartWidget::canMoveTraceToOppositeAxis(TraceStyleSlot slot) const
{
    static_cast<void>(slot);
    return false;
}

void ChartWidget::moveTraceToOppositeAxis(TraceStyleSlot slot)
{
    static_cast<void>(slot);
}

std::vector<TraceStyleListEntry> ChartWidget::hiddenTraceStyleEntries() const
{
    std::vector<TraceStyleListEntry> hidden;
    for (const TraceStyleListEntry &entry : traceStyleEntries()) {
        if (traceStyleForSlot(trace_styles_, entry.slot).hidden) {
            hidden.push_back(entry);
        }
    }
    return hidden;
}

QString ChartWidget::traceContextTitle(TraceStyleSlot slot) const
{
    for (const TraceStyleListEntry &entry : traceStyleEntries()) {
        if (entry.slot == slot) {
            return entry.name;
        }
    }
    switch (slot) {
    case TraceStyleSlot::Overlay:
        return QStringLiteral("Secondary / Overlay Trace");
    case TraceStyleSlot::Tertiary:
        return QStringLiteral("3rd Trace");
    case TraceStyleSlot::Reference:
        return QStringLiteral("Reference");
    case TraceStyleSlot::Primary:
        break;
    }
    return chartKindPlotTypeName(chart_kind_);
}

void ChartWidget::applyTraceQuickEditField(TraceStyleSlot slot, TraceQuickEditField field,
                                           const TraceStyle &patch)
{
    TraceStyle next = traceStyleForSlot(trace_styles_, slot);
    applyTraceQuickEdit(next, field, patch);
    next = sanitizeTraceStyle(next, traceStyleForSlot(trace_styles_, slot));
    if (next.markerUsesLineColor) {
        next.markerColor = next.lineColor;
    }
    setTraceStyleForSlot(trace_styles_, slot, next);
    refreshHover();
    requestRepaint();
    emit traceQuickEditRequested(static_cast<int>(slot), static_cast<int>(field), next);
}

void ChartWidget::previewTraceQuickEditField(TraceStyleSlot slot, TraceQuickEditField field,
                                             const TraceStyle &patch)
{
    TraceStyle next = traceStyleForSlot(trace_styles_, slot);
    applyTraceQuickEdit(next, field, patch);
    next = sanitizeTraceStyle(next, traceStyleForSlot(trace_styles_, slot));
    if (next.markerUsesLineColor) {
        next.markerColor = next.lineColor;
    }
    setTraceStyleForSlot(trace_styles_, slot, next);
    refreshHover();
    requestRepaint();
    emit traceQuickEditPreviewRequested(static_cast<int>(slot), static_cast<int>(field), next);
}

void ChartWidget::unhideTraceSlot(TraceStyleSlot slot)
{
    TraceStyle style = traceStyleForSlot(trace_styles_, slot);
    if (!style.hidden) {
        return;
    }
    style.hidden = false;
    applyTraceQuickEditField(slot, TraceQuickEditField::Hidden, style);
}

void ChartWidget::unhideAllHiddenTraces()
{
    const std::vector<TraceStyleListEntry> hidden = hiddenTraceStyleEntries();
    for (const TraceStyleListEntry &entry : hidden) {
        unhideTraceSlot(entry.slot);
    }
}

void ChartWidget::appendShowHiddenTraceActions(QMenu *menu)
{
    if (menu == nullptr) {
        return;
    }
    const std::vector<TraceStyleListEntry> hidden = hiddenTraceStyleEntries();
    if (hidden.empty()) {
        return;
    }
    if (hidden.size() == 1) {
        const TraceStyleListEntry entry = hidden.front();
        QAction *show = menu->addAction(QStringLiteral("Show %1").arg(entry.name));
        show->setObjectName(QStringLiteral("chartContextShowHiddenTrace"));
        show->setToolTip(QStringLiteral("Show the hidden %1 trace").arg(entry.name));
        connect(show, &QAction::triggered, this, [this, slot = entry.slot]() { unhideTraceSlot(slot); });
        return;
    }

    QMenu *submenu = menu->addMenu(QStringLiteral("Show Hidden Traces"));
    submenu->setObjectName(QStringLiteral("chartContextShowHiddenTraces"));
    submenu->menuAction()->setToolTip(QStringLiteral("Show traces that are currently hidden on this chart"));
    for (const TraceStyleListEntry &entry : hidden) {
        QAction *show = submenu->addAction(QStringLiteral("Show %1").arg(entry.name));
        show->setObjectName(QStringLiteral("chartContextShowHiddenTrace"));
        connect(show, &QAction::triggered, this, [this, slot = entry.slot]() { unhideTraceSlot(slot); });
    }
    submenu->addSeparator();
    QAction *show_all = submenu->addAction(QStringLiteral("Show All Hidden Traces"));
    show_all->setObjectName(QStringLiteral("chartContextShowAllHiddenTraces"));
    show_all->setToolTip(QStringLiteral("Show every hidden trace on this chart"));
    connect(show_all, &QAction::triggered, this, [this]() { unhideAllHiddenTraces(); });
}

void ChartWidget::closeContextMenus(QMenu *menu) const
{
    QMenu *current = menu;
    while (current != nullptr) {
        current->close();
        current = qobject_cast<QMenu *>(current->parentWidget());
    }
}

void ChartWidget::fillTraceContextMenu(QMenu *menu, TraceStyleSlot slot)
{
    if (menu == nullptr) {
        return;
    }
    menu->setObjectName(QStringLiteral("traceContextMenu"));
    const QString title = traceContextTitle(slot);
    QAction *header = menu->addAction(title);
    header->setObjectName(QStringLiteral("traceContextTitle"));
    header->setEnabled(false);
    QFont header_font = header->font();
    header_font.setBold(true);
    header->setFont(header_font);

    QAction *modify = menu->addAction(QStringLiteral("Modify %1…").arg(title));
    modify->setObjectName(QStringLiteral("traceContextModify"));
    connect(modify, &QAction::triggered, this, [this, slot]() {
        emit traceModifyRequested(static_cast<int>(slot));
    });

    QAction *hide = menu->addAction(QStringLiteral("Hide %1").arg(title));
    hide->setObjectName(QStringLiteral("traceContextHide"));
    connect(hide, &QAction::triggered, this, [this, slot]() {
        TraceStyle style = traceStyleForSlot(trace_styles_, slot);
        style.hidden = true;
        applyTraceQuickEditField(slot, TraceQuickEditField::Hidden, style);
    });

    if (canMoveTraceToOppositeAxis(slot)) {
        QAction *move_axis = menu->addAction(QStringLiteral("Move to Opposite Axis"));
        move_axis->setObjectName(QStringLiteral("traceContextMoveAxis"));
        connect(move_axis, &QAction::triggered, this, [this, slot]() { moveTraceToOppositeAxis(slot); });
    }

    menu->addSeparator();

    const TraceStyle current = traceStyleForSlot(trace_styles_, slot);
    const TraceDrawMode mode = traceDrawMode(current);

    QMenu *mode_menu = menu->addMenu(QStringLiteral("Mode"));
    mode_menu->setObjectName(QStringLiteral("traceContextMode"));
    auto *mode_group = new QActionGroup(mode_menu);
    mode_group->setExclusive(true);
    const TraceDrawMode modes[] = {TraceDrawMode::LinesBetweenPoints, TraceDrawMode::Dots,
                                   TraceDrawMode::Markers, TraceDrawMode::LinesAndMarkers};
    for (const TraceDrawMode choice : modes) {
        QAction *action = mode_menu->addAction(traceDrawModeName(choice));
        action->setCheckable(true);
        action->setChecked(choice == mode);
        mode_group->addAction(action);
        connect(action, &QAction::triggered, this, [this, slot, choice]() {
            applyTraceQuickEditField(slot, TraceQuickEditField::DrawMode,
                                     applyTraceDrawMode(traceStyleForSlot(trace_styles_, slot), choice));
        });
    }

    const bool lines_enabled =
        mode == TraceDrawMode::LinesBetweenPoints || mode == TraceDrawMode::LinesAndMarkers;
    QMenu *line_style_menu = menu->addMenu(QStringLiteral("Line Style"));
    line_style_menu->setObjectName(QStringLiteral("traceContextLineStyle"));
    line_style_menu->setEnabled(lines_enabled);
    auto *line_style_group = new QActionGroup(line_style_menu);
    line_style_group->setExclusive(true);
    const LineStyle line_styles[] = {LineStyle::Solid, LineStyle::Dashed, LineStyle::Dotted};
    for (const LineStyle line_style : line_styles) {
        QAction *action = line_style_menu->addAction(lineStyleName(line_style));
        action->setCheckable(true);
        action->setChecked(current.lineStyle == line_style);
        action->setEnabled(lines_enabled);
        line_style_group->addAction(action);
        connect(action, &QAction::triggered, this, [this, slot, line_style]() {
            TraceStyle style = traceStyleForSlot(trace_styles_, slot);
            style.lineStyle = line_style;
            applyTraceQuickEditField(slot, TraceQuickEditField::LineStyle, style);
        });
    }

    QMenu *line_size_menu = menu->addMenu(QStringLiteral("Line Size"));
    line_size_menu->setObjectName(QStringLiteral("traceContextLineSize"));
    line_size_menu->setEnabled(lines_enabled);
    auto *line_size_group = new QActionGroup(line_size_menu);
    line_size_group->setExclusive(true);
    const double line_sizes[] = {0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 5.0, 6.0};
    for (const double width : line_sizes) {
        QAction *action = line_size_menu->addAction(QStringLiteral("%1 px").arg(width, 0, 'f', 1));
        action->setCheckable(true);
        action->setChecked(std::abs(current.lineWidth - width) < 0.05);
        action->setEnabled(lines_enabled);
        line_size_group->addAction(action);
        connect(action, &QAction::triggered, this, [this, slot, width]() {
            TraceStyle style = traceStyleForSlot(trace_styles_, slot);
            style.lineWidth = width;
            applyTraceQuickEditField(slot, TraceQuickEditField::LineWidth, style);
        });
    }

    const bool markers_enabled =
        mode == TraceDrawMode::Markers || mode == TraceDrawMode::LinesAndMarkers;
    QMenu *markers_menu = menu->addMenu(QStringLiteral("Markers"));
    markers_menu->setObjectName(QStringLiteral("traceContextMarkers"));
    markers_menu->setEnabled(markers_enabled);
    auto *marker_group = new QActionGroup(markers_menu);
    marker_group->setExclusive(true);
    const PointMarkerShape marker_shapes[] = {
        PointMarkerShape::Circle,   PointMarkerShape::FilledCircle, PointMarkerShape::Square,
        PointMarkerShape::Triangle, PointMarkerShape::Cross,        PointMarkerShape::Diamond,
    };
    for (const PointMarkerShape shape : marker_shapes) {
        QAction *action = markers_menu->addAction(pointMarkerShapeUiName(shape));
        action->setCheckable(true);
        action->setChecked(current.markerShape == shape);
        action->setEnabled(markers_enabled);
        marker_group->addAction(action);
        connect(action, &QAction::triggered, this, [this, slot, shape]() {
            TraceStyle style = traceStyleForSlot(trace_styles_, slot);
            style.markerShape = shape;
            applyTraceQuickEditField(slot, TraceQuickEditField::MarkerShape, style);
        });
    }

    const bool marker_size_enabled = mode != TraceDrawMode::LinesBetweenPoints;
    QMenu *marker_size_menu = menu->addMenu(QStringLiteral("Marker Size"));
    marker_size_menu->setObjectName(QStringLiteral("traceContextMarkerSize"));
    marker_size_menu->setEnabled(marker_size_enabled);
    auto *marker_size_group = new QActionGroup(marker_size_menu);
    marker_size_group->setExclusive(true);
    const double marker_sizes[] = {0.5, 1.0, 2.0, 3.0, 5.0, 7.0, 9.0, 12.0};
    for (const double size : marker_sizes) {
        QAction *action = marker_size_menu->addAction(QStringLiteral("%1 px").arg(size, 0, 'f', 1));
        action->setCheckable(true);
        action->setChecked(std::abs(current.markerSize - size) < 0.05);
        action->setEnabled(marker_size_enabled);
        marker_size_group->addAction(action);
        connect(action, &QAction::triggered, this, [this, slot, size]() {
            TraceStyle style = traceStyleForSlot(trace_styles_, slot);
            style.markerSize = size;
            applyTraceQuickEditField(slot, TraceQuickEditField::MarkerSize, style);
        });
    }

    QMenu *color_menu = menu->addMenu(QStringLiteral("Color"));
    color_menu->setObjectName(QStringLiteral("traceContextColor"));
    for (const ColorPaletteId palette_id : colorPaletteIds()) {
        QMenu *palette_menu = color_menu->addMenu(colorPaletteName(palette_id));
        palette_menu->setObjectName(QStringLiteral("traceContextPalette_%1").arg(colorPaletteKey(palette_id)));
        auto *grid = new ColorPaletteGridWidget(palette_menu);
        grid->setColorPaletteId(palette_id);
        grid->setSelectedColor(current.lineColor);
        auto *widget_action = new QWidgetAction(palette_menu);
        widget_action->setDefaultWidget(grid);
        palette_menu->addAction(widget_action);
        connect(grid, &ColorPaletteGridWidget::colorClicked, this,
                [this, slot, menu](const QColor &color) {
                    TraceStyle style = traceStyleForSlot(trace_styles_, slot);
                    style.lineColor = color;
                    style.markerColor = color;
                    style.markerUsesLineColor = true;
                    applyTraceQuickEditField(slot, TraceQuickEditField::Color, style);
                    closeContextMenus(menu);
                });
    }
    color_menu->addSeparator();
    QAction *other = color_menu->addAction(QStringLiteral("Other…"));
    other->setObjectName(QStringLiteral("traceContextColorOther"));
    connect(other, &QAction::triggered, this, [this, slot]() {
        QPointer<ChartWidget> self(this);
        const TraceStyle original_style = traceStyleForSlot(trace_styles_, slot);
        const TraceDrawMode draw_mode = traceDrawMode(original_style);
        const bool marker_only =
            draw_mode == TraceDrawMode::Dots || draw_mode == TraceDrawMode::Markers;
        const QColor initial =
            marker_only ? original_style.resolvedMarkerColor() : original_style.lineColor;
        QWidget *host = window() != nullptr ? window() : this;
        auto *dialog = new GnomeColorPickerDialog(initial, host);
        QPointer<GnomeColorPickerDialog> picker(dialog);
        const auto restore_original = [self, slot, original_style]() {
            if (self.isNull()) {
                return;
            }
            self->previewTraceQuickEditField(slot, TraceQuickEditField::Color, original_style);
        };
        connect(dialog, &GnomeColorPickerDialog::colorPreviewChanged, dialog,
                [self, slot, original_style, initial](const QColor &color) {
                    if (self.isNull()) {
                        return;
                    }
                    if (color.rgb() == initial.rgb()) {
                        self->previewTraceQuickEditField(slot, TraceQuickEditField::Color,
                                                         original_style);
                        return;
                    }
                    TraceStyle next = original_style;
                    next.lineColor = color;
                    next.markerColor = color;
                    next.markerUsesLineColor = true;
                    self->previewTraceQuickEditField(slot, TraceQuickEditField::Color, next);
                });
        const int result = dialog->exec();
        if (self.isNull()) {
            if (!picker.isNull()) {
                delete picker.data();
            }
            return;
        }
        if (picker.isNull()) {
            restore_original();
            return;
        }
        if (result == QDialog::Accepted) {
            TraceStyle next = original_style;
            next.lineColor = picker->selectedColor();
            next.markerColor = next.lineColor;
            next.markerUsesLineColor = true;
            self->applyTraceQuickEditField(slot, TraceQuickEditField::Color, next);
            delete picker.data();
            return;
        }
        restore_original();
        delete picker.data();
    });
    enableMenuToolTips(menu);
}

void ChartWidget::contextMenuEvent(QContextMenuEvent *event)
{
    updateLayout();
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    const QPoint pos = event->pos();
    const TraceContextHit hit =
        plotContains(static_cast<double>(pos.x()), static_cast<double>(pos.y()))
            ? hitTestVisibleTrace(static_cast<double>(pos.x()), static_cast<double>(pos.y()))
            : TraceContextHit{};
    if (hit.valid) {
        fillTraceContextMenu(menu, hit.slot);
    } else {
        fillContextMenu(menu);
    }
    connect(menu, &QMenu::aboutToHide, this, &ChartWidget::refreshHoverFromCursor);
    menu->popup(event->globalPos());
    event->accept();
}

}  // namespace nanovna
