// SPDX-License-Identifier: MPL-2.0
// A message file of the game (MSBT, big-endian UTF-16) by label and index, for showing its texts in another language
// while the game runs (live_language.cpp). Pure: message_file_test.
#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace message_file {

using Bytes = std::vector<uint8_t>;

struct File {
    std::vector<std::string> labels;  // by index
    std::vector<Bytes> texts;         // by index, with the control codes and the terminator
    std::map<std::string, uint32_t> index;
};

// What tells one file from another: the labels' block, then where each text starts. Neither changes when the port
// alters a control code inside a text (msbt_waits.h).
using Key = Bytes;

inline uint32_t be16(const Bytes& b, size_t at) { return at + 2 <= b.size() ? uint32_t(b[at]) << 8 | b[at + 1] : 0; }
inline uint32_t be32(const Bytes& b, size_t at) { return be16(b, at) << 16 | be16(b, at + 2); }

// A malformed file gives false.
inline bool parse(const Bytes& b, File& file, Key& key) {
    file = {}, key.clear();
    if (b.size() < 0x20 || std::memcmp(b.data(), "MsgStdBn", 8) != 0 || b[8] != 0xFE || b[9] != 0xFF || b[0x0C] != 1) return false;
    size_t labels = 0, labels_size = 0, texts = 0, texts_size = 0;
    uint32_t sections = be16(b, 0x0E);
    for (size_t at = 0x20; sections > 0 && at + 16 <= b.size(); --sections) {
        const size_t size = be32(b, at + 4);
        if (size > b.size() - at - 16) return false;
        if (std::memcmp(&b[at], "LBL1", 4) == 0) labels = at + 16, labels_size = size;
        else if (std::memcmp(&b[at], "TXT2", 4) == 0) texts = at + 16, texts_size = size;
        at = (at + 16 + size + 15) & ~size_t(15);
    }
    if (!labels || !texts || labels_size < 4 || texts_size < 4) return false;
    const uint32_t count = be32(b, texts);
    if (count > (texts_size - 4) / 4) return false;
    const auto part = [&b](size_t at, size_t size) { return Bytes(b.begin() + std::ptrdiff_t(at), b.begin() + std::ptrdiff_t(at + size)); };
    key = part(labels, labels_size);
    const Bytes table = part(texts, 4 + size_t(count) * 4);
    key.insert(key.end(), table.begin(), table.end());
    for (uint32_t i = 0; i < count; ++i) {
        const size_t from = be32(table, 4 + size_t(i) * 4), to = i + 1 < count ? be32(table, 8 + size_t(i) * 4) : texts_size;
        if (from > to || to > texts_size) return false;
        Bytes text = part(texts + from, to - from);
        text.push_back(0), text.push_back(0);
        file.texts.push_back(std::move(text));
    }
    file.labels.resize(count);
    const uint32_t groups = be32(b, labels);
    for (uint32_t g = 0; g < groups && 4 + (size_t(g) + 1) * 8 <= labels_size; ++g) {
        const uint32_t in_group = be32(b, labels + 4 + size_t(g) * 8);
        size_t at = be32(b, labels + 8 + size_t(g) * 8);
        for (uint32_t i = 0; i < in_group && at < labels_size; ++i) {
            const size_t length = b[labels + at];
            if (at + 1 + length + 4 > labels_size) return false;
            const uint32_t index = be32(b, labels + at + 1 + length);
            if (index < count) {
                file.labels[index].assign(reinterpret_cast<const char*>(&b[labels + at + 1]), length);
                file.index[file.labels[index]] = index;
            }
            at += 1 + length + 4;
        }
    }
    return true;
}

// The text of `other` for the label that `file` has at `index`; null when it has none.
inline const Bytes* counterpart(const File& file, uint32_t index, const File& other) {
    if (index >= file.labels.size() || file.labels[index].empty()) return nullptr;
    const auto found = other.index.find(file.labels[index]);
    return found == other.index.end() ? nullptr : &other.texts[found->second];
}

}  // namespace message_file
