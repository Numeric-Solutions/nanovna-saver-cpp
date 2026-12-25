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

#include "core/TDR.hpp"
#include "ui/charts/AxisTicks.hpp"
#include "ui/charts/ChartData.hpp"
#include "ui/charts/ChartTheme.hpp"
#include "ui/charts/ChartViewport.hpp"
#include "ui/charts/HoverReadout.hpp"
#include "ui/charts/MarkerModel.hpp"

#include <QtTest>

#include <cmath>
#include <limits>
#include <numbers>
#include <vector>

namespace {

std::vector<nanovna::Datapoint> sampleSweep()
{
    std::vector<nanovna::Datapoint> data;
    for (int i = 0; i < 11; ++i) {
        const auto freq = 1000000LL * static_cast<std::int64_t>(i + 1);
        const double phase = -0.2 * static_cast<double>(i);
        data.push_back({freq, 0.3 * std::cos(phase), 0.3 * std::sin(phase)});
    }
    return data;
}

}  // namespace

class TestChartMath : public QObject
{
    Q_OBJECT

private slots:
    void themePalettes();
    void viewportRoundTrip();
    void viewportZoomAroundCursor();
    void viewportPanAndReset();
    void viewportDegenerateBounds();
    void axisTicksNice125();
    void axisTicksDegenerate();
    void hoverNearestCartesian();
    void markerLookupAndDelta();
    void logMagTransforms();
    void swrTransforms();
    void phaseTransforms();
    void groupDelayTransforms();
    void tdrTransforms();
};

void TestChartMath::themePalettes()
{
    const nanovna::ChartTheme dark = nanovna::ChartTheme::dark();
    const nanovna::ChartTheme light = nanovna::ChartTheme::light();
    QCOMPARE(dark.mode, nanovna::ChartThemeMode::Dark);
    QCOMPARE(light.mode, nanovna::ChartThemeMode::Light);
    QVERIFY(dark.background != light.background);
    QVERIFY(dark.live_trace.isValid());
    QVERIFY(dark.reference_trace.isValid());
    QVERIFY(dark.crosshair.isValid());
}

void TestChartMath::viewportRoundTrip()
{
    nanovna::ChartViewport viewport;
    viewport.setPlotRect({10.0, 20.0, 200.0, 100.0});
    viewport.setHomeBounds({1.0e6, 2.0e6, -40.0, 10.0});
    viewport.reset();
    const nanovna::PixelPoint pixel = viewport.dataToPixel(1.5e6, -15.0);
    const nanovna::ChartPoint data = viewport.pixelToData(pixel.x, pixel.y);
    QVERIFY(std::abs(data.x - 1.5e6) < 1.0);
    QVERIFY(std::abs(data.y + 15.0) < 1e-9);
}

void TestChartMath::viewportZoomAroundCursor()
{
    nanovna::ChartViewport viewport;
    viewport.setPlotRect({0.0, 0.0, 100.0, 100.0});
    viewport.setHomeBounds({0.0, 10.0, 0.0, 10.0});
    viewport.reset();
    QVERIFY2(std::abs(viewport.xMin() - 0.0) < 1e-12 && std::abs(viewport.xMax() - 10.0) < 1e-12,
             qPrintable(QStringLiteral("reset bounds %1 %2 %3 %4")
                            .arg(viewport.xMin())
                            .arg(viewport.xMax())
                            .arg(viewport.yMin())
                            .arg(viewport.yMax())));
    const nanovna::ChartPoint before = viewport.pixelToData(25.0, 40.0);
    viewport.zoomAroundCursor(25.0, 40.0, 0.5);
    const nanovna::ChartPoint after = viewport.pixelToData(25.0, 40.0);
    QVERIFY2(std::abs(after.x - before.x) < 1e-9,
             qPrintable(QStringLiteral("cursor x moved from %1 to %2 bounds %3 %4")
                            .arg(before.x)
                            .arg(after.x)
                            .arg(viewport.xMin())
                            .arg(viewport.xMax())));
    QVERIFY2(std::abs(after.y - before.y) < 1e-9,
             qPrintable(QStringLiteral("cursor y moved from %1 to %2").arg(before.y).arg(after.y)));
    QVERIFY2(viewport.xSpan() < 10.0,
             qPrintable(QStringLiteral("x span stayed %1").arg(viewport.xSpan())));
}

void TestChartMath::viewportPanAndReset()
{
    nanovna::ChartViewport viewport;
    viewport.setPlotRect({0.0, 0.0, 100.0, 50.0});
    viewport.setHomeBounds({0.0, 100.0, -10.0, 10.0});
    viewport.reset();
    viewport.panPixels(10.0, 0.0);
    QVERIFY2(viewport.xMin() < 0.0,
             qPrintable(QStringLiteral("pan left x_min=%1 x_max=%2")
                            .arg(viewport.xMin())
                            .arg(viewport.xMax())));
    viewport.reset();
    QCOMPARE(viewport.xMin(), 0.0);
    QCOMPARE(viewport.xMax(), 100.0);
}

void TestChartMath::viewportDegenerateBounds()
{
    nanovna::ChartViewport viewport;
    viewport.setPlotRect({0.0, 0.0, 80.0, 40.0});
    viewport.setDataBounds({5.0, 5.0, 2.0, 2.0});
    QVERIFY2(viewport.xSpan() > 0.0,
             qPrintable(QStringLiteral("degenerate bounds %1 %2 span=%3")
                            .arg(viewport.xMin())
                            .arg(viewport.xMax())
                            .arg(viewport.xSpan())));
    QVERIFY2(viewport.ySpan() > 0.0,
             qPrintable(QStringLiteral("degenerate y span=%1").arg(viewport.ySpan())));
    const nanovna::PixelPoint pixel = viewport.dataToPixel(5.0, 2.0);
    QVERIFY(std::isfinite(pixel.x));
    QVERIFY(std::isfinite(pixel.y));
    viewport.zoomAroundCursor(10.0, 10.0, 0.0);
    QVERIFY(std::isfinite(viewport.dataBounds().xSpan()));
}

void TestChartMath::axisTicksNice125()
{
    QCOMPARE(nanovna::nice125Step(0.9), 1.0);
    QCOMPARE(nanovna::nice125Step(1.5), 2.0);
    QCOMPARE(nanovna::nice125Step(3.0), 5.0);
    QCOMPARE(nanovna::nice125Step(7.0), 10.0);
    const auto ticks = nanovna::generateNiceTicks(0.0, 100.0, 5);
    QVERIFY(ticks.size() >= 2);
    for (std::size_t i = 1; i < ticks.size(); ++i) {
        QVERIFY(ticks[i].value > ticks[i - 1].value);
        QVERIFY(!ticks[i].label.isEmpty());
    }
    const auto fractional = nanovna::generateNiceTicks(-10.5, -8.5, 4);
    QVERIFY(fractional.size() >= 2);
    QVERIFY(fractional[0].label != fractional[1].label);
    QCOMPARE(nanovna::formatLinearTick(-9.5, 0.5), QStringLiteral("-9.5"));
    const auto freq = nanovna::generateNiceTicks(1.0e6, 10.0e6, 4, nanovna::TickKind::FrequencyHz);
    QVERIFY(!freq.empty());
    QVERIFY(!freq.front().label.isEmpty());
}

void TestChartMath::axisTicksDegenerate()
{
    const auto zero = nanovna::generateNiceTicks(3.0, 3.0, 5);
    QCOMPARE(zero.size(), std::size_t{1});
    const auto negative = nanovna::generateNiceTicks(-20.0, -5.0, 4);
    QVERIFY(negative.size() >= 2);
    const auto huge = nanovna::generateNiceTicks(-1.0e12, 1.0e12, 6);
    QVERIFY(!huge.empty());
    const auto tiny = nanovna::generateNiceTicks(1.0, 1.0 + 1e-18, 5);
    QVERIFY(!tiny.empty());
}

void TestChartMath::hoverNearestCartesian()
{
    const auto data = sampleSweep();
    const auto series = nanovna::logMagSeries(data, nanovna::LogMagUnit::Decibel);
    nanovna::ChartViewport viewport;
    viewport.setPlotRect({0.0, 0.0, 200.0, 100.0});
    viewport.setHomeBounds(nanovna::seriesBounds(series, 0.0));
    viewport.reset();
    const nanovna::PixelPoint pixel = viewport.dataToPixel(series[4].x, series[4].y);
    const nanovna::HoverHit hit =
        nanovna::nearestCartesianPoint(series, data, viewport, pixel.x, pixel.y);
    QVERIFY(hit.valid);
    QCOMPARE(hit.index, 4);
    QCOMPARE(hit.freq_hz, data[4].freq_hz);
    const nanovna::HoverHit freq_hit =
        nanovna::nearestFrequencyPoint(series, data, viewport, pixel.x);
    QCOMPARE(freq_hit.index, 4);
}

void TestChartMath::markerLookupAndDelta()
{
    const auto data = sampleSweep();
    nanovna::MarkerModel markers;
    const int id = markers.addMarker(data[2].freq_hz);
    QVERIFY(markers.marker(id).has_value());
    markers.setVisible(id, false);
    QVERIFY(!markers.marker(id)->visible);
    const nanovna::MarkerLookup lookup = nanovna::MarkerModel::lookup(data, data[2].freq_hz + 10);
    QVERIFY(lookup.valid);
    QCOMPARE(lookup.index, 2);
    const nanovna::Datapoint interp =
        nanovna::MarkerModel::interpolate(data, (data[2].freq_hz + data[3].freq_hz) / 2);
    QVERIFY(std::abs(interp.re - 0.5 * (data[2].re + data[3].re)) < 1e-12);
    const nanovna::MarkerDelta delta =
        nanovna::MarkerModel::delta(data, data[1].freq_hz, data[5].freq_hz);
    QVERIFY(delta.valid);
    QCOMPARE(delta.delta_freq_hz, data[5].freq_hz - data[1].freq_hz);
}

void TestChartMath::logMagTransforms()
{
    const auto data = sampleSweep();
    const auto db = nanovna::logMagSeries(data, nanovna::LogMagUnit::Decibel);
    const auto linear = nanovna::logMagSeries(data, nanovna::LogMagUnit::Linear);
    QCOMPARE(db.size(), data.size());
    QVERIFY(std::abs(db.front().y - data.front().gain()) < 1e-12);
    QVERIFY(std::abs(linear.front().y - std::abs(data.front().z())) < 1e-12);
}

void TestChartMath::swrTransforms()
{
    std::vector<nanovna::Datapoint> data{{1000000, 0.0, 0.0}, {2000000, 0.99, 0.0}};
    const auto series = nanovna::swrSeries(data, 25.0);
    QVERIFY(std::abs(series.front().y - 1.0) < 1e-12);
    QCOMPARE(series.back().y, 25.0);
}

void TestChartMath::phaseTransforms()
{
    std::vector<nanovna::Datapoint> data{
        {1000000, 1.0, 0.0},
        {2000000, 0.0, 1.0},
        {3000000, -1.0, 0.0},
    };
    const auto deg = nanovna::phaseSeries(data, false, nanovna::PhaseUnit::Degrees);
    QVERIFY(std::abs(deg[0].y) < 1e-9);
    QVERIFY(std::abs(deg[1].y - 90.0) < 1e-9);
    const auto rad = nanovna::phaseSeries(data, false, nanovna::PhaseUnit::Radians);
    QVERIFY(std::abs(rad[1].y - std::numbers::pi / 2.0) < 1e-12);
    std::vector<nanovna::Datapoint> wrap{
        {1000000, std::cos(3.0), std::sin(3.0)},
        {2000000, std::cos(-3.0), std::sin(-3.0)},
    };
    const auto unwrapped = nanovna::phaseSeries(wrap, true, nanovna::PhaseUnit::Radians);
    QVERIFY(std::abs(unwrapped[1].y - unwrapped[0].y) < 1.0);
}

void TestChartMath::groupDelayTransforms()
{
    const auto data = sampleSweep();
    const auto ns = nanovna::groupDelaySeries(data, true, nanovna::GroupDelayUnit::Nanoseconds);
    const auto ps = nanovna::groupDelaySeries(data, true, nanovna::GroupDelayUnit::Picoseconds);
    const auto sec = nanovna::groupDelaySeries(data, true, nanovna::GroupDelayUnit::Seconds);
    QCOMPARE(ns.size(), data.size());
    QVERIFY(std::abs(ps[3].y - ns[3].y * 1000.0) < 1e-6);
    QVERIFY(std::abs(ns[3].y - sec[3].y * 1e9) < 1e-6);
}

void TestChartMath::tdrTransforms()
{
    auto data = sampleSweep();
    const nanovna::TdrResult tdr = nanovna::computeTdrLowpass(
        data, 0.66, nanovna::TdrWindow::Kaiser6, 256, nanovna::TdrFormat::MagZLowpass);
    const auto meters =
        nanovna::tdrSeries(tdr, nanovna::TdrXUnit::Meters, nanovna::TdrYUnit::ImpedanceOhm);
    const auto feet =
        nanovna::tdrSeries(tdr, nanovna::TdrXUnit::Feet, nanovna::TdrYUnit::ImpedanceOhm);
    const auto nanos =
        nanovna::tdrSeries(tdr, nanovna::TdrXUnit::Nanoseconds, nanovna::TdrYUnit::ReflectionGamma);
    QVERIFY(!meters.empty());
    QVERIFY(std::abs(feet[10].x - meters[10].x * nanovna::kFeetPerMeter) < 1e-9);
    QVERIFY(nanos[10].x >= 0.0);
    QVERIFY(std::isfinite(meters[10].y));
}

QTEST_GUILESS_MAIN(TestChartMath)
#include "test_chart_math.moc"
