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
#include "golden_support.hpp"

#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QTemporaryDir>

#include <cmath>
#include <stdexcept>
#include <utility>

#if defined(__linux__)
#include <csignal>
#include <sys/resource.h>
#endif

namespace {

nanovna::Calibration idealCal()
{
    nanovna::Calibration cal;
    cal.cal_element.short_state = QStringLiteral("IDEAL");
    cal.cal_element.open_state = QStringLiteral("IDEAL");
    cal.cal_element.load_state = QStringLiteral("IDEAL");
    cal.cal_element.through_is_ideal = true;
    return cal;
}

std::vector<nanovna::Datapoint> sweepFrom(const QJsonArray &array)
{
    std::vector<nanovna::Datapoint> out;
    for (const QJsonValue &value : array) {
        out.push_back(jsonDatapoint(value.toObject()));
    }
    return out;
}

}  // namespace

class TestCalibration : public QObject
{
    Q_OBJECT

private slots:
    void goldenVectors();
    void interpolationOutOfRange();
    void emptyCalibrationRejected();
    void nonIdealGammaModels();
    void saveReloadPrecision();
    void saveWritesStableBytes();
    void saveFailureLeavesExistingFileUnchanged();
    void saveToReadOnlyDirectoryLeavesExistingFileUnchanged();
    void saveShortWriteReportsClearError();
    void rejectsBadCalibration();
};

void TestCalibration::goldenVectors()
{
    const QJsonObject root = loadGolden(QStringLiteral("calibration_golden.json"));
    const QJsonArray cases = root.value(QStringLiteral("cases")).toArray();
    for (const QJsonValue &value : cases) {
        const QJsonObject obj = value.toObject();
        nanovna::Calibration cal = idealCal();
        cal.insert(QStringLiteral("short"), sweepFrom(obj.value(QStringLiteral("short")).toArray()));
        cal.insert(QStringLiteral("open"), sweepFrom(obj.value(QStringLiteral("open")).toArray()));
        cal.insert(QStringLiteral("load"), sweepFrom(obj.value(QStringLiteral("load")).toArray()));
        if (obj.contains(QStringLiteral("through"))) {
            cal.insert(QStringLiteral("through"),
                       sweepFrom(obj.value(QStringLiteral("through")).toArray()));
            cal.insert(QStringLiteral("thrurefl"),
                       sweepFrom(obj.value(QStringLiteral("thrurefl")).toArray()));
            cal.insert(QStringLiteral("isolation"),
                       sweepFrom(obj.value(QStringLiteral("isolation")).toArray()));
        }
        cal.calcCorrections();

        if (obj.contains(QStringLiteral("error_terms"))) {
            for (const QJsonValue &term_v : obj.value(QStringLiteral("error_terms")).toArray()) {
                const QJsonObject term = term_v.toObject();
                const auto freq =
                    static_cast<std::int64_t>(jsonNumber(term.value(QStringLiteral("freq_hz"))));
                const nanovna::CalData &got = cal.dataset.at(freq);
                compareComplex(got.e00, jsonComplex(term.value(QStringLiteral("e00"))), 1e-12,
                               1e-10);
                compareComplex(got.e11, jsonComplex(term.value(QStringLiteral("e11"))), 1e-12,
                               1e-10);
                compareComplex(got.delta_e, jsonComplex(term.value(QStringLiteral("delta_e"))),
                               1e-12, 1e-10);
                if (term.contains(QStringLiteral("e10e32"))) {
                    compareComplex(got.e10e01, jsonComplex(term.value(QStringLiteral("e10e01"))),
                                   1e-12, 1e-10);
                    compareComplex(got.e30, jsonComplex(term.value(QStringLiteral("e30"))), 1e-12,
                                   1e-10);
                    compareComplex(got.e22, jsonComplex(term.value(QStringLiteral("e22"))), 1e-12,
                                   1e-10);
                    compareComplex(got.e10e32, jsonComplex(term.value(QStringLiteral("e10e32"))),
                                   1e-12, 1e-10);
                }
            }
        }

        const auto measured = sweepFrom(obj.value(QStringLiteral("measured_s11")).toArray());
        const QJsonArray corrected = obj.value(QStringLiteral("corrected_s11")).toArray();
        QCOMPARE(static_cast<int>(measured.size()), corrected.size());
        for (int i = 0; i < corrected.size(); ++i) {
            const nanovna::Datapoint got = cal.correct11(measured[static_cast<std::size_t>(i)]);
            const nanovna::Datapoint want = jsonDatapoint(corrected.at(i).toObject());
            compareNumber(got.re, want.re, 1e-12, 1e-9);
            compareNumber(got.im, want.im, 1e-12, 1e-9);
        }
        if (obj.contains(QStringLiteral("corrected_s21"))) {
            const auto s21 = sweepFrom(obj.value(QStringLiteral("measured_s21")).toArray());
            const QJsonArray corr21 = obj.value(QStringLiteral("corrected_s21")).toArray();
            for (int i = 0; i < corr21.size(); ++i) {
                const nanovna::Datapoint got =
                    cal.correct21(s21[static_cast<std::size_t>(i)],
                                  measured[static_cast<std::size_t>(i)]);
                const nanovna::Datapoint want = jsonDatapoint(corr21.at(i).toObject());
                compareNumber(got.re, want.re, 1e-12, 1e-9);
                compareNumber(got.im, want.im, 1e-12, 1e-9);
            }
        }
    }
}

void TestCalibration::interpolationOutOfRange()
{
    nanovna::Calibration cal = idealCal();
    cal.insert(QStringLiteral("short"),
               {{100000000, -0.9, 0.0}, {200000000, -0.8, 0.0}});
    cal.insert(QStringLiteral("open"), {{100000000, 0.9, 0.0}, {200000000, 0.8, 0.0}});
    cal.insert(QStringLiteral("load"), {{100000000, 0.01, 0.0}, {200000000, 0.02, 0.0}});
    cal.calcCorrections();
    const nanovna::Datapoint below = cal.correct11({50000000, 0.1, 0.0});
    const nanovna::Datapoint at_min = cal.correct11({100000000, 0.1, 0.0});
    compareNumber(below.re, at_min.re, 1e-12, 1e-12);
    const nanovna::Datapoint above = cal.correct11({300000000, 0.1, 0.0});
    const nanovna::Datapoint at_max = cal.correct11({200000000, 0.1, 0.0});
    compareNumber(above.re, at_max.re, 1e-12, 1e-12);
}

void TestCalibration::emptyCalibrationRejected()
{
    nanovna::Calibration cal = idealCal();
    QVERIFY_THROWS_EXCEPTION(std::invalid_argument, cal.calcCorrections());
}

void TestCalibration::nonIdealGammaModels()
{
    nanovna::Calibration cal;
    cal.cal_element.short_state = QStringLiteral("MODEL");
    cal.cal_element.open_state = QStringLiteral("MODEL");
    cal.cal_element.load_state = QStringLiteral("MODEL");
    const nanovna::Complex gs = cal.gammaShort(100000000);
    const nanovna::Complex go = cal.gammaOpen(100000000);
    const nanovna::Complex gl = cal.gammaLoad(100000000);
    QVERIFY(gs.real() < 0.0);
    QVERIFY(std::abs(std::abs(gs) - 1.0) < 0.05);
    QVERIFY(go.real() > 0.0);
    QVERIFY(std::abs(std::abs(go) - 1.0) < 0.05);
    compareComplex(gl, nanovna::kIdealLoad, 1e-12, 1e-12);
    cal.cal_element.through_is_ideal = false;
    cal.cal_element.through_length = 1e-9;
    const nanovna::Complex gt = cal.gammaThrough(100000000);
    QVERIFY(std::abs(std::abs(gt) - 1.0) < 1e-12);
}

void TestCalibration::saveReloadPrecision()
{
    nanovna::Calibration cal = idealCal();
    cal.insert(QStringLiteral("short"), {{100000000, -0.9123456789012345, 0.1234567890123456}});
    cal.insert(QStringLiteral("open"), {{100000000, 0.9123456789012345, -0.1234567890123456}});
    cal.insert(QStringLiteral("load"), {{100000000, 0.0123456789012345, -0.0012345678901234}});
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("nanovna-cal-roundtrip.cal"));
    cal.save(path);
    nanovna::Calibration loaded;
    loaded.load(path);
    const nanovna::CalData &got = loaded.dataset.at(100000000);
    compareNumber(got.short_m.real(), -0.9123456789012345, 1e-15, 1e-15);
    compareNumber(got.short_m.imag(), 0.1234567890123456, 1e-15, 1e-15);
}

namespace {

nanovna::Calibration sampleSavedCal()
{
    nanovna::Calibration cal = idealCal();
    cal.insert(QStringLiteral("short"), {{100000000, -0.9123456789012345, 0.1234567890123456}});
    cal.insert(QStringLiteral("open"), {{100000000, 0.9123456789012345, -0.1234567890123456}});
    cal.insert(QStringLiteral("load"), {{100000000, 0.0123456789012345, -0.0012345678901234}});
    cal.notes = QStringList{QStringLiteral("note one"), QStringLiteral("note two")};
    return cal;
}

QByteArray readAllBytes(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return file.readAll();
}

QByteArray normalizedNewlines(QByteArray bytes)
{
    bytes.replace("\r\n", "\n");
    return bytes;
}

bool directoryStillWritable(const QString &dir_path)
{
    const QString probe_path = QDir(dir_path).filePath(QStringLiteral("write-probe"));
    QFile probe(probe_path);
    if (!probe.open(QIODevice::WriteOnly)) {
        return false;
    }
    probe.close();
    QFile::remove(probe_path);
    return true;
}

class RestoreDirPermissions
{
public:
    RestoreDirPermissions(QString path, QFileDevice::Permissions permissions)
        : path_(std::move(path))
        , permissions_(permissions)
    {
    }

    ~RestoreDirPermissions() { restore(); }

    RestoreDirPermissions(const RestoreDirPermissions &) = delete;
    RestoreDirPermissions &operator=(const RestoreDirPermissions &) = delete;

    void arm() { armed_ = true; }

    bool restore()
    {
        if (!armed_) {
            return true;
        }
        armed_ = false;
        return QFile::setPermissions(path_, permissions_);
    }

private:
    QString path_;
    QFileDevice::Permissions permissions_;
    bool armed_ = false;
};

#if defined(__linux__)
struct FileSizeLimitGuard {
    struct rlimit previous {};
    void (*handler)(int) = SIG_DFL;
    bool have_previous = false;
    bool signal_installed = false;
    bool limit_applied = false;

    FileSizeLimitGuard()
    {
        have_previous = getrlimit(RLIMIT_FSIZE, &previous) == 0;
    }

    bool apply(rlim_t bytes)
    {
        if (!have_previous) {
            return false;
        }
        handler = std::signal(SIGXFSZ, SIG_IGN);
        signal_installed = true;
        struct rlimit limited = previous;
        limited.rlim_cur = bytes;
        if (setrlimit(RLIMIT_FSIZE, &limited) != 0) {
            return false;
        }
        limit_applied = true;
        return true;
    }

    ~FileSizeLimitGuard()
    {
        if (limit_applied) {
            setrlimit(RLIMIT_FSIZE, &previous);
        }
        if (signal_installed) {
            std::signal(SIGXFSZ, handler);
        }
    }

    FileSizeLimitGuard(const FileSizeLimitGuard &) = delete;
    FileSizeLimitGuard &operator=(const FileSizeLimitGuard &) = delete;
};
#endif

}  // namespace

void TestCalibration::saveWritesStableBytes()
{
    nanovna::Calibration cal = sampleSavedCal();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("stable.cal"));
    cal.save(path);
    const QByteArray expected =
        QByteArrayLiteral("# Calibration data for NanoVNA-Saver\n"
                          "! note one\n"
                          "! note two\n"
                          "# Hz ShortR ShortI OpenR OpenI LoadR LoadI\n"
                          "100000000 -0.91234567890123452 0.12345678901234559 "
                          "0.91234567890123452 -0.12345678901234559 "
                          "0.012345678901234501 -0.0012345678901233999\n");
    QCOMPARE(normalizedNewlines(readAllBytes(path)), expected);
}

void TestCalibration::saveFailureLeavesExistingFileUnchanged()
{
    nanovna::Calibration cal = sampleSavedCal();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("keep.cal"));
    cal.save(path);
    const QByteArray original = readAllBytes(path);
    QVERIFY(!original.isEmpty());

    cal.notes = QStringList{QStringLiteral("changed notes")};

    const QString blocker = dir.filePath(QStringLiteral("not-a-dir"));
    QFile blocker_file(blocker);
    QVERIFY(blocker_file.open(QIODevice::WriteOnly));
    blocker_file.write("x");
    blocker_file.close();
    bool threw = false;
    try {
        cal.save(QDir(blocker).filePath(QStringLiteral("keep.cal")));
    } catch (const std::exception &ex) {
        threw = true;
        QVERIFY2(QString::fromUtf8(ex.what()).contains(QStringLiteral("failed to write calibration")),
                 ex.what());
    }
    QVERIFY(threw);
    QCOMPARE(normalizedNewlines(readAllBytes(path)), normalizedNewlines(original));
}

void TestCalibration::saveToReadOnlyDirectoryLeavesExistingFileUnchanged()
{
    nanovna::Calibration cal = sampleSavedCal();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("keep.cal"));
    cal.save(path);
    const QByteArray original = readAllBytes(path);
    QVERIFY(!original.isEmpty());
    cal.notes = QStringList{QStringLiteral("changed notes")};

    const QFileDevice::Permissions writable_dir = QFile::permissions(dir.path());
    bool threw = false;
    QString message;
    bool restored = false;
    QByteArray after;
    {
        RestoreDirPermissions restore(dir.path(), writable_dir);
        QVERIFY(QFile::setPermissions(dir.path(), QFileDevice::ReadOwner | QFileDevice::ExeOwner
                                                       | QFileDevice::ReadGroup | QFileDevice::ExeGroup
                                                       | QFileDevice::ReadOther | QFileDevice::ExeOther));
        restore.arm();
        if (directoryStillWritable(dir.path())) {
            QVERIFY(restore.restore());
            QSKIP("directory stayed writable after removing write permission");
        }
        try {
            cal.save(path);
        } catch (const std::exception &ex) {
            threw = true;
            message = QString::fromUtf8(ex.what());
        }
        restored = restore.restore();
        after = readAllBytes(path);
    }
    QVERIFY(restored);
    QVERIFY(threw);
    QVERIFY2(message.contains(QStringLiteral("failed to write calibration")), qPrintable(message));
    QCOMPARE(normalizedNewlines(after), normalizedNewlines(original));
}

void TestCalibration::saveShortWriteReportsClearError()
{
#if !defined(__linux__)
    QSKIP("RLIMIT_FSIZE short-write coverage is Linux-only");
#else
    nanovna::Calibration cal = sampleSavedCal();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("keep.cal"));
    cal.save(path);
    const QByteArray original = readAllBytes(path);
    QVERIFY(!original.isEmpty());
    cal.notes = QStringList{QStringLiteral("changed notes")};

    bool have_previous = false;
    bool applied = false;
    bool threw = false;
    QString message;
    QByteArray after;
    {
        // Restore the process file-size limit before any assertion writes
        // QtTest output. A redirected stdout/stderr file is otherwise
        // truncated by RLIMIT_FSIZE and the FAIL line never appears.
        FileSizeLimitGuard limit;
        have_previous = limit.have_previous;
        if (have_previous) {
            applied = limit.apply(32);
        }
        if (applied) {
            try {
                cal.save(path);
            } catch (const std::exception &ex) {
                threw = true;
                message = QString::fromUtf8(ex.what());
            }
            after = readAllBytes(path);
        }
    }

    QVERIFY(have_previous);
    QVERIFY(applied);
    QVERIFY(threw);
    QVERIFY2(message.contains(QStringLiteral("failed to write calibration")), qPrintable(message));
    QVERIFY2(!message.contains(QStringLiteral("Writing canceled")), qPrintable(message));
    QVERIFY2(!message.contains(QStringLiteral("Unknown error")), qPrintable(message));
    QCOMPARE(normalizedNewlines(after), normalizedNewlines(original));
#endif
}

void TestCalibration::rejectsBadCalibration()
{
    nanovna::Calibration cal = idealCal();
    cal.insert(QStringLiteral("short"), {{100000000, -1.0, 0.0}});
    cal.insert(QStringLiteral("open"), {{100000000, -1.0, 0.0}});
    cal.insert(QStringLiteral("load"), {{100000000, 0.0, 0.0}});
    bool threw = false;
    try {
        cal.calcCorrections();
    } catch (const std::exception &) {
        threw = true;
    }
    QVERIFY(threw);
    QVERIFY(!cal.is_calculated);

    nanovna::Calibration file_cal = idealCal();
    file_cal.cal_element.short_state = QStringLiteral("FILE");
    file_cal.insert(QStringLiteral("short"), {{100000000, -0.9, 0.0}});
    file_cal.insert(QStringLiteral("open"), {{100000000, 0.9, 0.0}});
    file_cal.insert(QStringLiteral("load"), {{100000000, 0.0, 0.0}});
    threw = false;
    try {
        file_cal.calcCorrections();
    } catch (const std::exception &) {
        threw = true;
    }
    QVERIFY(threw);
    QVERIFY(!file_cal.is_calculated);
}

QTEST_APPLESS_MAIN(TestCalibration)
#include "test_calibration.moc"
