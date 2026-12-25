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

[[nodiscard]] QString probeIndicate(ITransport &transport);
[[nodiscard]] QString readV1Info(ITransport &transport);
[[nodiscard]] DetectedVna detectVna(ITransport &transport);
[[nodiscard]] std::unique_ptr<VNA> createVna(ITransport &transport, VnaKind kind);
[[nodiscard]] std::unique_ptr<VNA> detectAndCreateVna(ITransport &transport);

}  // namespace nanovna
