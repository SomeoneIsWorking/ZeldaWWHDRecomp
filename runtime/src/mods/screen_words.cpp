// SPDX-License-Identifier: MPL-2.0
// Every text the game looks up, reworded once where it lies in memory (screen_words.h).
#include "screen_words.h"

#include <mutex>
#include <unordered_map>

#include "runtime.h"
#include "screen_words_game.h"

namespace mods::screen_words {
namespace {
constexpr uint32_t kHashed = 64;    // bytes at a text's start that tell it from another one loaded there later
constexpr size_t kLongest = 4096;  // units; the game's longest message has under 1500
std::mutex g_mu;
std::unordered_map<uint32_t, uint64_t> g_seen;  // a text's address -> its start

uint32_t end_of_memory(uint32_t text) {
    if (text >= mem::kMem2Start && text < mem::kMem2End) return mem::kMem2End;
    if (text >= mem::kHostStart && text < mem::kFixedStart) return mem::kFixedStart;  // another language's (live_language.cpp)
    return 0;
}
uint64_t start_of(uint32_t text, uint32_t end) {
    uint64_t hash = 0xCBF29CE484222325;
    for (uint32_t i = 0; i < kHashed && text + i < end; ++i) hash = (hash ^ ld8(text + i)) * 0x100000001B3;
    return hash;
}
}  // namespace

void reword_loaded(uint32_t text) {
    const uint32_t end = end_of_memory(text);
    if (!end) return;
    std::lock_guard lock(g_mu);
    const uint64_t start = start_of(text, end);
    const auto [at, fresh] = g_seen.try_emplace(text, start);
    if (!fresh && at->second == start) return;
    const size_t room = (end - text) / 2;
    reword(mem::ptr(text), room < kLongest ? room : kLongest);
    at->second = start_of(text, end);
}

}  // namespace mods::screen_words
