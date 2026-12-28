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

#pragma once

#include "ui/charts/AxisInteraction.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/OverlaySignal.hpp"

class QCanvasPainter;
class QEnterEvent;
class QMenu;
class QMouseEvent;

namespace nanovna {

class FrequencyChart : public ChartWidget
{
    Q_OBJECT

public:
    explicit FrequencyChart(QWidget *parent = nullptr);

    void setYAxisTitle(QString title);
    void setXAxisTitle(QString title);
    [[nodiscard]] const QString &yAxisTitle() const noexcept { return y_axis_title_; }
    [[nodiscard]] const QString &xAxisTitle() const noexcept { return x_axis_title_; }
    void setHorizontalReferences(std::vector<double> values);
    void setTickKindX(TickKind kind);
    void resetRangeForUnitChange();
    void finishUnitChange();
    [[nodiscard]] bool hasCartesianAxes() const noexcept override { return true; }
    [[nodiscard]] bool hasRightYAxis() const noexcept override;
    [[nodiscard]] AxisRegion hoveredAxisRegion() const noexcept { return hover_axis_region_; }
    [[nodiscard]] PaneOverlaySettings overlaySettings() const override { return overlay_; }
    void setOverlaySettings(const PaneOverlaySettings &settings) override;
    void setOverlaySignal(OverlaySignal signal);
    void setOverlayAxis(OverlayAxis axis);
    [[nodiscard]] OverlaySignal overlaySignal() const noexcept { return overlay_.signal; }
    [[nodiscard]] OverlayAxis overlayAxisPreference() const noexcept { return overlay_.axis; }
    [[nodiscard]] ResolvedOverlayAxis resolvedOverlayAxis() const noexcept { return resolved_axis_; }
    [[nodiscard]] const std::vector<ChartPoint> &overlaySeries() const noexcept { return overlay_series_; }
    [[nodiscard]] QString overlayUnitLabel() const;
    [[nodiscard]] const std::vector<ChartPoint> &secondarySeries() const noexcept { return secondary_series_; }
    [[nodiscard]] TraceStyle resolvedOverlayStyle() const;
    [[nodiscard]] std::vector<TraceStyleListEntry> traceStyleEntries() const override;
    [[nodiscard]] std::vector<TraceHitPolyline> traceHitPolylines() const override;
    [[nodiscard]] bool canMoveTraceToOppositeAxis(TraceStyleSlot slot) const override;
    void moveTraceToOppositeAxis(TraceStyleSlot slot) override;
    [[nodiscard]] bool drawsFrequencyMarkers() const override;
    [[nodiscard]] PixelPoint markerAnchorPixel(const ChartMarker &marker) const override;
    [[nodiscard]] bool markerSlotVisible(MarkerTraceSlot slot) const override;
    [[nodiscard]] TraceStyle markerSlotTraceStyle(MarkerTraceSlot slot) const override;
    [[nodiscard]] MarkerTraceSlot nearestMarkerTraceSlot(std::int64_t freq_hz, double pixel_x, double pixel_y,
                                                         MarkerTraceSlot current) const override;

protected:
    void updateLayout() override;
    void paintChart(QCanvasPainter *painter) override;
    HoverHit hitTest(double pixel_x, double pixel_y) const override;
    void rebuildSeries() override;
    void populateContextMenu(QMenu *menu) override;
    void applyZoomAround(double pixel_x, double pixel_y, double factor) override;
    void applyPan(double delta_x, double delta_y) override;
    void applyBoxZoom(double x1, double y1, double x2, double y2) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void enterEvent(QEnterEvent *event) override;

    void drawGrid(QCanvasPainter *painter) const;
    void drawAxisTitles(QCanvasPainter *painter) const;
    void drawReferenceLines(QCanvasPainter *painter) const;
    void drawAxisHoverHighlight(QCanvasPainter *painter) const;
    void drawOverlayTraces(QCanvasPainter *painter) const;
    void drawLegend(QCanvasPainter *painter) const;
    void autoRangeFromSeries();
    void finalizeFrequencySeries();
    void rebuildOverlaySeries();
    void applyOverlayAutoRange();
    [[nodiscard]] virtual double minimumYSpan() const;
    [[nodiscard]] virtual bool supportsFrequencyOverlay() const;
    [[nodiscard]] virtual SignalUnit primarySignalUnit() const;
    [[nodiscard]] virtual OverlayUnitContext overlayUnitContext() const;
    [[nodiscard]] virtual QString primaryLegendName() const;
    [[nodiscard]] virtual QString secondaryLegendName() const;
    [[nodiscard]] virtual bool usesSecondaryLeftTrace() const;
    virtual void adjustAutoLeftYBounds(double &y_min, double &y_max) const;

    QString y_axis_title_;
    QString x_axis_title_ = QStringLiteral("Frequency");
    TickKind x_tick_kind_ = TickKind::FrequencyHz;
    std::vector<double> horizontal_refs_;
    PaneOverlaySettings overlay_{};
    ResolvedOverlayAxis resolved_axis_ = ResolvedOverlayAxis::None;
    std::vector<ChartPoint> overlay_series_;
    std::vector<ChartPoint> overlay_reference_series_;
    std::vector<ChartPoint> secondary_series_;
    std::vector<ChartPoint> secondary_reference_series_;

private:
    [[nodiscard]] AxisRegion axisRegionAt(double pixel_x, double pixel_y) const;
    void updateAxisCursor(AxisRegion region, bool dragging);
    void applyAxisDrag(double pixel_x, double pixel_y);
    void restoreAxisDragStart();
    void clearAxisPress();
    [[nodiscard]] bool exceededDragThreshold(const QPointF &pos) const;
    [[nodiscard]] QString formatOverlayReadout(const HoverHit &hit) const;
    [[nodiscard]] bool overlayDataAvailable() const;
    [[nodiscard]] TraceStyle overlayDrawStyle() const;
    [[nodiscard]] HoverHit snapSeries(const std::vector<ChartPoint> &series, bool right_y, double pixel_x,
                                      double pixel_y) const;
    void applyFreshAutoBounds();

    AxisRegion hover_axis_region_ = AxisRegion::None;
    AxisRegion drag_axis_region_ = AxisRegion::None;
    bool axis_pressed_ = false;
    bool axis_dragging_ = false;
    QPointF axis_drag_start_{};
    ChartAxisRange axis_drag_start_range_{};
};

}  // namespace nanovna
