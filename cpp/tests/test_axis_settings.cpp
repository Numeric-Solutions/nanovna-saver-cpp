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

#include "ui/charts/AxisInteraction.hpp"
#include "ui/charts/AxisStyle.hpp"
#include "ui/charts/AxisTicks.hpp"
#include "ui/charts/ChartData.hpp"
#include "ui/charts/ChartViewport.hpp"

#include <QtTest>

#include <cmath>
#include <limits>
#include <vector>

class TestAxisSettings : public QObject
{
    Q_OBJECT

private slots:
    void defaultStyleMatchesSpec();
    void sanitizeClampsFontAndMinorTicks();
    void minorTicksNormalSpan();
    void minorTicksNarrowAndDegenerate();
    void minorTicksNonFinite();
    void hitTestSixZonesAndMisses();
    void dragMiddlePanPreservesSpan();
    void dragLowerKeepsMaxAndMinLessThanMax();
    void dragUpperKeepsMinAndMaxGreaterThanMin();
    void dragExtremeStaysFinite();
    void minorTicksWithOneMajorAndOutsideEdges();
    void frequencyPanTowardZeroPreservesSpan();
    void frequencyViewportAllowsNegativeX();
    void minorTicksUseRealMajorStepWithOneMajor();
    void extremeStretchClampsToMinSpan();
    void jmpDataPullDirectionsAllZones();
    void negativeFrequencyTickLabelsKeepMinus();
    void seriesBoundsPadXByFivePercent();
};

void TestAxisSettings::defaultStyleMatchesSpec()
{
    const nanovna::AxisStyleSettings style = nanovna::defaultAxisStyleSettings();
    QVERIFY(style.showHorizontalGrid);
    QVERIFY(style.showVerticalGrid);
    QVERIFY(style.showMinorTicksX);
    QVERIFY(style.showMinorTicksY);
    QCOMPARE(style.minorTicksPerMajor, 4);
    QCOMPARE(style.axisFontSizePt, 10.0);
}

void TestAxisSettings::sanitizeClampsFontAndMinorTicks()
{
    nanovna::AxisStyleSettings dirty;
    dirty.minorTicksPerMajor = 0;
    dirty.axisFontSizePt = -3.0;
    const nanovna::AxisStyleSettings low = nanovna::sanitizeAxisStyleSettings(dirty);
    QCOMPARE(low.minorTicksPerMajor, nanovna::kMinorTicksPerMajorMin);
    QCOMPARE(low.axisFontSizePt, nanovna::kAxisFontSizePtMin);

    dirty.minorTicksPerMajor = 99;
    dirty.axisFontSizePt = 40.0;
    const nanovna::AxisStyleSettings high = nanovna::sanitizeAxisStyleSettings(dirty);
    QCOMPARE(high.minorTicksPerMajor, nanovna::kMinorTicksPerMajorMax);
    QCOMPARE(high.axisFontSizePt, nanovna::kAxisFontSizePtMax);

    dirty.axisFontSizePt = std::numeric_limits<double>::quiet_NaN();
    QCOMPARE(nanovna::sanitizeAxisStyleSettings(dirty).axisFontSizePt, nanovna::kAxisFontSizePtDefault);
}

void TestAxisSettings::minorTicksNormalSpan()
{
    const auto majors = nanovna::generateNiceTicks(0.0, 10.0, 6, nanovna::TickKind::Linear);
    QVERIFY(majors.size() >= 2);
    const auto minors = nanovna::generateMinorTicks(0.0, 10.0, majors, 4);
    QVERIFY(!minors.empty());
    QCOMPARE(static_cast<int>(minors.size()) % 4, 0);
    for (const double value : minors) {
        QVERIFY(std::isfinite(value));
        QVERIFY(value > 0.0);
        QVERIFY(value < 10.0);
        for (const nanovna::AxisTick &major : majors) {
            QVERIFY(std::abs(value - major.value) > 1e-9);
        }
    }
}

void TestAxisSettings::minorTicksNarrowAndDegenerate()
{
    const auto majors = nanovna::generateNiceTicks(1.0, 1.0 + 1e-9, 4, nanovna::TickKind::Linear);
    const auto narrow = nanovna::generateMinorTicks(1.0, 1.0 + 1e-9, majors, 4);
    for (const double value : narrow) {
        QVERIFY(std::isfinite(value));
    }

    const auto inverted_majors = nanovna::generateNiceTicks(10.0, 0.0, 5, nanovna::TickKind::Linear);
    const auto inverted = nanovna::generateMinorTicks(10.0, 0.0, inverted_majors, 4);
    QVERIFY(!inverted.empty());
    for (const double value : inverted) {
        QVERIFY(value > 0.0);
        QVERIFY(value < 10.0);
    }

    const auto degenerate = nanovna::generateMinorTicks(2.0, 2.0, inverted_majors, 4);
    QVERIFY(degenerate.empty());
}

void TestAxisSettings::minorTicksNonFinite()
{
    nanovna::AxisTick tick;
    tick.value = 1.0;
    const std::vector<nanovna::AxisTick> majors{tick};
    QVERIFY(nanovna::generateMinorTicks(std::numeric_limits<double>::quiet_NaN(), 10.0, majors, 4).empty());
    QVERIFY(nanovna::generateMinorTicks(0.0, std::numeric_limits<double>::infinity(), majors, 4).empty());

    nanovna::AxisTick bad;
    bad.value = std::numeric_limits<double>::quiet_NaN();
    nanovna::AxisTick a;
    a.value = 0.0;
    nanovna::AxisTick b;
    b.value = 10.0;
    const auto minors = nanovna::generateMinorTicks(0.0, 10.0, {a, bad, b}, 4);
    QCOMPARE(static_cast<int>(minors.size()), 4);
}

void TestAxisSettings::hitTestSixZonesAndMisses()
{
    const double left = 80.0;
    const double top = 40.0;
    const double width = 300.0;
    const double height = 180.0;
    const double widget_w = 420.0;
    const double widget_h = 260.0;
    const double bottom = top + height;
    const double right = left + width;

    QCOMPARE(nanovna::hitTestAxisRegion(left + 10.0, bottom + 8.0, left, top, width, height, widget_w, widget_h),
             nanovna::AxisRegion::XAxisLower);
    QCOMPARE(nanovna::hitTestAxisRegion(left + width * 0.5, bottom + 8.0, left, top, width, height, widget_w,
                                        widget_h),
             nanovna::AxisRegion::XAxisMiddle);
    QCOMPARE(nanovna::hitTestAxisRegion(right - 10.0, bottom + 8.0, left, top, width, height, widget_w, widget_h),
             nanovna::AxisRegion::XAxisUpper);

    QCOMPARE(nanovna::hitTestAxisRegion(left - 8.0, bottom - 10.0, left, top, width, height, widget_w, widget_h),
             nanovna::AxisRegion::YAxisLower);
    QCOMPARE(nanovna::hitTestAxisRegion(left - 8.0, top + height * 0.5, left, top, width, height, widget_w,
                                        widget_h),
             nanovna::AxisRegion::YAxisMiddle);
    QCOMPARE(nanovna::hitTestAxisRegion(left - 8.0, top + 10.0, left, top, width, height, widget_w, widget_h),
             nanovna::AxisRegion::YAxisUpper);

    QCOMPARE(nanovna::hitTestAxisRegion(left + 20.0, top + 20.0, left, top, width, height, widget_w, widget_h),
             nanovna::AxisRegion::None);
    QCOMPARE(nanovna::hitTestAxisRegion(-4.0, bottom + 8.0, left, top, width, height, widget_w, widget_h),
             nanovna::AxisRegion::None);
    QCOMPARE(nanovna::hitTestAxisRegion(left + 10.0, widget_h + 5.0, left, top, width, height, widget_w, widget_h),
             nanovna::AxisRegion::None);
}

void TestAxisSettings::dragMiddlePanPreservesSpan()
{
    const nanovna::AxisLimits next =
        nanovna::applyAxisZoneDrag(0.0, 10.0, nanovna::AxisDragZone::Middle, 30.0, 300.0);
    QCOMPARE(next.max - next.min, 10.0);
    QVERIFY(next.min < 0.0);
    QVERIFY(std::isfinite(next.min));
    QVERIFY(std::isfinite(next.max));
}

void TestAxisSettings::dragLowerKeepsMaxAndMinLessThanMax()
{
    const nanovna::AxisLimits expanded =
        nanovna::applyAxisZoneDrag(0.0, 10.0, nanovna::AxisDragZone::Lower, 40.0, 300.0);
    QCOMPARE(expanded.max, 10.0);
    QVERIFY(expanded.min < 0.0);
    QVERIFY(expanded.min < expanded.max);

    const nanovna::AxisLimits compressed =
        nanovna::applyAxisZoneDrag(0.0, 10.0, nanovna::AxisDragZone::Lower, -80.0, 300.0);
    QCOMPARE(compressed.max, 10.0);
    QVERIFY(compressed.min > 0.0);
    QVERIFY(compressed.min < compressed.max);

    const nanovna::AxisLimits crushed =
        nanovna::applyAxisZoneDrag(0.0, 10.0, nanovna::AxisDragZone::Lower, -1.0e6, 300.0, 0.5);
    QCOMPARE(crushed.max, 10.0);
    QVERIFY(crushed.max - crushed.min >= 0.5 - 1e-12);
    QVERIFY(crushed.min < crushed.max);
}

void TestAxisSettings::dragUpperKeepsMinAndMaxGreaterThanMin()
{
    const nanovna::AxisLimits expanded =
        nanovna::applyAxisZoneDrag(0.0, 10.0, nanovna::AxisDragZone::Upper, -40.0, 300.0);
    QCOMPARE(expanded.min, 0.0);
    QVERIFY(expanded.max > 10.0);
    QVERIFY(expanded.max > expanded.min);

    const nanovna::AxisLimits compressed =
        nanovna::applyAxisZoneDrag(0.0, 10.0, nanovna::AxisDragZone::Upper, 80.0, 300.0);
    QCOMPARE(compressed.min, 0.0);
    QVERIFY(compressed.max < 10.0);
    QVERIFY(compressed.max > compressed.min);

    const nanovna::AxisLimits crushed =
        nanovna::applyAxisZoneDrag(0.0, 10.0, nanovna::AxisDragZone::Upper, 1.0e6, 300.0, 0.5);
    QCOMPARE(crushed.min, 0.0);
    QVERIFY(crushed.max - crushed.min >= 0.5 - 1e-12);
    QVERIFY(crushed.max > crushed.min);
}

void TestAxisSettings::dragExtremeStaysFinite()
{
    const nanovna::AxisLimits pan =
        nanovna::applyAxisZoneDrag(-1.0e6, 1.0e6, nanovna::AxisDragZone::Middle, 1.0e9, 10.0);
    QVERIFY(std::isfinite(pan.min));
    QVERIFY(std::isfinite(pan.max));
    QVERIFY(pan.max > pan.min);

    const nanovna::AxisLimits lower =
        nanovna::applyAxisZoneDrag(0.0, 1.0, nanovna::AxisDragZone::Lower, 1.0e9, 1.0);
    QVERIFY(std::isfinite(lower.min));
    QVERIFY(std::isfinite(lower.max));
    QVERIFY(lower.max > lower.min);

    const nanovna::AxisLimits bad = nanovna::applyAxisZoneDrag(std::numeric_limits<double>::quiet_NaN(), 4.0,
                                                              nanovna::AxisDragZone::Upper, 10.0, 100.0);
    QVERIFY(std::isfinite(bad.min));
    QVERIFY(std::isfinite(bad.max));
    QVERIFY(bad.max > bad.min);
}

void TestAxisSettings::minorTicksWithOneMajorAndOutsideEdges()
{
    nanovna::AxisTick only;
    only.value = 5.0;
    const auto one = nanovna::generateMinorTicks(0.0, 10.0, {only}, 4);
    QVERIFY(!one.empty());
    bool below = false;
    bool above = false;
    for (const double value : one) {
        QVERIFY(value > 0.0);
        QVERIFY(value < 10.0);
        QVERIFY(std::abs(value - 5.0) > 1e-9);
        below = below || value < 5.0;
        above = above || value > 5.0;
    }
    QVERIFY(below);
    QVERIFY(above);

    nanovna::AxisTick a;
    a.value = 2.0;
    nanovna::AxisTick b;
    b.value = 8.0;
    const auto edged = nanovna::generateMinorTicks(0.0, 10.0, {a, b}, 4);
    QVERIFY(!edged.empty());
    bool left_of_first = false;
    bool right_of_last = false;
    for (const double value : edged) {
        left_of_first = left_of_first || value < 2.0;
        right_of_last = right_of_last || value > 8.0;
    }
    QVERIFY(left_of_first);
    QVERIFY(right_of_last);
}

void TestAxisSettings::frequencyPanTowardZeroPreservesSpan()
{
    nanovna::ChartViewport viewport;
    viewport.setFrequencyAxisLimits(true);
    viewport.setPlotRect({0.0, 0.0, 200.0, 100.0});
    viewport.setHomeBounds({5.0e4, 9.0e8, -10.0, 10.0});
    viewport.reset();
    const double span = viewport.xSpan();
    viewport.setXBounds(-1.0e6, span - 1.0e6);
    QCOMPARE(viewport.xMin(), -1.0e6);
    QCOMPARE(viewport.xMax(), span - 1.0e6);
    QCOMPARE(viewport.xSpan(), span);
}

void TestAxisSettings::frequencyViewportAllowsNegativeX()
{
    nanovna::ChartViewport viewport;
    viewport.setFrequencyAxisLimits(true);
    viewport.setPlotRect({0.0, 0.0, 200.0, 100.0});
    viewport.setHomeBounds({0.0, 1.0e6, -10.0, 10.0});
    viewport.reset();
    viewport.setXBounds(-5.0e7, 9.0e8);
    QCOMPARE(viewport.xMin(), -5.0e7);
    QCOMPARE(viewport.xMax(), 9.0e8);
    viewport.panPixels(40.0, 0.0);
    QVERIFY(viewport.xMin() < -5.0e7);
    QVERIFY(viewport.xMax() > viewport.xMin());
    viewport.zoomToBox(0.0, 0.0, 40.0, 100.0);
    QVERIFY(viewport.xMin() < 0.0);
    QVERIFY(viewport.xMax() > viewport.xMin());
}

void TestAxisSettings::minorTicksUseRealMajorStepWithOneMajor()
{
    const auto majors = nanovna::generateNiceTicks(4.6e8, 5.4e8, 2, nanovna::TickKind::FrequencyHz);
    QCOMPARE(majors.size(), static_cast<std::size_t>(1));
    QCOMPARE(majors.front().value, 5.0e8);
    const double step = nanovna::niceTickStep(4.6e8, 5.4e8, 2);
    QCOMPARE(step, 5.0e7);
    const auto minors = nanovna::generateMinorTicks(4.6e8, 5.4e8, majors, 4, step);
    QVERIFY(!minors.empty());
    bool saw_490 = false;
    bool saw_510 = false;
    for (const double value : minors) {
        QVERIFY(value > 4.6e8);
        QVERIFY(value < 5.4e8);
        QVERIFY(std::abs(value - 5.0e8) > 1.0);
        if (std::abs(value - 4.9e8) < 1.0) {
            saw_490 = true;
        }
        if (std::abs(value - 5.1e8) < 1.0) {
            saw_510 = true;
        }
    }
    QVERIFY(saw_490);
    QVERIFY(saw_510);
}

void TestAxisSettings::extremeStretchClampsToMinSpan()
{
    const nanovna::AxisLimits crushed =
        nanovna::applyAxisZoneDrag(0.0, 10.0, nanovna::AxisDragZone::Lower, -1.0e9, 10.0, 0.5);
    QCOMPARE(crushed.max, 10.0);
    QVERIFY(std::abs((crushed.max - crushed.min) - 0.5) < 1e-9);
}

void TestAxisSettings::jmpDataPullDirectionsAllZones()
{
    const nanovna::AxisLimits x_middle =
        nanovna::applyAxisZoneDrag(0.0, 10.0, nanovna::AxisDragZone::Middle, 30.0, 300.0);
    QCOMPARE(x_middle.max - x_middle.min, 10.0);
    QVERIFY(x_middle.min < 0.0);
    QVERIFY(x_middle.max < 10.0);

    const nanovna::AxisLimits x_lower =
        nanovna::applyAxisZoneDrag(0.0, 10.0, nanovna::AxisDragZone::Lower, 40.0, 300.0);
    QCOMPARE(x_lower.max, 10.0);
    QVERIFY(x_lower.min < 0.0);

    const nanovna::AxisLimits x_upper =
        nanovna::applyAxisZoneDrag(0.0, 10.0, nanovna::AxisDragZone::Upper, -40.0, 300.0);
    QCOMPARE(x_upper.min, 0.0);
    QVERIFY(x_upper.max > 10.0);

    const nanovna::AxisLimits y_middle_down =
        nanovna::applyAxisZoneDrag(-10.0, 10.0, nanovna::AxisDragZone::Middle, -18.0, 180.0);
    QCOMPARE(y_middle_down.max - y_middle_down.min, 20.0);
    QVERIFY(y_middle_down.min > -10.0);
    QVERIFY(y_middle_down.max > 10.0);

    const nanovna::AxisLimits y_upper_down =
        nanovna::applyAxisZoneDrag(-10.0, 10.0, nanovna::AxisDragZone::Upper, -20.0, 180.0);
    QCOMPARE(y_upper_down.min, -10.0);
    QVERIFY(y_upper_down.max > 10.0);

    const nanovna::AxisLimits y_lower_up =
        nanovna::applyAxisZoneDrag(-10.0, 10.0, nanovna::AxisDragZone::Lower, 20.0, 180.0);
    QCOMPARE(y_lower_up.max, 10.0);
    QVERIFY(y_lower_up.min < -10.0);

    const nanovna::AxisLimits right_middle =
        nanovna::applyAxisZoneDrag(-2.0, 2.0, nanovna::AxisDragZone::Middle, -18.0, 180.0);
    QCOMPARE(right_middle.max - right_middle.min, 4.0);
    QVERIFY(right_middle.min > -2.0);

    const nanovna::AxisLimits right_upper =
        nanovna::applyAxisZoneDrag(-2.0, 2.0, nanovna::AxisDragZone::Upper, -20.0, 180.0);
    QCOMPARE(right_upper.min, -2.0);
    QVERIFY(right_upper.max > 2.0);

    const nanovna::AxisLimits right_lower =
        nanovna::applyAxisZoneDrag(-2.0, 2.0, nanovna::AxisDragZone::Lower, 20.0, 180.0);
    QCOMPARE(right_lower.max, 2.0);
    QVERIFY(right_lower.min < -2.0);
}

void TestAxisSettings::negativeFrequencyTickLabelsKeepMinus()
{
    QCOMPARE(nanovna::formatFrequencyTick(-5.0e7, 5.0e6), QStringLiteral("-50M"));
    QCOMPARE(nanovna::formatFrequencyTick(-1.0e5, 1.0e4), QStringLiteral("-100k"));
    QCOMPARE(nanovna::formatFrequencyTick(-4.5e7, 5.0e6), QStringLiteral("-45M"));
    QVERIFY(nanovna::formatFrequencyTick(-5.0e7, 0.0).startsWith(QLatin1Char('-')));
    QCOMPARE(nanovna::formatLinearTick(-1.25, 0.05), QStringLiteral("-1.25"));
    QCOMPARE(nanovna::formatLinearTick(-3.0, 1.0), QStringLiteral("-3"));
    QCOMPARE(nanovna::formatLinearTick(-0.04, 0.1), QStringLiteral("0"));
    QCOMPARE(nanovna::formatFrequencyTick(-100.0, 1.0e7), QStringLiteral("0M"));

    const auto ticks = nanovna::generateNiceTicks(-2.0e8, 2.0e8, 4, nanovna::TickKind::FrequencyHz);
    QVERIFY(ticks.size() >= 2);
    bool saw_negative = false;
    for (const nanovna::AxisTick &tick : ticks) {
        QVERIFY(!tick.label.isEmpty());
        if (tick.value < 0.0) {
            saw_negative = true;
            QVERIFY2(tick.label.startsWith(QLatin1Char('-')), qPrintable(tick.label));
            QVERIFY(!tick.label.contains(QStringLiteral("--")));
        }
    }
    QVERIFY(saw_negative);
}

void TestAxisSettings::seriesBoundsPadXByFivePercent()
{
    std::vector<nanovna::ChartPoint> sweep{
        {5.0e4, -10.0, 50'000},
        {9.0e8, 0.0, 900'000'000},
    };
    const nanovna::DataBounds padded = nanovna::seriesBounds(sweep, 0.05, 1.0);
    const double span = 9.0e8 - 5.0e4;
    QVERIFY(std::abs(padded.x_min - (5.0e4 - 0.05 * span)) < 1.0);
    QVERIFY(std::abs(padded.x_max - (9.0e8 + 0.05 * span)) < 1.0);
    QVERIFY(padded.x_min < 0.0);
    QVERIFY(padded.y_min < -10.0);
    QVERIFY(padded.y_max > 0.0);

    const nanovna::DataBounds unpadded = nanovna::seriesBounds(sweep, 0.0, 1.0);
    QCOMPARE(unpadded.x_min, 5.0e4);
    QCOMPARE(unpadded.x_max, 9.0e8);
}

QTEST_MAIN(TestAxisSettings)
#include "test_axis_settings.moc"
