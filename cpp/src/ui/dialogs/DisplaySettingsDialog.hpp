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

#include "session/DisplayLayout.hpp"

#include <QDialog>
#include <array>

class QComboBox;

namespace nanovna {

class DisplaySettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit DisplaySettingsDialog(DisplayLayout layout, QWidget *parent = nullptr);

    [[nodiscard]] DisplayLayout layoutSettings() const;

private:
    QComboBox *grid_combo_ = nullptr;
    QComboBox *theme_combo_ = nullptr;
    std::array<QComboBox *, 4> slot_combos_{};
};

}  // namespace nanovna
