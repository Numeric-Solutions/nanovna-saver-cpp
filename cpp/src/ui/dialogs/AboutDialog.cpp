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

#include "ui/dialogs/AboutDialog.hpp"

#include "core/Export.hpp"
#include "core/version.hpp"

#include <QDialogButtonBox>
#include <QLabel>
#include <QVBoxLayout>
#include <QtGlobal>

namespace nanovna {

QUrl AboutDialog::repositoryUrl()
{
    return QUrl(QStringLiteral("https://github.com/Numeric-Solutions/nanovna-saver-cpp"));
}

QUrl AboutDialog::userGuideUrl()
{
    return QUrl(QStringLiteral(
        "https://github.com/Numeric-Solutions/nanovna-saver-cpp/blob/main/docs/USER_GUIDE.md"));
}

AboutDialog::AboutDialog(QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("aboutDialog"));
    setWindowTitle(QStringLiteral("About NanoVNA Saver"));
    setModal(true);
    resize(560, 480);

    auto *layout = new QVBoxLayout(this);
    auto *title = new QLabel(QStringLiteral("<h2>NanoVNA Saver (C++20 / Qt 6.12)</h2>"), this);
    title->setObjectName(QStringLiteral("aboutTitle"));
    title->setTextFormat(Qt::RichText);
    layout->addWidget(title);

    const QString h5xp = isIgorH5xpSupported()
        ? QStringLiteral("Igor Pro HDF5 (.h5xp) export is enabled.")
        : QStringLiteral("Igor Pro HDF5 (.h5xp) export is not compiled in.");

    body_ = new QLabel(this);
    body_->setObjectName(QStringLiteral("aboutBody"));
    body_->setWordWrap(true);
    body_->setTextFormat(Qt::RichText);
    body_->setOpenExternalLinks(true);
    body_->setTextInteractionFlags(Qt::TextBrowserInteraction);
    body_->setText(
        QStringLiteral(
            "<p>Numeric Solutions fork of NanoVNA-Saver.<br>"
            "Version %1<br>"
            "License: %2<br>"
            "Qt runtime: %3</p>"
            "<p>Native C++20 / Qt 6.12 desktop application with GPU-accelerated "
            "Qt Canvas Painter charts. No Python runtime is required.</p>"
            "<p><b>Highlights</b></p>"
            "<ul>"
            "<li>Supported VNAs: NanoVNA / NanoVNA-H4 (V1 ASCII), NanoVNA-V2 / "
            "NanoRFE VNA6000 (V2 binary), LiteVNA 64 / LiteVNA 67, plus ReplayVNA "
            "offline mode. LibreVNA is out of scope.</li>"
            "<li>Signal overlays and an independent Right Y-axis</li>"
            "<li>SAS JMP-style 3-zone axis drag</li>"
            "<li>Igor-style Trace Style and Axis Settings dialogs</li>"
            "<li>Igor Pro .itx and .h5xp export, plus Touchstone, CSV, and PNG</li>"
            "</ul>"
            "<p>Copyright (C) 2019, 2020 Rune B. Broberg<br>"
            "Copyright (C) 2020ff NanoVNA-Saver Authors</p>"
            "<p>This program is free software: you can redistribute it and/or modify "
            "it under the terms of the GNU General Public License as published by "
            "the Free Software Foundation, either version 3 of the License, or "
            "(at your option) any later version.</p>"
            "<p>Upstream project: "
            "<a href=\"https://github.com/NanoVNA-Saver/nanovna-saver\">"
            "NanoVNA-Saver/nanovna-saver</a></p>"
            "<p>TDR uses PocketFFT, licensed BSD-3-Clause "
            "(Copyright Max-Planck-Society).</p>"
            "<p>%4</p>"
            "<p><a href=\"%5\">GitHub repository</a><br>"
            "<a href=\"%6\">User Guide</a></p>")
            .arg(coreVersion(), coreLicense(), QString::fromLatin1(qVersion()), h5xp,
                 repositoryUrl().toString(), userGuideUrl().toString()));
    layout->addWidget(body_, 1);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    layout->addWidget(buttons);
}

QString AboutDialog::aboutHtml() const
{
    return body_ != nullptr ? body_->text() : QString();
}

}  // namespace nanovna
