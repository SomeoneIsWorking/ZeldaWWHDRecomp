// SPDX-License-Identifier: MPL-2.0
// message_file.h: a text of one language is found in another's file by its label, whatever its place there.
#include "mods/message_file.h"

#include <cassert>
#include <iostream>

using message_file::Bytes;
namespace {
void put32(Bytes& b, uint32_t v) {
    for (int shift = 24; shift >= 0; shift -= 8) b.push_back(uint8_t(v >> shift));
}
void section(Bytes& file, const char* name, const Bytes& block) {
    file.insert(file.end(), name, name + 4);
    put32(file, uint32_t(block.size()));
    file.resize(file.size() + 8);
    file.insert(file.end(), block.begin(), block.end());
    while (file.size() % 16) file.push_back(0xAB);
}
Bytes msbt(const std::vector<std::pair<std::string, std::string>>& messages) {
    Bytes labels, texts, body;
    put32(labels, 1), put32(labels, uint32_t(messages.size())), put32(labels, 12);
    put32(texts, uint32_t(messages.size()));
    for (uint32_t i = 0; i < messages.size(); ++i) {
        const auto& [label, text] = messages[i];
        labels.push_back(uint8_t(label.size()));
        labels.insert(labels.end(), label.begin(), label.end());
        put32(labels, i);
        put32(texts, uint32_t(4 + messages.size() * 4 + body.size()));
        for (const char ch : text) body.push_back(0), body.push_back(uint8_t(ch));
        body.push_back(0), body.push_back(0);
    }
    texts.insert(texts.end(), body.begin(), body.end());
    Bytes file{'M', 's', 'g', 'S', 't', 'd', 'B', 'n', 0xFE, 0xFF, 0, 0, 1, 3, 0, 2};
    file.resize(0x20);
    section(file, "LBL1", labels), section(file, "TXT2", texts);
    return file;
}
std::string words(const Bytes& text) {
    std::string s;
    for (size_t i = 1; i < text.size() && text[i]; i += 2) s += char(text[i]);
    return s;
}
}  // namespace

int main() {
    message_file::File english, french;
    message_file::Key key, other;
    const Bytes source = msbt({{"T_Back", "Back"}, {"T_Speak", "Speak"}, {"T_Only", "Only"}});
    assert(message_file::parse(source, english, key));
    assert(message_file::parse(msbt({{"T_Speak", "Parler"}, {"T_Back", "Retour"}}), french, other));
    assert(key != other);
    assert(words(*message_file::counterpart(english, 0, french)) == "Retour");
    assert(words(*message_file::counterpart(english, 1, french)) == "Parler");
    assert(!message_file::counterpart(english, 2, french) && !message_file::counterpart(english, 9, french));
    message_file::File cut;
    for (size_t n = 0; n < source.size(); ++n) message_file::parse(Bytes(source.begin(), source.begin() + std::ptrdiff_t(n)), cut, key);
    std::cout << "message_file_test: ok\n";
}
