// SPDX-License-Identifier: MPL-2.0
// The player's menu (plan docs/plans/0002): the options page's first page of buttons and the short pages behind it
// (game_settings_page.h). Its rows are items of game_settings.h, each setting once.
#pragma once
#include <string>
#include <vector>

namespace player_menu {

inline constexpr const char* kFirst = "menu";
struct PageName { const char *id, *title; };
inline constexpr PageName kPages[] = {
    {kFirst, "Options"}, {"menu.controls", "Controls"}, {"menu.camera", "Camera"}, {"menu.picture", "Graphics"},
    {"menu.interface", "Interface"},
    {"menu.sound", "Audio and language"}, {"menu.faster", "Speed"}, {"menu.states", "Save states"}, {"mods", "Mods"},
    {"menu.more", "More"}, {"menu.buttons-page", "Controller buttons"}, {"menu.keys-page", "Keyboard"},
};
inline const char* title(const std::string& page) {
    for (const PageName& p : kPages)
        if (page == p.id) return p.title;
    return "Options";
}
// the page a row opens: its id is "open:<page>" (empty: the row is a setting)
inline std::string target(const std::string& row) { return row.starts_with("open:") ? row.substr(5) : std::string(); }

// Where the player is: the pages opened on the way, each with the row the cursor comes back to.
class Path {
public:
    const std::string& page() const { return page_; }
    bool nested() const { return !back_.empty(); }
    void open(const std::string& page, int row) { back_.push_back({page_, row}), page_ = page; }
    int back() {  // the row to select on the page shown now
        if (back_.empty()) return 0;
        const Step s = back_.back();
        back_.pop_back(), page_ = s.page;
        return s.row;
    }
    void reset() { back_.clear(), page_ = kFirst; }

private:
    struct Step { std::string page; int row; };
    std::string page_ = kFirst;
    std::vector<Step> back_;
};

// Resolution: Auto (the window's, hostui::set_res_scale(0)), then factors of the game's 1280x720; a factor between two
// shows as the nearest
inline constexpr float kResolutions[] = {0, 1, 1.5f, 2, 3};
inline int resolution_of(bool automatic, float scale) { return automatic ? 0 : scale < 1.25f ? 1 : scale < 1.75f ? 2 : scale < 2.5f ? 3 : 4; }
// Frame rate: Original (30), then the drawn rates
inline constexpr int kFrameRates[] = {30, 60, 90, 120, 240};
inline int frame_rate_of(int fps) { return fps <= 60 ? 1 : fps <= 90 ? 2 : fps <= 120 ? 3 : 4; }
// Camera speed: Slow, Normal, Fast
inline constexpr float kCameraSpeeds[] = {0.75f, 1.0f, 1.5f};
inline int camera_speed_of(float speed) { return speed < 0.9f ? 0 : speed > 1.2f ? 2 : 1; }

// An amount of speed: 1 is the original; the row's steps and its text ("Original", "1.25x", "2x")
inline constexpr float kSpeedStep = 0.25f;
inline std::string speed_text(float v) {
    if (v < 1.001f) return "Original";
    std::string s = std::to_string(int(v * 100 + 0.5f));  // "125"
    s.insert(s.size() - 2, ".");
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
    return s + "x";
}
// Doors: Original, 2x, 3x, 4x, Walk through
inline int door_choice(bool on, bool walk, float times) { return !on ? 0 : walk ? 4 : times < 1.5f ? 0 : int(times + 0.5f) - 1; }

// Mouse speed: Slow, Normal, Fast (degrees the camera turns per point)
inline constexpr float kMouseSpeeds[] = {0.10f, 0.15f, 0.25f};
inline int mouse_speed_of(float degrees) { return degrees < 0.125f ? 0 : degrees > 0.2f ? 2 : 1; }

void register_items();   // after game_settings' own items
bool developer_pages();  // settings.ini developerPages=1 (WWHD_DEVELOPER_PAGES): the Settings window with every setting

}  // namespace player_menu
