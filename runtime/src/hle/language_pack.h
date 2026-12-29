// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <string>

namespace hle_fs {
// The file on this computer the game reads for one of its 2D language packs ("permanent_2d_UsFrench.pack"), with text
// mods and a randomized game's texts in it.
std::string language_pack(const std::string& file);
}  // namespace hle_fs
