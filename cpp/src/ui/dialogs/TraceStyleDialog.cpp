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

#include "ui/dialogs/TraceStyleDialog.hpp"

#include "ui/dialogs/GnomeColorPicker.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QIcon>
#include <QLabel>
#include <QListWidget>
#include <QPalette>
#include <QPixmap>
#include <QPushButton>
#include <QSplitter>
#include <QVBoxLayout>
#include <QValidator>

namespace nanovna {
namespace {

class DecimalSpinBox : public QDoubleSpinBox
{
public:
    using QDoubleSpinBox::QDoubleSpinBox;

protected:
    QValidator::State validate(QString &input, int &pos) const override
    {
        static_cast<void>(pos);
        QString text = input;
        const QString pref = prefix();
        const QString suf = suffix();
        if (!pref.isEmpty() && text.startsWith(pref)) {
            text.remove(0, pref.size());
        }
        if (!suf.isEmpty() && text.endsWith(suf)) {
            text.chop(suf.size());
        }
        text = text.trimmed();
        if (text.isEmpty() || text == QLatin1String(".") || text == QLatin1String("-")
            || text == QLatin1String("-.") || text == locale().decimalPoint()) {
            return QValidator::Intermediate;
        }

        const QString decimal = locale().decimalPoint();
        const bool trailing_decimal = !decimal.isEmpty() && text.endsWith(decimal);
        QString numeric = text;
        if (trailing_decimal) {
            numeric.chop(decimal.size());
            if (numeric.isEmpty()) {
                return QValidator::Intermediate;
            }
        }

        bool ok = false;
        const double value = locale().toDouble(numeric, &ok);
        if (!ok) {
            return QValidator::Invalid;
        }
        if (value > maximum()) {
            return QValidator::Invalid;
        }
        if (trailing_decimal) {
            return QValidator::Intermediate;
        }
        const qsizetype dot = numeric.indexOf(decimal);
        if (dot >= 0) {
            const qsizetype frac_digits = numeric.size() - dot - decimal.size();
            if (frac_digits > static_cast<qsizetype>(decimals())) {
                return QValidator::Invalid;
            }
        }
        if (value < minimum()) {
            // Keep "0" / "0." editable so typing 0.5 is not clamped mid-keystroke.
            if (value >= 0.0) {
                return QValidator::Intermediate;
            }
            return QValidator::Invalid;
        }
        return QValidator::Acceptable;
    }
};

QIcon colorSwatchIcon(const QColor &color)
{
    QPixmap pixmap(12, 12);
    pixmap.fill(color.isValid() ? color : QColor(0x99, 0xc1, 0xf1));
    QIcon icon;
    icon.addPixmap(pixmap, QIcon::Normal);
    icon.addPixmap(pixmap, QIcon::Selected);
    icon.addPixmap(pixmap, QIcon::Active);
    return icon;
}

int comboIndexForData(const QComboBox *combo, int value)
{
    if (combo == nullptr) {
        return 0;
    }
    const int index = combo->findData(value);
    return index >= 0 ? index : 0;
}

}  // namespace

TraceStyleDialog::TraceStyleDialog(TraceStyleSet styles, ChartThemeMode theme, QWidget *parent)
    : QDialog(parent)
    , theme_(theme)
    , original_(styles)
    , current_(styles)
    , entries_(globalTraceStyleEntries())
{
    setObjectName(QStringLiteral("traceStyleDialog"));
    setWindowTitle(QStringLiteral("Trace Style"));
    setMinimumSize(560, 460);
    buildUi();
    setStyles(styles);
}

void TraceStyleDialog::buildUi()
{
    auto *root = new QVBoxLayout(this);
    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setObjectName(QStringLiteral("traceStyleSplitter"));

    auto *left = new QGroupBox(QStringLiteral("Traces"), splitter);
    auto *left_layout = new QVBoxLayout(left);
    trace_list_ = new QListWidget(left);
    trace_list_->setObjectName(QStringLiteral("traceStyleList"));
    trace_list_->setToolTip(QStringLiteral("Select a trace to edit its appearance"));
    left_layout->addWidget(trace_list_);

    auto *right = new QGroupBox(QStringLiteral("Properties"), splitter);
    auto *form = new QFormLayout(right);

    line_color_ = new ColorSwatchButton(right);
    line_color_->setObjectName(QStringLiteral("traceLineColor"));
    hidden_ = new QCheckBox(QStringLiteral("Hide trace"), right);
    hidden_->setObjectName(QStringLiteral("traceHidden"));
    hidden_->setToolTip(QStringLiteral("Hide this trace on the live chart"));
    connected_ = new QCheckBox(QStringLiteral("Connected"), right);
    connected_->setObjectName(QStringLiteral("traceConnected"));
    connected_->setToolTip(QStringLiteral("Draw a line between samples, or points only when unchecked"));

    line_width_ = new DecimalSpinBox(right);
    line_width_->setObjectName(QStringLiteral("traceLineWidth"));
    line_width_->setRange(kTraceLineWidthMin, kTraceLineWidthMax);
    line_width_->setSingleStep(0.1);
    line_width_->setDecimals(1);
    line_width_->setSuffix(QStringLiteral(" px"));
    line_width_->setKeyboardTracking(true);
    line_width_->setToolTip(QStringLiteral("Trace line width in pixels"));

    line_style_ = new QComboBox(right);
    line_style_->setObjectName(QStringLiteral("traceLineStyle"));
    line_style_->setToolTip(QStringLiteral("Solid, dashed, dotted, or no connecting line"));
    line_style_->addItem(QStringLiteral("Solid"), static_cast<int>(LineStyle::Solid));
    line_style_->addItem(QStringLiteral("Dashed"), static_cast<int>(LineStyle::Dashed));
    line_style_->addItem(QStringLiteral("Dotted"), static_cast<int>(LineStyle::Dotted));
    line_style_->addItem(QStringLiteral("None"), static_cast<int>(LineStyle::None));

    marker_shape_ = new QComboBox(right);
    marker_shape_->setObjectName(QStringLiteral("traceMarkerShape"));
    marker_shape_->setToolTip(QStringLiteral("Marker drawn at each sample"));
    marker_shape_->addItem(pointMarkerShapeUiName(PointMarkerShape::None),
                           static_cast<int>(PointMarkerShape::None));
    marker_shape_->addItem(pointMarkerShapeUiName(PointMarkerShape::Point),
                           static_cast<int>(PointMarkerShape::Point));
    marker_shape_->addItem(pointMarkerShapeUiName(PointMarkerShape::Circle),
                           static_cast<int>(PointMarkerShape::Circle));
    marker_shape_->addItem(pointMarkerShapeUiName(PointMarkerShape::FilledCircle),
                           static_cast<int>(PointMarkerShape::FilledCircle));
    marker_shape_->addItem(pointMarkerShapeUiName(PointMarkerShape::Square),
                           static_cast<int>(PointMarkerShape::Square));
    marker_shape_->addItem(pointMarkerShapeUiName(PointMarkerShape::Triangle),
                           static_cast<int>(PointMarkerShape::Triangle));
    marker_shape_->addItem(pointMarkerShapeUiName(PointMarkerShape::Cross),
                           static_cast<int>(PointMarkerShape::Cross));
    marker_shape_->addItem(pointMarkerShapeUiName(PointMarkerShape::Diamond),
                           static_cast<int>(PointMarkerShape::Diamond));

    marker_size_ = new DecimalSpinBox(right);
    marker_size_->setObjectName(QStringLiteral("traceMarkerSize"));
    marker_size_->setRange(kTraceMarkerSizeMin, kTraceMarkerSizeMax);
    marker_size_->setSingleStep(0.5);
    marker_size_->setDecimals(1);
    marker_size_->setSuffix(QStringLiteral(" px"));
    marker_size_->setKeyboardTracking(true);
    marker_size_->setToolTip(QStringLiteral("Point marker size in pixels"));

    marker_color_ = new ColorSwatchButton(right);
    marker_color_->setObjectName(QStringLiteral("traceMarkerColor"));
    match_line_ = new QCheckBox(QStringLiteral("Match line color"), right);
    match_line_->setObjectName(QStringLiteral("traceMatchLineColor"));
    match_line_->setToolTip(QStringLiteral("Use the trace line color for point markers"));

    form->addRow(QStringLiteral("Color"), line_color_);
    form->addRow(QString(), hidden_);
    form->addRow(QString(), connected_);
    form->addRow(QStringLiteral("Line Width"), line_width_);
    form->addRow(QStringLiteral("Line Style"), line_style_);
    form->addRow(QStringLiteral("Point Marker"), marker_shape_);
    form->addRow(QStringLiteral("Marker Size"), marker_size_);
    form->addRow(QStringLiteral("Marker Color"), marker_color_);
    form->addRow(QString(), match_line_);

    splitter->addWidget(left);
    splitter->addWidget(right);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 2);
    root->addWidget(splitter);

    auto *scope = new QLabel(QStringLiteral("Trace styles apply to all charts."), this);
    scope->setObjectName(QStringLiteral("traceStyleScopeNote"));
    scope->setWordWrap(true);
    QPalette scope_palette = scope->palette();
    scope_palette.setColor(QPalette::WindowText, scope_palette.color(QPalette::PlaceholderText));
    scope->setPalette(scope_palette);
    root->addWidget(scope);

    auto *buttons = new QDialogButtonBox(this);
    QPushButton *reset = buttons->addButton(QStringLiteral("Reset to Defaults"), QDialogButtonBox::ResetRole);
    QPushButton *apply = buttons->addButton(QStringLiteral("Apply"), QDialogButtonBox::ApplyRole);
    QPushButton *ok = buttons->addButton(QDialogButtonBox::Ok);
    QPushButton *cancel = buttons->addButton(QDialogButtonBox::Cancel);
    apply->setObjectName(QStringLiteral("traceStyleApply"));
    ok->setObjectName(QStringLiteral("traceStyleOk"));
    cancel->setObjectName(QStringLiteral("traceStyleCancel"));
    reset->setObjectName(QStringLiteral("traceStyleReset"));
    apply->setToolTip(QStringLiteral("Apply the current trace styles without closing"));
    ok->setToolTip(QStringLiteral("Apply the current trace styles and close"));
    cancel->setToolTip(QStringLiteral("Revert trace styles and close"));
    reset->setToolTip(QStringLiteral("Restore the default Numeric Solutions trace palette"));
    root->addWidget(buttons);

    connect(trace_list_, &QListWidget::currentRowChanged, this, [this](int) { onTraceSelectionChanged(); });
    connectLiveApply();
    connect(apply, &QPushButton::clicked, this, [this]() {
        applyStyles();
        original_ = current_;
        emit stylesCommitted(current_);
    });
    connect(ok, &QPushButton::clicked, this, [this]() {
        applyStyles();
        original_ = current_;
        emit stylesCommitted(current_);
        accept();
    });
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(reset, &QPushButton::clicked, this, &TraceStyleDialog::resetToDefaults);

    refreshTraceList();
}

void TraceStyleDialog::connectLiveApply()
{
    const auto apply_line_color = [this](const QColor &color) {
        if (match_line_->isChecked()) {
            marker_color_->setColor(color);
        }
        applyStyles();
    };
    connect(line_color_, &ColorSwatchButton::colorChanged, this, apply_line_color);
    connect(line_color_, &ColorSwatchButton::colorPreviewChanged, this, apply_line_color);
    connect(marker_color_, &ColorSwatchButton::colorChanged, this, [this](const QColor &) { applyStyles(); });
    connect(marker_color_, &ColorSwatchButton::colorPreviewChanged, this,
            [this](const QColor &) { applyStyles(); });
    connect(line_width_, &QDoubleSpinBox::valueChanged, this, [this](double) { applyStyles(); });
    connect(marker_size_, &QDoubleSpinBox::valueChanged, this, [this](double) { applyStyles(); });
    connect(line_style_, &QComboBox::currentIndexChanged, this, [this](int) { applyStyles(); });
    connect(marker_shape_, &QComboBox::currentIndexChanged, this, [this](int) { applyStyles(); });
    connect(connected_, &QCheckBox::toggled, this, [this](bool) { applyStyles(); });
    connect(hidden_, &QCheckBox::toggled, this, [this](bool) { applyStyles(); });
    connect(match_line_, &QCheckBox::toggled, this, [this](bool matched) {
        if (matched) {
            marker_color_->setColor(line_color_->color());
        }
        syncMarkerColorEnabled();
        applyStyles();
    });
}

void TraceStyleDialog::syncMarkerColorEnabled()
{
    if (marker_color_ != nullptr && match_line_ != nullptr) {
        marker_color_->setEnabled(!match_line_->isChecked());
    }
}

void TraceStyleDialog::loadEditors(const TraceStyle &style)
{
    line_color_->setColor(style.lineColor);
    hidden_->setChecked(style.hidden);
    connected_->setChecked(style.connected);
    line_width_->setValue(style.lineWidth);
    line_style_->setCurrentIndex(comboIndexForData(line_style_, static_cast<int>(style.lineStyle)));
    marker_shape_->setCurrentIndex(comboIndexForData(marker_shape_, static_cast<int>(style.markerShape)));
    marker_size_->setValue(style.markerSize);
    marker_color_->setColor(style.markerUsesLineColor
                                ? style.lineColor
                                : (style.markerColor.isValid() ? style.markerColor : style.lineColor));
    match_line_->setChecked(style.markerUsesLineColor);
    syncMarkerColorEnabled();
}

TraceStyle TraceStyleDialog::readEditors(const TraceStyle &fallback) const
{
    TraceStyle style = fallback;
    style.lineColor = line_color_->color();
    style.hidden = hidden_->isChecked();
    style.connected = connected_->isChecked();
    style.lineWidth = line_width_->value();
    style.lineStyle = static_cast<LineStyle>(line_style_->currentData().toInt());
    style.markerShape = static_cast<PointMarkerShape>(marker_shape_->currentData().toInt());
    style.markerSize = marker_size_->value();
    style.markerColor = marker_color_->color();
    style.markerUsesLineColor = match_line_->isChecked();
    return sanitizeTraceStyle(style, fallback);
}

void TraceStyleDialog::commitEditorsToCurrent()
{
    setTraceStyleForSlot(current_, selected_slot_,
                         readEditors(traceStyleForSlot(current_, selected_slot_)));
}

void TraceStyleDialog::refreshTraceList()
{
    if (trace_list_ == nullptr) {
        return;
    }
    const bool previous_applying = applying_;
    applying_ = true;
    const TraceStyleSlot keep = selected_slot_;
    trace_list_->clear();
    for (const TraceStyleListEntry &entry : entries_) {
        auto *item = new QListWidgetItem(entry.name, trace_list_);
        item->setData(Qt::UserRole, static_cast<int>(entry.slot));
        item->setIcon(colorSwatchIcon(traceStyleForSlot(current_, entry.slot).lineColor));
    }
    int row = indexOfSlot(keep);
    if (row < 0) {
        row = 0;
        if (!entries_.empty()) {
            selected_slot_ = entries_.front().slot;
        }
    }
    if (trace_list_->count() > 0) {
        trace_list_->setCurrentRow(row);
    }
    applying_ = previous_applying;
}

int TraceStyleDialog::indexOfSlot(TraceStyleSlot slot) const
{
    for (int i = 0; i < static_cast<int>(entries_.size()); ++i) {
        if (entries_[static_cast<std::size_t>(i)].slot == slot) {
            return i;
        }
    }
    return -1;
}

void TraceStyleDialog::onTraceSelectionChanged()
{
    if (applying_ || trace_list_ == nullptr) {
        return;
    }
    const int row = trace_list_->currentRow();
    if (row < 0 || row >= static_cast<int>(entries_.size())) {
        return;
    }
    commitEditorsToCurrent();
    selected_slot_ = entries_[static_cast<std::size_t>(row)].slot;
    const bool previous_applying = applying_;
    applying_ = true;
    loadEditors(traceStyleForSlot(current_, selected_slot_));
    applying_ = previous_applying;
}

void TraceStyleDialog::setTraceEntries(const std::vector<TraceStyleListEntry> &entries)
{
    commitEditorsToCurrent();
    const TraceStyleSlot previous = selected_slot_;
    entries_ = entries.empty() ? globalTraceStyleEntries() : entries;
    refreshTraceList();
    if (selected_slot_ != previous) {
        const bool previous_applying = applying_;
        applying_ = true;
        loadEditors(traceStyleForSlot(current_, selected_slot_));
        applying_ = previous_applying;
    }
}

void TraceStyleDialog::selectSlot(TraceStyleSlot slot)
{
    const int row = indexOfSlot(slot);
    if (row < 0 || trace_list_ == nullptr) {
        return;
    }
    if (trace_list_->currentRow() != row) {
        trace_list_->setCurrentRow(row);
        return;
    }
    selected_slot_ = slot;
    const bool previous_applying = applying_;
    applying_ = true;
    loadEditors(traceStyleForSlot(current_, selected_slot_));
    applying_ = previous_applying;
}

void TraceStyleDialog::syncQuickEdit(TraceStyleSlot slot, TraceQuickEditField field, const TraceStyle &patch)
{
    TraceStyle original_slot = traceStyleForSlot(original_, slot);
    TraceStyle current_slot = traceStyleForSlot(current_, slot);
    applyTraceQuickEdit(original_slot, field, patch);
    applyTraceQuickEdit(current_slot, field, patch);
    setTraceStyleForSlot(original_, slot, original_slot);
    setTraceStyleForSlot(current_, slot, current_slot);
    refreshTraceList();
    if (selected_slot_ == slot) {
        const bool previous_applying = applying_;
        applying_ = true;
        loadEditors(current_slot);
        applying_ = previous_applying;
    }
}

void TraceStyleDialog::setStyles(const TraceStyleSet &styles)
{
    applying_ = true;
    current_ = styles;
    refreshTraceList();
    loadEditors(traceStyleForSlot(current_, selected_slot_));
    applying_ = false;
}

void TraceStyleDialog::setThemeMode(ChartThemeMode theme)
{
    theme_ = theme;
}

void TraceStyleDialog::applyThemeChange(ChartThemeMode theme)
{
    retargetTraceStyleSetColors(original_, theme_, theme);
    retargetTraceStyleSetColors(current_, theme_, theme);
    theme_ = theme;
    setStyles(current_);
}

TraceStyleSet TraceStyleDialog::styles() const
{
    TraceStyleSet styles = current_;
    setTraceStyleForSlot(styles, selected_slot_,
                         readEditors(traceStyleForSlot(current_, selected_slot_)));
    return styles;
}

void TraceStyleDialog::beginEdit()
{
    original_ = styles();
    current_ = original_;
}

void TraceStyleDialog::applyStyles()
{
    if (applying_) {
        return;
    }
    current_ = styles();
    if (trace_list_ != nullptr) {
        const int row = indexOfSlot(selected_slot_);
        if (row >= 0) {
            if (QListWidgetItem *item = trace_list_->item(row)) {
                item->setIcon(colorSwatchIcon(traceStyleForSlot(current_, selected_slot_).lineColor));
            }
        }
    }
    emit stylesApplied(current_);
}

void TraceStyleDialog::resetToDefaults()
{
    setStyles(defaultTraceStyles(theme_));
    applyStyles();
}

void TraceStyleDialog::revertAndReject()
{
    setStyles(original_);
    emit stylesApplied(original_);
}

void TraceStyleDialog::reject()
{
    revertAndReject();
    QDialog::reject();
}

}  // namespace nanovna
