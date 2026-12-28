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

#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/SmithGridMath.hpp"

namespace nanovna {

class SmithChart : public ChartWidget
{
    Q_OBJECT

public:
    explicit SmithChart(QWidget *parent = nullptr);

    void setGridMode(SmithGridMode mode);
    [[nodiscard]] SmithGridMode gridMode() const noexcept { return grid_mode_; }
    void setOverlayS21(bool enabled);
    [[nodiscard]] bool overlayS21() const noexcept { return overlay_s21_; }
    [[nodiscard]] PaneOverlaySettings overlaySettings() const override;
    void setOverlaySettings(const PaneOverlaySettings &settings) override;
    void resetZoom() override;
    [[nodiscard]] QString chartTitle() const override;
    [[nodiscard]] std::vector<TraceStyleListEntry> traceStyleEntries() const override;
    [[nodiscard]] std::vector<TraceHitPolyline> traceHitPolylines() const override;
    [[nodiscard]] PixelPoint markerAnchorPixel(const ChartMarker &marker) const override;
    [[nodiscard]] bool markerSlotVisible(MarkerTraceSlot slot) const override;
    [[nodiscard]] TraceStyle markerSlotTraceStyle(MarkerTraceSlot slot) const override;
    [[nodiscard]] std::int64_t frequencyAtPixel(double pixel_x, double pixel_y) const override;
    [[nodiscard]] MarkerTraceSlot nearestMarkerTraceSlot(std::int64_t freq_hz, double pixel_x, double pixel_y,
                                                         MarkerTraceSlot current) const override;
    void snapMarkerDrag(double pixel_x, double pixel_y, MarkerTraceSlot current, std::int64_t *freq_hz,
                        MarkerTraceSlot *slot) const override;

protected:
    void updateLayout() override;
    void paintChart(QCanvasPainter *painter) override;
    HoverHit hitTest(double pixel_x, double pixel_y) const override;
    void populateContextMenu(QMenu *menu) override;
    void applyZoomAround(double pixel_x, double pixel_y, double factor) override;
    void applyPan(double delta_x, double delta_y) override;
    void applyBoxZoom(double x1, double y1, double x2, double y2) override;

private:
    void drawGrid(QCanvasPainter *painter) const;
    void drawGammaTrace(QCanvasPainter *painter, const std::vector<Datapoint> &sweep,
                        const TraceStyle &style) const;
    void strokeGammaArc(QCanvasPainter *painter, const SmithArc &arc) const;
    void strokeGammaCircle(QCanvasPainter *painter, const SmithCircle &circle) const;

    void drawLegend(QCanvasPainter *painter) const;

    SmithView view_{};
    SmithGridMode grid_mode_ = SmithGridMode::Impedance;
    bool overlay_s21_ = false;
    PaneOverlaySettings stored_overlay_{};
};

}  // namespace nanovna
