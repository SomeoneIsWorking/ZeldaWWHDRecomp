---
id: 0016
title: The item screen opens in a small window over the pause screen
status: open
symptom: pausing shows the pause banner with the GamePad's item screen as a small picture in the corner
state_items: [S003]
tags: [menu, display]
created: 2026-12-30
updated: 2026-12-30
---

# The item screen opens in a small window over the pause screen

Said by the user on 2026-12-30 (Fedora), on the picture of the pause screen in the `auto` view: it should be the single screen
mod instead, which they say is already in and active on the PC.

Looked for on the PC: the installed port has no mod in `ModManager/Mods` and its code is built without mod support; Cemu has only
"Contrasty" on for this game. Zelda 3D Revamped is the project there with single-screen menus of its own. Asked the user which
one is meant.

In the port today: `auto` opens the small picture; `gamepad` and One screen (`runtime/src/mods/one_screen.cpp`) play the whole
game on the GamePad's picture (Off-TV Play), where the item screen fills the window.
