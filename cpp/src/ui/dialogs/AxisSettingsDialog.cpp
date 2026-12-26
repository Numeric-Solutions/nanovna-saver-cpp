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

#include "core/SITools.hpp"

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
#include <QStringList>
#include <QTabWidget>
#include <QVBoxLayout>

#include <cmath>
#include <exception>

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
    x_min_->setToolTip(QStringLiteral("X-axis minimum; decimals and SI prefixes are accepted"));
    x_max_ = new QLineEdit(x_page);
    x_max_->setObjectName(QStringLiteral("axisXMax"));
    x_max_->setToolTip(QStringLiteral("X-axis maximum; must be greater than the minimum"));
    show_vertical_grid_ = new QCheckBox(QStringLiteral("Show Vertical Gridlines"), x_page);
    show_vertical_grid_->setObjectName(QStringLiteral("axisShowVerticalGrid"));
    show_minor_x_ = new QCheckBox(QStringLiteral("Show X Minor Ticks"), x_page);
    show_minor_x_->setObjectName(QStringLiteral("axisShowMinorTicksX"));
    x_form->addRow(auto_x_);
    x_form->addRow(QStringLiteral("Minimum"), x_min_);
    x_form->addRow(QStringLiteral("Maximum"), x_max_);
    x_form->addRow(show_vertical_grid_);
    x_form->addRow(show_minor_x_);
    tabs_->addTab(x_page, QStringLiteral("X-Axis"));

    auto *y_page = new QWidget(this);
    auto *y_form = new QFormLayout(y_page);
    auto_y_ = new QCheckBox(QStringLiteral("Auto Range"), y_page);
    auto_y_->setObjectName(QStringLiteral("axisAutoRangeY"));
    auto_y_->setToolTip(QStringLiteral("Fit the Y axis to the current sweep"));
    y_min_ = new QLineEdit(y_page);
    y_min_->setObjectName(QStringLiteral("axisYMin"));
    y_min_->setToolTip(QStringLiteral("Y-axis minimum; decimals and SI prefixes are accepted"));
    y_max_ = new QLineEdit(y_page);
    y_max_->setObjectName(QStringLiteral("axisYMax"));
    y_max_->setToolTip(QStringLiteral("Y-axis maximum; must be greater than the minimum"));
    show_horizontal_grid_ = new QCheckBox(QStringLiteral("Show Horizontal Gridlines"), y_page);
    show_horizontal_grid_->setObjectName(QStringLiteral("axisShowHorizontalGrid"));
    show_minor_y_ = new QCheckBox(QStringLiteral("Show Y Minor Ticks"), y_page);
    show_minor_y_->setObjectName(QStringLiteral("axisShowMinorTicksY"));
    y_form->addRow(auto_y_);
    y_form->addRow(QStringLiteral("Minimum"), y_min_);
    y_form->addRow(QStringLiteral("Maximum"), y_max_);
    y_form->addRow(show_horizontal_grid_);
    y_form->addRow(show_minor_y_);
    tabs_->addTab(y_page, QStringLiteral("Y-Axis"));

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
    connect(x_min_, &QLineEdit::textEdited, this, &AxisSettingsDialog::onRangeTextEdited);
    connect(x_max_, &QLineEdit::textEdited, this, &AxisSettingsDialog::onRangeTextEdited);
    connect(y_min_, &QLineEdit::textEdited, this, &AxisSettingsDialog::onRangeTextEdited);
    connect(y_max_, &QLineEdit::textEdited, this, &AxisSettingsDialog::onRangeTextEdited);
    connect(show_vertical_grid_, &QCheckBox::toggled, this, [this](bool) { onStyleEdited(); });
    connect(show_horizontal_grid_, &QCheckBox::toggled, this, [this](bool) { onStyleEdited(); });
    connect(show_minor_x_, &QCheckBox::toggled, this, [this](bool) { onStyleEdited(); });
    connect(show_minor_y_, &QCheckBox::toggled, this, [this](bool) { onStyleEdited(); });
    connect(minor_ticks_, &QSpinBox::valueChanged, this, [this](int) { onStyleEdited(); });
    connect(font_size_, &QDoubleSpinBox::valueChanged, this, [this](double) { onStyleEdited(); });
    connect(apply, &QPushButton::clicked, this, [this]() {
        applySettings();
        original_style_ = current_style_;
        original_ranges_.clear();
        for (const AxisDialogChart &chart : charts_) {
            original_ranges_.push_back(chart.range);
        }
        emit settingsCommitted(current_style_);
    });
    connect(ok, &QPushButton::clicked, this, [this]() {
        applySettings();
        original_style_ = current_style_;
        emit settingsCommitted(current_style_);
        accept();
    });
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(reset, &QPushButton::clicked, this, &AxisSettingsDialog::resetToDefaults);

    loadStyleEditors(defaultAxisStyleSettings());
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
    applying_ = true;
    charts_ = charts;
    const int previous = current_pane_;
    chart_combo_->clear();
    int selected = 0;
    for (int i = 0; i < charts_.size(); ++i) {
        chart_combo_->addItem(charts_[i].title, charts_[i].pane_index);
        if (charts_[i].pane_index == previous) {
            selected = i;
        }
    }
    if (!charts_.isEmpty()) {
        chart_combo_->setCurrentIndex(selected);
        current_pane_ = charts_[selected].pane_index;
        current_range_ = charts_[selected].range;
        loadRangeEditors(current_range_, true);
    } else {
        current_pane_ = -1;
    }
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
    }
    applying_ = false;
}

void AxisSettingsDialog::beginEdit()
{
    original_style_ = style();
    current_style_ = original_style_;
    original_ranges_.clear();
    original_ranges_.reserve(charts_.size());
    for (const AxisDialogChart &chart : charts_) {
        original_ranges_.push_back(chart.range);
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
    return range;
}

int AxisSettingsDialog::currentTab() const
{
    return tabs_ != nullptr ? tabs_->currentIndex() : 0;
}

void AxisSettingsDialog::applySettings()
{
    if (applying_) {
        return;
    }
    current_style_ = style();
    ChartAxisRange range = current_range_;
    if (parseRangeEditors(&range, true)) {
        current_range_ = range;
        for (AxisDialogChart &chart : charts_) {
            if (chart.pane_index == current_pane_) {
                chart.range = current_range_;
            }
        }
    }
    emitPreview();
}

void AxisSettingsDialog::resetToDefaults()
{
    setStyle(defaultAxisStyleSettings());
    current_range_ = ChartAxisRange{};
    loadRangeEditors(current_range_, true);
    applySettings();
}

void AxisSettingsDialog::revertAndReject()
{
    setStyle(original_style_);
    for (int i = 0; i < charts_.size() && i < original_ranges_.size(); ++i) {
        charts_[i].range = original_ranges_[i];
        emit previewChanged(original_style_, charts_[i].pane_index, original_ranges_[i]);
    }
    if (charts_.isEmpty()) {
        emit previewChanged(original_style_, current_pane_, current_range_);
    }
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
    const QSignalBlocker b1(auto_x_);
    const QSignalBlocker b2(auto_y_);
    auto_x_->setChecked(range.autoRangeX);
    auto_y_->setChecked(range.autoRangeY);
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
    syncRangeEnabled();
}

void AxisSettingsDialog::syncRangeEnabled()
{
    const bool x_manual = !auto_x_->isChecked();
    const bool y_manual = !auto_y_->isChecked();
    x_min_->setEnabled(x_manual);
    x_max_->setEnabled(x_manual);
    y_min_->setEnabled(y_manual);
    y_max_->setEnabled(y_manual);
}

void AxisSettingsDialog::emitPreview()
{
    emit previewChanged(current_style_, current_pane_, current_range_);
}

void AxisSettingsDialog::onChartChanged(int index)
{
    if (applying_ || index < 0 || index >= charts_.size()) {
        return;
    }
    current_pane_ = charts_[index].pane_index;
    current_range_ = charts_[index].range;
    loadRangeEditors(current_range_, true);
}

void AxisSettingsDialog::onAutoXToggled(bool checked)
{
    if (applying_) {
        return;
    }
    current_range_.autoRangeX = checked;
    syncRangeEnabled();
    applySettings();
}

void AxisSettingsDialog::onAutoYToggled(bool checked)
{
    if (applying_) {
        return;
    }
    current_range_.autoRangeY = checked;
    syncRangeEnabled();
    applySettings();
}

void AxisSettingsDialog::onRangeTextEdited()
{
    if (applying_) {
        return;
    }
    ChartAxisRange range = current_range_;
    if (!parseRangeEditors(&range, true)) {
        return;
    }
    current_range_ = range;
    applySettings();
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
    if (!range->autoRangeX) {
        if (isIncompleteNumber(x_min_->text()) || isIncompleteNumber(x_max_->text())) {
            return !require_complete;
        }
        double xmin = range->xMin;
        double xmax = range->xMax;
        if (!parseAxisNumber(x_min_->text(), &xmin) || !parseAxisNumber(x_max_->text(), &xmax)
            || !(xmax > xmin)) {
            return false;
        }
        range->xMin = xmin;
        range->xMax = xmax;
    }
    if (!range->autoRangeY) {
        if (isIncompleteNumber(y_min_->text()) || isIncompleteNumber(y_max_->text())) {
            return !require_complete;
        }
        double ymin = range->yMin;
        double ymax = range->yMax;
        if (!parseAxisNumber(y_min_->text(), &ymin) || !parseAxisNumber(y_max_->text(), &ymax)
            || !(ymax > ymin)) {
            return false;
        }
        range->yMin = ymin;
        range->yMax = ymax;
    }
    return true;
}

QString AxisSettingsDialog::formatAxisNumber(double value)
{
    if (!std::isfinite(value)) {
        return QStringLiteral("0");
    }
    return QString::number(value, 'g', 12);
}

bool AxisSettingsDialog::parseAxisNumber(const QString &text, double *value)
{
    if (value == nullptr) {
        return false;
    }
    QString trimmed = text.trimmed();
    if (trimmed.isEmpty() || isIncompleteNumber(trimmed)) {
        return false;
    }
    const QStringList units{QStringLiteral("GHz"), QStringLiteral("MHz"), QStringLiteral("kHz"),
                            QStringLiteral("Hz"),  QStringLiteral("dB"),  QStringLiteral("Ohm"),
                            QStringLiteral("ohm")};
    for (const QString &unit : units) {
        if (trimmed.endsWith(unit, Qt::CaseInsensitive)) {
            trimmed.chop(unit.size());
            trimmed = trimmed.trimmed();
            break;
        }
    }
    bool ok = false;
    const double plain = trimmed.toDouble(&ok);
    if (ok && std::isfinite(plain)) {
        *value = plain;
        return true;
    }
    try {
        Format fmt;
        fmt.parse_sloppy_unit = true;
        fmt.parse_sloppy_kilo = true;
        Value parsed(trimmed, {}, fmt);
        if (!std::isfinite(parsed.toDouble())) {
            return false;
        }
        *value = parsed.toDouble();
        return true;
    } catch (const std::exception &) {
        return false;
    }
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
