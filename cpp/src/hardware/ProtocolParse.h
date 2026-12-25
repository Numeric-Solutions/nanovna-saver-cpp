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

#include "core/RFTools.hpp"

#include <QByteArray>
#include <QString>
#include <cstdint>
#include <optional>
#include <string_view>

namespace nanovna {

// Locale-independent parsers. Never consult QLocale or the C locale
// decimal separator; VNA ASCII payloads always use '.' .
[[nodiscard]] std::optional<std::int64_t> parseInt64(std::string_view text);
[[nodiscard]] std::optional<double> parseDouble(std::string_view text);
[[nodiscard]] std::optional<Complex> parseComplexPair(std::string_view text);
[[nodiscard]] std::optional<std::int64_t> parseFrequencyLine(std::string_view text);

[[nodiscard]] QByteArray formatInt64(std::int64_t value);
[[nodiscard]] QString trimAscii(const QByteArray &line);

struct FirmwareVersion {
    int major = 0;
    int minor = 0;
    int revision = 0;
    QString note;

    [[nodiscard]] static FirmwareVersion parse(const QString &text);
    [[nodiscard]] static FirmwareVersion build(int major, int minor, int revision = 0,
                                               QString note = {});
    [[nodiscard]] QString toString() const;
    [[nodiscard]] auto operator<=>(const FirmwareVersion &other) const noexcept
    {
        if (major != other.major) {
            return major <=> other.major;
        }
        if (minor != other.minor) {
            return minor <=> other.minor;
        }
        return revision <=> other.revision;
    }
    [[nodiscard]] bool operator==(const FirmwareVersion &other) const noexcept
    {
        return major == other.major && minor == other.minor && revision == other.revision;
    }
};

}  // namespace nanovna
