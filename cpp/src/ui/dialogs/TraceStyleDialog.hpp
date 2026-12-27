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
#include "ui/charts/TraceDash.hpp"
#include "ui/charts/TraceStyle.hpp"

#include <QDialog>
#include <vector>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QListWidget;

namespace nanovna {

class ColorSwatchButton;

class TraceStyleDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TraceStyleDialog(TraceStyleSet styles, ChartThemeMode theme, QWidget *parent = nullptr);

    void setStyles(const TraceStyleSet &styles);
    void setThemeMode(ChartThemeMode theme);
    void applyThemeChange(ChartThemeMode theme);
    void setTraceEntries(const std::vector<TraceStyleListEntry> &entries);
    void selectSlot(TraceStyleSlot slot);
    void syncQuickEdit(TraceStyleSlot slot, TraceQuickEditField field, const TraceStyle &patch);
    [[nodiscard]] TraceStyleSet styles() const;
    [[nodiscard]] TraceStyleSet originalStyles() const noexcept { return original_; }
    [[nodiscard]] std::vector<TraceStyleListEntry> traceEntries() const { return entries_; }
    [[nodiscard]] TraceStyleSlot selectedSlot() const noexcept { return selected_slot_; }

signals:
    void stylesApplied(const TraceStyleSet &styles);
    void stylesCommitted(const TraceStyleSet &styles);

public slots:
    void applyStyles();
    void resetToDefaults();
    void revertAndReject();
    void beginEdit();

protected:
    void reject() override;

private:
    void buildUi();
    void loadEditors(const TraceStyle &style);
    void commitEditorsToCurrent();
    [[nodiscard]] TraceStyle readEditors(const TraceStyle &fallback) const;
    void connectLiveApply();
    void syncMarkerColorEnabled();
    void refreshTraceList();
    void onTraceSelectionChanged();
    [[nodiscard]] int indexOfSlot(TraceStyleSlot slot) const;

    ChartThemeMode theme_ = ChartThemeMode::Dark;
    TraceStyleSet original_;
    TraceStyleSet current_;
    std::vector<TraceStyleListEntry> entries_;
    TraceStyleSlot selected_slot_ = TraceStyleSlot::Primary;
    QListWidget *trace_list_ = nullptr;
    ColorSwatchButton *line_color_ = nullptr;
    QCheckBox *hidden_ = nullptr;
    QCheckBox *connected_ = nullptr;
    QDoubleSpinBox *line_width_ = nullptr;
    QComboBox *line_style_ = nullptr;
    QComboBox *marker_shape_ = nullptr;
    QDoubleSpinBox *marker_size_ = nullptr;
    ColorSwatchButton *marker_color_ = nullptr;
    QCheckBox *match_line_ = nullptr;
    bool applying_ = false;
};

}  // namespace nanovna
