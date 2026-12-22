---
id: 0007
title: A shader pack of this version's own
status: planned
created: 2026-12-23
---

# A shader pack of this version's own

Named by the fedora coordinator on 2026-12-23 as the next thing worth improving after v1.0.0: the first time a place or an
effect is seen, the game may hitch while its shader is made.

Setup can make the shaders ahead of play when the release carries a template (`tools/shadercache/template.bin`).
ZeldaWWHDRecomp keeps its template private, so this version needs one recorded from its own play.

## Design

- Record: hidden runs through the game's places and effects by warps and saved places; each adds to the shader cache.
- Make: `tools/shaderprep.py export` turns the cache into a template without game code; `merge` joins several.
- Ship: packaging takes the template when it is there and the release guard checks it holds nothing of the game.
- Prove: the number of shaders made during the same run from an empty cache, with the template and without, in both packages.

## Progress

- Nothing yet. A Vulkan cache as the source is accepted by `template`; whether it covers what setup needs is to be tried first.
