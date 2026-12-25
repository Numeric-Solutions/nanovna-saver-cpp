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

#include "session/MarkerSearch.hpp"

#include "core/Formatting.hpp"

#include <cmath>
#include <limits>

namespace nanovna {

std::optional<std::int64_t> findPeakFrequency(const std::vector<Datapoint> &s11,
                                              const std::vector<Datapoint> &s21, MarkerPeakKind kind)
{
    const std::vector<Datapoint> *data = &s11;
    if (kind == MarkerPeakKind::MaxS21) {
        data = &s21;
    }
    if (data->empty()) {
        return std::nullopt;
    }

    int best = 0;
    double best_value = 0.0;
    bool have = false;
    for (int i = 0; i < static_cast<int>(data->size()); ++i) {
        const Datapoint &dp = (*data)[static_cast<std::size_t>(i)];
        double value = 0.0;
        switch (kind) {
        case MarkerPeakKind::MinS11:
            value = dp.gain();
            break;
        case MarkerPeakKind::MaxS21:
            value = dp.gain();
            break;
        case MarkerPeakKind::MinSwr:
            value = dp.vswr();
            break;
        }
        if (!std::isfinite(value)) {
            continue;
        }
        if (!have) {
            best = i;
            best_value = value;
            have = true;
            continue;
        }
        const bool better = kind == MarkerPeakKind::MaxS21 ? value > best_value : value < best_value;
        if (better) {
            best = i;
            best_value = value;
        }
    }
    if (!have) {
        return std::nullopt;
    }
    return (*data)[static_cast<std::size_t>(best)].freq_hz;
}

MarkerReadout markerReadout(const std::vector<Datapoint> &s11, const std::vector<Datapoint> &s21,
                            std::int64_t freq_hz)
{
    MarkerReadout out;
    const MarkerLookup lookup11 = MarkerModel::lookup(s11, freq_hz);
    if (!lookup11.valid) {
        return out;
    }
    out.valid = true;
    out.freq_hz = lookup11.point.freq_hz;
    out.s11_gain_db = lookup11.point.gain();
    out.s11_phase_rad = lookup11.point.phase();
    out.vswr = lookup11.point.vswr();
    out.impedance = lookup11.point.impedance();
    const MarkerLookup lookup21 = MarkerModel::lookup(s21, freq_hz);
    if (lookup21.valid) {
        out.has_s21 = true;
        out.s21_gain_db = lookup21.point.gain();
        out.s21_phase_rad = lookup21.point.phase();
    }
    return out;
}

QString formatMarkerReadout(const QString &name, const MarkerReadout &readout)
{
    if (!readout.valid) {
        return name + QStringLiteral(": no data");
    }
    QString text = QStringLiteral("%1  %2  S11 %3 %4  VSWR %5  Z %6")
                       .arg(name, formatFrequency(static_cast<double>(readout.freq_hz)),
                            formatGain(readout.s11_gain_db), formatPhase(readout.s11_phase_rad),
                            formatVswr(readout.vswr), formatComplexImp(readout.impedance, true));
    if (readout.has_s21) {
        text += QStringLiteral("  S21 %1 %2")
                    .arg(formatGain(readout.s21_gain_db), formatPhase(readout.s21_phase_rad));
    }
    return text;
}

QString formatMarkerDelta(const MarkerDelta &s11_delta, const MarkerDelta &s21_delta)
{
    if (!s11_delta.valid) {
        return QStringLiteral("Δ: no data");
    }
    QString text = QStringLiteral("Δ = M2 − M1  %1  S11 %2 dB  %3  VSWR %4")
                       .arg(formatFrequency(static_cast<double>(s11_delta.delta_freq_hz)),
                            QString::number(s11_delta.delta_gain_db, 'f', 2),
                            formatPhase(s11_delta.delta_phase_rad),
                            QString::number(s11_delta.delta_vswr, 'f', 3));
    if (s21_delta.valid) {
        text += QStringLiteral("  S21 %1 dB  %2")
                    .arg(QString::number(s21_delta.delta_gain_db, 'f', 2),
                         formatPhase(s21_delta.delta_phase_rad));
    }
    return text;
}

}  // namespace nanovna
