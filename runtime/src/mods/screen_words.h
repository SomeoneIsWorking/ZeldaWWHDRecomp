// SPDX-License-Identifier: MPL-2.0
// The game's messages that send the player to the Wii U GamePad or ask for a touch, worded for a pad and one picture.
// The words are the US disc's; a text that reads otherwise stays as it is. Pure: screen_words_test.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace mods::screen_words {

struct Rule {
    std::u16string_view in;  // words of the message it belongs to
    std::u16string_view from;
    std::u16string_view to;  // as many line breaks as `from` where lines follow (a box holds four), and never longer
};

inline constexpr Rule kRules[] = {
    {u"touch\nand slide items", u"\nUsing the GamePad, you can also touch\nand slide items to set them!", u""},
    {u"mystical trinket", u"Touch its icon", u"Pick its icon"},
    {u"by tapping the ", u"You can view it by tapping the ", u"You can view it on the "},
    {u"on the Wii U GamePad and even see rooms", u"on the Wii U GamePad and even see rooms", u"and even see rooms"},
    {u"One needs only to look at the", u"\nWii U GamePad screen to see", u"\nItems screen to see"},
    {u"habit of tapping the ", u"habit of tapping the ", u"habit of using the "},
    {u"If you get lost at sea", u"select MAP displayed on\nthe Wii U GamePad to open", u"select MAP on\nthe Items screen to open"},
    {u"First, open your ", u" on the Wii U GamePad,", u","},
    {u"Look at the Wii U GamePad.", u"Look at the Wii U GamePad.", u" "},

    {u"Avec le Wii U GamePad, il", u"\n\n\nAvec le Wii U GamePad, il vous suffit de\ntoucher un objet et de le faire glisser vers\nun bouton pour l'assigner!", u""},
    {u"Touchez-la à l'", u"Touchez-la à l'", u"Activez-la à l'"},
    {u"Consultez la carte sur", u"Consultez la carte sur le Wii U GamePad.", u"Consultez-la sur l'écran des cartes."},
    {u"Tu peux les voir sur", u"Tu peux les voir sur le Wii U GamePad.", u"Tu peux les voir dans l'inventaire."},
    {u"l'habitude de toucher ", u"l'habitude de toucher ", u"l'habitude de choisir "},
    {u"Lorsque tu joues sur", u"Lorsque tu joues sur le Wii U GamePad,", u"Pour ouvrir l'inventaire,"},
    {u"sélectionne Cartes sur", u"sélectionne Cartes sur le Wii U GamePad", u"sélectionne Cartes dans l'inventaire"},
    {u"Quand tu chercheras ton trésor", u" sur le Wii U GamePad", u""},
    {u"Regardez le Wii U GamePad.", u"Regardez le Wii U GamePad.", u" "},

    {u"También puedes tocar", u"\n\n\nTambién puedes tocar y deslizar\nlos objetos en el GamePad\npara asignarlos.", u""},
    {u"toca su icono", u"toca su icono", u"usa su icono"},
    {u"¡Consúltalo en el", u"¡Consúltalo en el Wii U GamePad!", u"¡Míralo en la pantalla de mapas!"},
    {u"Puedes verlas en cualquier", u"Puedes verlas en cualquier momento\nen el GamePad.", u"Puedes verlas siempre\nen el inventario."},
    {u"Si juegas con un GamePad", u"Si juegas con un GamePad, oprime ", u"Para abrirla, oprime "},
    {u"abre la pantalla de\nmapas", u"mapas, en el Wii U GamePad, para", u"mapas para"},
    {u"Abre el ", u" en el Wii U GamePad.", u"."},
    {u"Mira el Wii U GamePad.", u"Mira el Wii U GamePad.", u" "},
};

inline char16_t unit(const uint8_t* text, size_t at) { return char16_t(text[at * 2] << 8 | text[at * 2 + 1]); }

// The size of a text in 16-bit units, without its end; the zeroes inside a control code's parameters do not end it.
inline size_t length(const uint8_t* text, size_t most) {
    constexpr size_t kCode = 4, kEndCode = 3;
    size_t at = 0;
    while (at < most && unit(text, at) != 0) {
        const char16_t ch = unit(text, at);
        if (ch == 0x0E) {
            if (at + kCode > most) return most;
            at += kCode + unit(text, at + 3) / 2;
        } else {
            at += ch == 0x0F ? kEndCode : 1;
        }
    }
    return at < most ? at : most;
}

inline size_t find(const uint8_t* text, size_t size, std::u16string_view words) {
    for (size_t at = 0; at + words.size() <= size; ++at) {
        size_t same = 0;
        while (same < words.size() && unit(text, at + same) == words[same]) ++same;
        if (same == words.size()) return at;
    }
    return std::u16string_view::npos;
}

// Rewords a text (big-endian UTF-16 with the game's control codes) where it lies. True when something changed.
inline bool reword(uint8_t* text, size_t most) {
    size_t size = length(text, most);
    if (size == most) return false;
    bool changed = false;
    for (const Rule& rule : kRules) {
        if (find(text, size, rule.in) == std::u16string_view::npos) continue;
        const size_t at = find(text, size, rule.from);
        if (at == std::u16string_view::npos) continue;
        const auto put = [text](size_t to, char16_t ch) { text[to * 2] = uint8_t(ch >> 8), text[to * 2 + 1] = uint8_t(ch); };
        for (size_t i = 0; i < rule.to.size(); ++i) put(at + i, rule.to[i]);
        const size_t less = rule.from.size() - rule.to.size();
        for (size_t i = at + rule.to.size(); i + less < size; ++i) put(i, unit(text, i + less));
        for (size_t i = size - less; i < size; ++i) put(i, 0);
        size -= less;
        changed = true;
    }
    return changed;
}

}  // namespace mods::screen_words
