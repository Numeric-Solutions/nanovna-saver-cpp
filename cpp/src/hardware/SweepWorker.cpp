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

#include "hardware/SweepWorker.h"

#include "core/Calibration.hpp"

#include <QMutexLocker>
#include <QThread>

#include <algorithm>
#include <cmath>
#include <limits>

namespace nanovna {
namespace {

constexpr double kValueMax = 9.5;
constexpr int kRetriesReconnect = 5;
constexpr int kRetriesMax = 10;

Complex averageComplex(const std::vector<Complex> &values)
{
    if (values.empty()) {
        return {};
    }
    Complex sum{};
    for (const Complex &value : values) {
        sum += value;
    }
    return sum / static_cast<double>(values.size());
}

double medianComponent(std::vector<double> values)
{
    if (values.empty()) {
        return 0.0;
    }
    for (const double value : values) {
        if (std::isnan(value)) {
            return std::numeric_limits<double>::quiet_NaN();
        }
    }
    std::sort(values.begin(), values.end());
    const std::size_t n = values.size();
    if ((n % 2U) == 1U) {
        return values[n / 2U];
    }
    return 0.5 * (values[n / 2U - 1U] + values[n / 2U]);
}

}  // namespace

std::vector<std::vector<Complex>> truncateAverages(const std::vector<std::vector<Complex>> &values,
                                                   int count)
{
    if (values.empty()) {
        return values;
    }
    const int keep = static_cast<int>(values.size()) - count;
    if (count < 1 || keep < 1) {
        return values;
    }
    const std::size_t npoints = values.front().size();
    std::vector<std::vector<Complex>> per_freq(npoints);
    for (const auto &row : values) {
        for (std::size_t i = 0; i < npoints && i < row.size(); ++i) {
            per_freq[i].push_back(row[i]);
        }
    }

    std::vector<std::vector<Complex>> kept_per_freq(npoints);
    for (std::size_t i = 0; i < npoints; ++i) {
        const Complex avg = averageComplex(per_freq[i]);
        std::vector<Complex> sorted = per_freq[i];
        std::stable_sort(sorted.begin(), sorted.end(), [avg](const Complex &a, const Complex &b) {
            return std::abs(avg - a) < std::abs(avg - b);
        });
        sorted.resize(static_cast<std::size_t>(keep));
        kept_per_freq[i] = std::move(sorted);
    }

    std::vector<std::vector<Complex>> out(static_cast<std::size_t>(keep),
                                          std::vector<Complex>(npoints));
    for (int r = 0; r < keep; ++r) {
        for (std::size_t i = 0; i < npoints; ++i) {
            out[static_cast<std::size_t>(r)][i] = kept_per_freq[i][static_cast<std::size_t>(r)];
        }
    }
    return out;
}

Complex medianComplex(const std::vector<Complex> &values)
{
    if (values.empty()) {
        return {};
    }
    std::vector<double> re;
    std::vector<double> im;
    re.reserve(values.size());
    im.reserve(values.size());
    for (const Complex &value : values) {
        re.push_back(value.real());
        im.push_back(value.imag());
    }
    return {medianComponent(re), medianComponent(im)};
}

Complex combineSweepSamples(const std::vector<Complex> &values, AverageCombineMode mode,
                            int truncates)
{
    if (values.empty()) {
        return {};
    }
    if (mode == AverageCombineMode::Median) {
        return medianComplex(values);
    }
    if (mode == AverageCombineMode::TrimmedMean) {
        const int averages = static_cast<int>(values.size());
        const int drop = snapTruncateCount(mode, averages, truncates);
        if (drop >= 1 && drop < averages) {
            std::vector<std::vector<Complex>> rows;
            rows.reserve(values.size());
            for (const Complex &value : values) {
                rows.push_back({value});
            }
            const auto kept = truncateAverages(rows, drop);
            std::vector<Complex> kept_values;
            kept_values.reserve(kept.size());
            for (const auto &row : kept) {
                if (!row.empty()) {
                    kept_values.push_back(row.front());
                }
            }
            if (!kept_values.empty()) {
                return averageComplex(kept_values);
            }
        }
    }
    return averageComplex(values);
}

SweepWorker::SweepWorker(QObject *parent)
    : QObject(parent)
{
}

SweepWorker::~SweepWorker()
{
    requestStop();
    waitUntilIdle(5000);
}

void SweepWorker::setVna(VNA *vna)
{
    QMutexLocker lock(&mutex_);
    owned_vna_.reset();
    vna_ = vna;
}

void SweepWorker::setVna(std::shared_ptr<VNA> vna)
{
    QMutexLocker lock(&mutex_);
    owned_vna_ = std::move(vna);
    vna_ = owned_vna_.get();
}

void SweepWorker::setSweepSettings(const SweepSettings &settings)
{
    QMutexLocker lock(&mutex_);
    sweep_ = settings.copy();
}

std::vector<Datapoint> SweepWorker::data11() const
{
    QMutexLocker lock(&mutex_);
    return data11_;
}

std::vector<Datapoint> SweepWorker::data21() const
{
    QMutexLocker lock(&mutex_);
    return data21_;
}

std::vector<Datapoint> SweepWorker::rawData11() const
{
    QMutexLocker lock(&mutex_);
    return raw_data11_;
}

std::vector<Datapoint> SweepWorker::rawData21() const
{
    QMutexLocker lock(&mutex_);
    return raw_data21_;
}

SweepWorker::Snapshot SweepWorker::snapshot() const
{
    QMutexLocker lock(&mutex_);
    Snapshot snap;
    snap.data11 = data11_;
    snap.data21 = data21_;
    snap.raw11 = raw_data11_;
    snap.raw21 = raw_data21_;
    return snap;
}

SweepWorker::Snapshot SweepWorker::completedPassSnapshot() const
{
    QMutexLocker lock(&mutex_);
    if (!has_completed_pass_
        || completed_pass_generation_ != expected_start_generation_.load()) {
        return {};
    }
    return completed_pass_;
}

bool SweepWorker::hasCompletedPass() const
{
    QMutexLocker lock(&mutex_);
    return has_completed_pass_
        && completed_pass_generation_ == expected_start_generation_.load();
}

double SweepWorker::percentage() const
{
    QMutexLocker lock(&mutex_);
    return percentage_;
}

bool SweepWorker::isFrozen() const
{
    return frozen_.load();
}

bool SweepWorker::isPaused() const
{
    return paused_.load();
}

bool SweepWorker::isRunning() const
{
    return running_.load();
}

bool SweepWorker::isBusy() const
{
    return busy_.load();
}

int SweepWorker::startGeneration() const
{
    return expected_start_generation_.load();
}

int SweepWorker::dataGeneration() const
{
    QMutexLocker lock(&mutex_);
    return data_generation_;
}

SweepWorker::State SweepWorker::state() const
{
    return state_.load();
}

void SweepWorker::requestStop()
{
    stop_.store(true);
    paused_.store(false);
    const State current = state_.load();
    if (current == State::Running || current == State::PendingStart) {
        state_.store(State::Stopping);
    }
    QMutexLocker lock(&mutex_);
    pause_cv_.wakeAll();
    idle_cv_.wakeAll();
}

void SweepWorker::setFrozen(bool frozen)
{
    frozen_.store(frozen);
    if (!frozen && pending_update_.exchange(false)) {
        emit sweepUpdated();
    }
}

void SweepWorker::setPaused(bool paused)
{
    paused_.store(paused);
    if (!paused) {
        QMutexLocker lock(&mutex_);
        pause_cv_.wakeAll();
    }
}

void SweepWorker::waitUntilIdle(int timeout_ms)
{
    QMutexLocker lock(&mutex_);
    int waited = 0;
    // Wait on busy_, not running_. finishRun() clears running_ before
    // sweepFinished is emitted so GUI handlers no longer see a live sweep.
    // Destroying the worker at that point would race the emit.
    while (busy_.load() && waited < timeout_ms) {
        idle_cv_.wait(&mutex_, 50);
        waited += 50;
    }
}

void SweepWorker::bindLiveStartGeneration(std::atomic<int> *live_generation)
{
    live_start_generation_.store(live_generation);
}

void SweepWorker::beginStart(int generation)
{
    stop_.store(false);
    expected_start_generation_.store(generation);
    clearCompletedPass();
}

void SweepWorker::emitSweepFinished(bool completed)
{
    emit sweepFinished(expected_start_generation_.load(), completed);
}

void SweepWorker::emitError(const QString &message)
{
    emit errorOccurred(message, expected_start_generation_.load());
}

bool SweepWorker::shouldStop() const
{
    if (stop_.load()) {
        return true;
    }
    // A Stop that lands after the controller's generation check but before
    // startSweep() leaves the worker idle, so requestStop() is never sent.
    // Treat a stale start generation as cancellation so that lost Stop still
    // aborts the sweep.
    const std::atomic<int> *live = live_start_generation_.load();
    return live != nullptr && expected_start_generation_.load() != live->load();
}

bool SweepWorker::interruptibleSleep(int ms)
{
    int remaining = ms;
    while (remaining > 0) {
        if (shouldStop()) {
            return false;
        }
        const int slice = remaining > 20 ? 20 : remaining;
        QThread::msleep(static_cast<unsigned long>(slice));
        remaining -= slice;
    }
    return !shouldStop();
}

void SweepWorker::waitIfPaused()
{
    QMutexLocker lock(&mutex_);
    while (paused_.load() && !shouldStop()) {
        pause_cv_.wait(&mutex_, 50);
    }
}

void SweepWorker::emitProgress(double percent)
{
    {
        QMutexLocker lock(&mutex_);
        percentage_ = percent;
    }
    emit progressChanged(percent);
}

void SweepWorker::emitUpdated()
{
    if (frozen_.load()) {
        pending_update_.store(true);
        return;
    }
    pending_update_.store(false);
    emit sweepUpdated();
}

void SweepWorker::initData(const SweepSettings &sweep)
{
    const auto freqs = sweep.frequencies();
    QMutexLocker lock(&mutex_);
    data11_.assign(freqs.size(), Datapoint{});
    data21_.assign(freqs.size(), Datapoint{});
    raw_data11_.assign(freqs.size(), Datapoint{});
    raw_data21_.assign(freqs.size(), Datapoint{});
    for (std::size_t i = 0; i < freqs.size(); ++i) {
        data11_[i].freq_hz = freqs[i];
        data21_[i].freq_hz = freqs[i];
        raw_data11_[i].freq_hz = freqs[i];
        raw_data21_[i].freq_hz = freqs[i];
    }
    has_completed_pass_ = false;
    completed_pass_ = {};
    completed_pass_generation_ = 0;
    data_generation_ = expected_start_generation_.load();
}

void SweepWorker::clearCompletedPass()
{
    QMutexLocker lock(&mutex_);
    has_completed_pass_ = false;
    completed_pass_ = {};
    completed_pass_generation_ = 0;
}

void SweepWorker::storeCompletedPass()
{
    QMutexLocker lock(&mutex_);
    completed_pass_.data11 = data11_;
    completed_pass_.data21 = data21_;
    completed_pass_.raw11 = raw_data11_;
    completed_pass_.raw21 = raw_data21_;
    completed_pass_generation_ = expected_start_generation_.load();
    has_completed_pass_ = !completed_pass_.raw11.empty();
}

void SweepWorker::restoreCompletedPass()
{
    QMutexLocker lock(&mutex_);
    if (!has_completed_pass_
        || completed_pass_generation_ != expected_start_generation_.load()) {
        return;
    }
    data11_ = completed_pass_.data11;
    data21_ = completed_pass_.data21;
    raw_data11_ = completed_pass_.raw11;
    raw_data21_ = completed_pass_.raw21;
}

void SweepWorker::finishRun()
{
    running_.store(false);
    stop_.store(false);
    state_.store(State::Idle);
}

void SweepWorker::clearBusyAfterEmit()
{
    QMutexLocker lock(&mutex_);
    busy_.store(false);
    idle_cv_.wakeAll();
}

void SweepWorker::startSweep()
{
    {
        QMutexLocker lock(&mutex_);
        busy_.store(true);
    }
    struct BusyGuard {
        SweepWorker *self;
        ~BusyGuard() { self->clearBusyAfterEmit(); }
    } busy_guard{this};

    state_.store(State::PendingStart);
    if (shouldStop()) {
        finishRun();
        emitSweepFinished(false);
        return;
    }

    running_.store(true);
    state_.store(State::Running);
    try {
        VNA *vna = nullptr;
        std::shared_ptr<VNA> owned;
        SweepSettings sweep;
        {
            QMutexLocker lock(&mutex_);
            owned = owned_vna_;
            vna = owned ? owned.get() : vna_;
            sweep = sweep_.copy();
        }
        if (vna == nullptr || !vna->connected()) {
            emitError(QStringLiteral("Attempted to sweep without a connected VNA"));
            finishRun();
            emitSweepFinished(false);
            return;
        }
        if (shouldStop()) {
            finishRun();
            emitSweepFinished(false);
            return;
        }

        initData(sweep);
        emitProgress(0.0);
        completed_full_pass_ = false;
        const bool completed = runLoop(*vna, sweep);

        // A fully measured sweep stays complete even if the device reset
        // after the last segment fails. Report the reset error separately.
        if (completed && sweep.segments() > 1 && vna->connected() && !shouldStop()) {
            try {
                vna->resetSweep(sweep.startHz(), sweep.endHz());
            } catch (const std::exception &ex) {
                emitError(QStringLiteral("ERROR during sweep reset\n\n%1")
                              .arg(QString::fromUtf8(ex.what())));
            }
        }
        if (completed) {
            emitProgress(100.0);
        }
        finishRun();
        emitSweepFinished(completed);
    } catch (const std::exception &ex) {
        emitError(QStringLiteral("ERROR during sweep\n\nStopped\n\n%1")
                      .arg(QString::fromUtf8(ex.what())));
        // A user Stop can surface as a cancel exception. Continuous mode is
        // complete when that cancel lands after at least one full pass.
        // A device error without Stop is never complete.
        bool completed = false;
        {
            QMutexLocker lock(&mutex_);
            completed = shouldStop()
                && sweep_.properties().mode == SweepMode::Continuous
                && completed_full_pass_;
        }
        if (completed) {
            restoreCompletedPass();
        }
        finishRun();
        emitSweepFinished(completed);
    }
}

bool SweepWorker::runLoop(VNA &vna, const SweepSettings &sweep)
{
    const int averages =
        sweep.properties().mode == SweepMode::Average ? sweep.properties().averages : 1;
    const bool continuous = sweep.properties().mode == SweepMode::Continuous;
    completed_full_pass_ = false;
    while (true) {
        for (int i = 0; i < sweep.segments(); ++i) {
            waitIfPaused();
            if (shouldStop()) {
                // Continuous mode ends by Stop. After at least one full pass
                // restore that pass so a mid-pass stop cannot mix two
                // measurements. A stop during the first pass is still partial.
                if (continuous && completed_full_pass_) {
                    restoreCompletedPass();
                    return true;
                }
                return false;
            }
            const auto [start, stop] = sweep.indexRange(i);
            std::vector<std::int64_t> freq;
            std::vector<Complex> values11;
            std::vector<Complex> values21;
            readAveragedSegment(vna, sweep, start, stop, averages, &freq, &values11, &values21);
            if (freq.empty()) {
                if (continuous && completed_full_pass_ && shouldStop()) {
                    restoreCompletedPass();
                    return true;
                }
                return false;
            }
            emitProgress(static_cast<double>(i + 1) * 100.0 / static_cast<double>(sweep.segments()));
            updateData(sweep, freq, values11, values21, i);
        }
        completed_full_pass_ = true;
        storeCompletedPass();
        if (!continuous || shouldStop()) {
            break;
        }
    }
    if (continuous && completed_full_pass_ && shouldStop()) {
        restoreCompletedPass();
    }
    return completed_full_pass_;
}

void SweepWorker::readAveragedSegment(VNA &vna, const SweepSettings &sweep, std::int64_t start_hz,
                                      std::int64_t stop_hz, int averages,
                                      std::vector<std::int64_t> *freq,
                                      std::vector<Complex> *values11,
                                      std::vector<Complex> *values21)
{
    std::vector<std::vector<Complex>> acc11;
    std::vector<std::vector<Complex>> acc21;
    freq->clear();
    const auto expected = static_cast<std::size_t>(sweep.points());

    for (int i = 0; i < averages; ++i) {
        waitIfPaused();
        if (shouldStop()) {
            freq->clear();
            values11->clear();
            values21->clear();
            return;
        }
        int retries = kRetriesReconnect;
        std::vector<Complex> tmp11;
        std::vector<Complex> tmp21;
        std::vector<std::int64_t> tmp_freq;
        while (retries > 0 && tmp11.empty()) {
            if (shouldStop()) {
                freq->clear();
                values11->clear();
                values21->clear();
                return;
            }
            if (retries < kRetriesReconnect) {
                if (!interruptibleSleep(20)) {
                    freq->clear();
                    values11->clear();
                    values21->clear();
                    return;
                }
            }
            --retries;
            readSegment(vna, sweep, start_hz, stop_hz, &tmp_freq, &tmp11, &tmp21);
            if (tmp_freq.size() != expected || tmp11.size() != expected || tmp21.size() != expected) {
                tmp_freq.clear();
                tmp11.clear();
                tmp21.clear();
            }
        }
        if (tmp11.size() != expected) {
            throw HardwareError(QStringLiteral("Invalid data during sweep"));
        }
        *freq = tmp_freq;
        acc11.push_back(std::move(tmp11));
        acc21.push_back(std::move(tmp21));
        emitProgress(percentage()
                     + 100.0 / (static_cast<double>(sweep.segments()) * static_cast<double>(averages)));
        emitUpdated();
    }

    if (acc11.empty() || acc11.front().size() != expected) {
        throw HardwareError(QStringLiteral("Invalid data during sweep"));
    }
    for (const auto &pass : acc11) {
        if (pass.size() != expected) {
            throw HardwareError(QStringLiteral("short averaging pass rejected"));
        }
    }

    const AverageCombineMode combine_mode = sweep.properties().combine_mode;
    const int truncates = sweep.properties().truncates;

    values11->assign(expected, Complex{});
    values21->assign(expected, Complex{});
    for (std::size_t p = 0; p < expected; ++p) {
        std::vector<Complex> col11;
        std::vector<Complex> col21;
        col11.reserve(acc11.size());
        col21.reserve(acc21.size());
        for (std::size_t r = 0; r < acc11.size(); ++r) {
            if (p >= acc11[r].size() || p >= acc21[r].size()) {
                throw HardwareError(QStringLiteral("averaging pass length mismatch"));
            }
            col11.push_back(acc11[r][p]);
            col21.push_back(acc21[r][p]);
        }
        (*values11)[p] = combineSweepSamples(col11, combine_mode, truncates);
        (*values21)[p] = combineSweepSamples(col21, combine_mode, truncates);
    }
}

void SweepWorker::readSegment(VNA &vna, const SweepSettings &sweep, std::int64_t start_hz,
                              std::int64_t stop_hz, std::vector<std::int64_t> *freq,
                              std::vector<Complex> *values11, std::vector<Complex> *values21)
{
    vna.setDatapoints(sweep.points());
    vna.setSweep(start_hz, stop_hz);
    *freq = vna.readFrequencies();
    *values11 = readData(vna, QStringLiteral("data 0"));
    *values21 = readData(vna, QStringLiteral("data 1"));
    if (freq->size() != values11->size() || freq->size() != values21->size()
        || freq->size() != static_cast<std::size_t>(sweep.points())) {
        freq->clear();
        values11->clear();
        values21->clear();
    }
}

std::vector<Complex> SweepWorker::readData(VNA &vna, const QString &channel)
{
    int retries = kRetriesMax;
    while (retries > 0) {
        if (shouldStop()) {
            throw HardwareError(QStringLiteral("sweep cancelled while reading %1").arg(channel));
        }
        --retries;
        try {
            std::vector<Complex> result = vna.readValues(channel);
            if (vna.validateInput()) {
                const bool bad = std::any_of(result.begin(), result.end(), [](const Complex &v) {
                    return std::abs(v) > kValueMax;
                });
                if (bad) {
                    throw HardwareError(QStringLiteral("non-plausible data"));
                }
            }
            return result;
        } catch (const std::exception &) {
            if (shouldStop() || retries == 0) {
                break;
            }
            if (!interruptibleSleep(20)) {
                throw HardwareError(QStringLiteral("sweep cancelled while reading %1").arg(channel));
            }
            try {
                vna.reconnect();
            } catch (const std::exception &) {
            }
        }
    }
    throw HardwareError(QStringLiteral("Failed reading %1 %2 times").arg(channel).arg(kRetriesMax));
}

void SweepWorker::applyCalibration(const SweepSettings &sweep, const std::vector<Datapoint> &raw11,
                                   const std::vector<Datapoint> &raw21,
                                   std::vector<Datapoint> *out11,
                                   std::vector<Datapoint> *out21) const
{
    const auto cal = sweep.calibration();
    *out11 = raw11;
    *out21 = raw21;
    if (cal && cal->is_calculated) {
        if (cal->isValid1Port()) {
            out11->clear();
            for (const Datapoint &dp : raw11) {
                out11->push_back(cal->correct11(dp));
            }
        }
        if (cal->isValid2Port()) {
            out21->clear();
            for (std::size_t i = 0; i < raw21.size(); ++i) {
                out21->push_back(cal->correct21(raw21[i], raw11[i]));
            }
        }
    }
    if (sweep.offsetDelayS() != 0.0) {
        for (Datapoint &dp : *out11) {
            dp = correctDelay(dp, sweep.offsetDelayS(), true);
        }
        for (Datapoint &dp : *out21) {
            dp = correctDelay(dp, sweep.offsetDelayS(), false);
        }
    }
}

void SweepWorker::updateData(const SweepSettings &sweep, const std::vector<std::int64_t> &frequencies,
                             const std::vector<Complex> &values11,
                             const std::vector<Complex> &values21, int index)
{
    const int offset = sweep.points() * index;
    std::vector<Datapoint> raw11;
    std::vector<Datapoint> raw21;
    raw11.reserve(frequencies.size());
    raw21.reserve(frequencies.size());
    for (std::size_t i = 0; i < frequencies.size(); ++i) {
        raw11.push_back(Datapoint{frequencies[i], values11[i].real(), values11[i].imag()});
        raw21.push_back(Datapoint{frequencies[i], values21[i].real(), values21[i].imag()});
    }
    std::vector<Datapoint> cal11;
    std::vector<Datapoint> cal21;
    applyCalibration(sweep, raw11, raw21, &cal11, &cal21);

    {
        QMutexLocker lock(&mutex_);
        for (std::size_t i = 0; i < frequencies.size(); ++i) {
            const auto dst = static_cast<std::size_t>(offset) + i;
            if (dst >= data11_.size()) {
                break;
            }
            data11_[dst] = cal11[i];
            data21_[dst] = cal21[i];
            raw_data11_[dst] = raw11[i];
            raw_data21_[dst] = raw21[i];
        }
    }
    emitUpdated();
}

}  // namespace nanovna
