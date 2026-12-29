---
id: 0013
title: Help lines outside the player's pages still say "you"
status: open
symptom: help lines in the developer pages, the mod editor, the macOS menus and the Android setup say "you" or "your"
state_items: [S003]
tags: [menu, text]
created: 2026-12-29
updated: 2026-12-29
---

# Help lines outside the player's pages still say "you"

The user's rule of 2026-12-29: labels, help lines and messages do without "you" and "your"; usual questions keep it.

Done in v1.3.0: the Options in all languages, the setup window and its terminal version, the notices about saves, the Mods
and Randomizer tabs, the restart and GPU messages.

Left, none of it shown to a player on Linux or Windows:

- the developer pages of `runtime/src/overlay/overlay.cpp`;
- the mod editor (`runtime/src/editor/`, `runtime/src/overlay/editor_*.cpp`) and the story mod tools (`tools/story_mods/`);
- the macOS menus (`runtime/src/gfx/*.mm`);
- the Android setup (`android/app/src/main/res/values/strings.xml`, `SetupActivity.java`, `RandomizedGames.java`).
