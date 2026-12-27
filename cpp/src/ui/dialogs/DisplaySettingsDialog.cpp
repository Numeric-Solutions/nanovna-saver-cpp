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

#include "ui/dialogs/DisplaySettingsDialog.hpp"

#include "ui/charts/OverlaySignal.hpp"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QPushButton>
#include <QVBoxLayout>

namespace nanovna {

DisplaySettingsDialog::DisplaySettingsDialog(DisplayLayout layout, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Display settings"));
    auto *root = new QVBoxLayout(this);
    auto *form = new QFormLayout();
    grid_combo_ = new QComboBox(this);
    grid_combo_->setObjectName(QStringLiteral("displayGrid"));
    grid_combo_->setToolTip(QStringLiteral("Choose how many chart panes to show"));
    grid_combo_->addItem(QStringLiteral("1×1"), static_cast<int>(ChartGridLayout::OneByOne));
    grid_combo_->addItem(QStringLiteral("1×2"), static_cast<int>(ChartGridLayout::OneByTwo));
    grid_combo_->addItem(QStringLiteral("2×1"), static_cast<int>(ChartGridLayout::TwoByOne));
    grid_combo_->addItem(QStringLiteral("2×2"), static_cast<int>(ChartGridLayout::TwoByTwo));
    grid_combo_->setCurrentIndex(static_cast<int>(layout.grid));
    theme_combo_ = new QComboBox(this);
    theme_combo_->setObjectName(QStringLiteral("displayTheme"));
    theme_combo_->setToolTip(QStringLiteral("Choose the dark or light chart theme"));
    theme_combo_->addItem(QStringLiteral("Dark"), static_cast<int>(ChartThemeMode::Dark));
    theme_combo_->addItem(QStringLiteral("Light"), static_cast<int>(ChartThemeMode::Light));
    theme_combo_->setCurrentIndex(layout.theme == ChartThemeMode::Light ? 1 : 0);
    form->addRow(QStringLiteral("Chart layout"), grid_combo_);
    form->addRow(QStringLiteral("Theme"), theme_combo_);
    for (int i = 0; i < 4; ++i) {
        slot_combos_[static_cast<std::size_t>(i)] = new QComboBox(this);
        slot_combos_[static_cast<std::size_t>(i)]->setObjectName(QStringLiteral("displayChart%1").arg(i + 1));
        slot_combos_[static_cast<std::size_t>(i)]->setToolTip(
            QStringLiteral("Choose the plot type for chart pane %1").arg(i + 1));
        for (int k = 0; k <= static_cast<int>(lastChartKind()); ++k) {
            slot_combos_[static_cast<std::size_t>(i)]->addItem(chartKindName(static_cast<ChartKind>(k)),
                                                              k);
        }
        slot_combos_[static_cast<std::size_t>(i)]->setCurrentIndex(
            static_cast<int>(layout.chart_kinds[static_cast<std::size_t>(i)]));
        form->addRow(QStringLiteral("Chart %1").arg(i + 1), slot_combos_[static_cast<std::size_t>(i)]);
    }
    root->addLayout(form);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    if (QPushButton *ok_btn = buttons->button(QDialogButtonBox::Ok)) {
        ok_btn->setToolTip(QStringLiteral("Apply the selected display settings"));
    }
    if (QPushButton *cancel_btn = buttons->button(QDialogButtonBox::Cancel)) {
        cancel_btn->setToolTip(QStringLiteral("Close without changing display settings"));
    }
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

DisplayLayout DisplaySettingsDialog::layoutSettings() const
{
    DisplayLayout layout;
    layout.grid = static_cast<ChartGridLayout>(grid_combo_->currentData().toInt());
    layout.theme = static_cast<ChartThemeMode>(theme_combo_->currentData().toInt());
    for (int i = 0; i < 4; ++i) {
        layout.chart_kinds[static_cast<std::size_t>(i)] =
            static_cast<ChartKind>(slot_combos_[static_cast<std::size_t>(i)]->currentData().toInt());
    }
    return layout;
}

}  // namespace nanovna
