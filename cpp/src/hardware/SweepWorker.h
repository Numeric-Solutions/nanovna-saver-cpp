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

// SweepWorker lives on a dedicated QThread. startSweep() runs on that thread.
// requestStop(), setPaused(), and setFrozen() are thread-safe direct methods
// and must not be queued behind a running sweep. Connect Qt signals with
// Qt::DirectConnection if those signals originate on the GUI thread.
class SweepWorker : public QObject
{
    Q_OBJECT

public:
    enum class State {
        Idle,
        PendingStart,
        Running,
        Stopping,
    };

    explicit SweepWorker(QObject *parent = nullptr);
    ~SweepWorker() override;

    void setVna(VNA *vna);
    void setVna(std::shared_ptr<VNA> vna);
    void setSweepSettings(const SweepSettings &settings);

    struct Snapshot {
        std::vector<Datapoint> data11;
        std::vector<Datapoint> data21;
        std::vector<Datapoint> raw11;
        std::vector<Datapoint> raw21;
    };

    [[nodiscard]] std::vector<Datapoint> data11() const;
    [[nodiscard]] std::vector<Datapoint> data21() const;
    [[nodiscard]] std::vector<Datapoint> rawData11() const;
    [[nodiscard]] std::vector<Datapoint> rawData21() const;
    [[nodiscard]] Snapshot snapshot() const;
    // Last fully measured Continuous pass for the current start generation.
    // Empty when this start has not yet finished a full pass.
    [[nodiscard]] Snapshot completedPassSnapshot() const;
    [[nodiscard]] bool hasCompletedPass() const;
    [[nodiscard]] double percentage() const;
    [[nodiscard]] bool isFrozen() const;
    [[nodiscard]] bool isPaused() const;
    [[nodiscard]] bool isRunning() const;
    // True from the start of startSweep() until sweepFinished has been emitted.
    // isRunning() can already be false while this is still true.
    [[nodiscard]] bool isBusy() const;
    [[nodiscard]] State state() const;
    [[nodiscard]] int startGeneration() const;
    // Generation recorded by initData() for the buffers currently held.
    // A start that fails before measuring leaves the previous generation.
    [[nodiscard]] int dataGeneration() const;

    // Thread-safe direct control. Safe to call from the GUI thread while
    // startSweep() is running.
    void requestStop();
    void setFrozen(bool frozen);
    void setPaused(bool paused);
    void waitUntilIdle(int timeout_ms = 5000);

    // Optional start-generation handshake with VnaController. When bound,
    // shouldStop() is true if the live generation no longer matches the
    // generation captured for this start. That closes the window where Stop
    // arrives after the controller has decided the worker is still idle.
    void bindLiveStartGeneration(std::atomic<int> *live_generation);
    // Worker thread only. Records this start's generation and clears a leftover
    // stop_ from a previous cancel. Safe because a real Stop has already
    // advanced the live generation, so shouldStop() still sees the cancel.
    void beginStart(int generation);

public slots:
    void startSweep();

signals:
    void progressChanged(double percent);
    void sweepUpdated();
    // completed is true only when every requested segment finished without a
    // cancel or error. Continuous mode reports completed after at least one
    // full pass, including a stop that lands between passes.
    void sweepFinished(int start_generation, bool completed);
    void errorOccurred(const QString &message, int start_generation);

private:
    // Returns true when the requested sweep finished without cancel or error.
    [[nodiscard]] bool runLoop(VNA &vna, const SweepSettings &sweep);
    void initData(const SweepSettings &sweep);
    void clearCompletedPass();
    void storeCompletedPass();
    void restoreCompletedPass();
    void waitIfPaused();
    [[nodiscard]] bool shouldStop() const;
    [[nodiscard]] bool interruptibleSleep(int ms);
    void readAveragedSegment(VNA &vna, const SweepSettings &sweep, std::int64_t start_hz,
                             std::int64_t stop_hz, int averages, std::vector<std::int64_t> *freq,
                             std::vector<Complex> *values11, std::vector<Complex> *values21);
    void readSegment(VNA &vna, const SweepSettings &sweep, std::int64_t start_hz,
                     std::int64_t stop_hz, std::vector<std::int64_t> *freq,
                     std::vector<Complex> *values11, std::vector<Complex> *values21);
    [[nodiscard]] std::vector<Complex> readData(VNA &vna, const QString &channel);
    void updateData(const SweepSettings &sweep, const std::vector<std::int64_t> &frequencies,
                    const std::vector<Complex> &values11, const std::vector<Complex> &values21,
                    int index);
    void applyCalibration(const SweepSettings &sweep, const std::vector<Datapoint> &raw11,
                          const std::vector<Datapoint> &raw21, std::vector<Datapoint> *out11,
                          std::vector<Datapoint> *out21) const;
    void emitProgress(double percent);
    void emitUpdated();
    void emitSweepFinished(bool completed);
    void emitError(const QString &message);
    void finishRun();
    void clearBusyAfterEmit();

    VNA *vna_ = nullptr;
    std::shared_ptr<VNA> owned_vna_;
    SweepSettings sweep_{};
    std::vector<Datapoint> data11_;
    std::vector<Datapoint> data21_;
    std::vector<Datapoint> raw_data11_;
    std::vector<Datapoint> raw_data21_;
    Snapshot completed_pass_{};
    int completed_pass_generation_ = 0;
    int data_generation_ = 0;
    bool has_completed_pass_ = false;
    double percentage_ = 0.0;

    std::atomic<bool> stop_{false};
    std::atomic<bool> frozen_{false};
    std::atomic<bool> paused_{false};
    std::atomic<bool> running_{false};
    std::atomic<bool> busy_{false};
    std::atomic<bool> pending_update_{false};
    std::atomic<State> state_{State::Idle};
    std::atomic<std::atomic<int> *> live_start_generation_{nullptr};
    std::atomic<int> expected_start_generation_{0};
    bool completed_full_pass_ = false;

    mutable QMutex mutex_;
    QWaitCondition pause_cv_;
    QWaitCondition idle_cv_;
};

[[nodiscard]] std::vector<std::vector<Complex>> truncateAverages(
    const std::vector<std::vector<Complex>> &values, int count);
[[nodiscard]] Complex medianComplex(const std::vector<Complex> &values);
[[nodiscard]] Complex combineSweepSamples(const std::vector<Complex> &values,
                                          AverageCombineMode mode, int truncates);

}  // namespace nanovna
