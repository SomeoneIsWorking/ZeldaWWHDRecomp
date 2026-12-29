// A line on a rounded plate, as the game draws ZL and ZR, in the game's menu font: the button at the item page's arrow
// and "Hold X to skip" (game thread, through the HUD layer).
#pragma once
#include <atomic>
#include <cstdint>
#include <string>

#include "game_look.h"

namespace game_prompt {

// the screen the window shows: the GamePad's picture alone, or the TV's
uint32_t window_screen();

class Prompt {
public:
    Prompt(const std::string& owner, const std::string& tag) : owner_(owner), look_(owner, tag) {}
    // around (x, y) of a 1280 x 720 page, moved in where it would leave the screen
    void show(Cpu* c, const std::string& text, float x, float y, float alpha, uint32_t screen);
    void drop();
    bool drawn() const { return drawn_.load(); }

private:
    std::string owner_;
    game_look::Look look_;
    uint32_t screen_ = 0;
    std::atomic<bool> drawn_{false};
};

}  // namespace game_prompt
