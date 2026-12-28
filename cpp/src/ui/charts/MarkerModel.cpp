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

#include "ui/charts/MarkerModel.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

namespace nanovna {

MarkerVisualStyle ChartMarker::visualStyle() const
{
    MarkerVisualStyle style;
    style.color = color;
    style.shape = shape;
    style.size = size;
    style.colorCustomized = color_customized;
    style.matchLineColor = match_line_color;
    return style;
}

void ChartMarker::applyVisualStyle(const MarkerVisualStyle &style)
{
    const MarkerVisualStyle clean =
        sanitizeMarkerVisualStyle(style, defaultMarkerVisualStyle(ChartThemeMode::Dark, std::max(0, id - 1)));
    color = clean.color;
    shape = clean.shape;
    size = clean.size;
    color_customized = clean.colorCustomized;
    match_line_color = clean.matchLineColor;
}

int MarkerModel::addMarker(std::int64_t freq_hz, QColor color, QString name)
{
    ChartMarker marker;
    marker.id = next_id_++;
    marker.freq_hz = freq_hz;
    marker.applyVisualStyle(defaultMarkerVisualStyle(ChartThemeMode::Dark, static_cast<int>(markers_.size())));
    if (color.isValid() && color.alpha() != 0) {
        marker.color = color;
        marker.color_customized = true;
    }
    marker.name = name.isEmpty() ? QStringLiteral("M%1").arg(marker.id) : std::move(name);
    markers_.push_back(std::move(marker));
    return markers_.back().id;
}

void MarkerModel::removeMarker(int id)
{
    markers_.erase(std::remove_if(markers_.begin(), markers_.end(),
                                  [id](const ChartMarker &marker) { return marker.id == id; }),
                   markers_.end());
}

void MarkerModel::setMarkers(std::vector<ChartMarker> markers)
{
    markers_ = std::move(markers);
    next_id_ = 1;
    for (const ChartMarker &marker : markers_) {
        next_id_ = std::max(next_id_, marker.id + 1);
    }
}

void MarkerModel::clear()
{
    markers_.clear();
    next_id_ = 1;
}

void MarkerModel::setVisible(int id, bool visible)
{
    if (ChartMarker *marker = find(id)) {
        marker->visible = visible;
    }
}

void MarkerModel::setFrequency(int id, std::int64_t freq_hz)
{
    if (ChartMarker *marker = find(id)) {
        marker->freq_hz = freq_hz;
    }
}

void MarkerModel::setColor(int id, QColor color)
{
    if (ChartMarker *marker = find(id)) {
        marker->color = color;
        marker->color_customized = true;
    }
}

void MarkerModel::setVisualStyle(int id, const MarkerVisualStyle &style)
{
    if (ChartMarker *marker = find(id)) {
        marker->applyVisualStyle(style);
    }
}

void MarkerModel::setTraceSlot(int id, MarkerTraceSlot slot)
{
    if (ChartMarker *marker = find(id)) {
        marker->trace_slot = sanitizeMarkerTraceSlot(slot);
    }
}

void MarkerModel::applyThemeDefaults(ChartThemeMode from_mode, ChartThemeMode to_mode)
{
    for (std::size_t i = 0; i < markers_.size(); ++i) {
        MarkerVisualStyle style = markers_[i].visualStyle();
        retargetMarkerVisualStyleColors(style, static_cast<int>(i), from_mode, to_mode);
        markers_[i].applyVisualStyle(style);
    }
}

std::optional<ChartMarker> MarkerModel::marker(int id) const
{
    if (const ChartMarker *found = find(id)) {
        return *found;
    }
    return std::nullopt;
}

int MarkerModel::nearestIndex(const std::vector<Datapoint> &data, std::int64_t freq_hz)
{
    if (data.empty()) {
        return -1;
    }
    int best = 0;
    std::int64_t best_delta = std::llabs(data.front().freq_hz - freq_hz);
    for (std::size_t i = 1; i < data.size(); ++i) {
        const std::int64_t delta = std::llabs(data[i].freq_hz - freq_hz);
        if (delta < best_delta) {
            best_delta = delta;
            best = static_cast<int>(i);
        }
    }
    return best;
}

MarkerLookup MarkerModel::lookup(const std::vector<Datapoint> &data, std::int64_t freq_hz)
{
    MarkerLookup result;
    result.index = nearestIndex(data, freq_hz);
    if (result.index < 0) {
        return result;
    }
    result.valid = true;
    result.point = interpolate(data, freq_hz);
    return result;
}

Datapoint MarkerModel::interpolate(const std::vector<Datapoint> &data, std::int64_t freq_hz)
{
    Datapoint out;
    out.freq_hz = freq_hz;
    if (data.empty()) {
        return out;
    }
    if (data.size() == 1 || freq_hz <= data.front().freq_hz) {
        out.re = data.front().re;
        out.im = data.front().im;
        if (freq_hz < data.front().freq_hz) {
            out.freq_hz = data.front().freq_hz;
        }
        return out;
    }
    if (freq_hz >= data.back().freq_hz) {
        out.re = data.back().re;
        out.im = data.back().im;
        out.freq_hz = data.back().freq_hz;
        return out;
    }
    for (std::size_t i = 1; i < data.size(); ++i) {
        if (freq_hz > data[i].freq_hz) {
            continue;
        }
        const Datapoint &a = data[i - 1];
        const Datapoint &b = data[i];
        const auto span = b.freq_hz - a.freq_hz;
        if (span == 0) {
            return a;
        }
        const double t = static_cast<double>(freq_hz - a.freq_hz) / static_cast<double>(span);
        out.re = a.re + t * (b.re - a.re);
        out.im = a.im + t * (b.im - a.im);
        return out;
    }
    out.re = data.back().re;
    out.im = data.back().im;
    return out;
}

MarkerDelta MarkerModel::delta(const std::vector<Datapoint> &data, std::int64_t freq_a_hz,
                               std::int64_t freq_b_hz)
{
    MarkerDelta result;
    if (data.empty()) {
        return result;
    }
    const Datapoint a = interpolate(data, freq_a_hz);
    const Datapoint b = interpolate(data, freq_b_hz);
    result.valid = true;
    result.delta_freq_hz = b.freq_hz - a.freq_hz;
    result.delta_re = b.re - a.re;
    result.delta_im = b.im - a.im;
    result.delta_gain_db = b.gain() - a.gain();
    result.delta_phase_rad = b.phase() - a.phase();
    result.delta_vswr = b.vswr() - a.vswr();
    if (!std::isfinite(result.delta_gain_db)) {
        result.delta_gain_db = 0.0;
    }
    if (!std::isfinite(result.delta_vswr)) {
        result.delta_vswr = 0.0;
    }
    return result;
}

ChartMarker *MarkerModel::find(int id)
{
    for (ChartMarker &marker : markers_) {
        if (marker.id == id) {
            return &marker;
        }
    }
    return nullptr;
}

const ChartMarker *MarkerModel::find(int id) const
{
    for (const ChartMarker &marker : markers_) {
        if (marker.id == id) {
            return &marker;
        }
    }
    return nullptr;
}

}  // namespace nanovna
