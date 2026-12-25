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

#pragma once

#include <QString>
#include <cstdint>
#include <vector>

namespace nanovna {

struct UsbDeviceType {
    quint16 vid = 0;
    quint16 pid = 0;
    QString name;
};

struct DiscoveredInterface {
    QString port;
    QString type_name;
    QString description;
    QString serial_number;
    quint16 vid = 0;
    quint16 pid = 0;
};

[[nodiscard]] const std::vector<UsbDeviceType> &usbDeviceTypes();
[[nodiscard]] QString usbTypeName(quint16 vid, quint16 pid);
[[nodiscard]] std::vector<DiscoveredInterface> discoverInterfaces();

}  // namespace nanovna
