// SPDX-License-Identifier: MPL-2.0
// Which saved settings (settings.ini) count for a player: the options page's. The others are the port's to choose; a value
// saved for one of them counts with developerPages=1 only, and stays in the file. Pure (game_settings_page_test).
#pragma once
#include <algorithm>
#include <iterator>
#include <map>
#include <string>
#include <string_view>

namespace player_settings {

using Values = std::map<std::string, std::string>;

inline constexpr std::string_view kPortsOwn[] = {
    // the picture
    "aniso", "aoHires", "aoMode", "cloudShadows", "cloudStyle", "displayVrr", "dynResMin", "fps60Paced", "fpsGenerated", "fpsHighPaced",
    "fullLight", "gameplayFovScale", "grassDistance", "hudAspectMode", "hudLargePicto", "scaleFilter", "shadowEdges", "shadowRims", "sharpen",
    "sharpText", "vibrance", "hdrExposure", "hdrHighlights", "hdrMenuWhite", "hdrFormat", "hdrPaperWhite", "hdrPeak", "hdrPeakAuto", "hdrSdrCurve", "stereoConvergence",
    "stereoDepth", "stereoMode", "stereoSwap", "perfOverlay", "uiSize",
    // the renderer and the machine
    "avoidFastestCores", "heatGuard", "renderReplay", "vkCpuVertexClasses", "vkCpuVertices", "vkDevice", "vkPresentMode", "vkRecordWorker", "vkSmoothPacing",
    "vkVertexFallback",
    // sound
    "audioGamepadSounds", "audioGamepadVolume", "audioMenuSounds", "audioSpeakers"};
inline bool ports_own(std::string_view key) { return std::find(std::begin(kPortsOwn), std::end(kPortsOwn), key) != std::end(kPortsOwn); }

// Takes what does not count for a player out of `values`; save() writes it back as it was.
inline Values set_aside(Values& values) {
    Values aside;
    for (auto it = values.begin(); it != values.end();)
        if (ports_own(it->first)) aside.insert(values.extract(it++));
        else ++it;
    return aside;
}
// The menu's former Automatic quality (1.5x, with a lower limit saved beside it) is the Auto resolution
inline void carry_over(Values& values) {
    const auto scale = values.find("resScale");
    if (scale != values.end() && values.count("dynResMin") && scale->second.starts_with("1.5")) scale->second = "0";
}

}  // namespace player_settings
