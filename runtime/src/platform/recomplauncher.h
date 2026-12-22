// What RecompLauncher tells the programs it starts (its docs/DEVELOPERS.md, "start").
#pragma once
#include <cstdlib>
#include <string_view>

namespace recomplauncher {
inline std::string_view given(const char* name) {
    const char* v = std::getenv(name);
    return v ? std::string_view(v) : std::string_view();
}
inline bool active() { return !given("RECOMPLAUNCHER").empty(); }
// Play was pressed in the launcher's full-screen view
inline bool big_picture() { return given("RECOMPLAUNCHER_MODE") == "bigpicture"; }
inline bool playstation_pad() { return given("RECOMPLAUNCHER_PAD") == "playstation"; }
inline bool xbox_pad() { return given("RECOMPLAUNCHER_PAD") == "xbox"; }
}  // namespace recomplauncher
