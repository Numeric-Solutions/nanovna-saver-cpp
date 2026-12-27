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

#include "ui/charts/OverlaySignal.hpp"

#include "ui/charts/ChartData.hpp"

namespace nanovna {

QString overlaySignalName(OverlaySignal signal)
{
    switch (signal) {
    case OverlaySignal::None:
        return QStringLiteral("None");
    case OverlaySignal::S11LogMag:
        return QStringLiteral("S11 LogMag");
    case OverlaySignal::S21LogMag:
        return QStringLiteral("S21 LogMag");
    case OverlaySignal::S11Swr:
        return QStringLiteral("S11 SWR");
    case OverlaySignal::S11Phase:
        return QStringLiteral("S11 Phase");
    case OverlaySignal::S21Phase:
        return QStringLiteral("S21 Phase");
    case OverlaySignal::S11GroupDelay:
        return QStringLiteral("S11 Group Delay");
    case OverlaySignal::S21GroupDelay:
        return QStringLiteral("S21 Group Delay");
    case OverlaySignal::S11Real:
        return QStringLiteral("S11 Real (Γ)");
    case OverlaySignal::S11Imag:
        return QStringLiteral("S11 Imag (Γ)");
    case OverlaySignal::S21Real:
        return QStringLiteral("S21 Real (Γ)");
    case OverlaySignal::S21Imag:
        return QStringLiteral("S21 Imag (Γ)");
    }
    return QStringLiteral("None");
}

OverlaySignal overlaySignalFromName(const QString &name, bool *ok)
{
    for (const OverlaySignal signal : allOverlaySignals()) {
        if (overlaySignalName(signal) == name) {
            if (ok != nullptr) {
                *ok = true;
            }
            return signal;
        }
    }
    if (ok != nullptr) {
        *ok = false;
    }
    return OverlaySignal::None;
}

OverlaySignal overlaySignalFromInt(int value)
{
    if (value < 0 || value >= kOverlaySignalCount) {
        return OverlaySignal::None;
    }
    return static_cast<OverlaySignal>(value);
}

QString overlayAxisName(OverlayAxis axis)
{
    switch (axis) {
    case OverlayAxis::AutoMatchUnits:
        return QStringLiteral("Auto (Match Units)");
    case OverlayAxis::LeftY:
        return QStringLiteral("Left Y-Axis");
    case OverlayAxis::RightY:
        return QStringLiteral("Right Y-Axis");
    }
    return QStringLiteral("Auto (Match Units)");
}

OverlayAxis overlayAxisFromName(const QString &name, bool *ok)
{
    if (name == overlayAxisName(OverlayAxis::AutoMatchUnits) || name == QLatin1String("auto")) {
        if (ok != nullptr) {
            *ok = true;
        }
        return OverlayAxis::AutoMatchUnits;
    }
    if (name == overlayAxisName(OverlayAxis::LeftY) || name == QLatin1String("left")) {
        if (ok != nullptr) {
            *ok = true;
        }
        return OverlayAxis::LeftY;
    }
    if (name == overlayAxisName(OverlayAxis::RightY) || name == QLatin1String("right")) {
        if (ok != nullptr) {
            *ok = true;
        }
        return OverlayAxis::RightY;
    }
    if (ok != nullptr) {
        *ok = false;
    }
    return OverlayAxis::AutoMatchUnits;
}

OverlayAxis overlayAxisFromInt(int value)
{
    if (value == static_cast<int>(OverlayAxis::LeftY)) {
        return OverlayAxis::LeftY;
    }
    if (value == static_cast<int>(OverlayAxis::RightY)) {
        return OverlayAxis::RightY;
    }
    return OverlayAxis::AutoMatchUnits;
}

bool overlaySignalNeedsS21(OverlaySignal signal) noexcept
{
    switch (signal) {
    case OverlaySignal::S21LogMag:
    case OverlaySignal::S21Phase:
    case OverlaySignal::S21GroupDelay:
    case OverlaySignal::S21Real:
    case OverlaySignal::S21Imag:
        return true;
    case OverlaySignal::None:
    case OverlaySignal::S11LogMag:
    case OverlaySignal::S11Swr:
    case OverlaySignal::S11Phase:
    case OverlaySignal::S11GroupDelay:
    case OverlaySignal::S11Real:
    case OverlaySignal::S11Imag:
        return false;
    }
    return false;
}

bool overlaySignalIsValid(OverlaySignal signal) noexcept
{
    const int value = static_cast<int>(signal);
    return value >= 0 && value < kOverlaySignalCount;
}

SignalUnit overlaySignalUnit(OverlaySignal signal, const OverlayUnitContext &context)
{
    switch (signal) {
    case OverlaySignal::S11LogMag:
    case OverlaySignal::S21LogMag:
        return context.logmag == LogMagUnit::Linear ? SignalUnit::LinearMagnitude : SignalUnit::Decibel;
    case OverlaySignal::S11Swr:
        return SignalUnit::Swr;
    case OverlaySignal::S11Phase:
    case OverlaySignal::S21Phase:
        return context.phase == PhaseUnit::Radians ? SignalUnit::Radians : SignalUnit::Degrees;
    case OverlaySignal::S11GroupDelay:
    case OverlaySignal::S21GroupDelay:
        switch (context.group_delay) {
        case GroupDelayUnit::Seconds:
            return SignalUnit::GroupDelaySeconds;
        case GroupDelayUnit::Picoseconds:
            return SignalUnit::GroupDelayPicoseconds;
        case GroupDelayUnit::Nanoseconds:
            return SignalUnit::GroupDelayNanoseconds;
        }
        return SignalUnit::GroupDelayNanoseconds;
    case OverlaySignal::S11Real:
    case OverlaySignal::S11Imag:
    case OverlaySignal::S21Real:
    case OverlaySignal::S21Imag:
        return SignalUnit::Gamma;
    case OverlaySignal::None:
        return SignalUnit::Decibel;
    }
    return SignalUnit::Decibel;
}

QString signalUnitLabel(SignalUnit unit)
{
    switch (unit) {
    case SignalUnit::Decibel:
        return QStringLiteral("dB");
    case SignalUnit::LinearMagnitude:
        return QStringLiteral("|S|");
    case SignalUnit::Swr:
        return QStringLiteral("VSWR");
    case SignalUnit::Degrees:
        return QStringLiteral("deg");
    case SignalUnit::Radians:
        return QStringLiteral("rad");
    case SignalUnit::GroupDelaySeconds:
        return QStringLiteral("s");
    case SignalUnit::GroupDelayNanoseconds:
        return QStringLiteral("ns");
    case SignalUnit::GroupDelayPicoseconds:
        return QStringLiteral("ps");
    case SignalUnit::Gamma:
        return QStringLiteral("Γ");
    }
    return {};
}

bool signalUnitsMatch(SignalUnit primary, SignalUnit overlay) noexcept
{
    return primary == overlay;
}

ResolvedOverlayAxis resolveOverlayAxis(SignalUnit primary_unit, OverlaySignal overlay,
                                       OverlayAxis preference, const OverlayUnitContext &context)
{
    if (overlay == OverlaySignal::None || !overlaySignalIsValid(overlay)) {
        return ResolvedOverlayAxis::None;
    }
    if (preference == OverlayAxis::LeftY) {
        return ResolvedOverlayAxis::LeftY;
    }
    if (preference == OverlayAxis::RightY) {
        return ResolvedOverlayAxis::RightY;
    }
    const SignalUnit overlay_unit = overlaySignalUnit(overlay, context);
    return signalUnitsMatch(primary_unit, overlay_unit) ? ResolvedOverlayAxis::LeftY
                                                        : ResolvedOverlayAxis::RightY;
}

std::vector<ChartPoint> overlaySignalSeries(OverlaySignal signal, const std::vector<Datapoint> &s11,
                                            const std::vector<Datapoint> &s21,
                                            const OverlayUnitContext &context)
{
    const std::vector<Datapoint> &port = overlaySignalNeedsS21(signal) ? s21 : s11;
    if (port.empty()) {
        return {};
    }
    switch (signal) {
    case OverlaySignal::None:
        return {};
    case OverlaySignal::S11LogMag:
    case OverlaySignal::S21LogMag:
        return logMagSeries(port, context.logmag, false);
    case OverlaySignal::S11Swr:
        return swrSeries(port);
    case OverlaySignal::S11Phase:
    case OverlaySignal::S21Phase:
        return phaseSeries(port, context.unwrap_phase, context.phase);
    case OverlaySignal::S11GroupDelay:
        return groupDelaySeries(port, true, context.group_delay);
    case OverlaySignal::S21GroupDelay:
        return groupDelaySeries(port, false, context.group_delay);
    case OverlaySignal::S11Real:
    case OverlaySignal::S21Real:
        return realSeries(port);
    case OverlaySignal::S11Imag:
    case OverlaySignal::S21Imag:
        return imagSeries(port);
    }
    return {};
}

PaneOverlaySettings sanitizePaneOverlaySettings(PaneOverlaySettings settings)
{
    if (!overlaySignalIsValid(settings.signal)) {
        settings.signal = OverlaySignal::None;
    }
    if (settings.axis != OverlayAxis::AutoMatchUnits && settings.axis != OverlayAxis::LeftY
        && settings.axis != OverlayAxis::RightY) {
        settings.axis = OverlayAxis::AutoMatchUnits;
    }
    return settings;
}

std::array<OverlaySignal, kOverlaySignalCount> allOverlaySignals()
{
    return {OverlaySignal::None,          OverlaySignal::S11LogMag,     OverlaySignal::S21LogMag,
            OverlaySignal::S11Swr,        OverlaySignal::S11Phase,      OverlaySignal::S21Phase,
            OverlaySignal::S11GroupDelay, OverlaySignal::S21GroupDelay, OverlaySignal::S11Real,
            OverlaySignal::S11Imag,       OverlaySignal::S21Real,       OverlaySignal::S21Imag};
}

bool chartKindSupportsFrequencyOverlay(ChartKind kind) noexcept
{
    switch (kind) {
    case ChartKind::LogMagS11:
    case ChartKind::LogMagS21:
    case ChartKind::Swr:
    case ChartKind::PhaseS11:
    case ChartKind::PhaseS21:
    case ChartKind::GroupDelayS11:
    case ChartKind::GroupDelayS21:
    case ChartKind::RealImagS11:
    case ChartKind::RealImagS21:
        return true;
    case ChartKind::Smith:
    case ChartKind::Tdr:
        return false;
    }
    return false;
}

bool chartKindUsesS21(ChartKind kind) noexcept
{
    return kind == ChartKind::LogMagS21 || kind == ChartKind::PhaseS21 || kind == ChartKind::GroupDelayS21
        || kind == ChartKind::RealImagS21;
}

ChartKind lastChartKind() noexcept
{
    return ChartKind::RealImagS21;
}

}  // namespace nanovna
