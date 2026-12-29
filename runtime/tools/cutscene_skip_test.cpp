// The rules of the cutscene skip (mods/cutscene_skip.h) on hand-made readings, no game files.
#include "mods/cutscene_skip.h"

#include <cassert>
#include <cstdio>
#include <initializer_list>

using namespace mods::cutskip;

namespace {
struct Run {
    Machine m;
    PlayContext c{};
    In in{};
    uint32_t step(uint32_t flags, bool held = false, bool other = false) {
        c.flags = kInGame | flags;
        in.now += 1.0 / 30, in.step++, in.held = held, in.other = other;
        return m.frame(c, in);
    }
};
}  // namespace

int main() {
    {  // skips while the button is held, and only then
        Run r;
        r.step(kEvent);
        for (int i = 0; i < 5; i++) r.step(kEvent, true), assert(r.m.skipping() && r.m.takes_button());
        r.step(kEvent);
        assert(!r.m.skipping() && !r.m.takes_button());
        r.step(kEvent, true);
        assert(r.m.skipping());
    }
    {  // a press that began in play stays the game's, also when a scene starts under it
        Run r;
        r.step(kInPlay, true);
        for (int i = 0; i < 60; i++) r.step(kEvent, true), assert(!r.m.skipping() && !r.m.takes_button());
        r.step(kEvent), r.step(kEvent, true);
        assert(r.m.skipping());
    }
    {  // the end of the scene ends it, and the held button does not reach the game
        Run r;
        r.step(kEvent), r.step(kEvent, true);
        r.step(kInPlay, true);
        assert(!r.m.skipping() && r.m.takes_button());
        r.step(kEvent, true);  // the next scene goes on with the same hold
        assert(r.m.skipping());
        r.step(kInPlay);
        assert(!r.m.takes_button());
    }
    for (uint32_t f : {kMenu, kQuestion, kChoice, kNumberEntry, kShop, kAlbum, kWindCompass, kPictoFinder, kZoomBar}) {
        Run r;  // the player's turn: the scene waits, and is skipped on after the answer
        r.step(kEvent), r.step(kEvent, true);
        for (int i = 0; i < 60; i++) assert(!r.step(kEvent | f, true) && !r.m.skipping() && !r.m.may_run_unpainted(r.c, r.in.step));
        r.step(kEvent, true);
        assert(r.m.skipping());
    }
    {  // pages: A for one step once the icon has stayed, then let go; never without the icon
        Run r;
        r.step(kEvent), r.step(kEvent, true);
        for (int i = 0; i < 40; i++) assert(!r.step(kEvent | kMessage, true));
        int presses = 0;
        bool last = false;
        for (int i = 0; i < 80; i++) {
            const bool a = r.step(kEvent | kMessage | kKeyIcon, true) == kBtnA;
            assert(!(a && last) && a == r.m.pressing());
            presses += a, last = a;
        }
        assert(presses >= 4 && presses <= 6);
        for (int i = 0; i < 40; i++) assert(!r.step(kEvent | kMessage | kKeyIcon));  // let go: the player's pages
    }
    {  // a waiting page is painted until its icon is seen, and once more right before A
        Run r;
        r.step(kEvent), r.step(kEvent, true);
        assert(r.m.may_run_unpainted(r.c, r.in.step));
        r.c.mesg_status = kMesgTyping;
        assert(r.m.may_run_unpainted(r.c, r.in.step));
        r.c.mesg_status = 14;
        assert(!r.m.may_run_unpainted(r.c, r.in.step));
        r.step(kEvent | kMessage | kKeyIcon, true);
        assert(r.m.may_run_unpainted(r.c, r.in.step));
        assert(!r.m.may_run_unpainted(r.c, r.in.step + kIconSteps - 1));
    }
    {  // another button names the skip's button for a while; not in play, not while skipping, not with Settings open
        Run r;
        r.step(kInPlay, false, true);
        assert(!r.m.hint(r.in.now));
        r.step(kEvent), r.step(kEvent, false, true);
        assert(r.m.hint(r.in.now) && !r.m.hint(r.in.now + kHintSeconds));
        r.step(kEvent, true);
        assert(!r.m.hint(r.in.now));
        Run s;
        s.in.blocked = true;
        s.step(kEvent), s.step(kEvent, true, true);
        assert(!s.m.skipping() && !s.m.hint(s.in.now));
    }
    {  // a loaded state: a new press is needed
        Run r;
        r.step(kEvent), r.step(kEvent, true);
        r.m.cancel();
        r.step(kEvent, true);
        assert(!r.m.skipping());
    }
    std::puts("cutscene_skip_test: ok");
}
