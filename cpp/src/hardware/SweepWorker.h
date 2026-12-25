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

#include "core/RFTools.hpp"
#include "hardware/SweepSettings.h"
#include "hardware/VNA.h"

#include <QMutex>
#include <QObject>
#include <QWaitCondition>
#include <atomic>
#include <memory>
#include <vector>

namespace nanovna {

class SweepWorker : public QObject
{
    Q_OBJECT

public:
    explicit SweepWorker(QObject *parent = nullptr);
    ~SweepWorker() override;

    void setVna(VNA *vna);
    void setSweepSettings(const SweepSettings &settings);

    [[nodiscard]] std::vector<Datapoint> data11() const;
    [[nodiscard]] std::vector<Datapoint> data21() const;
    [[nodiscard]] std::vector<Datapoint> rawData11() const;
    [[nodiscard]] std::vector<Datapoint> rawData21() const;
    [[nodiscard]] double percentage() const;
    [[nodiscard]] bool isFrozen() const;
    [[nodiscard]] bool isPaused() const;
    [[nodiscard]] bool isRunning() const;

public slots:
    void startSweep();
    void requestStop();
    void setFrozen(bool frozen);
    void setPaused(bool paused);

signals:
    void progressChanged(double percent);
    void sweepUpdated();
    void sweepFinished();
    void errorOccurred(const QString &message);

private:
    void runLoop();
    void initData();
    void waitIfPaused();
    [[nodiscard]] bool shouldStop() const;
    void readAveragedSegment(std::int64_t start_hz, std::int64_t stop_hz, int averages,
                             std::vector<std::int64_t> *freq, std::vector<Complex> *values11,
                             std::vector<Complex> *values21);
    void readSegment(std::int64_t start_hz, std::int64_t stop_hz, std::vector<std::int64_t> *freq,
                     std::vector<Complex> *values11, std::vector<Complex> *values21);
    [[nodiscard]] std::vector<Complex> readData(const QString &channel);
    void updateData(const std::vector<std::int64_t> &frequencies, const std::vector<Complex> &values11,
                    const std::vector<Complex> &values21, int index);
    void applyCalibration(const std::vector<Datapoint> &raw11, const std::vector<Datapoint> &raw21,
                          std::vector<Datapoint> *out11, std::vector<Datapoint> *out21) const;
    void emitProgress(double percent);
    void emitUpdated();

    VNA *vna_ = nullptr;
    SweepSettings sweep_{};
    std::vector<Datapoint> data11_;
    std::vector<Datapoint> data21_;
    std::vector<Datapoint> raw_data11_;
    std::vector<Datapoint> raw_data21_;
    double percentage_ = 0.0;

    std::atomic<bool> stop_{false};
    std::atomic<bool> frozen_{false};
    std::atomic<bool> paused_{false};
    std::atomic<bool> running_{false};

    mutable QMutex mutex_;
    QWaitCondition pause_cv_;
};

[[nodiscard]] std::vector<std::vector<Complex>> truncateAverages(
    const std::vector<std::vector<Complex>> &values, int count);

}  // namespace nanovna
