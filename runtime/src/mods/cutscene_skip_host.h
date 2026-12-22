// SPDX-License-Identifier: MPL-2.0
// Skipping cutscenes: what the runtime calls (cutscene_skip.cpp; the rules are cutscene_skip.h).
#pragma once
namespace input { struct PadState; }
namespace mods {
bool cutscene_skip();  // the option (Settings > Mods)
void set_cutscene_skip(bool on);
bool cutscene_skipping();  // game thread
// game thread, each pad read: the hold on +, and what the game gets while a skip runs
void cutscene_skip_pad(input::PadState& p, bool repeat);
// game thread, start of each shown frame, and before each extra step of it
void cutscene_skip_frame();
bool cutscene_skip_more_steps();
// what the overlay shows (any thread)
struct CutsceneSkipView {
    bool skipping = false, hint = false;
    float hold = 0;           // 0..1
    const char* notice = "";  // why the last skip stopped early
};
CutsceneSkipView cutscene_skip_view();
}  // namespace mods
