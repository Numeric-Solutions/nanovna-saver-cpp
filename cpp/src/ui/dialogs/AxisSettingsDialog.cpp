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

#include "ui/dialogs/AxisSettingsDialog.hpp"

#include "core/Formatting.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

#include <cmath>

namespace nanovna {

AxisSettingsDialog::AxisSettingsDialog(QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("axisSettingsDialog"));
    setWindowTitle(QStringLiteral("Axis Settings"));
    auto *root = new QVBoxLayout(this);

    chart_combo_ = new QComboBox(this);
    chart_combo_->setObjectName(QStringLiteral("axisChartCombo"));
    chart_combo_->setToolTip(QStringLiteral("Cartesian chart whose axis ranges are edited"));
    root->addWidget(new QLabel(QStringLiteral("Chart"), this));
    root->addWidget(chart_combo_);

    tabs_ = new QTabWidget(this);
    tabs_->setObjectName(QStringLiteral("axisSettingsTabs"));

    auto *x_page = new QWidget(this);
    auto *x_form = new QFormLayout(x_page);
    auto_x_ = new QCheckBox(QStringLiteral("Auto Range"), x_page);
    auto_x_->setObjectName(QStringLiteral("axisAutoRangeX"));
    auto_x_->setToolTip(QStringLiteral("Fit the X axis to the current sweep"));
    x_min_ = new QLineEdit(x_page);
    x_min_->setObjectName(QStringLiteral("axisXMin"));
    x_min_->setToolTip(QStringLiteral(
        "X-axis minimum; decimals and SI prefixes are accepted. Frequency axes accept only k kilo, M mega, G giga, and m milli. Other prefix letters are rejected. 0 Hz and negative limits are allowed. Distance axes keep metres."));
    x_max_ = new QLineEdit(x_page);
    x_max_->setObjectName(QStringLiteral("axisXMax"));
    x_max_->setToolTip(QStringLiteral(
        "X-axis maximum; must be greater than the minimum. Frequency axes accept only k kilo, M mega, G giga, and m milli. Other prefix letters are rejected. Distance axes keep metres."));
    show_vertical_grid_ = new QCheckBox(QStringLiteral("Show Vertical Gridlines"), x_page);
    show_vertical_grid_->setObjectName(QStringLiteral("axisShowVerticalGrid"));
    show_minor_x_ = new QCheckBox(QStringLiteral("Show X Minor Ticks"), x_page);
    show_minor_x_->setObjectName(QStringLiteral("axisShowMinorTicksX"));
    x_form->addRow(auto_x_);
    x_form->addRow(QStringLiteral("Minimum"), x_min_);
    x_form->addRow(QStringLiteral("Maximum"), x_max_);
    x_form->addRow(show_vertical_grid_);
    x_form->addRow(show_minor_x_);
    range_error_ = new QLabel(x_page);
    range_error_->setObjectName(QStringLiteral("axisRangeError"));
    range_error_->setStyleSheet(QStringLiteral("color: #c62828;"));
    range_error_->setWordWrap(true);
    x_form->addRow(range_error_);
    tabs_->addTab(x_page, QStringLiteral("X-Axis"));

    auto *y_page = new QWidget(this);
    auto *y_form = new QFormLayout(y_page);
    auto_y_ = new QCheckBox(QStringLiteral("Auto Range"), y_page);
    auto_y_->setObjectName(QStringLiteral("axisAutoRangeY"));
    auto_y_->setToolTip(QStringLiteral("Fit the Y axis to the current sweep"));
    y_min_ = new QLineEdit(y_page);
    y_min_->setObjectName(QStringLiteral("axisYMin"));
    y_min_->setToolTip(QStringLiteral(
        "Y-axis minimum; decimals and SI prefixes are accepted. Uppercase K is rejected; use lowercase k for kilo."));
    y_max_ = new QLineEdit(y_page);
    y_max_->setObjectName(QStringLiteral("axisYMax"));
    y_max_->setToolTip(QStringLiteral(
        "Y-axis maximum; must be greater than the minimum. Uppercase K is rejected; use lowercase k for kilo."));
    show_horizontal_grid_ = new QCheckBox(QStringLiteral("Show Horizontal Gridlines"), y_page);
    show_horizontal_grid_->setObjectName(QStringLiteral("axisShowHorizontalGrid"));
    show_minor_y_ = new QCheckBox(QStringLiteral("Show Y Minor Ticks"), y_page);
    show_minor_y_->setObjectName(QStringLiteral("axisShowMinorTicksY"));
    y_form->addRow(auto_y_);
    y_form->addRow(QStringLiteral("Minimum"), y_min_);
    y_form->addRow(QStringLiteral("Maximum"), y_max_);
    y_form->addRow(show_horizontal_grid_);
    y_form->addRow(show_minor_y_);
    y_range_error_ = new QLabel(y_page);
    y_range_error_->setObjectName(QStringLiteral("axisYRangeError"));
    y_range_error_->setStyleSheet(QStringLiteral("color: #c62828;"));
    y_range_error_->setWordWrap(true);
    y_form->addRow(y_range_error_);
    tabs_->addTab(y_page, QStringLiteral("Y-Axis"));

    right_y_page_ = new QWidget(this);
    auto *right_y_form = new QFormLayout(right_y_page_);
    auto_right_y_ = new QCheckBox(QStringLiteral("Auto Range"), right_y_page_);
    auto_right_y_->setObjectName(QStringLiteral("axisAutoRangeRightY"));
    auto_right_y_->setToolTip(QStringLiteral("Fit the Right Y axis to the overlay sweep"));
    right_y_min_ = new QLineEdit(right_y_page_);
    right_y_min_->setObjectName(QStringLiteral("axisRightYMin"));
    right_y_min_->setToolTip(QStringLiteral(
        "Right Y-axis minimum; decimals and SI prefixes are accepted. Uppercase K is rejected; use lowercase k for kilo."));
    right_y_max_ = new QLineEdit(right_y_page_);
    right_y_max_->setObjectName(QStringLiteral("axisRightYMax"));
    right_y_max_->setToolTip(QStringLiteral(
        "Right Y-axis maximum; must be greater than the minimum. Uppercase K is rejected; use lowercase k for kilo."));
    right_y_form->addRow(auto_right_y_);
    right_y_form->addRow(QStringLiteral("Minimum"), right_y_min_);
    right_y_form->addRow(QStringLiteral("Maximum"), right_y_max_);
    right_y_range_error_ = new QLabel(right_y_page_);
    right_y_range_error_->setObjectName(QStringLiteral("axisRightYRangeError"));
    right_y_range_error_->setStyleSheet(QStringLiteral("color: #c62828;"));
    right_y_range_error_->setWordWrap(true);
    right_y_form->addRow(right_y_range_error_);
    tabs_->addTab(right_y_page_, QStringLiteral("Right Y-Axis"));
    tabs_->setTabEnabled(2, false);

    auto *style_page = new QWidget(this);
    auto *style_form = new QFormLayout(style_page);
    minor_ticks_ = new QSpinBox(style_page);
    minor_ticks_->setObjectName(QStringLiteral("axisMinorTicksPerMajor"));
    minor_ticks_->setRange(kMinorTicksPerMajorMin, kMinorTicksPerMajorMax);
    minor_ticks_->setToolTip(QStringLiteral("Minor ticks drawn between each pair of major ticks"));
    font_size_ = new QDoubleSpinBox(style_page);
    font_size_->setObjectName(QStringLiteral("axisFontSizePt"));
    font_size_->setRange(kAxisFontSizePtMin, kAxisFontSizePtMax);
    font_size_->setDecimals(1);
    font_size_->setSingleStep(0.5);
    font_size_->setSuffix(QStringLiteral(" pt"));
    font_size_->setToolTip(QStringLiteral("Axis tick and unit label size"));
    style_form->addRow(QStringLiteral("Minor ticks per major"), minor_ticks_);
    style_form->addRow(QStringLiteral("Axis font size"), font_size_);
    tabs_->addTab(style_page, QStringLiteral("Style / Ticks"));
    root->addWidget(tabs_);

    auto *buttons = new QDialogButtonBox(this);
    QPushButton *apply = buttons->addButton(QStringLiteral("Apply"), QDialogButtonBox::ApplyRole);
    QPushButton *ok = buttons->addButton(QDialogButtonBox::Ok);
    QPushButton *cancel = buttons->addButton(QDialogButtonBox::Cancel);
    QPushButton *reset = buttons->addButton(QStringLiteral("Reset to Defaults"), QDialogButtonBox::ResetRole);
    apply->setObjectName(QStringLiteral("axisSettingsApply"));
    ok->setObjectName(QStringLiteral("axisSettingsOk"));
    cancel->setObjectName(QStringLiteral("axisSettingsCancel"));
    reset->setObjectName(QStringLiteral("axisSettingsReset"));
    apply->setToolTip(QStringLiteral("Apply axis settings without closing"));
    ok->setToolTip(QStringLiteral("Apply axis settings and close"));
    cancel->setToolTip(QStringLiteral("Revert unconfirmed axis previews and close"));
    reset->setToolTip(QStringLiteral("Restore default axis style and auto ranges"));
    root->addWidget(buttons);

    connect(chart_combo_, &QComboBox::currentIndexChanged, this, &AxisSettingsDialog::onChartChanged);
    connect(auto_x_, &QCheckBox::toggled, this, &AxisSettingsDialog::onAutoXToggled);
    connect(auto_y_, &QCheckBox::toggled, this, &AxisSettingsDialog::onAutoYToggled);
    connect(auto_right_y_, &QCheckBox::toggled, this, &AxisSettingsDialog::onAutoRightYToggled);
    connect(x_min_, &QLineEdit::textEdited, this, &AxisSettingsDialog::onRangeTextEdited);
    connect(x_max_, &QLineEdit::textEdited, this, &AxisSettingsDialog::onRangeTextEdited);
    connect(y_min_, &QLineEdit::textEdited, this, &AxisSettingsDialog::onRangeTextEdited);
    connect(y_max_, &QLineEdit::textEdited, this, &AxisSettingsDialog::onRangeTextEdited);
    connect(right_y_min_, &QLineEdit::textEdited, this, &AxisSettingsDialog::onRangeTextEdited);
    connect(right_y_max_, &QLineEdit::textEdited, this, &AxisSettingsDialog::onRangeTextEdited);
    const auto end_range_edit = [this]() {
        // Valid and rejected prefixes already preview while typing. A trailing
        // exponent stays unfinished until focus leaves the field.
        commitTrailingExponent(qobject_cast<QLineEdit *>(sender()));
        range_edit_source_ = nullptr;
        has_range_before_edit_ = false;
    };
    connect(x_min_, &QLineEdit::editingFinished, this, end_range_edit);
    connect(x_max_, &QLineEdit::editingFinished, this, end_range_edit);
    connect(y_min_, &QLineEdit::editingFinished, this, end_range_edit);
    connect(y_max_, &QLineEdit::editingFinished, this, end_range_edit);
    connect(right_y_min_, &QLineEdit::editingFinished, this, end_range_edit);
    connect(right_y_max_, &QLineEdit::editingFinished, this, end_range_edit);
    connect(show_vertical_grid_, &QCheckBox::toggled, this, [this](bool) { onStyleEdited(); });
    connect(show_horizontal_grid_, &QCheckBox::toggled, this, [this](bool) { onStyleEdited(); });
    connect(show_minor_x_, &QCheckBox::toggled, this, [this](bool) { onStyleEdited(); });
    connect(show_minor_y_, &QCheckBox::toggled, this, [this](bool) { onStyleEdited(); });
    connect(minor_ticks_, &QSpinBox::valueChanged, this, [this](int) { onStyleEdited(); });
    connect(font_size_, &QDoubleSpinBox::valueChanged, this, [this](double) { onStyleEdited(); });
    connect(apply, &QPushButton::clicked, this, &AxisSettingsDialog::finishApply);
    connect(ok, &QPushButton::clicked, this, &AxisSettingsDialog::finishOk);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(reset, &QPushButton::clicked, this, &AxisSettingsDialog::resetToDefaults);

    loadStyleEditors(defaultAxisStyleSettings());
    syncRangeAvailability();
}

AxisSettingsDialog::~AxisSettingsDialog()
{
    // QDialog hides the window from its destructor and that focus-out still
    // delivers editingFinished. Disconnect first so the slot cannot touch
    // members after this derived object has started destroying.
    for (QLineEdit *edit : {x_min_, x_max_, y_min_, y_max_, right_y_min_, right_y_max_}) {
        if (edit != nullptr) {
            edit->disconnect(this);
        }
    }
}

void AxisSettingsDialog::setStyle(const AxisStyleSettings &style)
{
    applying_ = true;
    current_style_ = sanitizeAxisStyleSettings(style);
    loadStyleEditors(current_style_);
    applying_ = false;
}

void AxisSettingsDialog::setCharts(const QVector<AxisDialogChart> &charts)
{
    refreshCharts(charts);
}

void AxisSettingsDialog::refreshCharts(const QVector<AxisDialogChart> &charts)
{
    applying_ = true;
    current_x_external_ = false;
    current_y_external_ = false;
    const QVector<AxisDialogChart> previous = charts_;
    charts_ = charts;
    const int previous_pane = current_pane_;
    ChartAxisRange selected_live{};
    chart_combo_->clear();
    int selected = 0;
    for (int i = 0; i < charts_.size(); ++i) {
        chart_combo_->addItem(charts_[i].title, charts_[i].pane_index);
        if (charts_[i].pane_index == previous_pane) {
            selected = i;
        }
        const ChartAxisRange live = charts_[i].range;
        const AxisDialogChart *old = nullptr;
        for (const AxisDialogChart &candidate : previous) {
            if (candidate.pane_index == charts_[i].pane_index) {
                old = &candidate;
                break;
            }
        }
        bool x_external = false;
        bool y_external = false;
        bool right_y_external = false;
        if (old != nullptr && old->title != charts_[i].title) {
            retakePaneSnapshot(charts_[i].pane_index, live);
        } else if (old != nullptr) {
            noteExternalRangeChange(charts_[i].pane_index, live, &x_external, &y_external, &right_y_external);
        } else {
            last_live_ranges_.insert(charts_[i].pane_index, live);
        }
        ChartAxisRange merged = live;
        if (old != nullptr) {
            if (axisEdited(charts_[i].pane_index, true)) {
                merged.autoRangeX = old->range.autoRangeX;
                // Keep the dialog's manual limits only while Auto Range is
                // off. Once Auto Range is on, the chart's live limits win so
                // a later sweep or style refresh cannot revive the old span.
                if (!(old->range.autoRangeX && live.autoRangeX)) {
                    merged.xMin = old->range.xMin;
                    merged.xMax = old->range.xMax;
                }
            }
            if (axisEdited(charts_[i].pane_index, false)) {
                merged.autoRangeY = old->range.autoRangeY;
                if (!(old->range.autoRangeY && live.autoRangeY)) {
                    merged.yMin = old->range.yMin;
                    merged.yMax = old->range.yMax;
                }
            }
            if (rightYEdited(charts_[i].pane_index)) {
                merged.autoRangeRightY = old->range.autoRangeRightY;
                if (!(old->range.autoRangeRightY && live.autoRangeRightY)) {
                    merged.rightYMin = old->range.rightYMin;
                    merged.rightYMax = old->range.rightYMax;
                }
            }
        }
        charts_[i].range = merged;
        if (charts_[i].pane_index == previous_pane || (previous_pane < 0 && i == 0)) {
            current_x_external_ = x_external;
            current_y_external_ = y_external;
            current_right_y_external_ = right_y_external;
            selected_live = live;
        }
    }
    if (!charts_.isEmpty()) {
        chart_combo_->setCurrentIndex(selected);
        current_pane_ = charts_[selected].pane_index;
        current_range_ = charts_[selected].range;
        const bool pane_changed = charts_[selected].pane_index != previous_pane;
        if (pane_changed) {
            current_x_external_ = false;
            current_y_external_ = false;
            current_right_y_external_ = false;
            // The Chart combo now points at a different pane (layout rebuild,
            // empty list, or the previous pane leaving the Cartesian list).
            // Force-load so Minimum / Maximum show that chart, including Right Y.
            loadRangeEditors(current_range_, true);
        } else if (preview_applying_) {
            loadRangeEditors(current_range_, false);
        } else {
            loadRangeEditorsForExternalAxes(current_range_, current_x_external_, current_y_external_,
                                            current_right_y_external_);
            adoptExternalRangeBeforeEdit(current_x_external_, current_y_external_,
                                         current_right_y_external_);
            // Auto Range keeps Minimum / Maximum greyed. A same-pane sweep
            // changes those live limits, but that is not an external user
            // edit, so the greyed fields still need the chart's current
            // values. Manual axes keep typed-but-unapplied text.
            reloadAutoRangeDisplayFields(selected_live);
        }
        syncRightYTab();
    } else {
        current_pane_ = -1;
        current_range_ = {};
    }
    syncRangeAvailability();
    applying_ = false;
}

void AxisSettingsDialog::focusChartAndAxis(int pane_index, int axis)
{
    applying_ = true;
    for (int i = 0; i < charts_.size(); ++i) {
        if (charts_[i].pane_index == pane_index) {
            chart_combo_->setCurrentIndex(i);
            current_pane_ = pane_index;
            current_range_ = charts_[i].range;
            loadRangeEditors(current_range_, true);
            break;
        }
    }
    if (axis == 0) {
        tabs_->setCurrentIndex(0);
    } else if (axis == 1) {
        tabs_->setCurrentIndex(1);
    } else if (axis == 2) {
        tabs_->setCurrentIndex(2);
    }
    syncRightYTab();
    syncRangeAvailability();
    applying_ = false;
}

void AxisSettingsDialog::beginEdit()
{
    clearRangeErrors();
    range_edit_source_ = nullptr;
    has_range_before_edit_ = false;
    original_style_ = style();
    current_style_ = original_style_;
    original_ranges_.clear();
    original_ranges_.reserve(charts_.size());
    for (const AxisDialogChart &chart : charts_) {
        original_ranges_.insert(chart.pane_index, chart.range);
    }
    clearEditedFlags();
    last_live_ranges_.clear();
    for (const AxisDialogChart &chart : charts_) {
        last_live_ranges_.insert(chart.pane_index, chart.range);
    }
}

void AxisSettingsDialog::endEdit()
{
    clearEditedFlags();
}

void AxisSettingsDialog::clearRangeEdited(int pane_index)
{
    x_edited_.remove(pane_index);
    y_edited_.remove(pane_index);
    right_y_edited_.remove(pane_index);
}

void AxisSettingsDialog::clearEditedFlags()
{
    x_edited_.clear();
    y_edited_.clear();
    right_y_edited_.clear();
}

void AxisSettingsDialog::retakePaneSnapshot(int pane_index, const ChartAxisRange &range)
{
    clearRangeEdited(pane_index);
    last_live_ranges_.insert(pane_index, range);
    original_ranges_.insert(pane_index, range);
    for (int i = 0; i < charts_.size(); ++i) {
        if (charts_[i].pane_index == pane_index) {
            charts_[i].range = range;
            break;
        }
    }
    if (current_pane_ == pane_index) {
        current_range_ = range;
        loadRangeEditors(current_range_, true);
    }
}

void AxisSettingsDialog::refreshRightYAvailability(int pane_index, const ChartAxisRange &range)
{
    last_live_ranges_.insert(pane_index, range);
    for (int i = 0; i < charts_.size(); ++i) {
        if (charts_[i].pane_index == pane_index) {
            charts_[i].range.hasRightY = range.hasRightY;
            charts_[i].range.autoRangeRightY = range.autoRangeRightY;
            charts_[i].range.rightYMin = range.rightYMin;
            charts_[i].range.rightYMax = range.rightYMax;
            ChartAxisRange snapshot = original_ranges_.value(pane_index);
            snapshot.hasRightY = range.hasRightY;
            snapshot.autoRangeRightY = range.autoRangeRightY;
            snapshot.rightYMin = range.rightYMin;
            snapshot.rightYMax = range.rightYMax;
            original_ranges_.insert(pane_index, snapshot);
            break;
        }
    }
    if (current_pane_ == pane_index) {
        current_range_.hasRightY = range.hasRightY;
        current_range_.autoRangeRightY = range.autoRangeRightY;
        current_range_.rightYMin = range.rightYMin;
        current_range_.rightYMax = range.rightYMax;
        loadRangeEditors(current_range_, false);
        syncRightYTab();
    }
}

bool AxisSettingsDialog::axisExternalUserChange(bool stored_auto, double stored_min, double stored_max,
                                               bool incoming_auto, double incoming_min, double incoming_max)
{
    if (stored_auto != incoming_auto) {
        return true;
    }
    return !stored_auto && !incoming_auto
        && (stored_min != incoming_min || stored_max != incoming_max);
}

void AxisSettingsDialog::noteExternalRangeChange(int pane_index, const ChartAxisRange &range, bool *x_external,
                                                 bool *y_external, bool *right_y_external)
{
    bool x_changed = false;
    bool y_changed = false;
    bool right_y_changed = false;
    if (preview_applying_) {
        last_live_ranges_.insert(pane_index, range);
        if (x_external != nullptr) {
            *x_external = false;
        }
        if (y_external != nullptr) {
            *y_external = false;
        }
        if (right_y_external != nullptr) {
            *right_y_external = false;
        }
        return;
    }
    if (last_live_ranges_.contains(pane_index)) {
        const ChartAxisRange previous = last_live_ranges_.value(pane_index);
        x_changed = axisExternalUserChange(previous.autoRangeX, previous.xMin, previous.xMax, range.autoRangeX,
                                           range.xMin, range.xMax);
        y_changed = axisExternalUserChange(previous.autoRangeY, previous.yMin, previous.yMax, range.autoRangeY,
                                           range.yMin, range.yMax);
        right_y_changed = axisExternalUserChange(previous.autoRangeRightY, previous.rightYMin, previous.rightYMax,
                                                 range.autoRangeRightY, range.rightYMin, range.rightYMax);
        if (x_changed) {
            x_edited_.remove(pane_index);
        }
        if (y_changed) {
            y_edited_.remove(pane_index);
        }
        if (right_y_changed) {
            right_y_edited_.remove(pane_index);
        }
    }
    last_live_ranges_.insert(pane_index, range);
    if (x_external != nullptr) {
        *x_external = x_changed;
    }
    if (y_external != nullptr) {
        *y_external = y_changed;
    }
    if (right_y_external != nullptr) {
        *right_y_external = right_y_changed;
    }
}

bool AxisSettingsDialog::rangeEdited(int pane_index) const
{
    return axisEdited(pane_index, true) || axisEdited(pane_index, false) || rightYEdited(pane_index);
}

bool AxisSettingsDialog::rightYEdited(int pane_index) const
{
    return right_y_edited_.value(pane_index, false);
}

bool AxisSettingsDialog::axisEdited(int pane_index, bool x_axis) const
{
    return x_axis ? x_edited_.value(pane_index, false) : y_edited_.value(pane_index, false);
}

void AxisSettingsDialog::markRangeEdited(bool x_axis, bool y_axis, bool right_y_axis)
{
    if (current_pane_ < 0) {
        return;
    }
    if (x_axis) {
        x_edited_.insert(current_pane_, true);
    }
    if (y_axis) {
        y_edited_.insert(current_pane_, true);
    }
    if (right_y_axis) {
        right_y_edited_.insert(current_pane_, true);
    }
}

AxisStyleSettings AxisSettingsDialog::style() const
{
    AxisStyleSettings next = current_style_;
    next.showHorizontalGrid = show_horizontal_grid_->isChecked();
    next.showVerticalGrid = show_vertical_grid_->isChecked();
    next.showMinorTicksX = show_minor_x_->isChecked();
    next.showMinorTicksY = show_minor_y_->isChecked();
    next.minorTicksPerMajor = minor_ticks_->value();
    next.axisFontSizePt = font_size_->value();
    return sanitizeAxisStyleSettings(next);
}

ChartAxisRange AxisSettingsDialog::currentRange() const
{
    ChartAxisRange range = current_range_;
    static_cast<void>(parseRangeEditors(&range, false));
    range.autoRangeX = auto_x_->isChecked();
    range.autoRangeY = auto_y_->isChecked();
    range.autoRangeRightY = auto_right_y_->isChecked();
    return range;
}

int AxisSettingsDialog::currentTab() const
{
    return tabs_ != nullptr ? tabs_->currentIndex() : 0;
}

void AxisSettingsDialog::commitRangeEditors()
{
    commit_range_parse_ = true;
    applySettings();
    commit_range_parse_ = false;
}

void AxisSettingsDialog::applySettings()
{
    if (applying_) {
        return;
    }
    current_style_ = style();
    ChartAxisRange range = current_range_;
    const bool parsed = parseRangeEditors(&range, true);
    const bool restored_rejected =
        axisEditorsRejected(true, false, false) || axisEditorsRejected(false, true, false)
        || axisEditorsRejected(false, false, true);
    restoreRejectedAxisPreviews(&range);
    updateRangeErrors();
    if (parsed || restored_rejected) {
        // Unedited axes keep the live chart values. Focused fields are not
        // refreshed when the chart moves, and formatAxisNumber() rounds to 12
        // digits, so parsing those editors must not rewrite an axis the user
        // did not change.
        range = restoreEditedChartAxes(range, last_live_ranges_.value(current_pane_, range),
                                       !axisEdited(current_pane_, true), !axisEdited(current_pane_, false),
                                       !rightYEdited(current_pane_));
        current_range_ = range;
        for (AxisDialogChart &chart : charts_) {
            if (chart.pane_index == current_pane_) {
                chart.range = current_range_;
            }
        }
    }
    preview_applying_ = true;
    emit previewChanged(current_style_, current_pane_, current_range_,
                        (parsed || restored_rejected) && rangeEdited(current_pane_));
    preview_applying_ = false;
}

void AxisSettingsDialog::resetToDefaults()
{
    setStyle(defaultAxisStyleSettings());
    ChartAxisRange fitted = current_range_;
    for (const AxisDialogChart &chart : charts_) {
        if (chart.pane_index == current_pane_) {
            fitted = chart.range;
            break;
        }
    }
    fitted.autoRangeX = true;
    fitted.autoRangeY = true;
    fitted.autoRangeRightY = true;
    current_range_ = fitted;
    loadRangeEditors(current_range_, true);
    markRangeEdited(true, true, true);
    applySettings();
}

void AxisSettingsDialog::revertAndReject()
{
    setStyle(original_style_);
    for (int i = 0; i < charts_.size(); ++i) {
        const int pane_index = charts_[i].pane_index;
        const bool restore_x = axisEdited(pane_index, true);
        const bool restore_y = axisEdited(pane_index, false);
        const bool restore_right_y = rightYEdited(pane_index);
        if (!restore_x && !restore_y && !restore_right_y) {
            continue;
        }
        if (!original_ranges_.contains(pane_index)) {
            continue;
        }
        const ChartAxisRange live = last_live_ranges_.value(pane_index, charts_[i].range);
        const ChartAxisRange restored = restoreEditedChartAxes(
            live, original_ranges_.value(pane_index), restore_x, restore_y, restore_right_y);
        charts_[i].range = restored;
        preview_applying_ = true;
        emit previewChanged(original_style_, pane_index, restored, true);
        preview_applying_ = false;
    }
    emit previewChanged(original_style_, -1, current_range_, false);
}

void AxisSettingsDialog::reject()
{
    revertAndReject();
    QDialog::reject();
}

void AxisSettingsDialog::loadStyleEditors(const AxisStyleSettings &style)
{
    const QSignalBlocker b1(show_horizontal_grid_);
    const QSignalBlocker b2(show_vertical_grid_);
    const QSignalBlocker b3(show_minor_x_);
    const QSignalBlocker b4(show_minor_y_);
    const QSignalBlocker b5(minor_ticks_);
    const QSignalBlocker b6(font_size_);
    show_horizontal_grid_->setChecked(style.showHorizontalGrid);
    show_vertical_grid_->setChecked(style.showVerticalGrid);
    show_minor_x_->setChecked(style.showMinorTicksX);
    show_minor_y_->setChecked(style.showMinorTicksY);
    minor_ticks_->setValue(style.minorTicksPerMajor);
    font_size_->setValue(style.axisFontSizePt);
}

void AxisSettingsDialog::loadRangeEditors(const ChartAxisRange &range, bool force_text)
{
    if (force_text) {
        clearRangeErrors();
        range_edit_source_ = nullptr;
        has_range_before_edit_ = false;
    }
    const QSignalBlocker b1(auto_x_);
    const QSignalBlocker b2(auto_y_);
    const QSignalBlocker b3(auto_right_y_);
    auto_x_->setChecked(range.autoRangeX);
    auto_y_->setChecked(range.autoRangeY);
    auto_right_y_->setChecked(range.autoRangeRightY);
    if (force_text || !x_min_->hasFocus()) {
        x_min_->setText(formatAxisNumber(range.xMin));
    }
    if (force_text || !x_max_->hasFocus()) {
        x_max_->setText(formatAxisNumber(range.xMax));
    }
    if (force_text || !y_min_->hasFocus()) {
        y_min_->setText(formatAxisNumber(range.yMin));
    }
    if (force_text || !y_max_->hasFocus()) {
        y_max_->setText(formatAxisNumber(range.yMax));
    }
    if (force_text || !right_y_min_->hasFocus()) {
        right_y_min_->setText(formatAxisNumber(range.rightYMin));
    }
    if (force_text || !right_y_max_->hasFocus()) {
        right_y_max_->setText(formatAxisNumber(range.rightYMax));
    }
    // Preview reloads rewrite unfocused editors after the axis error was
    // computed from the typed text. Recompute from both fields now so a
    // restored sibling cannot leave a stale prefix message.
    if (!force_text) {
        recomputeReloadedAxisError(true, true, true);
    }
    syncRangeEnabled();
}

void AxisSettingsDialog::loadRangeEditorsForExternalAxes(const ChartAxisRange &range, bool force_x, bool force_y,
                                                         bool force_right_y)
{
    const QSignalBlocker b1(auto_x_);
    const QSignalBlocker b2(auto_y_);
    const QSignalBlocker b3(auto_right_y_);
    auto_x_->setChecked(range.autoRangeX);
    auto_y_->setChecked(range.autoRangeY);
    auto_right_y_->setChecked(range.autoRangeRightY);
    if (force_x && !x_min_->hasFocus()) {
        x_min_->setText(formatAxisNumber(range.xMin));
    }
    if (force_x && !x_max_->hasFocus()) {
        x_max_->setText(formatAxisNumber(range.xMax));
    }
    if (force_y && !y_min_->hasFocus()) {
        y_min_->setText(formatAxisNumber(range.yMin));
    }
    if (force_y && !y_max_->hasFocus()) {
        y_max_->setText(formatAxisNumber(range.yMax));
    }
    if (force_right_y && !right_y_min_->hasFocus()) {
        right_y_min_->setText(formatAxisNumber(range.rightYMin));
    }
    if (force_right_y && !right_y_max_->hasFocus()) {
        right_y_max_->setText(formatAxisNumber(range.rightYMax));
    }
    // Recompute from the text now in the two fields. A reloaded rejected
    // value clears that axis's message; a still-focused rejected value keeps it.
    if (force_x) {
        recomputeReloadedAxisError(true, false, false);
    }
    if (force_y) {
        recomputeReloadedAxisError(false, true, false);
    }
    if (force_right_y) {
        recomputeReloadedAxisError(false, false, true);
    }
    syncRangeEnabled();
}

void AxisSettingsDialog::reloadAutoRangeDisplayFields(const ChartAxisRange &live)
{
    const QSignalBlocker b1(x_min_);
    const QSignalBlocker b2(x_max_);
    const QSignalBlocker b3(y_min_);
    const QSignalBlocker b4(y_max_);
    const QSignalBlocker b5(right_y_min_);
    const QSignalBlocker b6(right_y_max_);
    if (auto_x_->isChecked()) {
        if (!x_min_->hasFocus()) {
            x_min_->setText(formatAxisNumber(live.xMin));
        }
        if (!x_max_->hasFocus()) {
            x_max_->setText(formatAxisNumber(live.xMax));
        }
    }
    if (auto_y_->isChecked()) {
        if (!y_min_->hasFocus()) {
            y_min_->setText(formatAxisNumber(live.yMin));
        }
        if (!y_max_->hasFocus()) {
            y_max_->setText(formatAxisNumber(live.yMax));
        }
    }
    if (auto_right_y_->isChecked()) {
        if (!right_y_min_->hasFocus()) {
            right_y_min_->setText(formatAxisNumber(live.rightYMin));
        }
        if (!right_y_max_->hasFocus()) {
            right_y_max_->setText(formatAxisNumber(live.rightYMax));
        }
    }
}

void AxisSettingsDialog::syncRangeEnabled()
{
    if (charts_.isEmpty() || current_pane_ < 0) {
        auto_x_->setEnabled(false);
        auto_y_->setEnabled(false);
        auto_right_y_->setEnabled(false);
        x_min_->setEnabled(false);
        x_max_->setEnabled(false);
        y_min_->setEnabled(false);
        y_max_->setEnabled(false);
        right_y_min_->setEnabled(false);
        right_y_max_->setEnabled(false);
        return;
    }
    auto_x_->setEnabled(true);
    auto_y_->setEnabled(true);
    auto_right_y_->setEnabled(true);
    const bool x_manual = !auto_x_->isChecked();
    const bool y_manual = !auto_y_->isChecked();
    const bool right_y_manual = !auto_right_y_->isChecked();
    x_min_->setEnabled(x_manual);
    x_max_->setEnabled(x_manual);
    y_min_->setEnabled(y_manual);
    y_max_->setEnabled(y_manual);
    right_y_min_->setEnabled(right_y_manual);
    right_y_max_->setEnabled(right_y_manual);
}

void AxisSettingsDialog::syncRangeAvailability()
{
    const bool has_chart = !charts_.isEmpty() && current_pane_ >= 0;
    if (chart_combo_ != nullptr) {
        chart_combo_->setEnabled(has_chart);
    }
    if (tabs_ != nullptr) {
        if (!has_chart) {
            // Constructor runs this before any chart is attached, and a later
            // layout can empty the list again. Remember the user's tab so the
            // first open stays on X-Axis and a Y-Axis choice survives 1×1→2×2.
            if (!range_tabs_disabled_) {
                saved_range_tab_ = tabs_->currentIndex();
                range_tabs_disabled_ = true;
            }
            tabs_->setTabEnabled(0, false);
            tabs_->setTabEnabled(1, false);
            tabs_->setTabEnabled(2, false);
            if (tabs_->currentIndex() != 3) {
                tabs_->setCurrentIndex(3);
            }
        } else {
            tabs_->setTabEnabled(0, true);
            tabs_->setTabEnabled(1, true);
            syncRightYTab();
            if (range_tabs_disabled_) {
                range_tabs_disabled_ = false;
                const int restore = saved_range_tab_;
                if (restore >= 0 && restore < tabs_->count() && tabs_->isTabEnabled(restore)) {
                    tabs_->setCurrentIndex(restore);
                } else {
                    tabs_->setCurrentIndex(0);
                }
            }
        }
    }
    syncRangeEnabled();
}

void AxisSettingsDialog::syncRightYTab()
{
    if (charts_.isEmpty() || current_pane_ < 0) {
        tabs_->setTabEnabled(2, false);
        return;
    }
    bool has_right = current_range_.hasRightY;
    for (const AxisDialogChart &chart : charts_) {
        if (chart.pane_index == current_pane_) {
            has_right = chart.range.hasRightY;
            break;
        }
    }
    tabs_->setTabEnabled(2, has_right);
    if (!has_right && tabs_->currentIndex() == 2) {
        tabs_->setCurrentIndex(1);
    }
}

void AxisSettingsDialog::emitPreview()
{
    preview_applying_ = true;
    emit previewChanged(current_style_, current_pane_, current_range_, rangeEdited(current_pane_));
    preview_applying_ = false;
}

void AxisSettingsDialog::onChartChanged(int index)
{
    if (applying_ || index < 0 || index >= charts_.size()) {
        return;
    }
    current_pane_ = charts_[index].pane_index;
    current_range_ = charts_[index].range;
    loadRangeEditors(current_range_, true);
    syncRightYTab();
    syncRangeAvailability();
}

void AxisSettingsDialog::onAutoXToggled(bool checked)
{
    if (applying_) {
        return;
    }
    current_range_.autoRangeX = checked;
    if (!checked) {
        for (const AxisDialogChart &chart : charts_) {
            if (chart.pane_index == current_pane_) {
                current_range_.xMin = chart.range.xMin;
                current_range_.xMax = chart.range.xMax;
                break;
            }
        }
        loadRangeEditors(current_range_, true);
    } else {
        setRangeError({});
        range_edit_source_ = nullptr;
        has_range_before_edit_ = false;
    }
    syncRangeEnabled();
    markRangeEdited(true, false);
    applySettings();
}

void AxisSettingsDialog::onAutoYToggled(bool checked)
{
    if (applying_) {
        return;
    }
    current_range_.autoRangeY = checked;
    if (!checked) {
        for (const AxisDialogChart &chart : charts_) {
            if (chart.pane_index == current_pane_) {
                current_range_.yMin = chart.range.yMin;
                current_range_.yMax = chart.range.yMax;
                break;
            }
        }
        loadRangeEditors(current_range_, true);
    } else {
        setYRangeError({});
        range_edit_source_ = nullptr;
        has_range_before_edit_ = false;
    }
    syncRangeEnabled();
    markRangeEdited(false, true);
    applySettings();
}

void AxisSettingsDialog::onAutoRightYToggled(bool checked)
{
    if (applying_) {
        return;
    }
    current_range_.autoRangeRightY = checked;
    if (!checked) {
        for (const AxisDialogChart &chart : charts_) {
            if (chart.pane_index == current_pane_) {
                current_range_.rightYMin = chart.range.rightYMin;
                current_range_.rightYMax = chart.range.rightYMax;
                break;
            }
        }
        loadRangeEditors(current_range_, true);
    } else {
        setRightYRangeError({});
        range_edit_source_ = nullptr;
        has_range_before_edit_ = false;
    }
    syncRangeEnabled();
    markRangeEdited(false, false, true);
    applySettings();
}

void AxisSettingsDialog::onRangeTextEdited()
{
    if (applying_) {
        return;
    }
    beginRangeEditIfNeeded(sender());
    ChartAxisRange range = current_range_;
    const bool parsed = parseRangeEditors(&range, true);
    restoreRejectedAxisPreviews(&range);
    updateRangeErrors();
    if (!parsed && !has_range_before_edit_) {
        return;
    }
    current_range_ = range;
    const QObject *source = sender();
    markRangeEdited(source == x_min_ || source == x_max_, source == y_min_ || source == y_max_,
                    source == right_y_min_ || source == right_y_max_);
    applySettings();
    // applySettings() may preview-reload an unfocused sibling. Recompute this
    // axis from both fields' current text; a still-focused rejected value keeps
    // its message.
    recomputeReloadedAxisError(source == x_min_ || source == x_max_, source == y_min_ || source == y_max_,
                               source == right_y_min_ || source == right_y_max_);
}

void AxisSettingsDialog::onStyleEdited()
{
    if (applying_) {
        return;
    }
    applySettings();
}

bool AxisSettingsDialog::parseRangeEditors(ChartAxisRange *range, bool require_complete) const
{
    if (range == nullptr) {
        return false;
    }
    range->autoRangeX = auto_x_->isChecked();
    range->autoRangeY = auto_y_->isChecked();
    range->autoRangeRightY = auto_right_y_->isChecked();
    bool x_ok = true;
    bool y_ok = true;
    bool right_y_ok = true;
    if (!range->autoRangeX) {
        const bool frequency_x = currentChartUsesFrequencyX();
        if (rangeTextStillTyping(x_min_->text()) || rangeTextStillTyping(x_max_->text())) {
            x_ok = !require_complete;
        } else {
            double xmin = range->xMin;
            double xmax = range->xMax;
            QString xmin_error;
            QString xmax_error;
            if (!parseAxisNumber(x_min_->text(), &xmin, &xmin_error, frequency_x, false,
                                 commit_range_parse_)
                || !parseAxisNumber(x_max_->text(), &xmax, &xmax_error, frequency_x, false,
                                    commit_range_parse_)
                || !(xmax > xmin)) {
                x_ok = false;
            } else {
                range->xMin = xmin;
                range->xMax = xmax;
            }
        }
    }
    if (!range->autoRangeY) {
        if (rangeTextStillTyping(y_min_->text()) || rangeTextStillTyping(y_max_->text())) {
            y_ok = !require_complete;
        } else {
            double ymin = range->yMin;
            double ymax = range->yMax;
            QString ymin_error;
            QString ymax_error;
            if (!parseAxisNumber(y_min_->text(), &ymin, &ymin_error, false, true, commit_range_parse_)
                || !parseAxisNumber(y_max_->text(), &ymax, &ymax_error, false, true, commit_range_parse_)
                || !(ymax > ymin)) {
                y_ok = false;
            } else {
                range->yMin = ymin;
                range->yMax = ymax;
            }
        }
    }
    if (!range->autoRangeRightY) {
        if (rangeTextStillTyping(right_y_min_->text()) || rangeTextStillTyping(right_y_max_->text())) {
            right_y_ok = !require_complete;
        } else {
            double ymin = range->rightYMin;
            double ymax = range->rightYMax;
            QString ymin_error;
            QString ymax_error;
            if (!parseAxisNumber(right_y_min_->text(), &ymin, &ymin_error, false, true, commit_range_parse_)
                || !parseAxisNumber(right_y_max_->text(), &ymax, &ymax_error, false, true,
                                    commit_range_parse_)
                || !(ymax > ymin)) {
                right_y_ok = false;
            } else {
                range->rightYMin = ymin;
                range->rightYMax = ymax;
            }
        }
    }
    static_cast<void>(require_complete);
    return x_ok || y_ok || right_y_ok;
}

QString AxisSettingsDialog::formatAxisNumber(double value)
{
    if (!std::isfinite(value)) {
        return QStringLiteral("0");
    }
    return QString::number(value, 'g', 12);
}

bool AxisSettingsDialog::currentChartUsesFrequencyX() const
{
    for (const AxisDialogChart &chart : charts_) {
        if (chart.pane_index == current_pane_) {
            return chart.x_is_frequency;
        }
    }
    return true;
}

void AxisSettingsDialog::setRangeError(const QString &error)
{
    if (range_error_ != nullptr) {
        range_error_->setText(error);
    }
}

void AxisSettingsDialog::setYRangeError(const QString &error)
{
    if (y_range_error_ != nullptr) {
        y_range_error_->setText(error);
    }
}

void AxisSettingsDialog::setRightYRangeError(const QString &error)
{
    if (right_y_range_error_ != nullptr) {
        right_y_range_error_->setText(error);
    }
}

void AxisSettingsDialog::clearRangeErrors()
{
    setRangeError({});
    setYRangeError({});
    setRightYRangeError({});
}

void AxisSettingsDialog::updateRangeErrors()
{
    QString xmin_error;
    QString xmax_error;
    QString ymin_error;
    QString ymax_error;
    QString right_ymin_error;
    QString right_ymax_error;
    double unused = 0.0;
    const bool frequency_x = currentChartUsesFrequencyX();
    if (!auto_x_->isChecked()) {
        static_cast<void>(parseAxisNumber(x_min_->text(), &unused, &xmin_error, frequency_x, false,
                                          commit_range_parse_));
        static_cast<void>(parseAxisNumber(x_max_->text(), &unused, &xmax_error, frequency_x, false,
                                          commit_range_parse_));
    }
    if (!auto_y_->isChecked()) {
        static_cast<void>(
            parseAxisNumber(y_min_->text(), &unused, &ymin_error, false, true, commit_range_parse_));
        static_cast<void>(
            parseAxisNumber(y_max_->text(), &unused, &ymax_error, false, true, commit_range_parse_));
    }
    if (!auto_right_y_->isChecked()) {
        static_cast<void>(parseAxisNumber(right_y_min_->text(), &unused, &right_ymin_error, false, true,
                                          commit_range_parse_));
        static_cast<void>(parseAxisNumber(right_y_max_->text(), &unused, &right_ymax_error, false, true,
                                          commit_range_parse_));
    }
    setRangeError(!xmin_error.isEmpty() ? xmin_error : xmax_error);
    setYRangeError(!ymin_error.isEmpty() ? ymin_error : ymax_error);
    setRightYRangeError(!right_ymin_error.isEmpty() ? right_ymin_error : right_ymax_error);
}

namespace {

bool trailingFrequencyExponent(const QString &text)
{
    const QString trimmed = text.trimmed();
    return trimmed.endsWith(QLatin1Char('e')) || trimmed.endsWith(QLatin1Char('E'))
        || trimmed.endsWith(QLatin1String("e-")) || trimmed.endsWith(QLatin1String("e+"))
        || trimmed.endsWith(QLatin1String("E-")) || trimmed.endsWith(QLatin1String("E+"));
}

QString trailingExponentMessage(const QString &body)
{
    const QString hint = frequencyPrefixHint(body);
    if (!hint.isEmpty()) {
        return hint;
    }
    if (body.contains(QLatin1Char('e'))) {
        return QStringLiteral("'e' is not a recognized prefix; use k, M, G, or m");
    }
    return QStringLiteral("'E' is not a recognized prefix; use k, M, G, or m");
}

}  // namespace

void AxisSettingsDialog::recomputeReloadedAxisError(bool x_axis, bool y_axis, bool right_y_axis)
{
    const auto field_error = [this](QLineEdit *edit, QLabel *label, bool frequency_prefixes,
                                    bool reject_uppercase_k) -> QString {
        if (edit == nullptr) {
            return {};
        }
        QString error;
        double unused = 0.0;
        const bool still_typing_exponent =
            trailingFrequencyExponent(edit->text()) && edit->hasFocus()
            && (label == nullptr || label->text().isEmpty()) && !commit_range_parse_;
        if (still_typing_exponent) {
            return {};
        }
        static_cast<void>(parseAxisNumber(edit->text(), &unused, &error, frequency_prefixes,
                                          reject_uppercase_k, true));
        return error;
    };

    if (x_axis) {
        if (auto_x_->isChecked()) {
            setRangeError({});
        } else {
            const bool frequency_x = currentChartUsesFrequencyX();
            const QString xmin_error =
                field_error(x_min_, range_error_, frequency_x, false);
            const QString xmax_error =
                field_error(x_max_, range_error_, frequency_x, false);
            setRangeError(!xmin_error.isEmpty() ? xmin_error : xmax_error);
        }
    }
    if (y_axis) {
        if (auto_y_->isChecked()) {
            setYRangeError({});
        } else {
            const QString ymin_error = field_error(y_min_, y_range_error_, false, true);
            const QString ymax_error = field_error(y_max_, y_range_error_, false, true);
            setYRangeError(!ymin_error.isEmpty() ? ymin_error : ymax_error);
        }
    }
    if (right_y_axis) {
        if (auto_right_y_->isChecked()) {
            setRightYRangeError({});
        } else {
            const QString ymin_error = field_error(right_y_min_, right_y_range_error_, false, true);
            const QString ymax_error = field_error(right_y_max_, right_y_range_error_, false, true);
            setRightYRangeError(!ymin_error.isEmpty() ? ymin_error : ymax_error);
        }
    }
}

void AxisSettingsDialog::restoreRejectedRangeEditors(bool x_axis, bool y_axis, bool right_y_axis)
{
    const QSignalBlocker b1(x_min_);
    const QSignalBlocker b2(x_max_);
    const QSignalBlocker b3(y_min_);
    const QSignalBlocker b4(y_max_);
    const QSignalBlocker b5(right_y_min_);
    const QSignalBlocker b6(right_y_max_);
    if (x_axis) {
        x_min_->setText(formatAxisNumber(current_range_.xMin));
        x_max_->setText(formatAxisNumber(current_range_.xMax));
    }
    if (y_axis) {
        y_min_->setText(formatAxisNumber(current_range_.yMin));
        y_max_->setText(formatAxisNumber(current_range_.yMax));
    }
    if (right_y_axis) {
        right_y_min_->setText(formatAxisNumber(current_range_.rightYMin));
        right_y_max_->setText(formatAxisNumber(current_range_.rightYMax));
    }
}

AxisSettingsDialog::RejectedRangeCommit AxisSettingsDialog::captureRejectedRangeCommit()
{
    if (auto *edit = qobject_cast<QLineEdit *>(focusWidget())) {
        commitTrailingExponent(edit);
    }
    commit_range_parse_ = true;
    updateRangeErrors();
    RejectedRangeCommit commit;
    commit.x_error = range_error_ != nullptr ? range_error_->text() : QString();
    commit.y_error = y_range_error_ != nullptr ? y_range_error_->text() : QString();
    commit.right_y_error = right_y_range_error_ != nullptr ? right_y_range_error_->text() : QString();
    commit.x_rejected = axisEditorsRejected(true, false, false);
    commit.y_rejected = axisEditorsRejected(false, true, false);
    commit.right_y_rejected = axisEditorsRejected(false, false, true);
    return commit;
}

void AxisSettingsDialog::restoreRejectedRangeCommit(const RejectedRangeCommit &commit)
{
    restoreRejectedRangeEditors(commit.x_rejected, commit.y_rejected, commit.right_y_rejected);
    const QString general = QStringLiteral("Enter valid numbers with Minimum below Maximum");
    setRangeError(commit.x_rejected && commit.x_error.isEmpty() ? general : commit.x_error);
    setYRangeError(commit.y_rejected && commit.y_error.isEmpty() ? general : commit.y_error);
    setRightYRangeError(commit.right_y_rejected && commit.right_y_error.isEmpty() ? general
                                                                                : commit.right_y_error);
    showRejectedAxisTab(commit.x_rejected, commit.y_rejected, commit.right_y_rejected);
    commit_range_parse_ = false;
}

void AxisSettingsDialog::finishOk()
{
    const RejectedRangeCommit commit = captureRejectedRangeCommit();
    commitRangeEditors();
    if (commit.any()) {
        restoreRejectedRangeCommit(commit);
        return;
    }
    commit_range_parse_ = false;
    original_style_ = current_style_;
    emit settingsCommitted(current_style_);
    accept();
}

void AxisSettingsDialog::finishApply()
{
    const RejectedRangeCommit commit = captureRejectedRangeCommit();
    commitRangeEditors();
    if (commit.any()) {
        restoreRejectedRangeCommit(commit);
    } else {
        commit_range_parse_ = false;
    }
    original_style_ = current_style_;
    original_ranges_.clear();
    for (const AxisDialogChart &chart : charts_) {
        original_ranges_.insert(chart.pane_index, chart.range);
    }
    clearEditedFlags();
    if (has_range_before_edit_) {
        range_before_edit_ = current_range_;
    }
    emit settingsCommitted(current_style_);
}

void AxisSettingsDialog::beginRangeEditIfNeeded(const QObject *source)
{
    if (source == nullptr || range_edit_source_ == source) {
        return;
    }
    range_edit_source_ = source;
    range_before_edit_ = current_range_;
    has_range_before_edit_ = true;
}

bool AxisSettingsDialog::axisEditorsRejected(bool x_axis, bool y_axis, bool right_y_axis) const
{
    if (x_axis && !auto_x_->isChecked()) {
        const bool frequency_x = currentChartUsesFrequencyX();
        if (rangeTextStillTyping(x_min_->text()) || rangeTextStillTyping(x_max_->text())) {
            return false;
        }
        double xmin = 0.0;
        double xmax = 0.0;
        if (!parseAxisNumber(x_min_->text(), &xmin, nullptr, frequency_x, false, commit_range_parse_)
            || !parseAxisNumber(x_max_->text(), &xmax, nullptr, frequency_x, false, commit_range_parse_)
            || !(xmax > xmin)) {
            return true;
        }
    }
    if (y_axis && !auto_y_->isChecked()) {
        if (rangeTextStillTyping(y_min_->text()) || rangeTextStillTyping(y_max_->text())) {
            return false;
        }
        double ymin = 0.0;
        double ymax = 0.0;
        if (!parseAxisNumber(y_min_->text(), &ymin, nullptr, false, true, commit_range_parse_)
            || !parseAxisNumber(y_max_->text(), &ymax, nullptr, false, true, commit_range_parse_)
            || !(ymax > ymin)) {
            return true;
        }
    }
    if (right_y_axis && !auto_right_y_->isChecked()) {
        if (rangeTextStillTyping(right_y_min_->text()) || rangeTextStillTyping(right_y_max_->text())) {
            return false;
        }
        double ymin = 0.0;
        double ymax = 0.0;
        if (!parseAxisNumber(right_y_min_->text(), &ymin, nullptr, false, true, commit_range_parse_)
            || !parseAxisNumber(right_y_max_->text(), &ymax, nullptr, false, true, commit_range_parse_)
            || !(ymax > ymin)) {
            return true;
        }
    }
    return false;
}

void AxisSettingsDialog::restoreRejectedAxisPreviews(ChartAxisRange *range) const
{
    if (range == nullptr || !has_range_before_edit_) {
        return;
    }
    if (axisEditorsRejected(true, false, false)) {
        range->autoRangeX = range_before_edit_.autoRangeX;
        range->xMin = range_before_edit_.xMin;
        range->xMax = range_before_edit_.xMax;
    }
    if (axisEditorsRejected(false, true, false)) {
        range->autoRangeY = range_before_edit_.autoRangeY;
        range->yMin = range_before_edit_.yMin;
        range->yMax = range_before_edit_.yMax;
    }
    if (axisEditorsRejected(false, false, true)) {
        range->autoRangeRightY = range_before_edit_.autoRangeRightY;
        range->rightYMin = range_before_edit_.rightYMin;
        range->rightYMax = range_before_edit_.rightYMax;
    }
}

void AxisSettingsDialog::showRejectedAxisTab(bool x_axis, bool y_axis, bool right_y_axis)
{
    if (tabs_ == nullptr) {
        return;
    }
    const int tab = tabs_->currentIndex();
    if ((x_axis && tab == 0) || (y_axis && tab == 1) || (right_y_axis && tab == 2)) {
        return;
    }
    if (x_axis && tabs_->isTabEnabled(0)) {
        tabs_->setCurrentIndex(0);
        return;
    }
    if (y_axis && tabs_->isTabEnabled(1)) {
        tabs_->setCurrentIndex(1);
        return;
    }
    if (right_y_axis && tabs_->isTabEnabled(2)) {
        tabs_->setCurrentIndex(2);
    }
}

void AxisSettingsDialog::commitTrailingExponent(QLineEdit *edit)
{
    const bool x_field = edit == x_min_ || edit == x_max_;
    const bool y_field = edit == y_min_ || edit == y_max_ || edit == right_y_min_ || edit == right_y_max_;
    if (edit == nullptr || (!x_field && !y_field) || !trailingFrequencyExponent(edit->text())) {
        return;
    }
    const QString typed = edit->text();
    commit_range_parse_ = true;
    applySettings();
    // Preview reloads rewrite an unfocused editor. Keep the rejected text so
    // the exponent message still matches what the field shows.
    if (edit->text() != typed) {
        const QSignalBlocker blocker(edit);
        edit->setText(typed);
    }
    updateRangeErrors();
    commit_range_parse_ = false;
}

bool AxisSettingsDialog::rangeTextStillTyping(const QString &text) const
{
    if (!isIncompleteNumber(text)) {
        return false;
    }
    // "5E" stays unfinished while the user may still type "1E6". Focus-out,
    // Apply, and OK reject that trailing exponent instead.
    if (commit_range_parse_ && trailingFrequencyExponent(text)) {
        return false;
    }
    return true;
}

void AxisSettingsDialog::adoptExternalRangeBeforeEdit(bool x_changed, bool y_changed, bool right_y_changed)
{
    if (!has_range_before_edit_) {
        return;
    }
    if (x_changed) {
        range_before_edit_.autoRangeX = current_range_.autoRangeX;
        range_before_edit_.xMin = current_range_.xMin;
        range_before_edit_.xMax = current_range_.xMax;
    }
    if (y_changed) {
        range_before_edit_.autoRangeY = current_range_.autoRangeY;
        range_before_edit_.yMin = current_range_.yMin;
        range_before_edit_.yMax = current_range_.yMax;
    }
    if (right_y_changed) {
        range_before_edit_.autoRangeRightY = current_range_.autoRangeRightY;
        range_before_edit_.rightYMin = current_range_.rightYMin;
        range_before_edit_.rightYMax = current_range_.rightYMax;
    }
}

bool AxisSettingsDialog::parseAxisNumber(const QString &text, double *value, QString *error,
                                         bool frequency_prefixes, bool reject_uppercase_k,
                                         bool reject_trailing_exponent)
{
    if (value == nullptr) {
        return false;
    }
    if (error != nullptr) {
        error->clear();
    }
    QString raw = text.trimmed();
    if (reject_trailing_exponent && trailingFrequencyExponent(raw)) {
        if (error != nullptr) {
            *error = trailingExponentMessage(raw);
        }
        return false;
    }
    if (raw.isEmpty() || isIncompleteNumber(raw)) {
        return false;
    }

    auto stripSuffix = [&raw](const QString &suffix, Qt::CaseSensitivity cs) {
        if (raw.endsWith(suffix, cs)) {
            raw.chop(suffix.size());
            raw = raw.trimmed();
            return true;
        }
        return false;
    };

    stripSuffix(QStringLiteral("Hz"), Qt::CaseInsensitive) || stripSuffix(QStringLiteral("dB"), Qt::CaseInsensitive)
        || stripSuffix(QStringLiteral("deg"), Qt::CaseInsensitive)
        || stripSuffix(QStringLiteral("rad"), Qt::CaseInsensitive)
        || stripSuffix(QStringLiteral("Ohm"), Qt::CaseInsensitive)
        || stripSuffix(QStringLiteral("ohm"), Qt::CaseSensitive)
        || stripSuffix(QString(QChar(0x00B0)), Qt::CaseSensitive)
        || stripSuffix(QString(QChar(0x03A9)), Qt::CaseSensitive);

    double unit_scale = 1.0;
    if (!frequency_prefixes && raw.endsWith(QStringLiteral("mm"), Qt::CaseInsensitive)) {
        raw.chop(2);
        raw = raw.trimmed();
        unit_scale = 1.0e-3;
    } else if (!frequency_prefixes
               && (text.trimmed().endsWith(QStringLiteral(" m"), Qt::CaseSensitive)
                   || text.trimmed().endsWith(QStringLiteral("\tm")))) {
        if (raw.endsWith(QLatin1Char('m'))) {
            raw.chop(1);
            raw = raw.trimmed();
        }
    } else if (raw.endsWith(QLatin1Char('s'), Qt::CaseInsensitive) && raw.size() > 1
               && !raw.endsWith(QStringLiteral("Hz"), Qt::CaseInsensitive)) {
        raw.chop(1);
        raw = raw.trimmed();
    }

    if (trailingFrequencyExponent(raw)
        && (reject_trailing_exponent || !trailingFrequencyExponent(text))) {
        if (error != nullptr) {
            *error = trailingExponentMessage(raw);
        }
        return false;
    }
    if (frequency_prefixes && raw.endsWith(QStringLiteral("mm"), Qt::CaseInsensitive)) {
        if (error != nullptr) {
            *error = QStringLiteral("'mm' is not a frequency unit; use m for milli or M for mega");
        }
        return false;
    }
    if (raw.isEmpty() || isIncompleteNumber(raw)) {
        return false;
    }

    double prefix = 1.0;
    const QChar last = raw.back();
    if (frequency_prefixes) {
        const QString hint = frequencyPrefixHint(raw);
        if (!hint.isEmpty()) {
            if (error != nullptr) {
                *error = hint;
            }
            return false;
        }
    } else if ((reject_uppercase_k || frequency_prefixes) && last == QLatin1Char('K')) {
        if (error != nullptr) {
            *error = QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo");
        }
        return false;
    }
    if (last == QLatin1Char('G')) {
        prefix = 1.0e9;
        raw.chop(1);
    } else if (last == QLatin1Char('M')) {
        prefix = 1.0e6;
        raw.chop(1);
    } else if (last == QLatin1Char('k')
               || (!frequency_prefixes && !reject_uppercase_k && last == QLatin1Char('K'))) {
        prefix = 1.0e3;
        raw.chop(1);
    } else if (last == QLatin1Char('m')) {
        prefix = 1.0e-3;
        raw.chop(1);
    } else if (last == QLatin1Char('u') || last == QChar(0x00B5) || last == QChar(0x03BC)) {
        prefix = 1.0e-6;
        raw.chop(1);
    } else if (last == QLatin1Char('n')) {
        prefix = 1.0e-9;
        raw.chop(1);
    } else if (last == QLatin1Char('p')) {
        prefix = 1.0e-12;
        raw.chop(1);
    }
    raw = raw.trimmed();

    bool ok = false;
    const double plain = raw.toDouble(&ok);
    if (!ok || !std::isfinite(plain)) {
        return false;
    }
    const double parsed = plain * prefix * unit_scale;
    if (!std::isfinite(parsed)) {
        return false;
    }
    *value = parsed;
    return true;
}

bool AxisSettingsDialog::isIncompleteNumber(const QString &text)
{
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty() || trimmed == QLatin1String("-") || trimmed == QLatin1String("+")
        || trimmed == QLatin1String(".") || trimmed == QLatin1String("-.")
        || trimmed == QLatin1String("+.")) {
        return true;
    }
    if (trimmed.endsWith(QLatin1Char('.')) || trimmed.endsWith(QLatin1Char('e'))
        || trimmed.endsWith(QLatin1Char('E')) || trimmed.endsWith(QLatin1String("e-"))
        || trimmed.endsWith(QLatin1String("e+")) || trimmed.endsWith(QLatin1String("E-"))
        || trimmed.endsWith(QLatin1String("E+"))) {
        return true;
    }
    return false;
}

}  // namespace nanovna
