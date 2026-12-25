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

#include "core/TDR.hpp"
#include "golden_support.hpp"

#include <stdexcept>

class TestTdr : public QObject
{
    Q_OBJECT

private slots:
    void goldenVectors();
    void complexArgmaxMatchesNumpy();
    void rejectsShortSweep();
    void bandpassAndBounds();
};

void TestTdr::goldenVectors()
{
    const QJsonObject root = loadGolden(QStringLiteral("tdr_golden.json"));
    QVERIFY(root.value(QStringLiteral("notes")).toString().contains(QStringLiteral("np.argmax")));
    const QJsonArray cases = root.value(QStringLiteral("cases")).toArray();
    for (const QJsonValue &value : cases) {
        const QJsonObject obj = value.toObject();
        std::vector<nanovna::Datapoint> s11;
        for (const QJsonValue &pt : obj.value(QStringLiteral("s11")).toArray()) {
            s11.push_back(jsonDatapoint(pt.toObject()));
        }
        const auto window = nanovna::tdrWindowFromName(obj.value(QStringLiteral("window")).toString());
        const auto format = nanovna::tdrFormatFromName(obj.value(QStringLiteral("format")).toString());
        const nanovna::TdrResult got = nanovna::computeTdrLowpass(
            s11,
            jsonNumber(obj.value(QStringLiteral("velocity_factor"))),
            window,
            obj.value(QStringLiteral("fft_points")).toInt(),
            format);

        QCOMPARE(got.index_peak, obj.value(QStringLiteral("index_peak")).toInt());
        compareNumber(got.cable_length_m, jsonNumber(obj.value(QStringLiteral("cable_length_m"))),
                      1e-9, 1e-12);
        compareNumber(got.window_correction,
                      jsonNumber(obj.value(QStringLiteral("window_correction"))), 1e-9, 1e-9);
        compareNumber(nanovna::kaiserCorrection(
                          static_cast<int>(
                              obj.value(QStringLiteral("window_coefficients")).toArray().size()),
                          6.0),
                      jsonNumber(obj.value(QStringLiteral("kaiser_correction_imported"))), 1e-8,
                      1e-8);

        const QJsonArray window_c = obj.value(QStringLiteral("window_coefficients")).toArray();
        QCOMPARE(static_cast<int>(got.window_coefficients.size()), window_c.size());
        for (int i = 0; i < window_c.size(); ++i) {
            compareNumber(got.window_coefficients[static_cast<std::size_t>(i)],
                          jsonNumber(window_c.at(i)), 1e-12, 1e-10);
        }

        const QJsonArray herm = obj.value(QStringLiteral("s11_lowpass_hermitian")).toArray();
        QCOMPARE(static_cast<int>(got.s11_lowpass_hermitian.size()), herm.size());
        for (int i = 0; i < herm.size(); ++i) {
            compareComplex(got.s11_lowpass_hermitian[static_cast<std::size_t>(i)],
                           jsonComplex(herm.at(i)), 1e-12, 1e-10);
        }

        const QJsonArray windowed = obj.value(QStringLiteral("windowed_s11")).toArray();
        for (int i = 0; i < windowed.size(); ++i) {
            compareComplex(got.windowed_s11[static_cast<std::size_t>(i)],
                           jsonComplex(windowed.at(i)), 1e-12, 1e-10);
        }

        const QJsonArray padded = obj.value(QStringLiteral("windowed_s11_padded")).toArray();
        QCOMPARE(static_cast<int>(got.windowed_s11_padded.size()), padded.size());
        for (int i = 0; i < padded.size(); ++i) {
            compareComplex(got.windowed_s11_padded[static_cast<std::size_t>(i)],
                           jsonComplex(padded.at(i)), 1e-12, 1e-10);
        }

        const QJsonArray ifft = obj.value(QStringLiteral("ifft")).toArray();
        QCOMPARE(static_cast<int>(got.ifft.size()), ifft.size());
        for (int i = 0; i < ifft.size(); ++i) {
            compareComplex(got.ifft[static_cast<std::size_t>(i)], jsonComplex(ifft.at(i)), 1e-10,
                           1e-8);
        }

        const QJsonArray mag = obj.value(QStringLiteral("ifft_magnitude")).toArray();
        for (int i = 0; i < mag.size(); ++i) {
            compareNumber(got.ifft_magnitude[static_cast<std::size_t>(i)], jsonNumber(mag.at(i)),
                          1e-10, 1e-8);
        }

        const QJsonArray dist = obj.value(QStringLiteral("distance_axis_m")).toArray();
        for (int i = 0; i < dist.size(); ++i) {
            compareNumber(got.distance_axis_m[static_cast<std::size_t>(i)], jsonNumber(dist.at(i)),
                          1e-12, 1e-12);
        }

        const QJsonArray step = obj.value(QStringLiteral("step_response")).toArray();
        QCOMPARE(static_cast<int>(got.step_response.size()), step.size());
        for (int i = 0; i < step.size(); ++i) {
            compareNumber(got.step_response[static_cast<std::size_t>(i)], jsonNumber(step.at(i)),
                          1e-8, 1e-7);
        }
    }
}

void TestTdr::complexArgmaxMatchesNumpy()
{
    const std::vector<nanovna::Complex> values{{0.1, 9.0}, {0.2, -4.0}, {0.2, 1.0}, {0.0, 8.0}};
    QCOMPARE(nanovna::numpyArgmaxComplex(values), 2);
}

void TestTdr::rejectsShortSweep()
{
    bool threw = false;
    try {
        static_cast<void>(nanovna::computeTdrLowpass(
            {{1, 0.0, 0.0}}, 0.66, nanovna::TdrWindow::Hanning, 256,
            nanovna::TdrFormat::MagZLowpass));
    } catch (const std::invalid_argument &) {
        threw = true;
    }
    QVERIFY(threw);
}

void TestTdr::bandpassAndBounds()
{
    const std::vector<nanovna::Datapoint> s11{
        {1000000, 0.2, -0.1},
        {2000000, 0.1, -0.2},
        {3000000, 0.0, -0.3},
    };
    const nanovna::TdrResult band = nanovna::computeTdrBandpass(
        s11, 0.66, nanovna::TdrWindow::Hanning, 64, nanovna::TdrFormat::ReflBandpass);
    QCOMPARE(band.format_name, QStringLiteral("Refl (bandpass)"));
    QCOMPARE(static_cast<int>(band.step_response.size()), 64);
    QVERIFY(band.step_response.front() >= 0.0);

    bool threw = false;
    try {
        static_cast<void>(nanovna::computeTdrLowpass(
            s11, 0.66, nanovna::TdrWindow::Hanning, 4, nanovna::TdrFormat::MagZLowpass));
    } catch (const std::invalid_argument &) {
        threw = true;
    }
    QVERIFY(threw);
}

QTEST_APPLESS_MAIN(TestTdr)
#include "test_tdr.moc"
