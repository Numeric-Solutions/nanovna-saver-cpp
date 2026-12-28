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

#include "ui/charts/MarkerStyle.hpp"
#include "ui/charts/TraceStyle.hpp"

#include <QFileInfo>
#include <QMetaType>
#include <QSettings>
#include <QVariant>

#include <cmath>

namespace nanovna {
namespace {

SweepMode modeFromInt(int value, bool *ok)
{
    if (value == static_cast<int>(SweepMode::Single) || value == static_cast<int>(SweepMode::Continuous)
        || value == static_cast<int>(SweepMode::Average)) {
        *ok = true;
        return static_cast<SweepMode>(value);
    }
    *ok = false;
    return SweepMode::Single;
}

bool readInt64(const QSettings &settings, const QString &key, std::int64_t *value)
{
    if (!settings.contains(key)) {
        return false;
    }
    bool ok = false;
    const qlonglong parsed = settings.value(key).toLongLong(&ok);
    if (!ok) {
        return false;
    }
    *value = static_cast<std::int64_t>(parsed);
    return true;
}

bool readInt(const QSettings &settings, const QString &key, int *value)
{
    if (!settings.contains(key)) {
        return false;
    }
    bool ok = false;
    const int parsed = settings.value(key).toInt(&ok);
    if (!ok) {
        return false;
    }
    *value = parsed;
    return true;
}

}  // namespace

void saveSweepSettings(QSettings &settings, const PersistedSweepSettings &sweep)
{
    settings.setValue(QStringLiteral("sweep/start_hz"), static_cast<qlonglong>(sweep.start_hz));
    settings.setValue(QStringLiteral("sweep/stop_hz"), static_cast<qlonglong>(sweep.stop_hz));
    settings.setValue(QStringLiteral("sweep/segments"), sweep.segments);
    settings.setValue(QStringLiteral("sweep/points"), sweep.points);
    settings.setValue(QStringLiteral("sweep/mode"), static_cast<int>(sweep.mode));
    settings.setValue(QStringLiteral("sweep/avgCount"), sweep.avg_count);
    settings.setValue(QStringLiteral("sweep/truncCount"), sweep.trunc_count);
    settings.setValue(QStringLiteral("sweep/combineMode"), static_cast<int>(sweep.combine_mode));
}

PersistedSweepSettings loadSweepSettings(const QSettings &settings)
{
    PersistedSweepSettings sweep;
    std::int64_t start_hz = sweep.start_hz;
    std::int64_t stop_hz = sweep.stop_hz;
    int segments = sweep.segments;
    int points = sweep.points;
    int mode_value = static_cast<int>(sweep.mode);
    int avg_count = sweep.avg_count;
    int trunc_count = sweep.trunc_count;
    int combine_value = static_cast<int>(sweep.combine_mode);

    const bool have_start = readInt64(settings, QStringLiteral("sweep/start_hz"), &start_hz);
    const bool have_stop = readInt64(settings, QStringLiteral("sweep/stop_hz"), &stop_hz);
    const bool have_segments = readInt(settings, QStringLiteral("sweep/segments"), &segments);
    const bool have_points = readInt(settings, QStringLiteral("sweep/points"), &points);
    const bool have_mode = readInt(settings, QStringLiteral("sweep/mode"), &mode_value);
    const bool have_avg = readInt(settings, QStringLiteral("sweep/avgCount"), &avg_count);
    const bool have_trunc = readInt(settings, QStringLiteral("sweep/truncCount"), &trunc_count);
    const bool have_combine = settings.contains(QStringLiteral("sweep/combineMode"));
    const bool combine_parsed =
        have_combine && readInt(settings, QStringLiteral("sweep/combineMode"), &combine_value);

    bool mode_ok = true;
    const SweepMode mode = have_mode ? modeFromInt(mode_value, &mode_ok) : sweep.mode;
    const bool range_ok = (!have_start || start_hz >= 1) && (!have_stop || stop_hz > start_hz)
        && !(have_start && have_stop && start_hz >= stop_hz);
    const bool segments_ok = !have_segments || (segments >= 1 && segments <= 64);
    const bool points_ok = !have_points || (points >= 11 && points <= 4096);
    const bool avg_ok = !have_avg || (avg_count >= 1 && avg_count <= 64);
    const bool trunc_ok = !have_trunc || (trunc_count >= 0 && trunc_count <= 32);

    if (!range_ok || !segments_ok || !points_ok || !avg_ok || !trunc_ok || (have_mode && !mode_ok)) {
        return PersistedSweepSettings{};
    }

    if (have_start) {
        sweep.start_hz = start_hz;
    }
    if (have_stop) {
        sweep.stop_hz = stop_hz;
    }
    if (sweep.start_hz >= sweep.stop_hz) {
        return PersistedSweepSettings{};
    }
    if (have_segments) {
        sweep.segments = segments;
    }
    if (have_points) {
        sweep.points = points;
    }
    if (have_mode) {
        sweep.mode = mode;
    }
    if (have_avg) {
        sweep.avg_count = avg_count;
    }
    if (have_trunc) {
        sweep.trunc_count = trunc_count;
    }
    if (combine_parsed && isValidAverageCombineMode(combine_value)) {
        sweep.combine_mode = averageCombineModeFromInt(combine_value);
        sweep.avg_count = snapAverageCount(sweep.combine_mode, sweep.avg_count);
        sweep.trunc_count = snapTruncateCount(sweep.combine_mode, sweep.avg_count, sweep.trunc_count);
    } else if (!have_combine && sweep.trunc_count > 0 && sweep.avg_count >= kTrimmedAverageMin
               && sweep.trunc_count < sweep.avg_count) {
        // Older settings stored a usable Truncates count without a combining mode.
        sweep.combine_mode = AverageCombineMode::TrimmedMean;
        sweep.trunc_count = snapTruncateCount(sweep.combine_mode, sweep.avg_count, sweep.trunc_count);
    } else {
        sweep.combine_mode = AverageCombineMode::Mean;
    }
    return sweep;
}

void saveDriverOverride(QSettings &settings, VnaDriverOverride driver_override)
{
    const VnaDriverOverride clean = vnaDriverOverrideFromInt(static_cast<int>(driver_override));
    settings.setValue(QStringLiteral("hardware/driverOverride"), vnaDriverOverrideKey(clean));
}

VnaDriverOverride loadDriverOverride(const QSettings &settings)
{
    const QString key = QStringLiteral("hardware/driverOverride");
    if (!settings.contains(key)) {
        return VnaDriverOverride::Auto;
    }
    const QVariant value = settings.value(key);
    bool int_ok = false;
    const int as_int = value.toInt(&int_ok);
    if (int_ok && value.metaType().id() != QMetaType::QString && isValidVnaDriverOverride(as_int)) {
        return vnaDriverOverrideFromInt(as_int);
    }
    bool key_ok = false;
    const VnaDriverOverride parsed = vnaDriverOverrideFromKey(value.toString(), &key_ok);
    if (!key_ok) {
        return VnaDriverOverride::Auto;
    }
    return parsed;
}

void saveHoverSettings(QSettings &settings, const PersistedHoverSettings &hover)
{
    const bool hover_on = hover.show_hover_readout || hover.show_crosshairs;
    const bool crosshairs_on = hover.show_crosshairs && hover_on;
    settings.setValue(QStringLiteral("display/showHoverReadout"), hover_on);
    settings.setValue(QStringLiteral("display/showCrosshairs"), crosshairs_on);
}

PersistedHoverSettings loadHoverSettings(const QSettings &settings)
{
    PersistedHoverSettings hover;
    if (settings.contains(QStringLiteral("display/showHoverReadout"))) {
        hover.show_hover_readout = settings.value(QStringLiteral("display/showHoverReadout")).toBool();
    }
    if (settings.contains(QStringLiteral("display/showCrosshairs"))) {
        hover.show_crosshairs = settings.value(QStringLiteral("display/showCrosshairs")).toBool();
    }
    if (hover.show_crosshairs) {
        hover.show_hover_readout = true;
    }
    if (!hover.show_hover_readout) {
        hover.show_crosshairs = false;
    }
    return hover;
}

namespace {

QString tracePrefix(const QString &role)
{
    return QStringLiteral("trace/%1/").arg(role);
}

void saveOneTraceStyle(QSettings &settings, const QString &role, const TraceStyle &style)
{
    const QString prefix = tracePrefix(role);
    settings.setValue(prefix + QStringLiteral("lineColor"), colorToHex(style.lineColor));
    settings.setValue(prefix + QStringLiteral("lineWidth"), style.lineWidth);
    settings.setValue(prefix + QStringLiteral("lineStyle"), lineStyleName(style.lineStyle));
    settings.setValue(prefix + QStringLiteral("connected"), style.connected);
    settings.setValue(prefix + QStringLiteral("markerShape"), pointMarkerShapeName(style.markerShape));
    settings.setValue(prefix + QStringLiteral("markerSize"), style.markerSize);
    settings.setValue(prefix + QStringLiteral("markerColor"), colorToHex(style.markerColor));
    settings.setValue(prefix + QStringLiteral("markerUsesLineColor"), style.markerUsesLineColor);
    settings.setValue(prefix + QStringLiteral("hidden"), style.hidden);
}

QColor loadTraceColor(const QVariant &value, const QColor &fallback)
{
    const QColor parsed = colorFromHex(value.toString(), fallback);
    if (!parsed.isValid() || parsed.alpha() == 0) {
        return fallback;
    }
    return parsed;
}

bool loadStrictBool(const QVariant &value, bool fallback)
{
    if (value.metaType().id() == QMetaType::Bool) {
        return value.toBool();
    }
    const QString text = value.toString().trimmed().toLower();
    if (text == QLatin1String("true") || text == QLatin1String("1") || text == QLatin1String("yes")) {
        return true;
    }
    if (text == QLatin1String("false") || text == QLatin1String("0") || text == QLatin1String("no")) {
        return false;
    }
    return fallback;
}

TraceStyle loadOneTraceStyle(const QSettings &settings, const QString &role, const TraceStyle &fallback)
{
    TraceStyle style = fallback;
    const QString prefix = tracePrefix(role);
    if (settings.contains(prefix + QStringLiteral("lineColor"))) {
        style.lineColor = loadTraceColor(settings.value(prefix + QStringLiteral("lineColor")), fallback.lineColor);
    }
    if (settings.contains(prefix + QStringLiteral("lineWidth"))) {
        bool ok = false;
        const double width = settings.value(prefix + QStringLiteral("lineWidth")).toDouble(&ok);
        style.lineWidth = (ok && std::isfinite(width)) ? width : fallback.lineWidth;
    }
    if (settings.contains(prefix + QStringLiteral("lineStyle"))) {
        bool ok = false;
        style.lineStyle =
            lineStyleFromName(settings.value(prefix + QStringLiteral("lineStyle")).toString(), &ok);
        if (!ok) {
            style.lineStyle = fallback.lineStyle;
        }
    }
    if (settings.contains(prefix + QStringLiteral("connected"))) {
        style.connected = loadStrictBool(settings.value(prefix + QStringLiteral("connected")), fallback.connected);
    }
    if (settings.contains(prefix + QStringLiteral("markerShape"))) {
        bool ok = false;
        style.markerShape = pointMarkerShapeFromName(
            settings.value(prefix + QStringLiteral("markerShape")).toString(), &ok);
        if (!ok) {
            style.markerShape = fallback.markerShape;
        }
    }
    if (settings.contains(prefix + QStringLiteral("markerSize"))) {
        bool ok = false;
        const double size = settings.value(prefix + QStringLiteral("markerSize")).toDouble(&ok);
        style.markerSize = (ok && std::isfinite(size)) ? size : fallback.markerSize;
    }
    if (settings.contains(prefix + QStringLiteral("markerColor"))) {
        style.markerColor =
            loadTraceColor(settings.value(prefix + QStringLiteral("markerColor")), fallback.markerColor);
    }
    if (settings.contains(prefix + QStringLiteral("markerUsesLineColor"))) {
        style.markerUsesLineColor = loadStrictBool(
            settings.value(prefix + QStringLiteral("markerUsesLineColor")), fallback.markerUsesLineColor);
    }
    if (settings.contains(prefix + QStringLiteral("hidden"))) {
        style.hidden = loadStrictBool(settings.value(prefix + QStringLiteral("hidden")), fallback.hidden);
    }
    return sanitizeTraceStyle(style, fallback);
}

}  // namespace

void saveTraceStyles(QSettings &settings, const TraceStyleSet &styles)
{
    saveOneTraceStyle(settings, QStringLiteral("primary"), styles.primary);
    saveOneTraceStyle(settings, QStringLiteral("reference"), styles.reference);
    saveOneTraceStyle(settings, QStringLiteral("overlay"), styles.overlay);
    saveOneTraceStyle(settings, QStringLiteral("tertiary"), styles.tertiary);
}

TraceStyleSet loadTraceStyles(const QSettings &settings, ChartThemeMode mode)
{
    const TraceStyleSet defaults = defaultTraceStyles(mode);
    TraceStyleSet styles;
    styles.primary = loadOneTraceStyle(settings, QStringLiteral("primary"), defaults.primary);
    styles.reference = loadOneTraceStyle(settings, QStringLiteral("reference"), defaults.reference);
    styles.overlay = loadOneTraceStyle(settings, QStringLiteral("overlay"), defaults.overlay);
    styles.tertiary = loadOneTraceStyle(settings, QStringLiteral("tertiary"), defaults.tertiary);
    return styles;
}

void savePaneOverlaySettings(QSettings &settings, const std::array<PaneOverlaySettings, 4> &panes)
{
    for (int i = 0; i < 4; ++i) {
        const PaneOverlaySettings clean = sanitizePaneOverlaySettings(panes[static_cast<std::size_t>(i)]);
        const QString prefix = QStringLiteral("overlay/pane%1/").arg(i);
        settings.setValue(prefix + QStringLiteral("signal"), static_cast<int>(clean.signal));
        settings.setValue(prefix + QStringLiteral("axis"), static_cast<int>(clean.axis));
        settings.setValue(prefix + QStringLiteral("smithS21"), clean.smith_overlay_s21);
    }
}

std::array<PaneOverlaySettings, 4> loadPaneOverlaySettings(const QSettings &settings)
{
    std::array<PaneOverlaySettings, 4> panes{};
    for (int i = 0; i < 4; ++i) {
        PaneOverlaySettings pane;
        const QString prefix = QStringLiteral("overlay/pane%1/").arg(i);
        if (settings.contains(prefix + QStringLiteral("signal"))) {
            bool ok = false;
            const int value = settings.value(prefix + QStringLiteral("signal")).toInt(&ok);
            pane.signal = ok ? overlaySignalFromInt(value) : OverlaySignal::None;
        }
        if (settings.contains(prefix + QStringLiteral("axis"))) {
            bool ok = false;
            const int value = settings.value(prefix + QStringLiteral("axis")).toInt(&ok);
            pane.axis = ok ? overlayAxisFromInt(value) : OverlayAxis::AutoMatchUnits;
        }
        if (settings.contains(prefix + QStringLiteral("smithS21"))) {
            const QVariant value = settings.value(prefix + QStringLiteral("smithS21"));
            if (value.metaType().id() == QMetaType::Bool) {
                pane.smith_overlay_s21 = value.toBool();
            } else {
                const QString text = value.toString().trimmed().toLower();
                if (text == QLatin1String("true") || text == QLatin1String("1")
                    || text == QLatin1String("yes")) {
                    pane.smith_overlay_s21 = true;
                } else if (text == QLatin1String("false") || text == QLatin1String("0")
                           || text == QLatin1String("no")) {
                    pane.smith_overlay_s21 = false;
                }
            }
        }
        panes[static_cast<std::size_t>(i)] = sanitizePaneOverlaySettings(pane);
    }
    return panes;
}

void resetTraceStyles(QSettings &settings)
{
    settings.remove(QStringLiteral("trace"));
}

void saveColorPickerPalette(QSettings &settings, ColorPaletteId palette)
{
    settings.setValue(QStringLiteral("display/colorPickerPalette"),
                      colorPaletteKey(sanitizeColorPalette(palette)));
}

ColorPaletteId loadColorPickerPalette(const QSettings &settings)
{
    const QString key = QStringLiteral("display/colorPickerPalette");
    if (!settings.contains(key)) {
        return kDefaultColorPalette;
    }
    bool ok = false;
    const ColorPaletteId parsed = colorPaletteFromKey(settings.value(key).toString(), &ok);
    if (!ok) {
        return kDefaultColorPalette;
    }
    return sanitizeColorPalette(parsed);
}

void saveAxisStyleSettings(QSettings &settings, const AxisStyleSettings &style)
{
    const AxisStyleSettings clean = sanitizeAxisStyleSettings(style);
    settings.setValue(QStringLiteral("axis/showHorizontalGrid"), clean.showHorizontalGrid);
    settings.setValue(QStringLiteral("axis/showVerticalGrid"), clean.showVerticalGrid);
    settings.setValue(QStringLiteral("axis/showMinorTicksX"), clean.showMinorTicksX);
    settings.setValue(QStringLiteral("axis/showMinorTicksY"), clean.showMinorTicksY);
    settings.setValue(QStringLiteral("axis/minorTicksPerMajor"), clean.minorTicksPerMajor);
    settings.setValue(QStringLiteral("axis/axisFontSizePt"), clean.axisFontSizePt);
}

AxisStyleSettings loadAxisStyleSettings(const QSettings &settings)
{
    AxisStyleSettings style = defaultAxisStyleSettings();
    if (settings.contains(QStringLiteral("axis/showHorizontalGrid"))) {
        style.showHorizontalGrid = loadStrictBool(settings.value(QStringLiteral("axis/showHorizontalGrid")),
                                                  style.showHorizontalGrid);
    }
    if (settings.contains(QStringLiteral("axis/showVerticalGrid"))) {
        style.showVerticalGrid =
            loadStrictBool(settings.value(QStringLiteral("axis/showVerticalGrid")), style.showVerticalGrid);
    }
    if (settings.contains(QStringLiteral("axis/showMinorTicksX"))) {
        style.showMinorTicksX =
            loadStrictBool(settings.value(QStringLiteral("axis/showMinorTicksX")), style.showMinorTicksX);
    }
    if (settings.contains(QStringLiteral("axis/showMinorTicksY"))) {
        style.showMinorTicksY =
            loadStrictBool(settings.value(QStringLiteral("axis/showMinorTicksY")), style.showMinorTicksY);
    }
    if (settings.contains(QStringLiteral("axis/minorTicksPerMajor"))) {
        bool ok = false;
        const int count = settings.value(QStringLiteral("axis/minorTicksPerMajor")).toInt(&ok);
        if (ok && count >= kMinorTicksPerMajorMin && count <= kMinorTicksPerMajorMax) {
            style.minorTicksPerMajor = count;
        }
    }
    if (settings.contains(QStringLiteral("axis/axisFontSizePt"))) {
        bool ok = false;
        const double size = settings.value(QStringLiteral("axis/axisFontSizePt")).toDouble(&ok);
        if (ok && std::isfinite(size) && size >= kAxisFontSizePtMin && size <= kAxisFontSizePtMax) {
            style.axisFontSizePt = size;
        }
    }
    return sanitizeAxisStyleSettings(style);
}

void resetAxisStyleSettings(QSettings &settings)
{
    settings.remove(QStringLiteral("axis"));
}

void saveMarkerStyles(QSettings &settings, const std::vector<ChartMarker> &markers)
{
    settings.remove(QStringLiteral("marker"));
    settings.setValue(QStringLiteral("marker/count"), static_cast<int>(markers.size()));
    for (std::size_t i = 0; i < markers.size(); ++i) {
        const ChartMarker &marker = markers[i];
        const QString prefix = QStringLiteral("marker/%1/").arg(static_cast<int>(i));
        settings.setValue(prefix + QStringLiteral("id"), marker.id);
        settings.setValue(prefix + QStringLiteral("color"), colorToHex(marker.color));
        settings.setValue(prefix + QStringLiteral("shape"), markerShapeName(marker.shape));
        settings.setValue(prefix + QStringLiteral("size"), marker.size);
        settings.setValue(prefix + QStringLiteral("colorCustomized"), marker.color_customized);
        settings.setValue(prefix + QStringLiteral("matchLineColor"), marker.match_line_color);
        settings.setValue(prefix + QStringLiteral("traceSlot"), markerTraceSlotName(marker.trace_slot));
    }
}

void loadMarkerStyles(const QSettings &settings, MarkerModel &markers, ChartThemeMode mode)
{
    const auto &list = markers.markers();
    for (std::size_t i = 0; i < list.size(); ++i) {
        ChartMarker marker = list[i];
        MarkerVisualStyle style = defaultMarkerVisualStyle(mode, static_cast<int>(i));
        MarkerTraceSlot slot = MarkerTraceSlot::Primary;
        const QString prefix = QStringLiteral("marker/%1/").arg(static_cast<int>(i));
        if (settings.contains(prefix + QStringLiteral("color"))) {
            const QColor parsed =
                colorFromHex(settings.value(prefix + QStringLiteral("color")).toString(), style.color);
            if (parsed.isValid() && parsed.alpha() != 0) {
                style.color = parsed;
            }
        }
        if (settings.contains(prefix + QStringLiteral("shape"))) {
            bool ok = false;
            style.shape = markerShapeFromName(settings.value(prefix + QStringLiteral("shape")).toString(), &ok);
            if (!ok) {
                style.shape = MarkerShape::Triangle;
            }
        }
        if (settings.contains(prefix + QStringLiteral("size"))) {
            bool ok = false;
            const double size = settings.value(prefix + QStringLiteral("size")).toDouble(&ok);
            style.size = (ok && std::isfinite(size)) ? size : kFrequencyMarkerSizeDefault;
        }
        if (settings.contains(prefix + QStringLiteral("colorCustomized"))) {
            style.colorCustomized =
                loadStrictBool(settings.value(prefix + QStringLiteral("colorCustomized")), false);
        } else if (settings.contains(prefix + QStringLiteral("color"))) {
            style.colorCustomized =
                style.color.rgb() != defaultFrequencyMarkerColor(mode, static_cast<int>(i)).rgb();
        }
        if (settings.contains(prefix + QStringLiteral("matchLineColor"))) {
            style.matchLineColor =
                loadStrictBool(settings.value(prefix + QStringLiteral("matchLineColor")), false);
        }
        if (settings.contains(prefix + QStringLiteral("traceSlot"))) {
            bool ok = false;
            slot = markerTraceSlotFromName(settings.value(prefix + QStringLiteral("traceSlot")).toString(), &ok);
            if (!ok) {
                slot = MarkerTraceSlot::Primary;
            }
        }
        marker.applyVisualStyle(sanitizeMarkerVisualStyle(style, defaultMarkerVisualStyle(mode, static_cast<int>(i))));
        marker.trace_slot = sanitizeMarkerTraceSlot(slot);
        markers.setVisualStyle(marker.id, marker.visualStyle());
        markers.setTraceSlot(marker.id, marker.trace_slot);
    }
}

void resetMarkerStyles(QSettings &settings)
{
    settings.remove(QStringLiteral("marker"));
}

void rememberRecentFile(QSettings &settings, const QString &path)
{
    if (path.isEmpty()) {
        return;
    }
    const QString canonical = QFileInfo(path).absoluteFilePath();
    QStringList recent = settings.value(QStringLiteral("files/recent")).toStringList();
    recent.removeAll(canonical);
    recent.removeAll(path);
    recent.prepend(canonical);
    while (recent.size() > kMaxRecentFiles) {
        recent.removeLast();
    }
    settings.setValue(QStringLiteral("files/recent"), recent);
}

void forgetRecentFile(QSettings &settings, const QString &path)
{
    QStringList recent = settings.value(QStringLiteral("files/recent")).toStringList();
    recent.removeAll(path);
    recent.removeAll(QFileInfo(path).absoluteFilePath());
    settings.setValue(QStringLiteral("files/recent"), recent);
}

QStringList loadRecentFiles(const QSettings &settings)
{
    QStringList recent = settings.value(QStringLiteral("files/recent")).toStringList();
    QStringList cleaned;
    for (const QString &path : recent) {
        if (!path.trimmed().isEmpty()) {
            cleaned.append(path);
        }
    }
    while (cleaned.size() > kMaxRecentFiles) {
        cleaned.removeLast();
    }
    return cleaned;
}

void clearRecentFiles(QSettings &settings)
{
    settings.remove(QStringLiteral("files/recent"));
}

}  // namespace nanovna
