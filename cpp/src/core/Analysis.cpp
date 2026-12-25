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

#include "core/Analysis.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace nanovna {
namespace {

struct PeakSet {
    std::vector<int> peaks;
    std::vector<int> left_edges;
    std::vector<int> right_edges;
};

PeakSet localMaxima1d(const std::vector<double> &x)
{
    PeakSet out;
    if (x.size() < 3) {
        return out;
    }
    const int i_max = static_cast<int>(x.size()) - 1;
    int i = 1;
    while (i < i_max) {
        if (x[static_cast<std::size_t>(i - 1)] < x[static_cast<std::size_t>(i)]) {
            int i_ahead = i + 1;
            while (i_ahead < i_max
                   && x[static_cast<std::size_t>(i_ahead)] == x[static_cast<std::size_t>(i)]) {
                ++i_ahead;
            }
            if (x[static_cast<std::size_t>(i_ahead)] < x[static_cast<std::size_t>(i)]) {
                const int left = i;
                const int right = i_ahead - 1;
                out.left_edges.push_back(left);
                out.right_edges.push_back(right);
                out.peaks.push_back((left + right) / 2);
                i = i_ahead;
            }
        }
        ++i;
    }
    return out;
}

std::vector<char> selectByPeakDistance(const std::vector<int> &peaks,
                                       const std::vector<double> &priority,
                                       double distance)
{
    const int peaks_size = static_cast<int>(peaks.size());
    const int distance_i = static_cast<int>(std::ceil(distance));
    std::vector<char> keep(static_cast<std::size_t>(peaks_size), 1);
    std::vector<int> order(static_cast<std::size_t>(peaks_size));
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return priority[static_cast<std::size_t>(a)] < priority[static_cast<std::size_t>(b)];
    });
    for (int i = peaks_size - 1; i >= 0; --i) {
        const int j = order[static_cast<std::size_t>(i)];
        if (!keep[static_cast<std::size_t>(j)]) {
            continue;
        }
        int k = j - 1;
        while (k >= 0
               && peaks[static_cast<std::size_t>(j)] - peaks[static_cast<std::size_t>(k)]
                   < distance_i) {
            keep[static_cast<std::size_t>(k)] = 0;
            --k;
        }
        k = j + 1;
        while (k < peaks_size
               && peaks[static_cast<std::size_t>(k)] - peaks[static_cast<std::size_t>(j)]
                   < distance_i) {
            keep[static_cast<std::size_t>(k)] = 0;
            ++k;
        }
    }
    return keep;
}

struct ProminenceData {
    std::vector<double> prominences;
    std::vector<int> left_bases;
    std::vector<int> right_bases;
};

ProminenceData peakProminences(const std::vector<double> &x, const std::vector<int> &peaks)
{
    ProminenceData out;
    out.prominences.resize(peaks.size());
    out.left_bases.resize(peaks.size());
    out.right_bases.resize(peaks.size());
    const int i_min0 = 0;
    const int i_max0 = static_cast<int>(x.size()) - 1;
    for (std::size_t peak_nr = 0; peak_nr < peaks.size(); ++peak_nr) {
        const int peak = peaks[peak_nr];
        int i = peak;
        double left_min = x[static_cast<std::size_t>(peak)];
        out.left_bases[peak_nr] = peak;
        while (i_min0 <= i && x[static_cast<std::size_t>(i)] <= x[static_cast<std::size_t>(peak)]) {
            if (x[static_cast<std::size_t>(i)] < left_min) {
                left_min = x[static_cast<std::size_t>(i)];
                out.left_bases[peak_nr] = i;
            }
            --i;
        }
        i = peak;
        double right_min = x[static_cast<std::size_t>(peak)];
        out.right_bases[peak_nr] = peak;
        while (i <= i_max0 && x[static_cast<std::size_t>(i)] <= x[static_cast<std::size_t>(peak)]) {
            if (x[static_cast<std::size_t>(i)] < right_min) {
                right_min = x[static_cast<std::size_t>(i)];
                out.right_bases[peak_nr] = i;
            }
            ++i;
        }
        out.prominences[peak_nr] =
            x[static_cast<std::size_t>(peak)] - std::max(left_min, right_min);
    }
    return out;
}

std::vector<double> peakWidths(const std::vector<double> &x,
                               const std::vector<int> &peaks,
                               const ProminenceData &prom,
                               double rel_height)
{
    std::vector<double> widths(peaks.size());
    for (std::size_t p = 0; p < peaks.size(); ++p) {
        const int i_min = prom.left_bases[p];
        const int i_max = prom.right_bases[p];
        const int peak = peaks[p];
        const double height =
            x[static_cast<std::size_t>(peak)] - prom.prominences[p] * rel_height;
        int i = peak;
        while (i_min < i && height < x[static_cast<std::size_t>(i)]) {
            --i;
        }
        double left_ip = static_cast<double>(i);
        if (x[static_cast<std::size_t>(i)] < height) {
            left_ip += (height - x[static_cast<std::size_t>(i)])
                / (x[static_cast<std::size_t>(i + 1)] - x[static_cast<std::size_t>(i)]);
        }
        i = peak;
        while (i < i_max && height < x[static_cast<std::size_t>(i)]) {
            ++i;
        }
        double right_ip = static_cast<double>(i);
        if (x[static_cast<std::size_t>(i)] < height) {
            right_ip -= (height - x[static_cast<std::size_t>(i)])
                / (x[static_cast<std::size_t>(i - 1)] - x[static_cast<std::size_t>(i)]);
        }
        widths[p] = right_ip - left_ip;
    }
    return widths;
}

std::vector<int> findPeaks(const std::vector<double> &x, double distance, double prominence,
                           double width)
{
    PeakSet local = localMaxima1d(x);
    std::vector<int> peaks = local.peaks;
    if (peaks.empty()) {
        return peaks;
    }
    std::vector<double> priority;
    priority.reserve(peaks.size());
    for (int peak : peaks) {
        priority.push_back(x[static_cast<std::size_t>(peak)]);
    }
    const auto keep_dist = selectByPeakDistance(peaks, priority, distance);
    std::vector<int> filtered;
    for (std::size_t i = 0; i < peaks.size(); ++i) {
        if (keep_dist[i]) {
            filtered.push_back(peaks[i]);
        }
    }
    peaks.swap(filtered);

    ProminenceData prom = peakProminences(x, peaks);
    filtered.clear();
    std::vector<int> kept_index;
    for (std::size_t i = 0; i < peaks.size(); ++i) {
        if (prom.prominences[i] >= prominence) {
            filtered.push_back(peaks[i]);
            kept_index.push_back(static_cast<int>(i));
        }
    }
    peaks.swap(filtered);
    ProminenceData prom_kept;
    for (int idx : kept_index) {
        prom_kept.prominences.push_back(prom.prominences[static_cast<std::size_t>(idx)]);
        prom_kept.left_bases.push_back(prom.left_bases[static_cast<std::size_t>(idx)]);
        prom_kept.right_bases.push_back(prom.right_bases[static_cast<std::size_t>(idx)]);
    }
    const auto widths = peakWidths(x, peaks, prom_kept, 0.5);
    filtered.clear();
    for (std::size_t i = 0; i < peaks.size(); ++i) {
        if (widths[i] >= width) {
            filtered.push_back(peaks[i]);
        }
    }
    return filtered;
}

}  // namespace

std::vector<int> zeroCrossings(const std::vector<double> &data)
{
    if (data.empty()) {
        return {};
    }
    std::vector<int> real_zeros;
    for (int n = 1; n < static_cast<int>(data.size()) - 1; ++n) {
        if (data[static_cast<std::size_t>(n)] == 0.0) {
            real_zeros.push_back(n);
        }
    }
    std::vector<int> crossings;
    for (int n = 0; n < static_cast<int>(data.size()) - 1; ++n) {
        if (data[static_cast<std::size_t>(n)] * data[static_cast<std::size_t>(n + 1)] < 0.0) {
            crossings.push_back(
                std::abs(data[static_cast<std::size_t>(n)])
                        < std::abs(data[static_cast<std::size_t>(n + 1)])
                    ? n
                    : n + 1);
        }
    }
    std::vector<int> out = real_zeros;
    out.insert(out.end(), crossings.begin(), crossings.end());
    std::sort(out.begin(), out.end());
    return out;
}

std::vector<int> maxima(const std::vector<double> &data, double threshold)
{
    const auto peaks = findPeaks(data, 3.0, 1.0, 2.0);
    if (threshold == 0.0) {
        return peaks;
    }
    std::vector<int> out;
    for (int i : peaks) {
        if (data[static_cast<std::size_t>(i)] > threshold) {
            out.push_back(i);
        }
    }
    return out;
}

std::vector<int> minima(const std::vector<double> &data, double threshold)
{
    std::vector<double> negated(data.size());
    for (std::size_t i = 0; i < data.size(); ++i) {
        negated[i] = -data[i];
    }
    const auto bottoms = findPeaks(negated, 3.0, 1.0, 2.0);
    if (threshold == 0.0) {
        return bottoms;
    }
    std::vector<int> out;
    for (int i : bottoms) {
        if (data[static_cast<std::size_t>(i)] < threshold) {
            out.push_back(i);
        }
    }
    return out;
}

int centerFromIdx(const std::vector<double> &gains, int idx, double delta)
{
    if (idx < 0 || idx >= static_cast<int>(gains.size())) {
        return -1;
    }
    const double peak_db = gains[static_cast<std::size_t>(idx)];
    std::vector<int> rng;
    for (int i = idx - 1; i >= 0; --i) {
        if (std::abs(peak_db - gains[static_cast<std::size_t>(i)]) < delta) {
            rng.push_back(i);
        } else {
            break;
        }
    }
    std::reverse(rng.begin(), rng.end());
    for (int i = idx; i < static_cast<int>(gains.size()); ++i) {
        if (std::abs(peak_db - gains[static_cast<std::size_t>(i)]) < delta) {
            rng.push_back(i);
        } else {
            break;
        }
    }
    if (rng.empty()) {
        return -1;
    }
    return *std::max_element(rng.begin(), rng.end(), [&](int a, int b) {
        return gains[static_cast<std::size_t>(a)] < gains[static_cast<std::size_t>(b)];
    });
}

int cutOffLeft(const std::vector<double> &gains, int idx, double peak_gain, double attn)
{
    if (gains.empty()) {
        return -1;
    }
    if (idx >= static_cast<int>(gains.size())) {
        idx = static_cast<int>(gains.size()) - 1;
    }
    for (int i = idx; i >= 0; --i) {
        if ((peak_gain - gains[static_cast<std::size_t>(i)]) > attn) {
            return i;
        }
    }
    return -1;
}

int cutOffRight(const std::vector<double> &gains, int idx, double peak_gain, double attn)
{
    if (idx < 0) {
        idx = 0;
    }
    for (int i = idx; i < static_cast<int>(gains.size()); ++i) {
        if ((peak_gain - gains[static_cast<std::size_t>(i)]) > attn) {
            return i;
        }
    }
    return -1;
}

std::pair<int, int> dipCutOffs(const std::vector<double> &gains, double peak_gain, double attn)
{
    int first = -1;
    int last = -1;
    for (int i = 0; i < static_cast<int>(gains.size()); ++i) {
        if (gains[static_cast<std::size_t>(i)] < (peak_gain - attn)) {
            if (first < 0) {
                first = i;
            }
            last = i;
        }
    }
    if (first < 0) {
        return {0, 0};
    }
    return {first, last};
}

std::pair<double, double> calculateRolloff(const std::vector<Datapoint> &s21, int idx_1,
                                           int idx_2)
{
    const int n = static_cast<int>(s21.size());
    if (idx_1 < 0 || idx_2 < 0 || idx_1 >= n || idx_2 >= n || idx_1 == idx_2) {
        return {std::numeric_limits<double>::quiet_NaN(),
                std::numeric_limits<double>::quiet_NaN()};
    }
    const double freq_1 = static_cast<double>(s21[static_cast<std::size_t>(idx_1)].freq_hz);
    const double freq_2 = static_cast<double>(s21[static_cast<std::size_t>(idx_2)].freq_hz);
    const double gain_1 = s21[static_cast<std::size_t>(idx_1)].gain();
    const double gain_2 = s21[static_cast<std::size_t>(idx_2)].gain();
    const double factor = freq_1 > freq_2 ? freq_1 / freq_2 : freq_2 / freq_1;
    const double attn = std::abs(gain_1 - gain_2);
    const double decade_attn = attn / std::log10(factor);
    const double octave_attn = decade_attn * std::log10(2.0);
    return {octave_attn, decade_attn};
}

}  // namespace nanovna
