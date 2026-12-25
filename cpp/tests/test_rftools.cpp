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

#include "core/RFTools.hpp"
#include "golden_support.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>

class TestRfTools : public QObject
{
    Q_OBJECT

private slots:
    void goldenVectors();
    void emptySweepGroupDelay();
    void openShortExtremes();
    void nanInfHandling();
};

void TestRfTools::goldenVectors()
{
    const QJsonObject root = loadGolden(QStringLiteral("rftools_golden.json"));
    const QJsonArray cases = root.value(QStringLiteral("cases")).toArray();
    QVERIFY(cases.size() > 0);

    for (const QJsonValue &value : cases) {
        const QJsonObject obj = value.toObject();
        const QString kind = obj.value(QStringLiteral("kind")).toString();
        if (kind == QLatin1String("datapoint") || kind == QLatin1String("vswr")) {
            const nanovna::Datapoint dp{
                static_cast<std::int64_t>(jsonNumber(obj.value(QStringLiteral("freq_hz")))),
                jsonNumber(obj.value(QStringLiteral("re"))),
                jsonNumber(obj.value(QStringLiteral("im")))};
            const double z0 = jsonNumber(obj.value(QStringLiteral("ref_impedance")));
            compareNumber(dp.phase(), jsonNumber(obj.value(QStringLiteral("phase_rad"))));
            compareNumber(dp.gain(), jsonNumber(obj.value(QStringLiteral("gain_db"))));
            compareNumber(dp.vswr(), jsonNumber(obj.value(QStringLiteral("vswr"))));
            compareNumber(dp.wavelength(), jsonNumber(obj.value(QStringLiteral("wavelength_m"))));
            const QJsonValue impedance_v = obj.value(QStringLiteral("impedance"));
            if (impedance_v.isString()) {
                QVERIFY(std::isinf(dp.impedance(z0).real()));
            } else {
                compareComplex(dp.impedance(z0), jsonComplex(impedance_v));
            }
            compareNumber(dp.qFactor(z0), jsonNumber(obj.value(QStringLiteral("q_factor"))));
            compareNumber(dp.capacitiveEquivalent(z0),
                          jsonNumber(obj.value(QStringLiteral("capacitive_equivalent_f"))));
            compareNumber(dp.inductiveEquivalent(z0),
                          jsonNumber(obj.value(QStringLiteral("inductive_equivalent_h"))));

            const auto checkZ = [&](const QJsonValue &z_json, nanovna::Complex z,
                                    const QString &r_key, const QString &x_key,
                                    const QString &c_key, const QString &l_key) {
                if (z_json.isString()) {
                    QVERIFY(std::isinf(z.real()));
                    compareNumber(jsonNumber(obj.value(r_key)),
                                  std::numeric_limits<double>::infinity());
                    compareNumber(jsonNumber(obj.value(x_key)),
                                  std::numeric_limits<double>::infinity());
                    compareNumber(jsonNumber(obj.value(c_key)),
                                  std::numeric_limits<double>::infinity());
                    compareNumber(jsonNumber(obj.value(l_key)),
                                  std::numeric_limits<double>::infinity());
                } else {
                    compareComplex(z, jsonComplex(z_json));
                    compareNumber(z.real(), jsonNumber(obj.value(r_key)));
                    compareNumber(z.imag(), jsonNumber(obj.value(x_key)));
                    compareNumber(nanovna::impedanceToCapacitance(
                                      z, static_cast<double>(dp.freq_hz)),
                                  jsonNumber(obj.value(c_key)));
                    compareNumber(nanovna::impedanceToInductance(
                                      z, static_cast<double>(dp.freq_hz)),
                                  jsonNumber(obj.value(l_key)));
                }
            };
            checkZ(obj.value(QStringLiteral("series_impedance")), dp.seriesImpedance(z0),
                   QStringLiteral("series_r"), QStringLiteral("series_x"),
                   QStringLiteral("series_c_f"), QStringLiteral("series_l_h"));
            checkZ(obj.value(QStringLiteral("shunt_impedance")), dp.shuntImpedance(z0),
                   QStringLiteral("shunt_r"), QStringLiteral("shunt_x"),
                   QStringLiteral("shunt_c_f"), QStringLiteral("shunt_l_h"));
        } else if (kind == QLatin1String("group_delay")) {
            std::vector<nanovna::Datapoint> sweep;
            for (const QJsonValue &pt : obj.value(QStringLiteral("s11")).toArray()) {
                sweep.push_back(jsonDatapoint(pt.toObject()));
            }
            const QJsonArray delays = obj.value(QStringLiteral("delays_s")).toArray();
            QCOMPARE(static_cast<int>(sweep.size()), delays.size());
            for (int i = 0; i < delays.size(); ++i) {
                compareNumber(nanovna::groupDelay(sweep, i), jsonNumber(delays.at(i)), 1e-15,
                              1e-12);
            }
        } else if (kind == QLatin1String("gamma_to_impedance")) {
            const nanovna::Complex gamma_z = nanovna::gammaToImpedance(
                jsonComplex(obj.value(QStringLiteral("gamma"))),
                jsonNumber(obj.value(QStringLiteral("ref_impedance"))));
            if (obj.value(QStringLiteral("impedance")).isString()) {
                QVERIFY(std::isinf(gamma_z.real()));
            } else {
                compareComplex(gamma_z, jsonComplex(obj.value(QStringLiteral("impedance"))));
            }
        } else if (kind == QLatin1String("reflection_coefficient")) {
            compareComplex(
                nanovna::reflectionCoefficient(jsonComplex(obj.value(QStringLiteral("impedance"))),
                                               jsonNumber(obj.value(QStringLiteral("ref_impedance")))),
                jsonComplex(obj.value(QStringLiteral("gamma"))), 1e-6, 1e-12);
        } else if (kind == QLatin1String("helpers")) {
            compareComplex(nanovna::impedanceToNorm({50.0, 0.0}),
                           jsonComplex(obj.value(QStringLiteral("impedance_to_norm_50"))));
            compareComplex(nanovna::normToImpedance({1.0, 0.0}),
                           jsonComplex(obj.value(QStringLiteral("norm_to_impedance_1"))));
            compareComplex(nanovna::parallelToSerial({100.0, 50.0}),
                           jsonComplex(obj.value(QStringLiteral("parallel_to_serial"))));
            compareComplex(nanovna::serialToParallel({20.0, 10.0}),
                           jsonComplex(obj.value(QStringLiteral("serial_to_parallel"))));
            const auto corrected =
                nanovna::corrAttData({nanovna::Datapoint{100000000, 0.5, 0.0}}, 3.0);
            QCOMPARE(corrected.size(), std::size_t{1});
            compareNumber(corrected.front().re,
                          jsonNumber(obj.value(QStringLiteral("corr_att_3db"))
                                         .toArray()
                                         .at(0)
                                         .toObject()
                                         .value(QStringLiteral("re"))));
        }
    }
}

void TestRfTools::emptySweepGroupDelay()
{
    QCOMPARE(nanovna::groupDelay({}, 0), 0.0);
    const std::vector<nanovna::Datapoint> one{{100000000, 0.1, 0.0}};
    QCOMPARE(nanovna::groupDelay(one, 0), 0.0);
}

void TestRfTools::openShortExtremes()
{
    const nanovna::Datapoint open{100000000, 1.0, 0.0};
    QVERIFY(std::isinf(open.impedance().real()));
    QVERIFY(std::isinf(open.vswr()));
    const nanovna::Datapoint shorted{100000000, -1.0, 0.0};
    compareComplex(shorted.impedance(), {0.0, 0.0}, 1e-12, 1e-12);
    const nanovna::Datapoint matched{100000000, 0.0, 0.0};
    QVERIFY(std::isinf(matched.seriesImpedance().real()));
    compareComplex(matched.shuntImpedance(), {0.0, 0.0});
}

void TestRfTools::nanInfHandling()
{
    const nanovna::Datapoint zero_mag{100000000, 0.0, 0.0};
    QVERIFY(std::isinf(zero_mag.gain()) && zero_mag.gain() < 0.0);
    const auto zp = nanovna::serialToParallel({0.0, 0.0});
    QVERIFY(std::isinf(zp.real()) && std::isinf(zp.imag()));
    QVERIFY(std::isnan(nanovna::gammaToImpedance(
                           {std::numeric_limits<double>::quiet_NaN(), 0.0})
                           .real()));
    QVERIFY(std::isfinite(nanovna::gammaToImpedance({0.2, 0.0}).real()));
    bool threw = false;
    try {
        static_cast<void>(nanovna::reflectionCoefficient({-50.0, 0.0}));
    } catch (const std::domain_error &) {
        threw = true;
    }
    QVERIFY(threw);
}

QTEST_APPLESS_MAIN(TestRfTools)
#include "test_rftools.moc"
