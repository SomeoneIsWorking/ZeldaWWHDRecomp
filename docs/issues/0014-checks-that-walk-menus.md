---
id: 0014
title: Checks that walk through menus by scripted presses
status: wontfix
symptom: the bench and some checks get past the title by pressing buttons and waiting
state_items: [S003]
tags: [tests]
created: 2026-12-30
updated: 2026-12-30
---

# Checks that walk through menus by scripted presses

The rule of 2026-12-30, corrected the same day: simulated input must not reach another program (no `uinput` device, no events
sent to the desktop). Input that stays inside the port is fine. A script that walks menus by presses and waits is replaced by a
command.

Deleted: the Android check with a `uinput` pad, and the menu and play walks (file select, game over, Medli, European game, story
notebook).

Left: `WWHD_PRESS` to get past the title in `runtime/tools/portable_state_scenario.py`, `tools/bench/run_bench.py`,
`tools/bench/run_picture_check.py`, `tools/gametest/run_scenario.sh`, `tools/gametest/interp_logic_identity.sh`,
`tools/android/bench_phone.py`, `tools/guestmod/test_hud_e2e.py` and `test_package_lifecycle_e2e.py`. `WWHD_PORTABLE_LOAD` starts
in play by itself. Each is replaced when its script is next worked on; there is no separate pass for them (rule of 2026-12-29), so
this file is closed.
