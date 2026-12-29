// The item page's turn button (item_page_turn.h). The two pages' state functions run once a logic step while their page is
// at rest: after the game's own work the press makes the call and the sound the game's arrow does. The prompt is drawn over
// the arrow through the HUD layer and goes when the page stops running (it slides, a window opens, the menu closes).
#include "item_page_turn.h"

#include <atomic>
#include <string>
#include <vector>

#include "game_look.h"
#include "game_prompt.h"
#include "game_settings_page.h"
#include "guest_addr.h"
#include "input_map.h"
#include "mods.h"
#include "runtime.h"
#include "story_notebook.h"
#include "story_notebook_bag.h"
#include "story_notebook_game.h"
#include "story_notebook_page.h"  // menu_screen

extern "C" void f_0268F790_orig(Cpu* c);
extern "C" void f_02690AE4_orig(Cpu* c);

namespace item_page_turn {
namespace {
const uint32_t kSetSelectionMode = GC(0x0268EC54);  // hdMenuMain_c::setSelectionMode(page)
constexpr uint32_t kSelectionMode = 0x50, kChildren = 0x48;
constexpr uint32_t kArrow[] = {0x11, 0x28};  // the pages' arrows in hdParts_c::mChildren {count, data}
constexpr uint32_t kPaneParent = 0xC, kPaneTranslate = 0x1C, kPaneScale = 0x34, kPaneGlobalAlpha = 0x46;
constexpr float kPromptBelow = 62.0f;  // from the arrow's centre, in the menu's 1280 x 720

Presses g_presses;
std::atomic<uint64_t> g_drawn_step{0};
game_prompt::Prompt g_prompt("port:item-page-turn", "item-page");

story_notebook::IconPlace arrow_place(uint32_t menu, uint32_t page) {
    const uint32_t count = ld32(menu + kChildren), data = ld32(menu + kChildren + 4);
    const uint32_t child = data && kArrow[page] < count ? ld32(data + 4 * kArrow[page]) : 0;
    const uint32_t root = child ? game_look::layout_root(child) : 0;
    std::vector<story_notebook::PaneNode> chain;
    for (uint32_t pane = root; game_look::guest_pointer(pane) && chain.size() < 32; pane = ld32(pane + kPaneParent))
        chain.push_back({u32_as_f32(ld32(pane + kPaneTranslate)), u32_as_f32(ld32(pane + kPaneTranslate + 4)),
                         u32_as_f32(ld32(pane + kPaneScale)), u32_as_f32(ld32(pane + kPaneScale + 4)), game_look::visible(pane)});
    if (chain.empty() || !chain[0].visible) return {};
    return story_notebook::place_icon(chain, 1.0f, ld8(root + kPaneGlobalAlpha), 1280.0f, 720.0f);
}

void draw(Cpu* c, uint32_t menu, uint32_t page) {
    const story_notebook::IconPlace at = arrow_place(menu, page);
    if (!at.shown || story_notebook::page_open()) return g_prompt.drop();
    const std::string name = input_map::button_name(page == 0 ? input_map::kZR : input_map::kZL);
    if (!g_prompt.drawn()) LOG("[item-page] %s at the arrow of page %u (%.0f, %.0f)", name.c_str(), page + 1, at.x, at.y);
    g_prompt.show(c, name, at.x, at.y + kPromptBelow, at.alpha, story_notebook::menu_screen(input::pro_controller()));
}

void step(Cpu* c, uint32_t menu, uint32_t page, void (*original)(Cpu*)) {
    original(c);
    if (!game_settings_page::item_menu_open()) return g_prompt.drop();  // in play the GamePad shows the page too, and ZR is the shield
    const uint64_t now = mods::step();
    const bool pressed = g_presses.take(button(page), now);
    if (ld32(menu + kSelectionMode) != page) return g_prompt.drop();  // the game's own arrow or a touch turned it in this step
    if (!pressed) {
        g_drawn_step.store(now);
        return draw(c, menu, page);
    }
    Cpu call = *c;
    guest_call(&call, kSetSelectionMode, {menu, 1 - page});
    if (const auto& ui = story_notebook::game_ui(); ui.sound) ui.sound(c, "SE_MENU_TAB_SWITCH");
    LOG("[item-page] turned to page %u", 2 - page);
    g_prompt.drop();
}
}  // namespace

void read(uint32_t held) {
    g_presses.read(held);
    if (g_prompt.drawn() && mods::step() > g_drawn_step.load() + 1) g_prompt.drop();
}

}  // namespace item_page_turn

extern "C" void hook_0268F790(Cpu* c) { item_page_turn::step(c, c->r[3], 0, f_0268F790_orig); }
extern "C" void hook_02690AE4(Cpu* c) { item_page_turn::step(c, c->r[3], 1, f_02690AE4_orig); }
