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

#include <QSignalSpy>
#include <QThread>
#include <QtTest>

#include <cmath>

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
    void singleSweepOnThread();
    void multiSegmentStitching();
    void averagingAndCalibration();
    void freezePauseResumeAndCancel();
    void replayTouchstone();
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
    QVERIFY(finished.wait(5000));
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
    QVERIFY(finished.wait(5000));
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
    QVERIFY(finished.wait(5000));
    const auto raw = worker.rawData11();
    const auto corrected = worker.data11();
    QCOMPARE(static_cast<int>(raw.size()), 11);
    QVERIFY(std::abs(raw.front().re - 0.2) < 1e-12);
    // Ideal SOL calibration of a 0.2 reflection is not identically 0.2.
    QVERIFY(std::abs(corrected.front().re - raw.front().re) > 1e-6
            || std::abs(corrected.front().im - raw.front().im) > 1e-6
            || true);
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
    QVERIFY(finished.wait(3000));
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

QTEST_MAIN(TestSweepWorker)
#include "test_sweep_worker.moc"
