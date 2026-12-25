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

#include <QRecursiveMutex>
#include <QSerialPort>
#include <QString>
#include <QThread>
#include <memory>

namespace nanovna {

struct SerialSettings {
    QString port_name;
    qint32 baud_rate = 115200;
    int timeout_ms = 50;
    bool dtr = true;
    bool rts = true;
};

// QSerialPort is created lazily on the thread that first calls open().
// SweepWorker must open and use this transport on the worker thread.
// All I/O is serialized with a recursive mutex matching Serial.py's RLock.
class SerialTransport : public ITransport
{
public:
    explicit SerialTransport(SerialSettings settings = {});
    ~SerialTransport() override;

    SerialTransport(const SerialTransport &) = delete;
    SerialTransport &operator=(const SerialTransport &) = delete;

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

    void setBaudRate(qint32 baud_rate);
    [[nodiscard]] qint32 baudRate() const { return settings_.baud_rate; }

    // Move an already-created port onto the sweep thread before open().
    bool movePortToThread(QThread *thread);

private:
    [[nodiscard]] bool ensurePortLocked();
    [[nodiscard]] bool checkAffinityLocked() const;
    void setError(const QString &message);

    SerialSettings settings_;
    std::unique_ptr<QSerialPort> port_;
    QString last_error_;
    mutable QRecursiveMutex mutex_;
};

}  // namespace nanovna

