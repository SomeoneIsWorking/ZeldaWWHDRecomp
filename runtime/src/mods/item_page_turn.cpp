// The item page's turn button (item_page_turn.h). The two pages' state functions run once a logic step while their page is
// at rest: after the game's own work the press makes the call and the sound the game's arrow does. The prompt is drawn over
// the arrow through the HUD layer and goes when the page stops running (it slides, a window opens, the menu closes).
#include "item_page_turn.h"

#include <algorithm>
#include <string>
#include <vector>

#include "game_look.h"
#include "game_settings_page.h"
#include "guest_addr.h"
#include "guest_hud.h"
#include "input_map.h"
#include "mods.h"
#include "runtime.h"
#include "story_notebook.h"
#include "story_notebook_bag.h"
#include "story_notebook_game.h"
#include "story_notebook_page.h"  // menu_screen, fit_to_screen

extern "C" void f_0268F790_orig(Cpu* c);
extern "C" void f_02690AE4_orig(Cpu* c);

namespace item_page_turn {
namespace {
using guestmods::hud::Command;

const std::string kOwner = "port:item-page-turn";
const uint32_t kSetSelectionMode = GC(0x0268EC54);  // hdMenuMain_c::setSelectionMode(page)
constexpr uint32_t kSelectionMode = 0x50, kChildren = 0x48;
constexpr uint32_t kArrow[] = {0x11, 0x28};  // the pages' arrows in hdParts_c::mChildren {count, data}
constexpr uint32_t kPaneParent = 0xC, kPaneTranslate = 0x1C, kPaneScale = 0x34, kPaneGlobalAlpha = 0x46;
constexpr float kPromptBelow = 62.0f, kPromptHeight = 34.0f;  // from the arrow's centre, in the menu's 1280 x 720

Presses g_presses;
std::atomic<uint64_t> g_drawn_step{0};
std::atomic<bool> g_drawn{false};
game_look::Look g_look(kOwner, "item-page");

void drop() {
    if (g_drawn.exchange(false)) guestmods::hud::store().drop(kOwner);
}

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

uint32_t faded(uint32_t rgba, float alpha) { return (rgba & ~0xFFu) | uint32_t(float(rgba & 0xFF) * alpha + 0.5f); }

void draw(Cpu* c, uint32_t menu, uint32_t page) {
    const story_notebook::IconPlace at = arrow_place(menu, page);
    if (!at.shown || game_settings_page::page_open() || story_notebook::page_open()) return drop();
    g_look.ui = &story_notebook::game_ui();
    const std::string name = input_map::button_name(page == 0 ? input_map::kZR : input_map::kZL);
    g_look.load_glyphs(c, {name});
    const float h = kPromptHeight, r = h / 2, y = at.y + kPromptBelow, text = 24.0f;
    const float w = std::max(h * 1.5f, g_look.measure(name, text) + h * 0.8f);
    const float x = std::clamp(at.x - w / 2, 12.0f, 1268.0f - w);
    std::vector<Command> cmds;
    const auto plate = [&](float grow, uint32_t rgba) {  // a rounded plate, as the game draws ZL and ZR
        Command m;
        m.kind = Command::Rect, m.rgba = faded(rgba, at.alpha);
        m.x = x + r, m.y = y - r - grow, m.w = w - 2 * r, m.h = h + 2 * grow;
        cmds.push_back(m);
        m.kind = Command::Circle, m.w = m.h = 0, m.size = r + grow;
        for (const float cx : {x + r, x + w - r}) m.x = cx, m.y = y, cmds.push_back(m);
    };
    plate(2.5f, 0xF4FFE4FF), plate(0.0f, 0x2B3A34FF);
    Command t;
    t.kind = Command::Text, t.text = name, t.size = text, t.rgba = faded(0xFFFFFFFF, at.alpha);
    t.x = x + (w - g_look.measure(name, text)) / 2, t.y = y - text / 2;
    cmds.push_back(t);
    const uint32_t screen = story_notebook::menu_screen(input::pro_controller());
    auto& store = guestmods::hud::store();
    static uint32_t last_screen = screen;
    if (last_screen != screen) store.drop(kOwner), last_screen = screen;
    const guestmods::hud::Handle list = store.begin(kOwner, screen);
    if (!list) return;
    std::vector<guestmods::hud::Handle> images;
    cmds = g_look.render(std::move(cmds), images, screen);
    story_notebook::fit_to_screen(cmds, screen);
    g_look.append(list, cmds, images);
    store.commit(kOwner, list);
    if (!g_drawn.exchange(true)) LOG("[item-page] %s at the arrow of page %u (%.0f, %.0f)", name.c_str(), page + 1, at.x, at.y);
}

void step(Cpu* c, uint32_t menu, uint32_t page, void (*original)(Cpu*)) {
    original(c);
    const uint64_t now = mods::step();
    const bool pressed = g_presses.take(button(page), now);
    if (ld32(menu + kSelectionMode) != page) return drop();  // the game's own arrow or a touch turned it in this step
    if (!pressed) {
        g_drawn_step.store(now);
        return draw(c, menu, page);
    }
    Cpu call = *c;
    guest_call(&call, kSetSelectionMode, {menu, 1 - page});
    if (const auto& ui = story_notebook::game_ui(); ui.sound) ui.sound(c, "SE_MENU_TAB_SWITCH");
    LOG("[item-page] turned to page %u", 2 - page);
    drop();
}
}  // namespace

void read(uint32_t held) {
    g_presses.read(held);
    if (g_drawn.load() && mods::step() > g_drawn_step.load() + 1) drop();
}

}  // namespace item_page_turn

extern "C" void hook_0268F790(Cpu* c) { item_page_turn::step(c, c->r[3], 0, f_0268F790_orig); }
extern "C" void hook_02690AE4(Cpu* c) { item_page_turn::step(c, c->r[3], 1, f_02690AE4_orig); }
