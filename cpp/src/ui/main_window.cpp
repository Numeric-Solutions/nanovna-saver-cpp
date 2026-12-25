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

#include "ui/main_window.hpp"

#include "core/Touchstone.hpp"
#include "core/version.hpp"
#include "hardware/ReplayVNA.h"
#include "hardware/SweepSettings.h"
#include "hardware/SweepWorker.h"
#include "ui/charts/ChartWidget.hpp"
#include "ui/charts/GroupDelayChart.hpp"
#include "ui/charts/LogMagChart.hpp"
#include "ui/charts/PhaseChart.hpp"
#include "ui/charts/SWRChart.hpp"
#include "ui/charts/SmithChart.hpp"
#include "ui/charts/TDRChart.hpp"

#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMetaObject>
#include <QPushButton>
#include <QStatusBar>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

namespace nanovna {

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("NanoVNA-Saver C++ (Phase 3)"));
    resize(1280, 860);
    buildUi();
    startReplaySweep();
    statusBar()->showMessage(
        QStringLiteral("%1  |  %2").arg(coreVersion(), coreLicense()));
}

MainWindow::~MainWindow()
{
    stopReplaySweep();
}

void MainWindow::buildUi()
{
    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);

    auto *toolbar = new QHBoxLayout();
    freeze_button_ = new QPushButton(QStringLiteral("Freeze"), central);
    freeze_button_->setCheckable(true);
    pause_button_ = new QPushButton(QStringLiteral("Pause"), central);
    pause_button_->setCheckable(true);
    auto *reset = new QPushButton(QStringLiteral("Reset zoom"), central);
    auto *units = new QPushButton(QStringLiteral("Toggle units"), central);
    auto *reference = new QPushButton(QStringLiteral("Capture reference"), central);
    hover_label_ = new QLabel(QStringLiteral("Hover a chart for live readout"), central);
    hover_label_->setMinimumWidth(280);
    toolbar->addWidget(freeze_button_);
    toolbar->addWidget(pause_button_);
    toolbar->addWidget(reset);
    toolbar->addWidget(units);
    toolbar->addWidget(reference);
    toolbar->addWidget(hover_label_, 1);
    root->addLayout(toolbar);

    auto *grid_host = new QWidget(central);
    grid_ = new QGridLayout(grid_host);
    grid_->setContentsMargins(0, 0, 0, 0);
    const ChartKind defaults[4] = {ChartKind::Smith, ChartKind::LogMagS11, ChartKind::Swr,
                                   ChartKind::Tdr};
    for (int i = 0; i < 4; ++i) {
        auto *cell = new QWidget(grid_host);
        auto *cell_layout = new QVBoxLayout(cell);
        cell_layout->setContentsMargins(4, 4, 4, 4);
        panes_[static_cast<std::size_t>(i)].kind = new QComboBox(cell);
        for (int k = 0; k <= static_cast<int>(ChartKind::Tdr); ++k) {
            const auto kind = static_cast<ChartKind>(k);
            panes_[static_cast<std::size_t>(i)].kind->addItem(chartKindName(kind), k);
        }
        panes_[static_cast<std::size_t>(i)].kind->setCurrentIndex(static_cast<int>(defaults[i]));
        cell_layout->addWidget(panes_[static_cast<std::size_t>(i)].kind);
        panes_[static_cast<std::size_t>(i)].chart = makeChart(defaults[i], cell);
        cell_layout->addWidget(panes_[static_cast<std::size_t>(i)].chart, 1);
        grid_->addWidget(cell, i / 2, i % 2);
        connect(panes_[static_cast<std::size_t>(i)].kind, &QComboBox::currentIndexChanged, this,
                [this, i](int index) { replacePaneChart(i, static_cast<ChartKind>(index)); });
        connect(panes_[static_cast<std::size_t>(i)].chart, &ChartWidget::hoverChanged, hover_label_,
                &QLabel::setText);
    }
    root->addWidget(grid_host, 1);
    setCentralWidget(central);

    connect(freeze_button_, &QPushButton::toggled, this, [this](bool checked) {
        if (worker_ != nullptr) {
            worker_->setFrozen(checked);
        }
        statusBar()->showMessage(checked ? QStringLiteral("Sweep frozen")
                                         : QStringLiteral("Sweep live"));
    });
    connect(pause_button_, &QPushButton::toggled, this, [this](bool checked) {
        if (worker_ != nullptr) {
            worker_->setPaused(checked);
        }
        statusBar()->showMessage(checked ? QStringLiteral("Sweep paused")
                                         : QStringLiteral("Sweep running"));
    });
    connect(reset, &QPushButton::clicked, this, &MainWindow::resetAllZoom);
    connect(units, &QPushButton::clicked, this, &MainWindow::toggleAllUnits);
    connect(reference, &QPushButton::clicked, this, [this]() {
        reference_s11_ = live_s11_;
        reference_s21_ = live_s21_;
        applySweepToCharts();
    });
}

ChartWidget *MainWindow::makeChart(ChartKind kind, QWidget *parent)
{
    ChartWidget *chart = nullptr;
    switch (kind) {
    case ChartKind::Smith: {
        auto *smith = new SmithChart(parent);
        smith->markers().addMarker(0, QColor(0xff, 0x70, 0x43), QStringLiteral("M1"));
        chart = smith;
        break;
    }
    case ChartKind::LogMagS11:
    case ChartKind::LogMagS21:
        chart = new LogMagChart(parent);
        break;
    case ChartKind::Swr:
        chart = new SWRChart(parent);
        break;
    case ChartKind::PhaseS11:
    case ChartKind::PhaseS21:
        chart = new PhaseChart(parent);
        break;
    case ChartKind::GroupDelayS11:
    case ChartKind::GroupDelayS21: {
        auto *delay = new GroupDelayChart(parent);
        delay->setReflective(kind == ChartKind::GroupDelayS11);
        chart = delay;
        break;
    }
    case ChartKind::Tdr:
        chart = new TDRChart(parent);
        break;
    }
    if (chart != nullptr) {
        chart->markers().addMarker(0, QColor(0xff, 0x70, 0x43), QStringLiteral("M1"));
        connect(chart, &ChartWidget::hoverChanged, hover_label_, &QLabel::setText);
    }
    return chart;
}

void MainWindow::replacePaneChart(int index, ChartKind kind)
{
    if (index < 0 || index > 3) {
        return;
    }
    Pane &pane = panes_[static_cast<std::size_t>(index)];
    QWidget *cell = pane.kind != nullptr ? pane.kind->parentWidget() : nullptr;
    if (cell == nullptr) {
        return;
    }
    auto *layout = qobject_cast<QVBoxLayout *>(cell->layout());
    if (layout == nullptr) {
        return;
    }
    if (pane.chart != nullptr) {
        layout->removeWidget(pane.chart);
        pane.chart->deleteLater();
        pane.chart = nullptr;
    }
    pane.chart = makeChart(kind, cell);
    layout->addWidget(pane.chart, 1);
    applySharedUnits(pane.chart, kind);
    feedChart(pane.chart, kind);
}

void MainWindow::feedChart(ChartWidget *chart, ChartKind kind)
{
    if (chart == nullptr) {
        return;
    }
    const bool use_s21 = kind == ChartKind::LogMagS21 || kind == ChartKind::PhaseS21
        || kind == ChartKind::GroupDelayS21;
    chart->setLiveData(use_s21 ? live_s21_ : live_s11_);
    chart->setReferenceData(use_s21 ? reference_s21_ : reference_s11_);
    if (!live_s11_.empty()) {
        const std::int64_t mid =
            live_s11_[live_s11_.size() / 2].freq_hz;
        if (!chart->markers().markers().empty()) {
            chart->markers().setFrequency(chart->markers().markers().front().id, mid);
        }
    }
    chart->update();
}

void MainWindow::applySweepToCharts()
{
    for (int i = 0; i < 4; ++i) {
        const auto kind = static_cast<ChartKind>(panes_[static_cast<std::size_t>(i)].kind->currentIndex());
        feedChart(panes_[static_cast<std::size_t>(i)].chart, kind);
    }
}

void MainWindow::resetAllZoom()
{
    for (Pane &pane : panes_) {
        if (pane.chart != nullptr) {
            pane.chart->resetZoom();
        }
    }
}

void MainWindow::applySharedUnits(ChartWidget *chart, ChartKind kind)
{
    if (chart == nullptr || !linear_units_) {
        return;
    }
    if (kind == ChartKind::LogMagS11 || kind == ChartKind::LogMagS21) {
        if (auto *logmag = dynamic_cast<LogMagChart *>(chart)) {
            logmag->setUnit(LogMagUnit::Linear);
        }
    }
}

void MainWindow::toggleAllUnits()
{
    linear_units_ = !linear_units_;
    for (Pane &pane : panes_) {
        if (pane.chart != nullptr) {
            pane.chart->toggleUnits();
        }
    }
}

QString MainWindow::findSampleTouchstone() const
{
#ifdef NANOVNA_SAMPLE_S2P
    const QString compiled = QString::fromUtf8(NANOVNA_SAMPLE_S2P);
    if (QFileInfo::exists(compiled)) {
        return compiled;
    }
#endif
    const QStringList candidates = {
        QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(
            QStringLiteral("../../tests/data/valid.s2p")),
        QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(
            QStringLiteral("../tests/data/valid.s2p")),
        QStringLiteral("tests/data/valid.s2p"),
    };
    for (const QString &path : candidates) {
        if (QFileInfo::exists(path)) {
            return path;
        }
    }
    return {};
}

void MainWindow::startReplaySweep()
{
    ReplayOptions options;
    options.delay_ms = 40;
    replay_ = std::make_shared<ReplayVNA>(options);
    const QString sample = findSampleTouchstone();
    std::int64_t start_hz = 1000000;
    std::int64_t stop_hz = 900000000;
    if (!sample.isEmpty()) {
        try {
            replay_->loadTouchstone(sample);
            start_hz = replay_->sweepMinFreqHz();
            stop_hz = replay_->sweepMaxFreqHz();
            Touchstone probe(sample);
            probe.load();
            start_hz = probe.minFreq();
            stop_hz = probe.maxFreq();
        } catch (const std::exception &) {
            replay_->setSynthetic(Complex{0.25, -0.15}, Complex{0.7, 0.05});
        }
    }

    SweepSettings settings(start_hz, stop_hz, 101, 1);
    SweepProperties properties;
    properties.mode = SweepMode::Continuous;
    settings.setMode(SweepMode::Continuous);

    sweep_thread_ = new QThread(this);
    worker_ = new SweepWorker();
    worker_->moveToThread(sweep_thread_);
    worker_->setVna(replay_);
    worker_->setSweepSettings(settings);
    connect(sweep_thread_, &QThread::started, worker_, &SweepWorker::startSweep);
    refresh_timer_ = new QTimer(this);
    refresh_timer_->setInterval(50);
    connect(refresh_timer_, &QTimer::timeout, this, [this]() {
        if (!sweep_dirty_ || worker_ == nullptr) {
            return;
        }
        sweep_dirty_ = false;
        live_s11_ = worker_->data11();
        live_s21_ = worker_->data21();
        applySweepToCharts();
    });
    refresh_timer_->start();
    connect(worker_, &SweepWorker::sweepUpdated, this, [this]() { sweep_dirty_ = true; });
    connect(worker_, &SweepWorker::errorOccurred, this, [this](const QString &message) {
        statusBar()->showMessage(message);
    });
    sweep_thread_->start();
}

void MainWindow::stopReplaySweep()
{
    if (worker_ != nullptr) {
        worker_->requestStop();
        worker_->waitUntilIdle(3000);
    }
    if (sweep_thread_ != nullptr) {
        sweep_thread_->quit();
        sweep_thread_->wait(3000);
    }
    delete worker_;
    worker_ = nullptr;
}

}  // namespace nanovna
