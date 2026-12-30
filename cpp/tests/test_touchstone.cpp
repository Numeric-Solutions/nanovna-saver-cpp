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

#include "core/Touchstone.hpp"
#include "golden_support.hpp"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <clocale>
#include <stdexcept>

namespace {

QString readTestFile(const QString &name)
{
    QFile file(QDir(testDataDir()).filePath(name));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

void compareSweepPrefix(const std::vector<nanovna::Datapoint> &actual, const QJsonArray &expected)
{
    QVERIFY(static_cast<int>(actual.size()) >= expected.size());
    for (int i = 0; i < expected.size(); ++i) {
        const nanovna::Datapoint want = jsonDatapoint(expected.at(i).toObject());
        QCOMPARE(actual[static_cast<std::size_t>(i)].freq_hz, want.freq_hz);
        compareNumber(actual[static_cast<std::size_t>(i)].re, want.re, 1e-12, 1e-9);
        compareNumber(actual[static_cast<std::size_t>(i)].im, want.im, 1e-12, 1e-9);
    }
}

}  // namespace

class TestTouchstone : public QObject
{
    Q_OBJECT

private slots:
    void goldenVectors();
    void roundTripSynthetic();
    void commentsAndResistance();
    void rejectsBadTokens();
    void boundsAndIoErrors();
    void localeIndependentWrite();
};

void TestTouchstone::goldenVectors()
{
    const QJsonObject root = loadGolden(QStringLiteral("touchstone_golden.json"));
    const QJsonArray cases = root.value(QStringLiteral("cases")).toArray();
    for (const QJsonValue &value : cases) {
        const QJsonObject obj = value.toObject();
        const QString id = obj.value(QStringLiteral("id")).toString();
        nanovna::Touchstone ts;
        if (obj.contains(QStringLiteral("input_text"))) {
            ts.loads(obj.value(QStringLiteral("input_text")).toString());
        } else {
            const QString source = obj.value(QStringLiteral("source")).toString();
            const QString name = source.section(QLatin1Char('/'), -1);
            ts.loads(readTestFile(name));
        }
        QCOMPARE(ts.opts.unit, obj.value(QStringLiteral("unit")).toString());
        QCOMPARE(ts.opts.format, obj.value(QStringLiteral("format")).toString());
        QCOMPARE(ts.opts.resistance, obj.value(QStringLiteral("resistance")).toInt());
        compareSweepPrefix(ts.s11(), obj.value(QStringLiteral("s11")).toArray());
        if (obj.value(QStringLiteral("kind")).toString() == QLatin1String("s2p")
            && obj.contains(QStringLiteral("s21"))) {
            compareSweepPrefix(ts.s21(), obj.value(QStringLiteral("s21")).toArray());
            compareSweepPrefix(ts.s12(), obj.value(QStringLiteral("s12")).toArray());
            compareSweepPrefix(ts.s22(), obj.value(QStringLiteral("s22")).toArray());
        }
        if (obj.contains(QStringLiteral("comments"))) {
            QCOMPARE(ts.comments, obj.value(QStringLiteral("comments")).toVariant().toStringList());
        }
        if (id.startsWith(QLatin1String("write_"))) {
            const int nr = obj.value(QStringLiteral("written_nr_params")).toInt();
            QCOMPARE(ts.saves(nr), obj.value(QStringLiteral("written")).toString());
        }
    }
}

void TestTouchstone::roundTripSynthetic()
{
    nanovna::Touchstone ts;
    ts.loads(QStringLiteral("# MHZ S RI R 75\n"
                            "10 0.1 -0.2\n"
                            "20 0.15 -0.18\n"));
    QCOMPARE(ts.opts.resistance, 75);
    const QString written = ts.saves(1);
    nanovna::Touchstone again;
    again.loads(written);
    QCOMPARE(again.s11().size(), ts.s11().size());
    compareNumber(again.s11()[0].re, ts.s11()[0].re);
    compareNumber(again.s11()[1].im, ts.s11()[1].im);
}

void TestTouchstone::commentsAndResistance()
{
    nanovna::Touchstone ts;
    ts.loads(QStringLiteral("! hello\n"
                            "# GHZ S MA R 50\n"
                            "1.0 0.5 0.0\n"));
    QCOMPARE(ts.comments.size(), 1);
    QCOMPARE(ts.s11().front().freq_hz, std::int64_t{1000000000});
    compareNumber(ts.s11().front().re, 0.5, 1e-12, 1e-12);
}

void TestTouchstone::rejectsBadTokens()
{
    nanovna::Touchstone ts;
    bool threw = false;
    try {
        ts.loads(QStringLiteral("# HZ S RI R 50\n1000000 0.1x -0.2\n"));
    } catch (const std::invalid_argument &) {
        threw = true;
    }
    QVERIFY(threw);

    threw = false;
    try {
        ts.loads(QStringLiteral("# HZ S RI R abc\n1000000 0.1 -0.2\n"));
    } catch (const std::invalid_argument &) {
        threw = true;
    }
    QVERIFY(threw);

    threw = false;
    try {
        ts.loads(QStringLiteral("# HZ S RI R 50\nnan 0.1 -0.2\n"));
    } catch (const std::invalid_argument &) {
        threw = true;
    }
    QVERIFY(threw);
}

void TestTouchstone::boundsAndIoErrors()
{
    nanovna::Touchstone empty;
    bool threw = false;
    try {
        static_cast<void>(empty.minFreq());
    } catch (const std::out_of_range &) {
        threw = true;
    }
    QVERIFY(threw);

    nanovna::Touchstone oneport;
    oneport.loads(QStringLiteral("# HZ S RI R 50\n1000000 0.1 -0.2\n"));
    threw = false;
    try {
        static_cast<void>(oneport.saves(4));
    } catch (const std::invalid_argument &) {
        threw = true;
    }
    QVERIFY(threw);

    QTemporaryDir missing_dir;
    QVERIFY(missing_dir.isValid());
    nanovna::Touchstone missing;
    missing.filename = missing_dir.filePath(QStringLiteral("nanovna-missing-touchstone-file.s1p"));
    threw = false;
    try {
        missing.load();
    } catch (const std::runtime_error &) {
        threw = true;
    }
    QVERIFY(threw);

    nanovna::Touchstone badwrite;
    badwrite.loads(QStringLiteral("# HZ S RI R 50\n1000000 0.1 -0.2\n"));
    badwrite.filename = QStringLiteral("/no/such/dir/out.s1p");
    threw = false;
    try {
        badwrite.save(1);
    } catch (const std::runtime_error &) {
        threw = true;
    }
    QVERIFY(threw);
}

void TestTouchstone::localeIndependentWrite()
{
    const char *previous = std::setlocale(LC_NUMERIC, "de_DE.UTF-8");
    if (previous == nullptr) {
        previous = std::setlocale(LC_NUMERIC, "de_DE");
    }
    nanovna::Touchstone ts;
    ts.loads(QStringLiteral("# HZ S RI R 50\n1000000 0.5 -0.25\n"));
    const QString written = ts.saves(1);
    if (previous != nullptr) {
        std::setlocale(LC_NUMERIC, "C");
    }
    QVERIFY(written.contains(QLatin1Char('.')));
    QVERIFY(!written.contains(QLatin1Char(',')));
}

QTEST_APPLESS_MAIN(TestTouchstone)
#include "test_touchstone.moc"
