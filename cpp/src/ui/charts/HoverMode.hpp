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

namespace nanovna {

enum class HoverDisplayMode {
    Off = 0,
    Hover = 1,
    HoverAndCrosshairs = 2,
};

[[nodiscard]] constexpr bool hoverModeShowsReadout(HoverDisplayMode mode) noexcept
{
    return mode != HoverDisplayMode::Off;
}

[[nodiscard]] constexpr bool hoverModeShowsCrosshairs(HoverDisplayMode mode) noexcept
{
    return mode == HoverDisplayMode::HoverAndCrosshairs;
}

[[nodiscard]] constexpr HoverDisplayMode hoverModeFromFlags(bool hover, bool crosshairs) noexcept
{
    if (crosshairs) {
        return HoverDisplayMode::HoverAndCrosshairs;
    }
    if (hover) {
        return HoverDisplayMode::Hover;
    }
    return HoverDisplayMode::Off;
}

[[nodiscard]] constexpr HoverDisplayMode sanitizeHoverMode(bool hover, bool crosshairs) noexcept
{
    return hoverModeFromFlags(hover || crosshairs, crosshairs);
}

class HoverModeController
{
public:
    [[nodiscard]] HoverDisplayMode persistentMode() const noexcept { return persistent_; }
    [[nodiscard]] HoverDisplayMode effectiveMode() const noexcept;
    [[nodiscard]] bool hoverEnabled() const noexcept { return hoverModeShowsReadout(effectiveMode()); }
    [[nodiscard]] bool crosshairsEnabled() const noexcept
    {
        return hoverModeShowsCrosshairs(effectiveMode());
    }
    [[nodiscard]] bool persistentHoverEnabled() const noexcept
    {
        return hoverModeShowsReadout(persistent_);
    }
    [[nodiscard]] bool persistentCrosshairsEnabled() const noexcept
    {
        return hoverModeShowsCrosshairs(persistent_);
    }
    [[nodiscard]] bool momentaryActive() const noexcept { return c_held_ || x_held_; }

    void setPersistentMode(HoverDisplayMode mode);
    void setHoverEnabled(bool enabled);
    void setCrosshairsEnabled(bool enabled);
    void cyclePersistent();

    void pressMomentaryHover();
    void pressMomentaryCrosshairs();
    void releaseMomentaryHover();
    void releaseMomentaryCrosshairs();
    void resetMomentary();

    // Returns true when the key event is consumed. Auto-repeat is ignored.
    // Text-editing focus and Ctrl/Meta modifiers leave KeyPress unused, but a
    // KeyRelease for a currently held C/X is always processed.
    bool handleLetterKey(char letter, bool pressed, bool auto_repeat, bool text_editing,
                         bool ctrl_or_meta);

private:
    HoverDisplayMode persistent_ = HoverDisplayMode::HoverAndCrosshairs;
    bool c_held_ = false;
    bool x_held_ = false;
};

}  // namespace nanovna
