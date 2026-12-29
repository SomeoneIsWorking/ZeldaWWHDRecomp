// SPDX-License-Identifier: MPL-2.0
// The Auto resolution (runtime/src/gfx/auto_resolution.h): the window's own pixels, followed once it stands still.
#include <cassert>
#include <cmath>
#include <cstdio>

#include "gfx/auto_resolution.h"

using gfx::AutoResolution;

int main() {
    const auto near = [](float a, float b) { return std::fabs(a - b) < 1e-4f; };
    assert(near(AutoResolution::of(1280, 720, 1, 1).screen, 1) && near(AutoResolution::of(3840, 2160, 1, 1).screen, 3));
    assert(near(AutoResolution::of(1920, 1080, 1, 1).screen, 1.5f) && near(AutoResolution::of(960, 800, 1, 1).screen, 0.75f));
    assert(near(AutoResolution::of(3440, 1440, 3440.0f / 1440 / (16.0f / 9), 1).screen, 2));  // a wide picture
    assert(near(AutoResolution::of(1280, 800, 1, 800.0f / 720).screen, 1));                         // a tall one
    assert(near(AutoResolution::of(320, 180, 1, 1).screen, gfx::kLeastResolution));
    assert(near(AutoResolution::of(1920, 1080, 1, 1).gamepad, 2) && near(AutoResolution::of(854, 480, 1, 1).gamepad, 1));
    AutoResolution a;
    assert(near(a.latch(1920, 1080, 1, 1).screen, 1.5f));  // the first size at once
    for (uint32_t i = 1; i <= 60; i++) assert(near(a.latch(1920 + i * 16, 1080 + i * 9, 1, 1).screen, 1.5f));  // while it is dragged
    float now = 0;
    for (int i = 0; i < AutoResolution::kSettle; i++) now = a.latch(2880, 1620, 1, 1).screen;
    assert(near(now, 2.25f) && near(a.latch(0, 0, 1, 1).screen, 2.25f));
    std::puts("auto_resolution_test: ok");
}
