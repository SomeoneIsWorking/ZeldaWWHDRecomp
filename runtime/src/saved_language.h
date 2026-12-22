// SPDX-License-Identifier: MPL-2.0
// The console language chosen for the next start, in settings.ini (game_languages.h reads what a start runs with).
#pragma once
#include <cstdlib>
#include <string>

#include "game_languages.h"
#include "overlay/hostui.h"

namespace saved_language {
inline int language() {
    std::string v;
    if (hostui::get("language", v) && !v.empty()) {
        const int l = std::atoi(v.c_str());
        if (l >= 0 && l < game_lang::kLanguages) return l;
    }
    return 1;
}
// the region of the saved language when it comes from a language source (kNoRegion: the game's own)
inline int region() {
    std::string v;
    if (hostui::get("language_region", v)) {
        const int r = game_lang::region_from_code(v);
        if (r != game_lang::kUsa) return r;
    }
    return game_lang::kNoRegion;
}
inline void save(int language, int region) {  // main thread
    hostui::set("language", std::to_string(language));
    hostui::set("language_region", game_lang::region_code(region));
}
}  // namespace saved_language
