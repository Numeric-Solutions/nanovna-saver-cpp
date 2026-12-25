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

#include <QByteArray>
#include <QString>
#include <cstdint>

namespace nanovna {

// Abstract byte pipe used by every VNA driver. Tests inject MockTransport;
// production uses SerialTransport.
class ITransport
{
public:
    virtual ~ITransport() = default;

    virtual bool open() = 0;
    virtual void close() = 0;
    [[nodiscard]] virtual bool isOpen() const = 0;
    virtual qint64 write(const QByteArray &data) = 0;
    [[nodiscard]] virtual QByteArray read(qint64 max_size) = 0;
    [[nodiscard]] virtual QByteArray readLine() = 0;
    [[nodiscard]] virtual QByteArray readUntilPrompt() = 0;
    virtual void drain() = 0;
    virtual void setTimeout(int timeout_ms) = 0;
    [[nodiscard]] virtual int timeout() const = 0;
    [[nodiscard]] virtual QString portName() const = 0;
    [[nodiscard]] virtual QString lastError() const = 0;
};

}  // namespace nanovna
