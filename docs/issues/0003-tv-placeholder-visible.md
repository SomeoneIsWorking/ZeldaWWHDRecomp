---
id: 0003
title: The game's "Currently playing on Wii U GamePad" picture can be seen
status: resolved
symptom: A pale green screen says the game is being played on the GamePad and asks for Minus to return to TV mode
state_items: []
tags: [display, one-screen]
created: 2026-12-22
updated: 2026-12-22
---

The player wants this picture never to appear anywhere (reported 2026-12-22, Fedora, with a sheet of four frames of it).

It is what the game draws on the TV while it plays on the GamePad (Off-TV Play). A PC has no second screen to return to,
so neither the picture nor its Minus prompt means anything.

Root cause: `display_plan` (`runtime/src/gfx/display_modes.cpp`) showed the GamePad picture during Off-TV Play only in
the `auto` and `gamepad` modes and with One screen. In `window`, `pip` and `off`, and with a released second display,
the window kept the TV picture, which is this placeholder. The raw TV image (frame dumps) held it in every mode.

Fix: `display_plan` fills the window with the GamePad picture whenever the game plays Off-TV, and the game's screen
state is read in every mode. The layout itself, `Information_00`, is never drawn (`mods/tv_placeholder.h`).

Shown 2026-12-22 on Linux: Minus into Off-TV Play and back in `window`, `pip`, `auto`, `off` and `gamepad`, a frame
every 6 through both transitions. The window shows the game throughout, and the raw TV image is black.

Not run: an Android device with two physical screens. Its TV screen is black during Off-TV Play and the game is on the
other one.
