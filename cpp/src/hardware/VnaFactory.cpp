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

#include "hardware/VnaFactory.h"

#include "hardware/LiteVNA64.h"
#include "hardware/NanoVNA.h"
#include "hardware/NanoVNA_V2.h"

#include <QElapsedTimer>
#include <QThread>

namespace nanovna {
namespace {

QByteArray readExactTimeout(ITransport &transport, qint64 nbytes, int timeout_ms)
{
    const int previous = transport.timeout();
    transport.setTimeout(std::max(previous, timeout_ms));
    QByteArray out;
    QElapsedTimer timer;
    timer.start();
    while (out.size() < nbytes) {
        const QByteArray chunk = transport.read(nbytes - out.size());
        if (!chunk.isEmpty()) {
            out.append(chunk);
            continue;
        }
        if (timer.elapsed() >= timeout_ms) {
            break;
        }
        QThread::msleep(5);
    }
    transport.setTimeout(previous);
    return out;
}

QString classifyV1Info(const QString &info)
{
    const struct {
        const char *search;
        const char *name;
    } table[] = {
        {"AVNA + Teensy", "AVNA"},
        {"NanoVNA-H 4", "H4"},
        {"NanoVNA-H", "H"},
        {"NanoVNA-F_V2", "F_V2"},
        {"NanoVNA-F_V3", "F_V3"},
        {"NanoVNA-F", "F"},
        {"NanoVNA", "NanoVNA"},
        {"tinySA4", "tinySA_Ultra"},
        {"tinySA", "tinySA"},
        {"JNCRadio_VNA_3G", "JNCRadio"},
        {"SV4401A", "SV4401A"},
        {"SV6301A", "SV6301A"},
    };
    for (const auto &entry : table) {
        if (info.contains(QLatin1String(entry.search))) {
            return QString::fromLatin1(entry.name);
        }
    }
    return QStringLiteral("Unknown");
}

bool isUnsupportedKind(const QString &kind)
{
    return kind == QLatin1String("AVNA") || kind == QLatin1String("F_V2")
        || kind == QLatin1String("F_V3") || kind == QLatin1String("F")
        || kind == QLatin1String("tinySA") || kind == QLatin1String("tinySA_Ultra")
        || kind == QLatin1String("JNCRadio") || kind == QLatin1String("SV4401A")
        || kind == QLatin1String("SV6301A") || kind == QLatin1String("Unknown");
}

}  // namespace

QString probeIndicate(ITransport &transport)
{
    QString data;
    for (int attempt = 0; attempt < 3; ++attempt) {
        transport.drain();
        transport.write(QByteArray("\r"));
        transport.drain();
        transport.write(QByteArray("\r"));
        data = QString::fromLatin1(transport.read(128));
        if (data.startsWith(QLatin1String("ch> "))) {
            return QStringLiteral("v1");
        }
        if (data.startsWith(QLatin1String("\r\nch> "))
            || data.startsWith(QLatin1String("\r\n?\r\nch> "))) {
            return QStringLiteral("vh");
        }
        if (data.startsWith(QLatin1Char('2'))) {
            return LiteVNA64::isLiteVna64(transport) ? QStringLiteral("lite_vna_64")
                                                     : QStringLiteral("v2");
        }
    }
    return {};
}

QString readV1Info(ITransport &transport)
{
    for (int attempt = 0; attempt < 3; ++attempt) {
        transport.drain();
        transport.write(QByteArray("info\r"));
        QStringList lines;
        int retries = 0;
        while (true) {
            const QString line = trimAscii(transport.readLine());
            if (line.isEmpty()) {
                ++retries;
                if (retries > 3) {
                    break;
                }
                continue;
            }
            if (line == QLatin1String("info")) {
                continue;
            }
            if (line.startsWith(QLatin1String("ch>"))) {
                return lines.join(QLatin1Char('\n'));
            }
            lines.append(line);
        }
    }
    return {};
}

DetectedVna detectVna(ITransport &transport)
{
    DetectedVna detected;
    const QString version = probeIndicate(transport);
    if (version == QLatin1String("lite_vna_64")) {
        detected.kind = VnaKind::LiteVNA64;
        detected.name = QStringLiteral("LiteVNA64");
        return detected;
    }
    if (version == QLatin1String("v2")) {
        // Match Hardware.py: a V2 indicate reply is treated as S-A-A-2.
        // VNA6000 (6 GHz) detection is not defined in NanoVNA_V2.py and must
        // be confirmed on real hardware before adding an auto-detect rule.
        transport.write(QByteArray(8, '\0'));
        QByteArray cmd;
        cmd.append(static_cast<char>(kV2CmdRead));
        cmd.append(static_cast<char>(kV2AddrDeviceVariant));
        cmd.append(static_cast<char>(kV2CmdRead));
        cmd.append(static_cast<char>(kV2AddrHardwareRevision));
        transport.write(cmd);
        const QByteArray resp = readExactTimeout(transport, 2, 2000);
        Q_UNUSED(resp);
        detected.kind = VnaKind::NanoVNA_V2;
        detected.name = QStringLiteral("S-A-A-2");
        return detected;
    }
    if (version == QLatin1String("v1") || version == QLatin1String("vh")) {
        detected.firmware_info = readV1Info(transport);
        const QString kind = classifyV1Info(detected.firmware_info);
        if (kind == QLatin1String("H4")) {
            detected.kind = VnaKind::NanoVNA_H4;
            detected.name = QStringLiteral("NanoVNA-H4");
        } else if (kind == QLatin1String("H")) {
            detected.kind = VnaKind::NanoVNA_H;
            detected.name = QStringLiteral("NanoVNA-H");
        } else if (kind == QLatin1String("NanoVNA")) {
            detected.kind = VnaKind::NanoVNA;
            detected.name = QStringLiteral("NanoVNA");
        } else if (isUnsupportedKind(kind)) {
            detected.kind = VnaKind::Unsupported;
            detected.name = kind;
        }
        return detected;
    }
    return detected;
}

std::unique_ptr<VNA> createVna(ITransport &transport, VnaKind kind)
{
    switch (kind) {
    case VnaKind::NanoVNA_H4:
        return std::make_unique<NanoVNA_H4>(transport);
    case VnaKind::NanoVNA_H:
        return std::make_unique<NanoVNA_H>(transport);
    case VnaKind::LiteVNA64:
        return std::make_unique<LiteVNA64>(transport);
    case VnaKind::VNA6000:
        return std::make_unique<NanoVNA_VNA6000>(transport);
    case VnaKind::NanoVNA_V2:
        return std::make_unique<NanoVNA_V2>(transport);
    case VnaKind::NanoVNA:
        return std::make_unique<NanoVNA>(transport);
    case VnaKind::Unsupported:
    case VnaKind::Unknown:
    default:
        throw HardwareError(QStringLiteral("unsupported VNA kind"));
    }
}

std::unique_ptr<VNA> detectAndCreateVna(ITransport &transport)
{
    const DetectedVna detected = detectVna(transport);
    if (detected.kind == VnaKind::Unknown || detected.kind == VnaKind::Unsupported) {
        throw HardwareError(QStringLiteral("No supported VNA detected on %1 (%2)")
                                .arg(transport.portName(), detected.name));
    }
    return createVna(transport, detected.kind);
}

bool isValidVnaDriverOverride(int value) noexcept
{
    return value == static_cast<int>(VnaDriverOverride::Auto)
        || value == static_cast<int>(VnaDriverOverride::NanoVNA_V1)
        || value == static_cast<int>(VnaDriverOverride::NanoVNA_V2)
        || value == static_cast<int>(VnaDriverOverride::VNA6000)
        || value == static_cast<int>(VnaDriverOverride::LiteVNA64);
}

VnaDriverOverride vnaDriverOverrideFromInt(int value) noexcept
{
    if (!isValidVnaDriverOverride(value)) {
        return VnaDriverOverride::Auto;
    }
    return static_cast<VnaDriverOverride>(value);
}

QString vnaDriverOverrideKey(VnaDriverOverride driver_override)
{
    switch (driver_override) {
    case VnaDriverOverride::NanoVNA_V1:
        return QStringLiteral("nanovna_v1");
    case VnaDriverOverride::NanoVNA_V2:
        return QStringLiteral("nanovna_v2");
    case VnaDriverOverride::VNA6000:
        return QStringLiteral("vna6000");
    case VnaDriverOverride::LiteVNA64:
        return QStringLiteral("litevna64");
    case VnaDriverOverride::Auto:
    default:
        return QStringLiteral("auto");
    }
}

VnaDriverOverride vnaDriverOverrideFromKey(const QString &key, bool *ok)
{
    const QString normalized = key.trimmed().toLower();
    VnaDriverOverride parsed = VnaDriverOverride::Auto;
    bool valid = true;
    if (normalized == QLatin1String("auto") || normalized.isEmpty()) {
        parsed = VnaDriverOverride::Auto;
    } else if (normalized == QLatin1String("nanovna_v1")) {
        parsed = VnaDriverOverride::NanoVNA_V1;
    } else if (normalized == QLatin1String("nanovna_v2")) {
        parsed = VnaDriverOverride::NanoVNA_V2;
    } else if (normalized == QLatin1String("vna6000")) {
        parsed = VnaDriverOverride::VNA6000;
    } else if (normalized == QLatin1String("litevna64")) {
        parsed = VnaDriverOverride::LiteVNA64;
    } else {
        valid = false;
        parsed = VnaDriverOverride::Auto;
    }
    if (ok != nullptr) {
        *ok = valid;
    }
    return parsed;
}

namespace {

void requireV2BinaryIndicate(ITransport &transport, const QString &driver_name)
{
    const QString version = probeIndicate(transport);
    if (version == QLatin1String("v2") || version == QLatin1String("lite_vna_64")) {
        return;
    }
    const QString reply = version.isEmpty() ? QStringLiteral("no reply") : version;
    throw HardwareError(
        QStringLiteral("Selected %1 driver requires a V2 binary indicate reply on %2 (got %3)")
            .arg(driver_name, transport.portName(), reply));
}

}  // namespace

std::unique_ptr<VNA> createVnaWithOverride(ITransport &transport, VnaDriverOverride driver_override)
{
    switch (driver_override) {
    case VnaDriverOverride::Auto:
        return detectAndCreateVna(transport);
    case VnaDriverOverride::NanoVNA_V1: {
        const DetectedVna detected = detectVna(transport);
        if (detected.kind == VnaKind::NanoVNA_H4 || detected.kind == VnaKind::NanoVNA_H
            || detected.kind == VnaKind::NanoVNA) {
            return createVna(transport, detected.kind);
        }
        return createVna(transport, VnaKind::NanoVNA_H4);
    }
    case VnaDriverOverride::NanoVNA_V2:
        requireV2BinaryIndicate(transport, QStringLiteral("NanoVNA-V2"));
        return createVna(transport, VnaKind::NanoVNA_V2);
    case VnaDriverOverride::VNA6000:
        requireV2BinaryIndicate(transport, QStringLiteral("NanoRFE VNA6000"));
        return createVna(transport, VnaKind::VNA6000);
    case VnaDriverOverride::LiteVNA64:
        requireV2BinaryIndicate(transport, QStringLiteral("LiteVNA 64 / 67"));
        return createVna(transport, VnaKind::LiteVNA64);
    default:
        throw HardwareError(QStringLiteral("unsupported VNA driver override"));
    }
}

}  // namespace nanovna
