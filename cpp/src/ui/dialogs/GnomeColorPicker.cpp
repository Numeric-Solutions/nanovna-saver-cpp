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

#include "ui/dialogs/GnomeColorPicker.hpp"

#include "session/SessionSettings.hpp"

#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

namespace nanovna {
namespace {

int colorLuminance(const QColor &color)
{
    return (color.red() * 299 + color.green() * 587 + color.blue() * 114) / 1000;
}

QString contrastText(const QColor &color)
{
    return colorLuminance(color) > 140 ? QStringLiteral("#1b1f24") : QStringLiteral("#f5f7fa");
}

int comboIndexForPalette(const QComboBox *combo, ColorPaletteId palette)
{
    if (combo == nullptr) {
        return 0;
    }
    const int index = combo->findData(static_cast<int>(sanitizeColorPalette(palette)));
    return index >= 0 ? index : 0;
}

class ColorCompareSwatch : public QWidget
{
public:
    explicit ColorCompareSwatch(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("gnomeCompareSwatch"));
        setFixedSize(56, 28);
        setCursor(Qt::PointingHandCursor);
        setToolTip(QStringLiteral("Original | New. Click the left half to restore the original color."));
    }

    void setColors(const QColor &original, const QColor &selected)
    {
        original_ = original;
        selected_ = selected;
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        static_cast<void>(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, false);
        const QColor original = original_.isValid() ? original_ : QColor(0x99, 0xc1, 0xf1);
        const QColor selected = selected_.isValid() ? selected_ : original;
        const int mid = width() / 2;
        painter.fillRect(0, 0, mid, height(), original);
        painter.fillRect(mid, 0, width() - mid, height(), selected);
        painter.setPen(QPen(QColor(0x5e, 0x5c, 0x64), 1));
        painter.drawRect(rect().adjusted(0, 0, -1, -1));
    }

private:
    QColor original_ = QColor(0x99, 0xc1, 0xf1);
    QColor selected_ = QColor(0x99, 0xc1, 0xf1);
};

}  // namespace

GnomeColorPickerDialog::GnomeColorPickerDialog(QColor initial, QWidget *parent)
    : QDialog(parent)
    , original_(initial.isValid() ? initial : QColor(0x99, 0xc1, 0xf1))
    , selected_(original_)
{
    setObjectName(QStringLiteral("gnomeColorPicker"));
    setWindowTitle(QStringLiteral("Colors"));
    auto *root = new QVBoxLayout(this);

    auto *palette_row = new QHBoxLayout();
    auto *palette_label = new QLabel(QStringLiteral("Palette:"), this);
    palette_label->setObjectName(QStringLiteral("gnomePaletteLabel"));
    palette_combo_ = new QComboBox(this);
    palette_combo_->setObjectName(QStringLiteral("gnomePaletteCombo"));
    palette_combo_->setToolTip(QStringLiteral("Choose a 9×5 color palette"));
    for (const ColorPaletteId id : colorPaletteIds()) {
        palette_combo_->addItem(colorPaletteName(id), static_cast<int>(id));
    }
    palette_row->addWidget(palette_label);
    palette_row->addWidget(palette_combo_, 1);
    root->addLayout(palette_row);

    palette_caption_ = new QLabel(this);
    palette_caption_->setObjectName(QStringLiteral("gnomePaletteCaption"));
    root->addWidget(palette_caption_);

    grid_ = new ColorPaletteGridWidget(this);
    root->addWidget(grid_);
    connect(grid_, &ColorPaletteGridWidget::colorClicked, this, &GnomeColorPickerDialog::chooseColor);

    auto *compare_row = new QHBoxLayout();
    compare_row->setSpacing(8);
    auto *original_label = new QLabel(QStringLiteral("Original"), this);
    original_label->setObjectName(QStringLiteral("gnomeOriginalLabel"));
    original_hex_ = new QLabel(this);
    original_hex_->setObjectName(QStringLiteral("gnomeOriginalHex"));
    compare_swatch_ = new ColorCompareSwatch(this);
    compare_swatch_->installEventFilter(this);
    new_hex_ = new QLabel(this);
    new_hex_->setObjectName(QStringLiteral("gnomeNewHex"));
    auto *new_label = new QLabel(QStringLiteral("New"), this);
    new_label->setObjectName(QStringLiteral("gnomeNewLabel"));
    compare_row->addWidget(original_label);
    compare_row->addWidget(original_hex_);
    compare_row->addStretch(1);
    compare_row->addWidget(compare_swatch_);
    compare_row->addStretch(1);
    compare_row->addWidget(new_hex_);
    compare_row->addWidget(new_label);
    root->addLayout(compare_row);

    auto *custom = new QPushButton(QStringLiteral("Custom…"), this);
    custom->setObjectName(QStringLiteral("gnomeCustomColor"));
    custom->setToolTip(QStringLiteral("Pick an arbitrary RGB or HSV color"));
    root->addWidget(custom);
    connect(custom, &QPushButton::clicked, this, &GnomeColorPickerDialog::openCustomDialog);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->setObjectName(QStringLiteral("gnomeColorPickerButtons"));
    if (QPushButton *ok_btn = buttons->button(QDialogButtonBox::Ok)) {
        ok_btn->setObjectName(QStringLiteral("gnomeColorPickerOk"));
        ok_btn->setToolTip(QStringLiteral("Use the selected color"));
    }
    if (QPushButton *cancel_btn = buttons->button(QDialogButtonBox::Cancel)) {
        cancel_btn->setObjectName(QStringLiteral("gnomeColorPickerCancel"));
        cancel_btn->setToolTip(QStringLiteral("Keep the previous color"));
    }
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    QSettings settings;
    applyPalette(loadColorPickerPalette(settings), false);
    connect(palette_combo_, &QComboBox::currentIndexChanged, this, [this](int) {
        if (palette_combo_ == nullptr) {
            return;
        }
        applyPalette(static_cast<ColorPaletteId>(palette_combo_->currentData().toInt()), true);
    });
    refreshCurrentPreview();
}

void GnomeColorPickerDialog::setSelectedColor(const QColor &color)
{
    if (color.isValid()) {
        chooseColor(color);
    }
}

void GnomeColorPickerDialog::setColorPaletteId(ColorPaletteId palette)
{
    applyPalette(palette, true);
}

void GnomeColorPickerDialog::chooseColor(const QColor &color)
{
    if (!color.isValid()) {
        return;
    }
    selected_ = color;
    if (grid_ != nullptr) {
        grid_->setSelectedColor(selected_);
    }
    refreshCurrentPreview();
    emit colorPreviewChanged(selected_);
}

void GnomeColorPickerDialog::restoreOriginalColor()
{
    chooseColor(original_);
}

void GnomeColorPickerDialog::openCustomDialog()
{
    const QColor chosen = QColorDialog::getColor(selected_, this, QStringLiteral("Custom color"));
    if (chosen.isValid()) {
        chooseColor(chosen);
    }
}

void GnomeColorPickerDialog::applyPalette(ColorPaletteId palette, bool persist)
{
    palette_ = sanitizeColorPalette(palette);
    if (palette_combo_ != nullptr) {
        const bool blocked = palette_combo_->blockSignals(true);
        palette_combo_->setCurrentIndex(comboIndexForPalette(palette_combo_, palette_));
        palette_combo_->blockSignals(blocked);
    }
    if (palette_caption_ != nullptr) {
        palette_caption_->setText(QStringLiteral("%1 9×5 palette").arg(colorPaletteName(palette_)));
    }
    if (grid_ != nullptr) {
        grid_->setColorPaletteId(palette_);
        grid_->setSelectedColor(selected_);
    }
    refreshCurrentPreview();
    if (persist) {
        QSettings settings;
        saveColorPickerPalette(settings, palette_);
    }
}

void GnomeColorPickerDialog::refreshCurrentPreview()
{
    if (auto *swatch = static_cast<ColorCompareSwatch *>(compare_swatch_)) {
        swatch->setColors(original_, selected_);
        swatch->setToolTip(QStringLiteral("Original %1 | New %2. Click the left half to restore the original color.")
                               .arg(colorToHex(original_), colorToHex(selected_)));
    }
    if (original_hex_ != nullptr) {
        original_hex_->setText(colorToHex(original_));
    }
    if (new_hex_ != nullptr) {
        new_hex_->setText(colorToHex(selected_));
    }
}

bool GnomeColorPickerDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == compare_swatch_ && event != nullptr && event->type() == QEvent::MouseButtonPress) {
        const auto *mouse = static_cast<const QMouseEvent *>(event);
        if (mouse->button() == Qt::LeftButton
            && mouse->position().x() < static_cast<qreal>(compare_swatch_->width()) / 2.0) {
            restoreOriginalColor();
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}

ColorSwatchButton::ColorSwatchButton(QWidget *parent)
    : QPushButton(parent)
{
    setObjectName(QStringLiteral("colorSwatchButton"));
    setFixedSize(48, 24);
    setToolTip(QStringLiteral("Choose a palette or custom color"));
    connect(this, &QPushButton::clicked, this, &ColorSwatchButton::openPicker);
    refreshAppearance();
}

void ColorSwatchButton::setColor(const QColor &color)
{
    if (!color.isValid()) {
        return;
    }
    color_ = color;
    refreshAppearance();
}

void ColorSwatchButton::openPicker()
{
    const QColor original = color_;
    QWidget *host = window() != nullptr ? window() : parentWidget();
    QPointer<ColorSwatchButton> self(this);
    auto *dialog = new GnomeColorPickerDialog(color_, host);
    QPointer<GnomeColorPickerDialog> picker(dialog);
    connect(dialog, &GnomeColorPickerDialog::colorPreviewChanged, dialog, [self](const QColor &color) {
        if (self.isNull()) {
            return;
        }
        self->setColor(color);
        emit self->colorPreviewChanged(self->color_);
    });
    const int result = dialog->exec();
    if (self.isNull()) {
        if (!picker.isNull()) {
            delete picker.data();
        }
        return;
    }
    if (picker.isNull()) {
        self->setColor(original);
        emit self->colorPreviewChanged(self->color_);
        return;
    }
    if (result == QDialog::Accepted) {
        self->setColor(picker->selectedColor());
        emit self->colorChanged(self->color_);
        delete picker.data();
        return;
    }
    self->setColor(original);
    emit self->colorPreviewChanged(self->color_);
    delete picker.data();
}

void ColorSwatchButton::refreshAppearance()
{
    setText(colorToHex(color_));
    setStyleSheet(QStringLiteral("QPushButton { background-color: %1; color: %2; border: 1px solid #5e5c64; }")
                      .arg(colorToHex(color_), contrastText(color_)));
}

}  // namespace nanovna
