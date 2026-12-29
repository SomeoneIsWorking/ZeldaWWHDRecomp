---
id: 0014
title: Test and bench tools still press buttons
status: open
symptom: the bench, the state scenarios and some interface tests get to their screen by scripted presses
state_items: [S003]
tags: [tests]
created: 2026-12-30
updated: 2026-12-30
---

# Test and bench tools still press buttons

The user's rule of 2026-12-30: no test, check or tool simulates a press, a touch or a pointer move. A command calls the game's
own function instead.

Deleted: the play scenarios (countdown, controller switch, file select, quick use, boat cloth, game over, pirate sail, Medli,
Sploosh, European game, story notebook, music after a load), the tests with virtual SDL pads (`input_sdl_test`,
`overlay_scroll_test`) and the Android check with a `uinput` pad. With them went the only checks of controller focus, the
Steam overlay, the GameCube preset and the Deck's gyro without a player.

Left:

- `WWHD_PRESS` to get past the title: `runtime/tools/portable_state_scenario.py`, `tools/bench/run_bench.py`,
  `tools/bench/run_picture_check.py`, `tools/gametest/run_scenario.sh`, `tools/gametest/interp_logic_identity.sh`,
  `tools/android/bench_phone.py`, `tools/guestmod/test_hud_e2e.py`, `test_package_lifecycle_e2e.py`. They need no press:
  `WWHD_PORTABLE_LOAD` starts in play by itself. When the last one is changed, `WWHD_PRESS` goes.
- Interface tests that hand key and mouse events to ImGui inside the test program (`runtime/tools/*_ui_test.cpp`,
  `overlay_input_integration_test.cpp`, `overlay_toggle_test.cpp` and a few more). They reach no device; they are deleted or
  changed to call the owner.
