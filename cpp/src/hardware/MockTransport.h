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

#include <QByteArray>
#include <QString>
#include <functional>

namespace nanovna {

class MockTransport : public ITransport
{
public:
    using WriteHook = std::function<void(MockTransport &, const QByteArray &)>;

    explicit MockTransport(QString port_name = QStringLiteral("mock"));

    bool open() override;
    void close() override;
    [[nodiscard]] bool isOpen() const override;
    qint64 write(const QByteArray &data) override;
    [[nodiscard]] QByteArray read(qint64 max_size) override;
    [[nodiscard]] QByteArray readLine() override;
    [[nodiscard]] QByteArray readUntilPrompt() override;
    void drain() override;
    void setTimeout(int timeout_ms) override;
    [[nodiscard]] int timeout() const override;
    [[nodiscard]] QString portName() const override;
    [[nodiscard]] QString lastError() const override;

    void queueIncoming(const QByteArray &data);
    void setWriteHook(WriteHook hook);
    void setFailOpen(bool fail);
    void setReadLimit(qint64 max_bytes_per_read);
    [[nodiscard]] QByteArray written() const { return written_; }
    void clearWritten() { written_.clear(); }
    [[nodiscard]] QByteArray incoming() const { return incoming_; }

private:
    QString port_name_;
    QString last_error_;
    QByteArray incoming_;
    QByteArray written_;
    WriteHook write_hook_;
    int timeout_ms_ = 50;
    qint64 read_limit_ = -1;
    bool open_ = false;
    bool fail_open_ = false;
};

}  // namespace nanovna
