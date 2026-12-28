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

#include "ui/dialogs/MarkerStyleDialog.hpp"

#include "ui/dialogs/GnomeColorPicker.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QIcon>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSplitter>
#include <QVBoxLayout>

#include <cmath>

namespace nanovna {
namespace {

QIcon colorSwatchIcon(const QColor &color)
{
    QPixmap pixmap(12, 12);
    pixmap.fill(color.isValid() ? color : QColor(0xf8, 0xe4, 0x5c));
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

QPixmap previewPixmap(const ChartMarker &marker)
{
    QPixmap pixmap(96, 72);
    pixmap.fill(QColor(0x1b, 0x1f, 0x24));
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const double size = clampFrequencyMarkerSize(marker.size);
    const double half = size * 0.5;
    const QPointF c(48.0, 40.0);
    painter.setPen(QPen(marker.color, 2.0));
    painter.setBrush(marker.color);
    switch (marker.shape) {
    case MarkerShape::Triangle: {
        const QPointF pts[] = {QPointF(c.x(), c.y() + half), QPointF(c.x() - half, c.y() - half),
                               QPointF(c.x() + half, c.y() - half)};
        painter.drawPolygon(pts, 3);
        break;
    }
    case MarkerShape::InvertedTriangle: {
        const QPointF pts[] = {QPointF(c.x(), c.y() - half), QPointF(c.x() - half, c.y() + half),
                               QPointF(c.x() + half, c.y() + half)};
        painter.drawPolygon(pts, 3);
        break;
    }
    case MarkerShape::Circle:
        painter.drawEllipse(c, half, half);
        break;
    case MarkerShape::Square:
        painter.drawRect(QRectF(c.x() - half, c.y() - half, size, size));
        break;
    case MarkerShape::Diamond: {
        const QPointF pts[] = {QPointF(c.x(), c.y() - half), QPointF(c.x() + half, c.y()),
                               QPointF(c.x(), c.y() + half), QPointF(c.x() - half, c.y())};
        painter.drawPolygon(pts, 4);
        break;
    }
    case MarkerShape::Cross:
        painter.drawLine(QPointF(c.x() - half, c.y()), QPointF(c.x() + half, c.y()));
        painter.drawLine(QPointF(c.x(), c.y() - half), QPointF(c.x(), c.y() + half));
        break;
    }
    painter.setPen(QColor(0xf5, 0xf7, 0xfa));
    painter.drawText(QRectF(0.0, 4.0, 96.0, 16.0), Qt::AlignCenter, marker.name);
    return pixmap;
}

}  // namespace

MarkerStyleDialog::MarkerStyleDialog(std::vector<ChartMarker> markers, ChartThemeMode theme, QWidget *parent)
    : QDialog(parent)
    , theme_(theme)
    , trace_styles_(defaultTraceStyles(theme))
    , original_(std::move(markers))
    , current_(original_)
{
    setObjectName(QStringLiteral("markerStyleDialog"));
    setWindowTitle(QStringLiteral("Marker Style"));
    setMinimumSize(520, 360);
    buildUi();
    setMarkers(current_);
}

void MarkerStyleDialog::buildUi()
{
    auto *root = new QVBoxLayout(this);
    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setObjectName(QStringLiteral("markerStyleSplitter"));

    auto *left = new QGroupBox(QStringLiteral("Markers"), splitter);
    auto *left_layout = new QVBoxLayout(left);
    marker_list_ = new QListWidget(left);
    marker_list_->setObjectName(QStringLiteral("markerStyleList"));
    marker_list_->setToolTip(QStringLiteral("Select a frequency marker to edit its appearance"));
    left_layout->addWidget(marker_list_);

    auto *right = new QGroupBox(QStringLiteral("Properties"), splitter);
    auto *form = new QFormLayout(right);
    color_ = new ColorSwatchButton(right);
    color_->setObjectName(QStringLiteral("markerStyleColor"));
    color_->setToolTip(QStringLiteral("Frequency marker color"));
    match_line_ = new QCheckBox(QStringLiteral("Match line color"), right);
    match_line_->setObjectName(QStringLiteral("markerMatchLineColor"));
    match_line_->setToolTip(QStringLiteral("Use the attached trace color for this frequency marker"));
    shape_ = new QComboBox(right);
    shape_->setObjectName(QStringLiteral("markerStyleShape"));
    shape_->setToolTip(QStringLiteral("Frequency marker shape"));
    shape_->addItem(QStringLiteral("Triangle"), static_cast<int>(MarkerShape::Triangle));
    shape_->addItem(QStringLiteral("Inverted Triangle"), static_cast<int>(MarkerShape::InvertedTriangle));
    shape_->addItem(QStringLiteral("Circle"), static_cast<int>(MarkerShape::Circle));
    shape_->addItem(QStringLiteral("Square"), static_cast<int>(MarkerShape::Square));
    shape_->addItem(QStringLiteral("Diamond"), static_cast<int>(MarkerShape::Diamond));
    shape_->addItem(QStringLiteral("Cross"), static_cast<int>(MarkerShape::Cross));
    size_ = new QDoubleSpinBox(right);
    size_->setObjectName(QStringLiteral("markerStyleSize"));
    size_->setRange(kFrequencyMarkerSizeMin, kFrequencyMarkerSizeMax);
    size_->setSingleStep(0.5);
    size_->setDecimals(1);
    size_->setSuffix(QStringLiteral(" px"));
    size_->setToolTip(QStringLiteral("Frequency marker size in pixels"));
    preview_ = new QLabel(right);
    preview_->setObjectName(QStringLiteral("markerStylePreview"));
    preview_->setFixedSize(96, 72);
    preview_->setToolTip(QStringLiteral("Live preview of the selected marker"));
    form->addRow(QStringLiteral("Color"), color_);
    form->addRow(QString(), match_line_);
    form->addRow(QStringLiteral("Shape"), shape_);
    form->addRow(QStringLiteral("Size"), size_);
    form->addRow(QStringLiteral("Preview"), preview_);

    splitter->addWidget(left);
    splitter->addWidget(right);
    splitter->setStretchFactor(1, 1);
    root->addWidget(splitter);

    auto *buttons = new QDialogButtonBox(this);
    QPushButton *reset = buttons->addButton(QStringLiteral("Reset to Defaults"), QDialogButtonBox::ResetRole);
    QPushButton *apply = buttons->addButton(QStringLiteral("Apply"), QDialogButtonBox::ApplyRole);
    QPushButton *ok = buttons->addButton(QDialogButtonBox::Ok);
    QPushButton *cancel = buttons->addButton(QDialogButtonBox::Cancel);
    apply->setObjectName(QStringLiteral("markerStyleApply"));
    ok->setObjectName(QStringLiteral("markerStyleOk"));
    cancel->setObjectName(QStringLiteral("markerStyleCancel"));
    reset->setObjectName(QStringLiteral("markerStyleReset"));
    apply->setToolTip(QStringLiteral("Apply the current marker styles without closing"));
    ok->setToolTip(QStringLiteral("Apply the current marker styles and close"));
    cancel->setToolTip(QStringLiteral("Revert marker styles and close"));
    reset->setToolTip(QStringLiteral("Restore the default marker colors, shapes, sizes, and Match line color"));
    root->addWidget(buttons);

    connect(marker_list_, &QListWidget::currentRowChanged, this, [this](int) { onMarkerSelectionChanged(); });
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
    connect(reset, &QPushButton::clicked, this, &MarkerStyleDialog::resetToDefaults);
}

void MarkerStyleDialog::connectLiveApply()
{
    connect(color_, &ColorSwatchButton::colorChanged, this, [this](const QColor &) { applyStyles(); });
    connect(color_, &ColorSwatchButton::colorPreviewChanged, this, [this](const QColor &) { applyStyles(); });
    connect(shape_, &QComboBox::currentIndexChanged, this, [this](int) { applyStyles(); });
    connect(size_, &QDoubleSpinBox::valueChanged, this, [this](double) { applyStyles(); });
    connect(match_line_, &QCheckBox::toggled, this, [this](bool matched) {
        if (applying_) {
            return;
        }
        const int index = selectedIndex();
        if (index >= 0) {
            const ChartMarker &marker = current_[static_cast<std::size_t>(index)];
            color_->setColor(matched ? matchedColorFor(marker) : marker.color);
        }
        syncMatchLineColorEnabled();
        applyStyles();
    });
}

void MarkerStyleDialog::syncMatchLineColorEnabled()
{
    if (color_ != nullptr && match_line_ != nullptr) {
        color_->setEnabled(!match_line_->isChecked());
    }
}

QColor MarkerStyleDialog::matchedColorFor(const ChartMarker &marker) const
{
    for (std::size_t i = 0; i < current_.size(); ++i) {
        if (current_[i].id == marker.id && i < matched_colors_.size() && matched_colors_[i].isValid()) {
            return matched_colors_[i];
        }
    }
    return matchedMarkerTraceColor(trace_styles_, marker.trace_slot);
}

QColor MarkerStyleDialog::displayedMarkerColor(const ChartMarker &marker) const
{
    if (marker.match_line_color) {
        return matchedColorFor(marker);
    }
    return marker.color;
}

int MarkerStyleDialog::selectedIndex() const
{
    for (std::size_t i = 0; i < current_.size(); ++i) {
        if (current_[i].id == selected_id_) {
            return static_cast<int>(i);
        }
    }
    return current_.empty() ? -1 : 0;
}

void MarkerStyleDialog::refreshMarkerList()
{
    applying_ = true;
    marker_list_->clear();
    int selected_row = 0;
    for (std::size_t i = 0; i < current_.size(); ++i) {
        auto *item =
            new QListWidgetItem(colorSwatchIcon(displayedMarkerColor(current_[i])), current_[i].name, marker_list_);
        item->setData(Qt::UserRole, current_[i].id);
        if (current_[i].id == selected_id_) {
            selected_row = static_cast<int>(i);
        }
    }
    if (!current_.empty()) {
        marker_list_->setCurrentRow(selected_row);
        selected_id_ = current_[static_cast<std::size_t>(selected_row)].id;
    }
    applying_ = false;
}

void MarkerStyleDialog::onMarkerSelectionChanged()
{
    if (applying_ || marker_list_ == nullptr) {
        return;
    }
    commitEditorsToCurrent();
    const QListWidgetItem *item = marker_list_->currentItem();
    if (item == nullptr) {
        return;
    }
    selected_id_ = item->data(Qt::UserRole).toInt();
    const int index = selectedIndex();
    if (index >= 0) {
        loadEditors(current_[static_cast<std::size_t>(index)]);
        refreshPreview();
    }
}

void MarkerStyleDialog::loadEditors(const ChartMarker &marker)
{
    applying_ = true;
    match_line_->setChecked(marker.match_line_color);
    color_->setColor(displayedMarkerColor(marker));
    syncMatchLineColorEnabled();
    shape_->setCurrentIndex(comboIndexForData(shape_, static_cast<int>(marker.shape)));
    size_->setValue(marker.size);
    applying_ = false;
}

void MarkerStyleDialog::commitEditorsToCurrent()
{
    const int index = selectedIndex();
    if (index < 0) {
        return;
    }
    ChartMarker &marker = current_[static_cast<std::size_t>(index)];
    MarkerVisualStyle style = marker.visualStyle();
    style.matchLineColor = match_line_->isChecked();
    if (!style.matchLineColor) {
        style.color = color_->color();
        style.colorCustomized = style.color.rgb()
            != defaultFrequencyMarkerColor(theme_, index).rgb();
    }
    style.shape = static_cast<MarkerShape>(shape_->currentData().toInt());
    style.size = size_->value();
    marker.applyVisualStyle(style);
}

void MarkerStyleDialog::refreshPreview()
{
    const int index = selectedIndex();
    if (preview_ == nullptr || index < 0) {
        return;
    }
    ChartMarker preview = current_[static_cast<std::size_t>(index)];
    preview.color = displayedMarkerColor(preview);
    preview_->setPixmap(previewPixmap(preview));
}

void MarkerStyleDialog::setMarkers(const std::vector<ChartMarker> &markers)
{
    current_ = markers;
    if (selected_id_ <= 0 && !current_.empty()) {
        selected_id_ = current_.front().id;
    }
    refreshMarkerList();
    const int index = selectedIndex();
    if (index >= 0) {
        loadEditors(current_[static_cast<std::size_t>(index)]);
        refreshPreview();
    }
}

bool MarkerStyleDialog::markerListMatchesCurrent() const
{
    if (marker_list_ == nullptr || marker_list_->count() != static_cast<int>(current_.size())) {
        return false;
    }
    for (int i = 0; i < marker_list_->count(); ++i) {
        const QListWidgetItem *item = marker_list_->item(i);
        const ChartMarker &marker = current_[static_cast<std::size_t>(i)];
        if (item == nullptr || item->data(Qt::UserRole).toInt() != marker.id || item->text() != marker.name) {
            return false;
        }
    }
    return true;
}

bool MarkerStyleDialog::editorsMatch(const ChartMarker &marker) const
{
    if (color_ == nullptr || shape_ == nullptr || size_ == nullptr || match_line_ == nullptr) {
        return false;
    }
    const auto shape = static_cast<MarkerShape>(shape_->currentData().toInt());
    return color_->color().rgb() == displayedMarkerColor(marker).rgb() && shape == marker.shape
        && match_line_->isChecked() == marker.match_line_color
        && std::abs(size_->value() - marker.size) < 1e-9;
}

bool MarkerStyleDialog::sizeEditorHasFocus() const
{
    if (size_ == nullptr) {
        return false;
    }
    if (size_->hasFocus()) {
        return true;
    }
    const QWidget *focus = QApplication::focusWidget();
    return focus != nullptr && (focus == size_ || size_->isAncestorOf(focus));
}

void MarkerStyleDialog::syncLiveMarkers(const std::vector<ChartMarker> &markers)
{
    const auto find_id = [](const std::vector<ChartMarker> &list, int id) -> const ChartMarker * {
        for (const ChartMarker &marker : list) {
            if (marker.id == id) {
                return &marker;
            }
        }
        return nullptr;
    };
    std::vector<ChartMarker> next_current;
    std::vector<ChartMarker> next_original;
    next_current.reserve(markers.size());
    next_original.reserve(markers.size());
    for (const ChartMarker &live : markers) {
        if (const ChartMarker *existing = find_id(current_, live.id)) {
            ChartMarker kept = *existing;
            kept.freq_hz = live.freq_hz;
            kept.visible = live.visible;
            kept.name = live.name;
            kept.trace_slot = live.trace_slot;
            next_current.push_back(kept);
        } else {
            next_current.push_back(live);
        }
        if (const ChartMarker *existing = find_id(original_, live.id)) {
            ChartMarker kept = *existing;
            kept.freq_hz = live.freq_hz;
            kept.visible = live.visible;
            kept.name = live.name;
            kept.trace_slot = live.trace_slot;
            next_original.push_back(kept);
        } else {
            next_original.push_back(live);
        }
    }
    current_ = std::move(next_current);
    original_ = std::move(next_original);
    const int previous_selected = selected_id_;
    if (find_id(current_, selected_id_) == nullptr) {
        selected_id_ = current_.empty() ? 0 : current_.front().id;
    }
    const bool selection_changed = selected_id_ != previous_selected;
    if (!markerListMatchesCurrent()) {
        refreshMarkerList();
    }
    const int index = selectedIndex();
    if (index < 0) {
        return;
    }
    const ChartMarker &marker = current_[static_cast<std::size_t>(index)];
    const bool style_differs = !editorsMatch(marker);
    if (selection_changed || (style_differs && !sizeEditorHasFocus())) {
        loadEditors(marker);
        refreshMarkerList();
        refreshPreview();
        return;
    }
    if (!sizeEditorHasFocus()) {
        refreshMarkerList();
        refreshPreview();
    }
}

void MarkerStyleDialog::setTraceStyles(const TraceStyleSet &styles)
{
    trace_styles_ = styles;
    const int index = selectedIndex();
    if (index >= 0) {
        const ChartMarker &marker = current_[static_cast<std::size_t>(index)];
        if (marker.match_line_color && match_line_ != nullptr && match_line_->isChecked()) {
            const bool previous_applying = applying_;
            applying_ = true;
            color_->setColor(displayedMarkerColor(marker));
            applying_ = previous_applying;
        }
    }
    refreshMarkerList();
    refreshPreview();
}

void MarkerStyleDialog::setMatchedMarkerColors(const std::vector<QColor> &colors)
{
    matched_colors_ = colors;
    const int index = selectedIndex();
    if (index >= 0) {
        const ChartMarker &marker = current_[static_cast<std::size_t>(index)];
        if (marker.match_line_color && match_line_ != nullptr && match_line_->isChecked()) {
            const bool previous_applying = applying_;
            applying_ = true;
            color_->setColor(displayedMarkerColor(marker));
            applying_ = previous_applying;
        }
    }
    refreshMarkerList();
    refreshPreview();
}

void MarkerStyleDialog::setThemeMode(ChartThemeMode theme)
{
    theme_ = theme;
}

void MarkerStyleDialog::applyThemeChange(ChartThemeMode theme)
{
    for (std::size_t i = 0; i < original_.size(); ++i) {
        MarkerVisualStyle style = original_[i].visualStyle();
        retargetMarkerVisualStyleColors(style, static_cast<int>(i), theme_, theme);
        original_[i].applyVisualStyle(style);
    }
    for (std::size_t i = 0; i < current_.size(); ++i) {
        MarkerVisualStyle style = current_[i].visualStyle();
        retargetMarkerVisualStyleColors(style, static_cast<int>(i), theme_, theme);
        current_[i].applyVisualStyle(style);
    }
    theme_ = theme;
    setMarkers(current_);
}

std::vector<ChartMarker> MarkerStyleDialog::markers() const
{
    return current_;
}

void MarkerStyleDialog::beginEdit()
{
    original_ = current_;
}

void MarkerStyleDialog::applyStyles()
{
    if (applying_) {
        return;
    }
    commitEditorsToCurrent();
    refreshMarkerList();
    refreshPreview();
    emit stylesApplied(current_);
}

void MarkerStyleDialog::resetToDefaults()
{
    for (std::size_t i = 0; i < current_.size(); ++i) {
        current_[i].applyVisualStyle(defaultMarkerVisualStyle(theme_, static_cast<int>(i)));
    }
    setMarkers(current_);
    applyStyles();
}

void MarkerStyleDialog::revertAndReject()
{
    current_ = original_;
    setMarkers(current_);
    emit stylesApplied(original_);
}

void MarkerStyleDialog::reject()
{
    revertAndReject();
    QDialog::reject();
}

}  // namespace nanovna
