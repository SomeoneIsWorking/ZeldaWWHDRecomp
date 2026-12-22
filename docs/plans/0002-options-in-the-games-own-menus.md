---
id: 0002
title: Options in the game's own menus, and Xbox buttons everywhere
status: planned
created: 2026-12-22
---

# Options in the game's own menus, and Xbox buttons everywhere

Asked for on 2026-12-22 (Fedora): the overlay menus and the missing Xbox buttons bother the player, and the
port feels careless as a whole. The settings menu is far too convoluted, closer to the advanced settings of
professional design software than to a game's options. Starts after plan 0001; the list of settings and the
first menu design are made while the test device is off.

## Fewer settings

- Every setting players can reach today is listed with a verdict: keep, decide automatically, or move out of
  the player's menu (settings.ini or a developer mode).
- Players see a short first page and a few submenus of plain choices, worded by what they change on screen.
  No renderer terms, tuning sliders, or editor, mod-maker and diagnostic tools.
- Each setting has one good default, picked for the device, so most players never open the menu.
- Values already in a player's settings.ini keep working.
- Everything is quick to reach with a gamepad alone.
- Conveniences that save the player time, such as faster climbing and faster pushing, stay reachable in the menu
  (2026-12-22). Faster pushing does not exist yet and has to be made.

## The game's own look

- The options live in the game's own menus, with its fonts, colours, frames and sounds, grouped in submenus.
- Players never see a debug-style overlay.

## Xbox buttons

- Every place that shows a button has its Xbox version: HUD, dialog, menus, tutorials and painted pictures.
- The buttons switch while the game runs.

## Audit

- Two frames start it, with an Xbox 360 pad: gameplay HUD and one prompt, with Button prompts on Automatic and
  then on Xbox.
- After the menu and the buttons, the first hour is played through and everything that feels unfinished is
  listed, each as its own issue.

Designs are shown as frames, one at a time; the first comes with the list of verdicts.

## Progress

- The settings are listed with proposed verdicts in [settings-verdicts.md](../settings-verdicts.md), waiting for a
  decision together with the first menu design.
- Nothing is built yet.
