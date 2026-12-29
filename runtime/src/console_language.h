#pragma once
#include <cstdint>
// The Wii U language in effect: the one selected at startup, including pack availability/source fallback, or the one
// changed to in play.
uint32_t console_language();
void set_console_language(uint32_t language);  // changed in play (mods/live_language.h)
