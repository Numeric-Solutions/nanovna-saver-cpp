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

#include "hardware/MockTransport.h"
#include "hardware/NanoVNA_V2.h"
#include "hardware/ProtocolParse.h"

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QThread>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <vector>

namespace mock {

inline void appendLe32(QByteArray &out, std::int32_t value)
{
    std::uint32_t u = 0;
    std::memcpy(&u, &value, sizeof(u));
    out.append(static_cast<char>(u & 0xFFU));
    out.append(static_cast<char>((u >> 8) & 0xFFU));
    out.append(static_cast<char>((u >> 16) & 0xFFU));
    out.append(static_cast<char>((u >> 24) & 0xFFU));
}

inline void appendLe16(QByteArray &out, std::int16_t value)
{
    std::uint16_t u = 0;
    std::memcpy(&u, &value, sizeof(u));
    out.append(static_cast<char>(u & 0xFFU));
    out.append(static_cast<char>((u >> 8) & 0xFFU));
}

inline QByteArray fifoPacket(std::int32_t fwd_re, std::int32_t fwd_im, std::int32_t s11_re,
                             std::int32_t s11_im, std::int32_t s21_re, std::int32_t s21_im,
                             std::int16_t index)
{
    QByteArray packet;
    appendLe32(packet, fwd_re);
    appendLe32(packet, fwd_im);
    appendLe32(packet, s11_re);
    appendLe32(packet, s11_im);
    appendLe32(packet, s21_re);
    appendLe32(packet, s21_im);
    appendLe16(packet, index);
    packet.append(QByteArray(6, '\0'));
    return packet;
}

// Tests that call setHoldDataRead(true) must also install ReleaseHoldOnExit.
// VnaController is declared first, so its destructor runs after the local
// shared_ptr and waits for a worker that is still blocked in the hold.
// ~V1Device() cannot free that worker: the transport factory still owns the
// device until the controller is gone.
class V1Device
{
public:
    QString firmware = QStringLiteral("1.0.7");
    QString info = QStringLiteral("Board: NanoVNA-H 4\nNanoVNA-H 4");
    QString help = QStringLiteral("commands: help info version sweep scan frequencies data bandwidth pause resume");
    bool scan_mask = true;
    bool timeout_next = false;
    bool malformed_next = false;
    std::atomic<bool> empty_data{false};
    std::atomic<bool> in_data_read{false};
    std::atomic<bool> fail_sweep_command{false};
    std::atomic<bool> hold_data_read{false};
    std::atomic<int> reads_to_allow{0};
    std::atomic<int> data_delay_ms{0};
    std::atomic<int> s11_re_milli{100};
    std::atomic<int> data_reads{0};
    std::atomic<bool> hold_bandwidth{false};
    std::atomic<bool> in_bandwidth_wait{false};
    std::atomic<int> bandwidth_replies_to_allow{0};
    std::atomic<int> bandwidth_commands{0};
    std::atomic<bool> silence_bandwidth{false};
    int reject_bandwidth_hz = 0;
    int bandwidth_hz = 1000;
    int points = 11;
    std::int64_t start_hz = 1000000;
    std::int64_t stop_hz = 11000000;
    QByteArray last_command;
    nanovna::MockTransport *transport = nullptr;

    ~V1Device()
    {
        setHoldDataRead(false);
        setHoldBandwidth(false);
    }

    void attach(nanovna::MockTransport &port)
    {
        transport = &port;
        port.setWriteHook([this](nanovna::MockTransport &device_port, const QByteArray &data) {
            handle(device_port, data);
        });
    }

    void closePort()
    {
        setHoldDataRead(false);
        setHoldBandwidth(false);
        if (transport != nullptr) {
            transport->close();
        }
    }

    void setHoldBandwidth(bool hold)
    {
        {
            std::lock_guard<std::mutex> lock(bandwidth_hold_mutex_);
            hold_bandwidth.store(hold);
            if (!hold) {
                bandwidth_replies_to_allow.store(0);
            }
        }
        if (!hold) {
            bandwidth_hold_cv_.notify_all();
        }
    }

    void releaseOneBandwidthReply()
    {
        {
            std::lock_guard<std::mutex> lock(bandwidth_hold_mutex_);
            bandwidth_replies_to_allow.fetch_add(1);
        }
        bandwidth_hold_cv_.notify_all();
    }

    void setHoldDataRead(bool hold)
    {
        {
            std::lock_guard<std::mutex> lock(hold_mutex_);
            hold_data_read.store(hold);
            if (!hold) {
                reads_to_allow.store(0);
            }
        }
        if (!hold) {
            hold_cv_.notify_all();
        }
    }

    void releaseOneDataRead()
    {
        {
            std::lock_guard<std::mutex> lock(hold_mutex_);
            reads_to_allow.fetch_add(1);
        }
        hold_cv_.notify_all();
    }

    void handle(nanovna::MockTransport &port, const QByteArray &data)
    {
        if (timeout_next) {
            timeout_next = false;
            return;
        }
        QByteArray cmd = data;
        while (cmd.endsWith('\r') || cmd.endsWith('\n')) {
            cmd.chop(1);
        }
        last_command = cmd;
        if (cmd.isEmpty()) {
            port.queueIncoming("ch> ");
            return;
        }
        const QString text = QString::fromLatin1(cmd);
        QByteArray response;
        response.append(cmd);
        response.append("\r\n");
        if (malformed_next && (text.startsWith(QLatin1String("data"))
                               || text.startsWith(QLatin1String("scan"))
                               || text == QLatin1String("frequencies"))) {
            malformed_next = false;
            response.append("not-a-number\r\nch> ");
            port.queueIncoming(response);
            return;
        }
        if (text == QLatin1String("version")) {
            response.append(firmware.toLatin1());
            response.append("\r\n");
        } else if (text == QLatin1String("info")) {
            response.append(info.toLatin1());
            response.append("\r\n");
        } else if (text == QLatin1String("help")) {
            response.append(help.toLatin1());
            response.append("\r\n");
        } else if (text == QLatin1String("bandwidth")) {
            response.append("bandwidth {10|33|50|100|200|250|333|500|1000|2000|4000}\r\n");
        } else if (text.startsWith(QLatin1String("bandwidth "))) {
            bandwidth_commands.fetch_add(1);
            if (silence_bandwidth.load()) {
                return;
            }
            waitForBandwidthReply();
            const int requested = text.mid(QStringLiteral("bandwidth ").size()).toInt();
            if (reject_bandwidth_hz > 0 && requested == reject_bandwidth_hz) {
                response.append("invalid bandwidth\r\n");
            } else {
                bandwidth_hz = requested;
            }
        } else if (text.startsWith(QLatin1String("sweep "))
                   || text.startsWith(QLatin1String("scan "))) {
            if (fail_sweep_command.load() && text.startsWith(QLatin1String("sweep "))) {
                return;
            }
            const QStringList parts = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);
            if (parts.size() >= 4) {
                start_hz = parts[1].toLongLong();
                stop_hz = parts[2].toLongLong();
                points = parts[3].toInt();
            }
            if (text == QLatin1String("frequencies") || text.endsWith(QLatin1String("0b001"))) {
                appendFrequencies(response);
            } else if (text.endsWith(QLatin1String("0b110"))) {
                beginDataRead();
                data_reads.fetch_add(1);
                if (!empty_data.load()) {
                    appendData(response, text);
                }
            }
        } else if (text == QLatin1String("frequencies")) {
            appendFrequencies(response);
        } else if (text == QLatin1String("data 0") || text == QLatin1String("data 1")) {
            beginDataRead();
            data_reads.fetch_add(1);
            if (!empty_data.load()) {
                appendData(response, text);
            }
        } else if (text == QLatin1String("pause") || text == QLatin1String("resume")) {
            // prompt only
        }
        response.append("ch> ");
        port.queueIncoming(response);
    }

    void waitForBandwidthReply()
    {
        in_bandwidth_wait.store(true);
        std::unique_lock<std::mutex> lock(bandwidth_hold_mutex_);
        bandwidth_hold_cv_.wait(lock, [this]() {
            return !hold_bandwidth.load() || bandwidth_replies_to_allow.load() > 0;
        });
        if (hold_bandwidth.load() && bandwidth_replies_to_allow.load() > 0) {
            bandwidth_replies_to_allow.fetch_sub(1);
        }
        in_bandwidth_wait.store(false);
    }

    void beginDataRead()
    {
        in_data_read.store(true);
        {
            std::unique_lock<std::mutex> lock(hold_mutex_);
            hold_cv_.wait(lock, [this]() {
                return !hold_data_read.load() || reads_to_allow.load() > 0;
            });
            if (hold_data_read.load() && reads_to_allow.load() > 0) {
                reads_to_allow.fetch_sub(1);
            }
        }
        const int delay_ms = data_delay_ms.load();
        if (delay_ms > 0) {
            QThread::msleep(static_cast<unsigned long>(delay_ms));
        }
        in_data_read.store(false);
    }

    void appendFrequencies(QByteArray &response) const
    {
        const double step =
            points > 1 ? static_cast<double>(stop_hz - start_hz) / static_cast<double>(points - 1)
                       : 0.0;
        for (int i = 0; i < points; ++i) {
            const auto freq =
                start_hz + static_cast<std::int64_t>(std::llround(step * static_cast<double>(i)));
            response.append(nanovna::formatInt64(freq));
            response.append("\r\n");
        }
    }

    void appendData(QByteArray &response, const QString &text) const
    {
        const bool mask = text.contains(QLatin1String("0b110"));
        const bool s21 = text == QLatin1String("data 1");
        const double s11_re = static_cast<double>(s11_re_milli.load()) / 1000.0;
        const QByteArray s11_re_text = QByteArray::number(s11_re, 'f', 2);
        for (int i = 0; i < points; ++i) {
            if (mask) {
                response.append(s11_re_text);
                response.append(" -0.20 0.30 0.40\r\n");
            } else if (s21) {
                response.append("0.30 0.40\r\n");
            } else {
                response.append(s11_re_text);
                response.append(" -0.20\r\n");
            }
        }
    }

private:
    std::mutex hold_mutex_;
    std::condition_variable hold_cv_;
    std::mutex bandwidth_hold_mutex_;
    std::condition_variable bandwidth_hold_cv_;
};

class V2Device
{
public:
    std::uint8_t variant = 2;
    std::uint8_t protocol = 1;
    std::uint8_t hw_rev = 4;
    std::uint8_t fw_major = 1;
    std::uint8_t fw_minor = 2;
    bool lite = false;
    bool timeout_next_read = false;
    bool short_fifo = false;
    int register_delay_ms = 0;
    int fifo_index = 0;
    std::uint64_t start_hz = 200000000;
    std::uint64_t step_hz = 1000000;
    std::uint16_t points = 101;
    std::uint8_t average = 1;
    QByteArray writes;
    QByteArray pending_cmd;

    void attach(nanovna::MockTransport &transport)
    {
        if (lite) {
            variant = 2;
            hw_rev = 2;
            fw_major = 2;
            fw_minor = 2;
        }
        transport.setWriteHook([this](nanovna::MockTransport &port, const QByteArray &data) {
            handle(port, data);
        });
    }

    void handle(nanovna::MockTransport &port, const QByteArray &data)
    {
        writes.append(data);
        pending_cmd.append(data);
        consume(port);
    }

    void consume(nanovna::MockTransport &port)
    {
        while (!pending_cmd.isEmpty()) {
            const auto op = static_cast<unsigned char>(pending_cmd.at(0));
            if (op == 0x00) {
                int zeros = 0;
                while (zeros < pending_cmd.size()
                       && static_cast<unsigned char>(pending_cmd.at(zeros)) == 0x00) {
                    ++zeros;
                }
                pending_cmd.remove(0, zeros);
                continue;
            }
            if (op == nanovna::kV2CmdIndicate) {
                pending_cmd.remove(0, 1);
                port.queueIncoming("2");
                continue;
            }
            if (op == nanovna::kV2CmdRead) {
                if (pending_cmd.size() < 2) {
                    return;
                }
                const auto addr = static_cast<unsigned char>(pending_cmd.at(1));
                pending_cmd.remove(0, 2);
                if (timeout_next_read) {
                    timeout_next_read = false;
                    continue;
                }
                if (register_delay_ms > 0) {
                    QThread::msleep(static_cast<unsigned long>(register_delay_ms));
                }
                port.queueIncoming(QByteArray(1, static_cast<char>(readReg(addr))));
                continue;
            }
            if (op == nanovna::kV2CmdRead2) {
                if (pending_cmd.size() < 2) {
                    return;
                }
                pending_cmd.remove(0, 2);
                QByteArray resp;
                resp.append(static_cast<char>(0xE8));  // 1000 mV LE
                resp.append(static_cast<char>(0x03));
                port.queueIncoming(resp);
                continue;
            }
            if (op == nanovna::kV2CmdWrite) {
                if (pending_cmd.size() < 3) {
                    return;
                }
                const auto addr = static_cast<unsigned char>(pending_cmd.at(1));
                const auto value = static_cast<unsigned char>(pending_cmd.at(2));
                pending_cmd.remove(0, 3);
                if (addr == nanovna::kV2AddrAverage) {
                    average = value;
                }
                if (addr == nanovna::kV2AddrValuesFifo) {
                    fifo_index = 0;
                }
                continue;
            }
            if (op == nanovna::kV2CmdWrite2) {
                if (pending_cmd.size() < 4) {
                    return;
                }
                const auto addr = static_cast<unsigned char>(pending_cmd.at(1));
                const auto lo = static_cast<unsigned char>(pending_cmd.at(2));
                const auto hi = static_cast<unsigned char>(pending_cmd.at(3));
                pending_cmd.remove(0, 4);
                if (addr == nanovna::kV2AddrSweepPoints) {
                    points = static_cast<std::uint16_t>(lo | (hi << 8));
                }
                continue;
            }
            if (op == nanovna::kV2CmdWrite8) {
                if (pending_cmd.size() < 10) {
                    return;
                }
                const auto addr = static_cast<unsigned char>(pending_cmd.at(1));
                std::uint64_t value = 0;
                for (int i = 0; i < 8; ++i) {
                    value |= static_cast<std::uint64_t>(
                                 static_cast<unsigned char>(pending_cmd.at(2 + i)))
                        << (8 * i);
                }
                pending_cmd.remove(0, 10);
                if (addr == nanovna::kV2AddrSweepStart) {
                    start_hz = value;
                } else if (addr == nanovna::kV2AddrSweepStep) {
                    step_hz = value;
                }
                continue;
            }
            if (op == nanovna::kV2CmdReadFifo) {
                if (pending_cmd.size() < 3) {
                    return;
                }
                const int count = static_cast<unsigned char>(pending_cmd.at(2));
                pending_cmd.remove(0, 3);
                QByteArray fifo;
                const int emit_count = short_fifo ? std::max(0, count - 1) : count;
                for (int i = 0; i < emit_count; ++i) {
                    fifo.append(fifoPacket(1000, 0, 200, -100, 800, 50,
                                           static_cast<std::int16_t>(fifo_index)));
                    ++fifo_index;
                }
                port.queueIncoming(fifo);
                continue;
            }
            // Unknown opcode: drop one byte to avoid stalling tests.
            pending_cmd.remove(0, 1);
        }
    }

    [[nodiscard]] std::uint8_t readReg(std::uint8_t addr) const
    {
        switch (addr) {
        case nanovna::kV2AddrDeviceVariant:
            return variant;
        case nanovna::kV2AddrProtocolVersion:
            return protocol;
        case nanovna::kV2AddrHardwareRevision:
            return hw_rev;
        case nanovna::kV2AddrFwMajor:
            return fw_major;
        case nanovna::kV2AddrFwMinor:
            return fw_minor;
        case nanovna::kV2AddrAverage:
            return average;
        default:
            return 0;
        }
    }
};

}  // namespace mock
