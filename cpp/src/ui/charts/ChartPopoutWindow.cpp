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

#include "ui/charts/ChartPopoutWindow.hpp"

#include "ui/charts/ChartWidget.hpp"

#include <QCloseEvent>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace nanovna {

ChartPopoutPlaceholder::ChartPopoutPlaceholder(int pane_index, QWidget *parent)
    : QWidget(parent)
    , pane_index_(pane_index)
{
    setObjectName(QStringLiteral("chartPopoutPlaceholder%1").arg(pane_index));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->addStretch(1);
    title_label_ = new QLabel(QStringLiteral("Chart popped out"), this);
    title_label_->setObjectName(QStringLiteral("chartPopoutPlaceholderTitle%1").arg(pane_index));
    title_label_->setAlignment(Qt::AlignCenter);
    title_label_->setWordWrap(true);
    layout->addWidget(title_label_);
    dock_button_ = new QPushButton(QStringLiteral("Dock Back"), this);
    dock_button_->setObjectName(QStringLiteral("chartDockBack%1").arg(pane_index));
    dock_button_->setToolTip(QStringLiteral("Return this chart to the main window grid"));
    layout->addWidget(dock_button_, 0, Qt::AlignCenter);
    layout->addStretch(1);
    connect(dock_button_, &QPushButton::clicked, this,
            [this]() { emit dockBackRequested(pane_index_); });
}

void ChartPopoutPlaceholder::setChartTitle(const QString &title)
{
    if (title_label_ != nullptr) {
        title_label_->setText(QStringLiteral("%1 is open in a floating window").arg(title));
    }
}

ChartPopoutWindow::ChartPopoutWindow(int pane_index, QWidget *parent)
    : QWidget(parent, Qt::Window)
    , pane_index_(pane_index)
{
    setObjectName(QStringLiteral("chartPopoutWindow%1").arg(pane_index));
    setAttribute(Qt::WA_QuitOnClose, false);
    setAttribute(Qt::WA_DeleteOnClose, false);
    resize(720, 520);
    layout_ = new QVBoxLayout(this);
    layout_->setContentsMargins(0, 0, 0, 0);
}

void ChartPopoutWindow::setChart(ChartWidget *chart)
{
    if (chart_ == chart) {
        return;
    }
    if (chart_ != nullptr) {
        layout_->removeWidget(chart_);
        chart_->setParent(nullptr);
    }
    chart_ = chart;
    if (chart_ != nullptr) {
        chart_->setParent(this);
        chart_->setPoppedOut(true);
        layout_->addWidget(chart_, 1);
        chart_->show();
        setChartTitle(chart_->chartTitle());
    }
}

ChartWidget *ChartPopoutWindow::takeChart()
{
    ChartWidget *chart = chart_;
    if (chart_ != nullptr) {
        layout_->removeWidget(chart_);
        chart_->setPoppedOut(false);
        chart_->setParent(nullptr);
        chart_ = nullptr;
    }
    return chart;
}

void ChartPopoutWindow::setChartTitle(const QString &title)
{
    setWindowTitle(QStringLiteral("%1 — NanoVNA Saver").arg(title));
}

void ChartPopoutWindow::closeEvent(QCloseEvent *event)
{
    if (!dock_emitted_ && !allow_close_) {
        dock_emitted_ = true;
        emit dockBackRequested(pane_index_);
    }
    event->accept();
}

}  // namespace nanovna
