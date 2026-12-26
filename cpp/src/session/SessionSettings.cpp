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

#include <QFileInfo>
#include <QSettings>

#include <algorithm>

namespace nanovna {
namespace {

SweepMode modeFromInt(int value)
{
    if (value == static_cast<int>(SweepMode::Continuous)) {
        return SweepMode::Continuous;
    }
    if (value == static_cast<int>(SweepMode::Average)) {
        return SweepMode::Average;
    }
    return SweepMode::Single;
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
}

PersistedSweepSettings loadSweepSettings(const QSettings &settings)
{
    PersistedSweepSettings sweep;
    sweep.start_hz = settings
                         .value(QStringLiteral("sweep/start_hz"), static_cast<qlonglong>(sweep.start_hz))
                         .toLongLong();
    sweep.stop_hz =
        settings.value(QStringLiteral("sweep/stop_hz"), static_cast<qlonglong>(sweep.stop_hz)).toLongLong();
    sweep.segments = settings.value(QStringLiteral("sweep/segments"), sweep.segments).toInt();
    sweep.points = settings.value(QStringLiteral("sweep/points"), sweep.points).toInt();
    sweep.mode = modeFromInt(settings.value(QStringLiteral("sweep/mode"), 0).toInt());
    sweep.avg_count = settings.value(QStringLiteral("sweep/avgCount"), sweep.avg_count).toInt();
    sweep.trunc_count = settings.value(QStringLiteral("sweep/truncCount"), sweep.trunc_count).toInt();
    sweep.start_hz = std::max(sweep.start_hz, std::int64_t{1});
    sweep.stop_hz = std::max(sweep.stop_hz, sweep.start_hz);
    sweep.segments = std::clamp(sweep.segments, 1, 64);
    sweep.points = std::clamp(sweep.points, 11, 4096);
    sweep.avg_count = std::clamp(sweep.avg_count, 1, 64);
    sweep.trunc_count = std::clamp(sweep.trunc_count, 0, 32);
    return sweep;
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

QStringList loadRecentFiles(const QSettings &settings)
{
    QStringList recent = settings.value(QStringLiteral("files/recent")).toStringList();
    while (recent.size() > kMaxRecentFiles) {
        recent.removeLast();
    }
    return recent;
}

void clearRecentFiles(QSettings &settings)
{
    settings.remove(QStringLiteral("files/recent"));
}

}  // namespace nanovna
