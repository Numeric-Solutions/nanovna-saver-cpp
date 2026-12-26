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

#include "ui/charts/HoverMode.hpp"

namespace nanovna {

HoverDisplayMode HoverModeController::effectiveMode() const noexcept
{
    if (x_held_) {
        return HoverDisplayMode::HoverAndCrosshairs;
    }
    if (c_held_) {
        return HoverDisplayMode::Hover;
    }
    return persistent_;
}

void HoverModeController::setPersistentMode(HoverDisplayMode mode)
{
    persistent_ = mode;
}

void HoverModeController::setHoverEnabled(bool enabled)
{
    if (enabled) {
        persistent_ = hoverModeShowsCrosshairs(persistent_) ? HoverDisplayMode::HoverAndCrosshairs
                                                            : HoverDisplayMode::Hover;
        return;
    }
    persistent_ = HoverDisplayMode::Off;
}

void HoverModeController::setCrosshairsEnabled(bool enabled)
{
    if (enabled) {
        persistent_ = HoverDisplayMode::HoverAndCrosshairs;
        return;
    }
    persistent_ = hoverModeShowsReadout(persistent_) ? HoverDisplayMode::Hover : HoverDisplayMode::Off;
}

void HoverModeController::cyclePersistent()
{
    switch (persistent_) {
    case HoverDisplayMode::Off:
        persistent_ = HoverDisplayMode::Hover;
        break;
    case HoverDisplayMode::Hover:
        persistent_ = HoverDisplayMode::HoverAndCrosshairs;
        break;
    case HoverDisplayMode::HoverAndCrosshairs:
        persistent_ = HoverDisplayMode::Off;
        break;
    }
}

void HoverModeController::pressMomentaryHover()
{
    c_held_ = true;
}

void HoverModeController::pressMomentaryCrosshairs()
{
    x_held_ = true;
}

void HoverModeController::releaseMomentaryHover()
{
    c_held_ = false;
}

void HoverModeController::releaseMomentaryCrosshairs()
{
    x_held_ = false;
}

void HoverModeController::resetMomentary()
{
    c_held_ = false;
    x_held_ = false;
}

bool HoverModeController::handleLetterKey(char letter, bool pressed, bool auto_repeat,
                                          bool text_editing, bool ctrl_or_meta)
{
    const char key = (letter >= 'a' && letter <= 'z') ? static_cast<char>(letter - 'a' + 'A') : letter;
    if (key != 'C' && key != 'X' && key != 'H') {
        return false;
    }
    // Always finish a held momentary key, even if modifiers changed or focus
    // moved into a text editor before KeyRelease.
    if (!pressed && ((key == 'C' && c_held_) || (key == 'X' && x_held_))) {
        if (auto_repeat) {
            return true;
        }
        if (key == 'C') {
            releaseMomentaryHover();
        } else {
            releaseMomentaryCrosshairs();
        }
        return true;
    }
    if (text_editing || ctrl_or_meta) {
        return false;
    }
    if (auto_repeat) {
        return true;
    }
    if (key == 'H') {
        if (pressed) {
            cyclePersistent();
        }
        return true;
    }
    if (key == 'C') {
        if (pressed) {
            pressMomentaryHover();
        } else {
            releaseMomentaryHover();
        }
        return true;
    }
    if (pressed) {
        pressMomentaryCrosshairs();
    } else {
        releaseMomentaryCrosshairs();
    }
    return true;
}

}  // namespace nanovna
