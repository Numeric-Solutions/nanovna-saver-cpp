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
#include "ui/charts/MarkerStyle.hpp"

#include <QColor>
#include <QString>
#include <cstdint>
#include <optional>
#include <vector>

namespace nanovna {

struct ChartMarker {
    int id = 0;
    std::int64_t freq_hz = 0;
    bool visible = true;
    QColor color{0xf8, 0xe4, 0x5c};
    QString name;
    MarkerShape shape = MarkerShape::Triangle;
    double size = kFrequencyMarkerSizeDefault;
    bool color_customized = false;
    bool match_line_color = false;
    MarkerTraceSlot trace_slot = MarkerTraceSlot::Primary;

    [[nodiscard]] MarkerVisualStyle visualStyle() const;
    void applyVisualStyle(const MarkerVisualStyle &style);
};

struct MarkerLookup {
    bool valid = false;
    int index = -1;
    Datapoint point{};
};

struct MarkerDelta {
    bool valid = false;
    std::int64_t delta_freq_hz = 0;
    double delta_re = 0.0;
    double delta_im = 0.0;
    double delta_gain_db = 0.0;
    double delta_phase_rad = 0.0;
    double delta_vswr = 0.0;
};

class MarkerModel
{
public:
    int addMarker(std::int64_t freq_hz, QColor color = {}, QString name = {});
    void removeMarker(int id);
    void setMarkers(std::vector<ChartMarker> markers);
    void clear();
    void setVisible(int id, bool visible);
    void setFrequency(int id, std::int64_t freq_hz);
    void setColor(int id, QColor color);
    void setVisualStyle(int id, const MarkerVisualStyle &style);
    void setTraceSlot(int id, MarkerTraceSlot slot);
    void applyThemeDefaults(ChartThemeMode from_mode, ChartThemeMode to_mode);

    [[nodiscard]] const std::vector<ChartMarker> &markers() const noexcept { return markers_; }
    [[nodiscard]] std::optional<ChartMarker> marker(int id) const;

    [[nodiscard]] static int nearestIndex(const std::vector<Datapoint> &data, std::int64_t freq_hz);
    [[nodiscard]] static MarkerLookup lookup(const std::vector<Datapoint> &data,
                                             std::int64_t freq_hz);
    [[nodiscard]] static Datapoint interpolate(const std::vector<Datapoint> &data,
                                               std::int64_t freq_hz);
    [[nodiscard]] static MarkerDelta delta(const std::vector<Datapoint> &data,
                                           std::int64_t freq_a_hz, std::int64_t freq_b_hz);

private:
    [[nodiscard]] ChartMarker *find(int id);
    [[nodiscard]] const ChartMarker *find(int id) const;

    std::vector<ChartMarker> markers_;
    int next_id_ = 1;
};

}  // namespace nanovna
