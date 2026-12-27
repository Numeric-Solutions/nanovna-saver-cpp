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

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QTabWidget;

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
    [[nodiscard]] TraceStyleSet styles() const;
    [[nodiscard]] TraceStyleSet originalStyles() const noexcept { return original_; }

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
    struct TraceEditors {
        ColorSwatchButton *line_color = nullptr;
        QDoubleSpinBox *line_width = nullptr;
        QComboBox *line_style = nullptr;
        QCheckBox *connected = nullptr;
        QComboBox *marker_shape = nullptr;
        QDoubleSpinBox *marker_size = nullptr;
        ColorSwatchButton *marker_color = nullptr;
        QCheckBox *match_line = nullptr;
    };

    QWidget *buildTracePage(TraceEditors *editors, const QString &prefix);
    void loadEditors(TraceEditors &editors, const TraceStyle &style);
    [[nodiscard]] TraceStyle readEditors(const TraceEditors &editors, const TraceStyle &fallback) const;
    void connectLiveApply(TraceEditors &editors);
    void syncMarkerColorEnabled(TraceEditors &editors);

    ChartThemeMode theme_ = ChartThemeMode::Dark;
    TraceStyleSet original_;
    TraceStyleSet current_;
    QTabWidget *tabs_ = nullptr;
    TraceEditors primary_{};
    TraceEditors reference_{};
    TraceEditors overlay_{};
    bool applying_ = false;
};

}  // namespace nanovna
