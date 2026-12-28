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
#include "ui/charts/MarkerModel.hpp"
#include "ui/charts/MarkerStyle.hpp"
#include "ui/charts/TraceStyle.hpp"

#include <QColor>
#include <QDialog>
#include <vector>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QListWidget;

namespace nanovna {

class ColorSwatchButton;

class MarkerStyleDialog : public QDialog
{
    Q_OBJECT

public:
    explicit MarkerStyleDialog(std::vector<ChartMarker> markers, ChartThemeMode theme,
                               QWidget *parent = nullptr);

    void setMarkers(const std::vector<ChartMarker> &markers);
    void syncLiveMarkers(const std::vector<ChartMarker> &markers);
    void setThemeMode(ChartThemeMode theme);
    void applyThemeChange(ChartThemeMode theme);
    void setTraceStyles(const TraceStyleSet &styles);
    void setMatchedMarkerColors(const std::vector<QColor> &colors);
    [[nodiscard]] std::vector<ChartMarker> markers() const;
    [[nodiscard]] std::vector<ChartMarker> originalMarkers() const { return original_; }

signals:
    void stylesApplied(const std::vector<ChartMarker> &markers);
    void stylesCommitted(const std::vector<ChartMarker> &markers);

public slots:
    void applyStyles();
    void resetToDefaults();
    void revertAndReject();
    void beginEdit();

protected:
    void reject() override;

private:
    void buildUi();
    void refreshMarkerList();
    void onMarkerSelectionChanged();
    void loadEditors(const ChartMarker &marker);
    void commitEditorsToCurrent();
    void connectLiveApply();
    void refreshPreview();
    void syncMatchLineColorEnabled();
    [[nodiscard]] int selectedIndex() const;
    [[nodiscard]] bool markerListMatchesCurrent() const;
    [[nodiscard]] bool editorsMatch(const ChartMarker &marker) const;
    [[nodiscard]] bool sizeEditorHasFocus() const;
    [[nodiscard]] QColor displayedMarkerColor(const ChartMarker &marker) const;
    [[nodiscard]] QColor matchedColorFor(const ChartMarker &marker) const;

    ChartThemeMode theme_ = ChartThemeMode::Dark;
    TraceStyleSet trace_styles_ = defaultTraceStyles(ChartThemeMode::Dark);
    std::vector<QColor> matched_colors_;
    std::vector<ChartMarker> original_;
    std::vector<ChartMarker> current_;
    int selected_id_ = 0;
    QListWidget *marker_list_ = nullptr;
    ColorSwatchButton *color_ = nullptr;
    QCheckBox *match_line_ = nullptr;
    QComboBox *shape_ = nullptr;
    QDoubleSpinBox *size_ = nullptr;
    QLabel *preview_ = nullptr;
    bool applying_ = false;
};

}  // namespace nanovna
