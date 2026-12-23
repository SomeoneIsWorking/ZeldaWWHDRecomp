---
id: 0007
title: A shader pack of this version's own
status: done
created: 2026-12-23
---

# A shader pack of this version's own

Named by the fedora coordinator on 2026-12-23 as the next thing worth improving after v1.0.0: the first time a place or an
effect is seen, the game may hitch while its shader is made.

Setup can make the shaders ahead of play when the release carries a template (`tools/shadercache/template.bin`).
ZeldaWWHDRecomp keeps its template private, so this version needs one recorded from its own play.

## Design

- Record: `tools/shadercache/record_template.py` runs the setup's model sweep hidden (every model, stage and placed actor)
  with the Vulkan recorder on, and writes a template without game code.
- Ship: the builders package `tools/shadercache/template.bin` when it is there; the release guard checks it.
- Prove: the same scripted play from empty caches, set up with the template and without.

The player's own cache (`*.recipes`) is no source by itself: it holds pipelines but not the shader states they
name, so setup resolves none of them. The states come from `WWHD_VK_RECIPE_RECORD`.

## Progress

- 2026-12-23: recorded on Fedora in 15 minutes: 15,154 states, 12,049 pipelines, 1.9 MB. Setup prepared all but 24
  pipelines in about 3 minutes.
- The same play with v1.0.0, from empty caches, without the template and with it (`WWHD_VK_STUTTER_TRACE`):

| Play | Shaders compiled | Waiting for pipelines | Longest frame |
|---|---|---|---|
| Outset, from its start | 512 / 20 | 1.5 s / 1.0 s | 908 ms / 725 ms |
| Dragon Roost Cavern, Forbidden Woods, Tower of the Gods, Windfall, Hyrule | 961 / 1 | 9.4 s / 0.01 s | 4,322 ms / 836 ms |
| Sailing | 163 / 6 | 0.5 s / 0.2 s | 505 ms / 450 ms |

- The first seconds after a start still wait while the prepared pipelines load (3 to 4 s in the background).
- v1.1.0 is published with it (2026-12-23) for Linux and Windows. The published files prepared all 12,025 pipelines: the AppImage over a
  v1.0.0 installation, the Windows zip under Wine. Issue 0008 was found and fixed on the way.
