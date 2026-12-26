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

#include "ui/charts/ChartTheme.hpp"
#include "ui/charts/TraceStyle.hpp"

#include <QColor>
#include <QtTest>

#include <cmath>
#include <limits>

class TestTraceStyle : public QObject
{
    Q_OBJECT

private slots:
    void defaultsMatchDaqPalette();
    void equalityAndResolvedMarkerColor();
    void clampAndSanitize();
    void gnomeHigPaletteIntegrity();
    void dashPatterns();
    void enumNameRoundTrip();
};

void TestTraceStyle::defaultsMatchDaqPalette()
{
    const nanovna::TraceStyle dark_primary = nanovna::defaultPrimaryTraceStyle(nanovna::ChartThemeMode::Dark);
    const nanovna::TraceStyle dark_reference =
        nanovna::defaultReferenceTraceStyle(nanovna::ChartThemeMode::Dark);
    QCOMPARE(dark_primary.lineColor, QColor(0x99, 0xc1, 0xf1));
    QCOMPARE(dark_reference.lineColor, QColor(0xf8, 0xe4, 0x5c));
    QCOMPARE(dark_primary.lineWidth, nanovna::kTraceLineWidthDefault);
    QCOMPARE(dark_reference.lineWidth, 1.8);
    QVERIFY(dark_primary.connected);
    QCOMPARE(dark_primary.markerShape, nanovna::PointMarkerShape::None);
    QCOMPARE(dark_primary.markerSize, nanovna::kTraceMarkerSizeDefault);
    QVERIFY(dark_primary.markerUsesLineColor);

    const nanovna::TraceStyle light_primary =
        nanovna::defaultPrimaryTraceStyle(nanovna::ChartThemeMode::Light);
    const nanovna::TraceStyle light_reference =
        nanovna::defaultReferenceTraceStyle(nanovna::ChartThemeMode::Light);
    QCOMPARE(light_primary.lineColor, QColor(0x1a, 0x5f, 0xb4));
    QCOMPARE(light_reference.lineColor, QColor(0xe5, 0xa5, 0x0a));

    QCOMPARE(nanovna::daqPrimaryColor(nanovna::ChartThemeMode::Dark, 0), QColor(0xf8, 0xe4, 0x5c));
    QCOMPARE(nanovna::daqPrimaryColor(nanovna::ChartThemeMode::Dark, 1), QColor(0x99, 0xc1, 0xf1));
    QCOMPARE(nanovna::daqPrimaryColor(nanovna::ChartThemeMode::Dark, 2), QColor(0x57, 0xe3, 0x89));
    QCOMPARE(nanovna::daqPrimaryColor(nanovna::ChartThemeMode::Dark, 3), QColor(0xf6, 0x61, 0x51));
    QCOMPARE(nanovna::daqSecondaryColor(nanovna::ChartThemeMode::Dark, 0), QColor(0xe5, 0xa5, 0x0a));
    QCOMPARE(nanovna::daqSecondaryColor(nanovna::ChartThemeMode::Dark, 1), QColor(0x1a, 0x5f, 0xb4));
    QCOMPARE(nanovna::daqSecondaryColor(nanovna::ChartThemeMode::Dark, 2), QColor(0x26, 0xa2, 0x69));
    QCOMPARE(nanovna::daqSecondaryColor(nanovna::ChartThemeMode::Dark, 3), QColor(0xa5, 0x1d, 0x2d));

    QCOMPARE(nanovna::daqPrimaryColor(nanovna::ChartThemeMode::Light, 0), QColor(0x1a, 0x5f, 0xb4));
    QCOMPARE(nanovna::daqPrimaryColor(nanovna::ChartThemeMode::Light, 1), QColor(0x26, 0xa2, 0x69));
    QCOMPARE(nanovna::daqPrimaryColor(nanovna::ChartThemeMode::Light, 2), QColor(0xa5, 0x1d, 0x2d));
    QCOMPARE(nanovna::daqPrimaryColor(nanovna::ChartThemeMode::Light, 3), QColor(0xe5, 0xa5, 0x0a));

    const nanovna::ChartTheme dark = nanovna::ChartTheme::dark();
    QCOMPARE(dark.live_trace, dark_primary.lineColor);
    QCOMPARE(dark.reference_trace, dark_reference.lineColor);
    const nanovna::ChartTheme light = nanovna::ChartTheme::light();
    QCOMPARE(light.live_trace, light_primary.lineColor);
    QCOMPARE(light.reference_trace, light_reference.lineColor);
}

void TestTraceStyle::equalityAndResolvedMarkerColor()
{
    nanovna::TraceStyle a = nanovna::defaultPrimaryTraceStyle(nanovna::ChartThemeMode::Dark);
    nanovna::TraceStyle b = a;
    QVERIFY(a == b);
    b.lineWidth = 3.0;
    QVERIFY(a != b);

    a.markerUsesLineColor = true;
    a.markerColor = QColor(0xff, 0x00, 0x00);
    QCOMPARE(a.resolvedMarkerColor(), a.lineColor);
    a.markerUsesLineColor = false;
    QCOMPARE(a.resolvedMarkerColor(), QColor(0xff, 0x00, 0x00));
}

void TestTraceStyle::clampAndSanitize()
{
    QCOMPARE(nanovna::clampTraceLineWidth(0.1), nanovna::kTraceLineWidthMin);
    QCOMPARE(nanovna::clampTraceLineWidth(9.0), nanovna::kTraceLineWidthMax);
    QCOMPARE(nanovna::clampTraceLineWidth(std::numeric_limits<double>::quiet_NaN()),
             nanovna::kTraceLineWidthDefault);
    QCOMPARE(nanovna::clampTraceMarkerSize(1.0), nanovna::kTraceMarkerSizeMin);
    QCOMPARE(nanovna::clampTraceMarkerSize(20.0), nanovna::kTraceMarkerSizeMax);

    const nanovna::TraceStyle fallback = nanovna::defaultPrimaryTraceStyle(nanovna::ChartThemeMode::Dark);
    nanovna::TraceStyle dirty = fallback;
    dirty.lineColor = QColor();
    dirty.lineWidth = 99.0;
    dirty.markerSize = -4.0;
    dirty.markerColor = QColor();
    const nanovna::TraceStyle clean = nanovna::sanitizeTraceStyle(dirty, fallback);
    QCOMPARE(clean.lineColor, fallback.lineColor);
    QCOMPARE(clean.lineWidth, nanovna::kTraceLineWidthMax);
    QCOMPARE(clean.markerSize, nanovna::kTraceMarkerSizeMin);
    QVERIFY(clean.markerColor.isValid());
}

void TestTraceStyle::gnomeHigPaletteIntegrity()
{
    QCOMPARE(nanovna::kGnomeHigColumns, 9);
    QCOMPARE(nanovna::kGnomeHigRows, 5);
    QCOMPARE(nanovna::kGnomeHigSwatchCount, 45);
    QCOMPARE(static_cast<int>(nanovna::gnomeHigPalette().size()), 45);

    QCOMPARE(nanovna::gnomeHigSwatch(0, 0), QColor(0x99, 0xc1, 0xf1));
    QCOMPARE(nanovna::gnomeHigSwatch(0, 4), QColor(0x1a, 0x5f, 0xb4));
    QCOMPARE(nanovna::gnomeHigSwatch(1, 1), QColor(0x57, 0xe3, 0x89));
    QCOMPARE(nanovna::gnomeHigSwatch(1, 4), QColor(0x26, 0xa2, 0x69));
    QCOMPARE(nanovna::gnomeHigSwatch(2, 1), QColor(0xf8, 0xe4, 0x5c));
    QCOMPARE(nanovna::gnomeHigSwatch(2, 4), QColor(0xe5, 0xa5, 0x0a));
    QCOMPARE(nanovna::gnomeHigSwatch(3, 0), QColor(0xff, 0xbe, 0x6f));
    QCOMPARE(nanovna::gnomeHigSwatch(3, 4), QColor(0xc6, 0x46, 0x00));
    QCOMPARE(nanovna::gnomeHigSwatch(4, 0), QColor(0xf6, 0x61, 0x51));
    QCOMPARE(nanovna::gnomeHigSwatch(4, 4), QColor(0xa5, 0x1d, 0x2d));
    QCOMPARE(nanovna::gnomeHigSwatch(5, 0), QColor(0xdc, 0x8a, 0xdd));
    QCOMPARE(nanovna::gnomeHigSwatch(6, 0), QColor(0xcd, 0xab, 0x8f));
    QCOMPARE(nanovna::gnomeHigSwatch(7, 0), QColor(0xff, 0xff, 0xff));
    QCOMPARE(nanovna::gnomeHigSwatch(8, 4), QColor(0x00, 0x00, 0x00));

    QVERIFY(nanovna::gnomeHigContains(QColor(QStringLiteral("#99c1f1"))));
    QVERIFY(!nanovna::gnomeHigContains(QColor(QStringLiteral("#123456"))));
    QVERIFY(!nanovna::gnomeHigSwatch(-1, 0).isValid());
    QCOMPARE(nanovna::gnomeHigSwatchName(0, 0), QStringLiteral("Blue 1"));
}

void TestTraceStyle::dashPatterns()
{
    QVERIFY(nanovna::lineDashPattern(nanovna::LineStyle::Solid, 2.0).empty());
    QVERIFY(nanovna::lineDashPattern(nanovna::LineStyle::None, 2.0).empty());
    const auto dashed = nanovna::lineDashPattern(nanovna::LineStyle::Dashed, 2.0);
    QCOMPARE(dashed.size(), std::size_t{2});
    QVERIFY(dashed[0] > dashed[1]);
    const auto dotted = nanovna::lineDashPattern(nanovna::LineStyle::Dotted, 2.0);
    QCOMPARE(dotted.size(), std::size_t{2});
    QVERIFY(dotted[0] < dashed[0]);
}

void TestTraceStyle::enumNameRoundTrip()
{
    bool ok = false;
    QCOMPARE(nanovna::lineStyleFromName(QStringLiteral("Dashed"), &ok), nanovna::LineStyle::Dashed);
    QVERIFY(ok);
    QCOMPARE(nanovna::lineStyleFromName(QStringLiteral("nope"), &ok), nanovna::LineStyle::Solid);
    QVERIFY(!ok);
    QCOMPARE(nanovna::pointMarkerShapeFromName(QStringLiteral("Diamond"), &ok),
             nanovna::PointMarkerShape::Diamond);
    QVERIFY(ok);
    QCOMPARE(nanovna::colorFromHex(QStringLiteral("not-a-color"), QColor(0x11, 0x22, 0x33)),
             QColor(0x11, 0x22, 0x33));
    QCOMPARE(nanovna::colorToHex(QColor(0x99, 0xc1, 0xf1)), QStringLiteral("#99c1f1"));
}

QTEST_MAIN(TestTraceStyle)
#include "test_trace_style.moc"
