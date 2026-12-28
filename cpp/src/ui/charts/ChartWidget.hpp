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

#include "core/RFTools.hpp"
#include "ui/charts/AxisInteraction.hpp"
#include "ui/charts/AxisStyle.hpp"
#include "ui/charts/ChartTheme.hpp"
#include "ui/charts/ChartTypes.hpp"
#include "ui/charts/ChartViewport.hpp"
#include "ui/charts/HoverReadout.hpp"
#include "ui/charts/MarkerHit.hpp"
#include "ui/charts/MarkerModel.hpp"
#include "ui/charts/MarkerStyle.hpp"
#include "ui/charts/OverlaySignal.hpp"
#include "ui/charts/TraceHit.hpp"
#include "ui/charts/TraceStyle.hpp"

#include <QCanvasPainterWidget>
#include <QPointF>
#include <vector>

class QAction;
class QCanvasPainter;
class QContextMenuEvent;
class QEnterEvent;
class QKeyEvent;
class QMenu;
class QMouseEvent;
class QWheelEvent;

namespace nanovna {

class ChartWidget : public QCanvasPainterWidget
{
    Q_OBJECT

public:
    explicit ChartWidget(QWidget *parent = nullptr);

    void setTheme(const ChartTheme &theme);
    [[nodiscard]] const ChartTheme &theme() const noexcept { return theme_; }

    void setTraceStyles(const TraceStyleSet &styles);
    [[nodiscard]] const TraceStyleSet &traceStyles() const noexcept { return trace_styles_; }
    void setAxisStyle(const AxisStyleSettings &style);
    [[nodiscard]] const AxisStyleSettings &axisStyle() const noexcept { return axis_style_; }
    void setPoppedOut(bool popped_out);
    [[nodiscard]] bool poppedOut() const noexcept { return popped_out_; }
    [[nodiscard]] virtual bool hasCartesianAxes() const noexcept { return false; }
    [[nodiscard]] virtual bool hasRightYAxis() const noexcept { return false; }
    [[nodiscard]] ChartAxisRange cartesianAxisRange() const;
    void applyCartesianAxisRange(const ChartAxisRange &range);
    [[nodiscard]] const ChartViewport &viewport() const noexcept { return viewport_; }
    [[nodiscard]] PlotRect plotRect() const noexcept { return viewport_.plotRect(); }

    void setLiveData(std::vector<Datapoint> sweep);
    void setReferenceData(std::vector<Datapoint> sweep);
    void setPortSweeps(std::vector<Datapoint> live_s11, std::vector<Datapoint> live_s21,
                       std::vector<Datapoint> reference_s11, std::vector<Datapoint> reference_s21);
    [[nodiscard]] const std::vector<Datapoint> &liveData() const noexcept { return live_; }
    [[nodiscard]] const std::vector<Datapoint> &referenceData() const noexcept { return reference_; }
    [[nodiscard]] const std::vector<Datapoint> &liveS11() const noexcept { return live_s11_; }
    [[nodiscard]] const std::vector<Datapoint> &liveS21() const noexcept { return live_s21_; }
    [[nodiscard]] const std::vector<Datapoint> &referenceS11() const noexcept { return reference_s11_; }
    [[nodiscard]] const std::vector<Datapoint> &referenceS21() const noexcept { return reference_s21_; }
    [[nodiscard]] bool hasReferenceSweep() const noexcept;
    [[nodiscard]] virtual PaneOverlaySettings overlaySettings() const { return {}; }
    virtual void setOverlaySettings(const PaneOverlaySettings &settings);

    MarkerModel &markers() noexcept { return markers_; }
    [[nodiscard]] const MarkerModel &markers() const noexcept { return markers_; }

    virtual void resetZoom();
    [[nodiscard]] virtual QString chartTitle() const;
    [[nodiscard]] virtual std::vector<TraceStyleListEntry> traceStyleEntries() const;

    void setChartKind(ChartKind kind);
    [[nodiscard]] ChartKind chartKind() const noexcept { return chart_kind_; }
    void fillContextMenu(QMenu *menu);
    void fillTraceContextMenu(QMenu *menu, TraceStyleSlot slot);
    [[nodiscard]] TraceContextHit hitTestVisibleTrace(double pixel_x, double pixel_y) const;
    [[nodiscard]] virtual std::vector<TraceHitPolyline> traceHitPolylines() const;
    [[nodiscard]] virtual bool canMoveTraceToOppositeAxis(TraceStyleSlot slot) const;
    virtual void moveTraceToOppositeAxis(TraceStyleSlot slot);
    [[nodiscard]] QString traceContextTitle(TraceStyleSlot slot) const;
    [[nodiscard]] std::vector<TraceStyleListEntry> hiddenTraceStyleEntries() const;

    void setHoverDisplay(bool show_hover, bool show_crosshairs);
    void setHoverMenuState(bool persistent_hover, bool persistent_crosshairs);
    [[nodiscard]] bool hoverReadoutEnabled() const noexcept { return show_hover_readout_; }
    [[nodiscard]] bool crosshairsEnabled() const noexcept { return show_crosshairs_; }
    [[nodiscard]] bool cursorInside() const noexcept { return hover_active_; }
    [[nodiscard]] HoverHit currentHover() const noexcept { return hover_; }
    void refreshHoverFromCursor();
    [[nodiscard]] MarkerHit hoveredFrequencyMarker() const;
    [[nodiscard]] PixelPoint frequencyMarkerPixel(int id) const;
    [[nodiscard]] QColor resolvedFrequencyMarkerColor(int id) const;
    [[nodiscard]] QColor resolvedFrequencyMarkerColor(const ChartMarker &marker) const;
    [[nodiscard]] virtual bool drawsFrequencyMarkers() const;
    [[nodiscard]] bool markerDragging() const noexcept { return marker_dragging_; }
    [[nodiscard]] bool rubberBandActive() const noexcept { return boxing_; }
    [[nodiscard]] bool panning() const noexcept { return panning_; }
    void cancelRubberBand();

signals:
    void hoverChanged(const QString &text);
    void plotTypeRequested(ChartKind kind);
    void hoverReadoutToggled(bool enabled);
    void crosshairsToggled(bool enabled);
    void markerNudgeRequested(int percent, int direction, bool all_enabled);
    void markerDragRequested(int id, qint64 freq_hz, int trace_slot);
    void markerActivated(int id);
    void popOutToggleRequested();
    void traceStyleRequested();
    void traceModifyRequested(int slot);
    void traceQuickEditRequested(int slot, int field, const TraceStyle &patch);
    void traceQuickEditPreviewRequested(int slot, int field, const TraceStyle &patch);
    void markerStyleRequested();
    void axisSettingsRequested(int axis);
    void viewportChanged();
    void axisContextChanged();
    void overlaySettingsChanged();

protected:
    void paint(QCanvasPainter *painter) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

    virtual void rebuildSeries();
    virtual void updateLayout();
    virtual void paintChart(QCanvasPainter *painter);
    virtual HoverHit hitTest(double pixel_x, double pixel_y) const;
    virtual void populateContextMenu(QMenu *menu);
    virtual void appendUnitMenus(QMenu *menu);
    virtual void applyZoomAround(double pixel_x, double pixel_y, double factor);
    virtual void applyPan(double delta_x, double delta_y);
    virtual void applyBoxZoom(double x1, double y1, double x2, double y2);
    [[nodiscard]] virtual PixelPoint markerAnchorPixel(const ChartMarker &marker) const;
    [[nodiscard]] virtual bool markerAnchorDrawable(const ChartMarker &marker) const;
    [[nodiscard]] virtual std::int64_t frequencyAtPixel(double pixel_x, double pixel_y) const;
    [[nodiscard]] virtual MarkerTraceSlot nearestMarkerTraceSlot(std::int64_t freq_hz, double pixel_x,
                                                                 double pixel_y,
                                                                 MarkerTraceSlot current) const;
    [[nodiscard]] virtual bool markerSlotVisible(MarkerTraceSlot slot) const;
    [[nodiscard]] virtual TraceStyle markerSlotTraceStyle(MarkerTraceSlot slot) const;
    [[nodiscard]] virtual int visibleMarkerSlotCount() const;
    virtual void snapMarkerDrag(double pixel_x, double pixel_y, MarkerTraceSlot current,
                                std::int64_t *freq_hz, MarkerTraceSlot *slot) const;

    void drawBackground(QCanvasPainter *painter) const;
    void drawCrosshair(QCanvasPainter *painter) const;
    void drawReadoutPill(QCanvasPainter *painter) const;
    void drawSnapHighlight(QCanvasPainter *painter) const;
    void drawFrequencyMarkers(QCanvasPainter *painter) const;
    void drawFrequencyMarkerShape(QCanvasPainter *painter, const ChartMarker &marker, const PixelPoint &pixel,
                                  bool highlight) const;
    void drawStyledTrace(QCanvasPainter *painter, const std::vector<ChartPoint> &series,
                         const TraceStyle &style) const;
    void drawStyledTraceRightY(QCanvasPainter *painter, const std::vector<ChartPoint> &series,
                               const TraceStyle &style) const;
    void drawStyledPixels(QCanvasPainter *painter, const std::vector<PixelPoint> &pixels,
                          const std::vector<char> &valid, const TraceStyle &style) const;
    void requestRepaint();
    void refreshHover();
    void syncHoverFromCursor();
    void updateMarkerHoverCursor();
    void applyMarkerDrag(double pixel_x, double pixel_y);
    [[nodiscard]] bool plotContains(double pixel_x, double pixel_y) const;
    [[nodiscard]] std::vector<MarkerAnchorSample> markerAnchorSamples() const;
    void seriesToHitPixels(const std::vector<ChartPoint> &series, bool right_y,
                           std::vector<PixelPoint> *pixels, std::vector<char> *valid) const;
    void applyTraceQuickEditField(TraceStyleSlot slot, TraceQuickEditField field, const TraceStyle &patch);
    void previewTraceQuickEditField(TraceStyleSlot slot, TraceQuickEditField field, const TraceStyle &patch);
    void unhideTraceSlot(TraceStyleSlot slot);
    void unhideAllHiddenTraces();
    void appendShowHiddenTraceActions(QMenu *menu);
    void closeContextMenus(QMenu *menu) const;

    ChartTheme theme_ = ChartTheme::dark();
    TraceStyleSet trace_styles_ = defaultTraceStyles(ChartThemeMode::Dark);
    AxisStyleSettings axis_style_{};
    bool popped_out_ = false;
    ChartViewport viewport_;
    MarkerModel markers_;
    std::vector<Datapoint> live_;
    std::vector<Datapoint> reference_;
    std::vector<Datapoint> live_s11_;
    std::vector<Datapoint> live_s21_;
    std::vector<Datapoint> reference_s11_;
    std::vector<Datapoint> reference_s21_;
    std::vector<ChartPoint> live_series_;
    std::vector<ChartPoint> reference_series_;
    HoverHit hover_{};
    QPointF hover_pos_{};
    bool hover_active_ = false;
    bool hover_reported_ = false;
    bool show_hover_readout_ = true;
    bool show_crosshairs_ = true;
    bool menu_hover_readout_ = true;
    bool menu_crosshairs_ = true;
    bool panning_ = false;
    bool boxing_ = false;
    bool marker_pressed_ = false;
    bool marker_dragging_ = false;
    int drag_marker_id_ = 0;
    QPointF marker_press_pos_{};
    int hover_marker_id_ = 0;
    QPointF drag_last_{};
    QPointF box_start_{};
    QPointF box_end_{};
    double left_margin_ = 58.0;
    double right_margin_ = 16.0;
    double top_margin_ = 34.0;
    double bottom_margin_ = 36.0;
    ChartKind chart_kind_ = ChartKind::Smith;
};

}  // namespace nanovna
