// The TV placeholder's pane is found by its text pane, and no other N_All_00 is taken for it (mods/tv_placeholder.h).
#include "mods/tv_placeholder.h"

#include <cassert>
#include <map>
#include <string>
#include <vector>

struct Panes {
    std::map<uint32_t, std::string> names;
    std::map<uint32_t, uint32_t> links;
    const char* name(uint32_t pane) const { return names.at(pane).c_str(); }
    uint32_t next(uint32_t link) const { return links.at(link); }
    void add(uint32_t pane, const char* name, const std::vector<std::pair<uint32_t, const char*>>& children) {
        names[pane] = name;
        uint32_t link = pane + 0x14;
        for (const auto& [child, child_name] : children) {
            names[child] = child_name;
            links[link] = child;
            link = child;
        }
        links[link] = pane + 0x14;
    }
};

int main() {
    Panes p;
    p.add(0x1000, "N_All_00", {{0x2000, "P_BgPattern_00"}, {0x3000, "T_Information_00"}, {0x4000, "P_Icon_00"}});
    p.add(0x5000, "N_All_00", {{0x6000, "P_BgPattern_00"}, {0x7000, "T_Title_00"}});
    p.add(0x8000, "N_All_00", {});
    p.add(0x9000, "RootPane", {{0xA000, "T_Information_00"}});
    assert(mods::tv_placeholder_pane(p, 0x1000));
    assert(!mods::tv_placeholder_pane(p, 0x5000));
    assert(!mods::tv_placeholder_pane(p, 0x8000));
    assert(!mods::tv_placeholder_pane(p, 0x9000));
}
