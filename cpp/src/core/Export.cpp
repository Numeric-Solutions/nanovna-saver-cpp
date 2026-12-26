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

#include <QByteArray>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QStringList>
#include <QtGlobal>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef NANOVNA_ENABLE_IGOR_H5XP
#include <hdf5.h>
#endif

namespace nanovna {
namespace {

constexpr double kRadToDeg = 180.0 / std::numbers::pi;
constexpr std::int64_t kUniformStepToleranceHz = 1;

void setError(QString *error, const QString &message)
{
    if (error != nullptr) {
        *error = message;
    }
}

bool hasS21(const SweepExportData &sweep)
{
    return !sweep.s21.empty();
}

void validateSweep(const SweepExportData &sweep)
{
    if (sweep.s11.empty()) {
        throw std::runtime_error("No sweep data to export");
    }
    if (hasS21(sweep) && sweep.s21.size() != sweep.s11.size()) {
        throw std::runtime_error("S21 data length does not match S11");
    }
    if (hasS21(sweep)) {
        for (std::size_t i = 0; i < sweep.s11.size(); ++i) {
            if (sweep.s11[i].freq_hz != sweep.s21[i].freq_hz) {
                throw std::runtime_error("S11 and S21 frequencies are not correlated");
            }
        }
    }
}

QString formatInt64(std::int64_t value)
{
    char buf[32];
    const auto result = std::to_chars(buf, buf + sizeof(buf), value);
    if (result.ec != std::errc{}) {
        throw std::runtime_error("failed to format integer");
    }
    return QString::fromLatin1(buf, static_cast<int>(result.ptr - buf));
}

QString formatShortest(double value)
{
    char buf[64];
    const auto result = std::to_chars(buf, buf + sizeof(buf), value);
    if (result.ec != std::errc{}) {
        throw std::runtime_error("failed to format floating-point value");
    }
    return QString::fromLatin1(buf, static_cast<int>(result.ptr - buf));
}

bool writeTextAtomically(const QString &path, const QString &text, QString *error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setError(error, QStringLiteral("Failed to open %1 for writing").arg(path));
        return false;
    }
    const QByteArray utf8 = text.toUtf8();
    if (file.write(utf8) != utf8.size()) {
        setError(error, QStringLiteral("Failed to write %1").arg(path));
        return false;
    }
    if (!file.commit()) {
        setError(error, QStringLiteral("Failed to commit %1").arg(path));
        return false;
    }
    return true;
}

QString defaultNote(const SweepExportData &sweep)
{
    if (!sweep.note.isEmpty()) {
        return sweep.note;
    }
    QString note = QStringLiteral("NanoVNA-Saver C++ sweep export");
    if (!sweep.s11.empty()) {
        note += QStringLiteral("; start_Hz=");
        note += formatInt64(sweep.s11.front().freq_hz);
        note += QStringLiteral("; stop_Hz=");
        note += formatInt64(sweep.s11.back().freq_hz);
        note += QStringLiteral("; points=");
        note += formatInt64(static_cast<std::int64_t>(sweep.s11.size()));
    }
    return note;
}

QString escapeItxNote(const QString &note)
{
    QString escaped;
    escaped.reserve(note.size());
    for (const QChar ch : note) {
        if (ch == QLatin1Char('\\')) {
            escaped += QStringLiteral("\\\\");
        } else if (ch == QLatin1Char('"')) {
            escaped += QStringLiteral("\\\"");
        } else if (ch == QLatin1Char('\n')) {
            escaped += QStringLiteral("\\n");
        } else if (ch == QLatin1Char('\r')) {
            escaped += QStringLiteral("\\r");
        } else {
            escaped += ch;
        }
    }
    return escaped;
}

struct DerivedPoint {
    double db = 0.0;
    double phase_deg = 0.0;
    double vswr = 0.0;
    double r_ohm = 0.0;
    double x_ohm = 0.0;
};

DerivedPoint deriveS11(const Datapoint &dp)
{
    DerivedPoint out;
    out.db = dp.gain();
    out.phase_deg = dp.phase() * kRadToDeg;
    out.vswr = dp.vswr();
    const Complex z = dp.impedance();
    out.r_ohm = z.real();
    out.x_ohm = z.imag();
    return out;
}

struct UniformXScale {
    bool uniform = false;
    double start_hz = 0.0;
    double delta_hz = 1.0;
};

UniformXScale detectUniformXScale(const SweepExportData &sweep)
{
    UniformXScale scale;
    if (sweep.s11.empty()) {
        return scale;
    }
    scale.start_hz = static_cast<double>(sweep.s11.front().freq_hz);
    if (sweep.s11.size() < 2) {
        scale.uniform = true;
        scale.delta_hz = 1.0;
        return scale;
    }
    const std::int64_t delta = sweep.s11[1].freq_hz - sweep.s11[0].freq_hz;
    for (std::size_t i = 1; i < sweep.s11.size(); ++i) {
        const std::int64_t step = sweep.s11[i].freq_hz - sweep.s11[i - 1].freq_hz;
        const std::int64_t expected =
            sweep.s11.front().freq_hz + delta * static_cast<std::int64_t>(i);
        if (std::llabs(step - delta) > kUniformStepToleranceHz
            || std::llabs(sweep.s11[i].freq_hz - expected) > kUniformStepToleranceHz) {
            return scale;
        }
    }
    scale.uniform = true;
    scale.delta_hz = static_cast<double>(delta);
    return scale;
}

void appendCsvRow(QString &out, const Datapoint &s11, const Datapoint *s21)
{
    const DerivedPoint derived = deriveS11(s11);
    out += formatInt64(s11.freq_hz);
    out += QLatin1Char(',');
    out += formatExportNumber(s11.re);
    out += QLatin1Char(',');
    out += formatExportNumber(s11.im);
    out += QLatin1Char(',');
    out += formatExportNumber(derived.db);
    out += QLatin1Char(',');
    out += formatExportNumber(derived.phase_deg);
    out += QLatin1Char(',');
    out += formatExportNumber(derived.vswr);
    out += QLatin1Char(',');
    out += formatExportNumber(derived.r_ohm);
    out += QLatin1Char(',');
    out += formatExportNumber(derived.x_ohm);
    if (s21 != nullptr) {
        out += QLatin1Char(',');
        out += formatExportNumber(s21->re);
        out += QLatin1Char(',');
        out += formatExportNumber(s21->im);
        out += QLatin1Char(',');
        out += formatExportNumber(s21->gain());
        out += QLatin1Char(',');
        out += formatExportNumber(s21->phase() * kRadToDeg);
    }
    out += QLatin1Char('\n');
}

QString formatItxNumber(double value)
{
    if (std::isnan(value)) {
        return QStringLiteral("NaN");
    }
    if (std::isinf(value)) {
        return value < 0.0 ? QStringLiteral("-INF") : QStringLiteral("INF");
    }
    return formatShortest(value);
}

void appendItxWave(QString &out, const QString &name, const std::vector<double> &values)
{
    out += QStringLiteral("WAVES/D ");
    out += name;
    out += QLatin1Char('\n');
    out += QStringLiteral("BEGIN\n");
    for (const double value : values) {
        out += QLatin1Char('\t');
        out += formatItxNumber(value);
        out += QLatin1Char('\n');
    }
    out += QStringLiteral("END\n");
}

void appendItxComplexWave(QString &out, const QString &name, const std::vector<Datapoint> &values)
{
    out += QStringLiteral("WAVES/C/D ");
    out += name;
    out += QLatin1Char('\n');
    out += QStringLiteral("BEGIN\n");
    for (const Datapoint &dp : values) {
        out += QLatin1Char('\t');
        out += formatItxNumber(dp.re);
        out += QLatin1Char('\t');
        out += formatItxNumber(dp.im);
        out += QLatin1Char('\n');
    }
    out += QStringLiteral("END\n");
}

void appendItxScale(QString &out, const QString &name, const QString &units)
{
    out += QStringLiteral("X SetScale d 0,0,\"");
    out += units;
    out += QStringLiteral("\", ");
    out += name;
    out += QLatin1Char('\n');
}

void appendItxXScale(QString &out, const QString &name, const UniformXScale &scale)
{
    if (!scale.uniform) {
        return;
    }
    out += QStringLiteral("X SetScale/P x ");
    out += formatItxNumber(scale.start_hz);
    out += QLatin1Char(',');
    out += formatItxNumber(scale.delta_hz);
    out += QStringLiteral(",\"Hz\", ");
    out += name;
    out += QLatin1Char('\n');
}

#ifdef NANOVNA_ENABLE_IGOR_H5XP

class H5Handle
{
public:
    H5Handle() = default;
    H5Handle(hid_t id, herr_t (*closer)(hid_t))
        : id_(id)
        , closer_(closer)
    {
    }
    H5Handle(const H5Handle &) = delete;
    H5Handle &operator=(const H5Handle &) = delete;
    H5Handle(H5Handle &&other) noexcept
        : id_(other.id_)
        , closer_(other.closer_)
    {
        other.id_ = -1;
        other.closer_ = nullptr;
    }
    H5Handle &operator=(H5Handle &&other) noexcept
    {
        if (this != &other) {
            close();
            id_ = other.id_;
            closer_ = other.closer_;
            other.id_ = -1;
            other.closer_ = nullptr;
        }
        return *this;
    }
    ~H5Handle() { close(); }

    [[nodiscard]] hid_t get() const noexcept { return id_; }
    [[nodiscard]] bool valid() const noexcept { return id_ >= 0; }
    [[nodiscard]] bool closeNow()
    {
        if (id_ < 0 || closer_ == nullptr) {
            id_ = -1;
            closer_ = nullptr;
            return true;
        }
        const herr_t status = closer_(id_);
        id_ = -1;
        closer_ = nullptr;
        return status >= 0;
    }

private:
    void close()
    {
        if (id_ >= 0 && closer_ != nullptr) {
            closer_(id_);
        }
        id_ = -1;
        closer_ = nullptr;
    }

    hid_t id_ = -1;
    herr_t (*closer_)(hid_t) = nullptr;
};

void requireH5(bool ok, const char *what)
{
    if (!ok) {
        throw std::runtime_error(what);
    }
}

bool writeBytesAtomically(const QString &path, const QByteArray &bytes, QString *error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setError(error, QStringLiteral("Failed to open %1 for writing").arg(path));
        return false;
    }
    if (file.write(bytes) != bytes.size()) {
        setError(error, QStringLiteral("Failed to write %1").arg(path));
        return false;
    }
    if (!file.commit()) {
        setError(error, QStringLiteral("Failed to commit %1").arg(path));
        return false;
    }
    return true;
}

constexpr std::size_t kCoreFileIncrement = 64U * 1024U;
constexpr char kCoreFileName[] = "igor-h5xp-memory";

H5Handle makeCoreFileAccess()
{
    H5Handle fapl(H5Pcreate(H5P_FILE_ACCESS), H5Pclose);
    requireH5(fapl.valid(), "failed to create HDF5 file access property list");
    requireH5(H5Pset_fapl_core(fapl.get(), kCoreFileIncrement, 0) >= 0,
              "failed to enable in-memory HDF5 core driver");
    return fapl;
}

H5Handle makeMemoryFile(hid_t fapl)
{
    const hid_t id = H5Fcreate(kCoreFileName, H5F_ACC_TRUNC, H5P_DEFAULT, fapl);
    requireH5(id >= 0, "failed to create in-memory HDF5 file");
    return H5Handle(id, H5Fclose);
}

QByteArray copyFileImage(hid_t file)
{
    const ssize_t image_size = H5Fget_file_image(file, nullptr, 0);
    requireH5(image_size > 0, "failed to query HDF5 file image size");
    QByteArray image(static_cast<qsizetype>(image_size), Qt::Uninitialized);
    const ssize_t copied =
        H5Fget_file_image(file, image.data(), static_cast<std::size_t>(image_size));
    requireH5(copied == image_size, "failed to extract HDF5 file image");
    return image;
}

H5Handle makeGroup(hid_t parent, const char *name)
{
    const hid_t id = H5Gcreate2(parent, name, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
    requireH5(id >= 0, "failed to create HDF5 group");
    return H5Handle(id, H5Gclose);
}

void writeInt32Attr(hid_t object, const char *name, std::int32_t value)
{
    H5Handle space(H5Screate(H5S_SCALAR), H5Sclose);
    requireH5(space.valid(), "failed to create scalar dataspace");
    H5Handle attr(H5Acreate2(object, name, H5T_STD_I32LE, space.get(), H5P_DEFAULT, H5P_DEFAULT),
                  H5Aclose);
    requireH5(attr.valid(), "failed to create integer attribute");
    requireH5(H5Awrite(attr.get(), H5T_NATIVE_INT32, &value) >= 0, "failed to write integer attribute");
}

void writeVlenStringAttr(hid_t object, const char *name, const QString &text)
{
    const QByteArray utf8 = text.toUtf8();
    const char *value = utf8.constData();
    H5Handle type(H5Tcopy(H5T_C_S1), H5Tclose);
    requireH5(type.valid(), "failed to copy string type");
    requireH5(H5Tset_size(type.get(), H5T_VARIABLE) >= 0, "failed to set variable string size");
    requireH5(H5Tset_cset(type.get(), H5T_CSET_UTF8) >= 0, "failed to set UTF-8 charset");
    H5Handle space(H5Screate(H5S_SCALAR), H5Sclose);
    requireH5(space.valid(), "failed to create scalar dataspace");
    H5Handle attr(H5Acreate2(object, name, type.get(), space.get(), H5P_DEFAULT, H5P_DEFAULT),
                  H5Aclose);
    requireH5(attr.valid(), "failed to create string attribute");
    requireH5(H5Awrite(attr.get(), type.get(), &value) >= 0, "failed to write string attribute");
}

void writeDoubleAttr(hid_t object, const char *name, double value)
{
    H5Handle space(H5Screate(H5S_SCALAR), H5Sclose);
    requireH5(space.valid(), "failed to create scalar dataspace");
    H5Handle attr(H5Acreate2(object, name, H5T_IEEE_F64LE, space.get(), H5P_DEFAULT, H5P_DEFAULT),
                  H5Aclose);
    requireH5(attr.valid(), "failed to create double attribute");
    requireH5(H5Awrite(attr.get(), H5T_NATIVE_DOUBLE, &value) >= 0, "failed to write double attribute");
}

void writeRootExperimentAttributes(hid_t file)
{
    writeVlenStringAttr(file, "IGORPlatform", QStringLiteral("Windows"));
    writeVlenStringAttr(file, "IGORArchitecture", QStringLiteral("Intel"));
    writeInt32Attr(file, "IGORAppBits", 64);
    writeVlenStringAttr(file, "IGORSystemTextEncodingName", QStringLiteral("Windows-1252"));
    writeInt32Attr(file, "IGORSystemTextEncodingCode", 3);
    writeVlenStringAttr(file, "IGORFileVersion", QStringLiteral("9.0.5.1"));
    writeDoubleAttr(file, "IGORVersion", 9.05);
    writeDoubleAttr(file, "IGORRequiredVersion", 9.0);
    writeVlenStringAttr(
        file, "IGORRequiredVersionReason",
        QStringLiteral(
            "Versions of Igor Pro before 9.00 do not support loading experiments from HDF5 experiment files."));
    writeInt32Attr(file, "IGORBuildNumber", 56551);
    writeInt32Attr(file, "IGORRequiredBuildNumber", 0);
    writeVlenStringAttr(file, "IGORDefaultFont", QStringLiteral("Tahoma"));
}

void writeFixedStringAttr(hid_t object, const char *name, const QString &text)
{
    const QByteArray utf8 = text.toUtf8();
    const std::size_t length = static_cast<std::size_t>(std::max<qsizetype>(utf8.size(), 1));
    H5Handle type(H5Tcopy(H5T_C_S1), H5Tclose);
    requireH5(type.valid(), "failed to copy string type");
    requireH5(H5Tset_size(type.get(), length) >= 0, "failed to set string size");
    requireH5(H5Tset_strpad(type.get(), H5T_STR_NULLPAD) >= 0, "failed to set string padding");
    requireH5(H5Tset_cset(type.get(), H5T_CSET_UTF8) >= 0, "failed to set UTF-8 charset");
    H5Handle space(H5Screate(H5S_SCALAR), H5Sclose);
    requireH5(space.valid(), "failed to create note dataspace");
    H5Handle attr(H5Acreate2(object, name, type.get(), space.get(), H5P_DEFAULT, H5P_DEFAULT), H5Aclose);
    requireH5(attr.valid(), "failed to create note attribute");
    std::vector<char> buffer(length, '\0');
    const auto copy_n = static_cast<std::size_t>(utf8.size());
    if (copy_n > 0) {
        std::copy_n(utf8.constData(), copy_n, buffer.data());
    }
    requireH5(H5Awrite(attr.get(), type.get(), buffer.data()) >= 0, "failed to write note attribute");
}

void writeUnitsAttr(hid_t object, const QString &data_units, const QString &dim_units)
{
    const QByteArray data_utf8 = data_units.toUtf8();
    const QByteArray dim_utf8 = dim_units.toUtf8();
    const char *values[2] = {data_utf8.constData(), dim_utf8.constData()};
    H5Handle type(H5Tcopy(H5T_C_S1), H5Tclose);
    requireH5(type.valid(), "failed to copy units type");
    requireH5(H5Tset_size(type.get(), H5T_VARIABLE) >= 0, "failed to set variable string size");
    requireH5(H5Tset_cset(type.get(), H5T_CSET_UTF8) >= 0, "failed to set units charset");
    const hsize_t dims[1] = {2};
    H5Handle space(H5Screate_simple(1, dims, nullptr), H5Sclose);
    requireH5(space.valid(), "failed to create units dataspace");
    H5Handle attr(H5Acreate2(object, "IGORWaveUnits", type.get(), space.get(), H5P_DEFAULT, H5P_DEFAULT),
                  H5Aclose);
    requireH5(attr.valid(), "failed to create units attribute");
    requireH5(H5Awrite(attr.get(), type.get(), values) >= 0, "failed to write units attribute");
}

void writeScalingAttr(hid_t object, double start_hz, double delta_hz)
{
    const double scaling[4] = {0.0, 0.0, delta_hz, start_hz};
    const hsize_t dims[2] = {2, 2};
    H5Handle space(H5Screate_simple(2, dims, nullptr), H5Sclose);
    requireH5(space.valid(), "failed to create scaling dataspace");
    H5Handle attr(H5Acreate2(object, "IGORWaveScaling", H5T_IEEE_F64LE, space.get(), H5P_DEFAULT,
                             H5P_DEFAULT),
                  H5Aclose);
    requireH5(attr.valid(), "failed to create scaling attribute");
    requireH5(H5Awrite(attr.get(), H5T_NATIVE_DOUBLE, scaling) >= 0, "failed to write scaling attribute");
}

void writeWaveDataset(hid_t group, const char *name, const std::vector<double> &values,
                      std::int32_t wave_type, bool complex_wave, const QString &data_units,
                      const QString &note, const UniformXScale &scale)
{
    const hsize_t dims[1] = {static_cast<hsize_t>(values.size())};
    H5Handle space(H5Screate_simple(1, dims, nullptr), H5Sclose);
    requireH5(space.valid(), "failed to create wave dataspace");
    H5Handle dataset(H5Dcreate2(group, name, H5T_IEEE_F64LE, space.get(), H5P_DEFAULT, H5P_DEFAULT,
                                H5P_DEFAULT),
                     H5Dclose);
    requireH5(dataset.valid(), "failed to create wave dataset");
    requireH5(H5Dwrite(dataset.get(), H5T_NATIVE_DOUBLE, H5S_ALL, H5S_ALL, H5P_DEFAULT, values.data())
                  >= 0,
              "failed to write wave dataset");
    writeInt32Attr(dataset.get(), "IGORWaveType", wave_type);
    if (complex_wave) {
        writeInt32Attr(dataset.get(), "IGORComplexWave", 1);
    }
    writeUnitsAttr(dataset.get(), data_units, scale.uniform ? QStringLiteral("Hz") : QString{});
    if (!note.isEmpty()) {
        writeFixedStringAttr(dataset.get(), "IGORWaveNote", note);
    }
    if (scale.uniform) {
        writeScalingAttr(dataset.get(), scale.start_hz, scale.delta_hz);
    } else {
        writeScalingAttr(dataset.get(), 0.0, 1.0);
    }
    requireH5(dataset.closeNow(), "failed to close wave dataset");
}

#endif  // NANOVNA_ENABLE_IGOR_H5XP

}  // namespace

bool isIgorH5xpSupported() noexcept
{
#ifdef NANOVNA_ENABLE_IGOR_H5XP
    return true;
#else
    return false;
#endif
}

QString formatExportNumber(double value)
{
    if (std::isnan(value)) {
        return QStringLiteral("NaN");
    }
    if (std::isinf(value)) {
        return value < 0.0 ? QStringLiteral("-Infinity") : QStringLiteral("Infinity");
    }
    return formatShortest(value);
}

QString csvExportText(const SweepExportData &sweep)
{
    validateSweep(sweep);
    QString out = QStringLiteral(
        "Frequency_Hz,S11_Re,S11_Im,S11_dB,S11_Phase_deg,S11_VSWR,S11_R_Ohm,S11_X_Ohm");
    if (hasS21(sweep)) {
        out += QStringLiteral(",S21_Re,S21_Im,S21_dB,S21_Phase_deg");
    }
    out += QLatin1Char('\n');
    for (std::size_t i = 0; i < sweep.s11.size(); ++i) {
        const Datapoint *s21 = hasS21(sweep) ? &sweep.s21[i] : nullptr;
        appendCsvRow(out, sweep.s11[i], s21);
    }
    return out;
}

QString igorItxExportText(const SweepExportData &sweep)
{
    validateSweep(sweep);
    std::vector<double> freq;
    std::vector<double> s11_db;
    std::vector<double> s11_phase;
    std::vector<double> s11_vswr;
    std::vector<double> s11_r;
    std::vector<double> s11_x;
    freq.reserve(sweep.s11.size());
    s11_db.reserve(sweep.s11.size());
    s11_phase.reserve(sweep.s11.size());
    s11_vswr.reserve(sweep.s11.size());
    s11_r.reserve(sweep.s11.size());
    s11_x.reserve(sweep.s11.size());
    for (const Datapoint &dp : sweep.s11) {
        const DerivedPoint derived = deriveS11(dp);
        freq.push_back(static_cast<double>(dp.freq_hz));
        s11_db.push_back(derived.db);
        s11_phase.push_back(derived.phase_deg);
        s11_vswr.push_back(derived.vswr);
        s11_r.push_back(derived.r_ohm);
        s11_x.push_back(derived.x_ohm);
    }

    const UniformXScale scale = detectUniformXScale(sweep);
    QString out = QStringLiteral("IGOR\n");
    appendItxWave(out, QStringLiteral("Freq_Hz"), freq);
    appendItxWave(out, QStringLiteral("S11_dB"), s11_db);
    appendItxWave(out, QStringLiteral("S11_Phase_deg"), s11_phase);
    appendItxWave(out, QStringLiteral("S11_VSWR"), s11_vswr);
    appendItxWave(out, QStringLiteral("S11_R"), s11_r);
    appendItxWave(out, QStringLiteral("S11_X"), s11_x);
    appendItxComplexWave(out, QStringLiteral("S11"), sweep.s11);

    if (hasS21(sweep)) {
        std::vector<double> s21_db;
        std::vector<double> s21_phase;
        s21_db.reserve(sweep.s21.size());
        s21_phase.reserve(sweep.s21.size());
        for (const Datapoint &dp : sweep.s21) {
            s21_db.push_back(dp.gain());
            s21_phase.push_back(dp.phase() * kRadToDeg);
        }
        appendItxWave(out, QStringLiteral("S21_dB"), s21_db);
        appendItxWave(out, QStringLiteral("S21_Phase_deg"), s21_phase);
        appendItxComplexWave(out, QStringLiteral("S21"), sweep.s21);
    }

    appendItxScale(out, QStringLiteral("Freq_Hz"), QStringLiteral("Hz"));
    appendItxXScale(out, QStringLiteral("Freq_Hz"), scale);
    appendItxScale(out, QStringLiteral("S11_dB"), QStringLiteral("dB"));
    appendItxXScale(out, QStringLiteral("S11_dB"), scale);
    appendItxScale(out, QStringLiteral("S11_Phase_deg"), QStringLiteral("deg"));
    appendItxXScale(out, QStringLiteral("S11_Phase_deg"), scale);
    appendItxScale(out, QStringLiteral("S11_VSWR"), QStringLiteral(""));
    appendItxXScale(out, QStringLiteral("S11_VSWR"), scale);
    appendItxScale(out, QStringLiteral("S11_R"), QStringLiteral("Ohm"));
    appendItxXScale(out, QStringLiteral("S11_R"), scale);
    appendItxScale(out, QStringLiteral("S11_X"), QStringLiteral("Ohm"));
    appendItxXScale(out, QStringLiteral("S11_X"), scale);
    appendItxScale(out, QStringLiteral("S11"), QStringLiteral(""));
    appendItxXScale(out, QStringLiteral("S11"), scale);
    if (hasS21(sweep)) {
        appendItxScale(out, QStringLiteral("S21_dB"), QStringLiteral("dB"));
        appendItxXScale(out, QStringLiteral("S21_dB"), scale);
        appendItxScale(out, QStringLiteral("S21_Phase_deg"), QStringLiteral("deg"));
        appendItxXScale(out, QStringLiteral("S21_Phase_deg"), scale);
        appendItxScale(out, QStringLiteral("S21"), QStringLiteral(""));
        appendItxXScale(out, QStringLiteral("S21"), scale);
    }

    const QString note = escapeItxNote(defaultNote(sweep));
    const QStringList names = hasS21(sweep)
        ? QStringList{QStringLiteral("Freq_Hz"), QStringLiteral("S11_dB"),
                      QStringLiteral("S11_Phase_deg"), QStringLiteral("S11_VSWR"),
                      QStringLiteral("S11_R"), QStringLiteral("S11_X"), QStringLiteral("S11"),
                      QStringLiteral("S21_dB"), QStringLiteral("S21_Phase_deg"),
                      QStringLiteral("S21")}
        : QStringList{QStringLiteral("Freq_Hz"), QStringLiteral("S11_dB"),
                      QStringLiteral("S11_Phase_deg"), QStringLiteral("S11_VSWR"),
                      QStringLiteral("S11_R"), QStringLiteral("S11_X"), QStringLiteral("S11")};
    for (const QString &name : names) {
        out += QStringLiteral("X Note ");
        out += name;
        out += QStringLiteral(", \"");
        out += note;
        out += QStringLiteral("\"\n");
    }
    out += QLatin1Char('\n');
    return out;
}

bool exportCsv(const QString &path, const SweepExportData &sweep, QString *error)
{
    try {
        return writeTextAtomically(path, csvExportText(sweep), error);
    } catch (const std::exception &ex) {
        setError(error, QString::fromUtf8(ex.what()));
        return false;
    }
}

bool exportIgorItx(const QString &path, const SweepExportData &sweep, QString *error)
{
    try {
        return writeTextAtomically(path, igorItxExportText(sweep), error);
    } catch (const std::exception &ex) {
        setError(error, QString::fromUtf8(ex.what()));
        return false;
    }
}

bool exportIgorH5xp(const QString &path, const SweepExportData &sweep, QString *error)
{
#ifndef NANOVNA_ENABLE_IGOR_H5XP
    Q_UNUSED(path);
    Q_UNUSED(sweep);
    setError(error, QStringLiteral("Igor Pro HDF5 export was not compiled in"));
    return false;
#else
    try {
        validateSweep(sweep);
        const QFileInfo info(path);
        const QString dir = info.absolutePath();
        if (!QDir(dir).exists()) {
            throw std::runtime_error("export directory does not exist");
        }

        const QString note = defaultNote(sweep);
        const UniformXScale scale = detectUniformXScale(sweep);

        std::vector<double> freq;
        std::vector<double> s11_db;
        std::vector<double> s11_phase;
        std::vector<double> s11_vswr;
        std::vector<double> s11_r;
        std::vector<double> s11_x;
        std::vector<double> s11_complex;
        freq.reserve(sweep.s11.size());
        s11_complex.reserve(sweep.s11.size() * 2);
        for (const Datapoint &dp : sweep.s11) {
            const DerivedPoint derived = deriveS11(dp);
            freq.push_back(static_cast<double>(dp.freq_hz));
            s11_db.push_back(derived.db);
            s11_phase.push_back(derived.phase_deg);
            s11_vswr.push_back(derived.vswr);
            s11_r.push_back(derived.r_ohm);
            s11_x.push_back(derived.x_ohm);
            s11_complex.push_back(dp.re);
            s11_complex.push_back(dp.im);
        }

        QByteArray image;
        {
            H5Handle fapl = makeCoreFileAccess();
            H5Handle file = makeMemoryFile(fapl.get());
            writeRootExperimentAttributes(file.get());
            H5Handle packed = makeGroup(file.get(), "Packed Data");
            writeWaveDataset(packed.get(), "Freq_Hz", freq, 0x04, false, QStringLiteral("Hz"), note,
                             scale);
            writeWaveDataset(packed.get(), "S11_dB", s11_db, 0x04, false, QStringLiteral("dB"), note,
                             scale);
            writeWaveDataset(packed.get(), "S11_Phase_deg", s11_phase, 0x04, false,
                             QStringLiteral("deg"), note, scale);
            writeWaveDataset(packed.get(), "S11_VSWR", s11_vswr, 0x04, false, QString{}, note, scale);
            writeWaveDataset(packed.get(), "S11_R", s11_r, 0x04, false, QStringLiteral("Ohm"), note,
                             scale);
            writeWaveDataset(packed.get(), "S11_X", s11_x, 0x04, false, QStringLiteral("Ohm"), note,
                             scale);
            writeWaveDataset(packed.get(), "S11", s11_complex, 0x05, true, QString{}, note, scale);
            if (hasS21(sweep)) {
                std::vector<double> s21_db;
                std::vector<double> s21_phase;
                std::vector<double> s21_complex;
                s21_complex.reserve(sweep.s21.size() * 2);
                for (const Datapoint &dp : sweep.s21) {
                    s21_db.push_back(dp.gain());
                    s21_phase.push_back(dp.phase() * kRadToDeg);
                    s21_complex.push_back(dp.re);
                    s21_complex.push_back(dp.im);
                }
                writeWaveDataset(packed.get(), "S21_dB", s21_db, 0x04, false, QStringLiteral("dB"),
                                 note, scale);
                writeWaveDataset(packed.get(), "S21_Phase_deg", s21_phase, 0x04, false,
                                 QStringLiteral("deg"), note, scale);
                writeWaveDataset(packed.get(), "S21", s21_complex, 0x05, true, QString{}, note, scale);
            }
            requireH5(packed.closeNow(), "failed to close Packed Data group");
            requireH5(H5Fflush(file.get(), H5F_SCOPE_GLOBAL) >= 0, "failed to flush HDF5 export");
            image = copyFileImage(file.get());
            requireH5(file.closeNow(), "failed to close HDF5 export");
            requireH5(fapl.closeNow(), "failed to close HDF5 file access property list");
        }

        return writeBytesAtomically(path, image, error);
    } catch (const std::exception &ex) {
        setError(error, QString::fromUtf8(ex.what()));
        return false;
    }
#endif
}

}  // namespace nanovna
