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

#include "core/Formatting.hpp"
#include "core/SITools.hpp"
#include "golden_support.hpp"

#include <cstdint>

class TestSiTools : public QObject
{
    Q_OBJECT

private slots:
    void goldenVectors();
    void parseFailures();
    void strictFrequencyPrefixes();
    void extraFormatting();
    void highFrequencyParse();
    void halfEvenRounding();
    void ohmSymbol();
};

void TestSiTools::goldenVectors()
{
    const QJsonObject root = loadGolden(QStringLiteral("sitools_golden.json"));
    const QJsonArray cases = root.value(QStringLiteral("cases")).toArray();
    const nanovna::Format default_fmt{};
    const nanovna::Format short_fmt{.max_nr_digits = 4};
    const nanovna::Format sweep_fmt{.max_nr_digits = 9, .allow_strip = true};
    const nanovna::Format space_fmt{.space_str = QStringLiteral(" ")};
    const nanovna::Format parse_fmt{.parse_sloppy_unit = true,
                                    .parse_sloppy_kilo = true,
                                    .parse_clamp_min = 0.0};

    for (const QJsonValue &value : cases) {
        const QJsonObject obj = value.toObject();
        const QString kind = obj.value(QStringLiteral("kind")).toString();
        if (kind == QLatin1String("format")) {
            const double number = jsonNumber(obj.value(QStringLiteral("value")));
            QCOMPARE(nanovna::Value(number, QStringLiteral("Hz"), default_fmt).toString(),
                     obj.value(QStringLiteral("formatted")).toString());
            QCOMPARE(nanovna::Value(number, QStringLiteral("Hz"), short_fmt).toString(),
                     obj.value(QStringLiteral("formatted_short")).toString());
            QCOMPARE(nanovna::Value(number, QStringLiteral("Hz"), sweep_fmt).toString(),
                     obj.value(QStringLiteral("formatted_sweep")).toString());
            QCOMPARE(nanovna::Value(number, QStringLiteral("Hz"), space_fmt).toString(),
                     obj.value(QStringLiteral("formatted_space")).toString());
            QCOMPARE(nanovna::formatFrequency(number),
                     obj.value(QStringLiteral("format_frequency")).toString());
            QCOMPARE(nanovna::formatFrequencyShort(number),
                     obj.value(QStringLiteral("format_frequency_short")).toString());
        } else if (kind == QLatin1String("parse")) {
            const QString input = obj.value(QStringLiteral("input")).toString();
            nanovna::Value parsed(input, QStringLiteral("Hz"), parse_fmt);
            compareNumber(parsed.toDouble(), jsonNumber(obj.value(QStringLiteral("parsed"))));
            QCOMPARE(parsed.toString(), obj.value(QStringLiteral("formatted")).toString());
            QCOMPARE(nanovna::parseFrequency(input),
                     static_cast<std::int64_t>(
                         obj.value(QStringLiteral("parse_frequency")).toInteger()));
            compareNumber(nanovna::parseValue(input, QStringLiteral("Hz")),
                          jsonNumber(obj.value(QStringLiteral("parse_value"))));
        }
    }
}

void TestSiTools::parseFailures()
{
    QCOMPARE(nanovna::parseFrequency(QStringLiteral("not-a-frequency")), std::int64_t{-1});
    QCOMPARE(nanovna::parseValue(QStringLiteral("bogus")), 0.0);
}

void TestSiTools::strictFrequencyPrefixes()
{
    QCOMPARE(nanovna::parseFrequency(QStringLiteral("5M")), std::int64_t{5000000});
    QCOMPARE(nanovna::parseFrequency(QStringLiteral("5k")), std::int64_t{5000});
    QCOMPARE(nanovna::parseFrequency(QStringLiteral("5K")), std::int64_t{-1});
    QCOMPARE(nanovna::parseFrequency(QStringLiteral("5g")), std::int64_t{-1});
    QCOMPARE(nanovna::parseFrequency(QStringLiteral("5m")), std::int64_t{-1});
    QVERIFY(nanovna::parseFrequencyHz(QStringLiteral("5m")).has_value());
    QCOMPARE(*nanovna::parseFrequencyHz(QStringLiteral("5m")), 0.005);
    QCOMPARE(nanovna::frequencyPrefixHint(QStringLiteral("5K")),
             QStringLiteral("'K' is not a recognized prefix; use lowercase 'k' for kilo"));
    QCOMPARE(nanovna::frequencyPrefixHint(QStringLiteral("5g")),
             QStringLiteral("'g' is not a recognized prefix; use 'G' for giga"));
    QCOMPARE(nanovna::parseFrequency(QStringLiteral("0.7")), std::int64_t{-1});
    QVERIFY(nanovna::parseFrequencyHz(QStringLiteral("0.7")).has_value());
    QCOMPARE(*nanovna::parseFrequencyHz(QStringLiteral("0.7")), 0.7);
    QCOMPARE(nanovna::parseFrequency(QStringLiteral("5T")), std::int64_t{-1});
    QCOMPARE(nanovna::parseFrequency(QStringLiteral("5P")), std::int64_t{-1});
    QCOMPARE(nanovna::parseFrequency(QStringLiteral("5E")), std::int64_t{-1});
    QCOMPARE(nanovna::parseFrequency(QStringLiteral("5u")), std::int64_t{-1});
    QCOMPARE(nanovna::frequencyPrefixHint(QStringLiteral("5T")),
             QStringLiteral("'T' is not a recognized prefix; use k, M, G, or m"));
    QCOMPARE(nanovna::frequencyPrefixHint(QStringLiteral("5u")),
             QStringLiteral("'u' is not a recognized prefix; use k, M, G, or m"));
}

void TestSiTools::extraFormatting()
{
    QCOMPARE(nanovna::formatFrequency(1234567), QStringLiteral("1.23457MHz"));
    QCOMPARE(nanovna::Value(0).toString(), QStringLiteral("0.00000"));
    QCOMPARE(nanovna::Value(1).toString(), QStringLiteral("1.00000"));
    QCOMPARE(nanovna::Value(10).toString(), QStringLiteral("10.0000"));
    QCOMPARE(nanovna::Value(100).toString(), QStringLiteral("100.000"));
}

void TestSiTools::highFrequencyParse()
{
    QCOMPARE(nanovna::parseFrequency(QStringLiteral("2.4GHz")), std::int64_t{2400000000});
    QCOMPARE(nanovna::parseFrequency(QStringLiteral("6.3GHz")), std::int64_t{6300000000});
    QCOMPARE(nanovna::Value(QStringLiteral("2.5Hz"), QStringLiteral("Hz")).toInt(),
             std::int64_t{2});
    QCOMPARE(nanovna::Value(QStringLiteral("3.5Hz"), QStringLiteral("Hz")).toInt(),
             std::int64_t{4});
}

void TestSiTools::halfEvenRounding()
{
    QCOMPARE(nanovna::formatFrequency(355218500), QStringLiteral("355.219MHz"));
}

void TestSiTools::ohmSymbol()
{
    const QString text = nanovna::formatResistance(50.0);
    QVERIFY(text.contains(QChar(0x2126)));
    QVERIFY(!text.contains(QChar(0x03A9)));
    QCOMPARE(nanovna::formatResistance(-1.0), QStringLiteral("- ") + QChar(0x2126));
}

QTEST_APPLESS_MAIN(TestSiTools)
#include "test_sitools.moc"
