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

#include "hardware/DeviceDiscovery.h"

#include <QSerialPortInfo>

namespace nanovna {
namespace {

bool looksLikeV2HardwareId(const QSerialPortInfo &info)
{
    const QString haystack = info.serialNumber() + QLatin1Char(' ') + info.systemLocation()
        + QLatin1Char(' ') + info.description() + QLatin1Char(' ') + info.manufacturer();
    return haystack.contains(QLatin1String("VID_04B4"), Qt::CaseInsensitive)
        && haystack.contains(QLatin1String("PID_0008"), Qt::CaseInsensitive);
}

}  // namespace

const std::vector<UsbDeviceType> &usbDeviceTypes()
{
    static const std::vector<UsbDeviceType> types = {
        {0x0483, 0x5740, QStringLiteral("NanoVNA")},
        {0x16C0, 0x0483, QStringLiteral("AVNA")},
        {0x04B4, 0x0008, QStringLiteral("S-A-A-2")},
    };
    return types;
}

QString usbTypeName(quint16 vid, quint16 pid)
{
    for (const UsbDeviceType &type : usbDeviceTypes()) {
        if (type.vid == vid && type.pid == pid) {
            return type.name;
        }
    }
    return {};
}

std::vector<DiscoveredInterface> discoverInterfaces()
{
    std::vector<DiscoveredInterface> interfaces;
    const auto ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : ports) {
        quint16 vid = info.hasVendorIdentifier() ? info.vendorIdentifier() : quint16{0};
        quint16 pid = info.hasProductIdentifier() ? info.productIdentifier() : quint16{0};
        if (vid == 0 && pid == 0 && looksLikeV2HardwareId(info)) {
            vid = 0x04B4;
            pid = 0x0008;
        }
        const QString type_name = usbTypeName(vid, pid);
        if (type_name.isEmpty()) {
            continue;
        }
        DiscoveredInterface iface;
        iface.port = info.portName();
        if (iface.port.isEmpty()) {
            iface.port = info.systemLocation();
        }
        iface.type_name = type_name;
        iface.description = info.description();
        iface.serial_number = info.serialNumber();
        iface.vid = vid;
        iface.pid = pid;
        interfaces.push_back(std::move(iface));
    }
    return interfaces;
}

}  // namespace nanovna
