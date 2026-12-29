// The options page's driver (game_settings_page.h is the page, game_settings_route.h the way in and out).
//
// The item menu's Options button: hdIngameUi_c's state machine goes to ToOption, whose execute (0270EBA0) opens the
// game's Options window and goes on to the Option state. The hook keeps it in ToOption while the page is up, then goes on
// to Option without a window, which ends at once and gives the menu back as after the game's own window.
//
// VPADRead (hle/system_stubs.cpp) hands every GamePad read to pad(), KPADReadEx the Pro Controller's to mute(). While the
// page has the controller the game gets an idle one, and buttons held when it closes reach the game after their release.
// The page is drawn on the screen with the item menu (the GamePad, or the TV with the Pro Controller) through the HUD
// layer, with the game's menu font and the Options window's own pictures, read from the player's game files and never stored.
#include "game_settings_page.h"
#include "game_settings_route.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>

#include "game_settings.h"
#include "game_settings_text.h"
#include "player_menu.h"
#include "console_language.h"
#include "game_layouts.h"
#include "game_look.h"
#include "game_prompt.h"
#include "guest_hud.h"
#include "options_art.h"
#include "story_notebook_game.h"
#include "story_notebook.h"
#include "story_notebook_page.h"  // menu_screen, fit_to_screen
#include "guest_addr.h"
#include "input.h"
#include "runtime.h"
#include "screenshot.h"
#include "mods/mods.h"
#include "overlay/hostui.h"
#include "tv_pointer.h"
#include "fixed_seed.h"
#include "gfx/renderer.h"

namespace game_settings_page {
namespace {

namespace font = story_notebook::font;
namespace style = story_notebook::style;
using guestmods::hud::Handle;

const std::string kOwner = "port:game-settings";
Handle sheet_handle(const std::string& text);  // a page's sheet picture (set_sheet)
const uint32_t kIngameUi = GD(0x101F8344);        // sIngameUi (hdIngameUi_c*)
const uint32_t kStatePlay = GD(0x1049EC00), kStateMenu = GD(0x1049ECB0), kStateToOption = GD(0x1049ED60), kStateOption = GD(0x1049ED8C);
const uint32_t kPlay = GD(0x1046F0B0);            // g_dComIfG_gameInfo.play
constexpr uint32_t kUiMachine = 0x10, kUiPendingState = 0x14, kUiCurrentState = 0x18, kUiItemScreen = 0x17C;
constexpr uint32_t kMenuWindowMode = 0x54, kPlayEventRun = 0x5292;
const uint32_t kSaveActive = GD(0x101F8351);      // set while the UI's save or options window is up
const uint32_t kEventMgr = GD(0x101F4FF0);        // sEventMgr: the menu's focus

bool trace() {
    static const bool on = getenv("WWHD_GAME_SETTINGS_TRACE") != nullptr;
    return on;
}
bool object(uint32_t p, uint32_t size) { return (p & 3) == 0 && p >= mem::kMem2Start && p <= mem::kMem2End - size; }

struct Menu {
    uint32_t ui = 0;
    Route::Where where = Route::Where::Other;
};
Menu read_menu() {
    Menu m;
    m.ui = ld32(kIngameUi);
    if (!object(m.ui, 0x24C)) return {};
    const uint32_t current = ld32(m.ui + kUiCurrentState);
    const uint32_t state = object(current, 12) ? ld32(current + 8) : ld32(m.ui + kUiPendingState);
    if (state == kStatePlay) m.where = Route::Where::Play;
    if (state == kStateToOption) m.where = Route::Where::Options;
    if (state == kStateMenu) {  // standing still, with no bag window
        const uint32_t items = ld32(m.ui + kUiItemScreen), window = object(items, 0x97) ? ld32(items + kMenuWindowMode) : 0;
        if (window >= 3 && ld8(items + 0x95) && !ld8(items + 0x96)) m.where = Route::Where::Menu;
    }
    return m;
}

// ---- the look: the game's fonts and menu art (game_look.h, shared with the story notebook) ----
game_look::Look g_look(kOwner, "game-settings");
float game_measure(const std::string& text, float size) { return g_look.measure(text, size); }

// The Options window's pictures (options_art.h), from the game's own layout archives (game_layouts.h)
options_art::Art g_art;
bool g_art_read = false;
bool read_art(options_art::Art& art, std::string& why) {
    const struct { const char* spec; game_glyph::Bitmap& out; } pictures[] = {
        {"SequenceOption_00/WaveWindowLT_00^t", art.corner}, {"SequenceOption_00/WaveWindowL_00^t", art.side},
        {"SequenceOption_00/WaveWindowT_00^t", art.top}, {"SequenceOption_00/WaveWindowShLT_00^t", art.shade_corner},
        {"SequenceOption_00/WaveWindowShL_00^t", art.shade_side}, {"SequenceOption_00/WaveWindowShT_00^t", art.shade_top},
        {"SequenceOption_00/PaperPattern_00^t", art.paper}, {"SequenceOption_00/NotchedWindowLT_00^t", art.ribbon[0]},
        {"SequenceOption_00/NotchedWindowRT_00^t", art.ribbon[1]}, {"SequenceOption_00/NotchedWindowLB_00^t", art.ribbon[2]},
        {"SequenceOption_00/NotchedWindowL_00^t", art.ribbon[3]}, {"SequenceOption_00/NotchedWindowR_00^t", art.ribbon[4]},
        {"SequenceOption_00/NotchedWindowT_00^t", art.ribbon[5]}, {"SequenceOption_00/NotchedWindowB_00^t", art.ribbon[6]},
        {"SequenceOption_00/MapLink_00^t", art.mark}, {"SequenceOption_00/OptionArrow_00^s", art.arrow},
        {"BtnOption_00/OlvSetBtnShadow_00^t", art.rim}, {"BtnOption_00/OlvSetBtnBase_00^t", art.plate},
        {"BtnOption_00/OlvSetBtnDot_00^t", art.cloth}, {"BtnOption_00/OlvSetBtnSpec_00^t", art.gloss},
        {"BtnMenuArrow_00/ArrowBase_00^t", art.scroll}, {"BtnMenuArrow_00/ArrowShadow_00^t", art.scroll_shadow},
        {"BtnMenuArrow_00/ArrowSpec_00^t", art.scroll_gloss}};
    for (const auto& p : pictures) {
        game_layouts::Image image;
        if (!game_layouts::texture(p.spec, image, why)) return why = std::string(p.spec) + ": " + why, false;
        p.out.width = int(image.width), p.out.height = int(image.height), p.out.rgba = std::move(image.rgba);
    }
    return art.complete();
}
// The composed boxes, by "op:<name>@<w>x<h>", kept with their handles in the store
struct Box {
    std::shared_ptr<const guestmods::hud::Image> image;
    Handle handle = 0;
    uint64_t generation = 0;
};
std::map<std::string, Box> g_boxes;
Handle store_image(const guestmods::hud::Image& img) {
    return guestmods::hud::store().create_image(kOwner, img.width, img.height, img.width * 4, img.rgba.data(), img.rgba.size());
}
Handle box_handle(const std::string& key) {
    int w = 0, h = 0;
    style::box_size(key, w, h);
    Box& box = g_boxes[key];
    if (!box.image) box.image = options_art::compose(g_art, style::box_name(key), w, h);
    if (!box.image) return 0;
    const uint64_t generation = guestmods::hud::store().state_generation();
    if (!box.handle || box.generation != generation) box.handle = store_image(*box.image), box.generation = generation;
    return box.handle;
}
Handle picture_handle(const std::string& text) { return text.starts_with("op:") ? box_handle(text) : sheet_handle(text); }

bool g_art_tried = false;  // since the page opened
void load_art(const Menu& m) {
    const auto& ui = story_notebook::game_ui();
    g_look.ui = &ui, g_look.trace = trace, g_look.picture_handle = picture_handle;
    static uint32_t tried = 0;  // (one try for each in-game UI: the game builds a new one now and then)
    if (!g_look.art_ok && ui.art && object(m.ui, 0x24C) && m.ui != tried) {  // the item menu's art: the pages opened from a row, and the stand-ins
        tried = m.ui;
        std::string why;
        g_look.art_ok = ui.art(ld32(m.ui + kUiItemScreen), g_look.art, why);
        if (g_look.art_ok) style::trim_plates(g_look.art);
        LOG("[game-settings] menu art %s%s%s", g_look.art_ok ? "read" : "not read", why.empty() ? "" : ": ", why.c_str());
    }
    if (g_art_read || g_art_tried) return;
    g_art_tried = true;
    options_art::Art art;
    std::string why;
    g_art_read = read_art(art, why);
    if (g_art_read) g_art = std::move(art);
    LOG("[game-settings] the Options window's pictures %s%s", g_art_read ? "read" : "not read: ", why.c_str());
}
// without the Options window's pictures: the item menu's boxes, or plain ones
void stand_in(std::vector<Command>& cmds) {
    std::erase_if(cmds, [](Command& c) {
        if (c.kind != Command::Picture || !c.text.starts_with("op:")) return false;
        const std::string other = options_art::stand_in(style::box_name(c.text));
        if (!other.empty()) c.text = other + c.text.substr(c.text.find('@'));
        return other.empty();
    });
}

// The game's A / B guides at the top right, hidden while the page shows its own and given back as they were.
struct Hidden { uint32_t pane = 0; bool was = false; std::string name; };
std::vector<Hidden> g_hidden;
constexpr uint32_t kUiCommandGuides[] = {0x188, 0x18C};  // sIngameUi: GamePad, TV
void give_guides_back() {
    for (const Hidden& h : g_hidden)  // (only a pane that is still there: a stage change frees the screens)
        if (game_look::pane_name(h.pane) == h.name) game_look::set_visible(h.pane, h.was);
    g_hidden.clear();
}
void hide_guides(const Menu& m) {
    if (g_hidden.empty() && object(m.ui, 0x24C))
        for (const uint32_t o : kUiCommandGuides)
            if (const uint32_t pane = game_look::layout_root(ld32(m.ui + o))) g_hidden.push_back({pane, game_look::visible(pane), game_look::pane_name(pane)});
    for (const Hidden& h : g_hidden)  // (every read: the game may show them again)
        if (game_look::pane_name(h.pane) == h.name) game_look::set_visible(h.pane, false);
}

Route g_route;
// The screen the page is on: the item menu's; over anything else the TV, unless only the GamePad's picture is shown
uint32_t page_screen() {
    if (!g_route.over()) return story_notebook::menu_screen(input::pro_controller());
    return game_prompt::window_screen();
}

void publish(std::vector<Command> cmds, Cpu* c) {
    auto& store = guestmods::hud::store();
    if (cmds.empty()) {
        store.drop(kOwner);
        return;
    }
    if (!g_art_read) stand_in(cmds);
    g_look.load_glyphs(c, font::texts_of(cmds));
    const uint32_t screen = page_screen();
    const Handle list = store.begin(kOwner, screen);
    if (!list) return;
    std::vector<Handle> images;
    cmds = g_look.render(std::move(cmds), images, screen);
    story_notebook::fit_to_screen(cmds, screen);
    g_look.append(list, cmds, images);
    store.commit(kOwner, list);
}

const char* sound_label(Sound s) {
    switch (s) {
    case Sound::Cursor: return "SE_MENU_CURSOR";
    case Sound::Change: return "SE_MENU_OPTION_SWITCH";
    case Sound::Decide: return "SE_MENU_DECIDE_S";
    case Sound::Cancel: case Sound::Blocked: return "SE_MENU_CANCEL";
    case Sound::Tab: return "SE_MENU_TAB_SWITCH";
    case Sound::Open: return "SE_MENU_OPTION_IN";
    case Sound::Close: return "SE_MENU_OPTION_OUT";
    case Sound::None: break;
    }
    return nullptr;
}
void play(Cpu* c, Sound s) {
    const char* label = sound_label(s);
    const auto& ui = story_notebook::game_ui();
    if (!label || !c || !ui.sound || ld8(kPlay + kPlayEventRun)) return;
    if (trace()) LOG("[game-settings] sound %s", label);
    ui.sound(c, label);
}

Page g_page;
player_menu::Path g_path;  // the player's menu: the page shown and the way back
std::atomic<bool> g_has_controller{false};
std::atomic<uint32_t> g_swallow{0};       // held when the page closed: the game's after their release
std::atomic<bool> g_press_plus{false};    // the route's + for the game
std::atomic<bool> g_asked{false}, g_close{false}, g_on_tv{false};
std::mutex g_then_mu;
std::function<void()> g_then;             // close_menu_then

float frame_seconds() {
    using clock = std::chrono::steady_clock;
    static clock::time_point last{};
    const clock::time_point now = clock::now();
    const float dt = last == clock::time_point{} ? 0.0f : std::chrono::duration<float>(now - last).count();
    last = now;
    return std::min(dt, 0.1f);
}

uint32_t language() { return console_language(); }
std::string tr(const std::string& english) { return game_settings_text::tr(english, language()); }

std::vector<Row> rows_of(const std::string& tab) {
    std::vector<Row> rows;
    for (const game_settings::Item* it : game_settings::items(tab)) {
        if (it->shown && !it->shown()) continue;
        Row r;
        const std::string value = game_settings::value_text(*it);
        const bool port = it->owner == "port";  // (mods' texts are shown as their manifests write them)
        r.id = it->id, r.label = port ? tr(it->label) : it->label, r.help = it->hint ? it->hint() : port ? tr(it->help) : it->help;
        if (it->next_start) r.help += " " + tr("(applies at the next start)");
        r.number = it->kind == game_settings::Kind::Number, r.toggle = it->kind == game_settings::Kind::Toggle;
        r.choice = it->kind == game_settings::Kind::Choice, r.action = it->kind == game_settings::Kind::Action;
        r.submenu = !player_menu::target(it->id).empty();
        r.value = r.action || (!port && r.choice) ? value : tr(value);  // (a value with no translation stays as it is)
        r.enabled = !it->enabled || it->enabled();
        rows.push_back(std::move(r));
    }
    return rows;
}

// Test aid WWHD_TEST_GAME_SETTINGS_SHOTS=1: a screenshot (screenshot.h; the GamePad picture too with
// WWHD_SCREENSHOT_GAMEPAD=1) a few reads after the page opens and after each change
void shot_after(int reads) {
    static const bool on = getenv("WWHD_TEST_GAME_SETTINGS_SHOTS") && *getenv("WWHD_TEST_GAME_SETTINGS_SHOTS");
    static int countdown = -1;
    if (!on) return;
    if (reads > 0) { countdown = reads; return; }
    if (countdown > 0 && --countdown == 0) {
        screenshot::request();
        LOG("[game-settings] test screenshot requested");
    }
}

// Test aid WWHD_TEST_TV_POINTER=4000-4006:0.05:0.5,... holds the TV pointer down at (x, y) (0..1 of a 16:9
// TV picture) during those (scripted) TV frames, as a click there would while the page wants it
bool test_tv_pointer(tv_pointer::State& s) {
    struct Hold { uint64_t from, to; float x, y; };
    static const std::vector<Hold> holds = [] {
        std::vector<Hold> v;
        const char* e = getenv("WWHD_TEST_TV_POINTER");
        unsigned long long a, b;
        float x, y;
        int n;
        while (e && sscanf(e, "%llu-%llu:%f:%f%n", &a, &b, &x, &y, &n) == 4) {
            v.push_back({a, b, x, y});
            e += n;
            if (*e != ',') break;
            e++;
        }
        return v;
    }();
    if (holds.empty()) return false;
    const uint64_t f = fixed_seed::script_frame(render::frame_count());
    s = {};
    for (const Hold& h : holds)
        if (f >= h.from && f < h.to) s.down = true, s.x = h.x, s.y = h.y;
    return true;
}

// the pages opened from rows (register_detail / open_detail) and the one shown now (game thread)
std::mutex g_detail_mu;
std::map<std::string, std::function<std::unique_ptr<Detail>()>> g_detail_makers;
std::string g_detail_wanted;
std::unique_ptr<Detail> g_detail;

// the sheets (set_sheet): their images, and the handles made of them in the store (game thread)
struct Sheet {
    std::shared_ptr<const guestmods::hud::Image> image, made;
    Handle handle = 0;
    uint64_t generation = 0;
};
std::map<std::string, Sheet> g_sheets;  // (g_detail_mu)
Handle sheet_handle(const std::string& text) {
    if (text.rfind("gs:sheet:", 0) != 0) return 0;
    auto& store = guestmods::hud::store();
    std::lock_guard lock(g_detail_mu);
    auto it = g_sheets.find(text.substr(9));
    if (it == g_sheets.end() || !it->second.image) return 0;
    Sheet& sh = it->second;
    const uint64_t generation = store.state_generation();
    if (sh.made != sh.image || sh.generation != generation || !sh.handle) {
        if (sh.handle && sh.generation == generation) store.release(kOwner, sh.handle);
        const auto& img = *sh.image;
        sh.handle = store_image(img);
        sh.made = sh.image, sh.generation = generation;
    }
    return sh.handle;
}

}  // namespace

void set_sheet(const std::string& name, std::shared_ptr<const guestmods::hud::Image> image) {
    std::lock_guard lock(g_detail_mu);
    g_sheets[name].image = std::move(image);
}

void register_detail(const std::string& id, std::function<std::unique_ptr<Detail>()> make) {
    std::lock_guard lock(g_detail_mu);
    g_detail_makers[id] = std::move(make);
}
void open_detail(const std::string& id) {
    std::lock_guard lock(g_detail_mu);
    g_detail_wanted = id;
}

bool page_open() { return g_has_controller.load(std::memory_order_relaxed); }
bool item_menu_open() { return read_menu().where == Route::Where::Menu; }
bool on_tv() { return g_on_tv.load(std::memory_order_relaxed); }
void toggle() { g_asked.store(true, std::memory_order_relaxed); }
void close() { g_close.store(true, std::memory_order_relaxed); }
void close_menu_then(std::function<void()> then) {
    std::lock_guard lock(g_then_mu);
    g_then = std::move(then);
}

// The Pro Controller's reads are muted on the strength of the last GamePad read, which drives the page. Should those
// stop, the game is not left without input (issue #336): after this many reads without one, the mute lets go.
constexpr uint32_t kReadsWithoutPad = 90;
std::atomic<uint32_t> g_reads_without_pad{0};

void mute(input::PadState& p) {
    if (g_has_controller.load(std::memory_order_relaxed) && g_reads_without_pad.fetch_add(1, std::memory_order_relaxed) < kReadsWithoutPad) {
        p = input::PadState{};
        if (g_press_plus.load(std::memory_order_relaxed)) p.buttons = kPadPlus;
        return;
    }
    p.buttons &= ~g_swallow.load(std::memory_order_relaxed);
}

namespace {

// hdIngameUi_c's move to another state (0270EBA0 and menuExecute make the same calls)
void change_state(Cpu* c, uint32_t ui, uint32_t state) {
    Cpu call = *c;
    guest_call(&call, GC(0x020063C0), {ui + kUiMachine, state});
}

void open_page(Cpu* c) {
    g_path.reset();
    g_page.select(0), g_page.show();
    g_art_tried = false;
    // test aids: the page to open on (WWHD_TEST_SETTINGS_PAGE=menu.faster) and a row's own page to open with it
    if (const char* page = getenv("WWHD_TEST_SETTINGS_PAGE"); page && *page) g_path.open(page, 0);
    if (const char* id = getenv("WWHD_TEST_SETTINGS_DETAIL"); id && *id) open_detail(id);
    play(c, Sound::Open);
    shot_after(20);
    LOG("[game-settings] page opened%s", g_route.over() ? " over the picture" : "");
}

void open_wanted_detail(Cpu* c) {  // (the row's set() ran on the main thread)
    std::function<std::unique_ptr<Detail>()> make;
    {
        std::lock_guard lock(g_detail_mu);
        if (g_detail_wanted.empty()) return;
        if (auto it = g_detail_makers.find(g_detail_wanted); it != g_detail_makers.end()) make = it->second;
        g_detail_wanted.clear();
    }
    if (make) g_detail = make();
    if (!g_detail) return;
    play(c, Sound::Open);
    shot_after(10);
    LOG("[game-settings] a row's page opened");
}

// one read of the open page: its input, then the change it asks for
void page_input(const Input& in, Cpu* c) {
    if (g_detail) {  // a row's own page has the controller until B closes it
        const Action act = g_detail->input(in);
        g_detail->tick(in.dt);
        play(c, act.sound);
        if (act.closed) g_detail.reset(), g_page.hold_buttons();  // (the B that closed it does not close this one too)
        if (act.closed || !act.id.empty()) shot_after(10);
        return;
    }
    const Action act = g_page.input(in, rows_of(g_path.page()));
    play(c, act.sound);
    if (act.closed) g_swallow.store(in.buttons, std::memory_order_relaxed);
    if (const std::string page = player_menu::target(act.id); !page.empty() || act.back) {
        int row = 0;
        if (act.back) row = g_path.back();
        else g_path.open(page, g_page.selected());
        g_page.select(row);
        shot_after(10);
        LOG("[game-settings] page %s", g_path.page().c_str());
        return;
    }
    if (act.id.empty()) return;
    if (const game_settings::Item* it = game_settings::find(act.id)) {
        LOG("[game-settings] %s -> %g", act.id.c_str(), double(game_settings::apply(*it, act.direction)));
        shot_after(10);
    }
}

std::vector<Command> draw_page() {
    if (g_detail) return g_detail->draw(g_page.measure);
    const std::vector<Row> rows = rows_of(g_path.page());
    const bool submenu = size_t(g_page.selected()) < rows.size() && rows[size_t(g_page.selected())].submenu;
    g_page.nested = g_path.nested();
    g_page.texts = {tr(player_menu::title(g_path.page())), tr(submenu ? "Open" : "Change"), tr(g_page.nested ? "Back" : "Close")};
    return g_page.draw(rows);
}

}  // namespace

void pad(input::PadState& p, Cpu* c) {
    game_settings::register_builtin();
    const float dt = frame_seconds();
    shot_after(0);
    g_reads_without_pad.store(0, std::memory_order_relaxed);
    const Menu m = read_menu();
    const uint32_t held = p.buttons;
    std::function<void()> then;
    {
        std::lock_guard lock(g_then_mu);
        if (g_then && g_route.closed()) then = std::move(g_then), g_then = nullptr;
        else if (g_then) g_route.leave_to_play(), g_close.store(true, std::memory_order_relaxed);
    }
    if (then) hostui::post(std::move(then));
    if (g_close.exchange(false, std::memory_order_relaxed) && g_page.open()) g_page.hide(), play(c, Sound::Close);

    const bool other_page = story_notebook::page_open();
    const bool asked = g_asked.exchange(false, std::memory_order_relaxed) && !other_page;
    // test aid: WWHD_TEST_SETTINGS_PAGE opens the options by itself once Link can be played
    static bool opens_itself = getenv("WWHD_TEST_SETTINGS_PAGE") != nullptr;
    if (opens_itself && m.where == Route::Where::Play && !ld8(kPlay + kPlayEventRun)) opens_itself = false, toggle();
    const Route::Do step = g_route.update({m.where, ld8(kPlay + kPlayEventRun) != 0, g_page.shown(), asked, dt});
    g_press_plus.store(step == Route::Do::PressPlus, std::memory_order_relaxed);
    switch (step) {
    case Route::Do::Show: open_page(c); break;
    case Route::Do::Hide: g_page.hide(), play(c, Sound::Close); break;
    case Route::Do::Gone:  // (a state load, a scene: its screens may be gone, nothing is written back)
        g_page.gone(), g_hidden.clear();
        LOG("[game-settings] page closed: the menu is gone");
        break;
    case Route::Do::EnterOptions: {  // as the item menu does for its Options button: the focus cleared, then ToOption
        Cpu call = *c;
        guest_call(&call, GC(0x02615154), {ld32(kEventMgr), 0});
        change_state(c, m.ui, kStateToOption);
        break;
    }
    case Route::Do::PressPlus: case Route::Do::Nothing: break;
    }
    if (!g_page.open()) g_detail.reset();
    const bool shown = g_page.shown();
    const uint32_t screen = page_screen();
    g_on_tv.store(shown && screen == 0, std::memory_order_relaxed);
    tv_pointer::set_wanted(shown && screen == 0);
    if (shown) {
        load_art(m);
        // the buttons' pictures can change while the page is up
        if (story_notebook::game_ui().prompts) g_look.prompts = story_notebook::game_ui().prompts();
        g_page.measure = g_look.font_ready() ? game_measure : nullptr;
        Input in;
        in.buttons = p.buttons, in.lx = p.lx, in.ly = p.ly, in.touch = p.touch, in.dt = dt;
        in.x = p.tx * 1280.0f, in.y = p.ty * 720.0f;  // the GamePad picture as the page's 1280 x 720
        if (screen == 0) {  // the mouse or a finger on the TV picture
            tv_pointer::State s = tv_pointer::read();
            test_tv_pointer(s);
            in.touch = s.down;
            tv_pointer::to_page(s, in.x, in.y);
        }
        if (g_page.open()) open_wanted_detail(c), page_input(in, c);
        g_page.tick(dt);
        hide_guides(m);
        publish(draw_page(), c);
    } else {
        if (!g_hidden.empty()) give_guides_back();
        publish({}, c);
    }
    const bool holds = g_route.holds_controller();
    g_has_controller.store(holds, std::memory_order_relaxed);
    if (holds) {
        p = input::PadState{};
        if (g_press_plus.load(std::memory_order_relaxed) && !input::pro_controller()) p.buttons = kPadPlus;
        g_swallow.store(held, std::memory_order_relaxed);
    } else {
        const uint32_t still = g_swallow.load(std::memory_order_relaxed) & held;
        g_swallow.store(still, std::memory_order_relaxed);
        p.buttons &= ~still;
    }
}

}  // namespace game_settings_page

extern "C" void f_0270EBA0_orig(Cpu* c);
// hdIngameUi_c::toOptionExecute: the page in place of the game's Options window
extern "C" void hook_0270EBA0(Cpu* c) {
    using namespace game_settings_page;
    const uint32_t ui = c->r[3];
    switch (g_route.step()) {
    case Route::Hold::Wait: st8(kSaveActive, 1); return;
    case Route::Hold::Leave: change_state(c, ui, kStateOption); return;
    case Route::Hold::Game: break;
    }
    LOG("[game-settings] no controller reads: the game's own Options window");
    f_0270EBA0_orig(c);
}
