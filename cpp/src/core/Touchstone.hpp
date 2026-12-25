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

#include <QString>
#include <QStringList>
#include <array>
#include <vector>

namespace nanovna {

struct TouchstoneOptions {
    QString unit = QStringLiteral("ghz");
    QString parameter = QStringLiteral("s");
    QString format = QStringLiteral("ma");
    int resistance = 50;

    [[nodiscard]] int factor() const;
    [[nodiscard]] QString toString() const;
    void parse(const QString &line);
};

class Touchstone {
public:
    explicit Touchstone(QString filename = {});

    [[nodiscard]] const std::vector<Datapoint> &s11() const { return sdata_[0]; }
    [[nodiscard]] const std::vector<Datapoint> &s21() const { return sdata_[1]; }
    [[nodiscard]] const std::vector<Datapoint> &s12() const { return sdata_[2]; }
    [[nodiscard]] const std::vector<Datapoint> &s22() const { return sdata_[3]; }
    void setS11(std::vector<Datapoint> value) { sdata_[0] = std::move(value); }
    void setS21(std::vector<Datapoint> value) { sdata_[1] = std::move(value); }
    void setS12(std::vector<Datapoint> value) { sdata_[2] = std::move(value); }
    void setS22(std::vector<Datapoint> value) { sdata_[3] = std::move(value); }

    [[nodiscard]] const std::vector<Datapoint> &s(const QString &name) const;
    [[nodiscard]] Datapoint sFreq(const QString &name, std::int64_t freq_hz) const;
    void swap();
    [[nodiscard]] std::int64_t minFreq() const;
    [[nodiscard]] std::int64_t maxFreq() const;
    void genInterpolation();
    void genInterpolationS11();

    void load();
    void loads(const QString &text);
    void save(int nr_params = 1);
    [[nodiscard]] QString saves(int nr_params = 1) const;
    [[nodiscard]] bool empty() const noexcept { return sdata_[0].empty(); }

    QString filename;
    QStringList comments;
    TouchstoneOptions opts;

private:
    void loadsOrThrow(const QString &text);
    QString parseComments(const QStringList &lines, int *index);
    void appendLineData(std::int64_t freq_hz, const QStringList &data);
    [[nodiscard]] Complex interpolate(const QString &name, std::int64_t freq_hz) const;

    std::array<std::vector<Datapoint>, 4> sdata_{};
};

[[nodiscard]] QString pythonFloatStr(double value);

}  // namespace nanovna
