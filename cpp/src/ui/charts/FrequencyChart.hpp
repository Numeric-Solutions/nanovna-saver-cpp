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
    void setHorizontalReferences(std::vector<double> values);
    void setTickKindX(TickKind kind);
    void resetRangeForUnitChange();
    [[nodiscard]] bool hasCartesianAxes() const noexcept override { return true; }
    [[nodiscard]] AxisRegion hoveredAxisRegion() const noexcept { return hover_axis_region_; }

protected:
    void updateLayout() override;
    void paintChart(QCanvasPainter *painter) override;
    HoverHit hitTest(double pixel_x, double pixel_y) const override;
    void rebuildSeries() override;
    void populateContextMenu(QMenu *menu) override;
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
    void autoRangeFromSeries();
    [[nodiscard]] virtual double minimumYSpan() const;
    [[nodiscard]] virtual bool drawsFrequencyMarkers() const;

    QString y_axis_title_;
    QString x_axis_title_ = QStringLiteral("Frequency");
    TickKind x_tick_kind_ = TickKind::FrequencyHz;
    std::vector<double> horizontal_refs_;

private:
    [[nodiscard]] AxisRegion axisRegionAt(double pixel_x, double pixel_y) const;
    void updateAxisCursor(AxisRegion region, bool dragging);
    void applyAxisDrag(double pixel_x, double pixel_y);
    void restoreAxisDragStart();
    void clearAxisPress();
    [[nodiscard]] bool exceededDragThreshold(const QPointF &pos) const;

    AxisRegion hover_axis_region_ = AxisRegion::None;
    AxisRegion drag_axis_region_ = AxisRegion::None;
    bool axis_pressed_ = false;
    bool axis_dragging_ = false;
    QPointF axis_drag_start_{};
    ChartAxisRange axis_drag_start_range_{};
};

}  // namespace nanovna
