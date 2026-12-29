// SPDX-License-Identifier: MPL-2.0
// Where things are on the corner map (minimap.cpp): the Great Sea's squares, the dungeons' floors and the way from the
// game's world to its map pictures. Pure code (minimap_places_test).
//
// The behaviour follows the Cemu graphic pack "Minimap HD" by Chironeyes (MIT, (c) 2026 Chironeyes).
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

namespace minimap {

struct Point { float x = 0, y = 0; };

// ---- the Great Sea: 7 x 7 squares of 100000 units, the middle one around (0, 0) ----
inline constexpr float kSquare = 100000.0f;
inline constexpr float kIslandArt = 20000.0f;  // what an island's picture covers, around the island
struct Square {
    int column = 0, row = 0;  // -3..3
    int number() const { return (row + 3) * 7 + column + 4; }  // 1..49, the sea's room
    Point middle() const { return {float(column) * kSquare, float(row) * kSquare}; }
};
inline bool square_at(float x, float z, Square& out) {
    const float column = std::floor(x / kSquare + 0.5f), row = std::floor(z / kSquare + 0.5f);
    if (!(std::fabs(column) <= 3 && std::fabs(row) <= 3)) return false;
    out = {int(column), int(row)};
    return true;
}
// a place on the island's picture, 0..1 from its left top corner; `island` is the island's distance from the square's middle
inline Point on_island(const Square& square, Point island, float x, float z) {
    const Point middle = square.middle();
    return {(x - middle.x - island.x) / kIslandArt + 0.5f, (z - middle.y - island.y) / kIslandArt + 0.5f};
}
inline bool on_picture(Point p) { return p.x >= 0 && p.x <= 1 && p.y >= 0 && p.y <= 1; }

// ---- the dungeons, numbered as the game's floor plans are (DungeonMapFloor_00 to _05) ----
enum Dungeon : int { kNoDungeon = -1, kForsakenFortress, kDragonRoost, kForbiddenWoods, kTowerOfTheGods, kEarthTemple, kWindTemple, kDungeons };
inline Dungeon dungeon_of(std::string_view stage) {
    struct Stage { std::string_view name; Dungeon dungeon; };
    static constexpr Stage kStages[] = {
        {"majroom", kForsakenFortress}, {"ma2room", kForsakenFortress}, {"ma3room", kForsakenFortress}, {"MajyuE", kForsakenFortress},
        {"M_NewD2", kDragonRoost},      {"kindan", kForbiddenWoods},    {"Siren", kTowerOfTheGods},     {"M_Dai", kEarthTemple},
        {"kaze", kWindTemple}};
    for (const Stage& s : kStages)
        if (s.name == stage) return s.dungeon;
    return kNoDungeon;
}
// The later visits' fortress stands turned in the world; the plan drawn is the first visit's
inline bool turned_fortress(std::string_view stage) { return stage == "ma2room" || stage == "ma3room"; }

// ---- floors: 0x80 is 1F, 0x7F is B1 ----
inline constexpr int kFirstFloor = 0x80, kLowestFloor = 0x78, kHighestFloor = 0x88;
inline bool is_floor(int floor) { return floor >= kLowestFloor && floor <= kHighestFloor; }
inline std::string floor_name(int floor) {
    if (!is_floor(floor)) return "";
    return floor >= kFirstFloor ? std::to_string(floor - kFirstFloor + 1) + "F" : "B" + std::to_string(kFirstFloor - floor);
}
// A plan's picture names every floor it belongs to: "MapKaze1F_05^t", "MapKami1F_03_2F_04^t"
inline bool picture_on_floor(std::string_view picture, int floor) {
    const std::string name = floor_name(floor);
    if (name.empty()) return false;
    for (size_t at = picture.find(name); at != std::string_view::npos; at = picture.find(name, at + 1)) {
        const char before = at ? picture[at - 1] : '_';
        const bool starts = before < '0' || before > '9', ends = at + name.size() < picture.size() && picture[at + name.size()] == '_';
        if (starts && ends) return true;
    }
    return false;
}
// The floor under a height between two floors: it changes once the heights a little below and above agree
inline int settled_floor(int shown, int now, int below, int above) {
    if (!is_floor(now)) return shown;
    return !is_floor(shown) || (now == below && now == above) ? now : shown;
}

// ---- from the world to a floor plan's own units (+y up, around the plan's root) ----
inline constexpr float kQuarterTurn = 1.5707963f;
struct Plan {
    Point origin;     // the world place of the plan's root (the stage's DMAP)
    float scale = 0;  // plan units in a world unit
    float turn = 0;   // clockwise about `middle`, radians
    Point middle;
    Point place(float x, float z) const {
        const Point p{(x - origin.x) * scale, (origin.y - z) * scale};
        if (turn == 0) return p;
        const float c = std::cos(turn), s = std::sin(turn), dx = p.x - middle.x, dy = p.y - middle.y;
        return {middle.x + dx * c + dy * s, middle.y - dx * s + dy * c};
    }
};
// The later fortress on the first visit's plan: 0268BCFC and 026893C8 (scale 100F9BC4, cosine and sine 100F9BD0)
inline Plan fortress_plan(Point origin, Point floor_centre) {
    return {origin, 0.026728f, 64.995f / 90.0f * kQuarterTurn, {floor_centre.x + 30.8f, floor_centre.y + 24.8f}};
}

// A picture that points up, turned to a heading of the game (0x10000 a turn, 0 faces south): clockwise radians
inline float up_to_heading(int16_t heading) { return 2 * kQuarterTurn - float(heading) / 32768.0f * 2 * kQuarterTurn; }

// ---- the square on the screen ----
struct Panel {
    float x = 0, y = 0, side = 0;  // inside the frame
    // a whole plan is 500 units wide, as on the GamePad, so every floor keeps its place
    float plan_scale() const { return side * 0.92f / 500.0f; }
    Point plan(Point p) const { return {x + side / 2 + p.x * plan_scale(), y + side / 2 - p.y * plan_scale()}; }
    Point picture(Point p) const { return {x + p.x * side, y + p.y * side}; }
};

}  // namespace minimap
