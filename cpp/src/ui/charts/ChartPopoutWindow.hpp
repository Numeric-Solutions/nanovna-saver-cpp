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

#include <QWidget>

class QCloseEvent;
class QLabel;
class QPushButton;
class QVBoxLayout;

namespace nanovna {

class ChartWidget;

class ChartPopoutPlaceholder : public QWidget
{
    Q_OBJECT

public:
    explicit ChartPopoutPlaceholder(int pane_index, QWidget *parent = nullptr);

    void setChartTitle(const QString &title);
    [[nodiscard]] int paneIndex() const noexcept { return pane_index_; }

signals:
    void dockBackRequested(int pane_index);

private:
    int pane_index_ = 0;
    QLabel *title_label_ = nullptr;
    QPushButton *dock_button_ = nullptr;
};

class ChartPopoutWindow : public QWidget
{
    Q_OBJECT

public:
    explicit ChartPopoutWindow(int pane_index, QWidget *parent = nullptr);

    void setChart(ChartWidget *chart);
    ChartWidget *takeChart();
    [[nodiscard]] ChartWidget *chart() const noexcept { return chart_; }
    void setChartTitle(const QString &title);
    [[nodiscard]] int paneIndex() const noexcept { return pane_index_; }
    void setAllowClose(bool allow) noexcept { allow_close_ = allow; }

signals:
    void dockBackRequested(int pane_index);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    int pane_index_ = 0;
    ChartWidget *chart_ = nullptr;
    QVBoxLayout *layout_ = nullptr;
    bool allow_close_ = false;
    bool dock_emitted_ = false;
};

}  // namespace nanovna
