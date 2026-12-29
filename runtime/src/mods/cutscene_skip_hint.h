// SPDX-License-Identifier: MPL-2.0
// "Hold X to skip" at the bottom right of a scene (cutscene_skip.h says when).
#pragma once
struct Cpu;
namespace mods {
void show_cutscene_skip_hint(Cpu* c);  // game thread, each GamePad read
}
