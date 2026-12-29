// SPDX-License-Identifier: MPL-2.0
// The minimap (minimap.h, docs/minimap.md). It reads the game and never writes to it: the save says which squares, maps
// and compasses Link has, the stage where the doors and chests are; the pictures come from the game's layout archives.
#include "minimap.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "../overlay/hostui.h"
#include "game_layouts.h"
#include "game_look.h"
#include "game_prompt.h"
#include "guest_addr.h"
#include "guest_hud.h"
#include "guest_mods.h"
#include "hud_visibility.h"
#include "minimap_places.h"
#include "mods.h"
#include "play_context.h"
#include "runtime.h"
#include "story_notebook_game.h"
#include "story_notebook_page.h"  // fit_to_screen

namespace minimap {
namespace {
using guestmods::hud::Command;
using guestmods::hud::Handle;

// ---- the game ----
namespace fn {
constexpr uint32_t kArrived = 0x025B8568;      // dSv_player_map_c::isSaveArriveGrid(map, square)
constexpr uint32_t kDungeonItem = 0x025B9100;  // dSv_memBit_c::isDungeonItem(bits, item)
constexpr uint32_t kChestOpen = 0x025B8C74;    // dSv_memBit_c::isTbox(bits, chest)
constexpr uint32_t kVisited = 0x025B9020;      // dSv_memBit_c::isVisitedRoom(bits, room)
constexpr uint32_t kStageChest = 0x02520864;   // dComIfGs_isStageTbox(stage, chest)
constexpr uint32_t kStageMap = 0x025208F8;     // dComIfGs_isStageMap(stage)
constexpr uint32_t kStageCompass = 0x0252097C; // dComIfGs_isStageCompass(stage)
constexpr uint32_t kFloor = 0x0258DC48;        // dMap_GetFloorNo(stage, height)
constexpr uint32_t kRoomFloor = 0x0258DBF4;    // dMap_GetFloorNo_WithRoom(room, height)
constexpr uint32_t kWind = 0x0257DACC;         // dKyw_get_wind_angle()
constexpr uint32_t kRoomData = 0x025C11DC;     // dStage_roomControl_c::getStatusRoomDt(control, room)
constexpr uint32_t kChests = 0x025C4734;       // the stage's chests
constexpr uint32_t kDoors = 0x025C4740;        // the stage's doors
constexpr uint32_t kPartner = 0x02656970;      // Medli or Makar beside Link
constexpr uint32_t kAll[] = {kArrived, kDungeonItem, kChestOpen, kVisited, kStageChest, kStageMap, kStageCompass,
                             kFloor,   kRoomFloor,   kWind,      kRoomData, kChests,    kDoors,    kPartner};
}  // namespace fn
const bool g_available = std::all_of(std::begin(fn::kAll), std::end(fn::kAll), [](uint32_t f) { return guest_code_unchanged(f) != 0; });

constexpr uint32_t kStage = 0x5150, kStageInfo = 0x48, kStageMapData = 0x74;  // play: dStage_stageDt_c
constexpr uint32_t kRoomControl = 0x51CC, kLink = 0x5B34;
constexpr uint32_t kActorPosition = 0x314, kActorRoom = 0x326, kActorHeading = 0x32A;
constexpr uint32_t kSaveMap = 0xE4, kSaveDungeon = 0x798;
constexpr int kFortressSave = 2;  // Forsaken Fortress in the save's stages
enum DungeonItem : uint32_t { kMapItem = 0, kCompassItem = 1, kBossBeaten = 3 };

bool object(uint32_t p, uint32_t bytes = 0x40) { return (p & 3) == 0 && p >= mem::kMem2Start && p <= mem::kMem2End - bytes; }
float real(uint32_t at) { return u32_as_f32(ld32(at)); }
uint32_t play() { return GD(0x1046F0B0); }
uint32_t play_word(uint32_t offset) { return ld32(play() + GI(offset)); }

class Game {
public:
    explicit Game(const Cpu* c) : cpu_(*c) {}
    uint32_t ask(uint32_t function, uint32_t a = 0, uint32_t b = 0) { return guest_call(&cpu_, GC(function), {a, b}); }
    int floor_of(uint32_t function, uint32_t where, float height) {
        cpu_.f[1].ps0 = cpu_.f[1].ps1 = height;
        return int(guest_call(&cpu_, GC(function), {where}) & 0xFF);
    }
    int floor(float height) { return floor_of(fn::kFloor, play() + GI(kStage), height); }
    Cpu* cpu() { return &cpu_; }
    int room_floor(uint32_t room, float height) { return floor_of(fn::kRoomFloor, room, height); }

private:
    Cpu cpu_;
};

struct Actor {
    float x = 0, y = 0, z = 0;
    int16_t heading = 0;
    int room = -1;
};
Actor read_actor(uint32_t at) {
    return {real(at + kActorPosition), real(at + kActorPosition + 4), real(at + kActorPosition + 8), int16_t(ld16(at + kActorHeading)),
            int8_t(ld8(at + kActorRoom))};
}

// ---- what a dungeon's floor shows ----
struct Mark {
    Point at;  // the world's x and z
    int16_t heading = 0;
};
struct Room {
    std::string picture;
    Point at;
    float w = 0, h = 0;
    int room = -1;
};
struct Floor {
    std::string stage;
    Dungeon dungeon = kNoDungeon;
    int floor = -1;
    bool has_map = false, has_compass = false;
    Plan plan;
    float height_offset = 0;
    std::vector<Room> rooms;
    std::string name;  // "2F" as the game writes it
    // looked up again now and then
    uint64_t visited = 0;
    std::vector<Mark> doors, chests;
    std::optional<Mark> boss;
    Point boss_offset;  // plan units
};

// The game's table of a dungeon's plan: {the plan's room, its floor, the dungeon's room} each
struct RoomTable { uint32_t at, count; };
constexpr RoomTable kRoomTables[kDungeons] = {{0x100F10B0, 10}, {0x100F1594, 21}, {0x100F1AB4, 27}, {0x100F2064, 22}, {0x100F2594, 22}, {0x100F2ABC, 18}};

std::string two_digits(int n) { return {char('0' + n / 10 % 10), char('0' + n % 10)}; }

void read_rooms(Floor& f) {
    const std::string layout = "DungeonMapFloor_" + two_digits(f.dungeon) + "/";
    const RoomTable& table = kRoomTables[f.dungeon];
    std::map<int, std::pair<int, int>> known;  // the plan's room: its floor and the dungeon's room
    for (uint32_t i = 0; i < table.count; i++) {
        const uint32_t entry = GD(table.at) + 12 * i;
        known[int(ld32(entry))] = {int(ld32(entry + 4)), int(ld32(entry + 8))};
    }
    for (int i = 0; i < 40; i++) {
        game_layouts::Pane pane;
        if (!game_layouts::pane(layout + "P_Room_" + two_digits(i), pane) || pane.kind != "pic1") continue;
        const auto row = known.find(i);
        if (!picture_on_floor(pane.texture, f.floor) && (row == known.end() || row->second.first != f.floor)) continue;
        // (P_Room_01's colours for all: the entrance's own are dark)
        f.rooms.push_back({layout + pane.texture + "#P_Room_01", {pane.x, pane.y}, pane.width, pane.height, row == known.end() ? -1 : row->second.second});
    }
}

bool read_plan(Floor& f) {
    const uint32_t stage = play() + GI(kStage), info = ld32(stage + kStageInfo), data = ld32(stage + kStageMapData);
    const uint32_t entry = object(data) ? ld32(data + 4) : 0;
    if (!object(entry)) return false;
    const Point origin{real(entry), real(entry + 4)};
    const float world = real(entry + 8);
    if (!(world > 0)) return false;
    if (const uint32_t kind = object(info) ? ld32(info + 0xC) >> 16 & 7 : 0; kind == 3 || kind == 6) f.height_offset = real(entry + 12);
    if (turned_fortress(f.stage)) {
        game_layouts::Pane centre;
        game_layouts::pane("DungeonMapFloor_00/N_FloorCenter_00", centre);
        f.plan = fortress_plan(origin, {centre.x, centre.y});
        return true;
    }
    // how wide the game's own map is against its picture (hdDungeonMap_c +0x3AC)
    float width = 1.68919f;
    const uint32_t scene = ld32(GD(0x101F8344)), menus = object(scene, 0x220) ? ld32(scene + 0x218) : 0;
    const uint32_t map = object(menus) ? ld32(menus + 0x2C) : 0;
    if (object(map, 0x3B0))
        if (const float w = real(map + 0x3AC); w > 0.1f && w < 10) width = w;
    f.plan = {origin, width / world, 0, {}};
    return true;
}

void read_doors(Game& game, Floor& f, bool boss_waits) {
    constexpr uint32_t kRecord = 36;
    f.doors.clear(), f.boss.reset();
    const uint32_t list = game.ask(fn::kDoors), count = object(list) ? ld32(list) : 0;
    for (uint32_t i = 0; i < std::min(count, 128u); i++) {
        const uint32_t at = list + 4 + kRecord * i, kind = ld8(at + 28);
        if (game.floor(real(at + 16)) != f.floor) continue;
        const Mark door{{real(at + 12), real(at + 20)}, int16_t(ld16(at + 26))};
        f.doors.push_back(door);
        const std::string name(reinterpret_cast<const char*>(mem::ptr(at)), 6);
        if (boss_waits && (name == "door20" || (name == "door12" && (kind == 9 || kind == 12)))) f.boss = door;
    }
    const uint32_t offsets = GD(0x104926EC) + 8 * uint32_t(f.dungeon);  // where the boss's picture stands beside its door
    f.boss_offset = {real(offsets), real(offsets + 4)};
}

void read_chests(Game& game, Floor& f, uint32_t bits, uint32_t records, uint32_t count) {
    constexpr uint32_t kRecord = 32;
    for (uint32_t i = 0; i < std::min(count, 128u); i++) {
        const uint32_t at = records + kRecord * i, params = ld32(at + 8), number = params >> 7 & 31, kind = params & 127;
        if (number == 15 || number == 16) continue;  // (not a treasure of the map)
        if ((kind == 7 || kind == 8 ? game.ask(fn::kStageChest, 1, number) : game.ask(fn::kChestOpen, bits, number)) != 0) continue;
        if (game.room_floor(ld16(at + 24) & 63, real(at + 16)) == f.floor) f.chests.push_back({{real(at + 12), real(at + 20)}, 0});
    }
}

// the parts Link changes: rooms he saw, chests he opened, the map and the compass
void refresh(Game& game, Floor& f, uint32_t bits, int room) {
    const bool fortress = f.dungeon == kForsakenFortress;
    const auto has = [&](DungeonItem item, uint32_t stage_function) {
        return (fortress ? game.ask(stage_function, kFortressSave) : game.ask(fn::kDungeonItem, bits, item)) != 0;
    };
    f.has_map = has(kMapItem, fn::kStageMap), f.has_compass = has(kCompassItem, fn::kStageCompass);
    if (!f.has_map) return;
    f.visited = 0;
    for (const Room& r : f.rooms)
        if (r.room >= 0 && r.room < 64 && game.ask(fn::kVisited, bits, uint32_t(r.room)) != 0) f.visited |= uint64_t(1) << r.room;
    read_doors(game, f, f.has_compass && game.ask(fn::kDungeonItem, bits, kBossBeaten) == 0);
    f.chests.clear();
    if (!f.has_compass) return;
    if (const uint32_t list = game.ask(fn::kChests); object(list)) read_chests(game, f, bits, list + 4, ld32(list));
    const uint32_t data = game.ask(fn::kRoomData, play() + GI(kRoomControl), uint32_t(room));
    if (const uint32_t list = object(data, 0x44) ? ld32(data + 0x40) : 0; object(list) && object(ld32(list + 4))) read_chests(game, f, bits, ld32(list + 4), ld32(list));
}

// ---- pictures ----
constexpr const char *kOwner = "port:minimap", *kWindArrow = "wind";
constexpr const char *kFace = "DungeonMapLink_00/MapLinkS_00^l", *kPointer = "DungeonMapLink_00/MapDirectionArrow_00^t#P_Direction_00";
constexpr const char *kBoat = "Map_00/MapShip_00^t", *kDoor = "DungeonMapDoor_00/MapDoor_00^t#P_Door_00";
constexpr const char *kChest = "DungeonMapTreasure_00/MapTreasure_00^t#P_Treasure_00", *kBoss = "DungeonMapBoss_00/MapBossIcon_00^q";
constexpr const char *kMedli = "DungeonMapMedley_00/MapMedleyS_00^q", *kMakar = "DungeonMapMakore_00/MapMakoreS_00^q";

// a white arrow with a dark edge, pointing up
game_layouts::Image wind_arrow() {
    constexpr int kSide = 64;
    game_layouts::Image image;
    image.width = image.height = kSide;
    image.rgba.assign(size_t(kSide) * kSide * 4, 0);
    const auto inside = [](float x, float y, float edge) {  // from the middle
        const bool head = y >= -26 - edge && y <= 0 + edge && std::fabs(x) <= (y + 26) * 0.7f + 1.4f * edge;
        return head || (y > 0 && y <= 26 + edge && std::fabs(x) <= 6 + edge);
    };
    for (int y = 0; y < kSide; y++)
        for (int x = 0; x < kSide; x++) {
            int white = 0, any = 0;
            for (int s = 0; s < 16; s++) {
                const float px = float(x) + (float(s % 4) + 0.5f) / 4 - kSide / 2, py = float(y) + (float(s / 4) + 0.5f) / 4 - kSide / 2;
                white += inside(px, py, 0), any += inside(px, py, 3.5f);
            }
            uint8_t* px = &image.rgba[size_t(y * kSide + x) * 4];
            px[0] = px[1] = px[2] = any ? uint8_t(255 * white / any) : 0, px[3] = uint8_t(255 * any / 16);
        }
    return image;
}

// The pictures of the place shown, each made once; a few a step, so a new floor does not hold the game up
class Pictures {
public:
    void begin_step(const std::string& place) {
        auto& store = guestmods::hud::store();
        const uint64_t generation = store.state_generation();
        if (generation != generation_) handles_.clear(), generation_ = generation;  // a state was loaded: the store forgot them
        if (place != place_) {
            for (const auto& [name, handle] : handles_)
                if (handle) store.release(kOwner, handle);
            handles_.clear(), place_ = place;
        }
        store.raise_image_quota(kOwner, guestmods::hud::kMaxPortImages);
        store.raise_pixel_quota(kOwner, 2 * guestmods::hud::kMaxPixels);
        left_ = 3;
    }
    Handle get(const std::string& name) {
        const auto known = handles_.find(name);
        if (known != handles_.end()) return known->second;
        if (left_-- <= 0) return 0;
        game_layouts::Image image;
        std::string error;
        if (name == kWindArrow) image = wind_arrow();
        else if (!game_layouts::texture(name, image, error)) LOG("[minimap] no picture %s: %s", name.c_str(), error.c_str());
        const Handle handle = image.rgba.empty() ? 0 : guestmods::hud::store().create_image(kOwner, image.width, image.height, image.width * 4, image.rgba.data(), image.rgba.size());
        return handles_[name] = handle;
    }

private:
    std::map<std::string, Handle> handles_;
    std::string place_;
    uint64_t generation_ = 0;
    int left_ = 0;
};

// ---- drawing ----
class Drawing {
public:
    std::vector<Command> commands;
    Panel panel;
    float unit = 1;  // the markers' size

    void picture(const std::string& name, Point middle, float w, float h, float turn = 0, uint32_t rgba = 0xFFFFFFFF) {
        Command m;
        m.kind = Command::Picture, m.text = name, m.rotation = turn, m.rgba = rgba;
        m.x = middle.x - w / 2, m.y = middle.y - h / 2, m.w = w, m.h = h;
        commands.push_back(m);
    }
    void rect(Command::Kind kind, float grow, float line, uint32_t rgba) {
        Command m;
        m.kind = kind, m.thickness = line, m.rgba = rgba;
        m.x = panel.x - grow, m.y = panel.y - grow, m.w = m.h = panel.side + 2 * grow;
        commands.push_back(m);
    }
    void open() { rect(Command::Rect, 0, 1, 0x00000066), rect(Command::ClipPush, 0, 1, 0xFFFFFFFF); }
    void close() {
        rect(Command::ClipPop, 0, 1, 0xFFFFFFFF);
        rect(Command::RectOutline, 1.5f, 5, 0x2B3A34FF), rect(Command::RectOutline, 1.5f, 2, 0xF4FFE4FF);
    }
    void person(const char* face, Point at, int16_t heading, float size = 26) {  // the face and, beside it, where it looks
        const float turn = up_to_heading(heading), away = size * 0.66f * unit;
        picture(kPointer, {at.x + away * std::sin(turn), at.y - away * std::cos(turn)}, size * 0.76f * unit, size * 0.5f * unit, turn);
        picture(face, at, size * unit, size * unit);
    }
    void text(const std::string& line, float right, float top, float size, float width) {
        Command m;
        m.kind = Command::Text, m.text = line, m.size = size;
        m.x = right - width, m.y = top;
        for (const Point off : {Point{-1.5f, 0}, Point{1.5f, 0}, Point{0, -1.5f}, Point{0, 1.5f}}) {
            Command edge = m;
            edge.x += off.x, edge.y += off.y, edge.rgba = 0x2B3A34FF;
            commands.push_back(edge);
        }
        commands.push_back(m);
    }
};

class Minimap {
public:
    Size size() {
        load();
        return Size(size_.load());
    }
    void set_size(Size size) {
        load();
        size_ = size;
        hostui::post([size] { hostui::set("minimap", std::to_string(int(size))); });
    }
    void step(Cpu* c) {
        const Size size = this->size();
        if (size == kOff || !g_available || downloaded_mod()) return drop();
        std::vector<Command> now;
        if (visible()) now = compose(c, size);
        if (now.empty()) {
            shown_ = std::max(0.0f, shown_ - kFade);
            if (shown_ == 0) return drop();
        } else {
            shown_ = std::min(1.0f, shown_ + kFade), last_ = std::move(now);
        }
        draw(last_);
    }

private:
    static constexpr float kFade = 0.2f;  // of a logic step

    void load() {
        std::call_once(loaded_, [this] {
            std::string saved;
            if (const char* test = std::getenv("WWHD_MINIMAP")) saved = test;
            else hostui::get("minimap", saved);
            if (saved == "0" || saved == "1" || saved == "2") size_ = saved[0] - '0';
        });
    }
    bool downloaded_mod() {  // the mod with the same map draws it itself
        std::call_once(mods_read_, [this] {
            for (const auto& mod : guestmods::enabled_mods()) downloaded_mod_ |= mod.id == "hd-minimap";
        });
        return downloaded_mod_;
    }
    void drop() {
        if (!drawn_) return;
        guestmods::hud::store().drop(kOwner);
        drawn_ = false, shown_ = 0, last_.clear();
    }
    static bool visible() {
        using namespace mods::playctx;
        if (game_prompt::window_screen() == 1 && !mods::one_screen_off_tv()) return false;  // the GamePad's own picture has the map
        if (mods::game_ui_hides_hud(mods::game_ui_now()) || ld8(play() + GI(kNextStageEnable)) != 0) return false;
        return (play_word(kPlayerStatus0) & (kSt0FirstPerson | kSt0Telescope)) == 0 && (play_word(kPlayerStatus1) & (kSt1Conduct | kSt1PictoAim)) == 0;
    }
    std::vector<Command> compose(Cpu* c, Size size) {
        const uint32_t controlled = play_word(mods::playctx::kPlayer), save = ld32(GD(0x101F84DC));
        if (!object(controlled, 0x400) || !object(save, 0x1000)) return {};
        const char* name = reinterpret_cast<const char*>(mem::ptr(play() + GI(mods::playctx::kStage)));
        const std::string stage(name, strnlen(name, 8));
        Game game(c);
        const Actor who = read_actor(controlled);
        Drawing d;
        const float side = size == kLarge ? 300.0f : 190.0f;
        const bool aboard = (play_word(mods::playctx::kPlayerStatus0) & mods::playctx::kSt0ShipRide) != 0;
        d.unit = size == kLarge ? 1.25f : 1.0f;
        d.panel = {16, 720 - 24 - side - (aboard && stage == "sea" ? 110.0f : 0.0f), side};  // aboard the boat's compasses are below
        if (stage == "sea") return sea(game, d, who, save, aboard);
        const Dungeon dungeon = dungeon_of(stage);
        return dungeon == kNoDungeon ? std::vector<Command>() : dungeon_floor(game, d, who, save, controlled, stage, dungeon);
    }
    std::vector<Command> sea(Game& game, Drawing& d, const Actor& who, uint32_t save, bool aboard) {
        Square square;
        if (!square_at(who.x, who.z, square) || game.ask(fn::kArrived, save + kSaveMap, uint32_t(square.number() - 1)) == 0) return {};
        Point island;
        if (!island_offset(square, island)) return {};
        const Point at = on_island(square, island, who.x, who.z);
        if (!on_picture(at)) return {};
        static constexpr char kHex[] = "0123456789abcdef";
        const std::string number = {kHex[square.number() >> 4], kHex[square.number() & 15]};
        // enlarged: the game's picture is 100 x 100
        const std::string picture = "BtnMapBalloon_00/r" + number + "_b^t#P_DummyMapBig_00@3";
        pictures_.begin_step("sea " + number);
        if (!pictures_.get(picture)) return {};
        d.open();
        d.picture(picture, d.panel.picture({0.5f, 0.5f}), d.panel.side, d.panel.side);
        d.person(aboard ? kBoat : kFace, d.panel.picture(at), who.heading);
        d.close();
        // the game's angle is where the wind comes from
        const auto towards = int16_t(game.ask(fn::kWind) + 0x8000);
        d.picture(kWindArrow, d.panel.picture({0.88f, 0.12f}), 36 * d.unit, 36 * d.unit, up_to_heading(towards));
        return std::move(d.commands);
    }
    // The game's table of the islands (FmapDat): a count, then {column, row, x, z} each
    static bool island_offset(const Square& square, Point& out) {
        const uint32_t table = ld32(GD(0x1047A874));
        if (!object(table, 4 + 49 * 8)) return false;
        for (uint32_t i = 0; i < std::min(ld32(table), 49u); i++) {
            const uint32_t at = table + 4 + 8 * i;
            if (int8_t(ld8(at)) != square.column || int8_t(ld8(at + 1)) != square.row) continue;
            out = {float(int16_t(ld16(at + 2))), float(int16_t(ld16(at + 4)))};
            return true;
        }
        return false;
    }
    std::vector<Command> dungeon_floor(Game& game, Drawing& d, const Actor& who, uint32_t save, uint32_t controlled, const std::string& stage, Dungeon dungeon) {
        constexpr int kRefresh = 15;  // steps
        if (floor_.stage != stage) {
            floor_ = {};
            floor_.stage = stage, floor_.dungeon = dungeon;
            if (!read_plan(floor_)) return floor_ = {}, std::vector<Command>();
        }
        const float height = who.y + floor_.height_offset;
        const int now = settled_floor(floor_.floor, game.floor(height), game.floor(height - 32), game.floor(height + 32));
        if (!is_floor(now) || who.room < 0) return {};
        const bool moved = now != floor_.floor;
        if (moved) {
            floor_.floor = now, floor_.rooms.clear();
            read_rooms(floor_);
            const std::string plain = floor_name(now);
            if (!game_layouts::message("DungeonMapUp_00/T_FloorU_00_" + plain, floor_.name) || floor_.name.empty()) floor_.name = plain;
        }
        look_.ui = &story_notebook::game_ui();
        if (moved || who.room != room_ || --until_refresh_ <= 0) {
            refresh(game, floor_, save + kSaveDungeon, who.room);
            look_.load_glyphs(game.cpu(), {floor_.name});
            room_ = who.room, until_refresh_ = kRefresh;
        }
        if (!floor_.has_map || floor_.rooms.empty()) return {};
        pictures_.begin_step(stage);
        d.open();
        const float scale = d.panel.plan_scale();
        for (const Room& r : floor_.rooms) {
            const bool here = r.room == who.room, seen = r.room >= 0 && r.room < 64 && (floor_.visited >> r.room & 1);
            d.picture(r.picture, d.panel.plan(r.at), r.w * scale, r.h * scale, 0, here ? 0xFFFFFFFF : seen ? 0xC8C8C8FF : 0x707070B2);
        }
        const auto at = [&](Point world) { return d.panel.plan(floor_.plan.place(world.x, world.y)); };
        for (const Mark& door : floor_.doors) d.picture(kDoor, at(door.at), 32 * scale, 10 * scale, floor_.plan.turn - float(door.heading) / 32768.0f * 2 * kQuarterTurn);
        for (const Mark& chest : floor_.chests) d.picture(kChest, at(chest.at), 24 * scale, 18 * scale);
        if (floor_.boss) {
            const Point door = at(floor_.boss->at);
            d.picture(kBoss, {door.x + floor_.boss_offset.x * scale, door.y - floor_.boss_offset.y * scale}, 35 * scale, 29.4f * scale);
        }
        // on the turned fortress a heading turns with its plan
        const auto heading = [&](int16_t h) { return int16_t(int(h) - int(std::lround(floor_.plan.turn / kQuarterTurn * 16384.0f))); };
        const uint32_t link = play_word(kLink);
        const char* sage = dungeon == kEarthTemple ? kMedli : dungeon == kWindTemple ? kMakar : nullptr;
        const bool sage_leads = sage && controlled != link;
        if (sage) {
            const uint32_t other = sage_leads ? link : game.ask(fn::kPartner);
            if (object(other, 0x400) && other != controlled) {
                const Actor partner = read_actor(other);
                if (partner.room >= 0 && game.room_floor(uint32_t(partner.room), partner.y + floor_.height_offset) == floor_.floor)
                    d.person(sage_leads ? kFace : sage, at({partner.x, partner.z}), heading(partner.heading), 21);
            }
        }
        d.person(sage_leads ? sage : kFace, at({who.x, who.z}), heading(who.heading));
        d.close();
        const float text = 26 * d.unit;
        if (const float width = look_.measure(floor_.name, text); width > 0)
            d.text(floor_.name, d.panel.x + d.panel.side - 8, d.panel.y + d.panel.side - text - 4, text, width);
        return std::move(d.commands);
    }

    void draw(std::vector<Command> commands) {
        const uint32_t screen = game_prompt::window_screen();
        if (drawn_ && screen != screen_) guestmods::hud::store().drop(kOwner);
        screen_ = screen, drawn_ = true;
        auto& store = guestmods::hud::store();
        const Handle list = store.begin(kOwner, screen);
        if (!list) return;
        for (Command& m : commands) {
            m.anchor = guestmods::hud::Anchor::BottomLeft;
            m.rgba = (m.rgba & ~0xFFu) | uint32_t(float(m.rgba & 0xFF) * shown_ + 0.5f);
        }
        look_.picture_handle = [this](const std::string& name) { return pictures_.get(name); };
        std::vector<Handle> images;
        commands = look_.render(std::move(commands), images, screen);
        story_notebook::fit_to_screen(commands, screen);
        look_.append(list, commands, images);
        store.commit(kOwner, list);
    }

    std::once_flag loaded_, mods_read_;
    std::atomic<int> size_{kSmall};
    bool downloaded_mod_ = false, drawn_ = false;
    float shown_ = 0;
    uint32_t screen_ = 0;
    int room_ = -1, until_refresh_ = 0;
    Floor floor_;
    Pictures pictures_;
    game_look::Look look_{kOwner, "minimap"};
    std::vector<Command> last_;
};
Minimap g_minimap;
}  // namespace

Size size() { return g_minimap.size(); }
void set_size(Size size) { g_minimap.set_size(size); }
bool available() { return g_available; }
void logic_step(Cpu* c) { g_minimap.step(c); }

}  // namespace minimap
