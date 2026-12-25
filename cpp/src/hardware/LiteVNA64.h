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

#include "hardware/NanoVNA_V2.h"

namespace nanovna {

inline constexpr std::uint8_t kLiteVnaAddrVbatMillivolts = 0x5C;

class LiteVNA64 : public NanoVNA_V2
{
public:
    explicit LiteVNA64(ITransport &transport, bool initialize = true);

    [[nodiscard]] QString name() const override;
    [[nodiscard]] QString version() const override;
    [[nodiscard]] std::vector<int> validDatapoints() const override;
    [[nodiscard]] std::int64_t sweepMaxFreqHz() const override;
    [[nodiscard]] std::int64_t sweepMinFreqHz() const override;
    void setSweep(std::int64_t start_hz, std::int64_t stop_hz) override;
    [[nodiscard]] std::vector<Complex> readValues(const QString &channel) override;
    void setBandwidth(int bandwidth_hz) override;
    void reconnect() override;

    [[nodiscard]] double readVbatVolts();
    static bool isLiteVna64(ITransport &transport);

protected:
    void initFeatures() override;
    void exitUsbMode();
};

}  // namespace nanovna
