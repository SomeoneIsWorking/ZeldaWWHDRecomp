// SPDX-License-Identifier: MPL-2.0
// The game's language, changed while it runs (docs/language-packs.md, "Changing it in play").
#pragma once
#include <cstdint>

struct Cpu;

namespace live_language {

// The language of the installed game (Wii U code) to show from the next logic step on. Any thread.
void choose(int language);
// Once a logic step, on the game's thread: carries out a choice.
void logic_step(Cpu* c);
// The text the game gets for `index` of a loaded message file (`msbt`), given the `original` it found: the chosen
// language's, or `original` itself.
uint32_t text(uint32_t original, uint32_t msbt, uint32_t index);

}  // namespace live_language
