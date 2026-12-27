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

#include "hardware/Transport.h"
#include "hardware/VNA.h"

#include <QMetaType>
#include <QString>
#include <memory>

namespace nanovna {

enum class VnaKind {
    Unknown,
    NanoVNA,
    NanoVNA_H,
    NanoVNA_H4,
    NanoVNA_V2,
    VNA6000,
    LiteVNA64,
    Unsupported,
};

struct DetectedVna {
    VnaKind kind = VnaKind::Unknown;
    QString name;
    QString firmware_info;
};

// User-selectable driver family. Auto keeps VID/PID + probe detection.
// Upstream Hardware.py / NanoVNA_V2.py do not identify VNA6000 from board
// revision or hardware ID, so Auto still treats a V2 indicate reply as S-A-A-2.
enum class VnaDriverOverride {
    Auto = 0,
    NanoVNA_V1 = 1,
    NanoVNA_V2 = 2,
    VNA6000 = 3,
    LiteVNA64 = 4,
};

[[nodiscard]] QString probeIndicate(ITransport &transport);
[[nodiscard]] QString readV1Info(ITransport &transport);
[[nodiscard]] DetectedVna detectVna(ITransport &transport);
[[nodiscard]] std::unique_ptr<VNA> createVna(ITransport &transport, VnaKind kind);
[[nodiscard]] std::unique_ptr<VNA> detectAndCreateVna(ITransport &transport);
[[nodiscard]] std::unique_ptr<VNA> createVnaWithOverride(
    ITransport &transport, VnaDriverOverride driver_override = VnaDriverOverride::Auto);
[[nodiscard]] bool isValidVnaDriverOverride(int value) noexcept;
[[nodiscard]] VnaDriverOverride vnaDriverOverrideFromInt(int value) noexcept;
[[nodiscard]] QString vnaDriverOverrideKey(VnaDriverOverride driver_override);
[[nodiscard]] VnaDriverOverride vnaDriverOverrideFromKey(const QString &key, bool *ok = nullptr);

}  // namespace nanovna

Q_DECLARE_METATYPE(nanovna::VnaDriverOverride)
