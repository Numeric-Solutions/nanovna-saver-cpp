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

class QCanvasPainter;
class QMenu;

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

protected:
    void updateLayout() override;
    void paintChart(QCanvasPainter *painter) override;
    HoverHit hitTest(double pixel_x, double pixel_y) const override;
    void rebuildSeries() override;
    void populateContextMenu(QMenu *menu) override;

    void drawGrid(QCanvasPainter *painter) const;
    void drawAxisTitles(QCanvasPainter *painter) const;
    void drawReferenceLines(QCanvasPainter *painter) const;
    void autoRangeFromSeries();
    [[nodiscard]] virtual double minimumYSpan() const;
    [[nodiscard]] virtual bool drawsFrequencyMarkers() const;

    QString y_axis_title_;
    QString x_axis_title_ = QStringLiteral("Frequency");
    TickKind x_tick_kind_ = TickKind::FrequencyHz;
    std::vector<double> horizontal_refs_;
};

}  // namespace nanovna
