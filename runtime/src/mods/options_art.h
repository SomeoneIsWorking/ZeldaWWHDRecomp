// SPDX-License-Identifier: MPL-2.0
// The look of the game's Options window for the port's options page (game_settings_page.h): its boxes composed from the
// window's own pictures, which the driver reads from the game's layout archives (SequenceOption_00, BtnOption_00 and
// BtnMenuArrow_00; nothing of the game is stored by the port). Sizes are those layouts' own: one texel a page unit.
// Pure code (game_settings_page_test); boxes are named "op:<name>@<w>x<h>", and stand_in() names the item menu's box
// (story_notebook_style.h) that takes a box's place while the window's pictures were not read.
#pragma once
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

#include "story_notebook_style.h"

namespace options_art {

using game_glyph::Bitmap;
using story_notebook::style::Canvas;
using Image = guestmods::hud::Image;

struct Art {
    // the window (W_Base_01, its shade W_BaseOL_01): the left top corner, the left and the top edge; the rest mirrored
    Bitmap corner, side, top, shade_corner, shade_side, shade_top, paper;
    // the help's torn ribbon (W_InFrame_00): left top, right top, left bottom, left, right, top, bottom
    Bitmap ribbon[7];
    Bitmap mark;                             // P_Mark_00: Link's face
    Bitmap arrow;                            // P_OptionArrowL_00: the thin arrow beside the value (points up)
    Bitmap rim, plate, cloth, gloss;         // BtnOption_00's plate
    Bitmap scroll, scroll_shadow, scroll_gloss;  // the arrows over and under the list (point right)
    bool complete() const {
        for (const Bitmap* b : {&corner, &side, &top, &shade_corner, &shade_side, &shade_top, &paper, &mark, &arrow, &rim, &plate, &cloth, &gloss,
                                &scroll, &scroll_shadow, &scroll_gloss})
            if (b->width <= 0) return false;
        return std::all_of(std::begin(ribbon), std::end(ribbon), [](const Bitmap& b) { return b.width > 0; });
    }
};

struct Colour { float r, g, b; };
inline Colour mix(Colour a, Colour b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
inline void put(Canvas& cv, int x, int y, Colour c, float alpha) {  // alpha 0..1
    const float px[4] = {c.r, c.g, c.b, alpha * 255.0f};
    cv.over(x, y, px);
}
struct Texel { float l = 0, a = 0; };  // 0..1
inline Texel texel(const Bitmap& b, float u, float v) {
    if (u < 0 || v < 0 || u >= float(b.width) || v >= float(b.height)) return {};
    float c[4];
    story_notebook::style::sample(b, u, v, c);
    return {c[0] / 255.0f, c[3] / 255.0f};
}
inline float wrapped(float v, int size) { return std::fmod(v, float(size)); }

// A window frame's texel at (x, y) of w x h from its left top corner, left and top pieces, turned as the layout turns them
inline Texel frame(const Bitmap& corner, const Bitmap& side, const Bitmap& top, int x, int y, int w, int h) {
    const int cw = std::min(corner.width, w / 2), ch = std::min(corner.height, h / 2);
    const bool right = x >= w - cw, bottom = y >= h - ch;
    const float mx = right ? float(w - 1 - x) : float(x), my = bottom ? float(h - 1 - y) : float(y);
    if ((x < cw || right) && (y < ch || bottom)) {
        if (bottom && !right) return texel(corner, my + 0.5f, mx + 0.5f);  // (the left bottom one is turned a quarter)
        return texel(corner, mx + 0.5f, my + 0.5f);
    }
    if (x < cw || right) return texel(side, mx + 0.5f, wrapped(float(y - ch), side.height) + 0.5f);
    if (y < ch || bottom) return texel(top, wrapped(float(x - cw), top.width) + 0.5f, my + 0.5f);
    return {0, 1};
}

inline float grain(const Art& art, int x, int y) { return texel(art.paper, float(x % art.paper.width) + 0.5f, float(y % art.paper.height) + 0.5f).l; }

inline std::shared_ptr<Image> window(const Art& art, int w, int h) {
    constexpr Colour kDark{154, 199, 116}, kLight{196, 236, 166}, kLine{204, 236, 166}, kShade{0, 128, 0};
    Canvas cv(w, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const Texel edge = frame(art.corner, art.side, art.top, x, y, w, h);
            put(cv, x, y, mix(mix(kDark, kLight, grain(art, x, y)), kLine, edge.l), edge.a);
            const Texel shade = frame(art.shade_corner, art.shade_side, art.shade_top, x, y, w, h);
            const bool middle = shade.l == 0 && shade.a == 1;
            if (!middle) put(cv, x, y, kShade, shade.a * 0.35f * edge.a * (1 - edge.l));
        }
    return cv.image();
}

inline std::shared_ptr<Image> ribbon(const Art& art, int w, int h) {
    constexpr Colour kDark{114, 171, 74}, kLight{152, 208, 112};
    const Bitmap &lt = art.ribbon[0], &rt = art.ribbon[1], &lb = art.ribbon[2], &l = art.ribbon[3], &r = art.ribbon[4], &t = art.ribbon[5],
                 &b = art.ribbon[6];
    const int c = lt.width;
    Canvas cv(w, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const float u = float(x) + 0.5f, v = float(y) + 0.5f, rx = u - float(w - c), by = v - float(h - c);
            const float along_x = wrapped(u - float(c) + float(w), t.width), along_y = wrapped(v - float(c) + float(h), l.height);
            Texel e{1, 1};
            if (y < c) e = x < c ? texel(lt, u, v) : rx >= 0 ? texel(rt, rx, v) : texel(t, along_x, v);
            else if (by >= 0) e = x < c ? texel(lb, u, by) : rx >= 0 ? texel(lb, float(c) - rx, by) : texel(b, along_x, by);
            else if (x < c) e = texel(l, u, along_y);
            else if (rx >= 0) e = texel(r, rx, along_y);
            put(cv, x, y, mix(kDark, kLight, grain(art, x, y)), e.a);
        }
    return cv.image();
}

// The value's plate; `lit`: the selected row's
inline std::shared_ptr<Image> plate(const Art& art, int w, int h, bool lit) {
    constexpr Colour kRimTop{212, 230, 188}, kRimBottom{196, 214, 170}, kRimDark{30, 30, 30};
    Canvas cv(w, h);
    // the shadow's picture reaches a little past the plate to the right and below, as its pane does
    const float pw = float(w) * 328.0f / 340.0f, ph = float(h) * 74.0f / 89.0f, px = float(w) * 3.0f / 340.0f, py = float(h) * 1.5f / 89.0f;
    // the ends keep their shape, the middle stretches
    const auto across = [](float x, float width, const Bitmap& b, float scale) {
        const float cap = std::min(width / 2, float(b.width) * 0.2f * scale), source = cap / scale;
        if (x < cap) return x / scale;
        if (x > width - cap) return float(b.width) - (width - x) / scale;
        return source + (x - cap) * (float(b.width) - 2 * source) / std::max(1.0f, width - 2 * cap);
    };
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const float t = (float(y) + 0.5f) / float(h);
            const Texel rim = texel(art.rim, across(float(x) + 0.5f, float(w), art.rim, float(h) / float(art.rim.height)), t * float(art.rim.height));
            put(cv, x, y, mix(kRimDark, mix(kRimTop, kRimBottom, t), rim.l), rim.a);
            const float bx = float(x) + 0.5f - px, by = float(y) + 0.5f - py;
            if (bx < 0 || by < 0 || bx >= pw || by >= ph) continue;
            const float down = by / ph, u = across(bx, pw, art.plate, ph / float(art.plate.height)), v = down * float(art.plate.height);
            const Texel body = texel(art.plate, u, v), cloth = texel(art.cloth, u, v), gloss = texel(art.gloss, u, v);
            Colour edge = mix({72, 184, 8}, {28, 164, 10}, down), fill = mix({172, 236, 104}, {104, 220, 116}, down);
            if (lit) {  // the selected plate's sheen: yellow at the left top and the right bottom, sea green at the others
                const float along = bx / pw, yellow = (1 - std::fabs(along - down)) * (0.45f + 1.1f * std::fabs(along - 0.5f));
                const float k = std::clamp(yellow, 0.0f, 1.0f);
                fill = mix({126, 226, 156}, {198, 226, 72}, k), edge = mix({96, 208, 140}, {160, 196, 10}, k);
            }
            Colour c = mix(edge, fill, body.l);
            c = mix(c, {c.r * 0.62f, c.g * 0.82f, c.b * 0.62f}, (1 - cloth.l) * body.l);
            c = mix(c, {255, 255, 255}, gloss.l * gloss.a * 0.45f * body.l);
            put(cv, x, y, c, body.a);
        }
    return cv.image();
}

// a picture turned by `turn` (counter-clockwise, radians) about the middle of a w x h canvas, drawn dw x dh
template <class Paint>
void turned(Canvas& cv, const Bitmap& b, float dw, float dh, float turn, float off_x, float off_y, Paint&& paint) {
    const float s = std::sin(turn), c = std::cos(turn);
    for (int y = 0; y < cv.h; y++)
        for (int x = 0; x < cv.w; x++) {
            const float dx = float(x) + 0.5f - float(cv.w) / 2 - off_x, dy = float(y) + 0.5f - float(cv.h) / 2 - off_y;
            const float u = (dx * c - dy * s) / dw + 0.5f, v = (dx * s + dy * c) / dh + 0.5f;
            if (u < 0 || v < 0 || u >= 1 || v >= 1) continue;
            paint(x, y, texel(b, u * float(b.width), v * float(b.height)));
        }
}
inline constexpr float kQuarter = 1.5707963f;

inline std::shared_ptr<Image> thin_arrow(const Art& art, int w, int h, bool right) {
    Canvas cv(w, h);
    turned(cv, art.arrow, 50, 76, right ? -96.0f / 90.0f * kQuarter : 84.0f / 90.0f * kQuarter, 0, 0,
           [&](int x, int y, Texel t) { put(cv, x, y, {255, 255, 255}, t.a); });  // (its shape is its alpha, all of it is white)
    return cv.image();
}

inline std::shared_ptr<Image> scroll_arrow(const Art& art, int w, int h, bool up, bool on) {
    Canvas cv(w, h);
    const float turn = up ? kQuarter : -kQuarter, k = 0.8f;
    turned(cv, art.scroll_shadow, 78 * k, 134 * k, turn, 2, 5, [&](int x, int y, Texel t) { put(cv, x, y, {30, 60, 20}, t.a * 0.8f); });
    turned(cv, art.scroll, 70 * k, 124 * k, turn, 0, 0,
           [&](int x, int y, Texel t) { put(cv, x, y, on ? mix({236, 228, 12}, {250, 250, 236}, t.l) : mix({176, 178, 174}, {200, 204, 196}, t.l), t.a); });
    turned(cv, art.scroll_gloss, 70 * k, 124 * k, turn, 0, 0,
           [&](int x, int y, Texel t) { put(cv, x, y, {255, 255, 255}, t.l * t.a * (on ? 0.9f : 0.3f)); });
    return cv.image();
}

// the yellow brush behind the selected row's label: two strips crossed at 8 degrees (W_ContentCursor_00 / _01)
inline std::shared_ptr<Image> brush(int w, int h) {
    Canvas cv(w, h);
    const float strip_h = 54, tilt = std::min(0.1396f, 26.0f / float(w));
    for (const float turn : {tilt, -tilt}) {
        const float s = std::sin(turn), c = std::cos(turn), half_w = (float(w) / 2 - 4) * c - 2, half_h = strip_h / 2;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                const float dx = float(x) + 0.5f - float(w) / 2, dy = float(y) + 0.5f - float(h) / 2;
                const float u = std::fabs(dx * c - dy * s), v = std::fabs(dx * s + dy * c);
                const float inside = std::clamp(half_w - u + 0.5f, 0.0f, 1.0f) * std::clamp(half_h - v + 0.5f, 0.0f, 1.0f);
                put(cv, x, y, {255, 255, 0}, 0.5f * inside);
            }
    }
    return cv.image();
}

inline std::shared_ptr<Image> face(const Art& art, int w, int h) {
    Canvas cv(w, h);
    turned(cv, art.mark, float(w), float(h), 0, 0, 0, [&](int x, int y, Texel t) { put(cv, x, y, mix({150, 196, 110}, {200, 232, 156}, t.l), t.a * 0.63f); });
    return cv.image();
}

// The box `name` at w x h page units (null: not one of these)
inline std::shared_ptr<Image> compose(const Art& art, const std::string& name, int w, int h) {
    if (!art.complete() || w < 4 || h < 4 || w > 2048 || h > 2048) return nullptr;
    if (name == "op:window") return window(art, w, h);
    if (name == "op:ribbon") return ribbon(art, w, h);
    if (name == "op:plate" || name == "op:plate-on") return plate(art, w, h, name == "op:plate-on");
    if (name == "op:less" || name == "op:more") return thin_arrow(art, w, h, name == "op:more");
    if (name == "op:up" || name == "op:up-off") return scroll_arrow(art, w, h, true, name == "op:up");
    if (name == "op:down" || name == "op:down-off") return scroll_arrow(art, w, h, false, name == "op:down");
    if (name == "op:brush") return brush(w, h);
    if (name == "op:face") return face(art, w, h);
    return nullptr;
}

// the item menu's box in place of one of these ("": left out)
inline std::string stand_in(const std::string& name) {
    if (name == "op:window") return "nb:window";
    if (name == "op:ribbon") return "nb:panel";
    if (name == "op:plate") return "nb:plate";
    if (name == "op:plate-on" || name == "op:brush") return "nb:plate-on";
    return "";
}

}  // namespace options_art
