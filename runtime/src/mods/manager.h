// Built-in recomp mod catalogue. Package/native-plugin loading is a separate layer.
#pragma once
#include <cstddef>
#include <span>
#include <string_view>

namespace mods::manager {
struct Entry {
    const char* id;
    const char* name;
    const char* category;
    const char* description;
    const char* startup_env;
    bool (*enabled)();
    void (*apply)(bool);
    bool restart_required = false;
    bool default_enabled = false;
};
std::span<const Entry> entries();
// A number setting of a built-in mod: saved as `key` (settings file), `profile_key` (mod profiles). `start` is its
// value where nothing was saved.
struct NumberOption {
    const char* key;
    const char* profile_key;
    const char* startup_env;
    float (*value)();
    void (*apply)(float);
    float least = 1, most = 3, start = 1.5f;
};
// How much faster each "faster" mod is: the climbing, sliding, pushing and sailing factors, doors and loading
std::span<const NumberOption> speed_options();
const NumberOption* find_speed_option(std::string_view profile_key);  // those, and running and swimming
// main thread: apply, save and remember one of them (profile_key, e.g. "sail-speed.swift")
void set_speed_option(std::string_view profile_key, float value);
const Entry* find(std::string_view id);
// Main thread, once before the game starts. Explicit env values win over saved state.
// Headless tests neither read nor write player preferences.
void load_saved();
bool set_enabled(std::string_view id, bool enabled);
// Mouse wheel (Controls > Camera, issue #696; mouse_wheel::Mode): apply and save it (main thread), with the built-in
// mod "first-person" on exactly for First person (false: a save profile locks that switch)
bool set_mouse_wheel(int mode);
void disable_all();
}  // namespace mods::manager
