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

#include "ui/charts/HoverReadout.hpp"
#include "ui/charts/SmithGridMath.hpp"

#include <QtTest>

#include <cmath>
#include <vector>

class TestSmithGeometry : public QObject
{
    Q_OBJECT

private slots:
    void resistanceCircles();
    void reactanceCircles();
    void admittanceCircles();
    void unitCircleIntersections();
    void gammaPixelRoundTrip();
    void zoomedPan();
    void nearestHit();
};

void TestSmithGeometry::resistanceCircles()
{
    const nanovna::SmithCircle r0 = nanovna::resistanceCircle(0.0);
    QVERIFY(r0.valid);
    QCOMPARE(r0.cx, 0.0);
    QCOMPARE(r0.cy, 0.0);
    QCOMPARE(r0.radius, 1.0);

    const nanovna::SmithCircle r1 = nanovna::resistanceCircle(1.0);
    QVERIFY(std::abs(r1.cx - 0.5) < 1e-12);
    QVERIFY(std::abs(r1.radius - 0.5) < 1e-12);

    const nanovna::SmithCircle r2 = nanovna::resistanceCircle(2.0);
    QVERIFY(std::abs(r2.cx - 2.0 / 3.0) < 1e-12);
    QVERIFY(std::abs(r2.radius - 1.0 / 3.0) < 1e-12);
}

void TestSmithGeometry::reactanceCircles()
{
    const nanovna::SmithCircle xp = nanovna::reactanceCircle(1.0);
    QVERIFY(xp.valid);
    QCOMPARE(xp.cx, 1.0);
    QCOMPARE(xp.cy, 1.0);
    QCOMPARE(xp.radius, 1.0);

    const nanovna::SmithCircle xn = nanovna::reactanceCircle(-2.0);
    QCOMPARE(xn.cx, 1.0);
    QCOMPARE(xn.cy, -0.5);
    QCOMPARE(xn.radius, 0.5);
}

void TestSmithGeometry::admittanceCircles()
{
    const nanovna::SmithCircle g1 = nanovna::conductanceCircle(1.0);
    QVERIFY(std::abs(g1.cx + 0.5) < 1e-12);
    QVERIFY(std::abs(g1.radius - 0.5) < 1e-12);

    const nanovna::SmithCircle b1 = nanovna::susceptanceCircle(1.0);
    QCOMPARE(b1.cx, -1.0);
    QCOMPARE(b1.cy, -1.0);
    QCOMPARE(b1.radius, 1.0);
}

void TestSmithGeometry::unitCircleIntersections()
{
    const nanovna::SmithArc arc = nanovna::clipReactanceArcToUnitCircle(1.0);
    QVERIFY(arc.valid);
    QVERIFY(std::abs(arc.end_gamma.real() - 1.0) < 1e-12);
    QVERIFY(std::abs(arc.end_gamma.imag()) < 1e-12);
    QVERIFY(std::abs(std::abs(arc.start_gamma) - 1.0) < 1e-12);
    QVERIFY(std::abs(arc.start_gamma.real()) < 1e-12);
    QVERIFY(std::abs(arc.start_gamma.imag() - 1.0) < 1e-12);

    const nanovna::SmithArc badmit = nanovna::clipSusceptanceArcToUnitCircle(1.0);
    QVERIFY(badmit.valid);
    QVERIFY(std::abs(badmit.end_gamma.real() + 1.0) < 1e-12);
}

void TestSmithGeometry::gammaPixelRoundTrip()
{
    nanovna::SmithView view;
    view.center_x = 120.0;
    view.center_y = 80.0;
    view.radius_px = 50.0;
    const nanovna::Complex gamma{0.3, -0.4};
    const nanovna::PixelPoint pixel = nanovna::gammaToPixel(gamma, view);
    const nanovna::Complex back = nanovna::pixelToGamma(pixel.x, pixel.y, view);
    QVERIFY(std::abs(back.real() - gamma.real()) < 1e-12);
    QVERIFY(std::abs(back.imag() - gamma.imag()) < 1e-12);
}

void TestSmithGeometry::zoomedPan()
{
    nanovna::SmithView view;
    view.center_x = 100.0;
    view.center_y = 100.0;
    view.radius_px = 80.0;
    const nanovna::Complex before = nanovna::pixelToGamma(130.0, 70.0, view);
    nanovna::smithZoomAroundCursor(&view, 130.0, 70.0, 0.5);
    const nanovna::Complex after = nanovna::pixelToGamma(130.0, 70.0, view);
    QVERIFY(std::abs(after.real() - before.real()) < 1e-9);
    QVERIFY(std::abs(after.imag() - before.imag()) < 1e-9);
    QVERIFY(view.zoom > 1.0);
    nanovna::smithPanPixels(&view, 10.0, -4.0);
    nanovna::smithReset(&view);
    QCOMPARE(view.zoom, 1.0);
    QCOMPARE(view.pan_re, 0.0);
}

void TestSmithGeometry::nearestHit()
{
    std::vector<nanovna::Datapoint> data{
        {1000000, 0.0, 0.0},
        {2000000, 0.5, 0.0},
        {3000000, 0.0, 0.5},
    };
    nanovna::SmithView view;
    view.center_x = 0.0;
    view.center_y = 0.0;
    view.radius_px = 100.0;
    const nanovna::PixelPoint pixel = nanovna::gammaToPixel(data[1].z(), view);
    const nanovna::HoverHit hit =
        nanovna::nearestSmithPoint(data, view, pixel.x + 1.0, pixel.y - 1.0);
    QVERIFY(hit.valid);
    QCOMPARE(hit.index, 1);
    QCOMPARE(hit.freq_hz, 2000000);
    QVERIFY(hit.vswr > 1.0);
    QVERIFY(!hit.text.isEmpty());
}

QTEST_GUILESS_MAIN(TestSmithGeometry)
#include "test_smith_geometry.moc"
