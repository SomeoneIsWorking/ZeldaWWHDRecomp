// SPDX-License-Identifier: MPL-2.0
// screen_words.h: no message sends the player to a GamePad, and what follows the changed words stays whole.
#include "mods/screen_words.h"

#include <cassert>
#include <string>
#include <vector>

using mods::screen_words::kRules;

namespace {
std::vector<uint8_t> bytes(std::u16string_view text) {
    std::vector<uint8_t> out;
    for (const char16_t ch : text) out.push_back(uint8_t(ch >> 8)), out.push_back(uint8_t(ch));
    return out;
}
std::u16string reworded(std::u16string_view text) {
    std::vector<uint8_t> b = bytes(text);
    b.push_back(0), b.push_back(0);
    mods::screen_words::reword(b.data(), b.size() / 2);
    std::u16string out;
    const size_t size = mods::screen_words::length(b.data(), b.size() / 2);
    for (size_t i = 0; i < size; ++i) out += mods::screen_words::unit(b.data(), i);
    return out;
}
}  // namespace

int main() {
    using namespace std::literals;
    for (const auto& rule : kRules) {
        assert(rule.to.size() <= rule.from.size());  // written over the game's own text
        assert(rule.to.find(u"GamePad") == rule.to.npos);
    }
    // the colour code's parameter is a zero, and a pause follows the words that go
    const auto colour = u"\x0E\0\3\2\0"sv, wait = u"\x0E\1\6\2\x0F"sv;
    const std::u16string before = u"First, open your " + std::u16string(colour) + u"Map on the Wii U GamePad,\n" + std::u16string(wait) + u"and then";
    const std::u16string after = u"First, open your " + std::u16string(colour) + u"Map,\n" + std::u16string(wait) + u"and then";
    assert(reworded(before) == after);
    assert(reworded(after) == after);
    const auto other = u"This is where the Wii U GamePad is chosen."sv;
    assert(reworded(other) == other);
}
