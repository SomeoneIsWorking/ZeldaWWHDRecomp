#include "game_prompt.h"

#include <algorithm>
#include <vector>

#include "gfx/display_modes.h"
#include "guest_hud.h"
#include "mods.h"
#include "story_notebook_game.h"
#include "story_notebook_page.h"  // fit_to_screen

namespace game_prompt {
using guestmods::hud::Command;

uint32_t window_screen() { return mods::one_screen_off_tv() || gfx::g_mode == gfx::kDrcGamePad ? 1 : 0; }

void Prompt::drop() {
    if (drawn_.exchange(false)) guestmods::hud::store().drop(owner_);
}

void Prompt::show(Cpu* c, const std::string& line, float at_x, float y, float alpha, uint32_t screen) {
    constexpr float kHeight = 34.0f, kText = 24.0f, kRadius = kHeight / 2, kEdge = 12.0f;
    look_.ui = &story_notebook::game_ui();
    look_.load_glyphs(c, {line});
    const float width = look_.measure(line, kText), w = std::max(kHeight * 1.5f, width + kHeight * 0.8f);
    const float x = std::clamp(at_x - w / 2, kEdge, 1280.0f - kEdge - w);
    const auto faded = [alpha](uint32_t rgba) { return (rgba & ~0xFFu) | uint32_t(float(rgba & 0xFF) * alpha + 0.5f); };
    std::vector<Command> cmds;
    const auto plate = [&](float grow, uint32_t rgba) {
        Command m;
        m.kind = Command::Rect, m.rgba = faded(rgba);
        m.x = x + kRadius, m.y = y - kRadius - grow, m.w = w - 2 * kRadius, m.h = kHeight + 2 * grow;
        cmds.push_back(m);
        m.kind = Command::Circle, m.w = m.h = 0, m.size = kRadius + grow;
        for (const float cx : {x + kRadius, x + w - kRadius}) {
            m.x = cx, m.y = y;
            cmds.push_back(m);
        }
    };
    plate(2.5f, 0xF4FFE4FF);
    plate(0.0f, 0x2B3A34FF);
    Command t;
    t.kind = Command::Text, t.text = line, t.size = kText, t.rgba = faded(0xFFFFFFFF);
    t.x = x + (w - width) / 2, t.y = y - kText / 2;
    cmds.push_back(t);
    auto& store = guestmods::hud::store();
    if (screen_ != screen) {
        drop();
        screen_ = screen;
    }
    const guestmods::hud::Handle list = store.begin(owner_, screen);
    if (!list) {
        return;
    }
    std::vector<guestmods::hud::Handle> images;
    cmds = look_.render(std::move(cmds), images, screen);
    story_notebook::fit_to_screen(cmds, screen);
    look_.append(list, cmds, images);
    store.commit(owner_, list);
    drawn_ = true;
}

}  // namespace game_prompt
