// A button that turns the item menu's page (docs/settings-page.md, "The item page's arrow"): the turn's rules, pure, so
// item_page_turn_test can check them without the game; item_page_turn.cpp reads the game and draws the prompt.
//
// The game's item window has two pages (hdMenuMain_c +0x50: 0 the items, 1 the second page). It turns them by touch (a
// drag, a tap on the arrow) or by moving the cursor onto the arrow at the page's edge; no button does it.
#pragma once
#include <atomic>
#include <cstdint>

#include "../input.h"

struct Cpu;

namespace item_page_turn {

// The button that turns `page` over: ZR to the second page, ZL back
inline constexpr uint32_t button(uint32_t page) { return page == 0 ? input::kZR : page == 1 ? input::kZL : 0; }

// Presses from the controller reads (any thread) for the page's next step (game thread)
class Presses {
public:
    void read(uint32_t held) { fresh_.fetch_or(held & ~held_.exchange(held)); }
    // is `button` newly pressed at the page's step `step`? Presses from before the page was up don't count.
    bool take(uint32_t button, uint64_t step) {
        const uint32_t fresh = fresh_.exchange(0);
        const bool was_up = up_ && step >= last_ && step - last_ <= 1;
        up_ = true, last_ = step;
        return was_up && (fresh & button);
    }
private:
    std::atomic<uint32_t> held_{0}, fresh_{0};
    bool up_ = false;
    uint64_t last_ = 0;
};

// every controller read, after the port's pages took theirs (hle/system_stubs.cpp VPADRead, hle/padscore.cpp KPADReadEx)
void read(uint32_t held);

}  // namespace item_page_turn
