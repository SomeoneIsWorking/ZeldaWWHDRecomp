// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <cstdint>

namespace mods::screen_words {

// Rewords the text at a guest address the first time it is looked up. Any guest thread.
void reword_loaded(uint32_t text);

}  // namespace mods::screen_words
