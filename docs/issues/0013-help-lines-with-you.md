---
id: 0013
title: Help lines outside the player's pages still say "you"
status: resolved
symptom: help lines in the developer pages, the mod editor, the macOS menus and the Android setup say "you" or "your"
state_items: [S003]
tags: [menu, text]
created: 2026-12-29
updated: 2026-12-30
---

# Help lines outside the player's pages still say "you"

The user's rule of 2026-12-29: labels, help lines and messages do without "you" and "your"; usual questions keep it.

Done in v1.3.0: the Options in all languages, the setup window and its terminal version, the notices about saves, the Mods
and Randomizer tabs, the restart and GPU messages.

Done on 2026-12-30: the macOS menus and the Android setup in English (not built here: neither is shipped now).

Left as it is, since no player reaches it: the developer pages of `runtime/src/overlay/overlay.cpp`, the mod editor
(`runtime/src/editor/`, `runtime/src/overlay/editor_*.cpp`) and the story mod tools (`tools/story_mods/`). A text there is reworded
when its page is worked on.
