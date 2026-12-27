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

#include "ui/charts/TraceHit.hpp"

#include <QtTest>

class TestTraceHit : public QObject
{
    Q_OBJECT

private slots:
    void hitsSegmentAndPointWithinRadius();
    void picksClosestVisibleTrace();
    void ignoresHiddenTraces();
    void emptyPlotSpaceReturnsNone();
    void disconnectedTraceHitsPointsOnly();
    void clippedPlotIgnoresOffPlotGeometry();
};

namespace {

nanovna::TraceHitPolyline makeLine(nanovna::TraceStyleSlot slot, double y, bool visible = true,
                                   bool connected = true)
{
    nanovna::TraceHitPolyline poly;
    poly.slot = slot;
    poly.visible = visible;
    poly.connected = connected;
    poly.pixels = {{10.0, y}, {50.0, y}, {90.0, y}};
    poly.valid = {1, 1, 1};
    return poly;
}

}  // namespace

void TestTraceHit::hitsSegmentAndPointWithinRadius()
{
    const auto traces = std::vector<nanovna::TraceHitPolyline>{makeLine(nanovna::TraceStyleSlot::Primary, 40.0)};
    const nanovna::TraceContextHit on_point =
        nanovna::hitTestVisibleTraces(traces, 50.0, 40.0, nanovna::kTraceContextHitRadiusPx);
    QVERIFY(on_point.valid);
    QCOMPARE(on_point.slot, nanovna::TraceStyleSlot::Primary);
    QVERIFY(on_point.pixel_distance < 0.01);

    const nanovna::TraceContextHit on_segment =
        nanovna::hitTestVisibleTraces(traces, 30.0, 46.0, nanovna::kTraceContextHitRadiusPx);
    QVERIFY(on_segment.valid);
    QCOMPARE(on_segment.slot, nanovna::TraceStyleSlot::Primary);
    QVERIFY(on_segment.pixel_distance <= nanovna::kTraceContextHitRadiusPx);
}

void TestTraceHit::picksClosestVisibleTrace()
{
    const std::vector<nanovna::TraceHitPolyline> traces{
        makeLine(nanovna::TraceStyleSlot::Primary, 40.0),
        makeLine(nanovna::TraceStyleSlot::Overlay, 52.0),
        makeLine(nanovna::TraceStyleSlot::Reference, 80.0),
    };
    const nanovna::TraceContextHit hit =
        nanovna::hitTestVisibleTraces(traces, 50.0, 50.0, nanovna::kTraceContextHitRadiusPx);
    QVERIFY(hit.valid);
    QCOMPARE(hit.slot, nanovna::TraceStyleSlot::Overlay);
}

void TestTraceHit::ignoresHiddenTraces()
{
    const std::vector<nanovna::TraceHitPolyline> traces{
        makeLine(nanovna::TraceStyleSlot::Primary, 40.0, false),
        makeLine(nanovna::TraceStyleSlot::Reference, 70.0, true),
    };
    const nanovna::TraceContextHit hidden_hit =
        nanovna::hitTestVisibleTraces(traces, 50.0, 40.0, nanovna::kTraceContextHitRadiusPx);
    QVERIFY(!hidden_hit.valid);

    const nanovna::TraceContextHit visible_hit =
        nanovna::hitTestVisibleTraces(traces, 50.0, 70.0, nanovna::kTraceContextHitRadiusPx);
    QVERIFY(visible_hit.valid);
    QCOMPARE(visible_hit.slot, nanovna::TraceStyleSlot::Reference);
}

void TestTraceHit::emptyPlotSpaceReturnsNone()
{
    const auto traces = std::vector<nanovna::TraceHitPolyline>{makeLine(nanovna::TraceStyleSlot::Primary, 40.0)};
    const nanovna::TraceContextHit miss =
        nanovna::hitTestVisibleTraces(traces, 50.0, 80.0, nanovna::kTraceContextHitRadiusPx);
    QVERIFY(!miss.valid);
}

void TestTraceHit::clippedPlotIgnoresOffPlotGeometry()
{
    nanovna::TraceHitPolyline poly = makeLine(nanovna::TraceStyleSlot::Primary, 8.0);
    const nanovna::PlotRect plot{0.0, 20.0, 100.0, 80.0};
    const nanovna::TraceContextHit unclipped =
        nanovna::hitTestVisibleTraces({poly}, 50.0, 16.0, nanovna::kTraceContextHitRadiusPx);
    QVERIFY(unclipped.valid);

    const nanovna::TraceContextHit clipped = nanovna::hitTestVisibleTraces(
        {poly}, 50.0, 22.0, nanovna::kTraceContextHitRadiusPx, &plot);
    QVERIFY(!clipped.valid);
}

void TestTraceHit::disconnectedTraceHitsPointsOnly()
{
    const auto traces =
        std::vector<nanovna::TraceHitPolyline>{makeLine(nanovna::TraceStyleSlot::Primary, 40.0, true, false)};
    const nanovna::TraceContextHit on_point =
        nanovna::hitTestVisibleTraces(traces, 50.0, 42.0, nanovna::kTraceContextHitRadiusPx);
    QVERIFY(on_point.valid);

    const nanovna::TraceContextHit between =
        nanovna::hitTestVisibleTraces(traces, 30.0, 40.0, nanovna::kTraceContextHitRadiusPx);
    QVERIFY(!between.valid);
}

QTEST_MAIN(TestTraceHit)
#include "test_trace_hit.moc"
