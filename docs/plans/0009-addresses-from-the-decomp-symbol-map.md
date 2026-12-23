---
id: 0009
title: Addresses from the decompilation, not written by hand
status: planned
created: 2026-12-23
---

# Addresses from the decompilation, not written by hand

Asked for by the user on 2026-12-23 (Fedora): every port gets the decomp split, its findings in a decomp repository and its
addresses generated from there.

## The split (done 2026-12-23)

- `decomp/` pins [SomeoneIsWorking/wwhd](https://github.com/SomeoneIsWorking/wwhd), branch `port`: a fork of
  ZeldaWWHDDecomp/wwhd (CC0) at the revision this port already used, plus this version's findings. The fork's `main` follows
  its upstream.
- `docs/guest-findings.md` moved there as `docs/game-behaviour.md`. The decompilation already named every function and most
  members in it, and none under a name that disagrees, so there is no `docs/our-names.md`.
- `docs/decomp-notes.md` and `docs/decomp-build.md` came from ZeldaWWHDRecomp and stay, so that its changes keep merging.
- A merge from ZeldaWWHDRecomp that moves its `decomp` revision merges that revision into `port` first, then pins the result.

## Generated addresses

No new generator is needed: `tools/guestmod/regenerate_sdk.py` already writes `runtime/guest/include/wwhd/functions.h`
(`WWHD_ADDR_*`) and `data.h` from the decompilation. Most hand-written addresses are ZeldaWWHDRecomp's own and stay as they
are. This version's, in order:

1. `runtime/src/mods/cutscene_skip.cpp` and `runtime/src/interp.cpp`: the game info, the demo, the frame queue and the draw
   methods. 027F9994, 027F9A10, 027F9A7C, 027F9AC0, 027F55FC and 028766CC are named in the decompilation but missing from
   `functions.h`: either the generator learns their form, or they become named constants beside their use.
2. `runtime/src/mods/traversal.cpp`: only the pushing hooks (02379308, 023AA7A4) are this version's.
3. `tools/recomp/hooks.txt` and `hooks_traversal.txt` are read by the recompiler and keep plain addresses; a test compares
   this version's lines with `functions.h`.

To settle first: `functions.h` was made from another revision of the decompilation (47e1dbc) than the one pinned.
