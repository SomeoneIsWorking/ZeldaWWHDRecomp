// SPDX-License-Identifier: MPL-2.0
// The player's menu (plan docs/plans/0002): a short first page and a few short pages behind it, shown by the item
// menu's settings page (game_settings_page.h). Its rows are items of game_settings.h under the pages' names; the
// long tabs of every setting stay for the developer pages.
#pragma once
#include <string>
#include <vector>

namespace player_menu {

inline constexpr const char* kFirst = "menu";
struct PageName { const char *id, *title; };
inline constexpr PageName kPages[] = {
    {kFirst, "Settings"}, {"menu.picture", "Picture"}, {"menu.controls", "Controls"}, {"menu.buttons-page", "Change buttons"},
    {"menu.faster", "Faster Link"}, {"menu.more", "More"}, {"mods", "Mods"},
};
inline const char* title(const std::string& page) {
    for (const PageName& p : kPages)
        if (page == p.id) return p.title;
    return "Settings";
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

// Picture quality: how sharp the game is drawn, and how far it may drop while the graphics chip cannot keep up
struct Quality { float scale, least; };
inline constexpr Quality kQualities[] = {{1.5f, 0.5f}, {2.0f, 0.75f}, {1.0f, 0.5f}};  // Automatic, Sharper, Longer battery
inline int quality_of(float scale) { return scale > 1.75f ? 1 : scale < 1.25f ? 2 : 0; }
// Camera speed: Slow, Normal, Fast
inline constexpr float kCameraSpeeds[] = {0.75f, 1.0f, 1.5f};
inline int camera_speed_of(float speed) { return speed < 0.9f ? 0 : speed > 1.2f ? 2 : 1; }

// Mouse speed: Slow, Normal, Fast (degrees the camera turns per point)
inline constexpr float kMouseSpeeds[] = {0.10f, 0.15f, 0.25f};
inline int mouse_speed_of(float degrees) { return degrees < 0.125f ? 0 : degrees > 0.2f ? 2 : 1; }

void register_items();   // after game_settings' own items
bool developer_pages();  // settings.ini developerPages=1 (WWHD_DEVELOPER_PAGES): the tabs of every setting instead

}  // namespace player_menu
