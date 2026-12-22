// The gyro settings as the player chose them: applied at once and kept with the other settings (gyro.*).
#pragma once
#include "../overlay/hostui.h"
#include "motion.h"

namespace motion {

inline void save(const Settings& s) {
    hostui::post([s] {
        set_settings(s);
        for (const char* k : kKeys) hostui::set(k, value_of(s, k));
    });
}

}  // namespace motion
