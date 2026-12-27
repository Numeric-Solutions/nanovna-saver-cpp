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

#include <QDialog>
#include <QString>
#include <QUrl>

class QLabel;
class QShowEvent;

namespace nanovna {

class AboutDialog : public QDialog
{
    Q_OBJECT

public:
    explicit AboutDialog(QWidget *parent = nullptr);

    [[nodiscard]] static QUrl repositoryUrl();
    [[nodiscard]] static QUrl userGuideUrl();
    [[nodiscard]] QString aboutHtml() const;
    [[nodiscard]] QLabel *bodyLabel() const noexcept { return body_; }

protected:
    void showEvent(QShowEvent *event) override;

private:
    void fitToContents();

    QLabel *body_ = nullptr;
};

}  // namespace nanovna
