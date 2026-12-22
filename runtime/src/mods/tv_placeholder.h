// SPDX-License-Identifier: MPL-2.0
// The game's TV picture for Off-TV Play ("Currently playing on Wii U GamePad", layout Information_00). It is never
// drawn: every display mode shows the game itself then (display_plan, gfx/display_modes.cpp).
#pragma once

#include <cstdint>
#include <cstring>

namespace mods {
// Is this the pane that holds the whole picture? Information_00 is RootPane > N_All_00 > pattern, text, icon, and no
// other layout has a T_Information_00. Guest: name(pane) and next(link), the pane's child list being at pane + 0x14.
template <class Guest>
bool tv_placeholder_pane(const Guest& guest, uint32_t pane) {
    if (std::strncmp(guest.name(pane), "N_All_00", 24) != 0) return false;
    const uint32_t end = pane + 0x14;
    int left = 8;
    for (uint32_t child = guest.next(end); child != end && left-- > 0; child = guest.next(child))
        if (!std::strncmp(guest.name(child), "T_Information_00", 24)) return true;
    return false;
}
}  // namespace mods
