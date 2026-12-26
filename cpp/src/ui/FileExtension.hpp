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

#include <QString>

class QWidget;

namespace nanovna {

// Append `ext` when `path` does not already end with that suffix.
// The check is case-insensitive, so "foo.CSV" stays "foo.CSV" for ".csv".
// An empty path is returned unchanged. `ext` may include or omit the leading dot.
[[nodiscard]] QString ensureFileExtension(QString path, QString ext);

// Apply ensureFileExtension() to a save-dialog path. If appending the suffix
// produces a different path that already exists, ask before overwriting.
// Returns an empty string when the dialog path is empty or the user declines.
[[nodiscard]] QString resolveSaveFilePath(QWidget *parent, QString dialog_path, QString ext,
                                          const QString &dialog_title);

}  // namespace nanovna
