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
#include "ui/charts/TraceDash.hpp"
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
    void gnomeHigAllFortyFiveHexValues();
    void colorPalettesHaveFortyFiveOpaqueSwatches();
    void classicMaterialContainsPhase3AndAmber();
    void colorPaletteIdRoundTripAndFallback();
    void dashPatterns();
    void clippedDashesAtExtremeZoom();
    void singlePointFallbackDot();
    void perColorThemeRetarget();
    void enumNameRoundTrip();
    void pointShapeHiddenAndTertiaryDefaults();
    void filledCircleSerializationAndDrawModes();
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
    QCOMPARE(nanovna::clampTraceMarkerSize(0.1), nanovna::kTraceMarkerSizeMin);
    QCOMPARE(nanovna::clampTraceMarkerSize(0.5), 0.5);
    QCOMPARE(nanovna::clampTraceMarkerSize(1.0), 1.0);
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

void TestTraceStyle::gnomeHigAllFortyFiveHexValues()
{
    const char *hex[nanovna::kGnomeHigSwatchCount] = {
        "#99c1f1", "#62a0ea", "#3584e4", "#1c71d8", "#1a5fb4", "#8ff0a4", "#57e389", "#33d17a",
        "#2ec27e", "#26a269", "#f9f06b", "#f8e45c", "#f6d32d", "#f5c211", "#e5a50a", "#ffbe6f",
        "#ffa348", "#ff7800", "#e66100", "#c64600", "#f66151", "#ed333b", "#e01b24", "#c01c28",
        "#a51d2d", "#dc8add", "#c061cb", "#9141ac", "#813d9c", "#613583", "#cdab8f", "#b5835a",
        "#986a44", "#865e3c", "#63452c", "#ffffff", "#f6f5f4", "#deddda", "#c0bfbc", "#9a9996",
        "#77767b", "#5e5c64", "#3d3846", "#241f31", "#000000",
    };
    for (int column = 0; column < nanovna::kGnomeHigColumns; ++column) {
        for (int row = 0; row < nanovna::kGnomeHigRows; ++row) {
            const int index = column * nanovna::kGnomeHigRows + row;
            QCOMPARE(nanovna::colorToHex(nanovna::gnomeHigSwatch(column, row)),
                     QString::fromLatin1(hex[index]));
        }
    }
}

void TestTraceStyle::colorPalettesHaveFortyFiveOpaqueSwatches()
{
    QCOMPARE(nanovna::kColorPaletteColumns, 9);
    QCOMPARE(nanovna::kColorPaletteRows, 5);
    QCOMPARE(nanovna::kColorPaletteSwatchCount, 45);
    QCOMPARE(nanovna::kColorPaletteCount, 4);

    const char *gnome_hex[nanovna::kGnomeHigSwatchCount] = {
        "#99c1f1", "#62a0ea", "#3584e4", "#1c71d8", "#1a5fb4", "#8ff0a4", "#57e389", "#33d17a",
        "#2ec27e", "#26a269", "#f9f06b", "#f8e45c", "#f6d32d", "#f5c211", "#e5a50a", "#ffbe6f",
        "#ffa348", "#ff7800", "#e66100", "#c64600", "#f66151", "#ed333b", "#e01b24", "#c01c28",
        "#a51d2d", "#dc8add", "#c061cb", "#9141ac", "#813d9c", "#613583", "#cdab8f", "#b5835a",
        "#986a44", "#865e3c", "#63452c", "#ffffff", "#f6f5f4", "#deddda", "#c0bfbc", "#9a9996",
        "#77767b", "#5e5c64", "#3d3846", "#241f31", "#000000",
    };

    for (const nanovna::ColorPaletteId id : nanovna::colorPaletteIds()) {
        QCOMPARE(static_cast<int>(nanovna::colorPalette(id).size()), 45);
        QVERIFY(!nanovna::colorPaletteName(id).isEmpty());
        int opaque = 0;
        for (int column = 0; column < nanovna::kColorPaletteColumns; ++column) {
            int previous_luma = 1000;
            for (int row = 0; row < nanovna::kColorPaletteRows; ++row) {
                const QColor color = nanovna::colorPaletteSwatch(id, column, row);
                QVERIFY2(color.isValid(), qPrintable(nanovna::colorPaletteName(id)));
                QCOMPARE(color.alpha(), 255);
                QVERIFY(nanovna::colorPaletteContains(id, color));
                QVERIFY(!nanovna::colorPaletteSwatchName(id, column, row).isEmpty());
                const int luma = (color.red() * 299 + color.green() * 587 + color.blue() * 114) / 1000;
                QVERIFY2(luma < previous_luma,
                         qPrintable(QStringLiteral("%1 column %2 row %3")
                                        .arg(nanovna::colorPaletteName(id))
                                        .arg(column)
                                        .arg(row)));
                previous_luma = luma;
                ++opaque;
                if (id == nanovna::ColorPaletteId::GnomeHig) {
                    const int index = column * nanovna::kGnomeHigRows + row;
                    QCOMPARE(nanovna::colorToHex(color), QString::fromLatin1(gnome_hex[index]));
                    QCOMPARE(nanovna::gnomeHigSwatch(column, row), color);
                }
            }
        }
        QCOMPARE(opaque, 45);
        QVERIFY(!nanovna::colorPaletteSwatch(id, -1, 0).isValid());
        QVERIFY(!nanovna::colorPaletteContains(id, QColor()));
    }

    QCOMPARE(nanovna::colorPaletteName(nanovna::ColorPaletteId::ClassicMaterial),
             QStringLiteral("Classic Material"));
    QCOMPARE(nanovna::colorPaletteName(nanovna::ColorPaletteId::GnomeHig), QStringLiteral("GNOME HIG"));
    QCOMPARE(nanovna::colorPaletteName(nanovna::ColorPaletteId::Scientific),
             QStringLiteral("Scientific (Colorblind-Safe)"));
    QCOMPARE(nanovna::colorPaletteName(nanovna::ColorPaletteId::LabOscilloscope),
             QStringLiteral("Lab / Oscilloscope"));
}

void TestTraceStyle::classicMaterialContainsPhase3AndAmber()
{
    const nanovna::ColorPaletteId id = nanovna::ColorPaletteId::ClassicMaterial;
    QVERIFY(nanovna::colorPaletteContains(id, QColor(QStringLiteral("#ffc107"))));
    QVERIFY(nanovna::colorPaletteContains(id, QColor(QStringLiteral("#42a5f5"))));
    QVERIFY(nanovna::colorPaletteContains(id, QColor(QStringLiteral("#66bb6a"))));
    QVERIFY(nanovna::colorPaletteContains(id, QColor(QStringLiteral("#ef5350"))));
    QVERIFY(nanovna::colorPaletteContains(id, QColor(QStringLiteral("#ce93d8"))));
    QVERIFY(nanovna::colorPaletteContains(id, QColor(QStringLiteral("#26c6da"))));
    QVERIFY(nanovna::colorPaletteContains(id, QColor(QStringLiteral("#ff7043"))));
    QCOMPARE(nanovna::colorToHex(nanovna::colorPaletteSwatch(id, 0, 0)), QStringLiteral("#90caf9"));
    QCOMPARE(nanovna::colorToHex(nanovna::colorPaletteSwatch(id, 3, 3)), QStringLiteral("#ffc107"));
    QCOMPARE(nanovna::colorToHex(nanovna::colorPaletteSwatch(id, 8, 0)), QStringLiteral("#ffffff"));
    QCOMPARE(nanovna::colorToHex(nanovna::colorPaletteSwatch(id, 8, 4)), QStringLiteral("#263238"));
}

void TestTraceStyle::colorPaletteIdRoundTripAndFallback()
{
    for (const nanovna::ColorPaletteId id : nanovna::colorPaletteIds()) {
        bool ok = false;
        QCOMPARE(nanovna::colorPaletteFromKey(nanovna::colorPaletteKey(id), &ok), id);
        QVERIFY(ok);
        QCOMPARE(nanovna::colorPaletteFromKey(nanovna::colorPaletteName(id), &ok), id);
        QVERIFY(ok);
        QCOMPARE(nanovna::sanitizeColorPalette(id), id);
    }

    bool ok = true;
    QCOMPARE(nanovna::colorPaletteFromKey(QStringLiteral("not-a-palette"), &ok),
             nanovna::kDefaultColorPalette);
    QVERIFY(!ok);
    QCOMPARE(nanovna::colorPaletteFromKey(QStringLiteral(""), &ok), nanovna::kDefaultColorPalette);
    QVERIFY(!ok);
    QCOMPARE(nanovna::colorPaletteFromKey(QStringLiteral("99"), &ok), nanovna::kDefaultColorPalette);
    QVERIFY(!ok);
    QCOMPARE(nanovna::kDefaultColorPalette, nanovna::ColorPaletteId::ClassicMaterial);
    QCOMPARE(nanovna::sanitizeColorPalette(static_cast<nanovna::ColorPaletteId>(42)),
             nanovna::kDefaultColorPalette);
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

void TestTraceStyle::clippedDashesAtExtremeZoom()
{
    nanovna::PlotRect plot;
    plot.x = 40.0;
    plot.y = 20.0;
    plot.width = 400.0;
    plot.height = 240.0;
    const std::vector<nanovna::PixelPoint> pixels{
        {-1.0e7, 140.0},
        {1.0e7, 140.0},
    };
    const std::vector<char> valid{1, 1};
    const auto dashes = nanovna::generateClippedDashes(pixels, valid, plot, nanovna::LineStyle::Dashed, 2.0);
    QVERIFY(!dashes.empty());
    QVERIFY(dashes.size() < 200);
    for (const nanovna::DashSegment &segment : dashes) {
        QVERIFY(segment.start.x >= plot.x - 8.0);
        QVERIFY(segment.end.x <= plot.x + plot.width + 8.0);
        QVERIFY(std::isfinite(segment.start.x));
        QVERIFY(std::isfinite(segment.end.x));
    }

    const nanovna::ClippedSegment clipped =
        nanovna::clipSegmentToRect(pixels[0], pixels[1], plot, 4.0);
    QVERIFY(clipped.visible);
    QVERIFY(clipped.skipped_before > 1.0e6);
    QVERIFY(clipped.skipped_after > 1.0e6);
}

void TestTraceStyle::singlePointFallbackDot()
{
    nanovna::TraceStyle style = nanovna::defaultPrimaryTraceStyle(nanovna::ChartThemeMode::Dark);
    QVERIFY(nanovna::cartesianTraceNeedsFallbackDot(1, style));
    QVERIFY(!nanovna::cartesianTraceNeedsFallbackDot(2, style));
    style.markerShape = nanovna::PointMarkerShape::Circle;
    QVERIFY(!nanovna::cartesianTraceNeedsFallbackDot(1, style));
    style.markerShape = nanovna::PointMarkerShape::None;
    style.lineStyle = nanovna::LineStyle::None;
    QVERIFY(!nanovna::cartesianTraceNeedsFallbackDot(1, style));
}

void TestTraceStyle::perColorThemeRetarget()
{
    nanovna::TraceStyleSet styles = nanovna::defaultTraceStyles(nanovna::ChartThemeMode::Dark);
    styles.primary.lineWidth = 3.5;
    styles.reference.markerShape = nanovna::PointMarkerShape::Square;
    nanovna::retargetTraceStyleSetColors(styles, nanovna::ChartThemeMode::Dark,
                                         nanovna::ChartThemeMode::Light);
    QCOMPARE(styles.primary.lineColor, QColor(0x1a, 0x5f, 0xb4));
    QCOMPARE(styles.reference.lineColor, QColor(0xe5, 0xa5, 0x0a));
    QCOMPARE(styles.primary.lineWidth, 3.5);
    QCOMPARE(styles.reference.markerShape, nanovna::PointMarkerShape::Square);

    styles.primary.lineColor = QColor(0xff, 0x78, 0x00);
    nanovna::retargetTraceStyleSetColors(styles, nanovna::ChartThemeMode::Light,
                                         nanovna::ChartThemeMode::Dark);
    QCOMPARE(styles.primary.lineColor, QColor(0xff, 0x78, 0x00));
    QCOMPARE(styles.reference.lineColor, QColor(0xf8, 0xe4, 0x5c));
    QCOMPARE(styles.tertiary.lineColor, QColor(0x57, 0xe3, 0x89));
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
    QCOMPARE(nanovna::pointMarkerShapeFromName(QStringLiteral("Point"), &ok),
             nanovna::PointMarkerShape::Point);
    QVERIFY(ok);
    QCOMPARE(nanovna::pointMarkerShapeName(nanovna::PointMarkerShape::Point), QStringLiteral("Point"));
    QCOMPARE(nanovna::pointMarkerShapeName(nanovna::PointMarkerShape::Circle), QStringLiteral("Circle"));
    QCOMPARE(nanovna::pointMarkerShapeUiName(nanovna::PointMarkerShape::Circle),
             QStringLiteral("Open Circle"));
    QCOMPARE(nanovna::pointMarkerShapeFromName(QStringLiteral("Circle"), &ok),
             nanovna::PointMarkerShape::Circle);
    QVERIFY(ok);
    QCOMPARE(nanovna::pointMarkerShapeFromName(QStringLiteral("Open Circle"), &ok),
             nanovna::PointMarkerShape::Circle);
    QVERIFY(ok);
    QCOMPARE(nanovna::pointMarkerShapeFromName(QStringLiteral("FilledCircle"), &ok),
             nanovna::PointMarkerShape::FilledCircle);
    QVERIFY(ok);
    QCOMPARE(nanovna::pointMarkerShapeFromName(QStringLiteral("Filled Circle"), &ok),
             nanovna::PointMarkerShape::FilledCircle);
    QVERIFY(ok);
    QCOMPARE(nanovna::colorFromHex(QStringLiteral("not-a-color"), QColor(0x11, 0x22, 0x33)),
             QColor(0x11, 0x22, 0x33));
    QCOMPARE(nanovna::colorToHex(QColor(0x99, 0xc1, 0xf1)), QStringLiteral("#99c1f1"));
}

void TestTraceStyle::pointShapeHiddenAndTertiaryDefaults()
{
    const nanovna::TraceStyle dark_tertiary =
        nanovna::defaultTertiaryTraceStyle(nanovna::ChartThemeMode::Dark);
    const nanovna::TraceStyle light_tertiary =
        nanovna::defaultTertiaryTraceStyle(nanovna::ChartThemeMode::Light);
    QCOMPARE(dark_tertiary.lineColor, QColor(0x57, 0xe3, 0x89));
    QCOMPARE(light_tertiary.lineColor, QColor(0x26, 0xa2, 0x69));
    QVERIFY(!dark_tertiary.hidden);

    nanovna::TraceStyle dirty = nanovna::defaultPrimaryTraceStyle(nanovna::ChartThemeMode::Dark);
    dirty.markerShape = nanovna::PointMarkerShape::Point;
    dirty.markerSize = 0.5;
    dirty.hidden = true;
    const nanovna::TraceStyle clean =
        nanovna::sanitizeTraceStyle(dirty, nanovna::defaultPrimaryTraceStyle(nanovna::ChartThemeMode::Dark));
    QCOMPARE(clean.markerShape, nanovna::PointMarkerShape::Point);
    QCOMPARE(clean.markerSize, 0.5);
    QVERIFY(clean.hidden);

    nanovna::TraceStyleSet styles = nanovna::defaultTraceStyles(nanovna::ChartThemeMode::Dark);
    styles.tertiary.lineWidth = 3.5;
    styles.tertiary.markerShape = nanovna::PointMarkerShape::Point;
    nanovna::retargetTraceStyleSetColors(styles, nanovna::ChartThemeMode::Dark,
                                         nanovna::ChartThemeMode::Light);
    QCOMPARE(styles.tertiary.lineColor, QColor(0x26, 0xa2, 0x69));
    QCOMPARE(styles.tertiary.lineWidth, 3.5);
    QCOMPARE(styles.tertiary.markerShape, nanovna::PointMarkerShape::Point);

    nanovna::TraceStyle filled = nanovna::defaultPrimaryTraceStyle(nanovna::ChartThemeMode::Dark);
    filled.markerShape = nanovna::PointMarkerShape::FilledCircle;
    const nanovna::TraceStyle filled_clean =
        nanovna::sanitizeTraceStyle(filled, nanovna::defaultPrimaryTraceStyle(nanovna::ChartThemeMode::Dark));
    QCOMPARE(filled_clean.markerShape, nanovna::PointMarkerShape::FilledCircle);

    nanovna::TraceStyle invalid = filled;
    invalid.markerShape = static_cast<nanovna::PointMarkerShape>(99);
    const nanovna::TraceStyle invalid_clean =
        nanovna::sanitizeTraceStyle(invalid, nanovna::defaultPrimaryTraceStyle(nanovna::ChartThemeMode::Dark));
    QCOMPARE(invalid_clean.markerShape, nanovna::PointMarkerShape::None);

    const auto entries = nanovna::globalTraceStyleEntries();
    QCOMPARE(static_cast<int>(entries.size()), 4);
    QCOMPARE(entries[2].slot, nanovna::TraceStyleSlot::Tertiary);
}

void TestTraceStyle::filledCircleSerializationAndDrawModes()
{
    nanovna::TraceStyle style = nanovna::defaultPrimaryTraceStyle(nanovna::ChartThemeMode::Dark);
    QCOMPARE(nanovna::traceDrawMode(style), nanovna::TraceDrawMode::LinesBetweenPoints);

    style = nanovna::applyTraceDrawMode(style, nanovna::TraceDrawMode::Dots);
    QVERIFY(!style.connected);
    QCOMPARE(style.markerShape, nanovna::PointMarkerShape::Point);
    QCOMPARE(nanovna::traceDrawMode(style), nanovna::TraceDrawMode::Dots);

    style.markerShape = nanovna::PointMarkerShape::FilledCircle;
    style = nanovna::applyTraceDrawMode(style, nanovna::TraceDrawMode::Markers);
    QVERIFY(!style.connected);
    QCOMPARE(style.markerShape, nanovna::PointMarkerShape::FilledCircle);

    style = nanovna::applyTraceDrawMode(style, nanovna::TraceDrawMode::LinesAndMarkers);
    QVERIFY(style.connected);
    QCOMPARE(style.markerShape, nanovna::PointMarkerShape::FilledCircle);

    style.lineStyle = nanovna::LineStyle::None;
    style.markerShape = nanovna::PointMarkerShape::Square;
    QCOMPARE(nanovna::traceDrawMode(style), nanovna::TraceDrawMode::Markers);
    QVERIFY(nanovna::traceStyleHasVisibleGeometry(style));
    style.markerShape = nanovna::PointMarkerShape::None;
    QVERIFY(!nanovna::traceStyleHasVisibleGeometry(style));
    style.connected = false;
    QVERIFY(nanovna::traceStyleHasVisibleGeometry(style));

    nanovna::TraceStyle committed = nanovna::defaultPrimaryTraceStyle(nanovna::ChartThemeMode::Dark);
    committed.lineWidth = 2.0;
    nanovna::TraceStyle preview = committed;
    preview.lineWidth = 5.0;
    nanovna::TraceStyle hide_patch = preview;
    hide_patch.hidden = true;
    nanovna::applyTraceQuickEdit(committed, nanovna::TraceQuickEditField::Hidden, hide_patch);
    nanovna::applyTraceQuickEdit(preview, nanovna::TraceQuickEditField::Hidden, hide_patch);
    QCOMPARE(committed.lineWidth, 2.0);
    QCOMPARE(preview.lineWidth, 5.0);
    QVERIFY(committed.hidden);
    QVERIFY(preview.hidden);

    style.lineStyle = nanovna::LineStyle::None;
    style = nanovna::applyTraceDrawMode(style, nanovna::TraceDrawMode::LinesBetweenPoints);
    QVERIFY(style.connected);
    QCOMPARE(style.markerShape, nanovna::PointMarkerShape::None);
    QCOMPARE(style.lineStyle, nanovna::LineStyle::Solid);
}

QTEST_MAIN(TestTraceStyle)
#include "test_trace_style.moc"
