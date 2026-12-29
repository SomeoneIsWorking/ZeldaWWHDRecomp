// SPDX-License-Identifier: MPL-2.0
// Skipping cutscenes: what the runtime calls (cutscene_skip.cpp; the rules are cutscene_skip.h).
#pragma once
#include <atomic>
namespace input { struct PadState; }
namespace mods {
bool cutscene_skip();  // the option (Settings > Mods)
void set_cutscene_skip(bool on);
bool cutscene_skipping();  // a scene is skipped along now (any thread)
bool cutscene_skip_hint();  // the hint names the button now (cutscene_skip_hint.h) (any thread)
// game thread, each pad read: the held button, and what the game gets meanwhile
void cutscene_skip_pad(input::PadState& p, bool repeat);
// game thread, start of each shown frame, and before each extra step of it
void cutscene_skip_frame();
bool cutscene_skip_more_steps();
// a step of a skip that nothing paints is running (any thread)
inline std::atomic<bool> g_unpainted_step{false};
inline bool unpainted_step() { return g_unpainted_step.load(std::memory_order_relaxed); }
inline void set_unpainted_step(bool on) { g_unpainted_step.store(on, std::memory_order_relaxed); }
}  // namespace mods
