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
- The same play with v1.1.0 on Fedora (Radeon RX 6700 XT), from empty caches, twice each way in turn (`WWHD_VK_STUTTER_TRACE`): Dragon
  Roost Cavern, Forbidden Woods, Tower of the Gods, Windfall, Hyrule. An earlier single comparison, with a 4.3 s freeze
  without the template, ran while the computer was busy and does not count.

| | Without | With |
|---|---|---|
| Shaders compiled in play | 1,472 / 1,472 | 21 / 21 |
| Waiting for pipelines | 2.9 s / 2.9 s | 0.2 s / 0.05 s |
| Longest frame | 700 ms / 706 ms | 287 ms / 165 ms |
| Freeze on entering each of the five places (second run) | 403 to 559 ms | 86 to 126 ms |
| Frames over 50 ms | 25 / 24 | 21 / 20 |

- The frames over 50 ms that stay are there without shaders to make too: mostly the loading of a place.
- The first seconds after a start still wait while the prepared pipelines load (3 to 4 s in the background).
- v1.1.0 is published with it (2026-12-23) for Linux and Windows. The published files prepared all 12,025 pipelines: the AppImage over a
  v1.0.0 installation, the Windows zip under Wine. Issue 0008 was found and fixed on the way.
