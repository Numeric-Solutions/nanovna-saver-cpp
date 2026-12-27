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

#include "ui/charts/SmithChart.hpp"

#include "ui/charts/MarkerHit.hpp"
#include "ui/charts/MarkerModel.hpp"
#include "ui/charts/OverlaySignal.hpp"
#include "ui/charts/TraceHit.hpp"

#include "core/Formatting.hpp"

#include <QAction>
#include <QActionGroup>
#include <QCanvasPainter>
#include <QFont>
#include <QMenu>
#include <QRectF>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace nanovna {

SmithChart::SmithChart(QWidget *parent)
    : ChartWidget(parent)
{
    left_margin_ = 16.0;
    right_margin_ = 16.0;
    top_margin_ = 28.0;
    bottom_margin_ = 16.0;
}

void SmithChart::setGridMode(SmithGridMode mode)
{
    grid_mode_ = mode;
    requestRepaint();
}

void SmithChart::setOverlayS21(bool enabled)
{
    overlay_s21_ = enabled;
    stored_overlay_.smith_overlay_s21 = enabled;
    refreshHover();
    requestRepaint();
    emit overlaySettingsChanged();
}

PaneOverlaySettings SmithChart::overlaySettings() const
{
    PaneOverlaySettings settings = stored_overlay_;
    settings.smith_overlay_s21 = overlay_s21_;
    return settings;
}

void SmithChart::setOverlaySettings(const PaneOverlaySettings &settings)
{
    stored_overlay_ = sanitizePaneOverlaySettings(settings);
    overlay_s21_ = stored_overlay_.smith_overlay_s21;
    refreshHover();
    requestRepaint();
    emit overlaySettingsChanged();
}

void SmithChart::toggleUnits()
{
    switch (grid_mode_) {
    case SmithGridMode::Impedance:
        setGridMode(SmithGridMode::Both);
        break;
    case SmithGridMode::Both:
        setGridMode(SmithGridMode::Admittance);
        break;
    case SmithGridMode::Admittance:
        setGridMode(SmithGridMode::Impedance);
        break;
    }
}

void SmithChart::resetZoom()
{
    smithReset(&view_);
    ChartWidget::resetZoom();
}

QString SmithChart::chartTitle() const
{
    return QStringLiteral("Smith Chart");
}

std::vector<TraceStyleListEntry> SmithChart::traceStyleEntries() const
{
    std::vector<TraceStyleListEntry> entries;
    entries.push_back({QStringLiteral("S11"), TraceStyleSlot::Primary});
    if (overlay_s21_ && !live_s21_.empty()) {
        entries.push_back({QStringLiteral("S21"), TraceStyleSlot::Overlay});
    }
    entries.push_back({QStringLiteral("Reference"), TraceStyleSlot::Reference});
    return entries;
}

void SmithChart::updateLayout()
{
    ChartWidget::updateLayout();
    const PlotRect plot = viewport_.plotRect();
    view_.center_x = plot.x + plot.width * 0.5;
    view_.center_y = plot.y + plot.height * 0.5;
    view_.radius_px = 0.46 * std::min(plot.width, plot.height);
}

void SmithChart::paintChart(QCanvasPainter *painter)
{
    drawBackground(painter);
    painter->setFillStyle(theme_.text);
    painter->setFont(QFont(QStringLiteral("Sans Serif"), 10));
    painter->setTextAlign(QCanvasPainter::TextAlign::Left);
    painter->setTextBaseline(QCanvasPainter::TextBaseline::Top);
    painter->fillText(chartTitle(), 8.0, 6.0);
    drawLegend(painter);

    const PlotRect plot = viewport_.plotRect();
    painter->save();
    painter->setClipRect(plot.x, plot.y, plot.width, plot.height);
    drawGrid(painter);
    drawGammaTrace(painter, reference_, trace_styles_.reference);
    drawGammaTrace(painter, live_, trace_styles_.primary);
    if (overlay_s21_ && !live_s21_.empty()) {
        drawGammaTrace(painter, reference_s21_, trace_styles_.reference);
        drawGammaTrace(painter, live_s21_, trace_styles_.overlay);
    }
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

HoverHit SmithChart::hitTest(double pixel_x, double pixel_y) const
{
    const std::vector<Datapoint> &s11 = !live_s11_.empty() ? live_s11_ : live_;
    HoverHit s11_hit;
    if (!trace_styles_.primary.hidden) {
        s11_hit = snapSmithTrace(s11, view_, pixel_x, pixel_y);
        if (s11_hit.valid && !viewport_.containsPixel(s11_hit.pixel_x, s11_hit.pixel_y)) {
            s11_hit = {};
        }
    }
    HoverHit s21_hit;
    if (overlay_s21_ && !live_s21_.empty() && !trace_styles_.overlay.hidden) {
        s21_hit = snapSmithTrace(live_s21_, view_, pixel_x, pixel_y);
        if (s21_hit.valid && !viewport_.containsPixel(s21_hit.pixel_x, s21_hit.pixel_y)) {
            s21_hit = {};
        }
    }

    HoverHit hit;
    if (s11_hit.valid && s21_hit.valid) {
        hit = s21_hit.pixel_distance < s11_hit.pixel_distance ? s21_hit : s11_hit;
    } else if (s11_hit.valid) {
        hit = s11_hit;
    } else if (s21_hit.valid) {
        hit = s21_hit;
    } else {
        return {};
    }

    if (!trace_styles_.primary.hidden) {
        const int s11_index = MarkerModel::nearestIndex(s11, hit.freq_hz);
        if (s11_index >= 0 && static_cast<std::size_t>(s11_index) < s11.size()) {
            HoverHit s11_readout = hit;
            const Datapoint &s11_point = s11[static_cast<std::size_t>(s11_index)];
            s11_readout.point = s11_point;
            s11_readout.freq_hz = s11_point.freq_hz;
            s11_readout.gamma = s11_point.z();
            s11_readout.impedance = s11_point.impedance();
            s11_readout.vswr = s11_point.vswr();
            const double mag = std::abs(s11_point.z());
            s11_readout.return_loss_db =
                mag > 0.0 ? -20.0 * std::log10(mag) : std::numeric_limits<double>::infinity();
            hit.text = formatSmithReadout(s11_readout);
            hit.text.replace(QStringLiteral("  Γ "), QStringLiteral("  S11 Γ "));
        }
    } else {
        hit.text = formatFrequencySpace(static_cast<double>(hit.freq_hz));
    }
    if (overlay_s21_ && !live_s21_.empty() && !trace_styles_.overlay.hidden) {
        const int s21_index = MarkerModel::nearestIndex(live_s21_, hit.freq_hz);
        if (s21_index >= 0 && static_cast<std::size_t>(s21_index) < live_s21_.size()) {
            const Datapoint &s21 = live_s21_[static_cast<std::size_t>(s21_index)];
            hit.text += QStringLiteral("  S21 Γ ");
            hit.text += formatMagnitude(std::abs(s21.z()));
            hit.text += QStringLiteral(" ∠ ");
            hit.text += formatPhase(std::arg(s21.z()));
        }
    }
    return hit;
}

std::vector<TraceHitPolyline> SmithChart::traceHitPolylines() const
{
    std::vector<TraceHitPolyline> traces;
    const auto append_gamma = [&](TraceStyleSlot slot, const std::vector<Datapoint> &sweep) {
        const TraceStyle &style = traceStyleForSlot(trace_styles_, slot);
        if (!traceStyleHasVisibleGeometry(style) || sweep.empty()) {
            return;
        }
        TraceHitPolyline poly;
        poly.slot = slot;
        poly.visible = true;
        poly.connected = style.connected && style.lineStyle != LineStyle::None;
        poly.pixels.reserve(sweep.size());
        poly.valid.reserve(sweep.size());
        for (const Datapoint &point : sweep) {
            const bool ok = std::isfinite(point.re) && std::isfinite(point.im);
            poly.valid.push_back(ok ? 1 : 0);
            poly.pixels.push_back(ok ? gammaToPixel(point.z(), view_) : PixelPoint{});
        }
        traces.push_back(std::move(poly));
    };
    append_gamma(TraceStyleSlot::Reference, reference_);
    append_gamma(TraceStyleSlot::Primary, live_);
    if (overlay_s21_ && !live_s21_.empty()) {
        append_gamma(TraceStyleSlot::Reference, reference_s21_);
        append_gamma(TraceStyleSlot::Overlay, live_s21_);
    }
    return traces;
}

void SmithChart::populateContextMenu(QMenu *menu)
{
    ChartWidget::populateContextMenu(menu);
    QMenu *grid_menu = menu->addMenu(QStringLiteral("Grid"));
    auto *group = new QActionGroup(grid_menu);
    group->setExclusive(true);
    const std::pair<SmithGridMode, QString> modes[] = {
        {SmithGridMode::Impedance, QStringLiteral("Impedance")},
        {SmithGridMode::Admittance, QStringLiteral("Admittance")},
        {SmithGridMode::Both, QStringLiteral("Both")},
    };
    for (const auto &entry : modes) {
        QAction *action = grid_menu->addAction(entry.second);
        action->setCheckable(true);
        action->setChecked(grid_mode_ == entry.first);
        group->addAction(action);
        const SmithGridMode mode = entry.first;
        connect(action, &QAction::triggered, this, [this, mode]() { setGridMode(mode); });
    }
    QAction *overlay = menu->addAction(QStringLiteral("Overlay S21"));
    overlay->setCheckable(true);
    overlay->setChecked(overlay_s21_);
    overlay->setToolTip(QStringLiteral("Draw S21 on the same Smith chart as S11"));
    connect(overlay, &QAction::toggled, this, [this](bool enabled) { setOverlayS21(enabled); });
}

void SmithChart::drawLegend(QCanvasPainter *painter) const
{
    if (!overlay_s21_ || live_s21_.empty()) {
        return;
    }
    const PlotRect plot = viewport_.plotRect();
    painter->setFont(QFont(QStringLiteral("Sans Serif"), 9));
    painter->setTextAlign(QCanvasPainter::TextAlign::Left);
    painter->setTextBaseline(QCanvasPainter::TextBaseline::Middle);
    double x = plot.x + plot.width - 8.0;
    const auto draw_chip = [&](const QString &label, const QColor &color) {
        const QRectF box = painter->textBoundingBox(label, 0.0, 0.0);
        const double w = std::max(36.0, box.width() + 18.0);
        x -= w;
        painter->setFillStyle(color);
        painter->fillRect(x, 22.0, 10.0, 4.0);
        painter->setFillStyle(theme_.text);
        painter->fillText(label, x + 14.0, 26.0);
        x -= 10.0;
    };
    if (!trace_styles_.overlay.hidden) {
        draw_chip(QStringLiteral("S21"), trace_styles_.overlay.lineColor);
    }
    if (!trace_styles_.primary.hidden) {
        draw_chip(QStringLiteral("S11"), trace_styles_.primary.lineColor);
    }
}

void SmithChart::applyZoomAround(double pixel_x, double pixel_y, double factor)
{
    smithZoomAroundCursor(&view_, pixel_x, pixel_y, factor);
}

void SmithChart::applyPan(double delta_x, double delta_y)
{
    smithPanPixels(&view_, delta_x, delta_y);
}

void SmithChart::applyBoxZoom(double x1, double y1, double x2, double y2)
{
    const Complex a = pixelToGamma(x1, y1, view_);
    const Complex b = pixelToGamma(x2, y2, view_);
    const double span = std::max(std::abs(a.real() - b.real()), std::abs(a.imag() - b.imag()));
    if (span < 1e-9) {
        return;
    }
    view_.pan_re = 0.5 * (a.real() + b.real());
    view_.pan_im = 0.5 * (a.imag() + b.imag());
    view_.zoom = std::clamp(2.0 / span, 0.25, 64.0);
}

void SmithChart::strokeGammaCircle(QCanvasPainter *painter, const SmithCircle &circle) const
{
    if (!circle.valid) {
        return;
    }
    const PixelPoint center = gammaToPixel(Complex{circle.cx, circle.cy}, view_);
    const double radius = circle.radius * view_.radius_px * view_.zoom;
    painter->beginPath();
    painter->circle(center.x, center.y, radius);
    painter->stroke();
}

void SmithChart::strokeGammaArc(QCanvasPainter *painter, const SmithArc &arc) const
{
    if (!arc.valid) {
        return;
    }
    if (!arc.circle.valid) {
        const PixelPoint a = gammaToPixel(arc.start_gamma, view_);
        const PixelPoint b = gammaToPixel(arc.end_gamma, view_);
        painter->beginPath();
        painter->moveTo(a.x, a.y);
        painter->lineTo(b.x, b.y);
        painter->stroke();
        return;
    }
    constexpr int kSteps = 48;
    const std::vector<Complex> samples = sampleSmithArc(arc, kSteps);
    if (samples.empty()) {
        return;
    }
    painter->beginPath();
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const PixelPoint pixel = gammaToPixel(samples[i], view_);
        if (i == 0) {
            painter->moveTo(pixel.x, pixel.y);
        } else {
            painter->lineTo(pixel.x, pixel.y);
        }
    }
    painter->stroke();
}

void SmithChart::drawGrid(QCanvasPainter *painter) const
{
    painter->setStrokeStyle(theme_.axis);
    painter->setLineWidth(1.4);
    strokeGammaCircle(painter, resistanceCircle(0.0));

    painter->setStrokeStyle(theme_.grid);
    painter->setLineWidth(1.0);
    const PixelPoint left = gammaToPixel(Complex{-1.0, 0.0}, view_);
    const PixelPoint right = gammaToPixel(Complex{1.0, 0.0}, view_);
    painter->beginPath();
    painter->moveTo(left.x, left.y);
    painter->lineTo(right.x, right.y);
    painter->stroke();

    if (smithGridShowsImpedance(grid_mode_)) {
        painter->setStrokeStyle(theme_.grid);
        painter->setLineWidth(1.0);
        for (const double r : defaultResistanceGrid()) {
            if (r == 0.0) {
                continue;
            }
            strokeGammaCircle(painter, resistanceCircle(r));
        }
        for (const double x : defaultReactanceGrid()) {
            strokeGammaArc(painter, clipReactanceArcToUnitCircle(x));
            strokeGammaArc(painter, clipReactanceArcToUnitCircle(-x));
        }
    }
    if (smithGridShowsAdmittance(grid_mode_)) {
        painter->setStrokeStyle(grid_mode_ == SmithGridMode::Both ? theme_.admittance_grid
                                                                 : theme_.grid);
        painter->setLineWidth(1.0);
        for (const double g : defaultResistanceGrid()) {
            if (g == 0.0) {
                continue;
            }
            strokeGammaCircle(painter, conductanceCircle(g));
        }
        for (const double b : defaultReactanceGrid()) {
            strokeGammaArc(painter, clipSusceptanceArcToUnitCircle(b));
            strokeGammaArc(painter, clipSusceptanceArcToUnitCircle(-b));
        }
    }
}

void SmithChart::drawGammaTrace(QCanvasPainter *painter, const std::vector<Datapoint> &sweep,
                                const TraceStyle &style) const
{
    if (sweep.empty()) {
        return;
    }
    std::vector<PixelPoint> pixels;
    std::vector<char> valid;
    pixels.reserve(sweep.size());
    valid.reserve(sweep.size());
    for (const Datapoint &point : sweep) {
        const bool ok = std::isfinite(point.re) && std::isfinite(point.im);
        valid.push_back(ok ? 1 : 0);
        pixels.push_back(ok ? gammaToPixel(point.z(), view_) : PixelPoint{});
    }
    drawStyledPixels(painter, pixels, valid, style);
}

bool SmithChart::markerSlotVisible(MarkerTraceSlot slot) const
{
    switch (slot) {
    case MarkerTraceSlot::Primary:
        return !trace_styles_.primary.hidden && !live_.empty();
    case MarkerTraceSlot::Secondary:
        return overlay_s21_ && !live_s21_.empty() && !trace_styles_.overlay.hidden;
    case MarkerTraceSlot::Tertiary:
        return false;
    }
    return false;
}

PixelPoint SmithChart::markerAnchorPixel(const ChartMarker &marker) const
{
    const MarkerTraceSlot slot =
        resolveVisibleMarkerSlot(marker.trace_slot, markerSlotVisible(MarkerTraceSlot::Primary),
                                 markerSlotVisible(MarkerTraceSlot::Secondary), false);
    const std::vector<Datapoint> &sweep =
        (slot == MarkerTraceSlot::Secondary && !live_s21_.empty()) ? live_s21_ : live_;
    if (sweep.empty()) {
        return {};
    }
    const Datapoint point = MarkerModel::interpolate(sweep, marker.freq_hz);
    return gammaToPixel(point.z(), view_);
}

std::int64_t SmithChart::frequencyAtPixel(double pixel_x, double pixel_y) const
{
    const MarkerTraceSlot slot = marker_dragging_ && drag_marker_id_ > 0
        ? (markers_.marker(drag_marker_id_) ? markers_.marker(drag_marker_id_)->trace_slot
                                           : MarkerTraceSlot::Primary)
        : MarkerTraceSlot::Primary;
    const MarkerTraceSlot resolved =
        resolveVisibleMarkerSlot(slot, markerSlotVisible(MarkerTraceSlot::Primary),
                                 markerSlotVisible(MarkerTraceSlot::Secondary), false);
    const std::vector<Datapoint> &sweep =
        (resolved == MarkerTraceSlot::Secondary && !live_s21_.empty()) ? live_s21_
                                                                      : (!live_s11_.empty() ? live_s11_ : live_);
    if (sweep.empty()) {
        return 0;
    }
    double best = std::numeric_limits<double>::infinity();
    std::int64_t freq = sweep.front().freq_hz;
    for (const Datapoint &point : sweep) {
        const PixelPoint pixel = gammaToPixel(point.z(), view_);
        const double dist = std::hypot(pixel.x - pixel_x, pixel.y - pixel_y);
        if (dist < best) {
            best = dist;
            freq = point.freq_hz;
        }
    }
    return freq;
}

MarkerTraceSlot SmithChart::nearestMarkerTraceSlot(std::int64_t freq_hz, double pixel_x, double pixel_y,
                                                   MarkerTraceSlot current) const
{
    const auto distance_for = [&](MarkerTraceSlot slot, const std::vector<Datapoint> &sweep) {
        if (!markerSlotVisible(slot) || sweep.empty()) {
            return std::numeric_limits<double>::infinity();
        }
        const Datapoint point = MarkerModel::interpolate(sweep, freq_hz);
        const PixelPoint pixel = gammaToPixel(point.z(), view_);
        return std::hypot(pixel.x - pixel_x, pixel.y - pixel_y);
    };
    const double primary = distance_for(MarkerTraceSlot::Primary, !live_s11_.empty() ? live_s11_ : live_);
    const double secondary = distance_for(MarkerTraceSlot::Secondary, live_s21_);
    const MarkerTraceSlot resolved_current =
        resolveVisibleMarkerSlot(current, markerSlotVisible(MarkerTraceSlot::Primary),
                                 markerSlotVisible(MarkerTraceSlot::Secondary), false);
    const double current_dist = resolved_current == MarkerTraceSlot::Secondary ? secondary : primary;
    MarkerTraceSlot best = resolved_current;
    double best_dist = current_dist;
    if (primary < best_dist) {
        best = MarkerTraceSlot::Primary;
        best_dist = primary;
    }
    if (secondary < best_dist) {
        best = MarkerTraceSlot::Secondary;
        best_dist = secondary;
    }
    if (best != resolved_current && std::isfinite(current_dist)
        && current_dist <= best_dist + kMarkerTraceHysteresisPx) {
        return resolved_current;
    }
    if (!std::isfinite(best_dist)) {
        return resolved_current;
    }
    if (visibleMarkerSlotCount() < 2) {
        return sanitizeMarkerTraceSlot(current);
    }
    return best;
}

void SmithChart::snapMarkerDrag(double pixel_x, double pixel_y, MarkerTraceSlot current, std::int64_t *freq_hz,
                                MarkerTraceSlot *slot) const
{
    const auto nearest_on = [&](const std::vector<Datapoint> &sweep, std::int64_t *freq, double *dist) {
        *freq = 0;
        *dist = std::numeric_limits<double>::infinity();
        for (const Datapoint &point : sweep) {
            const PixelPoint pixel = gammaToPixel(point.z(), view_);
            const double candidate = std::hypot(pixel.x - pixel_x, pixel.y - pixel_y);
            if (candidate < *dist) {
                *dist = candidate;
                *freq = point.freq_hz;
            }
        }
    };
    std::int64_t primary_freq = 0;
    std::int64_t secondary_freq = 0;
    double primary_dist = std::numeric_limits<double>::infinity();
    double secondary_dist = std::numeric_limits<double>::infinity();
    if (markerSlotVisible(MarkerTraceSlot::Primary)) {
        nearest_on(!live_s11_.empty() ? live_s11_ : live_, &primary_freq, &primary_dist);
    }
    if (markerSlotVisible(MarkerTraceSlot::Secondary)) {
        nearest_on(live_s21_, &secondary_freq, &secondary_dist);
    }
    MarkerTraceSlot chosen = sanitizeMarkerTraceSlot(current);
    if (chosen == MarkerTraceSlot::Tertiary) {
        chosen = MarkerTraceSlot::Primary;
    }
    std::int64_t freq = 0;
    if (visibleMarkerSlotCount() < 2) {
        freq = std::isfinite(primary_dist) ? primary_freq : secondary_freq;
    } else {
        const bool current_secondary = chosen == MarkerTraceSlot::Secondary;
        const double current_dist = current_secondary ? secondary_dist : primary_dist;
        const double other_dist = current_secondary ? primary_dist : secondary_dist;
        const MarkerTraceSlot other_slot =
            current_secondary ? MarkerTraceSlot::Primary : MarkerTraceSlot::Secondary;
        if (std::isfinite(other_dist)
            && (!std::isfinite(current_dist) || other_dist + kMarkerTraceHysteresisPx <= current_dist)) {
            chosen = other_slot;
        } else if (!current_secondary) {
            chosen = MarkerTraceSlot::Primary;
        }
        freq = chosen == MarkerTraceSlot::Secondary ? secondary_freq : primary_freq;
    }
    if (freq_hz != nullptr) {
        *freq_hz = freq;
    }
    if (slot != nullptr) {
        *slot = chosen;
    }
}

}  // namespace nanovna
