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

#include "hardware/MockTransport.h"

#include <algorithm>

namespace nanovna {

MockTransport::MockTransport(QString port_name)
    : port_name_(std::move(port_name))
{
}

bool MockTransport::open()
{
    if (fail_open_) {
        last_error_ = QStringLiteral("mock open failed");
        open_ = false;
        return false;
    }
    open_ = true;
    last_error_.clear();
    return true;
}

void MockTransport::close()
{
    open_ = false;
}

bool MockTransport::isOpen() const
{
    return open_;
}

qint64 MockTransport::write(const QByteArray &data)
{
    if (!open_) {
        last_error_ = QStringLiteral("mock transport is closed");
        return -1;
    }
    written_.append(data);
    if (write_hook_) {
        write_hook_(*this, data);
    }
    return static_cast<qint64>(data.size());
}

QByteArray MockTransport::read(qint64 max_size)
{
    if (!open_ || max_size <= 0 || incoming_.isEmpty()) {
        return {};
    }
    qint64 take = std::min(max_size, static_cast<qint64>(incoming_.size()));
    if (read_limit_ >= 0) {
        take = std::min(take, read_limit_);
    }
    const QByteArray out = incoming_.left(static_cast<qsizetype>(take));
    incoming_.remove(0, static_cast<qsizetype>(take));
    return out;
}

QByteArray MockTransport::readLine()
{
    if (!open_ || incoming_.isEmpty()) {
        return {};
    }
    const qsizetype newline = incoming_.indexOf('\n');
    if (newline < 0) {
        return read(incoming_.size());
    }
    return read(static_cast<qint64>(newline) + 1);
}

QByteArray MockTransport::readUntilPrompt()
{
    QByteArray collected;
    while (open_) {
        const QByteArray line = readLine();
        if (line.isEmpty()) {
            break;
        }
        collected.append(line);
        const QByteArray trimmed = line.trimmed();
        if (trimmed.startsWith("ch>")) {
            break;
        }
    }
    return collected;
}

void MockTransport::drain()
{
    incoming_.clear();
}

void MockTransport::setTimeout(int timeout_ms)
{
    timeout_ms_ = timeout_ms;
}

int MockTransport::timeout() const
{
    return timeout_ms_;
}

QString MockTransport::portName() const
{
    return port_name_;
}

QString MockTransport::lastError() const
{
    return last_error_;
}

void MockTransport::queueIncoming(const QByteArray &data)
{
    incoming_.append(data);
}

void MockTransport::setWriteHook(WriteHook hook)
{
    write_hook_ = std::move(hook);
}

void MockTransport::setFailOpen(bool fail)
{
    fail_open_ = fail;
}

void MockTransport::setReadLimit(qint64 max_bytes_per_read)
{
    read_limit_ = max_bytes_per_read;
}

}  // namespace nanovna
