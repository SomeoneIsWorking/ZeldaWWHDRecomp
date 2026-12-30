---
id: 0009
title: Addresses from the decompilation, not written by hand
status: done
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
are.

Settled on 2026-12-30: this version's own (about twenty) are named constants or commented at their one use, and every one of them is
in the decompilation. A generated header for them would stand beside ZeldaWWHDRecomp's 170 literals of the same globals and
conflict with each merge, so none is made.
