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
#include "core/Touchstone.hpp"

#include <QString>
#include <QStringList>
#include <map>
#include <optional>
#include <vector>

namespace nanovna {

inline const Complex kIdealShort{-1.0, 0.0};
inline const Complex kIdealOpen{1.0, 0.0};
inline const Complex kIdealLoad{0.0, 0.0};
inline const Complex kIdealThrough{1.0, 0.0};

struct CalData {
    Complex short_m{};
    Complex open_m{};
    Complex load_m{};
    Complex through{};
    Complex thrurefl{};
    Complex isolation{};
    std::int64_t freq_hz = 0;
    Complex e00{};
    Complex e11{};
    Complex delta_e{};
    Complex e10e01{};
    Complex e30{};
    Complex e22{};
    Complex e10e32{};
    bool has_short = false;
    bool has_open = false;
    bool has_load = false;
    bool has_through = false;
    bool has_thrurefl = false;
    bool has_isolation = false;
};

struct CalElement {
    QString short_state;
    Touchstone short_touchstone;
    bool short_is_ideal = true;
    double short_l0 = 5.7e-12;
    double short_l1 = -8.96e-20;
    double short_l2 = -1.1e-29;
    double short_l3 = -4.12e-37;
    // Stored in seconds. The Python reference default is -34.2 ps.
    double short_length = -34.2e-12;

    QString open_state;
    Touchstone open_touchstone;
    bool open_is_ideal = true;
    double open_c0 = 2.1e-14;
    double open_c1 = 5.67e-23;
    double open_c2 = -2.39e-31;
    double open_c3 = 2.0e-40;
    double open_length = 0.0;

    QString load_state;
    Touchstone load_touchstone;
    bool load_is_ideal = true;
    double load_r = 50.0;
    double load_l = 0.0;
    double load_c = 0.0;
    double load_length = 0.0;

    bool through_is_ideal = true;
    double through_length = 0.0;
};

class CalDataSet {
public:
    QString notes;

    void clear();
    CalDataSet &fromStr(const QString &text);
    void insert(const QString &name, const Datapoint &dp);
    [[nodiscard]] std::vector<std::int64_t> frequencies() const;
    [[nodiscard]] std::int64_t freqMin() const;
    [[nodiscard]] std::int64_t freqMax() const;
    [[nodiscard]] CalData &at(std::int64_t freq_hz);
    [[nodiscard]] const CalData &at(std::int64_t freq_hz) const;
    [[nodiscard]] bool contains(std::int64_t freq_hz) const;
    [[nodiscard]] int sizeOf(const QString &name) const;
    [[nodiscard]] bool complete1Port() const;
    [[nodiscard]] bool complete2Port() const;
    [[nodiscard]] QString toString() const;
    [[nodiscard]] std::map<std::int64_t, CalData> &data() { return data_; }
    [[nodiscard]] const std::map<std::int64_t, CalData> &data() const { return data_; }

private:
    std::map<std::int64_t, CalData> data_;
};

class Calibration {
public:
    Calibration() = default;

    void insert(const QString &name, const std::vector<Datapoint> &data);
    [[nodiscard]] int size() const;
    [[nodiscard]] int dataSize(const QString &name) const;
    [[nodiscard]] bool isValid1Port() const;
    [[nodiscard]] bool isValid2Port() const;
    void calcCorrections();

    [[nodiscard]] Complex gammaShort(std::int64_t freq_hz);
    [[nodiscard]] Complex gammaOpen(std::int64_t freq_hz);
    [[nodiscard]] Complex gammaLoad(std::int64_t freq_hz);
    [[nodiscard]] Complex gammaThrough(std::int64_t freq_hz) const;

    void genInterpolation();
    [[nodiscard]] Datapoint correct11(const Datapoint &dp) const;
    [[nodiscard]] Datapoint correct21(const Datapoint &dp, const Datapoint &dp11) const;

    void save(const QString &filename) const;
    void load(const QString &filename);

    QStringList notes;
    CalDataSet dataset;
    CalElement cal_element;
    bool is_calculated = false;
    QString source = QStringLiteral("Manual");

private:
    void calcPort1(std::int64_t freq_hz, CalData &cal);
    void calcPort2(std::int64_t freq_hz, CalData &cal);
    [[nodiscard]] Complex interpTerm(const QString &name, std::int64_t freq_hz) const;

    std::vector<std::int64_t> interp_freqs_;
    std::map<QString, std::vector<Complex>> interp_;
};

[[nodiscard]] Datapoint correctDelay(const Datapoint &dp, double delay_s, bool reflect = false);

}  // namespace nanovna
