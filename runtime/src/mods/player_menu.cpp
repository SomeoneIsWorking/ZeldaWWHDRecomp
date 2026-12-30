// SPDX-License-Identifier: MPL-2.0
#include "player_menu.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "../aspect.h"
#include "../audio_mix.h"
#include "../audio_out.h"
#include "../gfx/display_modes.h"
#include "../gfx/hdr.h"
#include "../gfx/renderer.h"
#include "../input.h"
#include "../input_map.h"
#include "../interp.h"
#include "../overlay/overlay.h"
#include "../savestate.h"
#include "../motion/saved_motion.h"
#include "../overlay/hostui.h"
#include "../saved_language.h"
#include "game_look.h"
#include "game_settings.h"
#include "game_settings_page.h"
#include "game_settings_text.h"
#include "console_language.h"
#include "guest_addr.h"
#include "manager.h"
#include "live_language.h"
#include "minimap.h"
#include "mods.h"
#include "runtime.h"

namespace player_menu {
namespace {
using game_settings::Item;
using game_settings::Kind;

std::string percent_text(float v) { return std::to_string(int(std::lround(v * 100))) + "%"; }
int index_of(float v, size_t count) { return std::clamp(int(std::lround(v)), 0, int(count) - 1); }

void row(const char* page, const char* id, const char* label, const char* help, std::vector<std::string> choices,
         std::function<int()> get, std::function<void(int)> set, std::function<bool()> shown = {}) {
    Item it;
    it.id = id, it.tab = page, it.label = label, it.help = help, it.kind = Kind::Choice;
    const size_t count = choices.size();
    it.choices = std::move(choices);
    it.get = [get = std::move(get)] { return float(get()); };
    it.set = [set = std::move(set), count](float v) { set(index_of(v, count)); };
    it.shown = std::move(shown);
    game_settings::add(std::move(it));
}
void opens(const char* page, const char* help, std::function<bool()> shown = {}, const char* from = kFirst) {
    Item it;
    it.id = std::string("open:") + page, it.tab = from, it.label = title(page), it.help = help, it.kind = Kind::Action;
    it.shown = std::move(shown);
    game_settings::add(std::move(it));
}
// built-in mods switched together; the first one says what the row shows
void switched(const char* page, const char* id, const char* label, const char* help, const char* on, const char* off,
              std::initializer_list<const char*> mods) {
    const std::vector<std::string> ids(mods.begin(), mods.end());
    row(page, id, label, help, {on, off},
        [ids] {
            const auto* e = mods::manager::find(ids.front());
            return e && e->enabled() ? 0 : 1;
        },
        [ids](int v) {
            for (const std::string& mod : ids) mods::manager::set_enabled(mod, v == 0);
        });
}
// another row's setting under the player's words: choice i here is value values[i] there
void renamed(const char* page, const char* id, const char* of, const char* label, const char* help,
             std::vector<std::string> choices, std::vector<int> values) {
    const Item* source = game_settings::find(of);
    if (!source) return;
    row(page, id, label, help, std::move(choices),
        [get = source->get, values] {
            const auto at = std::find(values.begin(), values.end(), int(std::lround(get())));
            return at == values.end() ? 0 : int(at - values.begin());
        },
        [set = source->set, values](int v) { set(float(values[size_t(v)])); },
        source->enabled);
}
// another row as it is, under the player's words
void same(const char* page, const char* id, const char* of, const char* label, const char* help, bool only_when_enabled) {
    const Item* source = game_settings::find(of);
    if (!source) return;
    Item it = *source;
    it.id = id, it.tab = page, it.label = label, it.help = help;
    if (only_when_enabled) it.shown = it.enabled;
    game_settings::add(std::move(it));
}
// How much faster: Original, then in steps; every speed of `options` (manager.h NumberOption) and the mods they belong to
struct Speed { const char *mod, *option; };
void amount(const char* page, const char* id, const char* label, const char* help, std::initializer_list<Speed> speeds, float step = kSpeedStep) {
    const std::vector<Speed> all(speeds);
    Item it;
    it.id = id, it.tab = page, it.label = label, it.help = help, it.kind = Kind::Number;
    it.min = 1, it.max = 1, it.step = step, it.format = speed_text;
    for (const Speed& s : all)
        if (const auto* option = mods::manager::find_speed_option(s.option)) it.max = std::max(it.max, option->most);
    it.get = [all] {
        float most = 1;
        for (const Speed& s : all) {
            const auto* mod = mods::manager::find(s.mod);
            const auto* option = mods::manager::find_speed_option(s.option);
            if (mod && option && mod->enabled()) most = std::max(most, option->value());
        }
        return most;
    };
    it.set = [all](float v) {
        for (const Speed& s : all) {
            if (v > 1) mods::manager::set_speed_option(s.option, v);
            mods::manager::set_enabled(s.mod, v > 1);
        }
    };
    game_settings::add(std::move(it));
}
void button(const char* page, const char* id, const char* label, const char* help, std::function<void()> press, std::function<bool()> enabled = {}) {
    Item it;
    it.id = id, it.tab = page, it.label = label, it.help = help, it.kind = Kind::Action;
    it.set = [press = std::move(press)](float) { press(); };
    it.enabled = std::move(enabled);
    game_settings::add(std::move(it));
}
void saved(const std::function<void()>& change) {
    change();
    hostui::graphics_changed();
}

void share(const char* page, const char* id, const char* label, const char* help, float (*get)(), void (*set)(float)) {  // 0..100 % of the original
    Item it;
    it.id = id, it.tab = page, it.label = label, it.help = help, it.kind = Kind::Number;
    it.min = 0, it.max = 1, it.step = 0.05f, it.format = percent_text;
    it.get = get;
    it.set = [set](float v) { saved([set, v] { set(v); }); };
    game_settings::add(std::move(it));
}

// The save file's own options (dSv: what the game's Options window kept, one byte each); they travel with the save.
enum GameOption : uint32_t { kTargetType = 0, kCameraReversed = 1, kLookReversed = 2, kGyroscope = 5, kButtonsHidden = 7 };
uint32_t game_options() {
    const uint32_t save = ld32(GD(0x101F84DC));
    return game_look::guest_pointer(save) ? save + 0x12C0 + 0x30 : 0;
}
bool game_option(GameOption o) {
    const uint32_t at = game_options();
    return at && ld8(at + o) != 0;
}
void set_game_option(GameOption o, bool on) {
    if (const uint32_t at = game_options()) st8(at + o, on ? 1 : 0);
}

void first_page() {
    opens("menu.controls", "The buttons and how targeting works.");
    opens("menu.camera", "How the camera and aiming move.");
    opens("menu.picture", "Resolution, frame rate and picture quality.");
    opens("menu.interface", "The minimap, the hearts and buttons, and the GamePad screen.");
    opens("menu.sound", "Volume, language, text speed and skipping cutscenes.");
    opens("menu.faster", "How fast Link runs, climbs, slides, pushes and sails, and how fast doors open.");
    opens("menu.states", "Save this moment and load it again.");
    opens("mods", "Mods, their options and the randomizer.");
    opens("menu.more", "Progress, achievements, Link's name and quitting.");
}
void sound_page() {
    constexpr const char* kPage = "menu.sound";
    Item volume;
    volume.id = "menu.volume", volume.tab = kPage, volume.label = "Volume", volume.kind = Kind::Number;
    volume.help = "How loud the game is.";
    volume.min = 0, volume.max = 1, volume.step = 0.1f;
    volume.get = [] { return audio::master_volume(); };
    volume.set = [](float v) { audio::set_master_volume(v); };
    volume.format = percent_text;
    game_settings::add(std::move(volume));
    static constexpr struct { audio::Sound kind; const char *id, *label, *help; } kSounds[] = {
        {audio::Sound::kMusic, "menu.music", "Music", "The music of the islands, dungeons, battles and cutscenes."},
        {audio::Sound::kEffects, "menu.effects", "Sound effects", "Link's actions, enemies, items and menus."},
        {audio::Sound::kVoices, "menu.voices", "Voices", "The voices of Link, the characters and the creatures."},
        {audio::Sound::kAmbience, "menu.ambience", "Ambience", "The sea, wind, rain, rivers and lava."}};
    for (const auto& sound : kSounds) {
        Item it;
        it.id = sound.id, it.tab = kPage, it.label = sound.label, it.help = sound.help, it.kind = Kind::Number;
        it.min = 0, it.max = 1, it.step = 0.1f;
        it.get = [kind = sound.kind] { return audio::sound_volume(kind); };
        it.set = [kind = sound.kind](float v) { audio::set_sound_volume(kind, v); };
        it.format = percent_text;
        game_settings::add(std::move(it));
    }
    switched(kPage, "menu.text", "Text speed", "Whether a message appears at once or letter by letter.", "Instant", "Original",
             {"instant-text", "no-text-pauses"});
    switched(kPage, "menu.skip", "Skip cutscenes", "Hold X, the button of the sword, to run through a cutscene. The music plays on.", "On", "Off", {"cutscene-skip"});
    if (const std::vector<int> languages = game_lang::available(); languages.size() > 1) {
        std::vector<std::string> names;
        for (int l : languages) names.emplace_back(game_lang::own_name(l));
        row(kPage, "menu.language", "Language", "The language of the game.", std::move(names),
            [languages] {
                const auto at = std::find(languages.begin(), languages.end(), int(console_language()));
                return at == languages.end() ? 0 : int(at - languages.begin());
            },
            [languages](int v) {
                saved_language::save(languages[size_t(v)], game_lang::kNoRegion);
                live_language::choose(languages[size_t(v)]);
            });
    }
}
void second_screen() {  // where the GamePad's picture goes, of the ways this device has
    static constexpr struct { int mode; const char* name; } kWays[] = {
        {gfx::kDrcAuto, "Auto"}, {gfx::kDrcPip, "Always"}, {gfx::kDrcWindow, "Separate window"}, {gfx::kDrcOff, "Never"}};
    std::vector<int> modes;
    std::vector<std::string> names;
    for (const auto& way : kWays)
        if (hostui::drc_mode_offered(way.mode)) modes.push_back(way.mode), names.emplace_back(way.name);
    if (modes.size() < 2) return;
    row("menu.interface", "menu.second-screen", "GamePad screen", "The Wii U GamePad's screen: the items, the sea chart and the maps.", std::move(names),
        [modes] {
            const auto at = std::find(modes.begin(), modes.end(), hostui::drc_mode());
            return at == modes.end() ? 0 : int(at - modes.begin());
        },
        [modes](int v) {
            hostui::set_drc_mode(modes[size_t(v)]);
            hostui::show_drc(modes[size_t(v)] != gfx::kDrcOff);
        },
        [] { return !gfx::g_one_screen.load(); });
}
void picture_page() {
    constexpr const char* kPage = "menu.picture";
    row(kPage, "menu.resolution", "Resolution", "Auto draws exactly the pixels of the window or screen. A higher one needs a faster graphics chip.",
        {"Auto", "1280x720", "1920x1080", "2560x1440", "3840x2160"}, [] { return resolution_of(hostui::res_scale_auto(), hostui::res_scale()); },
        [](int v) { saved([v] { hostui::set_res_scale(kResolutions[v]); }); });
    row(kPage, "menu.frame-rate", "Frame rate", "30 is the original.",
        {"30", "60", "90", "120", "240"}, [] { return interp::mode() == 1 ? frame_rate_of(interp::fps()) : 0; },
        [](int v) {
            saved([v] {
                if (v) interp::set_fps(kFrameRates[v]);
                interp::set_mode(v ? 1 : 0);
            });
        });
    renamed(kPage, "menu.edges", "graphics.fxaa", "Anti-aliasing", "Softens the jagged edges of the picture.", {"On", "Off"}, {1, 0});
    share(kPage, "menu.glow", "Bloom", "The glow around the sun and other bright things. 100% is the original game.", render::bloom_strength, render::set_bloom_strength);
    share(kPage, "menu.sky", "Sky brightness", "A darker sky glows less. 100% is the original game.", render::sky_brightness, render::set_sky_brightness);
    share(kPage, "menu.haze", "Sky haze", "The pale band low in the sky. 100% is the original game.", render::horizon_haze, render::set_horizon_haze);
#ifdef WWHD_HDR_OUTPUT
    row(kPage, "menu.hdr", "HDR", "Brighter lights on a screen with HDR switched on.", {"On", "Off"},
        [] { return hdr::enabled.load() ? 0 : 1; },
        [](int v) {
            hostui::post([v] {
                hdr::enabled = v == 0, hdr::fellBackToSdr = false;
                hostui::set("hdrEnabled", v == 0 ? "1" : "0");
            });
        },
        [] {
            return hdr::enabled.load() ||
                   hdr::selectable(hdr::kWindowsHost, hdr::displayEnabled.load(), hdr::formatSupported.load());
        });
#endif
    row(kPage, "menu.shape", "Aspect ratio", "Auto fills the screen. 16:9 is the original.",
        {"Auto", "16:9"}, [] { return aspect::mode() == aspect::kOriginal ? 1 : 0; },
        [](int v) {
            const int mode = v == 1 ? aspect::kOriginal : aspect::kWindow;
            saved([mode] {
                aspect::set_mode(mode);
                hostui::set("aspectMode", std::to_string(mode));
            });
        });
#ifndef __ANDROID__
    row(kPage, "menu.fullscreen", "Fullscreen", "Whether the game fills the whole screen.", {"On", "Off"},
        [] { return hostui::fullscreen() ? 0 : 1; }, [](int v) { hostui::set_fullscreen(v == 0); });
#endif
}
void interface_page() {  // what is drawn over the game
    constexpr const char* kPage = "menu.interface";
    row(kPage, "menu.minimap", "Minimap", "The island or the dungeon floor Link is on, in a corner of the picture. A dungeon needs its map.",
        {"Off", "Small", "Large"}, [] { return int(minimap::size()); }, [](int v) { minimap::set_size(minimap::Size(v)); }, minimap::available);
    renamed(kPage, "menu.hud", "screen.minimal-hud", "HUD", "Auto-hide: hearts and buttons fade out while nothing changes.",
            {"Always on", "Auto-hide"}, {0, 1});
    row(kPage, "menu.buttons-shown", "Button hints", "The names of the actions beside the buttons on the screen.", {"Shown", "Hidden"},
        [] { return game_option(kButtonsHidden) ? 1 : 0; }, [](int v) { set_game_option(kButtonsHidden, v == 1); },
        [] { return game_options() != 0; });
    second_screen();
}
int own_profile(const input_map::Mapping& m) {  // the set of bindings the controller in use plays with
    std::string guid, name;
    input_map::active_controller(guid, name);
    return guid.empty() && name.empty() ? -1 : input_map::profile_index(m, guid, name);
}
struct Use {
    const char *id, *label, *help;
    int action;
};
constexpr Use kUses[] = {
    {"act", "Action", "Talk, open, grab and roll.", input_map::kA},
    {"sword", "Sword", "Swing the sword.", input_map::kB},
    {"item-1", "Item 1", "The item on the first item button.", input_map::kX},
    {"item-2", "Item 2", "The item on the second item button.", input_map::kY},
    {"item-3", "Item 3", "The item on the third item button.", input_map::kR},
    {"target", "Target", "Keeps facing an enemy or a person.", input_map::kZL},
    {"shield", "Shield and crouch", "Holds up the shield, or ducks.", input_map::kZR},
    {"look", "First-person view", "Looks through Link's eyes.", input_map::kStickRClick},
    {"items", "Inventory", "Opens the items, the map and this menu.", input_map::kPlus},
};
void buttons_page() {
    using namespace input_map;
    static constexpr int kInputs[] = {kPadA, kPadB, kPadX, kPadY, kPadLB, kPadRB, kPadLT, kPadRT, kPadL3, kPadR3, kPadMenu, kPadOptions};
    for (const Use& use : kUses) {
        Item it;
        it.id = std::string("menu.button.") + use.id, it.tab = "menu.buttons-page", it.label = use.label, it.kind = Kind::Choice;
        it.help = use.help;
        it.choices.resize(std::size(kInputs));
        it.get = [action = use.action] {
            const int pad = active_view(current()).pad[size_t(action)];
            const auto at = std::find(std::begin(kInputs), std::end(kInputs), pad);
            return at == std::end(kInputs) ? 0.0f : float(at - std::begin(kInputs));
        };
        it.format = [](float v) { return pad_name(kInputs[index_of(v, std::size(kInputs))], text_prompt_style().face); };
        it.set = [action = use.action](float v) {
            Mapping m = current();
            const int profile = own_profile(m);
            Mapping view = view_for(m, profile);
            swap_pad_binding(view, action, kInputs[index_of(v, std::size(kInputs))]);
            store_view(m, view, profile);
            set_current(m);
        };
        game_settings::add(std::move(it));
    }
}
#ifndef __ANDROID__
void keys_page() {  // A on a row, then the key
    using namespace input_map;
    static constexpr const char* kHelp = "Choose it, then press the new key. A key in use elsewhere swaps places. Esc keeps the old one.";
    static constexpr Use kWalking[] = {
        {"up", "Walk up", kHelp, kLUp}, {"down", "Walk down", kHelp, kLDown}, {"left", "Walk left", kHelp, kLLeft}, {"right", "Walk right", kHelp, kLRight}};
    static std::atomic<int> waiting{-1};  // the action
    const auto row = [](const Use& use) {
        Item it;
        it.id = std::string("menu.key.") + use.id, it.tab = "menu.keys-page", it.label = use.label, it.help = kHelp, it.kind = Kind::Action;
        it.text = [action = use.action] {
            if (waiting.load() == action && overlay::waits_for_key()) return game_settings_text::tr("Press a key", console_language());
            const int code = current().keys[size_t(action)][0];
            return code == kNoKey ? std::string("-") : key_label(code);
        };
        it.set = [action = use.action](float) {
            waiting = action;
            overlay::take_next_key([action](int code) {
                Mapping m = current();
                if (reserved_key(code) || shortcut_for_key(m, code, 0) >= 0) return;
                swap_key_binding(m, action, code);
                set_current(m);
            });
        };
        game_settings::add(std::move(it));
    };
    for (const Use& use : kWalking) row(use);
    for (const Use& use : kUses) row(use);
}
#endif
void more_page() {
    constexpr const char* kPage = "menu.more";
    same(kPage, "menu.progress", "game.progress", "Progress", "What this save has found so far, and what is still missing.", true);
    same(kPage, "menu.achievements", "game.achievements", "Achievements", "The achievements earned so far.", true);
    same(kPage, "menu.link-name", "game.link-name", "Link's name", "A new name for this save, up to 16 letters. Save the game to keep it.", true);
    switched(kPage, "menu.jump", "Jump button", "Link jumps with the button set for it.", "On", "Off", {"jump-anywhere"});
    {
        using Clock = std::chrono::steady_clock;
        static std::atomic<Clock::rep> asked{0};
        const auto waiting = [] {
            const Clock::rep at = asked.load();
            return at != 0 && Clock::now().time_since_epoch().count() - at < Clock::duration(std::chrono::seconds(5)).count();
        };
        Item it;
        it.id = "menu.quit", it.tab = kPage, it.label = "Quit the game", it.kind = Kind::Action;
        it.help = "Unsaved progress is lost.";
        it.text = [waiting] { return waiting() ? std::string("Quit?") : std::string(); };
        it.set = [waiting](float) {
            if (waiting()) return hostui::quit();
            asked = Clock::now().time_since_epoch().count();
        };
        game_settings::add(std::move(it));
    }
}
void controls_page() {
    constexpr const char* kPage = "menu.controls";
    using P = input_map::Mapping::Prompts;
    renamed(kPage, "menu.buttons", "controls.face-buttons", "Button layout",
            "Xbox: A acts and confirms, B goes back, X is the sword. Original: as on the Wii U.", {"Automatic", "Xbox", "Original"},
            {2, 3, 0});
    renamed(kPage, "menu.pictures", "controls.prompts", "Button icons", "The button icons in the game. Automatic follows the controller.",
            {"Automatic", "Xbox", "PlayStation", "Nintendo"}, {int(P::kAuto), int(P::kXbox), int(P::kPlayStation), int(P::kNintendo)});
    row(kPage, "menu.targeting", "Targeting", "Hold: keep the button held to face a target. Switch: one press starts it, another ends it.",
        {"Hold", "Switch"}, [] { return game_option(kTargetType) ? 1 : 0; }, [](int v) { set_game_option(kTargetType, v == 1); },
        [] { return game_options() != 0; });
    renamed(kPage, "menu.vibration", "controls.rumble", "Vibration", "The controller shakes with the action.", {"On", "Off"}, {1, 0});
#ifdef __ANDROID__
    same(kPage, "menu.touch-buttons", "screen.touch-buttons", "Touch buttons", "Automatic hides the floating buttons while a controller is connected.", false);
    same(kPage, "menu.touch-style", "screen.touch-style", "Touch style", "Flexible: the sticks appear where the thumbs land.", false);
#endif
    opens("menu.buttons-page", "Which button does what. A button in use elsewhere swaps places.", {}, kPage);
#ifndef __ANDROID__
    opens("menu.keys-page", "Which key of the keyboard does what.", {}, kPage);
#endif
}
void camera_page() {
    constexpr const char* kPage = "menu.camera";
    row(kPage, "menu.camera-speed", "Camera speed", "How fast the right stick turns the camera.", {"Slow", "Normal", "Fast"},
        [] { return camera_speed_of(mods::camera_speed()); },
        [](int v) {
            mods::manager::set_enabled("direct-camera", true);  // the speed is the direct camera's
            game_settings::set_camera_speed(kCameraSpeeds[v]);
        });
    // the save file's own reversing counts too, until the row is changed: from then on it is the port's
    const std::vector<std::string> ways = {"Off", "On"};
    row(kPage, "menu.camera-y", "Invert camera up/down", "The camera, first person and aiming turn the other way up and down.", ways,
        [] { return input_map::invert_camera_y() || game_option(kLookReversed) ? 1 : 0; },
        [](int v) { set_game_option(kLookReversed, false), game_settings::set_invert_camera_y(v == 1); });
    row(kPage, "menu.camera-x", "Invert camera left/right", "The camera, first person and aiming turn the other way left and right.", ways,
        [] { return input_map::invert_camera_x() != game_option(kCameraReversed) ? 1 : 0; },
        [](int v) { set_game_option(kCameraReversed, false), game_settings::set_invert_camera_x(v == 1); }, [] { return mods::invert_camera_x_available(); });
#ifdef __ANDROID__
    constexpr int kTilt = motion::kAuto;
#else
    constexpr int kTilt = motion::kController;
#endif
    row(kPage, "menu.tilt", "Gyro aiming", "Tilt the controller to aim the bow and other first-person items.", {"On", "Off"},
        [] { return motion::settings().source == motion::kOff || (game_options() && !game_option(kGyroscope)) ? 1 : 0; },
        [](int v) {
            motion::save(motion::with_source(motion::settings(), v == 0 ? kTilt : motion::kOff));
            if (v == 0) set_game_option(kGyroscope, true);
        },
        [] { return motion::gyro_controllers() > 0 || motion::settings().source != motion::kOff; });
    row(kPage, "menu.mouse-speed", "Mouse speed", "How fast the mouse turns the camera.", {"Slow", "Normal", "Fast"},
        [] { return mouse_speed_of(mods::mouse_sensitivity()); },
        [](int v) { game_settings::set_mouse_sensitivity(kMouseSpeeds[v]); },
        [] { return mods::mouse_camera() && mods::mouse_used(); });
}
void faster_page() {
    constexpr const char* kPage = "menu.faster";
    amount(kPage, "menu.running", "Running and swimming", "Hold the left stick in while Link runs or swims: how much faster that is.",
           {{"move-speed", "move-speed.land"}, {"move-speed", "move-speed.swim"}});
    amount(kPage, "menu.climbing", "Climbing", "Ladders, ivy and moving along a ledge by the hands.",
           {{"ladder-speed", "ladder-speed.factor"}, {"ivy-speed", "ivy-speed.factor"}, {"hang-speed", "hang-speed.factor"}});
    amount(kPage, "menu.sliding", "Sliding", "Sliding down slopes, and sidling along walls and narrow ledges.", {{"sidle-speed", "sidle-speed.factor"}});
    amount(kPage, "menu.pushing", "Pushing", "Pushing and pulling blocks.", {{"push-speed", "push-speed.factor"}});
    amount(kPage, "menu.sailing", "Sailing", "How fast the boat goes under sail.", {{"sail-speed", "sail-speed.normal"}, {"sail-speed", "sail-speed.swift"}});
    row(kPage, "menu.wind", "Sailing wind", "Follows the boat: the wind always blows from behind.", {"Follows the boat", "Original"},
        [] { return mods::auto_wind() ? 0 : 1; }, [](int v) { mods::manager::set_enabled("auto-wind", v == 0); });
    {
        const Item* mode = game_settings::find("quick-doors");  // Off, Faster, Walk through
        if (mode)
            row(kPage, "menu.doors", "Doors", "How fast doors open and close. Walk through: they open as Link comes near.",
                {"Original", "2x", "3x", "4x", "Walk through"},
                [] { return door_choice(mods::quick_doors(), mods::door_mode() == mods::kDoorWalk, mods::door_speed()); },
                [set = mode->set](int v) {
                    if (v >= 1 && v <= 3) mods::manager::set_speed_option("quick-doors.times", float(v + 1));
                    set(v == 0 ? 0.0f : v == 4 ? 2.0f : 1.0f);
                });
    }
    amount(kPage, "menu.loading", "Area transitions", "How fast the picture closes and opens again when Link enters a new place.",
           {{"fast-scenes", "fast-scenes.times"}}, 1);
    switched(kPage, "menu.quick-items", "Quick items", "One press readies and uses an item on a targeted enemy.", "On", "Off",
             {"quick-use"});
}
std::atomic<int> g_slot{1};
ss::SlotInfo slot_now() {  // the chosen slot's file, looked at twice a second (the page asks every frame)
    static std::mutex mu;
    static ss::SlotInfo info;
    static int slot = 0;
    static std::chrono::steady_clock::time_point read{};
    std::lock_guard lock(mu);
    const auto now = std::chrono::steady_clock::now();
    if (slot != g_slot.load() || now - read > std::chrono::milliseconds(500)) slot = g_slot.load(), info = ss::slot_info(slot), read = now;
    return info;
}
void states_page() {
    constexpr const char* kPage = "menu.states";
    Item slot;
    slot.id = "menu.slot", slot.tab = kPage, slot.label = "Slot", slot.kind = Kind::Choice;
    for (int i = 1; i <= ss::kSlots; i++) slot.choices.push_back(std::to_string(i));
    slot.get = [] { return float(g_slot.load() - 1); };
    slot.set = [](float v) { g_slot = index_of(v, size_t(ss::kSlots)) + 1; };
    slot.hint = [] {
        const ss::SlotInfo info = slot_now();
        const auto tr = [](const char* s) { return game_settings_text::tr(s, console_language()); };
        return !info.used ? tr("This slot is empty.") : info.compatible ? tr("Saved:") + " " + info.when : tr("Saved by another version. It cannot be loaded here.");
    };
    game_settings::add(std::move(slot));
    button(kPage, "menu.state-save", "Save state", "Saves this moment in the slot. The game's own save is not touched.",
           [] { game_settings_page::close_menu_then([slot = g_slot.load()] { ss::request_save(slot); }); }, [] { return ss::in_gameplay(); });
    button(kPage, "menu.state-load", "Load state", "Loads the slot. Progress not saved since is lost.",
           [] { game_settings_page::close_menu_then([slot = g_slot.load()] { ss::request_load(slot); }); },
           [] {
               const ss::SlotInfo info = slot_now();
               return info.used && info.compatible;
           });
}
void mods_page() {  // the installed mods' own options follow (game_settings.cpp register_mod_options)
    button("mods", "menu.mods-window", "Manage mods", "Install mods, switch them on or off and change their options.", [] { overlay::open_tab("mods"); });
    if (overlay::has_tab("randomizer"))
        button("mods", "menu.randomizer", "Randomizer", "Mixes up where the game's treasures are, for a new game.", [] { overlay::open_tab("randomizer"); });
}
}  // namespace

void register_items() {
    first_page();
    controls_page();
    buttons_page();
#ifndef __ANDROID__
    keys_page();
#endif
    camera_page();
    picture_page();
    interface_page();
    sound_page();
    faster_page();
    states_page();
    mods_page();
    more_page();
}

bool developer_pages() {
    static const bool on = [] {
        std::string v;
        if (const char* e = std::getenv("WWHD_DEVELOPER_PAGES")) v = e;
        else hostui::get("developerPages", v);
        return !v.empty() && v != "0";
    }();
    return on;
}

}  // namespace player_menu
