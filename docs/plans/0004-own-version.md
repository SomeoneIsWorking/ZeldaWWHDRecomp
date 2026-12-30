---
id: 0004
title: Release this fork as its own version
status: done
created: 2026-12-22
---

# Release this fork as its own version

Decided by the user on 2026-12-22 (Fedora): this fork is released as a version of its own and listed on RecompLauncher.

- It comes after the Xbox layout (done) and the simpler menu of plan 0002.
- Working name: **Wind Waker HD Revamped**. The fedora coordinator picked it and the user may still change it, so the
  build takes it from one place.
- The MPL-2.0 licence and every notice stay, and the fork's source stays public.
- The README credits ZeldaWWHDRecomp and lists what this version adds.
- The packages follow the shared release rules, with what RecompLauncher asks of a listed port.
- The coordinator submits it on the RecompLauncher website once the release exists.

## Progress

- The name is in one file, `tools/product.json`: window titles, messages, setup, the launcher, menu entries, Windows
  resources and package names read it. The game itself, the save folder's name and the per-user folders keep theirs, so
  saves and settings carry over.
- The Windows package has to be seen in play under Wine before it is published: the published file itself, with a user
  name outside ASCII (Łukasz).
- RecompLauncher: `recomplauncher.json` is valid against the launcher's schema, and setup has a step without a window
  (`tools/installer/README.md`, RecompLauncher). A picked folder is copied, and the copy is one of the
  planned steps. The pad the launcher names picks the first button pictures. Not yet
  tried in the launcher.
- The Windows package is cross-built on Linux by `tools/release/build_windows.py`; the Linux one gets an AppImage with
  update information.
- Hosted workflows are off on this repository, so a tag starts nothing.
- v1.0.0 is published (2026-12-23) for Linux and Windows on x86-64. The published files themselves were set up and played:
  the AppImage unpacked, and the Windows zip under Wine with the user name Łukasz. The AppImage opens its window after 2 s.
- The analyzer pass over what changed since v0.6.2 left no finding on this version's own lines; 202 are in ZeldaWWHDRecomp's.
- v1.0.0 passes RecompLauncher's setup check for both systems (reported by the coordinator, who submits the listing).
- Published since then up to v1.3.1. The listing is the coordinator's; a run in the launcher itself is open in S006.
