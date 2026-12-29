// The item page's turn button (runtime/src/mods/item_page_turn.h)
#include "mods/item_page_turn.h"

#include <cassert>
#include <cstdio>

int main() {
    using namespace item_page_turn;
    static_assert(button(0) == input::kZR && button(1) == input::kZL && button(2) == 0);
    Presses p;
    p.read(input::kZR);  // pressed in play, before the menu was up
    p.read(0);
    assert(!p.take(button(0), 100));
    assert(!p.take(button(0), 101));
    p.read(input::kZR);
    assert(!p.take(button(1), 102));  // the other page's button
    p.read(input::kZR);               // still held: no new press
    assert(!p.take(button(0), 103));
    p.read(0), p.read(input::kZR), p.read(0);  // a tap between two steps counts
    assert(p.take(button(0), 104));
    assert(!p.take(button(0), 105));
    p.read(input::kZL);  // while the page slides (its step doesn't run) nothing is kept
    assert(!p.take(button(1), 120));
    p.read(0), p.read(input::kZL);
    assert(p.take(button(1), 121));
    std::puts("item_page_turn_test: ok");
}
