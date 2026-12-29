// The options page (runtime/src/mods/game_settings_page.h): its buttons and lists, changes, touch, the way into it from
// the item menu and out again (game_settings_route.h), the player's pages (player_menu.h) and its words, without the game.
#include <cassert>
#include <cstdio>

#include "mods/game_settings_graphics.h"
#include "mods/game_settings_page.h"
#include "mods/game_settings_route.h"
#include "mods/game_settings_text.h"
#include "mods/options_art.h"
#include "mods/player_menu.h"
#include "player_settings.h"

using namespace game_settings_page;

namespace {
Input pad(uint32_t buttons, float dt = 1.0f / 30) {
    Input in;
    in.buttons = buttons, in.dt = dt;
    return in;
}
Input touch(bool down, float x, float y) {
    Input in;
    in.touch = down, in.x = x, in.y = y, in.dt = 1.0f / 30;
    return in;
}
// a press and its release
Action push(Page& p, const std::vector<Row>& rows, uint32_t button) {
    const Action act = p.input(pad(button), rows);
    p.input(pad(0), rows);
    return act;
}
Action tap(Page& p, const std::vector<Row>& rows, float x, float y) {
    p.input(touch(true, x, y), rows);
    return p.input(touch(false, x, y), rows);
}
Page shown(const std::vector<Row>& rows) {
    Page p;
    p.show();
    p.input(pad(0), rows);
    for (int i = 0; i < 10; i++) p.tick(1.0f / 30);
    return p;
}
std::vector<Row> button_rows(int count) {
    std::vector<Row> rows(static_cast<size_t>(count));
    for (int i = 0; i < count; i++) rows[size_t(i)].id = "open:" + std::to_string(i), rows[size_t(i)].label = "Page", rows[size_t(i)].action = rows[size_t(i)].submenu = true;
    return rows;
}
std::vector<Row> list_rows(int count) {
    std::vector<Row> rows(static_cast<size_t>(count));
    for (int i = 0; i < count; i++) rows[size_t(i)].id = std::to_string(i), rows[size_t(i)].label = "Row", rows[size_t(i)].value = "1", rows[size_t(i)].number = true;
    return rows;
}

// The first page: buttons in two columns; the cursor stops at the edges, A opens.
void buttons() {
    const std::vector<Row> rows = button_rows(8);
    assert(Page::buttons(rows) && !Page::buttons(list_rows(3)) && !Page::buttons({}) && !Page::buttons(button_rows(kMostButtons + 1)));
    Page p = shown(rows);
    assert(push(p, rows, kPadRight).sound == Sound::Cursor && p.selected() == 1);
    assert(push(p, rows, kPadRight).sound == Sound::None && p.selected() == 1);
    push(p, rows, kPadDown);
    assert(p.selected() == 3);
    push(p, rows, kPadLeft), push(p, rows, kPadDown), push(p, rows, kPadDown), push(p, rows, kPadDown);
    assert(p.selected() == 6);
    const Action a = push(p, rows, kPadA);
    assert(a.id == "open:6" && a.sound == Sound::Decide && !a.closed);
    assert(tap(p, rows, kButtonX[1], kButtonY).id == "open:1");
}
// A list: Left and Right step a value, A steps on, held buttons repeat and the list scrolls.
void list() {
    std::vector<Row> rows = list_rows(9);
    rows[1].enabled = false;
    rows[2].number = false, rows[2].action = true, rows[2].value.clear();
    Page p = shown(rows);
    Action a = push(p, rows, kPadRight);
    assert(a.id == "0" && a.direction == 1 && a.sound == Sound::Change);
    assert(push(p, rows, kPadLeft).direction == -1 && push(p, rows, kPadA).direction == 1);
    push(p, rows, kPadDown);
    a = push(p, rows, kPadA);
    assert(a.id.empty() && a.sound == Sound::Blocked);
    push(p, rows, kPadDown);
    assert(push(p, rows, kPadRight).id.empty());  // a button has no steps
    a = push(p, rows, kPadA);
    assert(a.id == "2" && a.direction == 0);
    int moved = 0;
    for (int i = 0; i < 30; i++) moved += p.input(pad(kPadDown), rows).sound == Sound::Cursor;
    assert(moved > 3 && p.selected() > 5);
    p.input(pad(0), rows);
    Input stick = pad(0);
    stick.ly = 1;
    const int before = p.selected();
    p.input(stick, rows);
    assert(p.selected() == before - 1);
}
// Touch: a value's halves step it, a tap on another row's label only selects it, a drag does nothing.
void touched() {
    const std::vector<Row> rows = list_rows(9);
    Page p = shown(rows);
    assert(tap(p, rows, kPlateX - 60, kRowY).direction == -1 && tap(p, rows, kPlateX + 60, kRowY).direction == 1);
    Action a = tap(p, rows, kLabelX - 100, kRowY + kRowPitch);
    assert(a.id.empty() && p.selected() == 1);
    a = tap(p, rows, kPlateX, kDownY);
    assert(a.id.empty() && p.selected() == 6);
    p.input(touch(true, kPlateX, kRowY), rows);
    p.input(touch(true, kPlateX, kRowY + 200), rows);
    a = p.input(touch(false, 0, 0), rows);
    assert(a.id.empty() && p.selected() == 6);
    assert(tap(p, rows, kPromptX, kPromptAY).direction == 1);
    assert(tap(p, rows, kPromptX, kPromptBY).closed && !p.open());
}
// B goes a page back and closes the first one, + closes any; a button held since before does nothing.
void leaving() {
    const std::vector<Row> rows = button_rows(4);
    Page p;
    p.show();
    assert(p.input(pad(kPadA), rows).id.empty() && p.input(pad(kPadA), rows).id.empty());
    p.input(pad(0), rows);
    p.nested = true;
    Action a = push(p, rows, kPadB);
    assert(a.back && !a.closed && p.open());
    a = push(p, rows, kPadPlus);
    assert(a.closed && !a.back && !p.open());
    p.nested = false;
    p.show(), p.input(pad(0), rows), p.tick(0.1f);
    a = push(p, rows, kPadB);
    assert(a.closed && !a.back);
    p.tick(1.0f / 30);
    assert(p.shown());
    p.gone();
    assert(!p.shown());
}

void player_pages() {
    assert(player_menu::target("open:menu.picture") == "menu.picture" && player_menu::target("menu.skip").empty());
    player_menu::Path path;
    assert(path.page() == player_menu::kFirst && !path.nested());
    path.open("menu.picture", 3);
    assert(path.page() == "menu.picture" && path.nested());
    assert(path.back() == 3 && path.page() == player_menu::kFirst && !path.nested());
    path.open("menu.picture", 3);
    path.reset();
    assert(path.page() == player_menu::kFirst && !path.nested());
    assert(player_menu::resolution_of(true, 1.5f) == 0);
    for (int i = 1; i < 5; i++) assert(player_menu::resolution_of(false, player_menu::kResolutions[i]) == i && player_menu::frame_rate_of(player_menu::kFrameRates[i]) == i);
    for (int i = 0; i < 3; i++) assert(player_menu::mouse_speed_of(player_menu::kMouseSpeeds[i]) == i);
    for (int i = 0; i < 3; i++) assert(player_menu::camera_speed_of(player_menu::kCameraSpeeds[i]) == i);
    using player_menu::door_choice, player_menu::speed_text;
    assert(speed_text(1) == "Original" && speed_text(1.25f) == "1.25x" && speed_text(1.5f) == "1.5x" && speed_text(2) == "2x");
    assert(door_choice(false, true, 4) == 0 && door_choice(true, true, 2) == 4);
    for (int times = 2; times <= 4; times++) assert(door_choice(true, false, float(times)) == times - 1);
    for (const player_menu::PageName& page : player_menu::kPages)
        for (uint32_t lang = 2; lang <= 5; lang++) assert(game_settings_text::table().count(page.title) && !game_settings_text::tr(page.title, lang).empty());
}

// A saved value of an option players no longer have: not in effect, kept in the file
void saved_settings() {
    player_settings::Values v = {{"resScale", "1.500000"}, {"dynResMin", "0.500000"}, {"vkPresentMode", "2"}, {"fxaa", "1"}, {"mod.sidle-speed.factor", "2"}};
    player_settings::carry_over(v);
    const player_settings::Values aside = player_settings::set_aside(v);
    assert(aside.size() == 2 && aside.at("vkPresentMode") == "2" && v.size() == 3 && v.at("resScale") == "0" && v.at("fxaa") == "1");
    player_settings::Values chosen = {{"resScale", "1.5"}};
    player_settings::carry_over(chosen);
    assert(chosen.at("resScale") == "1.5");
}

using Where = Route::Where;
using Do = Route::Do;
Do step(Route& r, Where where, bool shown = false, bool asked = false, bool scene = false, float dt = 1.0f / 30) {
    Route::Now now;
    now.where = where, now.page_shown = shown, now.asked = asked, now.scene = scene, now.dt = dt;
    return r.update(now);
}
// From the item menu's Options button: the page comes and the menu stays behind it.
void route_from_menu() {
    Route r;
    assert(step(r, Where::Menu) == Do::Nothing && r.closed() && !r.holds_controller());
    assert(step(r, Where::Options) == Do::Show && r.holds_controller() && r.step() == Route::Hold::Wait);
    assert(step(r, Where::Options, true, true) == Do::Hide);
    assert(step(r, Where::Options, false) == Do::Nothing && r.step() == Route::Hold::Leave && !r.holds_controller());
    step(r, Where::Menu);
    assert(r.closed());
}
// The shortcut in play: + and Options by itself, and + again behind the page.
void route_from_play() {
    Route r;
    assert(step(r, Where::Play, false, true) == Do::PressPlus);
    assert(step(r, Where::Other) == Do::Nothing);
    assert(step(r, Where::Menu) == Do::EnterOptions);
    assert(step(r, Where::Options) == Do::Show);
    step(r, Where::Options, false);
    step(r, Where::Menu);
    assert(step(r, Where::Menu) == Do::PressPlus && r.holds_controller());
    step(r, Where::Play);
    assert(r.closed());
}
// A scene or the title: over the picture. A menu that never comes: the same. No reads: the game's own window.
void route_elsewhere() {
    Route r;
    assert(step(r, Where::Play, false, true, true) == Do::Show && r.over());
    assert(step(r, Where::Play, true, true) == Do::Hide);
    step(r, Where::Play, false);
    assert(r.closed());
    step(r, Where::Play, false, true);
    assert(step(r, Where::Other, false, false, false, Route::kPatience + 1) == Do::Show && r.over());
    Route quiet;
    step(quiet, Where::Options);
    for (int i = 0; i < Route::kStepsWithoutRead; i++) assert(quiet.step() == Route::Hold::Wait);
    assert(quiet.step() == Route::Hold::Game);
    Route lost;
    step(lost, Where::Options);
    assert(step(lost, Where::Play, true) == Do::Gone && lost.closed());
}

// Every box the page draws is composed at its size from the window's pictures, or has the item menu's in its place.
void art() {
    const auto solid = [](int w, int h) {
        options_art::Bitmap b;
        b.width = w, b.height = h, b.rgba.assign(size_t(w) * size_t(h) * 4, 200);
        return b;
    };
    options_art::Art a;
    assert(!a.complete() && !options_art::compose(a, "op:window", 100, 100));
    for (options_art::Bitmap* b : {&a.corner, &a.side, &a.top, &a.shade_corner, &a.shade_side, &a.shade_top, &a.paper, &a.mark, &a.arrow, &a.rim, &a.plate,
                                   &a.cloth, &a.gloss, &a.scroll, &a.scroll_shadow, &a.scroll_gloss})
        *b = solid(32, 32);
    for (options_art::Bitmap& b : a.ribbon) b = solid(32, 32);
    assert(a.complete());
    for (const auto& rows : {button_rows(8), list_rows(9)})
        for (const Command& c : shown(rows).draw(rows)) {
            if (c.kind != Command::Picture || !c.text.starts_with("op:")) continue;
            const auto image = options_art::compose(a, c.text.substr(0, c.text.find('@')), int(c.w), int(c.h));
            assert(image && int(image->width) == int(c.w) && int(image->height) == int(c.h));
        }
    // the arrows beside a value: their shape is the picture's alpha, not a tile of its white
    for (size_t p = 0; p < a.arrow.rgba.size(); p += 4)
        for (int k = 0; k < 4; k++) a.arrow.rgba[p + size_t(k)] = k < 3 || p < a.arrow.rgba.size() / 2 ? 255 : 0;
    for (const char* name : {"op:less", "op:more"}) {
        const auto image = options_art::compose(a, name, 90, 90);
        size_t seen = 0;
        for (size_t p = 3; p < image->rgba.size(); p += 4) seen += image->rgba[p] > 127;
        assert(seen > 1500 && seen < 2300);  // half of the 50 x 76 picture
    }
    assert(options_art::stand_in("op:window") == "nb:window" && options_art::stand_in("op:face").empty());
}
}  // namespace

int main() {
    buttons();
    list();
    touched();
    leaving();
    player_pages();
    saved_settings();
    route_from_menu();
    route_from_play();
    route_elsewhere();
    art();
    // the Graphics tab's choices map onto the Settings window's options (game_settings_graphics.h)
    {
        namespace g = game_settings_graphics;
        assert(g::scale_choice(1.0f) == 0 && g::scale_choice(1.5f) == 1 && g::scale_choice(2.0f) == 2 && g::scale_choice(3.0f) == 3);
        assert(g::scale_choice(1.2f) == 0 && g::scale_choice(2.6f) == 3 && g::scale_choice(0.5f) == 0);
        assert(g::rate_choice(0, 60) == 0 && g::rate_choice(1, 40) == 1 && g::rate_choice(1, 60) == 2);
        assert(g::rate_choice(1, 90) == 3 && g::rate_choice(1, 120) == 4 && g::rate_choice(1, 240) == 5 && g::kRateCount == 7);
        for (int c = 0; c < g::kRateCount; c++) {  // every choice round-trips
            const g::Rate r = g::rate_of(c);
            assert(g::rate_choice(r.mode, r.fps ? r.fps : 60, r.generated) == c);
        }
        assert(g::rate_of(0).mode == 0 && g::rate_of(2).mode == 1 && g::rate_of(2).fps == 60);  // (no True 60 choice)
        // 60 fps (generated): the last choice, at mode 0; every other choice turns it off; while another
        // 60 fps mode runs the page shows that one (frame generation does not run then)
        assert(g::kGenerated == g::kRateCount - 1 && g::rate_of(g::kGenerated).generated && g::rate_of(g::kGenerated).mode == 0);
        for (int c = 0; c < g::kGenerated; c++) assert(!g::rate_of(c).generated);
        assert(g::rate_choice(0, 60, true) == g::kGenerated && g::rate_choice(0, 60, false) == 0);
        assert(g::rate_choice(1, 60, true) == 2 && g::rate_of(g::kRateCount).mode == 0 && !g::rate_of(g::kRateCount).generated);
        // true logic (decomp build only): appended after the generated choice, so the others keep their numbers (90, added
        // later, after 120); listed only with true_logic, by rate; steps 2 / 3 / 4 show as them whatever frame interpolation is at
        assert(g::kTrue60 == 7 && g::kTrue120 == 8 && g::kTrue90 == 9 && g::kRateCountTrue == 10);
        assert(g::steps_of(g::kTrue60) == 2 && g::steps_of(g::kTrue90) == 3 && g::steps_of(g::kTrue120) == 4);
        for (int c = 0; c < g::kRateCount; c++) assert(g::steps_of(c) == 1);
        assert(g::true_choice(2) == g::kTrue60 && g::true_choice(3) == g::kTrue90 && g::true_choice(4) == g::kTrue120 && g::true_choice(1) == -1);
        assert(g::rate_choice_true(1, 90, false, 3) == g::kTrue90);
        assert(g::rate_choice_true(1, 60, false, 2) == g::kTrue60 && g::rate_choice_true(1, 120, false, 4) == g::kTrue120);
        assert(g::rate_choice_true(1, 60, false, 1) == 2 && g::rate_choice_true(0, 60, true, 1) == g::kGenerated);
        {
            int list[g::kRateCountTrue];
            assert(g::rate_list(list, true, false) == 7);  // (the normal build's lists)
            for (int i = 0; i < 7; i++) assert(list[i] == i);
            assert(g::rate_list(list, false, false) == 6);
            assert(g::rate_list(list, false, true) == 9 && list[5] == 5 && list[6] == g::kTrue60 && list[7] == g::kTrue90 && list[8] == g::kTrue120);
            assert(g::rate_index(list, 9, g::kTrue120) == 8 && g::rate_index(list, 9, g::kTrue90) == 7 && g::rate_index(list, 9, g::kGenerated) == 0);
            assert(g::rate_list(list, true, true) == 10 && list[6] == g::kGenerated && g::rate_index(list, 10, g::kTrue60) == 7);
        }
        assert(g::dyn_choice(0) == 0 && g::dyn_choice(0.75f) == 1 && g::dyn_choice(0.5f) == 2 && g::dyn_choice(0.55f) == 2);
        // its words are translated (French, German, Italian, Spanish), as the other tabs'
        const char* words[] = {"Graphics", "Internal resolution", "Frame rate", "Dynamic resolution", "Bloom", "Edge smoothing (FXAA)", "Sharpening (CAS)", "Colour saturation",
                               "Anisotropic filtering (16x)", "Clouds", "Cloud shadows", "Full-size torchlight", "Sharper text", "Down to 75%",
                               "Down to 50%", "30 fps (original)", "60 fps (generated, experimental)", "Toon (Lite)", "Toon (High)",
                               "40 fps and more add in-between frames; the game logic keeps its 30 steps. Generated: "
                               "every other frame made on the graphics chip."};
        for (const char* w : words)
            for (uint32_t lang = 2; lang <= 5; lang++) assert(game_settings_text::table().count(w) && !game_settings_text::tr(w, lang).empty());
        assert(game_settings_text::tr("Graphics", 3) == "Grafik");
        // #584: the Controls tab's Face button colours choice and the text option's help are translated
        for (const char* w : {"Face button colours", "Xbox or GameCube colours (green A, red B, grey X and Y) for the Xbox and Nintendo looks.",
                              "Coloured face button text",
                              "Xbox, Nintendo and PlayStation action words in their button's colour; off keeps the game's white.", "Off"})
            for (uint32_t lang = 2; lang <= 5; lang++) assert(game_settings_text::table().count(w) && !game_settings_text::tr(w, lang).empty());
        assert(game_settings_text::tr("Face button colours", 3) == "Farben der Aktionstasten");
        // #661: the Camera tab's Right stick up/down choice
        for (const char* w : {"Right stick up/down", "Zoom (original)", "Look up and down",
                              "Zoom: closer and lower, as in the game. Look: the camera tilts up and down at the same distance."})
            for (uint32_t lang = 2; lang <= 5; lang++) assert(game_settings_text::table().count(w) && !game_settings_text::tr(w, lang).empty());
        // #688: Zoom while holding (with Look up and down)
        for (const char* w : {"Zoom while holding", "ZL (targeting)",
                              "Look up and down: while this button is held, the right stick zooms as in the game. A tap of L still turns the GamePad page."})
            for (uint32_t lang = 2; lang <= 5; lang++) assert(game_settings_text::table().count(w) && !game_settings_text::tr(w, lang).empty());
        assert(game_settings_text::tr("Zoom while holding", 3) == "Zoom beim Halten");
        // #666: the Camera tab's First-person aiming choice
        for (const char* w : {"First-person aiming", "Right stick (HD)", "Left stick (classic)",
                              "The stick that aims in first person. Left: as on the GameCube; the right stick then moves and zooms."})
            for (uint32_t lang = 2; lang <= 5; lang++) assert(game_settings_text::table().count(w) && !game_settings_text::tr(w, lang).empty());
        assert(game_settings_text::tr("Left stick (classic)", 3) == "Linker Stick (klassisch)");
        // the Camera tab's First-person sensitivity (the mouse camera's multiplier in first person and when aiming)
        for (const char* w : {"First-person sensitivity",
                              "A multiplier of the mouse sensitivity in first person and when aiming only (1.00x: the same as on foot)."})
            for (uint32_t lang = 2; lang <= 5; lang++) assert(game_settings_text::table().count(w) && !game_settings_text::tr(w, lang).empty());
        assert(game_settings_text::tr("First-person sensitivity", 3) == "Empfindlichkeit Ich-Perspektive");
        // #694: the Screen tab's Song list while conducting (Automatic picture-in-picture)
        for (const char* w : {"Song list while conducting", "Show", "Hide",
                              "Automatic picture-in-picture: Hide keeps the song list off the TV; the PiP shortcut still shows it."})
            for (uint32_t lang = 2; lang <= 5; lang++) assert(game_settings_text::table().count(w) && !game_settings_text::tr(w, lang).empty());
        assert(game_settings_text::tr("Song list while conducting", 3) == "Liedliste beim Dirigieren");
        // #696: the Camera tab's Mouse wheel choice (First person / Zoom / Bindings)
        for (const char* w : {"Mouse wheel", "First person", "Zoom", "Bindings",
                              "Zoom: forward brings the camera closer, back further, as the game's zoom. Bindings: Wheel up / down."})
            for (uint32_t lang = 2; lang <= 5; lang++) assert(game_settings_text::table().count(w) && !game_settings_text::tr(w, lang).empty());
        assert(game_settings_text::tr("Mouse wheel", 3) == "Mausrad" && game_settings_text::tr("Bindings", 2) == "Assignations");
        assert(!game_settings_text::table().count("First person on R3 / wheel"));  // the old switch is gone from the page
        // ... and its Wheel zoom smoothing (Off / 0.15 s / 0.3 s / 0.5 s / 1 s; decimal commas)
        for (const char* w : {"Wheel zoom smoothing", "0.15 s", "0.3 s", "0.5 s", "1 s",
                              "How long the camera takes to catch up with the wheel's zoom. Off: at once."})
            for (uint32_t lang = 2; lang <= 5; lang++) assert(game_settings_text::table().count(w) && !game_settings_text::tr(w, lang).empty());
        assert(game_settings_text::tr("0.3 s", 3) == "0,3 s");
        // ... and its Wheel zoom (Original / Distance only)
        for (const char* w : {"Wheel zoom", "Original", "Distance only",
                              "Distance only: closer or further, same height and angle. Original: the game's zoom, lower as it comes closer."})
            for (uint32_t lang = 2; lang <= 5; lang++) assert(game_settings_text::table().count(w) && !game_settings_text::tr(w, lang).empty());
        assert(game_settings_text::tr("Distance only", 3) == "Nur Abstand" && game_settings_text::tr("Wheel zoom", 2) == "Zoom à la molette");
    }
    std::puts("game_settings_page_test: ok");
}
