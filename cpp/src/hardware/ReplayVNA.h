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

#include "core/Touchstone.hpp"
#include "hardware/VNA.h"

#include <QString>
#include <atomic>
#include <cstdint>
#include <random>
#include <vector>

namespace nanovna {

struct ReplayOptions {
    double noise_sigma = 0.0;
    int delay_ms = 0;
    std::uint32_t seed = 1;
    Complex synthetic_s11{0.2, -0.1};
    Complex synthetic_s21{0.8, 0.05};
};

class ReplayVNA : public VNA
{
public:
    explicit ReplayVNA(ReplayOptions options = {});

    void loadTouchstone(const QString &filename);
    void loadTouchstoneText(const QString &text, const QString &filename = {});
    void setSynthetic(Complex s11, Complex s21);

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

    void setConnected(bool connected);
    [[nodiscard]] int sweepCount() const { return sweep_count_.load(); }

private:
    void maybeDelay() const;
    [[nodiscard]] Complex applyNoise(Complex value);
    void rebuildSweep();

    ReplayOptions options_;
    Touchstone touchstone_;
    bool use_touchstone_ = false;
    bool connected_ = true;
    bool paused_ = false;
    int bandwidth_hz_ = 1000;
    int datapoints_ = 101;
    std::int64_t start_hz_ = 50000;
    std::int64_t stop_hz_ = 900000000;
    std::vector<std::int64_t> frequencies_;
    std::vector<Complex> s11_;
    std::vector<Complex> s21_;
    std::mt19937 rng_;
    std::atomic<int> sweep_count_{0};
};

}  // namespace nanovna
