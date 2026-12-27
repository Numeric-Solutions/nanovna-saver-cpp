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
#include "ui/charts/ChartTypes.hpp"

#include <QString>
#include <array>
#include <vector>

namespace nanovna {

inline constexpr int kOverlaySignalCount = 12;
inline constexpr int kChartPaneCount = 4;

enum class OverlaySignal {
    None = 0,
    S11LogMag,
    S21LogMag,
    S11Swr,
    S11Phase,
    S21Phase,
    S11GroupDelay,
    S21GroupDelay,
    S11Real,
    S11Imag,
    S21Real,
    S21Imag,
};

enum class OverlayAxis {
    AutoMatchUnits = 0,
    LeftY,
    RightY,
};

enum class ResolvedOverlayAxis {
    None,
    LeftY,
    RightY,
};

enum class SignalUnit {
    Decibel,
    LinearMagnitude,
    Swr,
    Degrees,
    Radians,
    GroupDelaySeconds,
    GroupDelayNanoseconds,
    GroupDelayPicoseconds,
    Gamma,
};

struct OverlayUnitContext {
    LogMagUnit logmag = LogMagUnit::Decibel;
    PhaseUnit phase = PhaseUnit::Degrees;
    GroupDelayUnit group_delay = GroupDelayUnit::Nanoseconds;
    bool unwrap_phase = false;
};

struct PaneOverlaySettings {
    OverlaySignal signal = OverlaySignal::None;
    OverlayAxis axis = OverlayAxis::AutoMatchUnits;
    bool smith_overlay_s21 = false;

    bool operator==(const PaneOverlaySettings &) const = default;
};

[[nodiscard]] QString overlaySignalName(OverlaySignal signal);
[[nodiscard]] OverlaySignal overlaySignalFromName(const QString &name, bool *ok = nullptr);
[[nodiscard]] OverlaySignal overlaySignalFromInt(int value);
[[nodiscard]] QString overlayAxisName(OverlayAxis axis);
[[nodiscard]] OverlayAxis overlayAxisFromName(const QString &name, bool *ok = nullptr);
[[nodiscard]] OverlayAxis overlayAxisFromInt(int value);
[[nodiscard]] bool overlaySignalNeedsS21(OverlaySignal signal) noexcept;
[[nodiscard]] bool overlaySignalIsValid(OverlaySignal signal) noexcept;
[[nodiscard]] SignalUnit overlaySignalUnit(OverlaySignal signal, const OverlayUnitContext &context);
[[nodiscard]] QString signalUnitLabel(SignalUnit unit);
[[nodiscard]] bool signalUnitsMatch(SignalUnit primary, SignalUnit overlay) noexcept;
[[nodiscard]] ResolvedOverlayAxis resolveOverlayAxis(SignalUnit primary_unit, OverlaySignal overlay,
                                                     OverlayAxis preference,
                                                     const OverlayUnitContext &context);
[[nodiscard]] std::vector<ChartPoint> overlaySignalSeries(OverlaySignal signal,
                                                         const std::vector<Datapoint> &s11,
                                                         const std::vector<Datapoint> &s21,
                                                         const OverlayUnitContext &context);
[[nodiscard]] PaneOverlaySettings sanitizePaneOverlaySettings(PaneOverlaySettings settings);
[[nodiscard]] std::array<OverlaySignal, kOverlaySignalCount> allOverlaySignals();
[[nodiscard]] bool chartKindSupportsFrequencyOverlay(ChartKind kind) noexcept;
[[nodiscard]] bool chartKindUsesS21(ChartKind kind) noexcept;
[[nodiscard]] ChartKind lastChartKind() noexcept;

}  // namespace nanovna
