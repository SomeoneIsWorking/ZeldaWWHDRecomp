// SPDX-License-Identifier: MPL-2.0
#include "cutscene_skip_hint.h"

#include <string>

#include "../input_map.h"
#include "console_language.h"
#include "cutscene_skip_host.h"
#include "game_prompt.h"
#include "game_settings_text.h"

namespace mods {
namespace {
game_prompt::Prompt g_prompt("port:cutscene-skip", "skip");
}
void show_cutscene_skip_hint(Cpu* c) {
    if (!cutscene_skip_hint()) {
        g_prompt.drop();
        return;
    }
    std::string line = game_settings_text::tr("Hold {button} to skip", console_language());
    const std::string mark = "{button}";
    line.replace(line.find(mark), mark.size(), input_map::skip_button_name());
    g_prompt.show(c, line, 1280.0f, 670.0f, 1.0f, game_prompt::window_screen());
}
}  // namespace mods
