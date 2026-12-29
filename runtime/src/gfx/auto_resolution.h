// SPDX-License-Identifier: MPL-2.0
// The Auto resolution: the internal resolution's factor that gives the picture exactly the window's pixels, followed while
// the window changes. The game draws its screen at 1280 x 720 and the GamePad's at 854 x 480 at factor 1. Pure
// (auto_resolution_test).
#pragma once
#include <algorithm>
#include <cstdint>

namespace gfx {

inline constexpr float kLeastResolution = 0.5f, kMostResolution = 4.0f;

class AutoResolution {
public:
    struct Factors { float screen = 1, gamepad = 1; };

    // Each frame: the window in pixels, and how much wider / taller than 16:9 the picture is drawn. A new size counts once
    // it has stood still for kSettle frames, so dragging an edge does not make every render target anew each frame.
    Factors latch(uint32_t width, uint32_t height, float wider, float taller) {
        if (!width || !height) return factors_;  // (minimized)
        if (width != seen_w_ || height != seen_h_) seen_w_ = width, seen_h_ = height, still_ = 0;
        else if (still_ < kSettle) still_++;
        if (!known_ || still_ >= kSettle) known_ = true, factors_ = of(seen_w_, seen_h_, wider, taller);
        return factors_;
    }
    static Factors of(uint32_t width, uint32_t height, float wider, float taller) {
        const float w = float(width), h = float(height);
        // the GamePad's picture fills the window when it is shown on it; twice its size is as sharp as it gets for its cost
        return {std::clamp(std::min(w / (1280 * wider), h / (720 * taller)), kLeastResolution, kMostResolution),
                std::clamp(std::min(w / 854, h / 480), 1.0f, 2.0f)};
    }
    static constexpr int kSettle = 15;

private:
    Factors factors_;
    uint32_t seen_w_ = 0, seen_h_ = 0;
    int still_ = 0;
    bool known_ = false;
};

}  // namespace gfx
