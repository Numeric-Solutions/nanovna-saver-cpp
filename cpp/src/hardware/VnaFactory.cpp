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

namespace nanovna {
namespace {

QString classifyV1Info(const QString &info)
{
    const struct {
        const char *search;
        const char *name;
    } table[] = {
        {"NanoVNA-H 4", "H4"},
        {"NanoVNA-H", "H"},
        {"NanoVNA", "NanoVNA"},
    };
    for (const auto &entry : table) {
        if (info.contains(QLatin1String(entry.search))) {
            return QString::fromLatin1(entry.name);
        }
    }
    return QStringLiteral("Unknown");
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
        // Distinguish VNA6000 by reading hardware revision after a protocol reset.
        transport.write(QByteArray(8, '\0'));
        QByteArray cmd;
        cmd.append(static_cast<char>(kV2CmdRead));
        cmd.append(static_cast<char>(kV2AddrDeviceVariant));
        cmd.append(static_cast<char>(kV2CmdRead));
        cmd.append(static_cast<char>(kV2AddrHardwareRevision));
        transport.write(cmd);
        const QByteArray resp = transport.read(2);
        if (resp.size() == 2) {
            const int variant = static_cast<unsigned char>(resp.at(0));
            const int revision = static_cast<unsigned char>(resp.at(1));
            if (variant >= 3 || revision >= 5) {
                detected.kind = VnaKind::VNA6000;
                detected.name = QStringLiteral("VNA6000");
                return detected;
            }
        }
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
        } else {
            detected.kind = VnaKind::NanoVNA;
            detected.name = QStringLiteral("NanoVNA");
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
    case VnaKind::NanoVNA_H: {
        auto vna = std::make_unique<NanoVNA>(transport);
        return vna;
    }
    case VnaKind::LiteVNA64:
        return std::make_unique<LiteVNA64>(transport);
    case VnaKind::VNA6000:
        return std::make_unique<NanoVNA_VNA6000>(transport);
    case VnaKind::NanoVNA_V2:
        return std::make_unique<NanoVNA_V2>(transport);
    case VnaKind::NanoVNA:
    case VnaKind::Unknown:
    default:
        return std::make_unique<NanoVNA>(transport);
    }
}

std::unique_ptr<VNA> detectAndCreateVna(ITransport &transport)
{
    const DetectedVna detected = detectVna(transport);
    if (detected.kind == VnaKind::Unknown) {
        throw HardwareError(QStringLiteral("No VNA detected on %1").arg(transport.portName()));
    }
    return createVna(transport, detected.kind);
}

}  // namespace nanovna
