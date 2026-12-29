// SPDX-License-Identifier: MPL-2.0
// The game's language, changed while it runs (live_language.h). The languages of one disc differ only in their message
// files; fonts and layouts are the same. The game keeps the files it loaded at the start, and every text it looks up in
// them (0273A2E8, message_fallback.cpp) is answered from the chosen language's file, by label. Text boxes that already
// show something are set again with the message they hold.
#include "live_language.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <iterator>
#include <map>
#include <mutex>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "../console_language.h"
#include "../game_files.h"
#include "../game_languages.h"
#include "../hle/language_pack.h"
#include "game_layouts.h"
#include "guest_addr.h"
#include "item_icons.h"
#include "message_file.h"
#include "mods.h"
#include "msbt_waits.h"
#include "runtime.h"

extern "C" __attribute__((weak)) void f_02704384_orig(Cpu*) { fatal("live_language: the text box's 02704384 is not hooked in this build"); }
extern "C" __attribute__((weak)) void f_020022E4_orig(Cpu*) { fatal("live_language: the text box's end 020022E4 is not hooked in this build"); }
extern "C" __attribute__((weak)) void f_026F4174_orig(Cpu*) { fatal("live_language: the text cut into letters 026F4174 is not hooked in this build"); }

namespace live_language {
namespace {
using message_file::Bytes;
using message_file::File;
using message_file::Key;

const uint32_t kSetLabel = GC(0x02704384);  // hdTextPane_c::setLabel(box, work, grow)
const uint32_t kStartAt = GC(0x025F6ECC);   // start a box's text over (work, first character, letters shown)
constexpr uint32_t kBoxVtable = 0x8, kBoxWork = 0x23C;
constexpr uint32_t kWorkSet = 0x8, kWorkIndex = 0x118;    // the message a box holds
constexpr uint32_t kWorkShown = 0x654;
constexpr uint32_t kPartText = 0xC;
// a loaded message file: its sections, and which of them have the labels and the texts
constexpr uint32_t kSections = 0xC, kLabelSection = 0x10, kTextSection = 0x14;
constexpr uint32_t kSettingLanguage = 0x14, kSaveOptions = 0x12F0;

struct Pack {
    std::map<std::string, File> files;  // by archive name
    std::map<Key, std::string> by_key;
};

std::atomic<int> g_wanted{-1};
std::atomic<bool> g_active{false};  // another language than the one the game loaded
std::mutex g_mu;                    // everything below
std::map<std::string, Pack> g_packs;  // by path, read once
const Pack* g_loaded = nullptr;       // the game's own
const Pack* g_chosen = nullptr;
struct Match {
    const File *from = nullptr, *to = nullptr;
};
std::unordered_map<uint32_t, Match> g_matches;                          // by the address of the loaded texts
std::map<std::tuple<const File*, uint32_t, uint8_t>, uint32_t> g_texts;  // the texts put into guest memory
std::unordered_map<uint32_t, uint32_t> g_boxes;                         // the text boxes that hold a message -> their class
std::string g_loaded_path;
int g_loaded_language = -1;

const Pack& read(const std::string& path) {
    const auto [at, fresh] = g_packs.try_emplace(path);
    if (!fresh) return at->second;
    game_files::Stream stream(path);
    const Bytes data((std::istreambuf_iterator<char>(stream)), {});
    const std::string ending = "_msbt.szs";
    for (const auto& [name, archive] : item_icons::read_sarc(data)) {
        if (name.size() <= ending.size() || name.compare(name.size() - ending.size(), ending.size(), ending) != 0) continue;
        for (const auto& [member, bytes] : item_icons::read_sarc(item_icons::yaz0_decode(archive))) {
            File file;
            Key key;
            if (!message_file::parse(bytes, file, key)) continue;
            at->second.files[member] = std::move(file);
            at->second.by_key.emplace(std::move(key), member);
        }
    }
    return at->second;
}

// the address of a section's contents; 12 bytes before it is its size
uint32_t section(uint32_t msbt, uint32_t which) { return ld32(ld32(msbt + kSections) + ld32(msbt + which) * 16); }

Match match(uint32_t msbt) {
    const uint32_t texts = section(msbt, kTextSection);
    if (const auto known = g_matches.find(texts); known != g_matches.end()) return known->second;
    Key key;
    const auto take = [&key](uint32_t at, uint32_t size) {
        constexpr uint32_t kMost = 1u << 22;
        for (uint32_t i = 0; size < kMost && i < size; ++i) key.push_back(ld8(at + i));
    };
    const uint32_t labels = section(msbt, kLabelSection);
    take(labels, ld32(labels - 12)), take(texts, 4 + ld32(texts) * 4);
    Match found;
    if (const auto name = g_loaded->by_key.find(key); name != g_loaded->by_key.end())
        if (const auto other = g_chosen->files.find(name->second); other != g_chosen->files.end())
            found = {&g_loaded->files.at(name->second), &other->second};
    if (!found.to) LOG("[language] a loaded message file (%u texts) is in no pack; its texts stay as they are", ld32(texts));
    return g_matches[texts] = found;
}

// The text with what the switches "instant text" and "no pauses" change in it, as in the files the game loaded.
Bytes with_switches(const Bytes& text, uint8_t kinds) {
    if (!kinds) return text;
    const auto put32 = [](Bytes& b, uint32_t v) {
        for (int shift = 24; shift >= 0; shift -= 8) b.push_back(uint8_t(v >> shift));
    };
    const std::string magic = "MsgStdBn";
    Bytes file(magic.begin(), magic.end());  // a message file with this one text
    const uint32_t block = 8 + uint32_t(text.size());
    file.insert(file.end(), {0xFE, 0xFF, 0, 0, 1, 3, 0, 1, 0, 0});
    put32(file, 0x30 + block);
    file.resize(0x20);
    file.insert(file.end(), {'T', 'X', 'T', '2'});
    put32(file, block);
    file.resize(0x30);
    put32(file, 1), put32(file, 8);
    file.insert(file.end(), text.begin(), text.end());
    mods::msbt::Saved saved;
    mods::msbt::patch(file.data(), file.size(), saved, kinds);
    return {file.begin() + 0x38, file.end()};
}

uint32_t in_guest(const File* file, uint32_t index, const Bytes& text) {
    const uint8_t kinds = uint8_t((mods::no_text_pauses() ? mods::msbt::kWaits : 0) | (mods::instant_text() ? mods::msbt::kInstantOff : 0));
    uint32_t& at = g_texts[{file, index, kinds}];
    if (at) return at;
    const Bytes bytes = with_switches(text, kinds);
    at = mem::host_alloc(uint32_t(bytes.size()), 4);
    for (size_t i = 0; i < bytes.size(); ++i) st8(at + uint32_t(i), bytes[i]);
    return at;
}

void set_boxes_again(Cpu* c) {
    std::vector<std::pair<uint32_t, uint32_t>> boxes;
    {
        std::lock_guard lock(g_mu);
        boxes.assign(g_boxes.begin(), g_boxes.end());
    }
    int set = 0;
    for (const auto& [box, type] : boxes) {
        const uint32_t messages = ld32(box + kBoxWork + kWorkSet);
        if (ld32(box + kBoxVtable) != type || !messages || ld32(box + kBoxWork + kWorkIndex) >= ld32(messages + 4)) continue;
        guest_call(c, kStartAt, {box + kBoxWork, 0, ld32(box + kBoxWork + kWorkShown)});
        guest_call(c, kSetLabel, {box, box + kBoxWork, 1});
        ++set;
    }
    LOG("[language] %d text boxes set again", set);
}

void change(int language) {
    const auto started = std::chrono::steady_clock::now();
    std::lock_guard lock(g_mu);
    if (!g_loaded) {
        g_loaded_path = game_layouts::pack_path(), g_loaded_language = int(console_language());
        g_loaded = &read(g_loaded_path);
    }
    const std::string path = language == g_loaded_language ? g_loaded_path : hle_fs::language_pack(game_lang::installed_pack(language));
    g_chosen = &read(path);
    g_matches.clear();
    g_active = g_chosen != g_loaded;
    game_layouts::note_open(game_lang::installed_pack(language), path);
    set_console_language(uint32_t(language));
    LOG("[language] %s in play: %zu message files (%lld ms)", game_lang::name(language), g_chosen->files.size(),
        static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count()));
}
}  // namespace

void choose(int language) { g_wanted = language; }

void logic_step(Cpu* c) {
    // test aid: WWHD_TEST_LANGUAGE=<logic step>:<language> makes a choice then
    static const char* const test = getenv("WWHD_TEST_LANGUAGE");
    static int steps = 0;
    if (test && ++steps == std::atoi(test)) choose(std::atoi(std::strchr(test, ':') + 1));
    const int language = g_wanted.exchange(-1);
    if (language < 0 || language == int(console_language()) || game_layouts::pack_path().empty()) return;
    try {
        change(language);
    } catch (const std::exception& e) {
        LOG("[language] %s could not be read: %s", game_lang::name(language), e.what());
        return;
    }
    if (const uint32_t setting = ld32(GD(0x101F4BAC))) st32(setting + kSettingLanguage, uint32_t(language));
    if (const uint32_t save = ld32(GD(0x101F84DC))) st8(save + kSaveOptions + 4, uint8_t(game_lang::options_language(language)));
    set_boxes_again(c);
}

uint32_t text(uint32_t original, uint32_t msbt, uint32_t index) {
    if (!g_active.load(std::memory_order_relaxed) || !original) return original;
    std::lock_guard lock(g_mu);
    const Match files = match(msbt);
    if (!files.to) return original;
    const Bytes* other = message_file::counterpart(*files.from, index, *files.to);
    return other ? in_guest(files.to, files.to->index.at(files.from->labels[index]), *other) : original;
}

}  // namespace live_language

// hdTextPane_c::setLabel(box, work, grow): a box that holds its message itself is remembered
extern "C" void hook_02704384(Cpu* c) {
    using namespace live_language;
    if (c->r[4] == c->r[3] + kBoxWork) {
        std::lock_guard lock(g_mu);
        g_boxes[c->r[3]] = ld32(c->r[3] + kBoxVtable);
    }
    f_02704384_orig(c);
}

// the end of a text box (its base class's destructor, which every kind of box goes through)
extern "C" void hook_020022E4(Cpu* c) {
    {
        std::lock_guard lock(live_language::g_mu);
        live_language::g_boxes.erase(c->r[3]);
    }
    f_020022E4_orig(c);
}

// hdWindow_load(part, ...): the game over and boat race screens cut a text into letters, each with its own animation, and
// hide its box. Its length stays what it was until the screen is made again.
extern "C" void hook_026F4174(Cpu* c) {
    const uint32_t part = c->r[3];
    f_026F4174_orig(c);
    std::lock_guard lock(live_language::g_mu);
    live_language::g_boxes.erase(ld32(part + live_language::kPartText));
}
