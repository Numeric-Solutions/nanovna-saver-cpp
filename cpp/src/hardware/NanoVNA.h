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
#include <QStringList>
#include <utility>
#include <vector>

namespace nanovna {

class NanoVNA : public VNA
{
public:
    explicit NanoVNA(ITransport &transport, bool initialize = true);

    [[nodiscard]] QString name() const override;
    [[nodiscard]] QString version() const override;
    [[nodiscard]] QStringList features() const override;
    [[nodiscard]] std::vector<int> validDatapoints() const override;
    [[nodiscard]] std::int64_t sweepMaxFreqHz() const override;
    [[nodiscard]] std::int64_t sweepMinFreqHz() const override;
    [[nodiscard]] int bandwidth() const override;
    void setBandwidth(int bandwidth_hz) override;
    [[nodiscard]] int datapoints() const override;
    void setDatapoints(int points) override;
    [[nodiscard]] std::vector<Complex> readValues(const QString &channel) override;
    [[nodiscard]] std::vector<std::int64_t> readFrequencies() override;
    void setSweep(std::int64_t start_hz, std::int64_t stop_hz) override;
    void resetSweep(std::int64_t start_hz, std::int64_t stop_hz) override;
    void pause() override;
    void resume() override;
    void reconnect() override;
    [[nodiscard]] bool isValid() const override;
    [[nodiscard]] bool connected() const override;

    [[nodiscard]] QString firmwareInfo() const { return firmware_info_; }
    [[nodiscard]] FirmwareVersion firmwareVersion() const { return firmware_version_; }
    [[nodiscard]] ITransport &transport() { return transport_; }

protected:
    QStringList execCommand(const QString &command);
    void initializeFromDevice();
    virtual void initFeatures();
    void readFirmwareVersion();
    [[nodiscard]] int maxRetries() const;

    ITransport &transport_;
    QString device_name_ = QStringLiteral("NanoVNA");
    FirmwareVersion firmware_version_{};
    QString firmware_info_;
    QStringList features_;
    std::vector<int> valid_datapoints_{101, 51, 11};
    std::int64_t sweep_max_freq_hz_ = 300000000;
    std::int64_t sweep_min_freq_hz_ = 50000;
    int bandwidth_hz_ = 1000;
    int datapoints_ = 101;
    QString bw_method_ = QStringLiteral("ttrftech");
    QString sweep_method_ = QStringLiteral("sweep");
    std::int64_t start_hz_ = 0;
    std::int64_t stop_hz_ = 0;
    std::vector<std::pair<Complex, Complex>> sweep_data_;
    bool initialized_ = false;
};

class NanoVNA_H : public NanoVNA
{
public:
    explicit NanoVNA_H(ITransport &transport, bool initialize = true);

    [[nodiscard]] QString name() const override;
    [[nodiscard]] std::int64_t sweepMaxFreqHz() const override;
};

class NanoVNA_H4 : public NanoVNA
{
public:
    explicit NanoVNA_H4(ITransport &transport, bool initialize = true);

    [[nodiscard]] QString name() const override;
    [[nodiscard]] std::vector<int> validDatapoints() const override;
    [[nodiscard]] std::int64_t sweepMaxFreqHz() const override;
};

}  // namespace nanovna
