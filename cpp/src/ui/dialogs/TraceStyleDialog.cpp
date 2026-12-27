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
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

namespace nanovna {

TraceStyleDialog::TraceStyleDialog(TraceStyleSet styles, ChartThemeMode theme, QWidget *parent)
    : QDialog(parent)
    , theme_(theme)
    , original_(styles)
    , current_(styles)
{
    setObjectName(QStringLiteral("traceStyleDialog"));
    setWindowTitle(QStringLiteral("Trace Style"));
    auto *root = new QVBoxLayout(this);
    tabs_ = new QTabWidget(this);
    tabs_->setObjectName(QStringLiteral("traceStyleTabs"));
    tabs_->addTab(buildTracePage(&primary_, QStringLiteral("primary")), QStringLiteral("Primary Trace"));
    tabs_->addTab(buildTracePage(&reference_, QStringLiteral("reference")),
                  QStringLiteral("Reference Trace"));
    tabs_->addTab(buildTracePage(&overlay_, QStringLiteral("overlay")),
                  QStringLiteral("Overlay / Secondary Trace"));
    root->addWidget(tabs_);

    auto *buttons = new QDialogButtonBox(this);
    QPushButton *apply = buttons->addButton(QStringLiteral("Apply"), QDialogButtonBox::ApplyRole);
    QPushButton *ok = buttons->addButton(QDialogButtonBox::Ok);
    QPushButton *cancel = buttons->addButton(QDialogButtonBox::Cancel);
    QPushButton *reset = buttons->addButton(QStringLiteral("Reset to Defaults"), QDialogButtonBox::ResetRole);
    apply->setObjectName(QStringLiteral("traceStyleApply"));
    ok->setObjectName(QStringLiteral("traceStyleOk"));
    cancel->setObjectName(QStringLiteral("traceStyleCancel"));
    reset->setObjectName(QStringLiteral("traceStyleReset"));
    apply->setToolTip(QStringLiteral("Apply the current trace styles without closing"));
    ok->setToolTip(QStringLiteral("Apply the current trace styles and close"));
    cancel->setToolTip(QStringLiteral("Revert trace styles and close"));
    reset->setToolTip(QStringLiteral("Restore the default Numeric Solutions trace palette"));
    root->addWidget(buttons);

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

    setStyles(styles);
}

QWidget *TraceStyleDialog::buildTracePage(TraceEditors *editors, const QString &prefix)
{
    auto *page = new QWidget(this);
    auto *form = new QFormLayout(page);

    editors->line_color = new ColorSwatchButton(page);
    editors->line_color->setObjectName(prefix + QStringLiteral("LineColor"));
    editors->line_width = new QDoubleSpinBox(page);
    editors->line_width->setObjectName(prefix + QStringLiteral("LineWidth"));
    editors->line_width->setRange(kTraceLineWidthMin, kTraceLineWidthMax);
    editors->line_width->setSingleStep(0.1);
    editors->line_width->setDecimals(1);
    editors->line_width->setSuffix(QStringLiteral(" px"));
    editors->line_width->setToolTip(QStringLiteral("Trace line width in pixels"));
    editors->line_style = new QComboBox(page);
    editors->line_style->setObjectName(prefix + QStringLiteral("LineStyle"));
    editors->line_style->setToolTip(QStringLiteral("Solid, dashed, dotted, or no connecting line"));
    editors->line_style->addItem(QStringLiteral("Solid"), static_cast<int>(LineStyle::Solid));
    editors->line_style->addItem(QStringLiteral("Dashed"), static_cast<int>(LineStyle::Dashed));
    editors->line_style->addItem(QStringLiteral("Dotted"), static_cast<int>(LineStyle::Dotted));
    editors->line_style->addItem(QStringLiteral("None"), static_cast<int>(LineStyle::None));
    editors->connected = new QCheckBox(QStringLiteral("Connect points"), page);
    editors->connected->setObjectName(prefix + QStringLiteral("Connected"));
    editors->connected->setToolTip(QStringLiteral("Draw a line between samples, or points only when unchecked"));
    editors->marker_shape = new QComboBox(page);
    editors->marker_shape->setObjectName(prefix + QStringLiteral("MarkerShape"));
    editors->marker_shape->setToolTip(QStringLiteral("Marker drawn at each sample"));
    editors->marker_shape->addItem(QStringLiteral("None"), static_cast<int>(PointMarkerShape::None));
    editors->marker_shape->addItem(QStringLiteral("Circle"), static_cast<int>(PointMarkerShape::Circle));
    editors->marker_shape->addItem(QStringLiteral("Square"), static_cast<int>(PointMarkerShape::Square));
    editors->marker_shape->addItem(QStringLiteral("Triangle"), static_cast<int>(PointMarkerShape::Triangle));
    editors->marker_shape->addItem(QStringLiteral("Cross"), static_cast<int>(PointMarkerShape::Cross));
    editors->marker_shape->addItem(QStringLiteral("Diamond"), static_cast<int>(PointMarkerShape::Diamond));
    editors->marker_size = new QDoubleSpinBox(page);
    editors->marker_size->setObjectName(prefix + QStringLiteral("MarkerSize"));
    editors->marker_size->setRange(kTraceMarkerSizeMin, kTraceMarkerSizeMax);
    editors->marker_size->setSingleStep(0.5);
    editors->marker_size->setDecimals(1);
    editors->marker_size->setSuffix(QStringLiteral(" px"));
    editors->marker_size->setToolTip(QStringLiteral("Point marker size in pixels"));
    editors->marker_color = new ColorSwatchButton(page);
    editors->marker_color->setObjectName(prefix + QStringLiteral("MarkerColor"));
    editors->match_line = new QCheckBox(QStringLiteral("Match line color"), page);
    editors->match_line->setObjectName(prefix + QStringLiteral("MatchLineColor"));
    editors->match_line->setToolTip(QStringLiteral("Use the trace line color for point markers"));

    form->addRow(QStringLiteral("Line color"), editors->line_color);
    form->addRow(QStringLiteral("Line width"), editors->line_width);
    form->addRow(QStringLiteral("Line style"), editors->line_style);
    form->addRow(QString(), editors->connected);
    form->addRow(QStringLiteral("Marker shape"), editors->marker_shape);
    form->addRow(QStringLiteral("Marker size"), editors->marker_size);
    form->addRow(QStringLiteral("Marker color"), editors->marker_color);
    form->addRow(QString(), editors->match_line);

    connectLiveApply(*editors);
    return page;
}

void TraceStyleDialog::connectLiveApply(TraceEditors &editors)
{
    connect(editors.line_color, &ColorSwatchButton::colorChanged, this, [this, &editors](const QColor &color) {
        if (editors.match_line->isChecked()) {
            editors.marker_color->setColor(color);
        }
        applyStyles();
    });
    connect(editors.marker_color, &ColorSwatchButton::colorChanged, this, [this](const QColor &) {
        applyStyles();
    });
    connect(editors.line_width, &QDoubleSpinBox::valueChanged, this, [this](double) { applyStyles(); });
    connect(editors.marker_size, &QDoubleSpinBox::valueChanged, this, [this](double) { applyStyles(); });
    connect(editors.line_style, &QComboBox::currentIndexChanged, this, [this](int) { applyStyles(); });
    connect(editors.marker_shape, &QComboBox::currentIndexChanged, this, [this](int) { applyStyles(); });
    connect(editors.connected, &QCheckBox::toggled, this, [this](bool) { applyStyles(); });
    connect(editors.match_line, &QCheckBox::toggled, this, [this, &editors](bool matched) {
        if (matched) {
            editors.marker_color->setColor(editors.line_color->color());
        }
        syncMarkerColorEnabled(editors);
        applyStyles();
    });
}

void TraceStyleDialog::syncMarkerColorEnabled(TraceEditors &editors)
{
    if (editors.marker_color != nullptr && editors.match_line != nullptr) {
        editors.marker_color->setEnabled(!editors.match_line->isChecked());
    }
}

void TraceStyleDialog::loadEditors(TraceEditors &editors, const TraceStyle &style)
{
    editors.line_color->setColor(style.lineColor);
    editors.line_width->setValue(style.lineWidth);
    editors.line_style->setCurrentIndex(static_cast<int>(style.lineStyle));
    editors.connected->setChecked(style.connected);
    editors.marker_shape->setCurrentIndex(static_cast<int>(style.markerShape));
    editors.marker_size->setValue(style.markerSize);
    editors.marker_color->setColor(style.markerUsesLineColor
                                       ? style.lineColor
                                       : (style.markerColor.isValid() ? style.markerColor : style.lineColor));
    editors.match_line->setChecked(style.markerUsesLineColor);
    syncMarkerColorEnabled(editors);
}

TraceStyle TraceStyleDialog::readEditors(const TraceEditors &editors, const TraceStyle &fallback) const
{
    TraceStyle style = fallback;
    style.lineColor = editors.line_color->color();
    style.lineWidth = editors.line_width->value();
    style.lineStyle = static_cast<LineStyle>(editors.line_style->currentData().toInt());
    style.connected = editors.connected->isChecked();
    style.markerShape = static_cast<PointMarkerShape>(editors.marker_shape->currentData().toInt());
    style.markerSize = editors.marker_size->value();
    style.markerColor = editors.marker_color->color();
    style.markerUsesLineColor = editors.match_line->isChecked();
    return sanitizeTraceStyle(style, fallback);
}

void TraceStyleDialog::setStyles(const TraceStyleSet &styles)
{
    applying_ = true;
    current_ = styles;
    loadEditors(primary_, styles.primary);
    loadEditors(reference_, styles.reference);
    loadEditors(overlay_, styles.overlay);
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
    TraceStyleSet styles;
    styles.primary = readEditors(primary_, current_.primary);
    styles.reference = readEditors(reference_, current_.reference);
    styles.overlay = readEditors(overlay_, current_.overlay);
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
