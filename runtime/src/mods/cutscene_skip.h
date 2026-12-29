// SPDX-License-Identifier: MPL-2.0
// Skip along a cutscene: while the skip's button is held during an event, several logic steps run per shown frame and
// pages turn themselves; the music plays on at its own speed (docs/cutscene-skip.md). Every logic step of the event
// runs, so flags, items, positions, the next event and the music are the event's own.
// This header is pure: the rules on one PlayContext per shown frame (cutscene_skip_test). cutscene_skip.cpp runs them.
#pragma once
#include <cstdint>

#include "play_context.h"

namespace mods::cutskip {
using namespace mods::playctx;

constexpr uint32_t kBtnA = 0x8000, kBtnB = 0x4000;  // VPAD bits (cutscene_skip.cpp checks them against input.h)
constexpr unsigned kSteps = 8;                       // logic steps per shown frame while the button is held
constexpr double kHintSeconds = 2.5;                 // the hint stays up this long after a press of another button
constexpr uint64_t kIconSteps = 15;                  // the "go on" icon is up this long before the game takes A

// a scene the skip may run through: a story file is played, an event runs, the player has nothing to choose, play or read in a menu
inline bool skippable(const PlayContext& c) {
    return c.has(kInGame) && c.has(kEvent) && !c.has(kMenu | kQuestion | kChoice | kNumberEntry | kShop | kAlbum | kWindCompass | kPictoFinder | kZoomBar | kInPlay);
}

// A message is up and neither opens, types nor closes. Its icon, a choice and a question are known only from a painted frame
// (PlayContext reads the drawn panes).
constexpr uint8_t kMesgOpening = 2, kMesgTyping = 6, kMesgClosing = 18;
inline bool needs_painting(const PlayContext& c) {
    return c.mesg_status != 0 && c.mesg_status != kMesgOpening && c.mesg_status != kMesgTyping && c.mesg_status != kMesgClosing;
}

struct In {
    double now = 0;        // host seconds
    uint64_t step = 0;     // logic step the context was read on
    bool held = false;     // the skip's button
    bool other = false;    // a button that does nothing in a scene (not A or B)
    bool blocked = false;  // Settings or the text prompt has the input
};

class Machine {
public:
    bool skipping() const { return skipping_; }
    bool pressing() const { return pressing_; }  // A is given to the game on this read
    // May a step go unpainted? A page is painted until its icon is seen, and once more right before A.
    bool may_run_unpainted(const PlayContext& c, uint64_t step) const {
        return skippable(c) && (!needs_painting(c) || (icon_ && step - icon_since_ + 1 < kIconSteps));
    }
    bool hint(double now) const { return !skipping_ && now < hint_until_; }

    // One pad read on a new shown frame. Returns the buttons the game gets while the scene is skipped along.
    uint32_t frame(const PlayContext& c, const In& in) {
        pressing_ = false;
        const bool can = skippable(c) && !in.blocked;
        if (!in.held) hold_ = false;
        else if (!was_held_ && can) hold_ = true;  // a press that began in play stays the game's
        const bool asked = in.other && !was_other_;
        was_held_ = in.held, was_other_ = in.other;
        skipping_ = hold_ && can;
        if (!can || skipping_) hint_until_ = 0;
        else if (asked) hint_until_ = in.now + kHintSeconds;
        if (!skipping_) return icon_ = false, 0;
        // a page waits for A: pressed for one frame, let go for the next
        // (a reading of the icon runs out over unpainted steps: the page keeps it, but A needs a fresh one)
        const bool icon = c.has(kKeyIcon);
        if (!icon && !needs_painting(c)) icon_ = false;
        if (icon && !icon_) icon_ = true, icon_since_ = in.step;
        pressing_ = icon && icon_ && in.step - icon_since_ >= kIconSteps;
        if (pressing_) icon_ = false;
        return pressing_ ? kBtnA : 0;
    }
    // a press that began in a scene is not the game's until it is let go, also after the scene
    bool takes_button() const { return hold_; }
    void cancel() { hold_ = skipping_ = pressing_ = icon_ = false, hint_until_ = 0; }

private:
    bool skipping_ = false, pressing_ = false, icon_ = false, hold_ = false, was_held_ = false, was_other_ = false;
    double hint_until_ = 0;
    uint64_t icon_since_ = 0;
};

}  // namespace mods::cutskip
