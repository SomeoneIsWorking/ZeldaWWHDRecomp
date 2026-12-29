// SPDX-License-Identifier: MPL-2.0
// Skip along a cutscene (cutscene_skip.h, docs/cutscene-skip.md): the game side. While the button is held, interp.cpp
// runs extra full logic steps before each shown one (more_steps), without frame interpolation or a display wait
// (fast_forward.h fast_forward_skip). The game's clock stays at its own rate, so music and sounds do too.
#include "cutscene_skip.h"

#include <atomic>
#include <chrono>
#include <cstdlib>

#include "cutscene_skip_host.h"
#include "fast_forward.h"
#include "guest_addr.h"
#include "mods.h"
#include "../input.h"
#include "../input_map.h"
#include "../interp.h"
#include "../overlay/overlay.h"
#include "../runtime.h"

static_assert(mods::cutskip::kBtnA == input::kA && mods::cutskip::kBtnB == input::kB);

namespace mods {
namespace {
using namespace cutskip;
using clk = std::chrono::steady_clock;

std::atomic<bool> g_enabled{[] {
    const char* e = std::getenv("WWHD_MOD_CUTSCENE_SKIP");
    return !e || !*e || *e != '0';
}()};
// a shown frame's steps take no longer than this, so slow machines still show about 30 frames a second
constexpr auto kFrameBudget = std::chrono::milliseconds(24);

Machine g_machine;  // game thread
clk::time_point g_frame_start;
unsigned g_frame_steps = 0;
uint64_t g_begin_step = 0;
std::atomic<bool> g_skipping{false}, g_hint{false};  // for the other threads

double seconds() { return std::chrono::duration<double>(clk::now().time_since_epoch()).count(); }
}  // namespace

bool cutscene_skip() { return g_enabled.load(); }
void set_cutscene_skip(bool on) { g_enabled = on; }
bool cutscene_skipping() { return g_skipping.load(std::memory_order_relaxed); }
bool cutscene_skip_hint() { return g_hint.load(std::memory_order_relaxed); }

void cutscene_skip_pad(input::PadState& p, bool repeat) {
    const bool was = g_machine.skipping(), on = cutscene_skip();
    static bool wanted = false;  // the play context is read only while the option is on
    if (on != wanted) wanted = on, play_context_want(on);
    if (!on || (was && !fast_forward_skipping())) g_machine.cancel();  // a state was loaded, the focus went
    const uint32_t button = input_map::action_bit(input_map::skip_action());
    const double now = seconds();
    static uint32_t press = 0;
    if (!repeat && on) {
        In in;
        in.now = now;
        in.step = step();
        in.held = (p.buttons & button) != 0;
        in.other = (p.buttons & ~(button | kBtnA | kBtnB)) != 0;
        in.blocked = overlay::blocks_input();
        press = g_machine.frame(play_context(), in);
    }
    if (g_machine.skipping()) {
        p = input::PadState{};
        p.buttons = press;
    } else if (g_machine.takes_button()) {
        p.buttons &= ~button;
    }
    if (const bool is = g_machine.skipping(); is != was) {
        fast_forward_skip(is);
        g_skipping = is;
        g_frame_start = clk::now(), g_frame_steps = 0;
        if (is) g_begin_step = step();
        else LOG("[skip] %llu steps of a scene skipped along (to step %llu)", (unsigned long long)(step() - g_begin_step), (unsigned long long)step());
    }
    g_hint = g_machine.hint(now);
}

void cutscene_skip_frame() {
    if (g_machine.skipping()) g_frame_start = clk::now(), g_frame_steps = 0;
}

bool cutscene_skip_more_steps() {
    // a press of A is one plain frame, so what it opens never sees it held
    if (!g_machine.skipping() || g_machine.pressing()) return false;
    const uint32_t info = GD(0x1046F0B0);
    if (!ld32(info + GI(kPlayer))) return false;  // a stage loads: its steps only wait for the loader and audio threads
    // the event is over and no stage change follows: the player's first steps are shown ones
    if (!ld8(info + GI(kEventMode)) && !ld8(info + GI(kNextStageEnable))) return false;
    if (!g_machine.may_run_unpainted(play_context(), step())) return false;
    if (g_frame_steps + 1 >= kSteps || clk::now() - g_frame_start >= kFrameBudget) return false;
    g_frame_steps++;
    return true;
}
}  // namespace mods
