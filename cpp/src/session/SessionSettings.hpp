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

#include "hardware/SweepSettings.h"
#include "hardware/VnaFactory.h"
#include "ui/charts/AxisStyle.hpp"
#include "ui/charts/ChartTheme.hpp"
#include "ui/charts/MarkerModel.hpp"
#include "ui/charts/OverlaySignal.hpp"
#include "ui/charts/TraceStyle.hpp"

#include <QString>
#include <QStringList>
#include <array>
#include <cstdint>
#include <vector>

class QSettings;

namespace nanovna {

inline constexpr int kMaxRecentFiles = 8;

struct PersistedSweepSettings {
    std::int64_t start_hz = 3600000;
    std::int64_t stop_hz = 30000000;
    int segments = 1;
    int points = 101;
    SweepMode mode = SweepMode::Single;
    int avg_count = 3;
    int trunc_count = 0;
    AverageCombineMode combine_mode = AverageCombineMode::Mean;
};

struct PersistedHoverSettings {
    bool show_hover_readout = true;
    bool show_crosshairs = true;
};

void saveSweepSettings(QSettings &settings, const PersistedSweepSettings &sweep);
[[nodiscard]] PersistedSweepSettings loadSweepSettings(const QSettings &settings);

void saveDriverOverride(QSettings &settings, VnaDriverOverride driver_override);
[[nodiscard]] VnaDriverOverride loadDriverOverride(const QSettings &settings);

void saveHoverSettings(QSettings &settings, const PersistedHoverSettings &hover);
[[nodiscard]] PersistedHoverSettings loadHoverSettings(const QSettings &settings);

void saveTraceStyles(QSettings &settings, const TraceStyleSet &styles);
[[nodiscard]] TraceStyleSet loadTraceStyles(const QSettings &settings, ChartThemeMode mode);
void resetTraceStyles(QSettings &settings);

void saveColorPickerPalette(QSettings &settings, ColorPaletteId palette);
[[nodiscard]] ColorPaletteId loadColorPickerPalette(const QSettings &settings);

void savePaneOverlaySettings(QSettings &settings, const std::array<PaneOverlaySettings, 4> &panes);
[[nodiscard]] std::array<PaneOverlaySettings, 4> loadPaneOverlaySettings(const QSettings &settings);

void saveAxisStyleSettings(QSettings &settings, const AxisStyleSettings &style);
[[nodiscard]] AxisStyleSettings loadAxisStyleSettings(const QSettings &settings);
void resetAxisStyleSettings(QSettings &settings);

void saveMarkerStyles(QSettings &settings, const std::vector<ChartMarker> &markers);
void loadMarkerStyles(const QSettings &settings, MarkerModel &markers, ChartThemeMode mode);
void resetMarkerStyles(QSettings &settings);

void rememberRecentFile(QSettings &settings, const QString &path);
void forgetRecentFile(QSettings &settings, const QString &path);
[[nodiscard]] QStringList loadRecentFiles(const QSettings &settings);
void clearRecentFiles(QSettings &settings);

}  // namespace nanovna
