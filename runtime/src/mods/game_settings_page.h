// The port's options page: what the item menu's Options button opens, in the look and the measures of the game's own
// Options window (SequenceOption_00, options_art.h). Pure code: input in, draw commands out; the driver
// (game_settings_page.cpp) stands in for the game's window, plays the menu sounds, applies the changes (game_settings.h)
// and hands the commands to the HUD layer.
//
//   A list    a label and its value on a plate; Up / Down (the left stick too, with repeat), Left / Right change the
//             value (a number steps), A steps on, or opens the row's page.
//   Buttons   a page of nothing but buttons (the first one) shows them in two columns, as the item menu's own.
//   B goes back a page, and from the first one closes; + closes. Touch: a tap on a row selects it, on its value changes
//   it (left half: down), on a button opens it, on a prompt does what it says.
// Coordinates: a 1280 x 720 page (fit_to_screen scales it to the GamePad's 854 x 480).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "guest_hud.h"
#include "story_notebook_font.h"
#include "story_notebook_style.h"

struct Cpu;
namespace input { struct PadState; }

namespace game_settings_page {

using guestmods::hud::Command;

inline constexpr uint32_t kPadA = 0x8000, kPadB = 0x4000, kPadUp = 0x0200, kPadDown = 0x0100, kPadLeft = 0x0800,
                          kPadRight = 0x0400, kPadL = 0x0020, kPadR = 0x0010, kPadZL = 0x0080, kPadPlus = 0x0008;

// The game's window in page units: the window, the ribbon with the help, the labels' right edge, the plates' middle
inline constexpr float kWinX = 85, kWinY = 22, kWinW = 990, kWinH = 646;
inline constexpr float kRibbonX = 224, kRibbonY = 529, kRibbonW = 910, kRibbonH = 174, kHelpW = 850, kHelpX = 679, kHelpY = 621;
inline constexpr float kLabelX = 466, kLabelW = 352, kPlateX = 770, kPlateW = 340, kPlateH = 89;
inline constexpr float kLabelSize = 40, kValueSize = 38, kHelpSize = 32, kTitleSize = 36, kPromptSize = 28;
// five rows where the game's window has four, a little closer together
inline constexpr unsigned kRowsShown = 5;
inline constexpr float kRowY = 138, kRowPitch = 72, kRowScale = 0.82f, kUpY = 72, kDownY = 490, kSideArrow = 240;
// the buttons' two columns
inline constexpr int kColumns = 2, kMostButtons = 8;
inline constexpr float kButtonX[kColumns] = {345, 815}, kButtonY = 152, kButtonPitch = 90, kButtonW = 400;
inline constexpr float kPromptX = 1181, kPromptAY = 48, kPromptBY = 116;
inline constexpr float kTapSlop = 24;

inline constexpr uint32_t kInk = 0x003800FF, kInkSoft = 0x3C6B2EFF, kInkDim = 0x7C8A6CFF, kWhite = 0xFFFFFFFF,
                          kRule = 0xA9D08AFF, kArrowFill = 0x2F7A16FF, kArrowRim = 0xF4FFE4FF;
inline constexpr uint32_t kLabelEdge = 0x5E9A3CFF, kPlateInk = 0x0A5A0AFF, kPlateGlow = 0xC8F0A8FF, kPromptEdge = 0x1E6FD0FF;

inline const std::string kBold = story_notebook::font::kBold;
inline std::string bold(const std::string& s) { return kBold + s; }

// One row as the driver gives it (from game_settings.h)
struct Row {
    std::string id, label, value, help;
    bool number = false, toggle = false, choice = false, action = false, submenu = false, enabled = true;
    bool stepped() const { return number || choice; }        // Left / Right step it
    bool button() const { return action && value.empty(); }  // its label stands on the plate
};

struct Input {
    uint32_t buttons = 0;  // VPAD bits (the Wii U's A / B / ...: the face layout is applied before)
    float lx = 0, ly = 0;
    bool touch = false;
    float x = 0, y = 0;    // page coordinates
    float dt = 0;          // seconds since the last input
};

enum class Sound : uint8_t { None, Cursor, Change, Decide, Cancel, Tab, Open, Close, Blocked };

struct Action {
    Sound sound = Sound::None;
    std::string id;     // the row to change
    int direction = 0;  // -1 / +1, 0: toggle (A)
    bool closed = false;
    bool back = false;  // B on a nested page: one page back
};

inline float ease_out(float t) { t = std::clamp(t, 0.0f, 1.0f); return 1 - (1 - t) * (1 - t) * (1 - t); }
inline bool inside(float x, float y, float bx, float by, float bw, float bh) { return x >= bx && x < bx + bw && y >= by && y < by + bh; }
inline bool within(float x, float y, float cx, float cy, float r) { return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r; }

class Page {
public:
    float (*measure)(const std::string& text, float size) = nullptr;  // the game's font, when loaded
    bool nested = false;  // the page was opened from another one: B goes back to it, + closes
    // the page's own words (the driver translates them: game_settings_text.h)
    struct Texts { std::string title = "Options", change = "Change", back = "Close"; } texts;

    bool open() const { return open_; }
    bool shown() const { return open_ || fade_ > 0.0f; }  // the page, or its fade out, is on screen
    int selected() const { return selected_; }

    void show() { open_ = true, touch_ = false, hold_buttons(); }
    void hide() { open_ = false; }
    void gone() { open_ = false, fade_ = 0; }  // at once: the screen under it is another one
    void select(int row) { selected_ = std::max(0, row), top_ = 0, glide_ = 1; }
    // buttons and stick directions held now act only after their release
    void hold_buttons() { held_ = ~0u; }

    static bool buttons(const std::vector<Row>& rows) {
        return !rows.empty() && rows.size() <= size_t(kMostButtons) && std::all_of(rows.begin(), rows.end(), [](const Row& r) { return r.button(); });
    }

    Action input(const Input& in, const std::vector<Row>& rows) {
        Action act;
        uint32_t stick = 0;  // the stick as the cross
        if (in.ly > 0.5f) stick |= kPadUp;
        if (in.ly < -0.5f) stick |= kPadDown;
        if (in.lx < -0.5f) stick |= kPadLeft;
        if (in.lx > 0.5f) stick |= kPadRight;
        held_ &= in.buttons | stick;
        const uint32_t live = in.buttons & ~held_, pressed = live & ~prev_;
        prev_ = live;
        const int count = int(rows.size());
        selected_ = count ? std::clamp(selected_, 0, count - 1) : 0;
        const uint32_t fire = repeated((live | (stick & ~held_)) & (kPadUp | kPadDown | kPadLeft | kPadRight), in.dt);
        if (pressed & kPadPlus) return close(act);
        if (pressed & kPadB) return leave(act);
        const bool grid = buttons(rows);
        if (count) {
            const Row& row = rows[size_t(selected_)];
            const int step = grid ? kColumns : 1;
            if (fire & kPadUp) move(act, selected_ - step, count);
            else if (fire & kPadDown) move(act, selected_ + step, count);
            else if (grid && (fire & kPadLeft) && selected_ % kColumns > 0) move(act, selected_ - 1, count);
            else if (grid && (fire & kPadRight) && selected_ % kColumns < kColumns - 1) move(act, selected_ + 1, count);
            else if (!grid && (fire & (kPadLeft | kPadRight)) && !row.action) change(act, row, (fire & kPadLeft) ? -1 : +1);
            else if (pressed & kPadA) change(act, row, row.stepped() ? +1 : 0);
        }
        if (selected_ < int(top_)) top_ = unsigned(selected_);
        if (selected_ >= int(top_ + kRowsShown)) top_ = unsigned(selected_) - kRowsShown + 1;
        if (track_touch(in)) tapped(act, rows, grid);
        return act;
    }

    void tick(float dt) {
        fade_ = std::clamp(fade_ + (open_ ? dt : -dt) / 0.16f, 0.0f, 1.0f);
        time_ += dt, glide_ = std::min(1.0f, glide_ + dt / 0.10f);
    }

    std::vector<Command> draw(const std::vector<Row>& rows) const {
        std::vector<Command> out;
        out.push_back(rect(0, 0, 1280, 720, 0x101810A8));
        out.push_back(box("op:window", kWinX, kWinY, kWinW, kWinH));
        out.push_back(box("op:face", 129, 554, 80, 70));
        out.push_back(box("op:ribbon", kRibbonX, kRibbonY, kRibbonW, kRibbonH));
        edged(out, kWinX + 62, kUpY, kTitleSize, texts.title, 420, Align::Left, kLabelEdge);
        if (buttons(rows)) draw_buttons(out, rows);
        else draw_list(out, rows);
        if (!rows.empty()) {
            const std::vector<std::string> lines = wrap(rows[size_t(std::min<int>(selected_, int(rows.size()) - 1))].help, kHelpSize, kHelpW, 3);
            const float line_h = lines.size() > 2 ? 38 : 41;
            for (size_t i = 0; i < lines.size(); i++)
                edged(out, kHelpX, kHelpY + line_h * (float(i) - float(lines.size() - 1) / 2), kHelpSize, lines[i], kHelpW, Align::Middle, 0x4E8A34FF, 1);
        }
        prompt(out, kPromptAY, true, texts.change);
        prompt(out, kPromptBY, false, texts.back);
        const float shown = ease_out(fade_);
        for (Command& c : out) {
            c.rgba = (c.rgba & 0xFFFFFF00u) | uint32_t(std::lround(float(c.rgba & 0xFF) * shown));
            if (c.w < 1280) c.y += (1 - shown) * 24;
        }
        return out;
    }

private:
    enum class Align : uint8_t { Left, Middle, Right };
    bool open_ = false;
    int selected_ = 0;
    unsigned top_ = 0;
    uint32_t prev_ = 0, held_ = 0, dirs_ = 0;
    float repeat_ = 0, time_ = 0, fade_ = 0, glide_ = 1, glide_from_ = 0;
    bool touch_ = false;
    float down_x_ = 0, down_y_ = 0, in_x_ = 0, in_y_ = 0;

    uint32_t repeated(uint32_t dirs, float dt) {  // the menus' repeat (0.35 s, then every 0.12 s)
        uint32_t fire = dirs & ~dirs_;
        if (dirs && dirs == dirs_) {
            repeat_ += dt;
            if (repeat_ >= 0.35f) fire = dirs, repeat_ -= 0.12f;
        } else {
            repeat_ = 0;
        }
        dirs_ = dirs;
        return fire;
    }
    void move(Action& act, int to, int count) {
        if (to < 0 || to >= count || to == selected_) return;
        glide_from_ = row_y(selected_), glide_ = 0, selected_ = to, act.sound = Sound::Cursor;
    }
    Action& leave(Action& act) {
        if (!nested) return close(act);
        act.back = true, act.sound = Sound::Cancel;
        return act;
    }
    Action& close(Action& act) {
        open_ = false, act.closed = true, act.sound = Sound::Close;
        return act;
    }
    static void change(Action& act, const Row& r, int direction) {
        if (!r.enabled) { act.sound = Sound::Blocked; return; }
        act.id = r.id, act.direction = direction, act.sound = r.submenu ? Sound::Decide : Sound::Change;
    }
    bool track_touch(const Input& in) {  // true: a tap (released near where it began)
        if (in.touch && !touch_) down_x_ = in.x, down_y_ = in.y;
        if (in.touch) in_x_ = in.x, in_y_ = in.y;
        const bool tap = !in.touch && touch_ && within(in_x_, in_y_, down_x_, down_y_, kTapSlop);
        touch_ = in.touch;
        return tap;
    }
    void tapped(Action& act, const std::vector<Row>& rows, bool grid) {
        const int count = int(rows.size());
        const auto on_prompt = [&](float y) { return inside(in_x_, in_y_, kPromptX - 95, y - 32, 190, 66); };
        if (on_prompt(kPromptBY)) { leave(act); return; }
        if (!count) return;
        if (on_prompt(kPromptAY)) { change(act, rows[size_t(selected_)], rows[size_t(selected_)].stepped() ? +1 : 0); return; }
        if (grid) {
            for (int i = 0; i < count; i++)
                if (inside(in_x_, in_y_, button_x(i) - kButtonW / 2, button_y(i) - kButtonPitch / 2, kButtonW, kButtonPitch))
                    selected_ = i, change(act, rows[size_t(i)], 0);
            return;
        }
        if (rows.size() > kRowsShown)
            for (const int way : {-1, +1})
                if (inside(in_x_, in_y_, kPlateX - 70, (way < 0 ? kUpY : kDownY) - 32, 140, 64)) {
                    move(act, std::clamp(selected_ + way * int(kRowsShown), 0, count - 1), count);
                    return;
                }
        for (unsigned i = 0; i < kRowsShown && top_ + i < rows.size(); i++) {
            if (!inside(in_x_, in_y_, kWinX, kRowY + kRowPitch * (float(i) - 0.5f), kWinW, kRowPitch)) continue;
            const int index = int(top_ + i);
            const Row& r = rows[size_t(index)];
            const bool was_selected = index == selected_;
            move(act, index, count);
            if (was_selected || in_x_ >= kPlateX - kSideArrow - 45) change(act, r, r.stepped() ? (in_x_ < kPlateX ? -1 : +1) : 0);
            return;
        }
    }

    float row_y(int index) const { return kRowY + kRowPitch * float(index - int(top_)); }
    static float button_x(int i) { return kButtonX[i % kColumns]; }
    static float button_y(int i) { return kButtonY + kButtonPitch * float(i / kColumns); }

    // a plate centred on (x, y) with its text; `s` its size against the game's
    void plate(std::vector<Command>& out, float x, float y, float w, float s, const std::string& label, bool selected, bool enabled) const {
        const float k = selected ? 1.18f : 1.0f, bw = selected ? w * 1.16f : w, bh = kPlateH * s * k;
        Command b = box(selected ? "op:plate-on" : "op:plate", x - bw / 2 + 3, y - bh / 2 + 4, bw, bh);
        if (!enabled) b.rgba = 0xFFFFFF80;
        out.push_back(b);
        const float size = kValueSize * s * k * 1.1f, fit = std::min(1.0f, (bw - 44) / std::max(1.0f, width(label, size)));
        const float tw = width(label, size * fit), tx = x - tw / 2, ty = y - size * fit / 2;
        out.push_back(text(tx + 1.5f, ty + 1.5f, size * fit, kPlateGlow, label));
        out.push_back(text(tx, ty, size * fit, enabled ? kPlateInk : kInkDim, label));
    }
    void brackets(std::vector<Command>& out, float x, float y, float w, float s) const {
        const float b = 5 + 2 * std::sin(time_ * 5.6f), bw = w * 1.16f, bh = kPlateH * s * 1.18f * 0.84f;
        out.push_back(box("nb:cursor", x - bw / 2 - b, y - bh / 2 - b, bw + 2 * b, bh + 2 * b));
    }
    void draw_buttons(std::vector<Command>& out, const std::vector<Row>& rows) const {
        const int on = std::clamp(selected_, 0, int(rows.size()) - 1);
        for (int i = 0; i < int(rows.size()); i++)
            if (i != on) plate(out, button_x(i), button_y(i), kButtonW * 0.92f, 0.9f, rows[size_t(i)].label, false, rows[size_t(i)].enabled);
        plate(out, button_x(on), button_y(on), kButtonW * 0.92f, 0.9f, rows[size_t(on)].label, true, rows[size_t(on)].enabled);
        brackets(out, button_x(on), button_y(on), kButtonW * 0.92f, 0.9f);
    }
    void draw_list(std::vector<Command>& out, const std::vector<Row>& rows) const {
        if (rows.size() > kRowsShown) {
            out.push_back(box(top_ ? "op:up" : "op:up-off", kPlateX - 62, kUpY - 40, 124, 80));
            out.push_back(box(top_ + kRowsShown < rows.size() ? "op:down" : "op:down-off", kPlateX - 62, kDownY - 40, 124, 80));
        }
        for (const bool selected : {false, true})  // the selected row over the others
            for (unsigned i = 0; i < kRowsShown && top_ + i < rows.size(); i++) {
                const Row& r = rows[top_ + i];
                if ((int(top_ + i) == selected_) != selected) continue;
                const float y = kRowY + kRowPitch * float(i);
                if (!r.button()) {
                    const float fit = std::min(1.0f, kLabelW / std::max(1.0f, width(bold(r.label), kLabelSize))), w = width(bold(r.label), kLabelSize * fit);
                    if (selected) out.push_back(box("op:brush", kLabelX - w - 12, y - 41, w + 24, 82));
                    edged(out, kLabelX, y, kLabelSize * fit, r.label, kLabelW, Align::Right, kLabelEdge, 2, r.enabled ? kWhite : 0xE4EED8FF);
                }
                plate(out, kPlateX, y, kPlateW, kRowScale, r.button() ? r.label : r.value, selected, r.enabled);
                if (!selected) continue;
                brackets(out, kPlateX, glide_ < 1 ? glide_from_ + (y - glide_from_) * ease_out(glide_) : y, kPlateW, kRowScale);
                if (r.action || !r.enabled) continue;
                const float sway = 4 * std::sin(time_ * 5.6f);
                out.push_back(box("op:less", kPlateX - kSideArrow - 45 - sway, y - 45, 90, 90));
                out.push_back(box("op:more", kPlateX + kSideArrow - 45 + sway, y - 45, 90, 90));
            }
    }
    // text with an edge of its own, centred on y
    void edged(std::vector<Command>& out, float x, float y, float size, const std::string& s, float most, Align align, uint32_t edge, float reach = 2,
               uint32_t ink = kWhite) const {
        const float fit = std::min(1.0f, most / std::max(1.0f, width(bold(s), size))), z = size * fit, w = width(bold(s), z);
        const float left = align == Align::Left ? x : align == Align::Right ? x - w : x - w / 2, top = y - z / 2;
        static constexpr float kAround[][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1.6f}, {1, 1.6f}};
        for (const auto& d : kAround) out.push_back(text(left + d[0] * reach, top + d[1] * reach, z, edge, bold(s)));
        out.push_back(text(left, top, z, ink, bold(s)));
    }
    void prompt(std::vector<Command>& out, float y, bool a, const std::string& what) const {
        constexpr float kGlyph = 46;
        out.push_back(text(kPromptX - kGlyph / 2, y - kGlyph / 2 - 8, kGlyph, kWhite, a ? story_notebook::font::kGlyphA : story_notebook::font::kGlyphB));
        edged(out, kPromptX, y + 18, kPromptSize, what, 184, Align::Middle, kPromptEdge);
    }
    // `text` in lines of at most `w` page units (at most `max_lines`; the last one cut with "...")
    std::vector<std::string> wrap(const std::string& text, float size, float w, size_t max_lines) const {
        std::vector<std::string> lines;
        std::string line;
        size_t i = 0;
        while (i < text.size()) {
            size_t j = text.find(' ', i);
            if (j == std::string::npos) j = text.size();
            const std::string word = text.substr(i, j - i);
            const std::string next = line.empty() ? word : line + " " + word;
            if (!line.empty() && width(next, size) > w) {
                lines.push_back(line);
                line = word;
                if (lines.size() == max_lines) break;
            } else {
                line = next;
            }
            i = j + 1;
        }
        if (lines.size() < max_lines && !line.empty()) {
            lines.push_back(line);
            line.clear();
        }
        if (i < text.size() || !line.empty()) {  // cut: the last line ends with "..."
            std::string& last = lines.back();
            while (!last.empty() && width(last + "...", size) > w) {  // whole words (or whole UTF-8 characters)
                const size_t space = last.rfind(' ');
                if (space != std::string::npos && space > 0) last.resize(space);
                else {  // the last character: its continuation bytes, then its lead byte
                    unsigned char c;
                    do c = static_cast<unsigned char>(last.back()), last.pop_back();
                    while (!last.empty() && (c & 0xC0) == 0x80);
                }
            }
            last += "...";
        }
        return lines;
    }
    float width(const std::string& s, float size) const {
        if (measure) return measure(s, size);
        size_t n = 0;
        for (char c : s) n += (c & 0xC0) != 0x80;
        return float(n) * size * 0.45f;
    }

public:
    // the page's drawing pieces (also for the pages opened from a row: Detail below)
    static Command rect(float x, float y, float w, float h, uint32_t rgba) {
        Command c;
        c.kind = Command::Rect, c.x = x, c.y = y, c.w = w, c.h = h, c.rgba = rgba;
        return c;
    }
    static Command text(float x, float y, float size, uint32_t rgba, std::string s) {
        Command c;
        c.kind = Command::Text, c.x = x, c.y = y, c.size = size, c.rgba = rgba, c.text = std::move(s);
        return c;
    }
    static Command circle(float x, float y, float r, uint32_t rgba, bool filled, float t = 2) {
        Command c;
        c.kind = filled ? Command::Circle : Command::CircleOutline, c.x = x, c.y = y, c.size = r, c.rgba = rgba, c.thickness = t;
        return c;
    }
    static Command line(float x0, float y0, float x1, float y1, uint32_t rgba, float t) {
        Command c;
        c.kind = Command::Line, c.x = x0, c.y = y0, c.w = x1 - x0, c.h = y1 - y0, c.rgba = rgba, c.thickness = t;
        return c;
    }
    static Command box(const char* name, float x, float y, float w, float h) {
        Command c;
        c.kind = Command::Picture, c.x = x, c.y = y, c.w = w, c.h = h, c.rgba = 0xFFFFFFFF;
        c.text = std::string(name) + "@" + std::to_string(int(std::lround(w))) + "x" + std::to_string(int(std::lround(h)));
        return c;
    }
};

// A page of its own opened from an Action row (Game progress, Achievements): it takes the page's place in the
// same window until it closes (B), then the rows come back. Pure (input in, draw commands out), like Page.
class Detail {
public:
    virtual ~Detail() = default;
    // act.closed: back to the rows
    virtual Action input(const Input& in) = 0;
    virtual void tick(float dt) { (void)dt; }
    // in page units; `measure` is the game's font when loaded
    virtual std::vector<Command> draw(float (*measure)(const std::string&, float)) const = 0;
};
// A row's page: open_detail(id) from the row's set() (any thread) opens the page that make() builds at the
// driver's next read (game thread). make() returns null when there is nothing to show (no file loaded).
void register_detail(const std::string& id, std::function<std::unique_ptr<Detail>()> make);
void open_detail(const std::string& id);
// A picture sheet the pages draw parts of: a picture command whose text is "gs:sheet:<name>" with its UVs (any
// thread; null removes it). The driver makes its image in the HUD store when it is first drawn.
void set_sheet(const std::string& name, std::shared_ptr<const guestmods::hud::Image> image);

// The driver (game_settings_page.cpp). execute() takes the place of the game's Options window (hook of toOptionExecute);
// pad() runs once per GamePad read (VPADRead, game thread, `c` the reading thread for the game's fonts and sounds);
// mute() on the Pro Controller's reads.
void pad(input::PadState& p, Cpu* c);
void mute(input::PadState& p);
bool page_open();  // the page has the controller
bool item_menu_open();  // the item menu stands still and has the controller (game thread)
bool on_tv();      // and is drawn on the TV
void toggle();     // any thread: the Settings shortcut opens the page over what is shown, or closes it
void close();      // any thread
// any thread: the page closes, and the item menu under it; then `then` runs once on the main thread
void close_menu_then(std::function<void()> then);

}  // namespace game_settings_page
