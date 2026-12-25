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

#include "core/version.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QString>
#include <QStringList>
#include <QtTest>

namespace {

QString goldenDir()
{
    return QString::fromUtf8(NANOVNA_GOLDEN_DIR);
}

QJsonObject loadGolden(const QString &fileName)
{
    const QString path = QDir(goldenDir()).filePath(fileName);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        QTest::qFail(qPrintable(QStringLiteral("failed to open %1: %2")
                                    .arg(path, file.errorString())),
                     __FILE__,
                     __LINE__);
        return {};
    }
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError) {
        QTest::qFail(qPrintable(QStringLiteral("JSON parse failed for %1: %2")
                                    .arg(path, error.errorString())),
                     __FILE__,
                     __LINE__);
        return {};
    }
    if (!doc.isObject()) {
        QTest::qFail(qPrintable(QStringLiteral("golden JSON is not an object: %1")
                                    .arg(path)),
                     __FILE__,
                     __LINE__);
        return {};
    }
    return doc.object();
}

void requireEnvelope(const QJsonObject &root, const QString &moduleName)
{
    QVERIFY2(!root.isEmpty(), "golden JSON failed to parse as an object");
    QCOMPARE(root.value(QStringLiteral("schema_version")).toInt(), 1);
    QCOMPARE(root.value(QStringLiteral("module")).toString(), moduleName);
    QCOMPARE(root.value(QStringLiteral("license")).toString(),
             QStringLiteral("GPL-3.0-or-later"));
    QVERIFY(root.value(QStringLiteral("cases")).isArray());
    QVERIFY2(root.value(QStringLiteral("cases")).toArray().size() > 0,
             "golden file must contain at least one case");
}

void requireCaseIds(const QJsonArray &cases)
{
    for (const QJsonValue &value : cases) {
        QVERIFY(value.isObject());
        const QJsonObject obj = value.toObject();
        QVERIFY(obj.contains(QStringLiteral("id")));
        QVERIFY(!obj.value(QStringLiteral("id")).toString().isEmpty());
    }
}

}  // namespace

class TestGoldenLoader : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void coreMetadata();
    void loadRftools();
    void loadSitools();
    void loadTouchstone();
    void loadCalibration();
    void loadTdr();
    void loadAnalysis();
};

void TestGoldenLoader::initTestCase()
{
    QVERIFY2(QDir(goldenDir()).exists(), qPrintable(goldenDir()));
}

void TestGoldenLoader::coreMetadata()
{
    QCOMPARE(nanovna::coreLicense(), QStringLiteral("GPL-3.0-or-later"));
    QVERIFY(!nanovna::coreVersion().isEmpty());
}

void TestGoldenLoader::loadRftools()
{
    const QJsonObject root = loadGolden(QStringLiteral("rftools_golden.json"));
    requireEnvelope(root, QStringLiteral("RFTools"));
    const QJsonArray cases = root.value(QStringLiteral("cases")).toArray();
    requireCaseIds(cases);
    QVERIFY(cases.size() >= 8);

    bool sawImpedance = false;
    bool sawVswr = false;
    bool sawGroupDelay = false;
    bool sawEdge = false;
    for (const QJsonValue &value : cases) {
        const QJsonObject obj = value.toObject();
        const QString id = obj.value(QStringLiteral("id")).toString();
        if (id.startsWith(QStringLiteral("impedance_"))) {
            sawImpedance = true;
            QVERIFY(obj.contains(QStringLiteral("impedance")));
        }
        if (id.startsWith(QStringLiteral("vswr_"))) {
            sawVswr = true;
        }
        if (id == QStringLiteral("group_delay_sweep")) {
            sawGroupDelay = true;
            QVERIFY(obj.value(QStringLiteral("delays_s")).isArray());
        }
        if (id.startsWith(QStringLiteral("gamma_edge_"))) {
            sawEdge = true;
        }
    }
    QVERIFY(sawImpedance);
    QVERIFY(sawVswr);
    QVERIFY(sawGroupDelay);
    QVERIFY(sawEdge);
}

void TestGoldenLoader::loadSitools()
{
    const QJsonObject root = loadGolden(QStringLiteral("sitools_golden.json"));
    requireEnvelope(root, QStringLiteral("SITools"));
    const QJsonArray cases = root.value(QStringLiteral("cases")).toArray();
    requireCaseIds(cases);
    QVERIFY(cases.size() >= 6);

    bool sawFormat = false;
    bool sawParse = false;
    for (const QJsonValue &value : cases) {
        const QJsonObject obj = value.toObject();
        if (obj.contains(QStringLiteral("formatted"))) {
            sawFormat = true;
        }
        if (obj.contains(QStringLiteral("parsed"))) {
            sawParse = true;
        }
    }
    QVERIFY(sawFormat);
    QVERIFY(sawParse);
}

void TestGoldenLoader::loadTouchstone()
{
    const QJsonObject root = loadGolden(QStringLiteral("touchstone_golden.json"));
    requireEnvelope(root, QStringLiteral("Touchstone"));
    const QJsonArray cases = root.value(QStringLiteral("cases")).toArray();
    requireCaseIds(cases);

    QStringList formats;
    QStringList units;
    bool sawS1p = false;
    bool sawS2p = false;
    bool sawWrite = false;
    for (const QJsonValue &value : cases) {
        const QJsonObject obj = value.toObject();
        formats << obj.value(QStringLiteral("format")).toString().toLower();
        units << obj.value(QStringLiteral("unit")).toString().toLower();
        const QString kind = obj.value(QStringLiteral("kind")).toString();
        if (kind == QStringLiteral("s1p")) {
            sawS1p = true;
        }
        if (kind == QStringLiteral("s2p")) {
            sawS2p = true;
        }
        QVERIFY(obj.contains(QStringLiteral("unit")));
        QVERIFY(obj.contains(QStringLiteral("format")));
        QVERIFY(obj.contains(QStringLiteral("resistance")));
        if (obj.value(QStringLiteral("id")).toString().startsWith(QStringLiteral("write_"))) {
            sawWrite = true;
            QVERIFY(obj.value(QStringLiteral("written")).isString());
            QVERIFY(!obj.value(QStringLiteral("written")).toString().isEmpty());
        } else {
            QVERIFY2(!obj.contains(QStringLiteral("written")),
                     "parse cases should omit duplicated Touchstone write dumps");
        }
        QVERIFY(obj.value(QStringLiteral("s11")).isArray());
        QVERIFY(obj.value(QStringLiteral("s11")).toArray().size() > 0);
    }
    QVERIFY(sawS1p);
    QVERIFY(sawS2p);
    QVERIFY(sawWrite);
    QVERIFY(formats.contains(QStringLiteral("ri")));
    QVERIFY(formats.contains(QStringLiteral("ma")));
    QVERIFY(formats.contains(QStringLiteral("db")));
    QVERIFY(units.contains(QStringLiteral("hz")));
    QVERIFY(units.contains(QStringLiteral("khz")));
    QVERIFY(units.contains(QStringLiteral("mhz")));
    QVERIFY(units.contains(QStringLiteral("ghz")));
}

void TestGoldenLoader::loadCalibration()
{
    const QJsonObject root = loadGolden(QStringLiteral("calibration_golden.json"));
    requireEnvelope(root, QStringLiteral("Calibration"));
    const QJsonArray cases = root.value(QStringLiteral("cases")).toArray();
    requireCaseIds(cases);

    bool sawSol = false;
    bool sawSolt = false;
    for (const QJsonValue &value : cases) {
        const QJsonObject obj = value.toObject();
        const QString kind = obj.value(QStringLiteral("kind")).toString();
        QVERIFY(obj.value(QStringLiteral("frequencies_hz")).isArray());
        QVERIFY(obj.value(QStringLiteral("corrected_s11")).isArray());
        if (kind == QStringLiteral("sol_1port")) {
            sawSol = true;
            QVERIFY(obj.value(QStringLiteral("open")).isArray());
            QVERIFY(obj.value(QStringLiteral("short")).isArray());
            QVERIFY(obj.value(QStringLiteral("load")).isArray());
        }
        if (kind == QStringLiteral("solt_2port")) {
            sawSolt = true;
            QVERIFY(obj.value(QStringLiteral("isolation")).isArray());
            QVERIFY(obj.value(QStringLiteral("through")).isArray());
            QVERIFY(obj.value(QStringLiteral("corrected_s21")).isArray());
        }
    }
    QVERIFY(sawSol);
    QVERIFY(sawSolt);
}

void TestGoldenLoader::loadTdr()
{
    const QJsonObject root = loadGolden(QStringLiteral("tdr_golden.json"));
    requireEnvelope(root, QStringLiteral("TDR"));
    const QJsonArray cases = root.value(QStringLiteral("cases")).toArray();
    requireCaseIds(cases);
    QVERIFY(cases.size() >= 2);
    QVERIFY(root.value(QStringLiteral("notes")).toString().contains(
        QStringLiteral("np.argmax")));

    bool sawShort = false;
    bool sawOpen = false;
    for (const QJsonValue &value : cases) {
        const QJsonObject obj = value.toObject();
        QVERIFY(obj.value(QStringLiteral("s11")).isArray());
        QVERIFY(obj.value(QStringLiteral("s11")).toArray().size() >= 2);
        QVERIFY(obj.value(QStringLiteral("windowed_s11")).isArray());
        QVERIFY(obj.value(QStringLiteral("ifft_magnitude")).isArray());
        QVERIFY(obj.value(QStringLiteral("step_response")).isArray());
        QVERIFY(obj.value(QStringLiteral("distance_axis_m")).isArray());
        QVERIFY(obj.contains(QStringLiteral("velocity_factor")));
        QVERIFY(obj.contains(QStringLiteral("cable_length_m")));
        QCOMPARE(obj.value(QStringLiteral("ifft_magnitude")).toArray().size(),
                 obj.value(QStringLiteral("distance_axis_m")).toArray().size());
        const QString termination = obj.value(QStringLiteral("termination")).toString();
        if (termination == QStringLiteral("delayed_short")) {
            sawShort = true;
        }
        if (termination == QStringLiteral("delayed_open")) {
            sawOpen = true;
        }
    }
    QVERIFY(sawShort);
    QVERIFY(sawOpen);
}

void TestGoldenLoader::loadAnalysis()
{
    const QJsonObject root = loadGolden(QStringLiteral("analysis_golden.json"));
    requireEnvelope(root, QStringLiteral("Analysis"));
    const QJsonArray cases = root.value(QStringLiteral("cases")).toArray();
    requireCaseIds(cases);
    QVERIFY(cases.size() >= 3);
}

QTEST_MAIN(TestGoldenLoader)
#include "test_golden_loader.moc"
