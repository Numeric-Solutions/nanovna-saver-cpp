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

#include "session/AnalysisReport.hpp"

#include "core/Analysis.hpp"
#include "core/Formatting.hpp"
#include "core/TDR.hpp"
#include "ui/charts/MarkerModel.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace nanovna {
namespace {

constexpr double kCutoffAttn[] = {3.0, 6.0, 10.0, 20.0, 60.0};

QString freqText(std::int64_t freq_hz)
{
    return formatFrequency(static_cast<double>(freq_hz));
}

std::vector<double> gainsOf(const std::vector<Datapoint> &data)
{
    std::vector<double> gains;
    gains.reserve(data.size());
    for (const Datapoint &dp : data) {
        gains.push_back(dp.gain());
    }
    return gains;
}

int markerIndex(const std::vector<Datapoint> &data, std::int64_t marker_freq_hz)
{
    if (data.empty()) {
        return -1;
    }
    if (marker_freq_hz <= 0) {
        int best = 0;
        double best_gain = data.front().gain();
        for (int i = 1; i < static_cast<int>(data.size()); ++i) {
            const double gain = data[static_cast<std::size_t>(i)].gain();
            if (gain > best_gain) {
                best_gain = gain;
                best = i;
            }
        }
        return best;
    }
    return MarkerModel::nearestIndex(data, marker_freq_hz);
}

QString peakSearch(const std::vector<Datapoint> &s11, const std::vector<Datapoint> &s21)
{
    const std::vector<Datapoint> &data = s21.empty() ? s11 : s21;
    if (data.empty()) {
        return QStringLiteral("No sweep data.");
    }
    const auto gains = gainsOf(data);
    const auto peaks = maxima(gains);
    QString out = QStringLiteral("Peak search (%1 points)\n").arg(data.size());
    if (peaks.empty()) {
        int best = 0;
        for (int i = 1; i < static_cast<int>(data.size()); ++i) {
            if (data[static_cast<std::size_t>(i)].gain() > data[static_cast<std::size_t>(best)].gain()) {
                best = i;
            }
        }
        out += QStringLiteral("Maximum: %1  %2\n")
                   .arg(freqText(data[static_cast<std::size_t>(best)].freq_hz),
                        formatGain(data[static_cast<std::size_t>(best)].gain()));
        return out;
    }
    const int limit = std::min(static_cast<int>(peaks.size()), 8);
    for (int i = 0; i < limit; ++i) {
        const int idx = peaks[static_cast<std::size_t>(i)];
        out += QStringLiteral("Peak %1: %2  %3\n")
                   .arg(i + 1)
                   .arg(freqText(data[static_cast<std::size_t>(idx)].freq_hz),
                        formatGain(data[static_cast<std::size_t>(idx)].gain()));
    }
    return out;
}

QString filterReport(const QString &title, const std::vector<Datapoint> &s21, int peak,
                     bool left_cut, bool right_cut)
{
    if (s21.empty() || peak < 0) {
        return QStringLiteral("No S21 data to analyse.");
    }
    const auto gains = gainsOf(s21);
    const double peak_db = gains[static_cast<std::size_t>(peak)];
    QString out = title + QStringLiteral(" (%1 points)\n").arg(s21.size());
    out += QStringLiteral("Reference: %1  %2\n")
               .arg(freqText(s21[static_cast<std::size_t>(peak)].freq_hz), formatGain(peak_db));
    int left3 = -1;
    int right3 = -1;
    int left10 = -1;
    int right10 = -1;
    int left20 = -1;
    int right20 = -1;
    for (const double attn : kCutoffAttn) {
        const int left = left_cut ? cutOffLeft(gains, peak, peak_db, attn) : -1;
        const int right = right_cut ? cutOffRight(gains, peak, peak_db, attn) : -1;
        if (attn == 3.0) {
            left3 = left;
            right3 = right;
        }
        if (attn == 10.0) {
            left10 = left;
            right10 = right;
        }
        if (attn == 20.0) {
            left20 = left;
            right20 = right;
        }
        if (left >= 0) {
            out += QStringLiteral("-%1 dB left: %2  %3\n")
                       .arg(attn, 0, 'f', 0)
                       .arg(freqText(s21[static_cast<std::size_t>(left)].freq_hz),
                            formatGain(s21[static_cast<std::size_t>(left)].gain()));
        }
        if (right >= 0) {
            out += QStringLiteral("-%1 dB right: %2  %3\n")
                       .arg(attn, 0, 'f', 0)
                       .arg(freqText(s21[static_cast<std::size_t>(right)].freq_hz),
                            formatGain(s21[static_cast<std::size_t>(right)].gain()));
        }
    }
    if (left3 >= 0 && right3 >= 0) {
        const auto f_l = static_cast<double>(s21[static_cast<std::size_t>(left3)].freq_hz);
        const auto f_r = static_cast<double>(s21[static_cast<std::size_t>(right3)].freq_hz);
        const double center = std::sqrt(f_l * f_r);
        const double span = f_r - f_l;
        out += QStringLiteral("Center: %1\n").arg(formatFrequency(center));
        out += QStringLiteral("Bandwidth (-3 dB): %1\n").arg(formatFrequency(span));
        if (span > 0.0) {
            out += QStringLiteral("Q: %1\n").arg(center / span, 0, 'f', 2);
        }
    }
    if (left10 >= 0 && left20 >= 0) {
        const auto [oct, dec] = calculateRolloff(s21, left10, left20);
        out += QStringLiteral("Left roll-off: %1 dB/octave  %2 dB/decade\n")
                   .arg(oct, 0, 'f', 3)
                   .arg(dec, 0, 'f', 3);
    }
    if (right10 >= 0 && right20 >= 0) {
        const auto [oct, dec] = calculateRolloff(s21, right10, right20);
        out += QStringLiteral("Right roll-off: %1 dB/octave  %2 dB/decade\n")
                   .arg(oct, 0, 'f', 3)
                   .arg(dec, 0, 'f', 3);
    }
    return out;
}

QString bandStop(const std::vector<Datapoint> &s21)
{
    if (s21.empty()) {
        return QStringLiteral("No S21 data to analyse.");
    }
    const auto gains = gainsOf(s21);
    int peak = 0;
    for (int i = 1; i < static_cast<int>(gains.size()); ++i) {
        if (gains[static_cast<std::size_t>(i)] > gains[static_cast<std::size_t>(peak)]) {
            peak = i;
        }
    }
    const double peak_db = gains[static_cast<std::size_t>(peak)];
    QString out = QStringLiteral("Band-stop filter (%1 points)\n").arg(s21.size());
    out += QStringLiteral("Passband reference: %1  %2\n")
               .arg(freqText(s21[static_cast<std::size_t>(peak)].freq_hz), formatGain(peak_db));
    for (const double attn : kCutoffAttn) {
        const auto [left, right] = dipCutOffs(gains, peak_db, attn);
        if (left >= 0) {
            out += QStringLiteral("-%1 dB left: %2\n")
                       .arg(attn, 0, 'f', 0)
                       .arg(freqText(s21[static_cast<std::size_t>(left)].freq_hz));
        }
        if (right >= 0) {
            out += QStringLiteral("-%1 dB right: %2\n")
                       .arg(attn, 0, 'f', 0)
                       .arg(freqText(s21[static_cast<std::size_t>(right)].freq_hz));
        }
    }
    return out;
}

QString vswrAnalysis(const std::vector<Datapoint> &s11)
{
    if (s11.empty()) {
        return QStringLiteral("No S11 data to analyse.");
    }
    std::vector<double> vswr;
    vswr.reserve(s11.size());
    for (const Datapoint &dp : s11) {
        vswr.push_back(dp.vswr());
    }
    constexpr double kLimit = 1.5;
    auto dips = minima(vswr, kLimit);
    std::sort(dips.begin(), dips.end(), [&](int a, int b) {
        return vswr[static_cast<std::size_t>(a)] < vswr[static_cast<std::size_t>(b)];
    });
    if (dips.size() > 3) {
        dips.resize(3);
    }
    QString out = QStringLiteral("VSWR analysis (limit %1)\n").arg(formatVswr(kLimit));
    if (dips.empty()) {
        out += QStringLiteral("No areas found with VSWR below %1.\n").arg(formatVswr(kLimit));
        return out;
    }
    for (const int idx : dips) {
        int begin = idx;
        int end = idx;
        while (begin > 0 && vswr[static_cast<std::size_t>(begin - 1)] < kLimit) {
            --begin;
        }
        while (end + 1 < static_cast<int>(vswr.size())
               && vswr[static_cast<std::size_t>(end + 1)] < kLimit) {
            ++end;
        }
        out += QStringLiteral("Minimum %1  VSWR %2\n")
                   .arg(freqText(s11[static_cast<std::size_t>(idx)].freq_hz),
                        formatVswr(s11[static_cast<std::size_t>(idx)].vswr()));
        out += QStringLiteral("  Span %1 – %2\n")
                   .arg(freqText(s11[static_cast<std::size_t>(begin)].freq_hz),
                        freqText(s11[static_cast<std::size_t>(end)].freq_hz));
    }
    return out;
}

QString resonanceAnalysis(const std::vector<Datapoint> &s11)
{
    if (s11.empty()) {
        return QStringLiteral("No S11 data to analyse.");
    }
    std::vector<double> phase;
    phase.reserve(s11.size());
    for (const Datapoint &dp : s11) {
        phase.push_back(dp.phase());
    }
    const auto crossings = zeroCrossings(phase);
    QString out = QStringLiteral("Resonance analysis (%1 points)\n").arg(s11.size());
    if (crossings.empty()) {
        out += QStringLiteral("No resonance found.\n");
        return out;
    }
    for (const int idx : crossings) {
        const Datapoint &dp = s11[static_cast<std::size_t>(idx)];
        out += QStringLiteral("Resonance %1  VSWR %2  Z %3\n")
                   .arg(freqText(dp.freq_hz), formatVswr(dp.vswr()),
                        formatComplexImp(dp.impedance(), true));
    }
    return out;
}

QString cableLoss(const std::vector<Datapoint> &s11, const std::vector<Datapoint> &s21)
{
    QString out = QStringLiteral("Cable / insertion analysis\n");
    if (!s21.empty()) {
        double min_loss = std::numeric_limits<double>::infinity();
        double max_loss = -std::numeric_limits<double>::infinity();
        double sum = 0.0;
        int count = 0;
        for (const Datapoint &dp : s21) {
            const double loss = -dp.gain();
            if (!std::isfinite(loss)) {
                continue;
            }
            min_loss = std::min(min_loss, loss);
            max_loss = std::max(max_loss, loss);
            sum += loss;
            ++count;
        }
        if (count > 0) {
            out += QStringLiteral("S21 insertion loss min %1  max %2  mean %3\n")
                       .arg(formatGain(-min_loss), formatGain(-max_loss),
                            formatGain(-(sum / static_cast<double>(count))));
        }
    } else {
        out += QStringLiteral("No S21 data for insertion loss.\n");
    }
    if (s11.size() >= 2) {
        try {
            const TdrResult tdr =
                computeTdrLowpass(s11, 0.66, TdrWindow::Kaiser6, 1024, TdrFormat::MagZLowpass);
            out += QStringLiteral("TDR cable length: %1\n").arg(formatWavelength(tdr.cable_length_m));
        } catch (const std::exception &ex) {
            out += QStringLiteral("TDR length unavailable: %1\n").arg(QString::fromUtf8(ex.what()));
        }
    }
    return out;
}

}  // namespace

QString analysisKindName(AnalysisKind kind)
{
    switch (kind) {
    case AnalysisKind::PeakSearch:
        return QStringLiteral("Peak Search");
    case AnalysisKind::BandPass:
        return QStringLiteral("Band Pass");
    case AnalysisKind::BandStop:
        return QStringLiteral("Band Stop");
    case AnalysisKind::LowPass:
        return QStringLiteral("Low Pass");
    case AnalysisKind::HighPass:
        return QStringLiteral("High Pass");
    case AnalysisKind::Vswr:
        return QStringLiteral("VSWR");
    case AnalysisKind::Resonance:
        return QStringLiteral("Resonance");
    case AnalysisKind::CableLoss:
        return QStringLiteral("Cable Loss");
    }
    return QStringLiteral("Analysis");
}

QString runAnalysis(AnalysisKind kind, const std::vector<Datapoint> &s11,
                    const std::vector<Datapoint> &s21, std::int64_t marker_freq_hz)
{
    switch (kind) {
    case AnalysisKind::PeakSearch:
        return peakSearch(s11, s21);
    case AnalysisKind::BandPass: {
        const int idx = markerIndex(s21, marker_freq_hz);
        const int peak = idx >= 0 ? centerFromIdx(gainsOf(s21), idx) : -1;
        return filterReport(QStringLiteral("Band-pass filter"), s21, peak, true, true);
    }
    case AnalysisKind::BandStop:
        return bandStop(s21);
    case AnalysisKind::LowPass: {
        const int idx = markerIndex(s21, marker_freq_hz);
        const int peak = idx >= 0 ? centerFromIdx(gainsOf(s21), idx) : -1;
        return filterReport(QStringLiteral("Low-pass filter"), s21, peak, false, true);
    }
    case AnalysisKind::HighPass: {
        const int idx = markerIndex(s21, marker_freq_hz);
        const int peak = idx >= 0 ? centerFromIdx(gainsOf(s21), idx) : -1;
        return filterReport(QStringLiteral("High-pass filter"), s21, peak, true, false);
    }
    case AnalysisKind::Vswr:
        return vswrAnalysis(s11);
    case AnalysisKind::Resonance:
        return resonanceAnalysis(s11);
    case AnalysisKind::CableLoss:
        return cableLoss(s11, s21);
    }
    return QStringLiteral("Unknown analysis.");
}

}  // namespace nanovna
