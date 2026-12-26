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

AboutDialog::AboutDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("About NanoVNA-Saver C++"));
    setModal(true);
    resize(520, 360);

    auto *layout = new QVBoxLayout(this);
    auto *title = new QLabel(QStringLiteral("<h2>NanoVNA-Saver C++</h2>"), this);
    layout->addWidget(title);

    const QString h5xp = isIgorH5xpSupported()
        ? QStringLiteral("Igor Pro HDF5 (.h5xp) export is enabled.")
        : QStringLiteral("Igor Pro HDF5 (.h5xp) export is not compiled in.");

    auto *body = new QLabel(this);
    body->setWordWrap(true);
    body->setTextInteractionFlags(Qt::TextSelectableByMouse);
    body->setText(
        QStringLiteral("Version %1\n"
                       "License: %2\n"
                       "Qt runtime: %3\n\n"
                       "Copyright (C) 2019, 2020 Rune B. Broberg\n"
                       "Copyright (C) 2020ff NanoVNA-Saver Authors\n\n"
                       "This program is free software: you can redistribute it and/or modify "
                       "it under the terms of the GNU General Public License as published by "
                       "the Free Software Foundation, either version 3 of the License, or "
                       "(at your option) any later version.\n\n"
                       "TDR uses PocketFFT, licensed BSD-3-Clause "
                       "(Copyright Max-Planck-Society).\n\n"
                       "%4")
            .arg(coreVersion(), coreLicense(), QString::fromLatin1(qVersion()), h5xp));
    layout->addWidget(body, 1);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    layout->addWidget(buttons);
}

}  // namespace nanovna
