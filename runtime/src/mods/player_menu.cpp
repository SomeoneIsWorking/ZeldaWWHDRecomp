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
#include <string>
#include <utility>
#include <vector>

#include "../aspect.h"
#include "../audio_out.h"
#include "../dynres.h"
#include "../framegen.h"
#include "../gfx/renderer.h"
#include "../input.h"
#include "../input_map.h"
#include "../interp.h"
#include "../motion/saved_motion.h"
#include "../overlay/hostui.h"
#include "../saved_language.h"
#include "game_settings.h"
#include "manager.h"
#include "mods.h"

namespace player_menu {
namespace {
using game_settings::Item;
using game_settings::Kind;

int index_of(float v, size_t count) { return std::clamp(int(std::lround(v)), 0, int(count) - 1); }

void row(const char* page, const char* id, const char* label, const char* help, std::vector<std::string> choices,
         std::function<int()> get, std::function<void(int)> set, std::function<bool()> shown = {}, bool next_start = false) {
    Item it;
    it.id = id, it.tab = page, it.label = label, it.help = help, it.kind = Kind::Choice;
    const size_t count = choices.size();
    it.choices = std::move(choices);
    it.get = [get = std::move(get)] { return float(get()); };
    it.set = [set = std::move(set), count](float v) { set(index_of(v, count)); };
    it.shown = std::move(shown), it.next_start = next_start;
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
void saved(const std::function<void()>& change) {
    change();
    hostui::graphics_changed();
}

void first_page() {
    switched(kFirst, "menu.skip", "Skip cutscenes", "Hold the menu button in a cutscene to jump to its end.", "On", "Off",
             {"cutscene-skip"});
    switched(kFirst, "menu.text", "Text", "Whether a message appears at once or letter by letter.", "At once", "Original",
             {"instant-text", "no-text-pauses"});
    Item volume;
    volume.id = "menu.volume", volume.tab = kFirst, volume.label = "Sound volume", volume.kind = Kind::Number;
    volume.help = "How loud the game is.";
    volume.min = 0, volume.max = 1, volume.step = 0.1f;
    volume.get = [] { return audio::master_volume(); };
    volume.set = [](float v) { audio::set_master_volume(v); };
    volume.format = [](float v) { return std::to_string(int(std::lround(v * 100))) + "%"; };
    game_settings::add(std::move(volume));
    opens("menu.picture", "How sharp and smooth the game looks, and its shape on the screen.");
    opens("menu.controls", "The buttons, the camera and vibration.");
    opens("menu.faster", "Quicker doors, climbing, pushing and sailing.");
    same(kFirst, "menu.progress", "game.progress", "Progress", "What this save has found so far, and what is still missing.", true);
    opens("menu.more", "Language, Link's name and quitting.");
    opens("mods", "The options of the mods you installed.", [] { return !game_settings::items("mods").empty(); });
}
void picture_page() {
    constexpr const char* kPage = "menu.picture";
    row(kPage, "menu.quality", "Picture quality", "Sharper looks best on a big screen. Longer battery is lighter work.",
        {"Automatic", "Sharper", "Longer battery"}, [] { return quality_of(hostui::res_scale()); },
        [](int v) {
            saved([q = kQualities[v]] {
                hostui::set_res_scale(q.scale);
                if (dynres::min_from_env()) return;
                dynres::set_min(q.least);
                hostui::set("dynResMin", std::to_string(q.least));
            });
        });
    row(kPage, "menu.movement", "Movement", "Original moves 30 times a second, as on the Wii U.", {"Smooth", "Original"},
        [] { return interp::mode() == 1 || (framegen::available() && framegen::chosen()) ? 0 : 1; },
        [](int v) {
            saved([v] {
                interp::set_mode(v == 0 ? 1 : 0);
                framegen::set_chosen(false);
            });
        });
    row(kPage, "menu.shape", "Picture shape", "Original keeps bars beside the picture on other screens.",
        {"Fill the screen", "Original (16:9)"}, [] { return aspect::mode() == aspect::kOriginal ? 1 : 0; },
        [](int v) {
            const int mode = v == 1 ? aspect::kOriginal : aspect::kWindow;
            saved([mode] {
                aspect::set_mode(mode);
                hostui::set("aspectMode", std::to_string(mode));
            });
        });
    renamed(kPage, "menu.hud", "screen.minimal-hud", "Hearts and buttons", "Only when needed: they fade out while nothing changes.",
            {"Always shown", "Only when needed"}, {0, 1});
}
int own_profile(const input_map::Mapping& m) {  // the set of bindings the controller in use plays with
    std::string guid, name;
    input_map::active_controller(guid, name);
    return guid.empty() && name.empty() ? -1 : input_map::profile_index(m, guid, name);
}
void buttons_page() {
    using namespace input_map;
    struct Use {
        const char *id, *label, *help;
        int action;
    };
    static constexpr Use kUses[] = {
        {"act", "Act and talk", "Talk, open, grab and roll.", kA},
        {"sword", "Sword", "Swing the sword.", kB},
        {"item-1", "First item", "The item on the first item button.", kX},
        {"item-2", "Second item", "The item on the second item button.", kY},
        {"item-3", "Third item", "The item on the third item button.", kR},
        {"target", "Look at a target", "Keeps facing an enemy or a person.", kZL},
        {"shield", "Shield and crouch", "Holds up the shield, or ducks.", kZR},
        {"look", "Look around", "Looks through Link's eyes.", input_map::kStickRClick},
        {"items", "Item screen", "Opens the items, the map and this menu.", kPlus},
    };
    static constexpr int kInputs[] = {kPadA, kPadB, kPadX, kPadY, kPadLB, kPadRB, kPadLT, kPadRT, kPadL3, kPadR3, kPadMenu, kPadOptions};
    for (const Use& use : kUses) {
        Item it;
        it.id = std::string("menu.button.") + use.id, it.tab = "menu.buttons-page", it.label = use.label, it.kind = Kind::Choice;
        it.help = std::string(use.help) + " A button in use elsewhere swaps places.";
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
void more_page() {
    constexpr const char* kPage = "menu.more";
    if (const std::vector<int> languages = game_lang::available(); languages.size() > 1) {
        std::vector<std::string> names;
        for (int l : languages) names.emplace_back(game_lang::name(l));
        row(kPage, "menu.language", "Language", "The language of the game.", std::move(names),
            [languages] {
                const auto at = std::find(languages.begin(), languages.end(), saved_language::language());
                return at == languages.end() ? 0 : int(at - languages.begin());
            },
            [languages](int v) { saved_language::save(languages[size_t(v)], game_lang::kNoRegion); }, {}, true);
    }
#ifndef __ANDROID__
    row(kPage, "menu.fullscreen", "Full screen", "Whether the game fills the whole screen.", {"On", "Off"},
        [] { return hostui::fullscreen() ? 0 : 1; }, [](int v) { hostui::set_fullscreen(v == 0); });
#endif
    same(kPage, "menu.link-name", "game.link-name", "Link's name", "A new name for this save, up to 16 letters. Save the game to keep it.", false);
    switched(kPage, "menu.jump", "Jump button", "Link jumps when you press the button set for it.", "On", "Off", {"jump-anywhere"});
    same(kPage, "menu.achievements", "game.achievements", "Achievements", "What you have earned in this game.", true);
    {
        using Clock = std::chrono::steady_clock;
        static std::atomic<Clock::rep> asked{0};
        const auto waiting = [] {
            const Clock::rep at = asked.load();
            return at != 0 && Clock::now().time_since_epoch().count() - at < Clock::duration(std::chrono::seconds(5)).count();
        };
        Item it;
        it.id = "menu.quit", it.tab = kPage, it.label = "Quit the game", it.kind = Kind::Action;
        it.help = "What you have not saved is lost.";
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
    opens("menu.buttons-page", "Which button does what.", {}, kPage);
    renamed(kPage, "menu.pictures", "controls.prompts", "Button pictures", "The buttons the game shows. Automatic follows your controller.",
            {"Automatic", "Xbox", "PlayStation", "Nintendo"}, {int(P::kAuto), int(P::kXbox), int(P::kPlayStation), int(P::kNintendo)});
    row(kPage, "menu.camera-speed", "Camera speed", "How fast the right stick turns the camera.", {"Slow", "Normal", "Fast"},
        [] { return camera_speed_of(mods::camera_speed()); },
        [](int v) {
            mods::manager::set_enabled("direct-camera", true);  // the speed is the direct camera's
            game_settings::set_camera_speed(kCameraSpeeds[v]);
        });
    renamed(kPage, "menu.camera-y", "camera.invert-y", "Camera up and down", "Reversed: the camera looks the other way.", {"Normal", "Reversed"}, {0, 1});
    renamed(kPage, "menu.camera-x", "camera.invert-x", "Camera left and right", "Reversed: the camera turns the other way.", {"Normal", "Reversed"}, {0, 1});
    renamed(kPage, "menu.vibration", "controls.rumble", "Vibration", "The controller shakes with the action.", {"On", "Off"}, {1, 0});
#ifdef __ANDROID__
    constexpr int kTilt = motion::kAuto;
#else
    constexpr int kTilt = motion::kController;
#endif
    row(kPage, "menu.tilt", "Aim by tilting", "Tilt the controller to aim the bow and the other items you look through.", {"On", "Off"},
        [] { return motion::settings().source == motion::kOff ? 1 : 0; },
        [](int v) { motion::save(motion::with_source(motion::settings(), v == 0 ? kTilt : motion::kOff)); },
        [] { return motion::gyro_controllers() > 0 || motion::settings().source != motion::kOff; });
    row(kPage, "menu.mouse-speed", "Mouse speed", "How fast the mouse turns the camera.", {"Slow", "Normal", "Fast"},
        [] { return mouse_speed_of(mods::mouse_sensitivity()); },
        [](int v) { game_settings::set_mouse_sensitivity(kMouseSpeeds[v]); },
        [] { return mods::mouse_camera() && mods::mouse_used(); });
}
void faster_page() {
    constexpr const char* kPage = "menu.faster";
    switched(kPage, "menu.doors", "Doors and loading", "Quick: doors open faster and new places appear sooner.", "Quick", "Original",
             {"quick-doors", "fast-scenes"});
    switched(kPage, "menu.running", "Running and swimming", "Fast: a boost for running and swimming.", "Fast", "Original", {"move-speed"});
    switched(kPage, "menu.climbing", "Climbing", "Fast: ladders, ivy, ledges and narrow paths take less time.", "Fast", "Original",
             {"ladder-speed", "ivy-speed", "hang-speed", "sidle-speed"});
    switched(kPage, "menu.pushing", "Pushing", "Fast: blocks are pushed and pulled in half the time.", "Fast", "Original", {"push-speed"});
    switched(kPage, "menu.sailing", "Sailing", "Fast: the boat goes faster.", "Fast", "Original", {"sail-speed"});
    switched(kPage, "menu.wind", "Sailing wind", "Follows the boat: the wind is always behind you.", "Follows the boat", "Original", {"auto-wind"});
    switched(kPage, "menu.quick-items", "Items in a fight", "Quick: one press readies and uses an item on a locked enemy.", "Quick", "Original",
             {"quick-use"});
}
}  // namespace

void register_items() {
    first_page();
    picture_page();
    controls_page();
    buttons_page();
    more_page();
    faster_page();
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
