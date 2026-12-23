---
id: 0008
title: Setup on Windows ends before the shaders are prepared
status: resolved
symptom: setup says the shaders are ready after 3 seconds; the cache then holds only what play made
state_items: [S010]
tags: [setup, shaders, windows]
created: 2026-12-23
updated: 2026-12-23
---

# Setup on Windows ends before the shaders are prepared

Seen on 2026-12-23 in the v1.1.0 package under Wine, before its release: setup reported "ready" 3 seconds after it
started the preparation, and the first play had none of the 12,025 pipelines.

Cause: `runtime/src/mods/code_mods.cpp` `startup` replaces the installed executable with its copy in `code-builds`. On Linux that
is an exec, on Windows a new process and an exit with 0. Setup took the exit for the end of the preparation, which went on
in the background; a game started meanwhile wrote its own cache over it.

Fix: setup's own runs (`--warm-shaders`, the model sweep) keep the executable setup started (`code_mods_test`).

ZeldaWWHDRecomp v0.6.2 has the same defect; its `devel` fixed it on 2026-12-20 (61bb0123, #1101, `WWHD_KEEP_BUILD`), which also ends the
processes left behind. No pull request is needed, and the next merge from there replaces the fix here.
