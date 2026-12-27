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

#include "session/DisplayLayout.hpp"

#include <QSettings>
#include <QStringList>

namespace nanovna {
namespace {

ChartKind kindFromInt(int value)
{
    if (value < 0 || value > static_cast<int>(ChartKind::RealImagS21)) {
        return ChartKind::Smith;
    }
    return static_cast<ChartKind>(value);
}

}  // namespace

int gridSlotCount(ChartGridLayout grid) noexcept
{
    switch (grid) {
    case ChartGridLayout::OneByOne:
        return 1;
    case ChartGridLayout::OneByTwo:
    case ChartGridLayout::TwoByOne:
        return 2;
    case ChartGridLayout::TwoByTwo:
        return 4;
    }
    return 4;
}

int gridRows(ChartGridLayout grid) noexcept
{
    switch (grid) {
    case ChartGridLayout::OneByOne:
    case ChartGridLayout::OneByTwo:
        return 1;
    case ChartGridLayout::TwoByOne:
    case ChartGridLayout::TwoByTwo:
        return 2;
    }
    return 2;
}

int gridColumns(ChartGridLayout grid) noexcept
{
    switch (grid) {
    case ChartGridLayout::OneByOne:
    case ChartGridLayout::TwoByOne:
        return 1;
    case ChartGridLayout::OneByTwo:
    case ChartGridLayout::TwoByTwo:
        return 2;
    }
    return 2;
}

QString chartGridLayoutName(ChartGridLayout grid)
{
    switch (grid) {
    case ChartGridLayout::OneByOne:
        return QStringLiteral("1x1");
    case ChartGridLayout::OneByTwo:
        return QStringLiteral("1x2");
    case ChartGridLayout::TwoByOne:
        return QStringLiteral("2x1");
    case ChartGridLayout::TwoByTwo:
        return QStringLiteral("2x2");
    }
    return QStringLiteral("2x2");
}

ChartGridLayout chartGridLayoutFromName(const QString &name)
{
    if (name == QLatin1String("1x1") || name == QLatin1String("1×1")) {
        return ChartGridLayout::OneByOne;
    }
    if (name == QLatin1String("1x2") || name == QLatin1String("1×2")) {
        return ChartGridLayout::OneByTwo;
    }
    if (name == QLatin1String("2x1") || name == QLatin1String("2×1")) {
        return ChartGridLayout::TwoByOne;
    }
    return ChartGridLayout::TwoByTwo;
}

QString serializeDisplayLayout(const DisplayLayout &layout)
{
    QStringList parts;
    parts << chartGridLayoutName(layout.grid);
    parts << (layout.theme == ChartThemeMode::Light ? QStringLiteral("light")
                                                    : QStringLiteral("dark"));
    for (const ChartKind kind : layout.chart_kinds) {
        parts << QString::number(static_cast<int>(kind));
    }
    return parts.join(QLatin1Char('|'));
}

DisplayLayout parseDisplayLayout(const QString &text)
{
    DisplayLayout layout;
    const QStringList parts = text.split(QLatin1Char('|'));
    if (parts.size() >= 1) {
        layout.grid = chartGridLayoutFromName(parts.at(0));
    }
    if (parts.size() >= 2) {
        layout.theme = parts.at(1) == QLatin1String("light") ? ChartThemeMode::Light
                                                             : ChartThemeMode::Dark;
    }
    for (int i = 0; i < 4 && (i + 2) < parts.size(); ++i) {
        layout.chart_kinds[static_cast<std::size_t>(i)] = kindFromInt(parts.at(i + 2).toInt());
    }
    return layout;
}

void saveDisplayLayout(QSettings &settings, const DisplayLayout &layout)
{
    settings.setValue(QStringLiteral("display/layout"), serializeDisplayLayout(layout));
}

DisplayLayout loadDisplayLayout(const QSettings &settings)
{
    return parseDisplayLayout(
        settings.value(QStringLiteral("display/layout"), serializeDisplayLayout(DisplayLayout{}))
            .toString());
}

}  // namespace nanovna
