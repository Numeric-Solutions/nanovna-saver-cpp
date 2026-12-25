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
#include <numeric>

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
    // Match SweepWorker.py: drop the samples farthest from the per-frequency mean.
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

SweepWorker::SweepWorker(QObject *parent)
    : QObject(parent)
{
}

SweepWorker::~SweepWorker()
{
    requestStop();
}

void SweepWorker::setVna(VNA *vna)
{
    QMutexLocker lock(&mutex_);
    vna_ = vna;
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

void SweepWorker::requestStop()
{
    stop_.store(true);
    paused_.store(false);
    pause_cv_.wakeAll();
}

void SweepWorker::setFrozen(bool frozen)
{
    frozen_.store(frozen);
}

void SweepWorker::setPaused(bool paused)
{
    paused_.store(paused);
    if (!paused) {
        pause_cv_.wakeAll();
    }
}

bool SweepWorker::shouldStop() const
{
    return stop_.load();
}

void SweepWorker::waitIfPaused()
{
    QMutexLocker lock(&mutex_);
    while (paused_.load() && !stop_.load()) {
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
    if (!frozen_.load()) {
        emit sweepUpdated();
    }
}

void SweepWorker::initData()
{
    const auto freqs = sweep_.frequencies();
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
}

void SweepWorker::startSweep()
{
    stop_.store(false);
    running_.store(true);
    try {
        VNA *vna = nullptr;
        SweepSettings sweep;
        {
            QMutexLocker lock(&mutex_);
            vna = vna_;
            sweep = sweep_.copy();
        }
        if (vna == nullptr || !vna->connected()) {
            running_.store(false);
            emit errorOccurred(QStringLiteral("Attempted to sweep without a connected VNA"));
            emit sweepFinished();
            return;
        }

        {
            QMutexLocker lock(&mutex_);
            sweep_ = sweep;
            initData();
        }
        emitProgress(0.0);
        runLoop();

        if (sweep.segments() > 1 && vna->connected() && !shouldStop()) {
            vna->resetSweep(sweep.startHz(), sweep.endHz());
        }
        emitProgress(100.0);
        emit sweepFinished();
    } catch (const std::exception &ex) {
        emit errorOccurred(QStringLiteral("ERROR during sweep\n\nStopped\n\n%1")
                               .arg(QString::fromUtf8(ex.what())));
        emit sweepFinished();
    }
    running_.store(false);
}

void SweepWorker::runLoop()
{
    const int averages =
        sweep_.properties().mode == SweepMode::Average ? sweep_.properties().averages : 1;
    while (true) {
        for (int i = 0; i < sweep_.segments(); ++i) {
            waitIfPaused();
            if (shouldStop()) {
                return;
            }
            const auto [start, stop] = sweep_.indexRange(i);
            std::vector<std::int64_t> freq;
            std::vector<Complex> values11;
            std::vector<Complex> values21;
            readAveragedSegment(start, stop, averages, &freq, &values11, &values21);
            if (freq.empty()) {
                return;
            }
            emitProgress(static_cast<double>(i + 1) * 100.0 / static_cast<double>(sweep_.segments()));
            updateData(freq, values11, values21, i);
        }
        if (sweep_.properties().mode != SweepMode::Continuous || shouldStop()) {
            break;
        }
    }
}

void SweepWorker::readAveragedSegment(std::int64_t start_hz, std::int64_t stop_hz, int averages,
                                      std::vector<std::int64_t> *freq,
                                      std::vector<Complex> *values11,
                                      std::vector<Complex> *values21)
{
    std::vector<std::vector<Complex>> acc11;
    std::vector<std::vector<Complex>> acc21;
    freq->clear();

    for (int i = 0; i < averages; ++i) {
        waitIfPaused();
        if (shouldStop()) {
            if (averages == 1) {
                break;
            }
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
            if (retries < kRetriesReconnect) {
                QThread::msleep(20);
            }
            --retries;
            readSegment(start_hz, stop_hz, &tmp_freq, &tmp11, &tmp21);
        }
        if (tmp11.empty()) {
            throw HardwareError(QStringLiteral("Invalid data during sweep"));
        }
        *freq = tmp_freq;
        acc11.push_back(std::move(tmp11));
        acc21.push_back(std::move(tmp21));
        emitProgress(percentage()
                     + 100.0 / (static_cast<double>(sweep_.segments()) * static_cast<double>(averages)));
        emitUpdated();
    }

    if (acc11.empty()) {
        throw HardwareError(QStringLiteral("Invalid data during sweep"));
    }

    const int truncates = sweep_.properties().truncates;
    if (truncates > 0 && averages > 1) {
        acc11 = truncateAverages(acc11, truncates);
        acc21 = truncateAverages(acc21, truncates);
    }

    values11->assign(acc11.front().size(), Complex{});
    values21->assign(acc21.front().size(), Complex{});
    for (std::size_t p = 0; p < acc11.front().size(); ++p) {
        std::vector<Complex> col11;
        std::vector<Complex> col21;
        col11.reserve(acc11.size());
        col21.reserve(acc21.size());
        for (std::size_t r = 0; r < acc11.size(); ++r) {
            col11.push_back(acc11[r][p]);
            col21.push_back(acc21[r][p]);
        }
        (*values11)[p] = averageComplex(col11);
        (*values21)[p] = averageComplex(col21);
    }
}

void SweepWorker::readSegment(std::int64_t start_hz, std::int64_t stop_hz,
                              std::vector<std::int64_t> *freq, std::vector<Complex> *values11,
                              std::vector<Complex> *values21)
{
    VNA *vna = nullptr;
    {
        QMutexLocker lock(&mutex_);
        vna = vna_;
    }
    vna->setDatapoints(sweep_.points());
    vna->setSweep(start_hz, stop_hz);
    *freq = vna->readFrequencies();
    *values11 = readData(QStringLiteral("data 0"));
    *values21 = readData(QStringLiteral("data 1"));
    if (freq->size() != values11->size() || freq->size() != values21->size()) {
        freq->clear();
        values11->clear();
        values21->clear();
    }
}

std::vector<Complex> SweepWorker::readData(const QString &channel)
{
    VNA *vna = nullptr;
    {
        QMutexLocker lock(&mutex_);
        vna = vna_;
    }
    int retries = kRetriesMax;
    while (retries > 0) {
        --retries;
        try {
            std::vector<Complex> result = vna->readValues(channel);
            if (vna->validateInput()) {
                const bool bad = std::any_of(result.begin(), result.end(), [](const Complex &v) {
                    return std::abs(v) > kValueMax;
                });
                if (bad) {
                    throw HardwareError(QStringLiteral("non-plausible data"));
                }
            }
            return result;
        } catch (const std::exception &) {
            QThread::msleep(20);
            try {
                vna->reconnect();
            } catch (const std::exception &) {
            }
        }
    }
    throw HardwareError(QStringLiteral("Failed reading %1 %2 times").arg(channel).arg(kRetriesMax));
}

void SweepWorker::applyCalibration(const std::vector<Datapoint> &raw11,
                                   const std::vector<Datapoint> &raw21,
                                   std::vector<Datapoint> *out11,
                                   std::vector<Datapoint> *out21) const
{
    const auto cal = sweep_.calibration();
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
    if (sweep_.offsetDelayS() != 0.0) {
        for (Datapoint &dp : *out11) {
            dp = correctDelay(dp, sweep_.offsetDelayS(), true);
        }
        for (Datapoint &dp : *out21) {
            dp = correctDelay(dp, sweep_.offsetDelayS(), false);
        }
    }
}

void SweepWorker::updateData(const std::vector<std::int64_t> &frequencies,
                             const std::vector<Complex> &values11,
                             const std::vector<Complex> &values21, int index)
{
    const int offset = sweep_.points() * index;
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
    applyCalibration(raw11, raw21, &cal11, &cal21);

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
