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

#include "ui/FileExtension.hpp"

#include <QFileInfo>
#include <QMessageBox>
#include <QWidget>

namespace nanovna {

QString ensureFileExtension(QString path, QString ext)
{
    if (path.isEmpty()) {
        return path;
    }
    if (ext.startsWith(QLatin1Char('.'))) {
        ext.remove(0, 1);
    }
    if (ext.isEmpty()) {
        return path;
    }
    const QString dotted = QLatin1Char('.') + ext;
    if (path.endsWith(dotted, Qt::CaseInsensitive)) {
        return path;
    }
    path += dotted;
    return path;
}

QString resolveSaveFilePath(QWidget *parent, QString dialog_path, QString ext,
                            const QString &dialog_title)
{
    if (dialog_path.isEmpty()) {
        return {};
    }
    const QString final_path = ensureFileExtension(dialog_path, std::move(ext));
    if (final_path != dialog_path && QFileInfo::exists(final_path)) {
        const auto answer = QMessageBox::question(
            parent, dialog_title,
            QStringLiteral("%1 already exists. Overwrite?").arg(final_path),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            return {};
        }
    }
    return final_path;
}

}  // namespace nanovna
