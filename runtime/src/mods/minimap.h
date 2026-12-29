// SPDX-License-Identifier: MPL-2.0
// The minimap: the island or the dungeon floor Link is on, in the picture's left bottom corner, drawn with the maps the
// GamePad shows (docs/minimap.md).
#pragma once

struct Cpu;

namespace minimap {

enum Size : int { kOff = 0, kSmall = 1, kLarge = 2 };
Size size();
void set_size(Size size);
bool available();  // this game version has all the map needs

void logic_step(Cpu* c);  // once a logic step, after the actors (game thread)

}  // namespace minimap
