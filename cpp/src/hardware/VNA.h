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
#include "hardware/ProtocolParse.h"

#include <QString>
#include <QStringList>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace nanovna {

class HardwareError : public std::runtime_error
{
public:
    explicit HardwareError(const QString &message)
        : std::runtime_error(message.toStdString())
        , message_(message)
    {
    }

    [[nodiscard]] const QString &qmessage() const noexcept { return message_; }

private:
    QString message_;
};

class VNA
{
public:
    virtual ~VNA() = default;

    [[nodiscard]] virtual QString name() const = 0;
    [[nodiscard]] virtual QString version() const = 0;
    [[nodiscard]] virtual QStringList features() const = 0;
    [[nodiscard]] virtual std::vector<int> validDatapoints() const = 0;
    [[nodiscard]] virtual std::int64_t sweepMaxFreqHz() const = 0;
    [[nodiscard]] virtual std::int64_t sweepMinFreqHz() const = 0;
    [[nodiscard]] virtual int bandwidth() const = 0;
    virtual void setBandwidth(int bandwidth_hz) = 0;
    [[nodiscard]] virtual int datapoints() const = 0;
    virtual void setDatapoints(int points) = 0;
    [[nodiscard]] virtual std::vector<Complex> readValues(const QString &channel) = 0;
    [[nodiscard]] virtual std::vector<std::int64_t> readFrequencies() = 0;
    virtual void setSweep(std::int64_t start_hz, std::int64_t stop_hz) = 0;
    virtual void resetSweep(std::int64_t start_hz, std::int64_t stop_hz) = 0;
    virtual void pause() = 0;
    virtual void resume() = 0;
    virtual void reconnect() = 0;
    [[nodiscard]] virtual bool isValid() const = 0;
    [[nodiscard]] virtual bool connected() const = 0;
    [[nodiscard]] virtual bool validateInput() const { return false; }
};

}  // namespace nanovna
