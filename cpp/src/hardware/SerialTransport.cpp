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

#include "hardware/SerialTransport.h"

#include <QElapsedTimer>
#include <QMutexLocker>
#include <QThread>

namespace nanovna {

SerialTransport::SerialTransport(SerialSettings settings)
    : settings_(std::move(settings))
{
}

SerialTransport::~SerialTransport()
{
    close();
}

bool SerialTransport::ensurePortLocked()
{
    if (!port_) {
        port_ = std::make_unique<QSerialPort>();
        return true;
    }
    return checkAffinityLocked();
}

bool SerialTransport::checkAffinityLocked() const
{
    if (!port_) {
        return true;
    }
    if (port_->thread() != QThread::currentThread()) {
        return false;
    }
    return true;
}

bool SerialTransport::movePortToThread(QThread *thread)
{
    QMutexLocker lock(&mutex_);
    if (thread == nullptr) {
        setError(QStringLiteral("cannot move serial port to a null thread"));
        return false;
    }
    if (port_ && port_->isOpen()) {
        port_->close();
    }
    if (!port_) {
        port_ = std::make_unique<QSerialPort>();
    }
    port_->moveToThread(thread);
    return port_->thread() == thread;
}

bool SerialTransport::open()
{
    QMutexLocker lock(&mutex_);
    last_error_.clear();
    if (settings_.port_name.isEmpty()) {
        setError(QStringLiteral("serial port name is empty"));
        return false;
    }
    if (!ensurePortLocked()) {
        setError(QStringLiteral(
            "QSerialPort must be opened on the thread that uses it; call open() "
            "from the SweepWorker thread or movePortToThread() first"));
        return false;
    }
    if (port_->isOpen()) {
        return true;
    }

    port_->setPortName(settings_.port_name);
    if (!port_->open(QIODevice::ReadWrite)) {
        setError(QStringLiteral("failed to open %1: %2")
                     .arg(settings_.port_name, port_->errorString()));
        return false;
    }

    const bool configured =
        port_->setBaudRate(settings_.baud_rate) && port_->setDataBits(QSerialPort::Data8)
        && port_->setParity(QSerialPort::NoParity) && port_->setStopBits(QSerialPort::OneStop)
        && port_->setFlowControl(QSerialPort::NoFlowControl);
    if (!configured) {
        setError(QStringLiteral("failed to configure %1 as 8N1 %2 baud: %3")
                     .arg(settings_.port_name)
                     .arg(settings_.baud_rate)
                     .arg(port_->errorString()));
        port_->close();
        return false;
    }

    // Match pyserial: request DTR/RTS, but tolerate ports that cannot set them
    // (pseudo-terminals used in tests).
    port_->setDataTerminalReady(settings_.dtr);
    port_->setRequestToSend(settings_.rts);
    return true;
}

void SerialTransport::close()
{
    QMutexLocker lock(&mutex_);
    if (port_ && port_->isOpen()) {
        port_->close();
    }
}

bool SerialTransport::isOpen() const
{
    QMutexLocker lock(&mutex_);
    return port_ && port_->isOpen();
}

qint64 SerialTransport::write(const QByteArray &data)
{
    QMutexLocker lock(&mutex_);
    if (!port_ || !port_->isOpen()) {
        setError(QStringLiteral("serial port %1 is closed").arg(settings_.port_name));
        return -1;
    }
    if (!checkAffinityLocked()) {
        setError(QStringLiteral("serial write from the wrong thread"));
        return -1;
    }
    const qint64 written = port_->write(data);
    if (written < 0) {
        setError(QStringLiteral("write to %1 failed: %2")
                     .arg(settings_.port_name, port_->errorString()));
        return written;
    }
    if (!port_->waitForBytesWritten(settings_.timeout_ms > 0 ? settings_.timeout_ms : 50)) {
        setError(QStringLiteral("timeout writing to %1: %2")
                     .arg(settings_.port_name, port_->errorString()));
        return -1;
    }
    return written;
}

QByteArray SerialTransport::read(qint64 max_size)
{
    QMutexLocker lock(&mutex_);
    if (!port_ || !port_->isOpen() || max_size <= 0 || !checkAffinityLocked()) {
        return {};
    }

    QByteArray out;
    QElapsedTimer timer;
    timer.start();
    while (static_cast<qint64>(out.size()) < max_size) {
        if (port_->bytesAvailable() > 0) {
            const qint64 want = max_size - static_cast<qint64>(out.size());
            out.append(port_->read(want));
            continue;
        }
        const qint64 elapsed = timer.elapsed();
        const int remaining =
            settings_.timeout_ms - static_cast<int>(elapsed > settings_.timeout_ms
                                                        ? settings_.timeout_ms
                                                        : elapsed);
        if (remaining <= 0) {
            break;
        }
        if (!port_->waitForReadyRead(remaining)) {
            break;
        }
    }
    return out;
}

QByteArray SerialTransport::readLine()
{
    QMutexLocker lock(&mutex_);
    if (!port_ || !port_->isOpen() || !checkAffinityLocked()) {
        return {};
    }
    QByteArray out;
    QElapsedTimer timer;
    timer.start();
    while (true) {
        if (port_->canReadLine() || port_->bytesAvailable() > 0) {
            const QByteArray chunk = port_->readLine();
            if (!chunk.isEmpty()) {
                out.append(chunk);
                if (out.contains('\n')) {
                    return out;
                }
            }
        }
        const qint64 elapsed = timer.elapsed();
        const int remaining =
            settings_.timeout_ms - static_cast<int>(elapsed > settings_.timeout_ms
                                                        ? settings_.timeout_ms
                                                        : elapsed);
        if (remaining <= 0) {
            break;
        }
        if (!port_->waitForReadyRead(remaining) && port_->bytesAvailable() <= 0) {
            break;
        }
    }
    return out;
}

QByteArray SerialTransport::readUntilPrompt()
{
    QByteArray collected;
    int empty_retries = 0;
    while (isOpen()) {
        const QByteArray line = readLine();
        if (line.isEmpty()) {
            ++empty_retries;
            if (empty_retries > 8) {
                break;
            }
            continue;
        }
        empty_retries = 0;
        collected.append(line);
        if (line.trimmed().startsWith("ch>")) {
            break;
        }
    }
    return collected;
}

void SerialTransport::drain()
{
    if (!isOpen()) {
        return;
    }
    const int previous = timeout();
    setTimeout(50);
    for (int i = 0; i < 512; ++i) {
        const QByteArray chunk = read(128);
        if (chunk.isEmpty()) {
            setTimeout(previous);
            return;
        }
    }
    setTimeout(previous);
    QMutexLocker lock(&mutex_);
    setError(QStringLiteral("unable to drain all data from %1").arg(settings_.port_name));
}

void SerialTransport::setTimeout(int timeout_ms)
{
    QMutexLocker lock(&mutex_);
    settings_.timeout_ms = timeout_ms < 0 ? 0 : timeout_ms;
}

int SerialTransport::timeout() const
{
    QMutexLocker lock(&mutex_);
    return settings_.timeout_ms;
}

QString SerialTransport::portName() const
{
    QMutexLocker lock(&mutex_);
    return settings_.port_name;
}

QString SerialTransport::lastError() const
{
    QMutexLocker lock(&mutex_);
    return last_error_;
}

void SerialTransport::setBaudRate(qint32 baud_rate)
{
    QMutexLocker lock(&mutex_);
    settings_.baud_rate = baud_rate;
    if (port_ && port_->isOpen() && checkAffinityLocked()) {
        port_->setBaudRate(baud_rate);
    }
}

void SerialTransport::setError(const QString &message)
{
    last_error_ = message;
}

}  // namespace nanovna
