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
#include "ui/charts/ChartData.hpp"
#include "ui/charts/ChartViewport.hpp"
#include "ui/charts/OverlaySignal.hpp"
#include "ui/charts/TraceStyle.hpp"

#include <QtTest>

#include <cmath>
#include <limits>
#include <vector>

class TestOverlayMath : public QObject
{
    Q_OBJECT

private slots:
    void overlayNamesAndCorruptInts();
    void autoAxisMatchesUnitsAndHonorsOverride();
    void overlaySeriesUsesRequestedPortAndSkipsMissingS21();
    void realImagSeriesAndBoundsCoverBothCurves();
    void rightYHitTestThreeZones();
    void rightYDragLowerMiddleUpper();
    void rightYViewportResetRestoresAuto();
    void overlayDefaultUsesDaqSecondaryPalette();
};

namespace {

std::vector<nanovna::Datapoint> sampleS11()
{
    return {
        {1000000, 0.8, -0.1},
        {2000000, 0.2, 0.3},
        {3000000, 0.4, -0.2},
    };
}

std::vector<nanovna::Datapoint> sampleS21()
{
    return {
        {1000000, 0.1, 0.05},
        {2000000, 0.7, -0.2},
        {3000000, 0.3, 0.4},
    };
}

}  // namespace

void TestOverlayMath::overlayNamesAndCorruptInts()
{
    QCOMPARE(nanovna::overlaySignalName(nanovna::OverlaySignal::S11LogMag), QStringLiteral("S11 LogMag"));
    QCOMPARE(nanovna::overlaySignalFromInt(-3), nanovna::OverlaySignal::None);
    QCOMPARE(nanovna::overlaySignalFromInt(99), nanovna::OverlaySignal::None);
    QCOMPARE(nanovna::overlayAxisFromInt(7), nanovna::OverlayAxis::AutoMatchUnits);
    nanovna::PaneOverlaySettings dirty;
    dirty.signal = static_cast<nanovna::OverlaySignal>(42);
    dirty.axis = static_cast<nanovna::OverlayAxis>(9);
    const nanovna::PaneOverlaySettings clean = nanovna::sanitizePaneOverlaySettings(dirty);
    QCOMPARE(clean.signal, nanovna::OverlaySignal::None);
    QCOMPARE(clean.axis, nanovna::OverlayAxis::AutoMatchUnits);
}

void TestOverlayMath::autoAxisMatchesUnitsAndHonorsOverride()
{
    const nanovna::OverlayUnitContext context;
    QCOMPARE(nanovna::resolveOverlayAxis(nanovna::SignalUnit::Decibel, nanovna::OverlaySignal::S21LogMag,
                                         nanovna::OverlayAxis::AutoMatchUnits, context),
             nanovna::ResolvedOverlayAxis::LeftY);
    QCOMPARE(nanovna::resolveOverlayAxis(nanovna::SignalUnit::Decibel, nanovna::OverlaySignal::S11Phase,
                                         nanovna::OverlayAxis::AutoMatchUnits, context),
             nanovna::ResolvedOverlayAxis::RightY);
    QCOMPARE(nanovna::resolveOverlayAxis(nanovna::SignalUnit::Decibel, nanovna::OverlaySignal::S21LogMag,
                                         nanovna::OverlayAxis::RightY, context),
             nanovna::ResolvedOverlayAxis::RightY);
    QCOMPARE(nanovna::resolveOverlayAxis(nanovna::SignalUnit::Decibel, nanovna::OverlaySignal::S11Phase,
                                         nanovna::OverlayAxis::LeftY, context),
             nanovna::ResolvedOverlayAxis::LeftY);
    QCOMPARE(nanovna::resolveOverlayAxis(nanovna::SignalUnit::Degrees, nanovna::OverlaySignal::S21Phase,
                                         nanovna::OverlayAxis::AutoMatchUnits, context),
             nanovna::ResolvedOverlayAxis::LeftY);
}

void TestOverlayMath::overlaySeriesUsesRequestedPortAndSkipsMissingS21()
{
    const auto s11 = sampleS11();
    const auto s21 = sampleS21();
    const nanovna::OverlayUnitContext context;
    const auto log_s21 = nanovna::overlaySignalSeries(nanovna::OverlaySignal::S21LogMag, s11, s21, context);
    QCOMPARE(static_cast<int>(log_s21.size()), 3);
    QCOMPARE(log_s21.front().y, s21.front().gain());

    const auto missing = nanovna::overlaySignalSeries(nanovna::OverlaySignal::S21Phase, s11, {}, context);
    QVERIFY(missing.empty());

    const auto real = nanovna::overlaySignalSeries(nanovna::OverlaySignal::S11Real, s11, s21, context);
    QCOMPARE(real[1].y, s11[1].re);
}

void TestOverlayMath::realImagSeriesAndBoundsCoverBothCurves()
{
    const auto s11 = sampleS11();
    const auto re = nanovna::realSeries(s11);
    const auto im = nanovna::imagSeries(s11);
    QCOMPARE(re[0].y, 0.8);
    QCOMPARE(im[0].y, -0.1);

    std::vector<nanovna::ChartPoint> combined = re;
    combined.insert(combined.end(), im.begin(), im.end());
    const nanovna::DataBounds bounds = nanovna::seriesBounds(combined, 0.0, 0.0);
    QVERIFY(bounds.y_min <= -0.2);
    QVERIFY(bounds.y_max >= 0.8);

    nanovna::Datapoint bad;
    bad.freq_hz = 4000000;
    bad.re = std::numeric_limits<double>::quiet_NaN();
    bad.im = std::numeric_limits<double>::infinity();
    const auto safe_re = nanovna::realSeries({bad});
    const auto safe_im = nanovna::imagSeries({bad});
    QVERIFY(!std::isfinite(safe_re.front().y));
    QVERIFY(!std::isfinite(safe_im.front().y));
    const nanovna::DataBounds safe_bounds = nanovna::seriesBounds(safe_re, 0.05, 0.0);
    QVERIFY(std::isfinite(safe_bounds.y_min));
    QVERIFY(std::isfinite(safe_bounds.y_max));
}

void TestOverlayMath::rightYHitTestThreeZones()
{
    const double left = 80.0;
    const double top = 40.0;
    const double width = 300.0;
    const double height = 180.0;
    const double widget_w = 460.0;
    const double widget_h = 260.0;
    const double right = left + width;

    QCOMPARE(nanovna::hitTestAxisRegion(right + 8.0, top + 10.0, left, top, width, height, widget_w, widget_h,
                                        true),
             nanovna::AxisRegion::YRightAxisUpper);
    QCOMPARE(nanovna::hitTestAxisRegion(right + 8.0, top + height * 0.5, left, top, width, height, widget_w,
                                        widget_h, true),
             nanovna::AxisRegion::YRightAxisMiddle);
    QCOMPARE(nanovna::hitTestAxisRegion(right + 8.0, top + height - 10.0, left, top, width, height, widget_w,
                                        widget_h, true),
             nanovna::AxisRegion::YRightAxisLower);
    QCOMPARE(nanovna::hitTestAxisRegion(right + 8.0, top + 10.0, left, top, width, height, widget_w, widget_h,
                                        false),
             nanovna::AxisRegion::None);
    QVERIFY(nanovna::axisRegionIsYRight(nanovna::AxisRegion::YRightAxisMiddle));
    QVERIFY(!nanovna::axisRegionIsYLeft(nanovna::AxisRegion::YRightAxisMiddle));
}

void TestOverlayMath::rightYDragLowerMiddleUpper()
{
    const nanovna::AxisLimits lower =
        nanovna::applyAxisZoneDrag(-10.0, 10.0, nanovna::AxisDragZone::Lower, 20.0, 180.0);
    QCOMPARE(lower.max, 10.0);
    QVERIFY(lower.min < -10.0);

    const nanovna::AxisLimits middle =
        nanovna::applyAxisZoneDrag(-10.0, 10.0, nanovna::AxisDragZone::Middle, 18.0, 180.0);
    QCOMPARE(middle.max - middle.min, 20.0);
    QVERIFY(middle.min < -10.0);
    QVERIFY(middle.max < 10.0);

    const nanovna::AxisLimits upper =
        nanovna::applyAxisZoneDrag(-10.0, 10.0, nanovna::AxisDragZone::Upper, -20.0, 180.0);
    QCOMPARE(upper.min, -10.0);
    QVERIFY(upper.max > 10.0);
}

void TestOverlayMath::rightYViewportResetRestoresAuto()
{
    nanovna::ChartViewport viewport;
    viewport.setRightYHome(-2.0, 2.0);
    QVERIFY(viewport.autoRangeRightY());
    QCOMPARE(viewport.rightYMin(), -2.0);
    viewport.setRightYBounds(-1.0, 1.0);
    QVERIFY(!viewport.autoRangeRightY());
    viewport.reset();
    QVERIFY(viewport.autoRangeRightY());
    QCOMPARE(viewport.rightYMin(), -2.0);
    QCOMPARE(viewport.rightYMax(), 2.0);
}

void TestOverlayMath::overlayDefaultUsesDaqSecondaryPalette()
{
    const nanovna::TraceStyle dark = nanovna::defaultOverlayTraceStyle(nanovna::ChartThemeMode::Dark);
    QCOMPARE(dark.lineColor, QColor(0xe5, 0xa5, 0x0a));
    const nanovna::TraceStyle light = nanovna::defaultOverlayTraceStyle(nanovna::ChartThemeMode::Light);
    QCOMPARE(light.lineColor, QColor(0xa5, 0x1d, 0x2d));
}

QTEST_GUILESS_MAIN(TestOverlayMath)
#include "test_overlay_math.moc"
