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

#pragma once

// Full UI snapshot and field-level diff for dialog scenario tests.
//
// captureUiSnapshot() records:
//   - committed QSettings through the same loaders MainWindow uses
//   - every raw QSettings key, including keys the loaders do not know
//   - live MainWindow getters
//   - drawn chart state (styles, ranges, units, overlays, markers, pop-out)
//   - open Trace Style dialog list, line/marker swatches, and originalStyles()
//
// diffUiSnapshots() returns a multi-line report and never asserts. A
// QEXPECT_FAIL must wrap only the known-bug check, after other failures have
// already been rejected. Keep a final QVERIFY2 for that remaining check.
// An empty string means the snapshots match.

#include "core/Calibration.hpp"
#include "session/DisplayLayout.hpp"
#include "session/SessionSettings.hpp"
#include "session/VnaController.hpp"
#include "ui/charts/AxisStyle.hpp"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/FrequencyChart.hpp"
#include "ui/charts/GroupDelayChart.hpp"
#include "ui/charts/LogMagChart.hpp"
#include "ui/charts/MarkerModel.hpp"
#include "ui/charts/PhaseChart.hpp"
#include "ui/charts/SmithChart.hpp"
#include "ui/charts/TDRChart.hpp"
#include "ui/charts/TraceStyle.hpp"
#include "ui/dialogs/TraceStyleDialog.hpp"
#include "ui/main_window.hpp"

#include <QColor>
#include <QListWidget>
#include <QMap>
#include <QMetaType>
#include <QPushButton>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <cmath>

namespace nanovna::scenario {

enum class SnapKind {
    Text,
    Real,
};

struct SnapField {
    SnapKind kind = SnapKind::Text;
    QString text;
    double real = 0.0;
};

struct UiSnapshot {
    QMap<QString, SnapField> fields;
};

inline void putText(UiSnapshot &snapshot, const QString &path, const QString &value)
{
    SnapField field;
    field.kind = SnapKind::Text;
    field.text = value;
    snapshot.fields.insert(path, field);
}

inline void putBool(UiSnapshot &snapshot, const QString &path, bool value)
{
    putText(snapshot, path, value ? QStringLiteral("true") : QStringLiteral("false"));
}

inline void putInt(UiSnapshot &snapshot, const QString &path, qint64 value)
{
    putText(snapshot, path, QString::number(value));
}

inline void putReal(UiSnapshot &snapshot, const QString &path, double value)
{
    SnapField field;
    field.kind = SnapKind::Real;
    field.real = value;
    field.text = QString::number(value, 'g', 17);
    snapshot.fields.insert(path, field);
}

inline void putColor(UiSnapshot &snapshot, const QString &path, const QColor &color)
{
    putText(snapshot, path, color.isValid() ? color.name(QColor::HexRgb) : QStringLiteral("invalid"));
}

inline QString lineStyleText(LineStyle style)
{
    return lineStyleName(style);
}

inline QString markerShapeText(PointMarkerShape shape)
{
    return pointMarkerShapeName(shape);
}

inline void putTraceStyle(UiSnapshot &snapshot, const QString &prefix, const TraceStyle &style)
{
    putColor(snapshot, prefix + QStringLiteral(".lineColor"), style.lineColor);
    putReal(snapshot, prefix + QStringLiteral(".lineWidth"), style.lineWidth);
    putText(snapshot, prefix + QStringLiteral(".lineStyle"), lineStyleText(style.lineStyle));
    putBool(snapshot, prefix + QStringLiteral(".connected"), style.connected);
    putText(snapshot, prefix + QStringLiteral(".markerShape"), markerShapeText(style.markerShape));
    putReal(snapshot, prefix + QStringLiteral(".markerSize"), style.markerSize);
    putColor(snapshot, prefix + QStringLiteral(".markerColor"), style.markerColor);
    putBool(snapshot, prefix + QStringLiteral(".markerUsesLineColor"), style.markerUsesLineColor);
    putBool(snapshot, prefix + QStringLiteral(".hidden"), style.hidden);
}

inline void putTraceStyleSet(UiSnapshot &snapshot, const QString &prefix, const TraceStyleSet &styles)
{
    putTraceStyle(snapshot, prefix + QStringLiteral(".primary"), styles.primary);
    putTraceStyle(snapshot, prefix + QStringLiteral(".reference"), styles.reference);
    putTraceStyle(snapshot, prefix + QStringLiteral(".overlay"), styles.overlay);
    putTraceStyle(snapshot, prefix + QStringLiteral(".tertiary"), styles.tertiary);
}

inline void putAxisStyle(UiSnapshot &snapshot, const QString &prefix, const AxisStyleSettings &style)
{
    putBool(snapshot, prefix + QStringLiteral(".showHorizontalGrid"), style.showHorizontalGrid);
    putBool(snapshot, prefix + QStringLiteral(".showVerticalGrid"), style.showVerticalGrid);
    putBool(snapshot, prefix + QStringLiteral(".showMinorTicksX"), style.showMinorTicksX);
    putBool(snapshot, prefix + QStringLiteral(".showMinorTicksY"), style.showMinorTicksY);
    putInt(snapshot, prefix + QStringLiteral(".minorTicksPerMajor"), style.minorTicksPerMajor);
    putReal(snapshot, prefix + QStringLiteral(".axisFontSizePt"), style.axisFontSizePt);
}

inline void putAxisRange(UiSnapshot &snapshot, const QString &prefix, const ChartAxisRange &range)
{
    putBool(snapshot, prefix + QStringLiteral(".autoRangeX"), range.autoRangeX);
    putReal(snapshot, prefix + QStringLiteral(".xMin"), range.xMin);
    putReal(snapshot, prefix + QStringLiteral(".xMax"), range.xMax);
    putBool(snapshot, prefix + QStringLiteral(".autoRangeY"), range.autoRangeY);
    putReal(snapshot, prefix + QStringLiteral(".yMin"), range.yMin);
    putReal(snapshot, prefix + QStringLiteral(".yMax"), range.yMax);
    putBool(snapshot, prefix + QStringLiteral(".autoRangeRightY"), range.autoRangeRightY);
    putReal(snapshot, prefix + QStringLiteral(".rightYMin"), range.rightYMin);
    putReal(snapshot, prefix + QStringLiteral(".rightYMax"), range.rightYMax);
    putBool(snapshot, prefix + QStringLiteral(".hasRightY"), range.hasRightY);
}

inline void putOverlay(UiSnapshot &snapshot, const QString &prefix, const PaneOverlaySettings &overlay)
{
    putInt(snapshot, prefix + QStringLiteral(".signal"), static_cast<int>(overlay.signal));
    putInt(snapshot, prefix + QStringLiteral(".axis"), static_cast<int>(overlay.axis));
    putBool(snapshot, prefix + QStringLiteral(".smithOverlayS21"), overlay.smith_overlay_s21);
}

inline void putMarkerVisual(UiSnapshot &snapshot, const QString &prefix, const ChartMarker &marker)
{
    putInt(snapshot, prefix + QStringLiteral(".id"), marker.id);
    putColor(snapshot, prefix + QStringLiteral(".color"), marker.color);
    putText(snapshot, prefix + QStringLiteral(".shape"), markerShapeName(marker.shape));
    putReal(snapshot, prefix + QStringLiteral(".size"), marker.size);
    putBool(snapshot, prefix + QStringLiteral(".colorCustomized"), marker.color_customized);
    putBool(snapshot, prefix + QStringLiteral(".matchLineColor"), marker.match_line_color);
    putText(snapshot, prefix + QStringLiteral(".traceSlot"), markerTraceSlotName(marker.trace_slot));
}

inline void putMarkerData(UiSnapshot &snapshot, const QString &prefix, const ChartMarker &marker)
{
    putInt(snapshot, prefix + QStringLiteral(".freqHz"), marker.freq_hz);
    putBool(snapshot, prefix + QStringLiteral(".visible"), marker.visible);
    putText(snapshot, prefix + QStringLiteral(".name"), marker.name);
}

inline void putDisplayLayout(UiSnapshot &snapshot, const QString &prefix, const DisplayLayout &layout)
{
    putInt(snapshot, prefix + QStringLiteral(".grid"), static_cast<int>(layout.grid));
    putInt(snapshot, prefix + QStringLiteral(".theme"), static_cast<int>(layout.theme));
    for (int i = 0; i < 4; ++i) {
        putInt(snapshot, prefix + QStringLiteral(".chartKind[%1]").arg(i),
               static_cast<int>(layout.chart_kinds[static_cast<std::size_t>(i)]));
    }
}

inline void putSweepSettings(UiSnapshot &snapshot, const QString &prefix,
                             const PersistedSweepSettings &sweep)
{
    putInt(snapshot, prefix + QStringLiteral(".startHz"), sweep.start_hz);
    putInt(snapshot, prefix + QStringLiteral(".stopHz"), sweep.stop_hz);
    putInt(snapshot, prefix + QStringLiteral(".segments"), sweep.segments);
    putInt(snapshot, prefix + QStringLiteral(".points"), sweep.points);
    putInt(snapshot, prefix + QStringLiteral(".mode"), static_cast<int>(sweep.mode));
    putInt(snapshot, prefix + QStringLiteral(".avgCount"), sweep.avg_count);
    putInt(snapshot, prefix + QStringLiteral(".truncCount"), sweep.trunc_count);
    putInt(snapshot, prefix + QStringLiteral(".combineMode"), static_cast<int>(sweep.combine_mode));
}

inline void putCalibration(UiSnapshot &snapshot, const QString &prefix, const Calibration &cal)
{
    putBool(snapshot, prefix + QStringLiteral(".isCalculated"), cal.is_calculated);
    putText(snapshot, prefix + QStringLiteral(".source"), cal.source);
    putBool(snapshot, prefix + QStringLiteral(".shortIdeal"), cal.cal_element.short_is_ideal);
    putReal(snapshot, prefix + QStringLiteral(".shortL0"), cal.cal_element.short_l0);
    putReal(snapshot, prefix + QStringLiteral(".shortL1"), cal.cal_element.short_l1);
    putReal(snapshot, prefix + QStringLiteral(".shortL2"), cal.cal_element.short_l2);
    putReal(snapshot, prefix + QStringLiteral(".shortL3"), cal.cal_element.short_l3);
    putReal(snapshot, prefix + QStringLiteral(".shortLength"), cal.cal_element.short_length);
    putBool(snapshot, prefix + QStringLiteral(".openIdeal"), cal.cal_element.open_is_ideal);
    putReal(snapshot, prefix + QStringLiteral(".openC0"), cal.cal_element.open_c0);
    putReal(snapshot, prefix + QStringLiteral(".openC1"), cal.cal_element.open_c1);
    putReal(snapshot, prefix + QStringLiteral(".openC2"), cal.cal_element.open_c2);
    putReal(snapshot, prefix + QStringLiteral(".openC3"), cal.cal_element.open_c3);
    putReal(snapshot, prefix + QStringLiteral(".openLength"), cal.cal_element.open_length);
    putBool(snapshot, prefix + QStringLiteral(".loadIdeal"), cal.cal_element.load_is_ideal);
    putReal(snapshot, prefix + QStringLiteral(".loadR"), cal.cal_element.load_r);
    putReal(snapshot, prefix + QStringLiteral(".loadL"), cal.cal_element.load_l);
    putReal(snapshot, prefix + QStringLiteral(".loadC"), cal.cal_element.load_c);
    putReal(snapshot, prefix + QStringLiteral(".loadLength"), cal.cal_element.load_length);
    putBool(snapshot, prefix + QStringLiteral(".throughIdeal"), cal.cal_element.through_is_ideal);
    putReal(snapshot, prefix + QStringLiteral(".throughLength"), cal.cal_element.through_length);
    putInt(snapshot, prefix + QStringLiteral(".shortCount"), cal.dataSize(QStringLiteral("short")));
    putInt(snapshot, prefix + QStringLiteral(".openCount"), cal.dataSize(QStringLiteral("open")));
    putInt(snapshot, prefix + QStringLiteral(".loadCount"), cal.dataSize(QStringLiteral("load")));
    putInt(snapshot, prefix + QStringLiteral(".throughCount"), cal.dataSize(QStringLiteral("through")));
}

inline void putChartUnits(UiSnapshot &snapshot, const QString &prefix, ChartWidget *chart)
{
    if (chart == nullptr) {
        putText(snapshot, prefix + QStringLiteral(".units"), QStringLiteral("missing"));
        return;
    }
    if (auto *logmag = qobject_cast<LogMagChart *>(chart)) {
        putInt(snapshot, prefix + QStringLiteral(".logMagUnit"), static_cast<int>(logmag->unit()));
    }
    if (auto *phase = qobject_cast<PhaseChart *>(chart)) {
        putInt(snapshot, prefix + QStringLiteral(".phaseUnit"), static_cast<int>(phase->unit()));
        putBool(snapshot, prefix + QStringLiteral(".phaseUnwrap"), phase->unwrap());
    }
    if (auto *delay = qobject_cast<GroupDelayChart *>(chart)) {
        putInt(snapshot, prefix + QStringLiteral(".groupDelayUnit"), static_cast<int>(delay->unit()));
    }
    if (auto *tdr = qobject_cast<TDRChart *>(chart)) {
        putInt(snapshot, prefix + QStringLiteral(".tdrXUnit"), static_cast<int>(tdr->xUnit()));
        putInt(snapshot, prefix + QStringLiteral(".tdrYUnit"), static_cast<int>(tdr->yUnit()));
    }
    if (auto *smith = qobject_cast<SmithChart *>(chart)) {
        putInt(snapshot, prefix + QStringLiteral(".smithGridMode"), static_cast<int>(smith->gridMode()));
        putBool(snapshot, prefix + QStringLiteral(".smithOverlayS21"), smith->overlayS21());
    }
    if (auto *frequency = qobject_cast<FrequencyChart *>(chart)) {
        putText(snapshot, prefix + QStringLiteral(".xAxisTitle"), frequency->xAxisTitle());
        putText(snapshot, prefix + QStringLiteral(".yAxisTitle"), frequency->yAxisTitle());
        putText(snapshot, prefix + QStringLiteral(".overlayUnitLabel"), frequency->overlayUnitLabel());
    }
}

inline QString settingsValueText(const QVariant &value)
{
    if (value.metaType().id() == QMetaType::QByteArray) {
        return QString::fromLatin1(value.toByteArray().toHex());
    }
    if (value.metaType().id() == QMetaType::QStringList) {
        return value.toStringList().join(QLatin1Char('|'));
    }
    return value.toString();
}

inline void captureRawSettingsKeys(UiSnapshot &snapshot, const QSettings &settings)
{
    const QStringList keys = settings.allKeys();
    putInt(snapshot, QStringLiteral("settings.rawKeyCount"), keys.size());
    for (const QString &key : keys) {
        putText(snapshot, QStringLiteral("settings.raw.") + key, settingsValueText(settings.value(key)));
    }
}

inline void captureSettingsLayer(UiSnapshot &snapshot, ChartThemeMode theme)
{
    QSettings settings;
    settings.sync();
    captureRawSettingsKeys(snapshot, settings);
    const DisplayLayout layout = loadDisplayLayout(settings);
    putDisplayLayout(snapshot, QStringLiteral("settings.layout"), layout);
    putTraceStyleSet(snapshot, QStringLiteral("settings.trace"), loadTraceStyles(settings, layout.theme));
    putAxisStyle(snapshot, QStringLiteral("settings.axis"), loadAxisStyleSettings(settings));
    const auto overlays = loadPaneOverlaySettings(settings);
    for (int i = 0; i < 4; ++i) {
        putOverlay(snapshot, QStringLiteral("settings.overlay.pane[%1]").arg(i),
                   overlays[static_cast<std::size_t>(i)]);
    }
    const PersistedHoverSettings hover = loadHoverSettings(settings);
    putBool(snapshot, QStringLiteral("settings.hover.readout"), hover.show_hover_readout);
    putBool(snapshot, QStringLiteral("settings.hover.crosshairs"), hover.show_crosshairs);
    putSweepSettings(snapshot, QStringLiteral("settings.sweep"), loadSweepSettings(settings));
    putText(snapshot, QStringLiteral("settings.driver"),
            vnaDriverOverrideKey(loadDriverOverride(settings)));
    putInt(snapshot, QStringLiteral("settings.colorPalette"),
           static_cast<int>(loadColorPickerPalette(settings)));
    putText(snapshot, QStringLiteral("settings.recentFiles"),
            loadRecentFiles(settings).join(QLatin1Char('|')));
    putText(snapshot, QStringLiteral("settings.windowGeometry"),
            QString::fromLatin1(settings.value(QStringLiteral("window/geometry")).toByteArray().toHex()));

    const int marker_count = settings.value(QStringLiteral("marker/count"), 0).toInt();
    putInt(snapshot, QStringLiteral("settings.markerCount"), marker_count);
    MarkerModel loaded;
    for (int i = 0; i < marker_count; ++i) {
        loaded.addMarker(0, QColor(), QStringLiteral("M%1").arg(i + 1));
    }
    loadMarkerStyles(settings, loaded, theme);
    for (int i = 0; i < marker_count && i < static_cast<int>(loaded.markers().size()); ++i) {
        putMarkerVisual(snapshot, QStringLiteral("settings.marker[%1]").arg(i),
                        loaded.markers()[static_cast<std::size_t>(i)]);
    }
}

inline void captureLiveLayer(UiSnapshot &snapshot, MainWindow &window)
{
    putDisplayLayout(snapshot, QStringLiteral("live.layout"), window.currentDisplayLayout());
    putTraceStyleSet(snapshot, QStringLiteral("live.trace"), window.currentTraceStyles());
    putAxisStyle(snapshot, QStringLiteral("live.axis"), window.currentAxisStyle());
    putBool(snapshot, QStringLiteral("live.hover.readout"),
            window.hoverMode().persistentHoverEnabled());
    putBool(snapshot, QStringLiteral("live.hover.crosshairs"),
            window.hoverMode().persistentCrosshairsEnabled());

    auto *controller = window.findChild<VnaController *>();
    if (controller == nullptr) {
        putText(snapshot, QStringLiteral("live.controller"), QStringLiteral("missing"));
        return;
    }
    putText(snapshot, QStringLiteral("live.calibrationSummary"), controller->calibrationSummary());
    putCalibration(snapshot, QStringLiteral("live.calibration"), controller->workingCalibration());
    const auto &markers = controller->markers().markers();
    putInt(snapshot, QStringLiteral("live.markerCount"), static_cast<int>(markers.size()));
    for (std::size_t i = 0; i < markers.size(); ++i) {
        const QString prefix = QStringLiteral("live.marker[%1]").arg(static_cast<int>(i));
        putMarkerVisual(snapshot, prefix, markers[i]);
        putMarkerData(snapshot, prefix, markers[i]);
    }
}

inline void captureDrawnLayer(UiSnapshot &snapshot, MainWindow &window)
{
    for (int i = 0; i < 4; ++i) {
        const QString prefix = QStringLiteral("drawn.pane[%1]").arg(i);
        ChartWidget *chart = window.chartPane(i);
        putBool(snapshot, prefix + QStringLiteral(".present"), chart != nullptr);
        putBool(snapshot, prefix + QStringLiteral(".poppedOut"), window.isChartPanePoppedOut(i));
        if (chart == nullptr) {
            continue;
        }
        putInt(snapshot, prefix + QStringLiteral(".chartKind"), static_cast<int>(chart->chartKind()));
        putInt(snapshot, prefix + QStringLiteral(".theme"), static_cast<int>(chart->theme().mode));
        putTraceStyleSet(snapshot, prefix + QStringLiteral(".trace"), chart->traceStyles());
        putAxisStyle(snapshot, prefix + QStringLiteral(".axisStyle"), chart->axisStyle());
        putAxisRange(snapshot, prefix + QStringLiteral(".range"), chart->cartesianAxisRange());
        putBool(snapshot, prefix + QStringLiteral(".viewport.autoX"), chart->viewport().autoRangeX());
        putBool(snapshot, prefix + QStringLiteral(".viewport.autoY"), chart->viewport().autoRangeY());
        putBool(snapshot, prefix + QStringLiteral(".viewport.autoRightY"),
                chart->viewport().autoRangeRightY());
        putReal(snapshot, prefix + QStringLiteral(".viewport.xMin"), chart->viewport().xMin());
        putReal(snapshot, prefix + QStringLiteral(".viewport.xMax"), chart->viewport().xMax());
        putReal(snapshot, prefix + QStringLiteral(".viewport.yMin"), chart->viewport().yMin());
        putReal(snapshot, prefix + QStringLiteral(".viewport.yMax"), chart->viewport().yMax());
        putReal(snapshot, prefix + QStringLiteral(".viewport.rightYMin"), chart->viewport().rightYMin());
        putReal(snapshot, prefix + QStringLiteral(".viewport.rightYMax"), chart->viewport().rightYMax());
        putOverlay(snapshot, prefix + QStringLiteral(".overlay"), chart->overlaySettings());
        putChartUnits(snapshot, prefix, chart);
        putBool(snapshot, prefix + QStringLiteral(".hasCartesianAxes"), chart->hasCartesianAxes());
        if (chart->drawsFrequencyMarkers()) {
            const auto &markers = chart->markers().markers();
            putInt(snapshot, prefix + QStringLiteral(".markerCount"), static_cast<int>(markers.size()));
            for (const ChartMarker &marker : markers) {
                const QString marker_prefix =
                    prefix + QStringLiteral(".marker[%1]").arg(marker.id);
                putMarkerVisual(snapshot, marker_prefix, marker);
                putColor(snapshot, marker_prefix + QStringLiteral(".resolvedColor"),
                         chart->resolvedFrequencyMarkerColor(marker));
            }
        }
    }
}

inline void captureTraceStyleDialogLayer(UiSnapshot &snapshot, MainWindow &window)
{
    auto *dialog = window.findChild<TraceStyleDialog *>();
    const bool open = dialog != nullptr && dialog->isVisible();
    putBool(snapshot, QStringLiteral("dialog.trace.open"), open);
    if (!open) {
        return;
    }
    putTraceStyleSet(snapshot, QStringLiteral("dialog.trace.original"), dialog->originalStyles());
    putTraceStyleSet(snapshot, QStringLiteral("dialog.trace.current"), dialog->styles());
    putInt(snapshot, QStringLiteral("dialog.trace.selectedSlot"),
           static_cast<int>(dialog->selectedSlot()));
    const auto entries = dialog->traceEntries();
    putInt(snapshot, QStringLiteral("dialog.trace.entryCount"), static_cast<int>(entries.size()));
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const QString prefix = QStringLiteral("dialog.trace.entry[%1]").arg(static_cast<int>(i));
        putText(snapshot, prefix + QStringLiteral(".name"), entries[i].name);
        putInt(snapshot, prefix + QStringLiteral(".slot"), static_cast<int>(entries[i].slot));
    }
    auto *list = dialog->findChild<QListWidget *>(QStringLiteral("traceStyleList"));
    putInt(snapshot, QStringLiteral("dialog.trace.listCount"), list != nullptr ? list->count() : -1);
    if (list != nullptr) {
        for (int i = 0; i < list->count(); ++i) {
            const QListWidgetItem *item = list->item(i);
            putText(snapshot, QStringLiteral("dialog.trace.list[%1]").arg(i),
                    item != nullptr ? item->text() : QString());
        }
    }
    auto *line = dialog->findChild<QPushButton *>(QStringLiteral("traceLineColor"));
    auto *marker = dialog->findChild<QPushButton *>(QStringLiteral("traceMarkerColor"));
    putText(snapshot, QStringLiteral("dialog.trace.lineSwatch"),
            line != nullptr ? line->text() : QStringLiteral("missing"));
    putBool(snapshot, QStringLiteral("dialog.trace.lineSwatchEnabled"),
            line != nullptr && line->isEnabled());
    putText(snapshot, QStringLiteral("dialog.trace.markerSwatch"),
            marker != nullptr ? marker->text() : QStringLiteral("missing"));
    putBool(snapshot, QStringLiteral("dialog.trace.markerSwatchEnabled"),
            marker != nullptr && marker->isEnabled());
}

inline UiSnapshot captureUiSnapshot(MainWindow &window)
{
    UiSnapshot snapshot;
    captureSettingsLayer(snapshot, window.currentDisplayLayout().theme);
    captureLiveLayer(snapshot, window);
    captureDrawnLayer(snapshot, window);
    captureTraceStyleDialogLayer(snapshot, window);
    return snapshot;
}

inline bool snapFieldsEqual(const SnapField &expected, const SnapField &actual)
{
    if (expected.kind != actual.kind) {
        return false;
    }
    if (expected.kind == SnapKind::Real) {
        if (std::isnan(expected.real) || std::isnan(actual.real)) {
            return std::isnan(expected.real) && std::isnan(actual.real);
        }
        if (std::isinf(expected.real) || std::isinf(actual.real)) {
            return expected.real == actual.real;
        }
        return expected.real == actual.real;
    }
    return expected.text == actual.text;
}

inline QString snapFieldText(const SnapField &field)
{
    return field.text;
}

inline QString diffUiSnapshots(const UiSnapshot &expected, const UiSnapshot &actual,
                               const QString &context = {})
{
    QStringList lines;
    for (auto it = expected.fields.cbegin(); it != expected.fields.cend(); ++it) {
        const auto found = actual.fields.constFind(it.key());
        if (found == actual.fields.cend()) {
            lines.append(QStringLiteral("  %1: missing in actual (expected %2)")
                             .arg(it.key(), snapFieldText(it.value())));
            continue;
        }
        if (!snapFieldsEqual(it.value(), found.value())) {
            lines.append(QStringLiteral("  %1: expected %2 got %3")
                             .arg(it.key(), snapFieldText(it.value()), snapFieldText(found.value())));
        }
    }
    for (auto it = actual.fields.cbegin(); it != actual.fields.cend(); ++it) {
        if (!expected.fields.contains(it.key())) {
            lines.append(QStringLiteral("  %1: unexpected in actual (got %2)")
                             .arg(it.key(), snapFieldText(it.value())));
        }
    }
    if (lines.isEmpty()) {
        return {};
    }
    QString header = context.isEmpty()
                         ? QStringLiteral("%1 fields differed:").arg(lines.size())
                         : QStringLiteral("%1: %2 fields differed:").arg(context).arg(lines.size());
    return header + QLatin1Char('\n') + lines.join(QLatin1Char('\n'));
}

inline UiSnapshot snapshotFieldsWithPrefix(const UiSnapshot &snapshot, const QString &prefix)
{
    UiSnapshot filtered;
    for (auto it = snapshot.fields.cbegin(); it != snapshot.fields.cend(); ++it) {
        if (it.key().startsWith(prefix)) {
            filtered.fields.insert(it.key(), it.value());
        }
    }
    return filtered;
}

inline QString diffUiSnapshotsPrefix(const UiSnapshot &expected, const UiSnapshot &actual,
                                     const QString &prefix, const QString &context)
{
    return diffUiSnapshots(snapshotFieldsWithPrefix(expected, prefix),
                           snapshotFieldsWithPrefix(actual, prefix), context);
}

inline UiSnapshot snapshotWithoutDialogFields(const UiSnapshot &snapshot)
{
    UiSnapshot filtered;
    for (auto it = snapshot.fields.cbegin(); it != snapshot.fields.cend(); ++it) {
        if (!it.key().startsWith(QStringLiteral("dialog."))) {
            filtered.fields.insert(it.key(), it.value());
        }
    }
    return filtered;
}

inline bool persistedSnapshotField(const QString &path)
{
    if (path.startsWith(QStringLiteral("dialog."))) {
        return false;
    }
    if (path.contains(QStringLiteral(".range.")) || path.contains(QStringLiteral(".viewport."))) {
        return false;
    }
    if (path.endsWith(QStringLiteral(".freqHz")) || path.endsWith(QStringLiteral(".visible"))
        || path.endsWith(QStringLiteral(".name"))) {
        return false;
    }
    if (path.endsWith(QStringLiteral(".poppedOut"))) {
        return false;
    }
    return true;
}

inline UiSnapshot snapshotPersistedFields(const UiSnapshot &snapshot)
{
    UiSnapshot filtered;
    for (auto it = snapshot.fields.cbegin(); it != snapshot.fields.cend(); ++it) {
        if (persistedSnapshotField(it.key())) {
            filtered.fields.insert(it.key(), it.value());
        }
    }
    return filtered;
}

inline QString diffUiSnapshotsPair(const UiSnapshot &expected_live, const UiSnapshot &actual_live,
                                   const UiSnapshot &expected_restored,
                                   const UiSnapshot &actual_restored, const QString &context)
{
    const QString live = diffUiSnapshots(expected_live, actual_live, context + QStringLiteral(" live"));
    const QString restored =
        diffUiSnapshots(expected_restored, actual_restored, context + QStringLiteral(" restored"));
    if (live.isEmpty()) {
        return restored;
    }
    if (restored.isEmpty()) {
        return live;
    }
    return live + QLatin1Char('\n') + restored;
}

inline QString diffUiSnapshotsPairPersistedRestore(const UiSnapshot &expected_live,
                                                   const UiSnapshot &actual_live,
                                                   const UiSnapshot &expected_restored,
                                                   const UiSnapshot &actual_restored,
                                                   const QString &context)
{
    const QString live = diffUiSnapshots(expected_live, actual_live, context + QStringLiteral(" live"));
    const QString restored =
        diffUiSnapshots(snapshotPersistedFields(expected_restored), snapshotPersistedFields(actual_restored),
                        context + QStringLiteral(" restored"));
    if (live.isEmpty()) {
        return restored;
    }
    if (restored.isEmpty()) {
        return live;
    }
    return live + QLatin1Char('\n') + restored;
}

}  // namespace nanovna::scenario
