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

#include "ui/charts/ChartTheme.hpp"
#include "ui/charts/ChartTypes.hpp"

#include <QString>
#include <array>

class QSettings;

namespace nanovna {

enum class ChartGridLayout {
    OneByOne,
    OneByTwo,
    TwoByOne,
    TwoByTwo,
};

struct DisplayLayout {
    ChartGridLayout grid = ChartGridLayout::TwoByTwo;
    ChartThemeMode theme = ChartThemeMode::Dark;
    std::array<ChartKind, 4> chart_kinds{ChartKind::Smith, ChartKind::LogMagS11, ChartKind::Swr,
                                         ChartKind::Tdr};
};

[[nodiscard]] int gridSlotCount(ChartGridLayout grid) noexcept;
[[nodiscard]] int gridRows(ChartGridLayout grid) noexcept;
[[nodiscard]] int gridColumns(ChartGridLayout grid) noexcept;
[[nodiscard]] QString chartGridLayoutName(ChartGridLayout grid);
[[nodiscard]] ChartGridLayout chartGridLayoutFromName(const QString &name);
[[nodiscard]] QString serializeDisplayLayout(const DisplayLayout &layout);
[[nodiscard]] DisplayLayout parseDisplayLayout(const QString &text);
void saveDisplayLayout(QSettings &settings, const DisplayLayout &layout);
[[nodiscard]] DisplayLayout loadDisplayLayout(const QSettings &settings);

}  // namespace nanovna
