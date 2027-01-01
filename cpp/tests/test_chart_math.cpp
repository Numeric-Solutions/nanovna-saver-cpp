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
#include "ui/charts/HoverMode.hpp"
#include "ui/charts/HoverReadout.hpp"
#include "ui/charts/MarkerModel.hpp"
#include "ui/charts/MarkerStep.hpp"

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
    void cartesianSnapThreshold();
    void hoverModeStateMachine();
    void hoverModeMomentaryKeys();
    void markerStepMath();
    void markerLookupAndDelta();
    void logMagTransforms();
    void swrTransforms();
    void phaseTransforms();
    void groupDelayTransforms();
    void groupDelayConstantDelayAcrossWraps();
    void tdrTransforms();
    void tdrOpenIsNotZeroOhm();
    void flatTraceMinimumSpan();
    void narrowFrequencyTicks();
    void unitToggleResetsZoomedViewport();
    void fractionalWheelZoom();
    void frequencyAxisZoomLimits();
    void frequencyAxisKeepsSubHertzLimit();
    void dualYZoomPanAndBox();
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

void TestChartMath::cartesianSnapThreshold()
{
    const auto data = sampleSweep();
    const auto series = nanovna::logMagSeries(data, nanovna::LogMagUnit::Decibel);
    nanovna::ChartViewport viewport;
    viewport.setPlotRect({0.0, 0.0, 200.0, 100.0});
    viewport.setHomeBounds(nanovna::seriesBounds(series, 0.0));
    viewport.reset();
    const nanovna::PixelPoint pixel = viewport.dataToPixel(series[4].x, series[4].y);

    const nanovna::HoverHit on_trace =
        nanovna::snapCartesianTrace(series, data, viewport, pixel.x, pixel.y);
    QVERIFY(on_trace.valid);
    QCOMPARE(on_trace.index, 4);
    QCOMPARE(on_trace.freq_hz, data[4].freq_hz);
    QCOMPARE(on_trace.y, series[4].y);

    const nanovna::HoverHit near_trace =
        nanovna::snapCartesianTrace(series, data, viewport, pixel.x, pixel.y + 20.0);
    QVERIFY(near_trace.valid);
    QCOMPARE(near_trace.index, 4);
    QCOMPARE(near_trace.freq_hz, data[4].freq_hz);

    const nanovna::HoverHit far_trace =
        nanovna::snapCartesianTrace(series, data, viewport, pixel.x, pixel.y + 40.0);
    QVERIFY(!far_trace.valid);
    QVERIFY(std::hypot(0.0, 40.0) > nanovna::kTraceSnapThresholdPx);

    std::vector<nanovna::ChartPoint> sparse{
        {1.0e6, -10.0, 1000000},
        {2.0e6, -10.0, 2000000},
    };
    nanovna::ChartViewport wide;
    wide.setPlotRect({0.0, 0.0, 400.0, 100.0});
    wide.setHomeBounds({1.0e6, 2.0e6, -20.0, 0.0});
    wide.reset();
    const nanovna::PixelPoint left = wide.dataToPixel(sparse[0].x, sparse[0].y);
    const nanovna::PixelPoint right = wide.dataToPixel(sparse[1].x, sparse[1].y);
    const double mid_x = 0.5 * (left.x + right.x);
    const double mid_y = 0.5 * (left.y + right.y);
    QVERIFY(nanovna::cartesianTraceDistancePx(sparse, wide, mid_x, mid_y + 10.0)
            < nanovna::kTraceSnapThresholdPx);
    const nanovna::HoverHit segment_only =
        nanovna::snapCartesianTrace(sparse, {}, wide, mid_x, mid_y + 10.0);
    QVERIFY(!segment_only.valid);

    viewport.setDataBounds({series[6].x, series.back().x, viewport.yMin(), viewport.yMax()});
    const nanovna::PixelPoint clipped = viewport.dataToPixel(series[0].x, series[0].y);
    QVERIFY(!viewport.containsPixel(clipped.x, clipped.y));
    const nanovna::HoverHit outside =
        nanovna::snapCartesianTrace(series, data, viewport, clipped.x, clipped.y);
    QVERIFY(!outside.valid);
}

void TestChartMath::hoverModeStateMachine()
{
    nanovna::HoverModeController mode;
    QCOMPARE(mode.persistentMode(), nanovna::HoverDisplayMode::HoverAndCrosshairs);

    mode.setCrosshairsEnabled(true);
    QVERIFY(mode.persistentHoverEnabled());
    QVERIFY(mode.persistentCrosshairsEnabled());

    mode.setHoverEnabled(false);
    QVERIFY(!mode.persistentHoverEnabled());
    QVERIFY(!mode.persistentCrosshairsEnabled());
    QCOMPARE(mode.persistentMode(), nanovna::HoverDisplayMode::Off);

    mode.setHoverEnabled(true);
    QVERIFY(mode.persistentHoverEnabled());
    QVERIFY(!mode.persistentCrosshairsEnabled());
    mode.setCrosshairsEnabled(true);
    QVERIFY(mode.persistentHoverEnabled());
    QVERIFY(mode.persistentCrosshairsEnabled());
    mode.setCrosshairsEnabled(false);
    QVERIFY(mode.persistentHoverEnabled());
    QVERIFY(!mode.persistentCrosshairsEnabled());

    mode.setPersistentMode(nanovna::HoverDisplayMode::Off);
    mode.cyclePersistent();
    QCOMPARE(mode.persistentMode(), nanovna::HoverDisplayMode::Hover);
    mode.cyclePersistent();
    QCOMPARE(mode.persistentMode(), nanovna::HoverDisplayMode::HoverAndCrosshairs);
    mode.cyclePersistent();
    QCOMPARE(mode.persistentMode(), nanovna::HoverDisplayMode::Off);

    QCOMPARE(nanovna::sanitizeHoverMode(false, true), nanovna::HoverDisplayMode::HoverAndCrosshairs);
    QCOMPARE(nanovna::sanitizeHoverMode(false, false), nanovna::HoverDisplayMode::Off);
}

void TestChartMath::hoverModeMomentaryKeys()
{
    nanovna::HoverModeController mode;
    mode.setPersistentMode(nanovna::HoverDisplayMode::Off);

    QVERIFY(mode.handleLetterKey('C', true, false, false, false));
    QCOMPARE(mode.effectiveMode(), nanovna::HoverDisplayMode::Hover);
    QVERIFY(mode.hoverEnabled());
    QVERIFY(!mode.crosshairsEnabled());
    QVERIFY(mode.handleLetterKey('C', true, true, false, false));
    QCOMPARE(mode.effectiveMode(), nanovna::HoverDisplayMode::Hover);
    QVERIFY(mode.handleLetterKey('C', false, true, false, false));
    QCOMPARE(mode.effectiveMode(), nanovna::HoverDisplayMode::Hover);
    QVERIFY(mode.handleLetterKey('C', false, false, false, false));
    QCOMPARE(mode.effectiveMode(), nanovna::HoverDisplayMode::Off);

    QVERIFY(mode.handleLetterKey('X', true, false, false, false));
    QCOMPARE(mode.effectiveMode(), nanovna::HoverDisplayMode::HoverAndCrosshairs);
    QVERIFY(mode.crosshairsEnabled());
    mode.resetMomentary();
    QCOMPARE(mode.effectiveMode(), nanovna::HoverDisplayMode::Off);
    QVERIFY(!mode.momentaryActive());

    QVERIFY(!mode.handleLetterKey('C', true, false, true, false));
    QVERIFY(!mode.handleLetterKey('X', true, false, false, true));
    QVERIFY(!mode.momentaryActive());

    QVERIFY(mode.handleLetterKey('C', true, false, false, false));
    QVERIFY(mode.momentaryActive());
    QVERIFY(mode.handleLetterKey('C', false, false, true, false));
    QVERIFY(!mode.momentaryActive());
    QVERIFY(mode.handleLetterKey('X', true, false, false, false));
    QVERIFY(mode.handleLetterKey('X', false, false, false, true));
    QVERIFY(!mode.momentaryActive());
    QVERIFY(mode.handleLetterKey('C', true, false, false, false));
    mode.resetMomentary();
    QVERIFY(!mode.momentaryActive());

    QVERIFY(mode.handleLetterKey('H', true, false, false, false));
    QCOMPARE(mode.persistentMode(), nanovna::HoverDisplayMode::Hover);
    QVERIFY(mode.handleLetterKey('H', true, true, false, false));
    QCOMPARE(mode.persistentMode(), nanovna::HoverDisplayMode::Hover);
}

void TestChartMath::markerStepMath()
{
    QCOMPARE(nanovna::markerStepHz(1000000, 2000000, 1), std::int64_t{10000});
    QCOMPARE(nanovna::markerStepHz(1000000, 2000000, 5), std::int64_t{50000});
    QCOMPARE(nanovna::markerStepHz(50, 50, 1), std::int64_t{0});
    QCOMPARE(nanovna::markerStepHz(1, 2, 1), std::int64_t{1});

    const std::int64_t ghz_stop = 6300000000LL;
    const std::int64_t ghz_step = nanovna::markerStepHz(50000, ghz_stop, 5);
    QCOMPARE(ghz_step, ((ghz_stop - 50000) * 5) / 100);
    QVERIFY(ghz_step > 0);

    QCOMPARE(nanovna::stepMarkerFrequency(1000000, 1000000, 2000000, 1, -1), std::int64_t{1000000});
    QCOMPARE(nanovna::stepMarkerFrequency(2000000, 1000000, 2000000, 1, 1), std::int64_t{2000000});
    QCOMPARE(nanovna::stepMarkerFrequency(1500000, 1000000, 2000000, 1, 1), std::int64_t{1510000});

    nanovna::MarkerModel markers;
    const int m1 = markers.addMarker(1500000, QColor(0xff, 0xc1, 0x07), QStringLiteral("M1"));
    const int m2 = markers.addMarker(1600000, QColor(0x26, 0xc6, 0xda), QStringLiteral("M2"));
    markers.setVisible(m2, false);
    QVERIFY(nanovna::stepActiveMarker(&markers, m1, 1000000, 2000000, 1, 1));
    QCOMPARE(markers.marker(m1)->freq_hz, std::int64_t{1510000});
    QVERIFY(nanovna::stepEnabledMarkers(&markers, 1000000, 2000000, 5, -1));
    QCOMPARE(markers.marker(m1)->freq_hz, std::int64_t{1460000});
    QCOMPARE(markers.marker(m2)->freq_hz, std::int64_t{1600000});

    const nanovna::SweepFrequencySpan empty =
        nanovna::sweepFrequencySpan({}, 0, 0);
    QVERIFY(!empty.valid);
    const nanovna::SweepFrequencySpan fallback =
        nanovna::sweepFrequencySpan({}, 50000, 6300000000LL);
    QVERIFY(fallback.valid);
    QCOMPARE(fallback.max_hz, std::int64_t{6300000000LL});
    QVERIFY(!nanovna::stepActiveMarker(&markers, m1, 0, 0, 1, 1));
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

void TestChartMath::groupDelayConstantDelayAcrossWraps()
{
    constexpr double kDelayS = 10.0e-9;
    std::vector<nanovna::Datapoint> data;
    for (int i = 0; i < 81; ++i) {
        const auto freq = 50'000'000LL + 10'000'000LL * static_cast<std::int64_t>(i);
        const double phase = -2.0 * std::numbers::pi * static_cast<double>(freq) * kDelayS;
        data.push_back({freq, std::cos(phase), std::sin(phase)});
    }
    const auto delay = nanovna::groupDelaySeries(data, true, nanovna::GroupDelayUnit::Nanoseconds);
    QCOMPARE(delay.size(), data.size());
    for (const nanovna::ChartPoint &point : delay) {
        QVERIFY2(std::abs(point.y - 10.0) < 0.05,
                 qPrintable(QStringLiteral("group delay spike %1 ns at %2 Hz")
                                .arg(point.y)
                                .arg(point.x)));
    }
}

void TestChartMath::tdrTransforms()
{
    auto data = sampleSweep();
    const nanovna::TdrResult tdr = nanovna::computeTdrLowpass(
        data, 0.66, nanovna::TdrWindow::Kaiser6, nanovna::tdrFftPoints(data.size()),
        nanovna::TdrFormat::MagZLowpass);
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
    QCOMPARE(tdr.fft_points, 4096);
    bool impulse_differs_from_step = false;
    for (std::size_t i = 0; i < nanos.size() && i < tdr.step_response_raw.size(); ++i) {
        if (std::abs(nanos[i].y - tdr.step_response_raw[i].real()) > 1e-6) {
            impulse_differs_from_step = true;
            break;
        }
    }
    QVERIFY(impulse_differs_from_step);
}

void TestChartMath::tdrOpenIsNotZeroOhm()
{
    std::vector<nanovna::Datapoint> open;
    for (int i = 0; i < 11; ++i) {
        open.push_back({1'000'000LL * static_cast<std::int64_t>(i + 1), 1.0, 0.0});
    }
    const nanovna::TdrResult tdr = nanovna::computeTdrLowpass(
        open, 0.66, nanovna::TdrWindow::Kaiser6, nanovna::tdrFftPoints(open.size()),
        nanovna::TdrFormat::MagZLowpass);
    const auto ohms =
        nanovna::tdrSeries(tdr, nanovna::TdrXUnit::Meters, nanovna::TdrYUnit::ImpedanceOhm);
    QVERIFY(!ohms.empty());
    bool saw_open = false;
    for (const nanovna::ChartPoint &point : ohms) {
        if (!std::isfinite(point.y) || std::abs(point.y) > 1.0e3) {
            saw_open = true;
        }
        QVERIFY2(!(std::isfinite(point.y) && std::abs(point.y) < 1e-9),
                 "open TDR impedance was collapsed to 0 ohm");
    }
    QVERIFY(saw_open);
}

void TestChartMath::flatTraceMinimumSpan()
{
    std::vector<nanovna::ChartPoint> flat;
    for (int i = 0; i < 5; ++i) {
        flat.push_back({1.0e6 * static_cast<double>(i + 1), -10.0, 1'000'000LL * (i + 1)});
    }
    const nanovna::DataBounds bounds = nanovna::seriesBounds(flat, 0.05, 1.0);
    QVERIFY(bounds.ySpan() >= 1.0);
    QVERIFY(bounds.y_min < -10.0);
    QVERIFY(bounds.y_max > -10.0);
}

void TestChartMath::narrowFrequencyTicks()
{
    const auto ticks = nanovna::generateNiceTicks(6.300e9, 6.301e9, 5, nanovna::TickKind::FrequencyHz);
    QVERIFY(ticks.size() >= 2);
    for (std::size_t i = 1; i < ticks.size(); ++i) {
        QVERIFY2(ticks[i].label != ticks[i - 1].label,
                 qPrintable(QStringLiteral("repeated frequency label %1").arg(ticks[i].label)));
    }
}

void TestChartMath::unitToggleResetsZoomedViewport()
{
    nanovna::ChartViewport viewport;
    viewport.setPlotRect({0.0, 0.0, 100.0, 100.0});
    viewport.setHomeBounds({1.0e6, 10.0e6, -20.0, 0.0});
    viewport.reset();
    viewport.zoomAroundCursor(50.0, 50.0, 0.5);
    QVERIFY(!viewport.autoRangeY());
    QVERIFY(viewport.ySpan() < 20.0);

    const std::vector<nanovna::ChartPoint> linear{
        {1.0e6, 0.2, 1'000'000},
        {10.0e6, 0.4, 10'000'000},
    };
    const nanovna::DataBounds next = nanovna::seriesBounds(linear, 0.05, 0.05);
    viewport.resetForUnitChange();
    viewport.setHomeBounds(next);
    viewport.reset();
    QVERIFY(0.3 >= viewport.yMin() && 0.3 <= viewport.yMax());
}

void TestChartMath::fractionalWheelZoom()
{
    const double full = nanovna::wheelZoomFactor(120.0);
    const double half = nanovna::wheelZoomFactor(60.0);
    const double out = nanovna::wheelZoomFactor(-120.0);
    QVERIFY(std::abs(full - 0.9) < 1e-12);
    QVERIFY(half > full);
    QVERIFY(half < 1.0);
    QVERIFY(out > 1.0);
    QVERIFY(std::abs(nanovna::wheelZoomFactor(0.0) - 1.0) < 1e-12);
}

void TestChartMath::frequencyAxisZoomLimits()
{
    nanovna::ChartViewport viewport;
    viewport.setFrequencyAxisLimits(true);
    viewport.setPlotRect({0.0, 0.0, 100.0, 100.0});
    viewport.setHomeBounds({1.0e6, 2.0e6, -10.0, 0.0});
    viewport.reset();
    const double span = viewport.xSpan();
    viewport.panPixels(200.0, 0.0);
    QVERIFY(viewport.xMin() < 0.0);
    QCOMPARE(viewport.xSpan(), span);
    viewport.zoomAroundCursor(50.0, 50.0, 1e-9);
    // Frequency axes allow sub-hertz spans so limits can sit at 0 Hz or below.
    QVERIFY(viewport.xSpan() > 0.0);
    QVERIFY(viewport.xSpan() < span);
    viewport.setXBounds(-0.002, 0.005);
    QCOMPARE(viewport.xMin(), -0.002);
    QCOMPARE(viewport.xMax(), 0.005);
    double previous_span = viewport.xSpan();
    for (int i = 0; i < 400; ++i) {
        viewport.zoomAroundCursor(50.0, 50.0, 1e-3);
        QVERIFY(std::isfinite(viewport.xMin()));
        QVERIFY(std::isfinite(viewport.xMax()));
        QVERIFY(std::isfinite(viewport.xSpan()));
        QVERIFY(viewport.xSpan() > 0.0);
        QVERIFY(viewport.xSpan() <= previous_span);
        if (viewport.xSpan() == previous_span) {
            break;
        }
        previous_span = viewport.xSpan();
    }
    const double deep_span = viewport.xSpan();
    QVERIFY(deep_span > 0.0);
    QVERIFY(deep_span < 1.0);
    viewport.zoomAroundCursor(50.0, 50.0, 1.0e6);
    QVERIFY(std::isfinite(viewport.xSpan()));
    QVERIFY(viewport.xSpan() > deep_span);
}

void TestChartMath::frequencyAxisKeepsSubHertzLimit()
{
    nanovna::ChartViewport viewport;
    viewport.setFrequencyAxisLimits(true);
    viewport.setPlotRect({0.0, 0.0, 100.0, 100.0});
    viewport.setDataBounds({0.005, 4.0e7, -10.0, 0.0});
    QCOMPARE(viewport.xMin(), 0.005);
    QCOMPARE(viewport.xMax(), 4.0e7);
    viewport.setXBounds(-0.002, 0.005);
    QCOMPARE(viewport.xMin(), -0.002);
    QCOMPARE(viewport.xMax(), 0.005);
    QCOMPARE(viewport.xSpan(), 0.007);
}

void TestChartMath::dualYZoomPanAndBox()
{
    nanovna::ChartViewport viewport;
    viewport.setPlotRect({0.0, 0.0, 100.0, 100.0});
    viewport.setHomeBounds({0.0, 10.0, 0.0, 10.0});
    viewport.setRightYHome(-2.0, 2.0);
    viewport.reset();
    QVERIFY(viewport.autoRangeRightY());

    const double cursor_y = 25.0;
    const double uy = 1.0 - cursor_y / 100.0;
    const double right_anchor = viewport.pixelToRightY(cursor_y);
    viewport.zoomAroundCursor(40.0, cursor_y, 0.5);
    viewport.zoomRightYAroundPixel(cursor_y, 0.5);
    QVERIFY(!viewport.autoRangeY());
    QVERIFY(!viewport.autoRangeRightY());
    QVERIFY(std::abs(viewport.ySpan() - 5.0) < 1e-12);
    QVERIFY(std::abs((viewport.rightYMax() - viewport.rightYMin()) - 2.0) < 1e-12);
    QVERIFY(std::abs(viewport.pixelToRightY(cursor_y) - right_anchor) < 1e-12);
    const double left_anchor = viewport.yMin() + uy * viewport.ySpan();
    QVERIFY(std::abs(left_anchor - (0.0 + uy * 10.0)) < 1e-12);

    const double right_span = viewport.rightYMax() - viewport.rightYMin();
    const double right_min_before_pan = viewport.rightYMin();
    viewport.panPixels(0.0, 20.0);
    viewport.panRightYPixels(20.0);
    QVERIFY(std::abs((viewport.rightYMax() - viewport.rightYMin()) - right_span) < 1e-12);
    QVERIFY(std::abs(viewport.rightYMin() - (right_min_before_pan + 0.2 * right_span)) < 1e-12);
    viewport.panRightYPixels(200.0);
    QVERIFY(viewport.rightYMin() < 0.0 || viewport.rightYMax() < 0.0
            || viewport.rightYMin() > 2.0 || viewport.rightYMax() > 2.0);

    viewport.reset();
    viewport.zoomToBox(10.0, 20.0, 80.0, 70.0);
    viewport.zoomRightYToBox(20.0, 70.0);
    const double expected_min = -2.0 + (1.0 - 70.0 / 100.0) * 4.0;
    const double expected_max = -2.0 + (1.0 - 20.0 / 100.0) * 4.0;
    QVERIFY(std::abs(viewport.rightYMin() - expected_min) < 1e-12);
    QVERIFY(std::abs(viewport.rightYMax() - expected_max) < 1e-12);

    viewport.reset();
    QVERIFY(viewport.autoRangeX());
    QVERIFY(viewport.autoRangeY());
    QVERIFY(viewport.autoRangeRightY());
    QCOMPARE(viewport.rightYMin(), -2.0);
    QCOMPARE(viewport.rightYMax(), 2.0);
}

QTEST_GUILESS_MAIN(TestChartMath)
#include "test_chart_math.moc"
