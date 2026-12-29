// Where the minimap puts Link, a door or a chest (runtime/src/mods/minimap_places.h)
#include "mods/minimap_places.h"

#include <cassert>
#include <cstdio>

int main() {
    using namespace minimap;
    const auto near = [](Point p, float x, float y, float off) { return std::fabs(p.x - x) < off && std::fabs(p.y - y) < off; };
    // the sea: Outset stands in the last row's second square (44), and nothing is shown past the sea's edge
    Square s;
    assert(square_at(-200000, 300000, s) && s.number() == 44);
    assert(!square_at(360000, 0, s) && !square_at(NAN, 0, s));
    // Link on an island that stands beside its square's middle: north is up, east is right
    assert(square_at(0, 0, s));
    assert(near(on_island(s, {1000, -2000}, 1000, -2000), 0.5f, 0.5f, 1e-4f));
    assert(near(on_island(s, {1000, -2000}, 6000, -7000), 0.75f, 0.25f, 1e-4f));
    assert(!on_picture(on_island(s, {1000, -2000}, 12000, 0)));
    // only the rooms of the floor Link is on, and those that reach over two floors on both
    assert(picture_on_floor("MapKaze1F_05^t", 0x80) && !picture_on_floor("MapKaze1F_05^t", 0x81));
    assert(picture_on_floor("MapKami1F_03_2F_04^t", 0x80) && picture_on_floor("MapKami1F_03_2F_04^t", 0x81));
    assert(picture_on_floor("MapDaichiB1_02^t", 0x7F) && !picture_on_floor("MapDaichiB1_02^t", 0x80));
    // no flicker between two floors on a stair, the new floor once he is well on it
    assert(settled_floor(0x80, 0x81, 0x80, 0x81) == 0x80);
    assert(settled_floor(0x80, 0x81, 0x81, 0x81) == 0x81);
    assert(settled_floor(-1, 0x81, 0x80, 0x81) == 0x81);
    // a plan's middle is in the panel's, and a place south of it is further down
    const Panel panel{10, 20, 500};
    const Plan plan{{100, 200}, 0.01f, 0, {}};
    assert(near(panel.plan(plan.place(100, 200)), 260, 270, 1e-3f));
    assert(panel.plan(plan.place(100, 1200)).y > 270);
    // the later fortress: its plan turns about its middle by the same angle as Link's heading does
    const Plan fortress = fortress_plan({0, 0}, {0, 0});
    const Point here = fortress.place(0, 0), ahead = fortress.place(0, 1000);  // he walks south, heading 0
    const float turn = up_to_heading(int16_t(-std::lround(fortress.turn / kQuarterTurn * 16384.0f)));
    const float length = std::hypot(ahead.x - here.x, ahead.y - here.y);
    assert(near({(ahead.x - here.x) / length, (ahead.y - here.y) / length}, std::sin(turn), std::cos(turn), 1e-3f));
    std::puts("minimap_places_test: ok");
}
