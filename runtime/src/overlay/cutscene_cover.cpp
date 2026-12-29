// SPDX-License-Identifier: MPL-2.0
#include "cutscene_cover.h"

#include <string>

#include "../input_map.h"
#include "../mods/cutscene_skip_host.h"
#include "extensions.h"
#include "imgui.h"

namespace overlay {
namespace {
bool draw(float w, float h) {  // a plate at the bottom right
    const std::string text = "Hold " + input_map::skip_button_name() + " to skip";
    ImDrawList* list = ImGui::GetBackgroundDrawList();
    const float size = h * 0.032f, pad = size * 0.6f;
    const ImVec2 extent = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0, text.c_str());
    const ImVec2 to(w - size * 1.5f, h - size * 1.5f), from(to.x - extent.x - 2 * pad, to.y - extent.y - pad);
    list->AddRectFilled(from, to, IM_COL32(0, 0, 0, 170), pad);
    list->AddText(ImGui::GetFont(), size, ImVec2(from.x + pad, from.y + pad / 2), IM_COL32_WHITE, text.c_str());
    return false;
}
}  // namespace

void add_cutscene_cover() {
    ext::add_frame_layer({[](std::string&) { return mods::cutscene_skip_hint(); }, draw});
}
}  // namespace overlay
