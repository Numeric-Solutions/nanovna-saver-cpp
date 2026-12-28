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

#include "core/Formatting.hpp"
#include "ui/charts/AxisTicks.hpp"
#include "ui/charts/ChartData.hpp"
#include "ui/charts/MarkerHit.hpp"
#include "ui/charts/MarkerModel.hpp"
#include "ui/charts/MarkerStyle.hpp"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCanvasPainter>
#include <QEnterEvent>
#include <QEvent>
#include <QFont>
#include <QMenu>
#include <QMouseEvent>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

namespace nanovna {
namespace {

QFont axisLabelFont(double point_size)
{
    QFont font(QStringLiteral("Sans Serif"));
    font.setPointSizeF(point_size);
    return font;
}

double seriesValueAt(const std::vector<ChartPoint> &series, int index)
{
    if (index < 0 || static_cast<std::size_t>(index) >= series.size()) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    return series[static_cast<std::size_t>(index)].y;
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

bool FrequencyChart::hasRightYAxis() const noexcept
{
    return resolved_axis_ == ResolvedOverlayAxis::RightY && overlayDataAvailable();
}

void FrequencyChart::setOverlaySettings(const PaneOverlaySettings &settings)
{
    const PaneOverlaySettings next = sanitizePaneOverlaySettings(settings);
    const bool signal_changed = next.signal != overlay_.signal;
    overlay_ = next;
    if (signal_changed) {
        viewport_.setAutoRangeRightY(true);
    }
    rebuildSeries();
    refreshHover();
    requestRepaint();
    emit overlaySettingsChanged();
}

void FrequencyChart::setOverlaySignal(OverlaySignal signal)
{
    PaneOverlaySettings next = overlay_;
    next.signal = signal;
    setOverlaySettings(next);
}

void FrequencyChart::setOverlayAxis(OverlayAxis axis)
{
    PaneOverlaySettings next = overlay_;
    next.axis = axis;
    setOverlaySettings(next);
}

QString FrequencyChart::overlayUnitLabel() const
{
    if (overlay_.signal == OverlaySignal::None) {
        return {};
    }
    return signalUnitLabel(overlaySignalUnit(overlay_.signal, overlayUnitContext()));
}

void FrequencyChart::rebuildSeries()
{
    ChartWidget::rebuildSeries();
    autoRangeFromSeries();
    finalizeFrequencySeries();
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

bool FrequencyChart::markerSlotVisible(MarkerTraceSlot slot) const
{
    switch (slot) {
    case MarkerTraceSlot::Primary:
        return !trace_styles_.primary.hidden && !live_series_.empty();
    case MarkerTraceSlot::Secondary:
        if (usesSecondaryLeftTrace()) {
            return !trace_styles_.overlay.hidden && !secondary_series_.empty();
        }
        return overlayDataAvailable() && !overlayDrawStyle().hidden;
    case MarkerTraceSlot::Tertiary:
        return usesSecondaryLeftTrace() && overlayDataAvailable() && !trace_styles_.tertiary.hidden;
    }
    return false;
}

TraceStyle FrequencyChart::markerSlotTraceStyle(MarkerTraceSlot slot) const
{
    switch (sanitizeMarkerTraceSlot(slot)) {
    case MarkerTraceSlot::Secondary:
        if (usesSecondaryLeftTrace()) {
            return trace_styles_.overlay;
        }
        return overlayDrawStyle();
    case MarkerTraceSlot::Tertiary:
        return trace_styles_.tertiary;
    case MarkerTraceSlot::Primary:
        break;
    }
    return trace_styles_.primary;
}

PixelPoint FrequencyChart::markerAnchorPixel(const ChartMarker &marker) const
{
    const MarkerTraceSlot slot =
        resolveVisibleMarkerSlot(marker.trace_slot, markerSlotVisible(MarkerTraceSlot::Primary),
                                 markerSlotVisible(MarkerTraceSlot::Secondary),
                                 markerSlotVisible(MarkerTraceSlot::Tertiary));
    const std::vector<ChartPoint> *series = &live_series_;
    bool right_y = false;
    if (slot == MarkerTraceSlot::Secondary) {
        if (usesSecondaryLeftTrace()) {
            series = &secondary_series_;
        } else {
            series = &overlay_series_;
            right_y = resolved_axis_ == ResolvedOverlayAxis::RightY;
        }
    } else if (slot == MarkerTraceSlot::Tertiary) {
        series = &overlay_series_;
        right_y = resolved_axis_ == ResolvedOverlayAxis::RightY;
    }
    if (series->empty() || live_.empty()) {
        return {};
    }
    const int index = MarkerModel::nearestIndex(live_, marker.freq_hz);
    if (index < 0 || static_cast<std::size_t>(index) >= series->size()) {
        return PixelPoint{std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN()};
    }
    const ChartPoint &point = (*series)[static_cast<std::size_t>(index)];
    if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
        return PixelPoint{std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN()};
    }
    return right_y ? viewport_.dataToPixelRightY(point.x, point.y) : viewport_.dataToPixel(point.x, point.y);
}

MarkerTraceSlot FrequencyChart::nearestMarkerTraceSlot(std::int64_t freq_hz, double pixel_x, double pixel_y,
                                                       MarkerTraceSlot current) const
{
    static_cast<void>(pixel_x);
    std::vector<TraceSlotSample> traces;
    const auto add_slot = [&](MarkerTraceSlot slot) {
        TraceSlotSample sample;
        sample.slot = slot;
        sample.visible = markerSlotVisible(slot);
        if (!sample.visible || live_.empty()) {
            traces.push_back(sample);
            return;
        }
        ChartMarker probe;
        probe.freq_hz = freq_hz;
        probe.trace_slot = slot;
        probe.visible = true;
        const PixelPoint pixel = markerAnchorPixel(probe);
        sample.pixel_y = pixel.y;
        traces.push_back(sample);
    };
    add_slot(MarkerTraceSlot::Primary);
    add_slot(MarkerTraceSlot::Secondary);
    add_slot(MarkerTraceSlot::Tertiary);
    if (visibleMarkerSlotCount() < 2) {
        return sanitizeMarkerTraceSlot(current);
    }
    return nearestTraceSlot(traces, pixel_y, current);
}

bool FrequencyChart::supportsFrequencyOverlay() const
{
    return chartKindSupportsFrequencyOverlay(chart_kind_);
}

SignalUnit FrequencyChart::primarySignalUnit() const
{
    return SignalUnit::Decibel;
}

OverlayUnitContext FrequencyChart::overlayUnitContext() const
{
    return OverlayUnitContext{};
}

QString FrequencyChart::primaryLegendName() const
{
    return chartKindPlotTypeName(chart_kind_);
}

QString FrequencyChart::secondaryLegendName() const
{
    if (overlay_.signal != OverlaySignal::None) {
        return overlaySignalName(overlay_.signal);
    }
    return {};
}

bool FrequencyChart::usesSecondaryLeftTrace() const
{
    return false;
}

void FrequencyChart::adjustAutoLeftYBounds(double &y_min, double &y_max) const
{
    static_cast<void>(y_min);
    static_cast<void>(y_max);
}

bool FrequencyChart::overlayDataAvailable() const
{
    if (!supportsFrequencyOverlay() || overlay_.signal == OverlaySignal::None) {
        return false;
    }
    return !overlay_series_.empty();
}

void FrequencyChart::resetRangeForUnitChange()
{
    viewport_.resetForUnitChange();
}

void FrequencyChart::finishUnitChange()
{
    refreshHover();
    requestRepaint();
    emit viewportChanged();
    emit axisContextChanged();
}

void FrequencyChart::rebuildOverlaySeries()
{
    overlay_series_.clear();
    overlay_reference_series_.clear();
    resolved_axis_ = ResolvedOverlayAxis::None;
    if (!supportsFrequencyOverlay() || overlay_.signal == OverlaySignal::None) {
        return;
    }
    const OverlayUnitContext context = overlayUnitContext();
    std::vector<Datapoint> live_s11 = live_s11_;
    std::vector<Datapoint> live_s21 = live_s21_;
    std::vector<Datapoint> ref_s11 = reference_s11_;
    std::vector<Datapoint> ref_s21 = reference_s21_;
    if (live_s11.empty() && !chartKindUsesS21(chart_kind_)) {
        live_s11 = live_;
    }
    if (live_s21.empty() && chartKindUsesS21(chart_kind_)) {
        live_s21 = live_;
    }
    if (ref_s11.empty() && !chartKindUsesS21(chart_kind_)) {
        ref_s11 = reference_;
    }
    if (ref_s21.empty() && chartKindUsesS21(chart_kind_)) {
        ref_s21 = reference_;
    }
    overlay_series_ = overlaySignalSeries(overlay_.signal, live_s11, live_s21, context);
    overlay_reference_series_ = overlaySignalSeries(overlay_.signal, ref_s11, ref_s21, context);
    if (overlay_series_.empty()) {
        return;
    }
    resolved_axis_ =
        resolveOverlayAxis(primarySignalUnit(), overlay_.signal, overlay_.axis, context);
}

void FrequencyChart::applyFreshAutoBounds()
{
    if (!live_series_.empty() && !usesSecondaryLeftTrace() && !overlayDataAvailable()) {
        return;
    }
    std::vector<ChartPoint> left = live_series_;
    left.insert(left.end(), reference_series_.begin(), reference_series_.end());
    if (usesSecondaryLeftTrace()) {
        left.insert(left.end(), secondary_series_.begin(), secondary_series_.end());
        left.insert(left.end(), secondary_reference_series_.begin(), secondary_reference_series_.end());
    }
    if (overlayDataAvailable() && resolved_axis_ == ResolvedOverlayAxis::LeftY) {
        left.insert(left.end(), overlay_series_.begin(), overlay_series_.end());
        left.insert(left.end(), overlay_reference_series_.begin(), overlay_reference_series_.end());
    }

    std::vector<ChartPoint> x_source = left;
    if (x_source.empty() && overlayDataAvailable()) {
        x_source = overlay_series_;
        x_source.insert(x_source.end(), overlay_reference_series_.begin(), overlay_reference_series_.end());
    }

    if (!x_source.empty() && (viewport_.autoRangeX() || viewport_.autoRangeY())) {
        DataBounds bounds = seriesBounds(x_source, 0.05, minimumYSpan());
        DataBounds home = viewport_.homeBounds();
        if (viewport_.autoRangeX()) {
            home.x_min = bounds.x_min;
            home.x_max = bounds.x_max;
        }
        if (viewport_.autoRangeY() && !left.empty()) {
            home.y_min = bounds.y_min;
            home.y_max = bounds.y_max;
            adjustAutoLeftYBounds(home.y_min, home.y_max);
        }
        viewport_.setHomeBounds(home);
    }

    if (overlayDataAvailable() && resolved_axis_ == ResolvedOverlayAxis::RightY) {
        std::vector<ChartPoint> right = overlay_series_;
        right.insert(right.end(), overlay_reference_series_.begin(), overlay_reference_series_.end());
        const double min_span = overlayMinimumYSpan(overlay_.signal, overlayUnitContext());
        const DataBounds bounds = seriesBounds(right, 0.05, min_span);
        viewport_.setRightYHome(bounds.y_min, bounds.y_max);
    }
}

void FrequencyChart::applyOverlayAutoRange()
{
    applyFreshAutoBounds();
}

void FrequencyChart::finalizeFrequencySeries()
{
    rebuildOverlaySeries();
    applyOverlayAutoRange();
    updateLayout();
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
        viewport_.setHomeBounds(bounds);
    }
}

void FrequencyChart::updateLayout()
{
    const double font = axis_style_.axisFontSizePt;
    left_margin_ = std::max(82.0, 22.0 + font * 6.0);
    right_margin_ = hasRightYAxis() ? std::max(82.0, 22.0 + font * 6.0) : 16.0;
    top_margin_ = std::max(42.0, 22.0 + font * 2.0);
    if (hasRightYAxis() || usesSecondaryLeftTrace()
        || (overlayDataAvailable() && resolved_axis_ == ResolvedOverlayAxis::LeftY)) {
        top_margin_ = std::max(top_margin_, 56.0);
    }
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
    drawLegend(painter);
    drawReferenceLines(painter);

    const PlotRect plot = viewport_.plotRect();
    painter->save();
    painter->setClipRect(plot.x, plot.y, plot.width, plot.height);
    drawStyledTrace(painter, reference_series_, trace_styles_.reference);
    drawStyledTrace(painter, live_series_, trace_styles_.primary);
    if (usesSecondaryLeftTrace()) {
        drawStyledTrace(painter, secondary_reference_series_, trace_styles_.reference);
        drawStyledTrace(painter, secondary_series_, trace_styles_.overlay);
    }
    drawOverlayTraces(painter);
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

TraceStyle FrequencyChart::resolvedOverlayStyle() const
{
    return overlayDrawStyle();
}

TraceStyle FrequencyChart::overlayDrawStyle() const
{
    if (usesSecondaryLeftTrace() && overlayDataAvailable()) {
        return trace_styles_.tertiary;
    }
    return trace_styles_.overlay;
}

std::vector<TraceStyleListEntry> FrequencyChart::traceStyleEntries() const
{
    std::vector<TraceStyleListEntry> entries;
    const bool secondary = usesSecondaryLeftTrace();
    const bool overlay = overlayDataAvailable();
    const bool axis_tags = secondary || overlay;
    const bool right_y = hasRightYAxis();

    QString primary_name;
    QString secondary_name;
    if (secondary) {
        const bool s21 = chart_kind_ == ChartKind::RealImagS21;
        primary_name = s21 ? QStringLiteral("S21 Real") : QStringLiteral("S11 Real");
        secondary_name = s21 ? QStringLiteral("S21 Imag") : QStringLiteral("S11 Imag");
    } else {
        primary_name = primaryLegendName();
    }
    if (axis_tags) {
        primary_name += QStringLiteral(" (Left Y)");
        if (secondary) {
            secondary_name += QStringLiteral(" (Left Y)");
        }
    }

    entries.push_back({primary_name, TraceStyleSlot::Primary});
    if (secondary) {
        entries.push_back({secondary_name, TraceStyleSlot::Overlay});
    }
    if (overlay) {
        QString overlay_name = overlaySignalName(overlay_.signal);
        overlay_name += right_y ? QStringLiteral(" (Right Y)") : QStringLiteral(" (Left Y)");
        entries.push_back(
            {overlay_name, secondary ? TraceStyleSlot::Tertiary : TraceStyleSlot::Overlay});
    }
    if (hasReferenceSweep()) {
        entries.push_back({QStringLiteral("Reference"), TraceStyleSlot::Reference});
    }
    return entries;
}

void FrequencyChart::drawOverlayTraces(QCanvasPainter *painter) const
{
    if (!overlayDataAvailable()) {
        return;
    }
    const TraceStyle overlay_style = overlayDrawStyle();
    if (resolved_axis_ == ResolvedOverlayAxis::RightY) {
        drawStyledTraceRightY(painter, overlay_reference_series_, trace_styles_.reference);
        drawStyledTraceRightY(painter, overlay_series_, overlay_style);
        return;
    }
    drawStyledTrace(painter, overlay_reference_series_, trace_styles_.reference);
    drawStyledTrace(painter, overlay_series_, overlay_style);
}

void FrequencyChart::drawLegend(QCanvasPainter *painter) const
{
    const bool show_overlay = overlayDataAvailable();
    const bool show_secondary = usesSecondaryLeftTrace();
    if (!show_overlay && !show_secondary) {
        return;
    }
    const PlotRect plot = viewport_.plotRect();
    const bool right_y = hasRightYAxis();
    QString primary = primaryLegendName();
    if (right_y) {
        primary += QStringLiteral(" (L)");
    }
    painter->setFont(axisLabelFont(std::max(8.0, axis_style_.axisFontSizePt - 1.0)));
    painter->setTextAlign(QCanvasPainter::TextAlign::Left);
    painter->setTextBaseline(QCanvasPainter::TextBaseline::Middle);
    const double chip_h = 16.0;
    const double y = 22.0;
    double x = plot.x + plot.width - 8.0;
    const auto draw_chip = [&](const QString &label, const QColor &color) {
        const QRectF box = painter->textBoundingBox(label, 0.0, 0.0);
        const double w = std::max(36.0, box.width() + 18.0);
        x -= w;
        painter->setFillStyle(color);
        painter->fillRect(x, y, 10.0, 4.0);
        painter->setFillStyle(theme_.text);
        painter->fillText(label, x + 14.0, y + chip_h * 0.25);
        x -= 10.0;
    };
    if (show_overlay && !overlayDrawStyle().hidden) {
        QString overlay_label = overlaySignalName(overlay_.signal);
        if (right_y) {
            overlay_label += QStringLiteral(" (R)");
        } else {
            overlay_label += QStringLiteral(" (L)");
        }
        draw_chip(overlay_label, overlayDrawStyle().lineColor);
    }
    if (show_secondary && !trace_styles_.overlay.hidden) {
        QString secondary = secondaryLegendName();
        if (right_y) {
            secondary += QStringLiteral(" (L)");
        }
        draw_chip(secondary, trace_styles_.overlay.lineColor);
    }
    if (!trace_styles_.primary.hidden) {
        draw_chip(primary, trace_styles_.primary.lineColor);
    }
}

HoverHit FrequencyChart::snapSeries(const std::vector<ChartPoint> &series, bool right_y, double pixel_x,
                                    double pixel_y) const
{
    HoverHit hit;
    double best = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < series.size(); ++i) {
        if (!std::isfinite(series[i].x) || !std::isfinite(series[i].y)) {
            continue;
        }
        const PixelPoint pixel = right_y ? viewport_.dataToPixelRightY(series[i].x, series[i].y)
                                         : viewport_.dataToPixel(series[i].x, series[i].y);
        if (!std::isfinite(pixel.x) || !std::isfinite(pixel.y) || !viewport_.containsPixel(pixel.x, pixel.y)) {
            continue;
        }
        const double dist = std::hypot(pixel.x - pixel_x, pixel.y - pixel_y);
        if (dist < best) {
            best = dist;
            hit.valid = true;
            hit.index = static_cast<int>(i);
            hit.x = series[i].x;
            hit.y = series[i].y;
            hit.pixel_distance = dist;
            hit.pixel_x = pixel.x;
            hit.pixel_y = pixel.y;
            hit.freq_hz = series[i].freq_hz;
            if (i < live_.size()) {
                hit.point = live_[i];
            }
        }
    }
    if (!hit.valid || !std::isfinite(hit.pixel_distance) || hit.pixel_distance > kTraceSnapThresholdPx) {
        return {};
    }
    return hit;
}

HoverHit FrequencyChart::hitTest(double pixel_x, double pixel_y) const
{
    HoverHit best;
    if (!trace_styles_.primary.hidden) {
        best = snapSeries(live_series_, false, pixel_x, pixel_y);
    }
    const auto consider = [&](const HoverHit &candidate) {
        if (candidate.valid && (!best.valid || candidate.pixel_distance < best.pixel_distance)) {
            best = candidate;
        }
    };
    if (usesSecondaryLeftTrace() && !trace_styles_.overlay.hidden) {
        consider(snapSeries(secondary_series_, false, pixel_x, pixel_y));
    }
    if (overlayDataAvailable() && !overlayDrawStyle().hidden) {
        consider(snapSeries(overlay_series_, resolved_axis_ == ResolvedOverlayAxis::RightY, pixel_x, pixel_y));
    }
    if (best.valid) {
        best.text = formatOverlayReadout(best);
    }
    return best;
}

QString FrequencyChart::formatOverlayReadout(const HoverHit &hit) const
{
    QString text = formatFrequencySpace(static_cast<double>(hit.freq_hz));
    if (!trace_styles_.primary.hidden) {
        const double primary_y = seriesValueAt(live_series_, hit.index);
        text += QStringLiteral("  ");
        text += primaryLegendName();
        text += QLatin1Char(' ');
        if (std::isfinite(primary_y)) {
            text += formatYAxis(primary_y, y_axis_title_);
        } else {
            text += QStringLiteral("—");
        }
    }
    if (usesSecondaryLeftTrace() && !trace_styles_.overlay.hidden) {
        const double secondary_y = seriesValueAt(secondary_series_, hit.index);
        text += QStringLiteral("  ");
        text += secondaryLegendName();
        text += QLatin1Char(' ');
        if (std::isfinite(secondary_y)) {
            text += formatYAxis(secondary_y, y_axis_title_);
        } else {
            text += QStringLiteral("—");
        }
    }
    if (overlayDataAvailable() && !overlayDrawStyle().hidden) {
        const double overlay_y = seriesValueAt(overlay_series_, hit.index);
        text += QStringLiteral("  ");
        text += overlaySignalName(overlay_.signal);
        text += QLatin1Char(' ');
        if (std::isfinite(overlay_y)) {
            text += formatYAxis(overlay_y, overlayUnitLabel());
        } else {
            text += QStringLiteral("—");
        }
    }
    return text;
}

std::vector<TraceHitPolyline> FrequencyChart::traceHitPolylines() const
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
    if (usesSecondaryLeftTrace()) {
        append(TraceStyleSlot::Reference, secondary_reference_series_, false);
        append(TraceStyleSlot::Overlay, secondary_series_, false);
    }
    if (overlayDataAvailable()) {
        const bool right_y = resolved_axis_ == ResolvedOverlayAxis::RightY;
        const TraceStyleSlot overlay_slot =
            usesSecondaryLeftTrace() ? TraceStyleSlot::Tertiary : TraceStyleSlot::Overlay;
        append(TraceStyleSlot::Reference, overlay_reference_series_, right_y);
        append(overlay_slot, overlay_series_, right_y);
    }
    return traces;
}

bool FrequencyChart::canMoveTraceToOppositeAxis(TraceStyleSlot slot) const
{
    if (!overlayDataAvailable()) {
        return false;
    }
    const TraceStyleSlot overlay_slot =
        usesSecondaryLeftTrace() ? TraceStyleSlot::Tertiary : TraceStyleSlot::Overlay;
    return slot == overlay_slot;
}

void FrequencyChart::moveTraceToOppositeAxis(TraceStyleSlot slot)
{
    if (!canMoveTraceToOppositeAxis(slot)) {
        return;
    }
    setOverlayAxis(hasRightYAxis() ? OverlayAxis::LeftY : OverlayAxis::RightY);
}

void FrequencyChart::applyZoomAround(double pixel_x, double pixel_y, double factor)
{
    ChartWidget::applyZoomAround(pixel_x, pixel_y, factor);
    if (hasRightYAxis()) {
        viewport_.zoomRightYAroundPixel(pixel_y, factor);
        emit viewportChanged();
    }
}

void FrequencyChart::applyPan(double delta_x, double delta_y)
{
    ChartWidget::applyPan(delta_x, delta_y);
    if (hasRightYAxis()) {
        viewport_.panRightYPixels(delta_y);
        emit viewportChanged();
    }
}

void FrequencyChart::applyBoxZoom(double x1, double y1, double x2, double y2)
{
    ChartWidget::applyBoxZoom(x1, y1, x2, y2);
    if (hasRightYAxis()) {
        viewport_.zoomRightYToBox(y1, y2);
        emit viewportChanged();
    }
}

void FrequencyChart::populateContextMenu(QMenu *menu)
{
    ChartWidget::populateContextMenu(menu);
    QAction *axis = menu->addAction(QStringLiteral("Axis Settings…"));
    axis->setToolTip(QStringLiteral("Edit axis ranges, gridlines, minor ticks, and axis font size"));
    connect(axis, &QAction::triggered, this, [this]() { emit axisSettingsRequested(-1); });
    if (!supportsFrequencyOverlay()) {
        return;
    }

    QMenu *overlay_menu = menu->addMenu(QStringLiteral("Overlay Signal"));
    auto *signal_group = new QActionGroup(overlay_menu);
    signal_group->setExclusive(true);
    for (const OverlaySignal signal : allOverlaySignals()) {
        QAction *action = overlay_menu->addAction(overlaySignalName(signal));
        action->setCheckable(true);
        action->setChecked(signal == overlay_.signal);
        signal_group->addAction(action);
        connect(action, &QAction::triggered, this, [this, signal]() { setOverlaySignal(signal); });
    }

    QMenu *axis_menu = menu->addMenu(QStringLiteral("Overlay Axis"));
    auto *axis_group = new QActionGroup(axis_menu);
    axis_group->setExclusive(true);
    const OverlayAxis axes[] = {OverlayAxis::AutoMatchUnits, OverlayAxis::LeftY, OverlayAxis::RightY};
    for (const OverlayAxis axis_choice : axes) {
        QAction *action = axis_menu->addAction(overlayAxisName(axis_choice));
        action->setCheckable(true);
        action->setChecked(axis_choice == overlay_.axis);
        axis_group->addAction(action);
        connect(action, &QAction::triggered, this, [this, axis_choice]() { setOverlayAxis(axis_choice); });
    }
}

AxisRegion FrequencyChart::axisRegionAt(double pixel_x, double pixel_y) const
{
    const PlotRect plot = viewport_.plotRect();
    return hitTestAxisRegion(pixel_x, pixel_y, plot.x, plot.y, plot.width, plot.height,
                             static_cast<double>(width()), static_cast<double>(height()), hasRightYAxis());
}

void FrequencyChart::updateAxisCursor(AxisRegion region, bool dragging)
{
    switch (region) {
    case AxisRegion::XAxisMiddle:
    case AxisRegion::YAxisMiddle:
    case AxisRegion::YRightAxisMiddle:
        setCursor(dragging ? Qt::ClosedHandCursor : Qt::OpenHandCursor);
        break;
    case AxisRegion::XAxisLower:
    case AxisRegion::XAxisUpper:
        setCursor(Qt::SizeHorCursor);
        break;
    case AxisRegion::YAxisLower:
    case AxisRegion::YAxisUpper:
    case AxisRegion::YRightAxisLower:
    case AxisRegion::YRightAxisUpper:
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
        viewport_.setXBounds(next.min, next.max);
        emit viewportChanged();
    } else if (axisRegionIsYLeft(drag_axis_region_)) {
        const double delta = axis_drag_start_.y() - pixel_y;
        const AxisLimits next =
            applyAxisZoneDrag(axis_drag_start_range_.yMin, axis_drag_start_range_.yMax, zone, delta,
                              plot.height);
        viewport_.setYBounds(next.min, next.max);
        emit viewportChanged();
    } else if (axisRegionIsYRight(drag_axis_region_)) {
        const double delta = axis_drag_start_.y() - pixel_y;
        const AxisLimits next = applyAxisZoneDrag(axis_drag_start_range_.rightYMin,
                                                  axis_drag_start_range_.rightYMax, zone, delta,
                                                  plot.height);
        viewport_.setRightYBounds(next.min, next.max);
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
    viewport_.setAutoRangeRightY(axis_drag_start_range_.autoRangeRightY);
    if (!axis_drag_start_range_.autoRangeRightY) {
        viewport_.setRightYBounds(axis_drag_start_range_.rightYMin, axis_drag_start_range_.rightYMax);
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

    if (panning_ || boxing_ || markerDragging()) {
        hover_axis_region_ = AxisRegion::None;
        ChartWidget::mouseMoveEvent(event);
        return;
    }

    hover_axis_region_ = axisRegionAt(pos.x(), pos.y());
    ChartWidget::mouseMoveEvent(event);
    if (hover_axis_region_ != AxisRegion::None) {
        updateAxisCursor(hover_axis_region_, false);
    } else if (!plotContains(pos.x(), pos.y()) && !hoveredFrequencyMarker().valid) {
        unsetCursor();
    }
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
            int axis = 1;
            if (axisRegionIsX(region)) {
                axis = 0;
            } else if (axisRegionIsYRight(region)) {
                axis = 2;
            }
            emit axisSettingsRequested(axis);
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

    if (hasRightYAxis()) {
        const double right_min = viewport_.rightYMin();
        const double right_max = viewport_.rightYMax();
        const auto ryticks = generateNiceTicks(right_min, right_max, y_ticks, TickKind::Linear);
        const auto ryminor =
            generateMinorTicks(right_min, right_max, ryticks, axis_style_.minorTicksPerMajor,
                               niceTickStep(right_min, right_max, y_ticks));
        for (const AxisTick &tick : ryticks) {
            const PixelPoint pixel = viewport_.dataToPixelRightY(bounds.x_min, tick.value);
            painter->setStrokeStyle(theme_.axis);
            painter->beginPath();
            painter->moveTo(plot.x + plot.width, pixel.y);
            painter->lineTo(plot.x + plot.width + 5.0, pixel.y);
            painter->stroke();
            painter->setFillStyle(theme_.text);
            painter->setTextAlign(QCanvasPainter::TextAlign::Left);
            painter->setTextBaseline(QCanvasPainter::TextBaseline::Middle);
            painter->fillText(tick.label, plot.x + plot.width + 6.0, pixel.y);
        }
        if (axis_style_.showMinorTicksY) {
            painter->setStrokeStyle(theme_.axis);
            painter->setLineWidth(1.0);
            for (const double value : ryminor) {
                const PixelPoint pixel = viewport_.dataToPixelRightY(bounds.x_min, value);
                painter->beginPath();
                painter->moveTo(plot.x + plot.width, pixel.y);
                painter->lineTo(plot.x + plot.width + 3.0, pixel.y);
                painter->stroke();
            }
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
    case AxisRegion::YRightAxisUpper:
        painter->fillRect(plot.x + plot.width, plot.y, 4.0, third_h);
        break;
    case AxisRegion::YRightAxisMiddle:
        painter->fillRect(plot.x + plot.width, plot.y + third_h, 4.0, third_h);
        break;
    case AxisRegion::YRightAxisLower:
        painter->fillRect(plot.x + plot.width, plot.y + 2.0 * third_h, 4.0, third_h);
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
    if (!y_axis_title_.isEmpty()) {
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
    if (hasRightYAxis()) {
        const QString right_title = overlayUnitLabel();
        if (!right_title.isEmpty()) {
            const double label_x =
                static_cast<double>(width()) - std::max(12.0, axis_style_.axisFontSizePt + 4.0);
            const double label_y = plot.y + plot.height * 0.5;
            painter->save();
            painter->translate(label_x, label_y);
            painter->rotate(std::numbers::pi / 2.0);
            painter->setTextAlign(QCanvasPainter::TextAlign::Center);
            painter->setTextBaseline(QCanvasPainter::TextBaseline::Middle);
            painter->fillText(right_title, 0.0, 0.0);
            painter->restore();
        }
    }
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
