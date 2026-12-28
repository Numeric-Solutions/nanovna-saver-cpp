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

#include "core/Calibration.hpp"
#include "session/AnalysisReport.hpp"
#include "session/DisplayLayout.hpp"
#include "session/MarkerSearch.hpp"
#include "session/SessionSettings.hpp"
#include "session/SweepRange.hpp"
#include "ui/charts/AxisStyle.hpp"
#include "ui/charts/MarkerModel.hpp"
#include "ui/charts/TraceStyle.hpp"

#include <cmath>

#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

class TestUiModels : public QObject
{
    Q_OBJECT

private slots:
    void startStopCenterSpanSync();
    void invalidSweepRangeRejected();
    void picosecondDelayScaling();
    void markerPeakSearch();
    void deltaMarkerFormatting();
    void layoutSettingsSerialization();
    void analysisReportsProduceText();
    void sweepSettingsRoundTrip();
    void legacyTruncatesLoadAsTrimmedMean();
    void invalidCombineModeFallsBackToMean();
    void recentFilesRoundTrip();
    void corruptSweepSettingsFallBackToDefaults();
    void hoverSettingsRoundTrip();
    void traceStyleSettingsRoundTrip();
    void corruptTraceStyleSettingsFallBackSafely();
    void axisStyleSettingsRoundTrip();
    void corruptAxisStyleSettingsFallBackSafely();
    void driverOverrideSettingsRoundTrip();
    void corruptDriverOverrideFallsBackToAuto();
    void colorPickerPaletteSettingsRoundTrip();
    void corruptColorPickerPaletteFallsBackToClassicMaterial();
    void filledCircleTraceStyleRoundTripAndCircleCompat();
};

void TestUiModels::startStopCenterSpanSync()
{
    const auto range = nanovna::SweepRange::fromStartStop(1000000, 30000001);
    QCOMPARE(range.start_hz, std::int64_t{1000000});
    QCOMPARE(range.stop_hz, std::int64_t{30000001});
    QCOMPARE(range.spanHz(), std::int64_t{29000001});
    QCOMPARE(range.centerHz(), std::int64_t{1000000 + 29000001 / 2});

    const auto from_center = nanovna::SweepRange::fromCenterSpan(range.centerHz(), range.spanHz());
    QCOMPARE(from_center.spanHz(), range.spanHz());
    QVERIFY(from_center.start_hz >= 1);
    QVERIFY(from_center.stop_hz >= from_center.start_hz);

    const auto ghz = nanovna::SweepRange::fromStartStop(50000, 6300000000LL);
    QCOMPARE(ghz.stop_hz, std::int64_t{6300000000LL});
    const auto clamped = nanovna::SweepRange::clampToDevice(ghz, 50000, 900000000);
    QCOMPARE(clamped.stop_hz, std::int64_t{900000000});
}

void TestUiModels::invalidSweepRangeRejected()
{
    const auto inverted = nanovna::parseStartStopText(QStringLiteral("50 MHz"), QStringLiteral("30 MHz"));
    QVERIFY(!inverted.ok);
    QVERIFY(inverted.error.contains(QStringLiteral("Start")));
    const auto bad = nanovna::parseStartStopText(QStringLiteral("abc"), QStringLiteral("30 MHz"));
    QVERIFY(!bad.ok);
    const auto oor = nanovna::parseStartStopText(QStringLiteral("10 kHz"), QStringLiteral("2 GHz"), 50000,
                                                 900000000);
    QVERIFY(!oor.ok);
}

void TestUiModels::picosecondDelayScaling()
{
    const double delay_ps = -34.2;
    const double delay_s = delay_ps / 1.0e12;
    QVERIFY(std::abs(delay_s - (-34.2 / 1.0e12)) < 1e-20);
    nanovna::Calibration cal;
    cal.cal_element.short_length = delay_s;
    QCOMPARE(cal.cal_element.short_length, delay_s);
}

void TestUiModels::markerPeakSearch()
{
    std::vector<nanovna::Datapoint> s11 = {
        {1000000, 0.8, 0.0},
        {2000000, 0.1, 0.0},
        {3000000, 0.4, 0.0},
    };
    std::vector<nanovna::Datapoint> s21 = {
        {1000000, 0.2, 0.0},
        {2000000, 0.9, 0.0},
        {3000000, 0.3, 0.0},
    };
    const auto min_s11 = nanovna::findPeakFrequency(s11, s21, nanovna::MarkerPeakKind::MinS11);
    QVERIFY(min_s11.has_value());
    QCOMPARE(*min_s11, std::int64_t{2000000});
    const auto max_s21 = nanovna::findPeakFrequency(s11, s21, nanovna::MarkerPeakKind::MaxS21);
    QVERIFY(max_s21.has_value());
    QCOMPARE(*max_s21, std::int64_t{2000000});
    const auto min_swr = nanovna::findPeakFrequency(s11, s21, nanovna::MarkerPeakKind::MinSwr);
    QVERIFY(min_swr.has_value());
    QCOMPARE(*min_swr, std::int64_t{2000000});
}

void TestUiModels::deltaMarkerFormatting()
{
    std::vector<nanovna::Datapoint> s11 = {
        {1000000, 0.2, 0.0},
        {2000000, 0.1, 0.0},
    };
    const nanovna::MarkerDelta delta =
        nanovna::MarkerModel::delta(s11, 1000000, 2000000);
    QVERIFY(delta.valid);
    QCOMPARE(delta.delta_freq_hz, std::int64_t{1000000});
    const QString text = nanovna::formatMarkerDelta(delta, {});
    QVERIFY(text.contains(QStringLiteral("Δ")));
    QVERIFY(text.contains(QStringLiteral("M2")));
}

void TestUiModels::layoutSettingsSerialization()
{
    nanovna::DisplayLayout layout;
    layout.grid = nanovna::ChartGridLayout::OneByTwo;
    layout.theme = nanovna::ChartThemeMode::Light;
    layout.chart_kinds[0] = nanovna::ChartKind::Swr;
    layout.chart_kinds[1] = nanovna::ChartKind::LogMagS21;
    const QString encoded = nanovna::serializeDisplayLayout(layout);
    const nanovna::DisplayLayout decoded = nanovna::parseDisplayLayout(encoded);
    QCOMPARE(decoded.grid, layout.grid);
    QCOMPARE(decoded.theme, layout.theme);
    QCOMPARE(decoded.chart_kinds[0], layout.chart_kinds[0]);
    QCOMPARE(decoded.chart_kinds[1], layout.chart_kinds[1]);
    QCOMPARE(nanovna::gridSlotCount(decoded.grid), 2);
    QCOMPARE(nanovna::gridColumns(nanovna::ChartGridLayout::TwoByOne), 1);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("ui.ini")), QSettings::IniFormat);
    nanovna::saveDisplayLayout(settings, layout);
    const nanovna::DisplayLayout loaded = nanovna::loadDisplayLayout(settings);
    QCOMPARE(loaded.grid, layout.grid);
    QCOMPARE(loaded.theme, layout.theme);
}

void TestUiModels::sweepSettingsRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("sweep.ini")), QSettings::IniFormat);
    nanovna::PersistedSweepSettings sweep;
    sweep.start_hz = 50000;
    sweep.stop_hz = 900000000;
    sweep.segments = 4;
    sweep.points = 201;
    sweep.mode = nanovna::SweepMode::Average;
    sweep.avg_count = 7;
    sweep.trunc_count = 2;
    sweep.combine_mode = nanovna::AverageCombineMode::TrimmedMean;
    nanovna::saveSweepSettings(settings, sweep);
    settings.sync();
    const nanovna::PersistedSweepSettings loaded = nanovna::loadSweepSettings(settings);
    QCOMPARE(loaded.start_hz, sweep.start_hz);
    QCOMPARE(loaded.stop_hz, sweep.stop_hz);
    QCOMPARE(loaded.segments, sweep.segments);
    QCOMPARE(loaded.points, sweep.points);
    QCOMPARE(loaded.mode, sweep.mode);
    QCOMPARE(loaded.avg_count, sweep.avg_count);
    QCOMPARE(loaded.trunc_count, sweep.trunc_count);
    QCOMPARE(loaded.combine_mode, sweep.combine_mode);
}

void TestUiModels::legacyTruncatesLoadAsTrimmedMean()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("legacy.ini")), QSettings::IniFormat);
    settings.setValue(QStringLiteral("sweep/avgCount"), 5);
    settings.setValue(QStringLiteral("sweep/truncCount"), 2);
    const nanovna::PersistedSweepSettings loaded = nanovna::loadSweepSettings(settings);
    QCOMPARE(loaded.combine_mode, nanovna::AverageCombineMode::TrimmedMean);
    QCOMPARE(loaded.avg_count, 5);
    QCOMPARE(loaded.trunc_count, 2);

    QSettings unusable(dir.filePath(QStringLiteral("legacy-unusable.ini")), QSettings::IniFormat);
    unusable.setValue(QStringLiteral("sweep/avgCount"), 2);
    unusable.setValue(QStringLiteral("sweep/truncCount"), 1);
    const nanovna::PersistedSweepSettings unusable_loaded = nanovna::loadSweepSettings(unusable);
    QCOMPARE(unusable_loaded.combine_mode, nanovna::AverageCombineMode::Mean);
    QCOMPARE(unusable_loaded.avg_count, 2);
    QCOMPARE(unusable_loaded.trunc_count, 1);

    QSettings too_many(dir.filePath(QStringLiteral("legacy-too-many.ini")), QSettings::IniFormat);
    too_many.setValue(QStringLiteral("sweep/avgCount"), 5);
    too_many.setValue(QStringLiteral("sweep/truncCount"), 5);
    const nanovna::PersistedSweepSettings too_many_loaded = nanovna::loadSweepSettings(too_many);
    QCOMPARE(too_many_loaded.combine_mode, nanovna::AverageCombineMode::Mean);
    QCOMPARE(too_many_loaded.avg_count, 5);
    QCOMPARE(too_many_loaded.trunc_count, 5);
}

void TestUiModels::invalidCombineModeFallsBackToMean()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("combine.ini")), QSettings::IniFormat);
    settings.setValue(QStringLiteral("sweep/combineMode"), 99);
    settings.setValue(QStringLiteral("sweep/avgCount"), 4);
    const nanovna::PersistedSweepSettings loaded = nanovna::loadSweepSettings(settings);
    QCOMPARE(loaded.combine_mode, nanovna::AverageCombineMode::Mean);
    QCOMPARE(loaded.avg_count, 4);

    QSettings median(dir.filePath(QStringLiteral("median.ini")), QSettings::IniFormat);
    median.setValue(QStringLiteral("sweep/combineMode"),
                    static_cast<int>(nanovna::AverageCombineMode::Median));
    median.setValue(QStringLiteral("sweep/avgCount"), 4);
    const nanovna::PersistedSweepSettings median_loaded = nanovna::loadSweepSettings(median);
    QCOMPARE(median_loaded.combine_mode, nanovna::AverageCombineMode::Median);
    QCOMPARE(median_loaded.avg_count, 3);
}

void TestUiModels::corruptSweepSettingsFallBackToDefaults()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("corrupt.ini")), QSettings::IniFormat);
    settings.setValue(QStringLiteral("sweep/start_hz"), QStringLiteral("nope"));
    settings.setValue(QStringLiteral("sweep/stop_hz"), 1);
    settings.setValue(QStringLiteral("sweep/segments"), 0);
    settings.setValue(QStringLiteral("sweep/points"), 3);
    settings.setValue(QStringLiteral("sweep/avgCount"), 0);
    const nanovna::PersistedSweepSettings loaded = nanovna::loadSweepSettings(settings);
    const nanovna::PersistedSweepSettings defaults;
    QCOMPARE(loaded.start_hz, defaults.start_hz);
    QCOMPARE(loaded.stop_hz, defaults.stop_hz);
    QCOMPARE(loaded.segments, defaults.segments);
    QCOMPARE(loaded.points, defaults.points);
    QCOMPARE(loaded.avg_count, defaults.avg_count);

    QSettings inverted(dir.filePath(QStringLiteral("inverted.ini")), QSettings::IniFormat);
    inverted.setValue(QStringLiteral("sweep/start_hz"), 30000000);
    inverted.setValue(QStringLiteral("sweep/stop_hz"), 1000000);
    const nanovna::PersistedSweepSettings inverted_loaded = nanovna::loadSweepSettings(inverted);
    QCOMPARE(inverted_loaded.start_hz, defaults.start_hz);
    QCOMPARE(inverted_loaded.stop_hz, defaults.stop_hz);
}

void TestUiModels::recentFilesRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("recent.ini")), QSettings::IniFormat);
    for (int i = 0; i < 10; ++i) {
        nanovna::rememberRecentFile(settings, dir.filePath(QStringLiteral("file%1.s1p").arg(i)));
    }
    QStringList recent = nanovna::loadRecentFiles(settings);
    QCOMPARE(recent.size(), nanovna::kMaxRecentFiles);
    QVERIFY(recent.front().endsWith(QStringLiteral("file9.s1p")));
    nanovna::rememberRecentFile(settings, dir.filePath(QStringLiteral("file9.s1p")));
    recent = nanovna::loadRecentFiles(settings);
    QCOMPARE(recent.size(), nanovna::kMaxRecentFiles);
    nanovna::clearRecentFiles(settings);
    QVERIFY(nanovna::loadRecentFiles(settings).isEmpty());
}

void TestUiModels::analysisReportsProduceText()
{
    std::vector<nanovna::Datapoint> s11;
    std::vector<nanovna::Datapoint> s21;
    for (int i = 0; i < 21; ++i) {
        const auto freq = 1000000LL * (i + 1);
        s11.push_back({freq, 0.2, 0.05});
        const double mag = i == 10 ? 0.9 : 0.2;
        s21.push_back({freq, mag, 0.0});
    }
    const QString peak = nanovna::runAnalysis(nanovna::AnalysisKind::PeakSearch, s11, s21, 11000000);
    QVERIFY(peak.contains(QStringLiteral("Peak")));
    const QString vswr = nanovna::runAnalysis(nanovna::AnalysisKind::Vswr, s11, s21, 0);
    QVERIFY(!vswr.isEmpty());
}

void TestUiModels::hoverSettingsRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("hover.ini")), QSettings::IniFormat);
    nanovna::PersistedHoverSettings hover;
    hover.show_hover_readout = true;
    hover.show_crosshairs = false;
    nanovna::saveHoverSettings(settings, hover);
    settings.sync();
    nanovna::PersistedHoverSettings loaded = nanovna::loadHoverSettings(settings);
    QVERIFY(loaded.show_hover_readout);
    QVERIFY(!loaded.show_crosshairs);

    hover.show_hover_readout = false;
    hover.show_crosshairs = true;
    nanovna::saveHoverSettings(settings, hover);
    loaded = nanovna::loadHoverSettings(settings);
    QVERIFY(loaded.show_hover_readout);
    QVERIFY(loaded.show_crosshairs);

    QSettings defaults(dir.filePath(QStringLiteral("hover-default.ini")), QSettings::IniFormat);
    loaded = nanovna::loadHoverSettings(defaults);
    QVERIFY(loaded.show_hover_readout);
    QVERIFY(loaded.show_crosshairs);
}

void TestUiModels::traceStyleSettingsRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("trace.ini")), QSettings::IniFormat);
    nanovna::TraceStyleSet styles = nanovna::defaultTraceStyles(nanovna::ChartThemeMode::Dark);
    styles.primary.lineWidth = 3.2;
    styles.primary.lineStyle = nanovna::LineStyle::Dashed;
    styles.primary.markerShape = nanovna::PointMarkerShape::Point;
    styles.primary.markerSize = 0.5;
    styles.primary.connected = false;
    styles.primary.hidden = true;
    styles.reference.lineColor = QColor(0xa5, 0x1d, 0x2d);
    styles.reference.markerUsesLineColor = false;
    styles.reference.markerColor = QColor(0xf6, 0x61, 0x51);
    styles.overlay.markerShape = nanovna::PointMarkerShape::Diamond;
    styles.tertiary.lineWidth = 1.5;
    styles.tertiary.hidden = true;
    nanovna::saveTraceStyles(settings, styles);
    settings.sync();

    const nanovna::TraceStyleSet loaded =
        nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark);
    QCOMPARE(loaded.primary.lineWidth, 3.2);
    QCOMPARE(loaded.primary.lineStyle, nanovna::LineStyle::Dashed);
    QCOMPARE(loaded.primary.markerShape, nanovna::PointMarkerShape::Point);
    QCOMPARE(loaded.primary.markerSize, 0.5);
    QVERIFY(!loaded.primary.connected);
    QVERIFY(loaded.primary.hidden);
    QCOMPARE(loaded.reference.lineColor, QColor(0xa5, 0x1d, 0x2d));
    QVERIFY(!loaded.reference.markerUsesLineColor);
    QCOMPARE(loaded.reference.markerColor, QColor(0xf6, 0x61, 0x51));
    QCOMPARE(loaded.overlay.markerShape, nanovna::PointMarkerShape::Diamond);
    QCOMPARE(loaded.tertiary.lineWidth, 1.5);
    QVERIFY(loaded.tertiary.hidden);

    nanovna::resetTraceStyles(settings);
    const nanovna::TraceStyleSet reset =
        nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark);
    QCOMPARE(reset, nanovna::defaultTraceStyles(nanovna::ChartThemeMode::Dark));
}

void TestUiModels::corruptTraceStyleSettingsFallBackSafely()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("trace-corrupt.ini")), QSettings::IniFormat);
    settings.setValue(QStringLiteral("trace/primary/lineColor"), QStringLiteral("not-a-color"));
    settings.setValue(QStringLiteral("trace/primary/lineWidth"), QStringLiteral("wide"));
    settings.setValue(QStringLiteral("trace/primary/lineStyle"), QStringLiteral("zigzag"));
    settings.setValue(QStringLiteral("trace/primary/markerShape"), QStringLiteral("hexagon"));
    settings.setValue(QStringLiteral("trace/primary/markerSize"), 99.0);
    settings.setValue(QStringLiteral("trace/reference/lineWidth"), -3.0);
    settings.setValue(QStringLiteral("trace/primary/connected"), QStringLiteral("banana"));
    settings.setValue(QStringLiteral("trace/reference/lineColor"), QStringLiteral("transparent"));
    settings.setValue(QStringLiteral("trace/reference/markerColor"), QStringLiteral("#00000000"));
    settings.setValue(QStringLiteral("trace/tertiary/lineColor"), QStringLiteral("not-a-color"));
    settings.setValue(QStringLiteral("trace/tertiary/markerShape"), QStringLiteral("hexagon"));
    settings.setValue(QStringLiteral("trace/tertiary/markerSize"), 0.1);
    settings.setValue(QStringLiteral("trace/primary/hidden"), QStringLiteral("maybe"));
    settings.setValue(QStringLiteral("trace/overlay/markerSize"), 0.5);
    settings.setValue(QStringLiteral("trace/overlay/markerShape"), QStringLiteral("Point"));
    QSettings nan_settings(dir.filePath(QStringLiteral("trace-nan.ini")), QSettings::IniFormat);
    nan_settings.setValue(QStringLiteral("trace/reference/lineWidth"), QStringLiteral("nan"));
    const nanovna::TraceStyleSet loaded =
        nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Light);
    const nanovna::TraceStyleSet defaults = nanovna::defaultTraceStyles(nanovna::ChartThemeMode::Light);
    QCOMPARE(loaded.primary.lineColor, defaults.primary.lineColor);
    QCOMPARE(loaded.primary.lineWidth, defaults.primary.lineWidth);
    QCOMPARE(loaded.primary.lineStyle, defaults.primary.lineStyle);
    QCOMPARE(loaded.primary.markerShape, defaults.primary.markerShape);
    QCOMPARE(loaded.primary.markerSize, nanovna::kTraceMarkerSizeMax);
    QCOMPARE(loaded.reference.lineWidth, nanovna::kTraceLineWidthMin);
    QVERIFY(loaded.primary.connected);
    QCOMPARE(loaded.reference.lineColor, defaults.reference.lineColor);
    QCOMPARE(loaded.reference.markerColor, defaults.reference.markerColor);
    QCOMPARE(loaded.tertiary.lineColor, defaults.tertiary.lineColor);
    QCOMPARE(loaded.tertiary.markerShape, defaults.tertiary.markerShape);
    QCOMPARE(loaded.tertiary.markerSize, nanovna::kTraceMarkerSizeMin);
    QVERIFY(!loaded.primary.hidden);
    QCOMPARE(loaded.overlay.markerSize, 0.5);
    QCOMPARE(loaded.overlay.markerShape, nanovna::PointMarkerShape::Point);

    const nanovna::TraceStyleSet nan_loaded =
        nanovna::loadTraceStyles(nan_settings, nanovna::ChartThemeMode::Dark);
    QCOMPARE(nan_loaded.reference.lineWidth, 1.8);
}

void TestUiModels::axisStyleSettingsRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("axis.ini")), QSettings::IniFormat);
    nanovna::AxisStyleSettings style;
    style.showHorizontalGrid = false;
    style.showVerticalGrid = true;
    style.showMinorTicksX = false;
    style.showMinorTicksY = true;
    style.minorTicksPerMajor = 7;
    style.axisFontSizePt = 13.5;
    nanovna::saveAxisStyleSettings(settings, style);
    settings.sync();

    const nanovna::AxisStyleSettings loaded = nanovna::loadAxisStyleSettings(settings);
    QCOMPARE(loaded, style);

    nanovna::resetAxisStyleSettings(settings);
    QCOMPARE(nanovna::loadAxisStyleSettings(settings), nanovna::defaultAxisStyleSettings());
}

void TestUiModels::corruptAxisStyleSettingsFallBackSafely()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("axis-corrupt.ini")), QSettings::IniFormat);
    settings.setValue(QStringLiteral("axis/showHorizontalGrid"), QStringLiteral("banana"));
    settings.setValue(QStringLiteral("axis/showVerticalGrid"), QStringLiteral("maybe"));
    settings.setValue(QStringLiteral("axis/showMinorTicksX"), QStringLiteral("invalid"));
    settings.setValue(QStringLiteral("axis/minorTicksPerMajor"), 0);
    settings.setValue(QStringLiteral("axis/axisFontSizePt"), -4.0);
    const nanovna::AxisStyleSettings loaded = nanovna::loadAxisStyleSettings(settings);
    const nanovna::AxisStyleSettings defaults = nanovna::defaultAxisStyleSettings();
    QCOMPARE(loaded.showHorizontalGrid, defaults.showHorizontalGrid);
    QCOMPARE(loaded.showVerticalGrid, defaults.showVerticalGrid);
    QCOMPARE(loaded.showMinorTicksX, defaults.showMinorTicksX);
    QCOMPARE(loaded.minorTicksPerMajor, defaults.minorTicksPerMajor);
    QCOMPARE(loaded.axisFontSizePt, defaults.axisFontSizePt);

    QSettings nan_settings(dir.filePath(QStringLiteral("axis-nan.ini")), QSettings::IniFormat);
    nan_settings.setValue(QStringLiteral("axis/axisFontSizePt"), QStringLiteral("nan"));
    nan_settings.setValue(QStringLiteral("axis/minorTicksPerMajor"), 99);
    const nanovna::AxisStyleSettings nan_loaded = nanovna::loadAxisStyleSettings(nan_settings);
    QCOMPARE(nan_loaded.axisFontSizePt, defaults.axisFontSizePt);
    QCOMPARE(nan_loaded.minorTicksPerMajor, defaults.minorTicksPerMajor);
}

void TestUiModels::driverOverrideSettingsRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("driver.ini")), QSettings::IniFormat);
    QCOMPARE(nanovna::loadDriverOverride(settings), nanovna::VnaDriverOverride::Auto);

    nanovna::saveDriverOverride(settings, nanovna::VnaDriverOverride::VNA6000);
    settings.sync();
    QCOMPARE(nanovna::loadDriverOverride(settings), nanovna::VnaDriverOverride::VNA6000);

    nanovna::saveDriverOverride(settings, nanovna::VnaDriverOverride::NanoVNA_V1);
    QCOMPARE(nanovna::loadDriverOverride(settings), nanovna::VnaDriverOverride::NanoVNA_V1);
    nanovna::saveDriverOverride(settings, nanovna::VnaDriverOverride::NanoVNA_V2);
    QCOMPARE(nanovna::loadDriverOverride(settings), nanovna::VnaDriverOverride::NanoVNA_V2);
    nanovna::saveDriverOverride(settings, nanovna::VnaDriverOverride::LiteVNA64);
    QCOMPARE(nanovna::loadDriverOverride(settings), nanovna::VnaDriverOverride::LiteVNA64);
    nanovna::saveDriverOverride(settings, nanovna::VnaDriverOverride::Auto);
    QCOMPARE(nanovna::loadDriverOverride(settings), nanovna::VnaDriverOverride::Auto);
}

void TestUiModels::corruptDriverOverrideFallsBackToAuto()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("driver-corrupt.ini")), QSettings::IniFormat);
    settings.setValue(QStringLiteral("hardware/driverOverride"), QStringLiteral("vna9000"));
    QCOMPARE(nanovna::loadDriverOverride(settings), nanovna::VnaDriverOverride::Auto);

    settings.setValue(QStringLiteral("hardware/driverOverride"), QStringLiteral(""));
    QCOMPARE(nanovna::loadDriverOverride(settings), nanovna::VnaDriverOverride::Auto);

    settings.setValue(QStringLiteral("hardware/driverOverride"), 99);
    QCOMPARE(nanovna::loadDriverOverride(settings), nanovna::VnaDriverOverride::Auto);

    settings.setValue(QStringLiteral("hardware/driverOverride"), QStringLiteral("VNA6000"));
    QCOMPARE(nanovna::loadDriverOverride(settings), nanovna::VnaDriverOverride::VNA6000);
}

void TestUiModels::colorPickerPaletteSettingsRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("palette.ini")), QSettings::IniFormat);
    QCOMPARE(nanovna::loadColorPickerPalette(settings), nanovna::ColorPaletteId::ClassicMaterial);

    nanovna::saveColorPickerPalette(settings, nanovna::ColorPaletteId::GnomeHig);
    settings.sync();
    QCOMPARE(nanovna::loadColorPickerPalette(settings), nanovna::ColorPaletteId::GnomeHig);

    nanovna::saveColorPickerPalette(settings, nanovna::ColorPaletteId::Scientific);
    QCOMPARE(nanovna::loadColorPickerPalette(settings), nanovna::ColorPaletteId::Scientific);

    nanovna::saveColorPickerPalette(settings, nanovna::ColorPaletteId::LabOscilloscope);
    QCOMPARE(nanovna::loadColorPickerPalette(settings), nanovna::ColorPaletteId::LabOscilloscope);
}

void TestUiModels::corruptColorPickerPaletteFallsBackToClassicMaterial()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("palette-corrupt.ini")), QSettings::IniFormat);
    settings.setValue(QStringLiteral("display/colorPickerPalette"), QStringLiteral("neon-disco"));
    QCOMPARE(nanovna::loadColorPickerPalette(settings), nanovna::ColorPaletteId::ClassicMaterial);

    settings.setValue(QStringLiteral("display/colorPickerPalette"), QStringLiteral(""));
    QCOMPARE(nanovna::loadColorPickerPalette(settings), nanovna::ColorPaletteId::ClassicMaterial);

    settings.setValue(QStringLiteral("display/colorPickerPalette"), 99);
    QCOMPARE(nanovna::loadColorPickerPalette(settings), nanovna::ColorPaletteId::ClassicMaterial);

    settings.setValue(QStringLiteral("display/colorPickerPalette"), QStringLiteral("GNOME HIG"));
    QCOMPARE(nanovna::loadColorPickerPalette(settings), nanovna::ColorPaletteId::GnomeHig);
}

void TestUiModels::filledCircleTraceStyleRoundTripAndCircleCompat()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("trace-filled.ini")), QSettings::IniFormat);
    nanovna::TraceStyleSet styles = nanovna::defaultTraceStyles(nanovna::ChartThemeMode::Dark);
    styles.primary.markerShape = nanovna::PointMarkerShape::FilledCircle;
    styles.overlay.markerShape = nanovna::PointMarkerShape::Circle;
    nanovna::saveTraceStyles(settings, styles);
    settings.sync();
    QCOMPARE(settings.value(QStringLiteral("trace/primary/markerShape")).toString(),
             QStringLiteral("FilledCircle"));
    QCOMPARE(settings.value(QStringLiteral("trace/overlay/markerShape")).toString(),
             QStringLiteral("Circle"));

    const nanovna::TraceStyleSet loaded =
        nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark);
    QCOMPARE(loaded.primary.markerShape, nanovna::PointMarkerShape::FilledCircle);
    QCOMPARE(loaded.overlay.markerShape, nanovna::PointMarkerShape::Circle);

    settings.setValue(QStringLiteral("trace/primary/markerShape"), QStringLiteral("Circle"));
    settings.setValue(QStringLiteral("trace/reference/markerShape"), QStringLiteral("Filled Circle"));
    const nanovna::TraceStyleSet compat =
        nanovna::loadTraceStyles(settings, nanovna::ChartThemeMode::Dark);
    QCOMPARE(compat.primary.markerShape, nanovna::PointMarkerShape::Circle);
    QCOMPARE(compat.reference.markerShape, nanovna::PointMarkerShape::FilledCircle);
}

QTEST_MAIN(TestUiModels)
#include "test_ui_models.moc"
