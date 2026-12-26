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

#include "core/Export.hpp"

#include <QFile>
#include <QLocale>
#include <QStringList>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>
#include <limits>
#include <vector>

#ifdef NANOVNA_ENABLE_IGOR_H5XP
#include <hdf5.h>
#endif

class TestExport : public QObject
{
    Q_OBJECT

private slots:
    void csvOnePort();
    void csvTwoPort();
    void csvLocaleIndependent();
    void csvNanInf();
    void csvEmptySweepDoesNotTruncate();
    void itxOnePort();
    void itxTwoPort();
    void itxEmptySweepDoesNotTruncate();
    void itxInfNanFormatting();
    void itxUniformAndUnevenScaling();
    void csvShortestRoundTrip();
    void h5xpSupportFlag();
    void h5xpRootExperimentAttributes();
    void h5xpOnePort();
    void h5xpTwoPort();
    void h5xpEmptySweepDoesNotTruncate();
    void h5xpUniformAndUnevenScaling();
    void h5xpOverwritePreservesExistingOnFailure();
};

namespace {

nanovna::SweepExportData onePortSweep()
{
    nanovna::SweepExportData sweep;
    sweep.s11 = {
        {1000000, 0.2, -0.1},
        {2000000, 0.0, 0.0},
        {3000000, 1.0, 0.0},
    };
    sweep.note = QStringLiteral("unit-test 1-port");
    return sweep;
}

nanovna::SweepExportData twoPortSweep()
{
    nanovna::SweepExportData sweep = onePortSweep();
    sweep.s21 = {
        {1000000, 0.5, 0.1},
        {2000000, 0.25, -0.05},
        {3000000, 0.1, 0.0},
    };
    sweep.note = QStringLiteral("unit-test 2-port");
    return sweep;
}

QString readAll(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

void writeSentinel(const QString &path)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
    file.write("ORIGINAL");
}

}  // namespace

void TestExport::csvOnePort()
{
    const QString text = nanovna::csvExportText(onePortSweep());
    QVERIFY(text.startsWith(QStringLiteral(
        "Frequency_Hz,S11_Re,S11_Im,S11_dB,S11_Phase_deg,S11_VSWR,S11_R_Ohm,S11_X_Ohm\n")));
    QVERIFY(!text.contains(QStringLiteral("S21_Re")));
    QVERIFY(text.contains(QStringLiteral("1000000,0.2,-0.1")));
    const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QCOMPARE(lines.size(), 4);
}

void TestExport::csvTwoPort()
{
    const QString text = nanovna::csvExportText(twoPortSweep());
    QVERIFY(text.contains(QStringLiteral("S21_Re,S21_Im,S21_dB,S21_Phase_deg")));
    QVERIFY(text.contains(QStringLiteral("0.5,0.1")));
}

void TestExport::csvLocaleIndependent()
{
    const QLocale previous = QLocale();
    QLocale::setDefault(QLocale(QLocale::German, QLocale::Germany));
    const QString text = nanovna::csvExportText(onePortSweep());
    QLocale::setDefault(previous);
    QVERIFY(text.contains(QStringLiteral("0.2")));
    QVERIFY(!text.contains(QStringLiteral("0,2")));
}

void TestExport::csvNanInf()
{
    nanovna::SweepExportData sweep;
    sweep.s11 = {{1000000, std::numeric_limits<double>::quiet_NaN(),
                  std::numeric_limits<double>::infinity()}};
    const QString text = nanovna::csvExportText(sweep);
    QVERIFY(text.contains(QStringLiteral("NaN")));
    QVERIFY(text.contains(QStringLiteral("Infinity")));
}

void TestExport::csvEmptySweepDoesNotTruncate()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("keep.csv"));
    writeSentinel(path);
    QString error;
    QVERIFY(!nanovna::exportCsv(path, {}, &error));
    QVERIFY(error.contains(QStringLiteral("No sweep")));
    QCOMPARE(readAll(path), QStringLiteral("ORIGINAL"));

    QVERIFY(nanovna::exportCsv(path, onePortSweep(), &error));
    QVERIFY(readAll(path).startsWith(QStringLiteral("Frequency_Hz")));
}

void TestExport::itxOnePort()
{
    const QString text = nanovna::igorItxExportText(onePortSweep());
    QVERIFY(text.startsWith(QStringLiteral("IGOR\n")));
    QVERIFY(text.contains(QStringLiteral("WAVES/D Freq_Hz")));
    QVERIFY(text.contains(QStringLiteral("WAVES/D S11_dB")));
    QVERIFY(text.contains(QStringLiteral("WAVES/D S11_Phase_deg")));
    QVERIFY(text.contains(QStringLiteral("WAVES/D S11_VSWR")));
    QVERIFY(text.contains(QStringLiteral("WAVES/D S11_R")));
    QVERIFY(text.contains(QStringLiteral("WAVES/D S11_X")));
    QVERIFY(text.contains(QStringLiteral("WAVES/C/D S11")));
    QVERIFY(text.contains(QStringLiteral("\"Hz\"")));
    QVERIFY(text.contains(QStringLiteral("\"dB\"")));
    QVERIFY(text.contains(QStringLiteral("\"deg\"")));
    QVERIFY(text.contains(QStringLiteral("\"Ohm\"")));
    QVERIFY(text.contains(QStringLiteral("X Note")));
    QVERIFY(!text.contains(QStringLiteral("WAVES/C/D S21")));
}

void TestExport::itxTwoPort()
{
    const QString text = nanovna::igorItxExportText(twoPortSweep());
    QVERIFY(text.contains(QStringLiteral("WAVES/D S21_dB")));
    QVERIFY(text.contains(QStringLiteral("WAVES/D S21_Phase_deg")));
    QVERIFY(text.contains(QStringLiteral("WAVES/C/D S21")));
}

void TestExport::itxInfNanFormatting()
{
    nanovna::SweepExportData sweep;
    sweep.s11 = {{1000000, std::numeric_limits<double>::quiet_NaN(),
                  std::numeric_limits<double>::infinity()},
                 {2000000, -std::numeric_limits<double>::infinity(), 0.0}};
    const QString text = nanovna::igorItxExportText(sweep);
    QVERIFY(text.contains(QStringLiteral("NaN")));
    QVERIFY(text.contains(QStringLiteral("INF")));
    QVERIFY(text.contains(QStringLiteral("-INF")));
    QVERIFY(!text.contains(QStringLiteral("Infinity")));
    QVERIFY(text.endsWith(QStringLiteral("\n\n")));
}

void TestExport::itxUniformAndUnevenScaling()
{
    const QString uniform = nanovna::igorItxExportText(onePortSweep());
    QVERIFY(uniform.contains(QStringLiteral("X SetScale/P x ")));
    QVERIFY(uniform.contains(QStringLiteral(",\"Hz\", Freq_Hz")));

    nanovna::SweepExportData uneven = onePortSweep();
    uneven.s11[2].freq_hz = 4500000;
    const QString text = nanovna::igorItxExportText(uneven);
    QVERIFY(text.contains(QStringLiteral("X SetScale d 0,0,\"Hz\", Freq_Hz")));
    QVERIFY(!text.contains(QStringLiteral("X SetScale/P x")));
}

void TestExport::csvShortestRoundTrip()
{
    nanovna::SweepExportData sweep;
    sweep.s11 = {{1000000, 0.1, 0.2}};
    const QString text = nanovna::csvExportText(sweep);
    QVERIFY(text.contains(QStringLiteral("0.1")));
    QVERIFY(!text.contains(QStringLiteral("0.10000000000000001")));
}

void TestExport::itxEmptySweepDoesNotTruncate()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("keep.itx"));
    writeSentinel(path);
    QString error;
    QVERIFY(!nanovna::exportIgorItx(path, {}, &error));
    QCOMPARE(readAll(path), QStringLiteral("ORIGINAL"));
}

void TestExport::h5xpSupportFlag()
{
#ifdef NANOVNA_ENABLE_IGOR_H5XP
    QVERIFY(nanovna::isIgorH5xpSupported());
#else
    QVERIFY(!nanovna::isIgorH5xpSupported());
    QString error;
    QVERIFY(!nanovna::exportIgorH5xp(QStringLiteral("unused.h5xp"), onePortSweep(), &error));
#endif
}

#ifdef NANOVNA_ENABLE_IGOR_H5XP
namespace {

std::int32_t readIntAttr(hid_t object, const char *name)
{
    const hid_t attr = H5Aopen(object, name, H5P_DEFAULT);
    if (attr < 0) {
        return std::numeric_limits<std::int32_t>::min();
    }
    std::int32_t value = 0;
    H5Aread(attr, H5T_NATIVE_INT32, &value);
    H5Aclose(attr);
    return value;
}

double readDoubleAttr(hid_t object, const char *name)
{
    const hid_t attr = H5Aopen(object, name, H5P_DEFAULT);
    if (attr < 0) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    double value = 0.0;
    H5Aread(attr, H5T_NATIVE_DOUBLE, &value);
    H5Aclose(attr);
    return value;
}

QString readVlenStringAttr(hid_t object, const char *name)
{
    const hid_t attr = H5Aopen(object, name, H5P_DEFAULT);
    if (attr < 0) {
        return {};
    }
    const hid_t type = H5Aget_type(attr);
    char *value = nullptr;
    H5Aread(attr, type, &value);
    const QString text = QString::fromUtf8(value != nullptr ? value : "");
    if (value != nullptr) {
        H5free_memory(value);
    }
    H5Tclose(type);
    H5Aclose(attr);
    return text;
}

bool verifyScalarAttrSpace(hid_t attr)
{
    const hid_t space = H5Aget_space(attr);
    if (!QTest::qVerify(space >= 0, "space >= 0", "attribute dataspace", __FILE__, __LINE__)) {
        return false;
    }
    if (!QTest::qCompare(H5Sget_simple_extent_type(space), H5S_SCALAR, "extent", "H5S_SCALAR",
                         __FILE__, __LINE__)) {
        H5Sclose(space);
        return false;
    }
    return QTest::qVerify(H5Sclose(space) >= 0, "H5Sclose(space) >= 0", "close dataspace", __FILE__,
                          __LINE__);
}

bool verifyVlenUtf8StringAttr(hid_t object, const char *name, const QString &expected)
{
    if (!QTest::qVerify(H5Aexists(object, name) > 0, "H5Aexists > 0", name, __FILE__, __LINE__)) {
        return false;
    }
    const hid_t attr = H5Aopen(object, name, H5P_DEFAULT);
    if (!QTest::qVerify(attr >= 0, "attr >= 0", name, __FILE__, __LINE__)) {
        return false;
    }
    const hid_t type = H5Aget_type(attr);
    if (!QTest::qVerify(type >= 0, "type >= 0", name, __FILE__, __LINE__)) {
        H5Aclose(attr);
        return false;
    }
    const bool ok = QTest::qCompare(H5Tget_class(type), H5T_STRING, "class", "H5T_STRING", __FILE__,
                                    __LINE__)
        && QTest::qVerify(H5Tis_variable_str(type) > 0, "variable UTF-8 string", name, __FILE__,
                          __LINE__)
        && QTest::qCompare(H5Tget_cset(type), H5T_CSET_UTF8, "cset", "H5T_CSET_UTF8", __FILE__,
                           __LINE__)
        && verifyScalarAttrSpace(attr)
        && QTest::qCompare(readVlenStringAttr(object, name), expected, "value", "expected", __FILE__,
                           __LINE__);
    H5Tclose(type);
    H5Aclose(attr);
    return ok;
}

bool verifyInt32Attr(hid_t object, const char *name, std::int32_t expected)
{
    if (!QTest::qVerify(H5Aexists(object, name) > 0, "H5Aexists > 0", name, __FILE__, __LINE__)) {
        return false;
    }
    const hid_t attr = H5Aopen(object, name, H5P_DEFAULT);
    if (!QTest::qVerify(attr >= 0, "attr >= 0", name, __FILE__, __LINE__)) {
        return false;
    }
    const hid_t type = H5Aget_type(attr);
    if (!QTest::qVerify(type >= 0, "type >= 0", name, __FILE__, __LINE__)) {
        H5Aclose(attr);
        return false;
    }
    const bool ok = QTest::qCompare(H5Tget_class(type), H5T_INTEGER, "class", "H5T_INTEGER",
                                    __FILE__, __LINE__)
        && QTest::qCompare(static_cast<int>(H5Tget_size(type)), 4, "size", "4", __FILE__, __LINE__)
        && verifyScalarAttrSpace(attr)
        && QTest::qCompare(readIntAttr(object, name), expected, "value", "expected", __FILE__,
                           __LINE__);
    H5Tclose(type);
    H5Aclose(attr);
    return ok;
}

bool verifyFloat64Attr(hid_t object, const char *name, double expected)
{
    if (!QTest::qVerify(H5Aexists(object, name) > 0, "H5Aexists > 0", name, __FILE__, __LINE__)) {
        return false;
    }
    const hid_t attr = H5Aopen(object, name, H5P_DEFAULT);
    if (!QTest::qVerify(attr >= 0, "attr >= 0", name, __FILE__, __LINE__)) {
        return false;
    }
    const hid_t type = H5Aget_type(attr);
    if (!QTest::qVerify(type >= 0, "type >= 0", name, __FILE__, __LINE__)) {
        H5Aclose(attr);
        return false;
    }
    const bool ok = QTest::qCompare(H5Tget_class(type), H5T_FLOAT, "class", "H5T_FLOAT", __FILE__,
                                    __LINE__)
        && QTest::qCompare(static_cast<int>(H5Tget_size(type)), 8, "size", "8", __FILE__, __LINE__)
        && verifyScalarAttrSpace(attr)
        && QTest::qCompare(readDoubleAttr(object, name), expected, "value", "expected", __FILE__,
                           __LINE__);
    H5Tclose(type);
    H5Aclose(attr);
    return ok;
}

bool verifyRootExperimentAttributes(hid_t file)
{
    return verifyVlenUtf8StringAttr(file, "IGORPlatform", QStringLiteral("Windows"))
        && verifyVlenUtf8StringAttr(file, "IGORArchitecture", QStringLiteral("Intel"))
        && verifyInt32Attr(file, "IGORAppBits", 64)
        && verifyVlenUtf8StringAttr(file, "IGORSystemTextEncodingName",
                                    QStringLiteral("Windows-1252"))
        && verifyInt32Attr(file, "IGORSystemTextEncodingCode", 3)
        && verifyVlenUtf8StringAttr(file, "IGORFileVersion", QStringLiteral("9.0.5.1"))
        && verifyFloat64Attr(file, "IGORVersion", 9.05)
        && verifyFloat64Attr(file, "IGORRequiredVersion", 9.0)
        && verifyVlenUtf8StringAttr(
            file, "IGORRequiredVersionReason",
            QStringLiteral(
                "Versions of Igor Pro before 9.00 do not support loading experiments from HDF5 experiment files."))
        && verifyInt32Attr(file, "IGORBuildNumber", 56551)
        && verifyInt32Attr(file, "IGORRequiredBuildNumber", 0)
        && verifyVlenUtf8StringAttr(file, "IGORDefaultFont", QStringLiteral("Tahoma"));
}

QString readNoteAttr(hid_t object)
{
    const hid_t attr = H5Aopen(object, "IGORWaveNote", H5P_DEFAULT);
    if (attr < 0) {
        return {};
    }
    const hid_t type = H5Aget_type(attr);
    const std::size_t size = H5Tget_size(type);
    std::vector<char> buffer(size + 1, '\0');
    H5Aread(attr, type, buffer.data());
    H5Tclose(type);
    H5Aclose(attr);
    return QString::fromUtf8(buffer.data());
}

QStringList readUnitsAttr(hid_t object)
{
    const hid_t attr = H5Aopen(object, "IGORWaveUnits", H5P_DEFAULT);
    if (attr < 0) {
        return {};
    }
    const hid_t type = H5Aget_type(attr);
    const hid_t space = H5Aget_space(attr);
    char *values[2] = {nullptr, nullptr};
    H5Aread(attr, type, values);
    QStringList units;
    units << QString::fromUtf8(values[0] != nullptr ? values[0] : "");
    units << QString::fromUtf8(values[1] != nullptr ? values[1] : "");
    H5Dvlen_reclaim(type, space, H5P_DEFAULT, values);
    H5Sclose(space);
    H5Tclose(type);
    H5Aclose(attr);
    return units;
}

std::vector<double> readScalingAttr(hid_t object)
{
    const hid_t attr = H5Aopen(object, "IGORWaveScaling", H5P_DEFAULT);
    if (attr < 0) {
        return {};
    }
    const hid_t space = H5Aget_space(attr);
    hsize_t dims[2] = {0, 0};
    H5Sget_simple_extent_dims(space, dims, nullptr);
    std::vector<double> values(static_cast<std::size_t>(dims[0] * dims[1]), 0.0);
    H5Aread(attr, H5T_NATIVE_DOUBLE, values.data());
    H5Sclose(space);
    H5Aclose(attr);
    return values;
}

bool verifyWaveUnitsAttr(hid_t object, const QString &data_units, const QString &x_units)
{
    if (!QTest::qVerify(H5Aexists(object, "IGORWaveUnits") > 0, "IGORWaveUnits exists", "",
                        __FILE__, __LINE__)) {
        return false;
    }
    const hid_t attr = H5Aopen(object, "IGORWaveUnits", H5P_DEFAULT);
    if (!QTest::qVerify(attr >= 0, "attr >= 0", "IGORWaveUnits", __FILE__, __LINE__)) {
        return false;
    }
    const hid_t type = H5Aget_type(attr);
    const hid_t space = H5Aget_space(attr);
    hsize_t dims[1] = {0};
    if (space >= 0) {
        H5Sget_simple_extent_dims(space, dims, nullptr);
    }
    const QStringList units = readUnitsAttr(object);
    const bool ok = QTest::qVerify(type >= 0, "type >= 0", "IGORWaveUnits", __FILE__, __LINE__)
        && QTest::qCompare(H5Tget_class(type), H5T_STRING, "class", "H5T_STRING", __FILE__,
                           __LINE__)
        && QTest::qVerify(H5Tis_variable_str(type) > 0, "variable UTF-8 strings", "IGORWaveUnits",
                          __FILE__, __LINE__)
        && QTest::qCompare(H5Tget_cset(type), H5T_CSET_UTF8, "cset", "H5T_CSET_UTF8", __FILE__,
                           __LINE__)
        && QTest::qVerify(space >= 0, "space >= 0", "IGORWaveUnits", __FILE__, __LINE__)
        && QTest::qCompare(H5Sget_simple_extent_ndims(space), 1, "ndims", "1", __FILE__, __LINE__)
        && QTest::qCompare(static_cast<int>(dims[0]), 2, "count", "2", __FILE__, __LINE__)
        && QTest::qCompare(units.size(), 2, "units.size", "2", __FILE__, __LINE__)
        && QTest::qCompare(units.value(0), data_units, "data units", "expected", __FILE__,
                           __LINE__)
        && QTest::qCompare(units.value(1), x_units, "x units", "expected", __FILE__, __LINE__);
    if (space >= 0) {
        H5Sclose(space);
    }
    if (type >= 0) {
        H5Tclose(type);
    }
    H5Aclose(attr);
    return ok;
}

bool verifyWaveScalingAttr(hid_t object, double x_delta, double x_offset)
{
    if (!QTest::qVerify(H5Aexists(object, "IGORWaveScaling") > 0, "IGORWaveScaling exists", "",
                        __FILE__, __LINE__)) {
        return false;
    }
    const hid_t attr = H5Aopen(object, "IGORWaveScaling", H5P_DEFAULT);
    if (!QTest::qVerify(attr >= 0, "attr >= 0", "IGORWaveScaling", __FILE__, __LINE__)) {
        return false;
    }
    const hid_t type = H5Aget_type(attr);
    const hid_t space = H5Aget_space(attr);
    hsize_t dims[2] = {0, 0};
    if (space >= 0) {
        H5Sget_simple_extent_dims(space, dims, nullptr);
    }
    const std::vector<double> scaling = readScalingAttr(object);
    const bool ok = QTest::qVerify(type >= 0, "type >= 0", "IGORWaveScaling", __FILE__, __LINE__)
        && QTest::qCompare(H5Tget_class(type), H5T_FLOAT, "class", "H5T_FLOAT", __FILE__, __LINE__)
        && QTest::qCompare(static_cast<int>(H5Tget_size(type)), 8, "size", "8", __FILE__, __LINE__)
        && QTest::qVerify(space >= 0, "space >= 0", "IGORWaveScaling", __FILE__, __LINE__)
        && QTest::qCompare(H5Sget_simple_extent_ndims(space), 2, "ndims", "2", __FILE__, __LINE__)
        && QTest::qCompare(static_cast<int>(dims[0]), 2, "rows", "2", __FILE__, __LINE__)
        && QTest::qCompare(static_cast<int>(dims[1]), 2, "cols", "2", __FILE__, __LINE__)
        && QTest::qCompare(static_cast<int>(scaling.size()), 4, "scaling.size", "4", __FILE__,
                           __LINE__)
        && QTest::qCompare(scaling[0], 0.0, "data delta", "0", __FILE__, __LINE__)
        && QTest::qCompare(scaling[1], 0.0, "data offset", "0", __FILE__, __LINE__)
        && QTest::qCompare(scaling[2], x_delta, "x delta", "expected", __FILE__, __LINE__)
        && QTest::qCompare(scaling[3], x_offset, "x offset", "expected", __FILE__, __LINE__);
    if (space >= 0) {
        H5Sclose(space);
    }
    if (type >= 0) {
        H5Tclose(type);
    }
    H5Aclose(attr);
    return ok;
}

bool verifyFloat64Dataset(hid_t dataset, int expected_points)
{
    const hid_t type = H5Dget_type(dataset);
    const hid_t space = H5Dget_space(dataset);
    hsize_t dims[1] = {0};
    if (space >= 0) {
        H5Sget_simple_extent_dims(space, dims, nullptr);
    }
    const bool ok = QTest::qVerify(type >= 0, "type >= 0", "dataset type", __FILE__, __LINE__)
        && QTest::qCompare(H5Tget_class(type), H5T_FLOAT, "class", "H5T_FLOAT", __FILE__, __LINE__)
        && QTest::qCompare(static_cast<int>(H5Tget_size(type)), 8, "size", "8", __FILE__, __LINE__)
        && QTest::qVerify(space >= 0, "space >= 0", "dataset space", __FILE__, __LINE__)
        && QTest::qCompare(H5Sget_simple_extent_ndims(space), 1, "ndims", "1", __FILE__, __LINE__)
        && QTest::qCompare(static_cast<int>(dims[0]), expected_points, "points", "expected",
                           __FILE__, __LINE__);
    if (space >= 0) {
        H5Sclose(space);
    }
    if (type >= 0) {
        H5Tclose(type);
    }
    return ok;
}

std::vector<double> readDataset(hid_t group, const char *name)
{
    const hid_t dataset = H5Dopen2(group, name, H5P_DEFAULT);
    if (dataset < 0) {
        return {};
    }
    const hid_t space = H5Dget_space(dataset);
    const hssize_t count = H5Sget_simple_extent_npoints(space);
    std::vector<double> values(static_cast<std::size_t>(count), 0.0);
    H5Dread(dataset, H5T_NATIVE_DOUBLE, H5S_ALL, H5S_ALL, H5P_DEFAULT, values.data());
    H5Sclose(space);
    H5Dclose(dataset);
    return values;
}

}  // namespace
#endif

void TestExport::h5xpRootExperimentAttributes()
{
#ifndef NANOVNA_ENABLE_IGOR_H5XP
    QSKIP("HDF5 .h5xp export is disabled");
#else
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("root.h5xp"));
    QString error;
    QVERIFY2(nanovna::exportIgorH5xp(path, onePortSweep(), &error), qPrintable(error));

    const hid_t file = H5Fopen(path.toUtf8().constData(), H5F_ACC_RDONLY, H5P_DEFAULT);
    QVERIFY(file >= 0);
    QVERIFY(verifyRootExperimentAttributes(file));
    QVERIFY(H5Lexists(file, "Packed Data", H5P_DEFAULT) > 0);
    QVERIFY(H5Fclose(file) >= 0);
#endif
}

void TestExport::h5xpOnePort()
{
#ifndef NANOVNA_ENABLE_IGOR_H5XP
    QSKIP("HDF5 .h5xp export is disabled");
#else
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("one.h5xp"));
    QString error;
    QVERIFY2(nanovna::exportIgorH5xp(path, onePortSweep(), &error), qPrintable(error));

    const hid_t file = H5Fopen(path.toUtf8().constData(), H5F_ACC_RDONLY, H5P_DEFAULT);
    QVERIFY(file >= 0);
    QVERIFY(verifyRootExperimentAttributes(file));
    QVERIFY(H5Lexists(file, "root", H5P_DEFAULT) <= 0);
    const hid_t root = H5Gopen2(file, "Packed Data", H5P_DEFAULT);
    QVERIFY(root >= 0);

    const hid_t freq = H5Dopen2(root, "Freq_Hz", H5P_DEFAULT);
    QVERIFY(freq >= 0);
    QVERIFY(verifyFloat64Dataset(freq, 3));
    QVERIFY(verifyInt32Attr(freq, "IGORWaveType", 0x04));
    QVERIFY(H5Aexists(freq, "IGORComplexWave") <= 0);
    QVERIFY(verifyWaveUnitsAttr(freq, QStringLiteral("Hz"), QStringLiteral("Hz")));
    QCOMPARE(readNoteAttr(freq), QStringLiteral("unit-test 1-port"));
    QVERIFY(verifyWaveScalingAttr(freq, 1000000.0, 1000000.0));
    H5Dclose(freq);

    const hid_t s11 = H5Dopen2(root, "S11", H5P_DEFAULT);
    QVERIFY(s11 >= 0);
    QVERIFY(verifyFloat64Dataset(s11, 6));
    QVERIFY(verifyInt32Attr(s11, "IGORWaveType", 0x05));
    QVERIFY(verifyInt32Attr(s11, "IGORComplexWave", 1));
    QVERIFY(verifyWaveUnitsAttr(s11, QString{}, QStringLiteral("Hz")));
    QVERIFY(verifyWaveScalingAttr(s11, 1000000.0, 1000000.0));
    H5Dclose(s11);

    const std::vector<double> complex_values = readDataset(root, "S11");
    QCOMPARE(static_cast<int>(complex_values.size()), 6);
    QCOMPARE(complex_values[0], 0.2);
    QCOMPARE(complex_values[1], -0.1);
    QCOMPARE(complex_values[2], 0.0);
    QCOMPARE(complex_values[3], 0.0);

    QVERIFY(H5Lexists(root, "S21", H5P_DEFAULT) <= 0);
    H5Gclose(root);
    H5Fclose(file);
#endif
}

void TestExport::h5xpTwoPort()
{
#ifndef NANOVNA_ENABLE_IGOR_H5XP
    QSKIP("HDF5 .h5xp export is disabled");
#else
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("two.h5xp"));
    QString error;
    QVERIFY2(nanovna::exportIgorH5xp(path, twoPortSweep(), &error), qPrintable(error));
    const hid_t file = H5Fopen(path.toUtf8().constData(), H5F_ACC_RDONLY, H5P_DEFAULT);
    QVERIFY(file >= 0);
    QVERIFY(verifyRootExperimentAttributes(file));
    const hid_t root = H5Gopen2(file, "Packed Data", H5P_DEFAULT);
    QVERIFY(root >= 0);
    QVERIFY(H5Lexists(root, "S21", H5P_DEFAULT) > 0);
    QVERIFY(H5Lexists(root, "S21_dB", H5P_DEFAULT) > 0);
    QVERIFY(H5Lexists(root, "S21_Phase_deg", H5P_DEFAULT) > 0);
    const hid_t s21 = H5Dopen2(root, "S21", H5P_DEFAULT);
    QVERIFY(s21 >= 0);
    QVERIFY(verifyFloat64Dataset(s21, 6));
    QVERIFY(verifyInt32Attr(s21, "IGORComplexWave", 1));
    QVERIFY(verifyInt32Attr(s21, "IGORWaveType", 0x05));
    QVERIFY(verifyWaveUnitsAttr(s21, QString{}, QStringLiteral("Hz")));
    QVERIFY(verifyWaveScalingAttr(s21, 1000000.0, 1000000.0));
    QCOMPARE(readNoteAttr(s21), QStringLiteral("unit-test 2-port"));
    H5Dclose(s21);
    const std::vector<double> complex_values = readDataset(root, "S21");
    QCOMPARE(static_cast<int>(complex_values.size()), 6);
    QCOMPARE(complex_values[0], 0.5);
    QCOMPARE(complex_values[1], 0.1);
    H5Gclose(root);
    H5Fclose(file);
#endif
}

void TestExport::h5xpUniformAndUnevenScaling()
{
#ifndef NANOVNA_ENABLE_IGOR_H5XP
    QSKIP("HDF5 .h5xp export is disabled");
#else
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString error;
    const QString uniform_path = dir.filePath(QStringLiteral("uniform.h5xp"));
    QVERIFY2(nanovna::exportIgorH5xp(uniform_path, onePortSweep(), &error), qPrintable(error));
    hid_t file = H5Fopen(uniform_path.toUtf8().constData(), H5F_ACC_RDONLY, H5P_DEFAULT);
    QVERIFY(file >= 0);
    QVERIFY(verifyRootExperimentAttributes(file));
    hid_t packed = H5Gopen2(file, "Packed Data", H5P_DEFAULT);
    QVERIFY(packed >= 0);
    hid_t freq = H5Dopen2(packed, "Freq_Hz", H5P_DEFAULT);
    QVERIFY(freq >= 0);
    QVERIFY(verifyWaveScalingAttr(freq, 1000000.0, 1000000.0));
    QVERIFY(verifyWaveUnitsAttr(freq, QStringLiteral("Hz"), QStringLiteral("Hz")));
    H5Dclose(freq);
    H5Gclose(packed);
    H5Fclose(file);

    nanovna::SweepExportData uneven = onePortSweep();
    uneven.s11[2].freq_hz = 4500000;
    const QString uneven_path = dir.filePath(QStringLiteral("uneven.h5xp"));
    QVERIFY2(nanovna::exportIgorH5xp(uneven_path, uneven, &error), qPrintable(error));
    file = H5Fopen(uneven_path.toUtf8().constData(), H5F_ACC_RDONLY, H5P_DEFAULT);
    QVERIFY(file >= 0);
    QVERIFY(verifyRootExperimentAttributes(file));
    packed = H5Gopen2(file, "Packed Data", H5P_DEFAULT);
    QVERIFY(packed >= 0);
    freq = H5Dopen2(packed, "Freq_Hz", H5P_DEFAULT);
    QVERIFY(freq >= 0);
    QVERIFY(verifyWaveScalingAttr(freq, 1.0, 0.0));
    QVERIFY(verifyWaveUnitsAttr(freq, QStringLiteral("Hz"), QString{}));
    H5Dclose(freq);
    H5Gclose(packed);
    H5Fclose(file);
#endif
}

void TestExport::h5xpOverwritePreservesExistingOnFailure()
{
#ifndef NANOVNA_ENABLE_IGOR_H5XP
    QSKIP("HDF5 .h5xp export is disabled");
#else
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("keep.h5xp"));
    QString error;
    QVERIFY2(nanovna::exportIgorH5xp(path, onePortSweep(), &error), qPrintable(error));
    QFile original_file(path);
    QVERIFY(original_file.open(QIODevice::ReadOnly));
    const QByteArray original = original_file.readAll();
    original_file.close();
    QVERIFY(!original.isEmpty());
    QVERIFY(!nanovna::exportIgorH5xp(path, {}, &error));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), original);
#endif
}

void TestExport::h5xpEmptySweepDoesNotTruncate()
{
#ifndef NANOVNA_ENABLE_IGOR_H5XP
    QSKIP("HDF5 .h5xp export is disabled");
#else
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("keep.h5xp"));
    writeSentinel(path);
    QString error;
    QVERIFY(!nanovna::exportIgorH5xp(path, {}, &error));
    QCOMPARE(readAll(path), QStringLiteral("ORIGINAL"));
#endif
}

QTEST_MAIN(TestExport)
#include "test_export.moc"
