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

#include "session/SessionSettings.hpp"
#include "ui/charts/ChartTheme.hpp"
#include "ui/charts/MarkerHit.hpp"
#include "ui/charts/MarkerModel.hpp"
#include "ui/charts/MarkerStyle.hpp"

#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

class TestMarkerStyle : public QObject
{
    Q_OBJECT

private slots:
    void defaultColorsFollowTheme();
    void sizeAndShapeSanitize();
    void visibleHitTestingIgnoresDisabledAndHidden();
    void nearestTraceUsesHysteresis();
    void rubberBandThreshold();
    void stackedMarkersPreferTopmost();
    void sessionRoundTripAndCorruptFallback();
    void themeRetargetKeepsCustomColors();
};

void TestMarkerStyle::defaultColorsFollowTheme()
{
    const QColor dark0 = nanovna::defaultFrequencyMarkerColor(nanovna::ChartThemeMode::Dark, 0);
    const QColor light0 = nanovna::defaultFrequencyMarkerColor(nanovna::ChartThemeMode::Light, 0);
    QVERIFY(dark0 != light0);
    QCOMPARE(nanovna::defaultMarkerVisualStyle(nanovna::ChartThemeMode::Dark, 1).shape,
             nanovna::MarkerShape::Triangle);
    QCOMPARE(nanovna::defaultMarkerVisualStyle(nanovna::ChartThemeMode::Dark, 1).size,
             nanovna::kFrequencyMarkerSizeDefault);
}

void TestMarkerStyle::sizeAndShapeSanitize()
{
    QCOMPARE(nanovna::clampFrequencyMarkerSize(1.0), nanovna::kFrequencyMarkerSizeMin);
    QCOMPARE(nanovna::clampFrequencyMarkerSize(40.0), nanovna::kFrequencyMarkerSizeMax);
    QCOMPARE(nanovna::clampFrequencyMarkerSize(8.5), 8.5);
    nanovna::MarkerVisualStyle style;
    style.size = 99.0;
    style.shape = static_cast<nanovna::MarkerShape>(99);
    style.color = QColor();
    const auto clean =
        nanovna::sanitizeMarkerVisualStyle(style, nanovna::defaultMarkerVisualStyle(nanovna::ChartThemeMode::Dark, 0));
    QCOMPARE(clean.size, nanovna::kFrequencyMarkerSizeMax);
    QCOMPARE(clean.shape, nanovna::MarkerShape::Triangle);
    QVERIFY(clean.color.isValid());
    bool ok = false;
    QCOMPARE(nanovna::markerShapeFromName(QStringLiteral("Diamond"), &ok), nanovna::MarkerShape::Diamond);
    QVERIFY(ok);
    QCOMPARE(nanovna::markerShapeFromName(QStringLiteral("nope"), &ok), nanovna::MarkerShape::Triangle);
    QVERIFY(!ok);
}

void TestMarkerStyle::visibleHitTestingIgnoresDisabledAndHidden()
{
    std::vector<nanovna::MarkerAnchorSample> samples;
    samples.push_back({1, true, true, {100.0, 80.0}});
    samples.push_back({2, false, true, {100.0, 80.0}});
    samples.push_back({3, true, false, {100.0, 80.0}});
    const auto hit = nanovna::hitTestVisibleMarkers(samples, 104.0, 82.0, 12.0);
    QVERIFY(hit.valid);
    QCOMPARE(hit.id, 1);

    const auto miss = nanovna::hitTestVisibleMarkers(samples, 140.0, 80.0, 12.0);
    QVERIFY(!miss.valid);

    QCOMPARE(nanovna::resolveVisibleMarkerSlot(nanovna::MarkerTraceSlot::Secondary, true, false, false),
             nanovna::MarkerTraceSlot::Primary);
    QCOMPARE(nanovna::resolveVisibleMarkerSlot(nanovna::MarkerTraceSlot::Secondary, false, true, false),
             nanovna::MarkerTraceSlot::Secondary);
    QCOMPARE(nanovna::resolveVisibleMarkerSlot(nanovna::MarkerTraceSlot::Tertiary, false, false, false),
             nanovna::MarkerTraceSlot::Tertiary);
}

void TestMarkerStyle::nearestTraceUsesHysteresis()
{
    std::vector<nanovna::TraceSlotSample> traces;
    traces.push_back({nanovna::MarkerTraceSlot::Primary, true, 40.0});
    traces.push_back({nanovna::MarkerTraceSlot::Secondary, true, 90.0});
    QCOMPARE(nanovna::nearestTraceSlot(traces, 44.0, nanovna::MarkerTraceSlot::Primary),
             nanovna::MarkerTraceSlot::Primary);
    QCOMPARE(nanovna::nearestTraceSlot(traces, 88.0, nanovna::MarkerTraceSlot::Primary),
             nanovna::MarkerTraceSlot::Secondary);
    QCOMPARE(nanovna::nearestTraceSlot(traces, 70.0, nanovna::MarkerTraceSlot::Primary, 20.0),
             nanovna::MarkerTraceSlot::Primary);
}

void TestMarkerStyle::rubberBandThreshold()
{
    QVERIFY(!nanovna::rubberBandExceedsThreshold(10.0, 10.0, 14.0, 12.0));
    QVERIFY(!nanovna::rubberBandExceedsThreshold(10.0, 10.0, 16.0, 10.0));
    QVERIFY(!nanovna::rubberBandExceedsThreshold(10.0, 10.0, 10.0, 16.0));
    QVERIFY(nanovna::rubberBandExceedsThreshold(10.0, 10.0, 16.0, 16.0));
}

void TestMarkerStyle::stackedMarkersPreferTopmost()
{
    std::vector<nanovna::MarkerAnchorSample> samples;
    samples.push_back({2, true, true, {100.0, 80.0}});
    samples.push_back({3, true, true, {100.0, 80.0}});
    const auto hit = nanovna::hitTestVisibleMarkers(samples, 100.0, 80.0, 12.0);
    QVERIFY(hit.valid);
    QCOMPARE(hit.id, 3);
}

void TestMarkerStyle::sessionRoundTripAndCorruptFallback()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("markers.ini")), QSettings::IniFormat);
    nanovna::MarkerModel model;
    model.addMarker(10000000, {}, QStringLiteral("M1"));
    model.addMarker(20000000, {}, QStringLiteral("M2"));
    nanovna::MarkerVisualStyle custom = nanovna::defaultMarkerVisualStyle(nanovna::ChartThemeMode::Dark, 0);
    custom.color = QColor(0x12, 0x34, 0x56);
    custom.colorCustomized = true;
    custom.matchLineColor = true;
    custom.shape = nanovna::MarkerShape::Diamond;
    custom.size = 11.5;
    model.setVisualStyle(1, custom);
    model.setTraceSlot(1, nanovna::MarkerTraceSlot::Secondary);
    nanovna::saveMarkerStyles(settings, model.markers());

    nanovna::MarkerModel loaded;
    loaded.addMarker(10000000, {}, QStringLiteral("M1"));
    loaded.addMarker(20000000, {}, QStringLiteral("M2"));
    nanovna::loadMarkerStyles(settings, loaded, nanovna::ChartThemeMode::Dark);
    QCOMPARE(loaded.marker(1)->shape, nanovna::MarkerShape::Diamond);
    QCOMPARE(loaded.marker(1)->size, 11.5);
    QCOMPARE(loaded.marker(1)->color, QColor(0x12, 0x34, 0x56));
    QVERIFY(loaded.marker(1)->match_line_color);
    QVERIFY(!loaded.marker(2)->match_line_color);
    QCOMPARE(loaded.marker(1)->trace_slot, nanovna::MarkerTraceSlot::Secondary);

    settings.setValue(QStringLiteral("marker/0/size"), QStringLiteral("nope"));
    settings.setValue(QStringLiteral("marker/0/shape"), QStringLiteral("blob"));
    settings.setValue(QStringLiteral("marker/0/color"), QStringLiteral("not-a-color"));
    settings.setValue(QStringLiteral("marker/0/traceSlot"), QStringLiteral("nope"));
    settings.setValue(QStringLiteral("marker/0/matchLineColor"), QStringLiteral("maybe"));
    nanovna::MarkerModel corrupt;
    corrupt.addMarker(10000000, {}, QStringLiteral("M1"));
    nanovna::loadMarkerStyles(settings, corrupt, nanovna::ChartThemeMode::Dark);
    QCOMPARE(corrupt.marker(1)->shape, nanovna::MarkerShape::Triangle);
    QCOMPARE(corrupt.marker(1)->size, nanovna::kFrequencyMarkerSizeDefault);
    QCOMPARE(corrupt.marker(1)->color, nanovna::defaultFrequencyMarkerColor(nanovna::ChartThemeMode::Dark, 0));
    QCOMPARE(corrupt.marker(1)->trace_slot, nanovna::MarkerTraceSlot::Primary);
    QVERIFY(!corrupt.marker(1)->match_line_color);

    settings.setValue(QStringLiteral("marker/0/matchLineColor"), QStringLiteral("true"));
    nanovna::MarkerModel matched;
    matched.addMarker(10000000, {}, QStringLiteral("M1"));
    nanovna::loadMarkerStyles(settings, matched, nanovna::ChartThemeMode::Dark);
    QVERIFY(matched.marker(1)->match_line_color);
}

void TestMarkerStyle::themeRetargetKeepsCustomColors()
{
    nanovna::MarkerVisualStyle style = nanovna::defaultMarkerVisualStyle(nanovna::ChartThemeMode::Dark, 0);
    nanovna::retargetMarkerVisualStyleColors(style, 0, nanovna::ChartThemeMode::Dark,
                                             nanovna::ChartThemeMode::Light);
    QCOMPARE(style.color, nanovna::defaultFrequencyMarkerColor(nanovna::ChartThemeMode::Light, 0));

    style.color = QColor(0x12, 0x34, 0x56);
    style.colorCustomized = true;
    nanovna::retargetMarkerVisualStyleColors(style, 0, nanovna::ChartThemeMode::Light,
                                             nanovna::ChartThemeMode::Dark);
    QCOMPARE(style.color, QColor(0x12, 0x34, 0x56));
}

QTEST_MAIN(TestMarkerStyle)
#include "test_marker_style.moc"
