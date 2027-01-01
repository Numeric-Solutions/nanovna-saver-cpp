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

#include "ui/charts/AxisStyle.hpp"

#include <QDialog>
#include <QHash>
#include <QString>
#include <QVector>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QTabWidget;
class QWidget;

namespace nanovna {

struct AxisDialogChart {
    int pane_index = -1;
    QString title;
    ChartAxisRange range{};
    bool x_is_frequency = true;
};

class AxisSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit AxisSettingsDialog(QWidget *parent = nullptr);
    ~AxisSettingsDialog() override;

    void setStyle(const AxisStyleSettings &style);
    void setCharts(const QVector<AxisDialogChart> &charts);
    void refreshCharts(const QVector<AxisDialogChart> &charts);
    void focusChartAndAxis(int pane_index, int axis);
    void beginEdit();
    void endEdit();
    void clearRangeEdited(int pane_index);
    void retakePaneSnapshot(int pane_index, const ChartAxisRange &range);
    void refreshRightYAvailability(int pane_index, const ChartAxisRange &range);
    void noteExternalRangeChange(int pane_index, const ChartAxisRange &range, bool *x_external = nullptr,
                                 bool *y_external = nullptr, bool *right_y_external = nullptr);
    void setApplyingPreview(bool applying) noexcept { preview_applying_ = applying; }

    [[nodiscard]] AxisStyleSettings style() const;
    [[nodiscard]] AxisStyleSettings originalStyle() const noexcept { return original_style_; }
    [[nodiscard]] int currentPaneIndex() const noexcept { return current_pane_; }
    [[nodiscard]] ChartAxisRange currentRange() const;
    [[nodiscard]] int currentTab() const;
    [[nodiscard]] bool rangeEdited(int pane_index) const;
    [[nodiscard]] bool axisEdited(int pane_index, bool x_axis) const;
    [[nodiscard]] bool rightYEdited(int pane_index) const;
    [[nodiscard]] static bool parseAxisNumber(const QString &text, double *value,
                                              QString *error = nullptr,
                                              bool frequency_prefixes = false,
                                              bool reject_uppercase_k = false,
                                              bool reject_trailing_exponent = false);

signals:
    void previewChanged(const AxisStyleSettings &style, int pane_index, const ChartAxisRange &range,
                        bool apply_range);
    void settingsCommitted(const AxisStyleSettings &style);

public slots:
    void applySettings();
    void resetToDefaults();
    void revertAndReject();

protected:
    void reject() override;

private:
    void loadStyleEditors(const AxisStyleSettings &style);
    void loadRangeEditors(const ChartAxisRange &range, bool force_text);
    void loadRangeEditorsForExternalAxes(const ChartAxisRange &range, bool force_x, bool force_y,
                                         bool force_right_y);
    void reloadAutoRangeDisplayFields(const ChartAxisRange &live);
    void syncRightYTab();
    [[nodiscard]] static bool axisExternalUserChange(bool stored_auto, double stored_min, double stored_max,
                                                     bool incoming_auto, double incoming_min,
                                                     double incoming_max);
    void syncRangeEnabled();
    void syncRangeAvailability();
    void emitPreview();
    void onChartChanged(int index);
    void onAutoXToggled(bool checked);
    void onAutoYToggled(bool checked);
    void onAutoRightYToggled(bool checked);
    void onRangeTextEdited();
    void onStyleEdited();
    [[nodiscard]] bool parseRangeEditors(ChartAxisRange *range, bool require_complete) const;
    [[nodiscard]] bool currentChartUsesFrequencyX() const;
    void setRangeError(const QString &error);
    void setYRangeError(const QString &error);
    void setRightYRangeError(const QString &error);
    void clearRangeErrors();
    void updateRangeErrors();
    void recomputeReloadedAxisError(bool x_axis, bool y_axis, bool right_y_axis);
    void commitRangeEditors();
    void finishOk();
    void finishApply();
    struct RejectedRangeCommit {
        QString x_error;
        QString y_error;
        QString right_y_error;
        bool x_rejected = false;
        bool y_rejected = false;
        bool right_y_rejected = false;
        [[nodiscard]] bool any() const noexcept
        {
            return x_rejected || y_rejected || right_y_rejected;
        }
    };
    [[nodiscard]] RejectedRangeCommit captureRejectedRangeCommit();
    void restoreRejectedRangeCommit(const RejectedRangeCommit &commit);
    void restoreRejectedRangeEditors(bool x_axis, bool y_axis, bool right_y_axis);
    void showRejectedAxisTab(bool x_axis, bool y_axis, bool right_y_axis);
    void commitTrailingExponent(QLineEdit *edit);
    void beginRangeEditIfNeeded(const QObject *source);
    void restoreRejectedAxisPreviews(ChartAxisRange *range) const;
    [[nodiscard]] bool axisEditorsRejected(bool x_axis, bool y_axis, bool right_y_axis) const;
    [[nodiscard]] bool rangeTextStillTyping(const QString &text) const;
    void adoptExternalRangeBeforeEdit(bool x_changed, bool y_changed, bool right_y_changed);
    [[nodiscard]] static QString formatAxisNumber(double value);
    [[nodiscard]] static bool isIncompleteNumber(const QString &text);
    void markRangeEdited(bool x_axis, bool y_axis, bool right_y_axis = false);
    void clearEditedFlags();

    AxisStyleSettings original_style_{};
    AxisStyleSettings current_style_{};
    QVector<AxisDialogChart> charts_;
    QHash<int, ChartAxisRange> original_ranges_;
    QHash<int, bool> x_edited_;
    QHash<int, bool> y_edited_;
    QHash<int, bool> right_y_edited_;
    QHash<int, ChartAxisRange> last_live_ranges_;
    ChartAxisRange current_range_{};
    int current_pane_ = -1;
    int saved_range_tab_ = 0;
    bool range_tabs_disabled_ = false;
    bool applying_ = false;
    bool preview_applying_ = false;
    bool current_x_external_ = false;
    bool current_y_external_ = false;
    bool current_right_y_external_ = false;
    const QObject *range_edit_source_ = nullptr;
    ChartAxisRange range_before_edit_{};
    bool has_range_before_edit_ = false;
    bool commit_range_parse_ = false;

    QComboBox *chart_combo_ = nullptr;
    QTabWidget *tabs_ = nullptr;
    QCheckBox *auto_x_ = nullptr;
    QLineEdit *x_min_ = nullptr;
    QLineEdit *x_max_ = nullptr;
    QCheckBox *show_vertical_grid_ = nullptr;
    QCheckBox *show_minor_x_ = nullptr;
    QCheckBox *auto_y_ = nullptr;
    QLineEdit *y_min_ = nullptr;
    QLineEdit *y_max_ = nullptr;
    QCheckBox *show_horizontal_grid_ = nullptr;
    QCheckBox *show_minor_y_ = nullptr;
    QCheckBox *auto_right_y_ = nullptr;
    QLineEdit *right_y_min_ = nullptr;
    QLineEdit *right_y_max_ = nullptr;
    QWidget *right_y_page_ = nullptr;
    QSpinBox *minor_ticks_ = nullptr;
    QDoubleSpinBox *font_size_ = nullptr;
    QLabel *range_error_ = nullptr;
    QLabel *y_range_error_ = nullptr;
    QLabel *right_y_range_error_ = nullptr;
};

}  // namespace nanovna
