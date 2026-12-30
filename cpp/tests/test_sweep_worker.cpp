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

#include "core/Calibration.hpp"
#include "hardware/ReplayVNA.h"
#include "hardware/SweepSettings.h"
#include "hardware/SweepWorker.h"

#include <QElapsedTimer>
#include <QSignalSpy>
#include <QThread>
#include <QtTest>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>

namespace {

nanovna::Calibration idealCal(const std::vector<std::int64_t> &freqs)
{
    nanovna::Calibration cal;
    cal.cal_element.short_state = QStringLiteral("IDEAL");
    cal.cal_element.open_state = QStringLiteral("IDEAL");
    cal.cal_element.load_state = QStringLiteral("IDEAL");
    std::vector<nanovna::Datapoint> open;
    std::vector<nanovna::Datapoint> short_dp;
    std::vector<nanovna::Datapoint> load;
    for (const auto freq : freqs) {
        open.push_back({freq, 1.0, 0.0});
        short_dp.push_back({freq, -1.0, 0.0});
        load.push_back({freq, 0.0, 0.0});
    }
    cal.insert(QStringLiteral("short"), short_dp);
    cal.insert(QStringLiteral("open"), open);
    cal.insert(QStringLiteral("load"), load);
    cal.calcCorrections();
    return cal;
}

}  // namespace

class TestSweepWorker : public QObject
{
    Q_OBJECT

private slots:
    void sweepSettingsFrequencies();
    void truncatedMean();
    void combineSweepSampleModes();
    void medianAndTrimmedMeanRejectSpikes();
    void snapAverageCountHelpers();
    void singleSweepOnThread();
    void multiSegmentStitching();
    void averagingAndCalibration();
    void freezePauseResumeAndCancel();
    void replayTouchstone();
    void stopBeforeStart();
    void stopPauseFreezeDuringSweep();
    void midSweepSettingsChange();
    void setVnaNullAndDestroySafety();
    void cancelDuringFailingReads();
    void shortAveragingPassRejected();
    void unfreezeEmitsBufferedUpdate();
    void waitUntilIdleWaitsForFinishEmit();
    void sweepFinishedSeesWorkerIdle();
};

void TestSweepWorker::sweepSettingsFrequencies()
{
    nanovna::SweepSettings settings(1000000, 2000000, 11, 2);
    QCOMPARE(settings.stepSizeHz(), std::int64_t{47619});
    const auto freqs = settings.frequencies();
    QCOMPARE(static_cast<int>(freqs.size()), 22);
    const auto range0 = settings.indexRange(0);
    QCOMPARE(range0.first, std::int64_t{1000000});
}

void TestSweepWorker::truncatedMean()
{
    std::vector<std::vector<nanovna::Complex>> values = {
        {nanovna::Complex{0.0, 0.0}},
        {nanovna::Complex{1.0, 0.0}},
        {nanovna::Complex{10.0, 0.0}},
    };
    const auto truncated = nanovna::truncateAverages(values, 1);
    QCOMPARE(static_cast<int>(truncated.size()), 2);
    std::vector<double> kept;
    for (const auto &row : truncated) {
        QCOMPARE(static_cast<int>(row.size()), 1);
        kept.push_back(row.front().real());
    }
    std::sort(kept.begin(), kept.end());
    QCOMPARE(kept[0], 0.0);
    QCOMPARE(kept[1], 1.0);
}

void TestSweepWorker::combineSweepSampleModes()
{
    const std::vector<nanovna::Complex> samples = {
        nanovna::Complex{0.0, 0.0},
        nanovna::Complex{1.0, 2.0},
        nanovna::Complex{2.0, 4.0},
    };
    const nanovna::Complex mean =
        nanovna::combineSweepSamples(samples, nanovna::AverageCombineMode::Mean, 0);
    QVERIFY(std::abs(mean.real() - 1.0) < 1e-12);
    QVERIFY(std::abs(mean.imag() - 2.0) < 1e-12);

    const nanovna::Complex median =
        nanovna::combineSweepSamples(samples, nanovna::AverageCombineMode::Median, 0);
    QVERIFY(std::abs(median.real() - 1.0) < 1e-12);
    QVERIFY(std::abs(median.imag() - 2.0) < 1e-12);

    const std::vector<nanovna::Complex> spiked = {
        nanovna::Complex{0.0, 0.0},
        nanovna::Complex{0.2, -0.1},
        nanovna::Complex{9.0, -8.0},
    };
    const nanovna::Complex trimmed =
        nanovna::combineSweepSamples(spiked, nanovna::AverageCombineMode::TrimmedMean, 1);
    QVERIFY(std::abs(trimmed.real() - 0.1) < 1e-12);
    QVERIFY(std::abs(trimmed.imag() + 0.05) < 1e-12);
    const nanovna::Complex spike_median =
        nanovna::combineSweepSamples(spiked, nanovna::AverageCombineMode::Median, 0);
    QVERIFY(std::abs(spike_median.real() - 0.2) < 1e-12);
    QVERIFY(std::abs(spike_median.imag() + 0.1) < 1e-12);

    const std::vector<nanovna::Complex> two_pass = {
        nanovna::Complex{0.0, 0.0},
        nanovna::Complex{4.0, -2.0},
    };
    const nanovna::Complex two_trim =
        nanovna::combineSweepSamples(two_pass, nanovna::AverageCombineMode::TrimmedMean, 1);
    QCOMPARE(two_trim.real(), 0.0);
    QCOMPARE(two_trim.imag(), 0.0);

    const double nan = std::numeric_limits<double>::quiet_NaN();
    const std::vector<nanovna::Complex> nan_samples = {
        nanovna::Complex{0.1, -0.2},
        nanovna::Complex{nan, 0.0},
        nanovna::Complex{0.3, -0.1},
    };
    const nanovna::Complex nan_median =
        nanovna::combineSweepSamples(nan_samples, nanovna::AverageCombineMode::Median, 0);
    QVERIFY(std::isnan(nan_median.real()));
    QCOMPARE(nan_median.imag(), -0.1);
}

void TestSweepWorker::snapAverageCountHelpers()
{
    QCOMPARE(nanovna::snapAverageCount(nanovna::AverageCombineMode::Median, 1), 3);
    QCOMPARE(nanovna::snapAverageCount(nanovna::AverageCombineMode::Median, 4), 3);
    QCOMPARE(nanovna::snapAverageCount(nanovna::AverageCombineMode::Median, 8), 7);
    QCOMPARE(nanovna::snapAverageCount(nanovna::AverageCombineMode::Median, 64), 63);
    QCOMPARE(nanovna::snapAverageCount(nanovna::AverageCombineMode::TrimmedMean, 1), 3);
    QCOMPARE(nanovna::snapAverageCount(nanovna::AverageCombineMode::Mean, 1), 1);
    QCOMPARE(nanovna::averageCountStep(nanovna::AverageCombineMode::Median), 2);
    QCOMPARE(nanovna::snapTruncateCount(nanovna::AverageCombineMode::TrimmedMean, 3, 0), 1);
    QCOMPARE(nanovna::snapTruncateCount(nanovna::AverageCombineMode::TrimmedMean, 3, 5), 2);
}

namespace {

class SpikePassVna : public nanovna::ReplayVNA
{
public:
    std::vector<nanovna::Complex> readValues(const QString &channel) override
    {
        auto values = ReplayVNA::readValues(channel);
        const bool s21 = channel == QLatin1String("data 1");
        if (!s21) {
            ++s11_reads_;
        }
        const int pass = s11_reads_;
        nanovna::Complex sample = s21 ? nanovna::Complex{0.4, 0.1} : nanovna::Complex{0.1, -0.2};
        if (pass == 2) {
            sample = s21 ? nanovna::Complex{8.0, -7.0} : nanovna::Complex{9.0, 6.0};
        }
        std::fill(values.begin(), values.end(), sample);
        return values;
    }

private:
    int s11_reads_ = 0;
};

void runAveragedSweep(nanovna::VNA &vna, nanovna::AverageCombineMode mode, int averages, int truncates,
                      int segments, std::vector<nanovna::Datapoint> *raw11,
                      std::vector<nanovna::Datapoint> *raw21 = nullptr)
{
    nanovna::SweepSettings settings(1000000, 2000000, 11, segments);
    settings.setMode(nanovna::SweepMode::Average);
    settings.setAverages(averages, truncates);
    settings.setCombineMode(mode);

    QThread thread;
    nanovna::SweepWorker worker;
    worker.setVna(&vna);
    worker.setSweepSettings(settings);
    worker.moveToThread(&thread);
    thread.start();
    QSignalSpy finished(&worker, &nanovna::SweepWorker::sweepFinished);
    QVERIFY(QMetaObject::invokeMethod(&worker, "startSweep", Qt::QueuedConnection));
    QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 5000);
    *raw11 = worker.rawData11();
    if (raw21 != nullptr) {
        *raw21 = worker.rawData21();
    }
    thread.quit();
    QVERIFY(thread.wait(2000));
}

void checkAllPoints(const std::vector<nanovna::Datapoint> &data, int expected_size, double re,
                    double im)
{
    QCOMPARE(static_cast<int>(data.size()), expected_size);
    for (const nanovna::Datapoint &point : data) {
        QVERIFY(std::abs(point.re - re) < 1e-12);
        QVERIFY(std::abs(point.im - im) < 1e-12);
    }
}

}  // namespace

void TestSweepWorker::medianAndTrimmedMeanRejectSpikes()
{
    SpikePassVna median_vna;
    std::vector<nanovna::Datapoint> median_raw;
    std::vector<nanovna::Datapoint> median_s21;
    runAveragedSweep(median_vna, nanovna::AverageCombineMode::Median, 3, 0, 1, &median_raw,
                     &median_s21);
    checkAllPoints(median_raw, 11, 0.1, -0.2);
    checkAllPoints(median_s21, 11, 0.4, 0.1);

    SpikePassVna trimmed_vna;
    std::vector<nanovna::Datapoint> trimmed_raw;
    std::vector<nanovna::Datapoint> trimmed_s21;
    runAveragedSweep(trimmed_vna, nanovna::AverageCombineMode::TrimmedMean, 3, 1, 2, &trimmed_raw,
                     &trimmed_s21);
    checkAllPoints(trimmed_raw, 22, 0.1, -0.2);
    checkAllPoints(trimmed_s21, 22, 0.4, 0.1);

    SpikePassVna median_multi_vna;
    std::vector<nanovna::Datapoint> median_multi_raw;
    std::vector<nanovna::Datapoint> median_multi_s21;
    runAveragedSweep(median_multi_vna, nanovna::AverageCombineMode::Median, 3, 0, 2, &median_multi_raw,
                     &median_multi_s21);
    checkAllPoints(median_multi_raw, 22, 0.1, -0.2);
    checkAllPoints(median_multi_s21, 22, 0.4, 0.1);

    SpikePassVna mean_vna;
    std::vector<nanovna::Datapoint> mean_raw;
    runAveragedSweep(mean_vna, nanovna::AverageCombineMode::Mean, 3, 0, 1, &mean_raw);
    QVERIFY(std::abs(mean_raw.front().re - 0.1) > 1.0);
}

void TestSweepWorker::singleSweepOnThread()
{
    nanovna::ReplayVNA vna;
    vna.setSynthetic({0.25, -0.5}, {0.75, 0.1});
    nanovna::SweepSettings settings(1000000, 2000000, 11, 1);
    settings.setMode(nanovna::SweepMode::Single);

    QThread thread;
    nanovna::SweepWorker worker;
    worker.setVna(&vna);
    worker.setSweepSettings(settings);
    worker.moveToThread(&thread);
    thread.start();

    QSignalSpy finished(&worker, &nanovna::SweepWorker::sweepFinished);
    QSignalSpy updated(&worker, &nanovna::SweepWorker::sweepUpdated);
    QVERIFY(QMetaObject::invokeMethod(&worker, "startSweep", Qt::QueuedConnection));
    QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 5000);
    QVERIFY(updated.count() >= 1);
    const auto data = worker.data11();
    QCOMPARE(static_cast<int>(data.size()), 11);
    QVERIFY(std::abs(data.front().re - 0.25) < 1e-12);
    QCOMPARE(data.front().freq_hz, std::int64_t{1000000});

    thread.quit();
    QVERIFY(thread.wait(2000));
}

void TestSweepWorker::multiSegmentStitching()
{
    nanovna::ReplayVNA vna;
    nanovna::SweepSettings settings(1000000, 3000000, 11, 2);
    QThread thread;
    nanovna::SweepWorker worker;
    worker.setVna(&vna);
    worker.setSweepSettings(settings);
    worker.moveToThread(&thread);
    thread.start();
    QSignalSpy finished(&worker, &nanovna::SweepWorker::sweepFinished);
    QVERIFY(QMetaObject::invokeMethod(&worker, "startSweep", Qt::QueuedConnection));
    QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 5000);
    const auto data = worker.data11();
    QCOMPARE(static_cast<int>(data.size()), 22);
    QVERIFY(data.front().freq_hz < data.back().freq_hz);
    thread.quit();
    QVERIFY(thread.wait(2000));
}

void TestSweepWorker::averagingAndCalibration()
{
    nanovna::ReplayVNA vna;
    vna.setSynthetic({0.2, 0.0}, {0.5, 0.0});
    nanovna::SweepSettings settings(1000000, 2000000, 11, 1);
    settings.setMode(nanovna::SweepMode::Average);
    settings.setAverages(3, 0);
    auto cal = std::make_shared<nanovna::Calibration>(idealCal(settings.frequencies()));
    settings.setCalibration(cal);

    QThread thread;
    nanovna::SweepWorker worker;
    worker.setVna(&vna);
    worker.setSweepSettings(settings);
    worker.moveToThread(&thread);
    thread.start();
    QSignalSpy finished(&worker, &nanovna::SweepWorker::sweepFinished);
    QVERIFY(QMetaObject::invokeMethod(&worker, "startSweep", Qt::QueuedConnection));
    QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 5000);
    const auto raw = worker.rawData11();
    const auto corrected = worker.data11();
    QCOMPARE(static_cast<int>(raw.size()), 11);
    QVERIFY(std::abs(raw.front().re - 0.2) < 1e-12);
    QVERIFY(std::abs(corrected.front().re - 0.2) < 1e-9);
    QVERIFY(std::abs(corrected.front().im) < 1e-9);
    thread.quit();
    QVERIFY(thread.wait(2000));
}

void TestSweepWorker::freezePauseResumeAndCancel()
{
    nanovna::ReplayOptions options;
    options.delay_ms = 15;
    nanovna::ReplayVNA vna(options);
    nanovna::SweepSettings settings(1000000, 2000000, 11, 1);
    settings.setMode(nanovna::SweepMode::Continuous);

    QThread thread;
    nanovna::SweepWorker worker;
    worker.setVna(&vna);
    worker.setSweepSettings(settings);
    worker.moveToThread(&thread);
    thread.start();

    QSignalSpy updated(&worker, &nanovna::SweepWorker::sweepUpdated);
    QSignalSpy finished(&worker, &nanovna::SweepWorker::sweepFinished);
    QVERIFY(QMetaObject::invokeMethod(&worker, "startSweep", Qt::QueuedConnection));
    if (!updated.wait(3000)) {
        worker.requestStop();
        thread.quit();
        thread.wait(2000);
        QFAIL("continuous sweep did not start");
    }

    worker.setFrozen(true);
    const qsizetype frozen_updates = updated.count();
    QTest::qWait(80);
    QCOMPARE(updated.count(), frozen_updates);
    QVERIFY(vna.connected());

    worker.setFrozen(false);
    worker.setPaused(true);
    QTest::qWait(50);  // allow an in-flight segment to finish
    const int sweeps_at_pause = vna.sweepCount();
    QTest::qWait(80);
    QCOMPARE(vna.sweepCount(), sweeps_at_pause);
    QVERIFY(vna.connected());

    worker.setPaused(false);
    QTRY_VERIFY_WITH_TIMEOUT(vna.sweepCount() > sweeps_at_pause, 3000);

    worker.requestStop();
    QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 3000);
    thread.quit();
    QVERIFY(thread.wait(2000));
}

void TestSweepWorker::replayTouchstone()
{
    nanovna::ReplayVNA vna;
    vna.loadTouchstone(QString::fromUtf8(NANOVNA_TEST_DATA_DIR) + QStringLiteral("/valid.s1p"));
    vna.setDatapoints(11);
    vna.setSweep(vna.readFrequencies().front(), 140000000 + 1000000);
    const auto freqs = vna.readFrequencies();
    QCOMPARE(static_cast<int>(freqs.size()), 11);
    const auto s11 = vna.readValues(QStringLiteral("data 0"));
    QCOMPARE(static_cast<int>(s11.size()), 11);
}

namespace {

class ShortPassVna : public nanovna::ReplayVNA
{
public:
    std::vector<nanovna::Complex> readValues(const QString &channel) override
    {
        auto values = ReplayVNA::readValues(channel);
        if (values.size() > 1) {
            values.pop_back();
        }
        return values;
    }
};

class FailingVna : public nanovna::ReplayVNA
{
public:
    std::vector<nanovna::Complex> readValues(const QString &) override
    {
        throw nanovna::HardwareError(QStringLiteral("forced read failure"));
    }
};

}  // namespace

void TestSweepWorker::stopBeforeStart()
{
    nanovna::ReplayVNA vna;
    nanovna::SweepSettings settings(1000000, 2000000, 11, 1);
    settings.setMode(nanovna::SweepMode::Continuous);

    QThread thread;
    nanovna::SweepWorker worker;
    worker.setVna(&vna);
    worker.setSweepSettings(settings);
    worker.moveToThread(&thread);
    thread.start();

    worker.requestStop();
    QSignalSpy finished(&worker, &nanovna::SweepWorker::sweepFinished);
    QVERIFY(QMetaObject::invokeMethod(&worker, "startSweep", Qt::QueuedConnection));
    QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 2000);
    QCOMPARE(vna.sweepCount(), 0);

    thread.quit();
    QVERIFY(thread.wait(2000));
}

void TestSweepWorker::stopPauseFreezeDuringSweep()
{
    nanovna::ReplayOptions options;
    options.delay_ms = 10;
    nanovna::ReplayVNA vna(options);
    nanovna::SweepSettings settings(1000000, 2000000, 11, 1);
    settings.setMode(nanovna::SweepMode::Continuous);

    QThread thread;
    nanovna::SweepWorker worker;
    worker.setVna(&vna);
    worker.setSweepSettings(settings);
    worker.moveToThread(&thread);
    thread.start();

    QSignalSpy updated(&worker, &nanovna::SweepWorker::sweepUpdated);
    QSignalSpy finished(&worker, &nanovna::SweepWorker::sweepFinished);
    QVERIFY(QMetaObject::invokeMethod(&worker, "startSweep", Qt::QueuedConnection));
    QVERIFY(updated.wait(3000));

    worker.setPaused(true);
    QTest::qWait(40);
    const int paused_count = vna.sweepCount();
    QTest::qWait(60);
    QCOMPARE(vna.sweepCount(), paused_count);
    worker.setPaused(false);

    worker.setFrozen(true);
    const qsizetype frozen_updates = updated.count();
    QTest::qWait(60);
    QCOMPARE(updated.count(), frozen_updates);

    worker.requestStop();
    QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 3000);
    thread.quit();
    QVERIFY(thread.wait(2000));
}

void TestSweepWorker::midSweepSettingsChange()
{
    nanovna::ReplayOptions options;
    options.delay_ms = 10;
    nanovna::ReplayVNA vna(options);
    nanovna::SweepSettings settings(1000000, 2000000, 11, 1);
    settings.setMode(nanovna::SweepMode::Continuous);

    QThread thread;
    nanovna::SweepWorker worker;
    worker.setVna(&vna);
    worker.setSweepSettings(settings);
    worker.moveToThread(&thread);
    thread.start();

    QSignalSpy updated(&worker, &nanovna::SweepWorker::sweepUpdated);
    QSignalSpy finished(&worker, &nanovna::SweepWorker::sweepFinished);
    QVERIFY(QMetaObject::invokeMethod(&worker, "startSweep", Qt::QueuedConnection));
    QVERIFY(updated.wait(3000));

    nanovna::SweepSettings changed(1000000, 2000000, 21, 1);
    changed.setMode(nanovna::SweepMode::Continuous);
    worker.setSweepSettings(changed);
    QTest::qWait(40);
    QCOMPARE(static_cast<int>(worker.data11().size()), 11);

    worker.requestStop();
    QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 3000);
    thread.quit();
    QVERIFY(thread.wait(2000));
}

void TestSweepWorker::setVnaNullAndDestroySafety()
{
    nanovna::ReplayOptions options;
    options.delay_ms = 10;
    nanovna::ReplayVNA vna(options);
    nanovna::SweepSettings settings(1000000, 2000000, 11, 1);
    settings.setMode(nanovna::SweepMode::Continuous);

    QThread thread;
    auto *worker = new nanovna::SweepWorker();
    worker->setVna(&vna);
    worker->setSweepSettings(settings);
    worker->moveToThread(&thread);
    thread.start();

    QSignalSpy updated(worker, &nanovna::SweepWorker::sweepUpdated);
    QVERIFY(QMetaObject::invokeMethod(worker, "startSweep", Qt::QueuedConnection));
    QVERIFY(updated.wait(3000));
    worker->setVna(nullptr);
    worker->requestStop();
    worker->waitUntilIdle(3000);
    delete worker;
    thread.quit();
    QVERIFY(thread.wait(2000));
}

void TestSweepWorker::cancelDuringFailingReads()
{
    FailingVna vna;
    nanovna::SweepSettings settings(1000000, 2000000, 11, 1);
    settings.setMode(nanovna::SweepMode::Continuous);

    QThread thread;
    nanovna::SweepWorker worker;
    worker.setVna(&vna);
    worker.setSweepSettings(settings);
    worker.moveToThread(&thread);
    thread.start();

    QSignalSpy finished(&worker, &nanovna::SweepWorker::sweepFinished);
    QVERIFY(QMetaObject::invokeMethod(&worker, "startSweep", Qt::QueuedConnection));
    QTest::qWait(40);
    worker.requestStop();
    QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 2000);
    thread.quit();
    QVERIFY(thread.wait(2000));
}

void TestSweepWorker::shortAveragingPassRejected()
{
    ShortPassVna vna;
    nanovna::SweepSettings settings(1000000, 2000000, 11, 1);
    settings.setMode(nanovna::SweepMode::Average);
    settings.setAverages(3, 0);

    QThread thread;
    nanovna::SweepWorker worker;
    worker.setVna(&vna);
    worker.setSweepSettings(settings);
    worker.moveToThread(&thread);
    thread.start();

    QSignalSpy error(&worker, &nanovna::SweepWorker::errorOccurred);
    QSignalSpy finished(&worker, &nanovna::SweepWorker::sweepFinished);
    QVERIFY(QMetaObject::invokeMethod(&worker, "startSweep", Qt::QueuedConnection));
    QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 5000);
    QVERIFY(error.count() >= 1);
    thread.quit();
    QVERIFY(thread.wait(2000));
}

void TestSweepWorker::waitUntilIdleWaitsForFinishEmit()
{
    nanovna::ReplayVNA vna;
    nanovna::SweepSettings settings(1000000, 2000000, 11, 1);
    settings.setMode(nanovna::SweepMode::Single);

    QThread thread;
    nanovna::SweepWorker worker;
    worker.setVna(&vna);
    worker.setSweepSettings(settings);
    worker.moveToThread(&thread);
    thread.start();

    std::atomic<bool> emit_finished{false};
    QObject::connect(
        &worker, &nanovna::SweepWorker::sweepFinished, &worker,
        [&](int, bool) {
            QThread::msleep(40);
            // Touch worker state while a waiter may try to destroy it.
            (void)worker.data11().size();
            emit_finished.store(true);
        },
        Qt::DirectConnection);

    QVERIFY(QMetaObject::invokeMethod(&worker, "startSweep", Qt::QueuedConnection));
    QElapsedTimer timer;
    timer.start();
    while (!worker.isBusy() && !emit_finished.load() && timer.elapsed() < 3000) {
        QThread::msleep(1);
    }
    QVERIFY(worker.isBusy() || emit_finished.load());
    worker.waitUntilIdle(3000);
    QVERIFY2(emit_finished.load(), "waitUntilIdle returned while sweepFinished was still emitting");
    QVERIFY(!worker.isBusy());
    thread.quit();
    QVERIFY(thread.wait(2000));
}

void TestSweepWorker::sweepFinishedSeesWorkerIdle()
{
    nanovna::ReplayVNA vna;
    nanovna::SweepSettings settings(1000000, 2000000, 11, 1);
    settings.setMode(nanovna::SweepMode::Single);

    QThread thread;
    nanovna::SweepWorker worker;
    worker.setVna(&vna);
    worker.setSweepSettings(settings);
    worker.moveToThread(&thread);
    thread.start();

    std::atomic<bool> running_during_finish{true};
    QObject::connect(
        &worker, &nanovna::SweepWorker::sweepFinished, &worker,
        [&](int, bool) { running_during_finish.store(worker.isRunning()); },
        Qt::DirectConnection);

    QVERIFY(QMetaObject::invokeMethod(&worker, "startSweep", Qt::QueuedConnection));
    QTRY_VERIFY_WITH_TIMEOUT(worker.isBusy() || !running_during_finish.load(), 3000);
    worker.waitUntilIdle(3000);
    QVERIFY2(!running_during_finish.load(),
             "sweepFinished was emitted before the worker cleared running_");
    thread.quit();
    QVERIFY(thread.wait(2000));
}

void TestSweepWorker::unfreezeEmitsBufferedUpdate()
{
    nanovna::ReplayOptions options;
    options.delay_ms = 10;
    nanovna::ReplayVNA vna(options);
    nanovna::SweepSettings settings(1000000, 2000000, 11, 1);

    QThread thread;
    nanovna::SweepWorker worker;
    worker.setVna(&vna);
    worker.setSweepSettings(settings);
    worker.moveToThread(&thread);
    thread.start();

    worker.setFrozen(true);
    QSignalSpy updated(&worker, &nanovna::SweepWorker::sweepUpdated);
    QSignalSpy finished(&worker, &nanovna::SweepWorker::sweepFinished);
    QVERIFY(QMetaObject::invokeMethod(&worker, "startSweep", Qt::QueuedConnection));
    QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 3000);
    QCOMPARE(updated.count(), 0);
    worker.setFrozen(false);
    QVERIFY(updated.count() >= 1);
    thread.quit();
    QVERIFY(thread.wait(2000));
}

QTEST_MAIN(TestSweepWorker)
#include "test_sweep_worker.moc"
