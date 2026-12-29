// SPDX-License-Identifier: MPL-2.0
// The way into the options page (game_settings_page.cpp) and out again. The page stands where the game's own Options
// window stood: the item menu's Options button puts the in-game UI in its ToOption state, and while the page is up that
// state's execute function (hooked) waits. The Settings shortcut takes the same way by itself: + for the item menu, then
// Options, and the menu closes again behind the page. Where the item menu cannot open (the title, a scene), the page
// shows over the picture as it is. Pure (game_settings_page_test).
#pragma once
#include <cstdint>

namespace game_settings_page {

class Route {
public:
    enum class Where : uint8_t { Play, Menu, Options, Other };  // the UI's state: play, the item menu standing still, ToOption
    enum class Do : uint8_t { Nothing, PressPlus, EnterOptions, Show, Hide, Gone };
    enum class Hold : uint8_t { Wait, Leave, Game };  // ToOption's execute: wait, go on with no window, or the game's window
    struct Now {
        Where where = Where::Other;
        bool scene = false;       // a scene or a talk runs: the item menu does not open
        bool page_shown = false;  // the page, or its fade out
        bool asked = false;       // the shortcut was pressed
        float dt = 0;
    };

    // Each controller read. Show: open the page; Hide: close it; Gone: the screen under it is gone, drop it at once.
    Do update(const Now& now) {
        steps_ = 0;
        time_ += now.dt;
        switch (at_) {
        case At::Closed:
            if (now.where == Where::Options) return from_play_ = false, go(At::Page), Do::Show;
            if (!now.asked) return Do::Nothing;
            if (now.where == Where::Menu) return from_play_ = false, go(At::Entering), Do::EnterOptions;
            if (now.where == Where::Play && !now.scene) return from_play_ = true, go(At::Entering), Do::PressPlus;
            return go(At::Over), Do::Show;
        case At::Entering:
            if (now.where == Where::Options) return go(At::Page), Do::Show;
            if (now.where == Where::Menu) return Do::EnterOptions;
            if (time_ > kPatience) return go(At::Over), Do::Show;
            return now.where == Where::Play && tapping() ? Do::PressPlus : Do::Nothing;
        case At::Page:
            if (now.where != Where::Options) return go(At::Closed), Do::Gone;
            if (!now.page_shown) return go(At::Left), Do::Nothing;
            return now.asked ? Do::Hide : Do::Nothing;
        case At::Left:
            if (now.where != Where::Options) go(from_play_ ? At::Leaving : At::Closed);
            return Do::Nothing;
        case At::Leaving:
            if (now.where == Where::Play || time_ > kPatience) return go(At::Closed), Do::Nothing;
            return now.where == Where::Menu && tapping() ? Do::PressPlus : Do::Nothing;
        case At::Over:
            if (now.where == Where::Options) return go(At::Page), Do::Nothing;
            if (!now.page_shown) return go(At::Closed), Do::Nothing;
            return now.asked ? Do::Hide : Do::Nothing;
        }
        return Do::Nothing;
    }
    // Each step of ToOption's execute. No controller read for a second: the game's own window, never a menu that hangs.
    Hold step() {
        if (at_ == At::Left) return Hold::Leave;
        return ++steps_ > kStepsWithoutRead ? Hold::Game : Hold::Wait;
    }
    void leave_to_play() { from_play_ = true; }  // the item menu closes behind the page
    bool closed() const { return at_ == At::Closed; }
    bool over() const { return at_ == At::Over; }                                   // shown where there is no item menu
    bool holds_controller() const { return at_ != At::Closed && at_ != At::Left; }  // the game gets an idle one
    static constexpr int kStepsWithoutRead = 30;
    static constexpr float kPatience = 2.5f;

private:
    enum class At : uint8_t { Closed, Entering, Page, Left, Leaving, Over };
    At at_ = At::Closed;
    bool from_play_ = false;
    float time_ = 0;
    int steps_ = 0;
    void go(At to) { at_ = to, time_ = 0; }
    bool tapping() const { return time_ - 0.6f * float(int(time_ / 0.6f)) < 0.1f; }  // pressed for a moment, again if nothing came of it
};

}  // namespace game_settings_page
