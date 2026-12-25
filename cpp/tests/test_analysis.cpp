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

#include "core/Analysis.hpp"
#include "golden_support.hpp"

#include <algorithm>
#include <cmath>

class TestAnalysis : public QObject
{
    Q_OBJECT

private slots:
    void goldenVectors();
    void emptyInputs();
    void peakFindingAcrossSweep();
    void rolloffBounds();
};

void TestAnalysis::goldenVectors()
{
    const QJsonObject root = loadGolden(QStringLiteral("analysis_golden.json"));
    const QJsonArray cases = root.value(QStringLiteral("cases")).toArray();
    for (const QJsonValue &value : cases) {
        const QJsonObject obj = value.toObject();
        const QString kind = obj.value(QStringLiteral("kind")).toString();
        if (kind == QLatin1String("zero_crossings")) {
            std::vector<double> data;
            for (const QJsonValue &v : obj.value(QStringLiteral("data")).toArray()) {
                data.push_back(jsonNumber(v));
            }
            const auto got = nanovna::zeroCrossings(data);
            const QJsonArray want = obj.value(QStringLiteral("indices")).toArray();
            QCOMPARE(static_cast<int>(got.size()), want.size());
            for (int i = 0; i < want.size(); ++i) {
                QCOMPARE(got[static_cast<std::size_t>(i)], want.at(i).toInt());
            }
        } else if (kind == QLatin1String("minima") || kind == QLatin1String("maxima")) {
            std::vector<double> data;
            for (const QJsonValue &v : obj.value(QStringLiteral("data")).toArray()) {
                data.push_back(jsonNumber(v));
            }
            const double threshold = jsonNumber(obj.value(QStringLiteral("threshold")));
            const auto got = kind == QLatin1String("minima")
                ? nanovna::minima(data, threshold)
                : nanovna::maxima(data, threshold);
            const QJsonArray want = obj.value(QStringLiteral("indices")).toArray();
            QCOMPARE(static_cast<int>(got.size()), want.size());
            for (int i = 0; i < want.size(); ++i) {
                QCOMPARE(got[static_cast<std::size_t>(i)], want.at(i).toInt());
            }
        } else if (kind == QLatin1String("cutoffs")) {
            std::vector<double> gains;
            for (const QJsonValue &v : obj.value(QStringLiteral("gains")).toArray()) {
                gains.push_back(jsonNumber(v));
            }
            const int peak = obj.value(QStringLiteral("peak_index")).toInt();
            const double peak_db = jsonNumber(obj.value(QStringLiteral("peak_db")));
            QCOMPARE(nanovna::cutOffLeft(gains, peak, peak_db, 3.0),
                     obj.value(QStringLiteral("cut_off_left_3db")).toInt());
            QCOMPARE(nanovna::cutOffRight(gains, peak, peak_db, 3.0),
                     obj.value(QStringLiteral("cut_off_right_3db")).toInt());
            QCOMPARE(nanovna::cutOffLeft(gains, peak, peak_db, 10.0),
                     obj.value(QStringLiteral("cut_off_left_10db")).toInt());
            QCOMPARE(nanovna::cutOffRight(gains, peak, peak_db, 10.0),
                     obj.value(QStringLiteral("cut_off_right_10db")).toInt());
            QCOMPARE(nanovna::centerFromIdx(gains, peak, 3.0),
                     obj.value(QStringLiteral("center_from_idx")).toInt());
        } else if (kind == QLatin1String("rolloff")) {
            std::vector<nanovna::Datapoint> s21;
            for (const QJsonValue &v : obj.value(QStringLiteral("s21")).toArray()) {
                s21.push_back(jsonDatapoint(v.toObject()));
            }
            const auto got = nanovna::calculateRolloff(
                s21, obj.value(QStringLiteral("idx_1")).toInt(),
                obj.value(QStringLiteral("idx_2")).toInt());
            const QJsonArray want = obj.value(QStringLiteral("octave_decade")).toArray();
            compareNumber(got.first, jsonNumber(want.at(0)), 1e-9, 1e-9);
            compareNumber(got.second, jsonNumber(want.at(1)), 1e-9, 1e-9);
        }
    }
}

void TestAnalysis::emptyInputs()
{
    QVERIFY(nanovna::zeroCrossings({}).empty());
    QVERIFY(nanovna::maxima({}).empty());
    QVERIFY(nanovna::minima({}).empty());
    QCOMPARE(nanovna::centerFromIdx({}, 0), -1);
}

void TestAnalysis::peakFindingAcrossSweep()
{
    // Sweep positions where a non-peak rise must not skip the following crest.
    for (int phase = 0; phase < 8; ++phase) {
        std::vector<double> data(8);
        for (int i = 0; i < 8; ++i) {
            data[static_cast<std::size_t>(i)] =
                std::sin((i + phase) * 0.7) + 0.3 * std::sin((i + phase) * 1.9);
        }
        const auto peaks = nanovna::maxima(data, -100.0);
        if (phase == 7) {
            QCOMPARE(static_cast<int>(peaks.size()), 1);
            QCOMPARE(peaks.front(), 4);
        }
    }
}

void TestAnalysis::rolloffBounds()
{
    const std::vector<nanovna::Datapoint> s21{{100000000, 0.5, 0.0},
                                              {200000000, 0.1, 0.0}};
    const auto missing = nanovna::calculateRolloff(s21, -1, 1);
    QVERIFY(std::isnan(missing.first) && std::isnan(missing.second));
    const auto oob = nanovna::calculateRolloff(s21, 0, 9);
    QVERIFY(std::isnan(oob.first) && std::isnan(oob.second));
}

QTEST_APPLESS_MAIN(TestAnalysis)
#include "test_analysis.moc"
