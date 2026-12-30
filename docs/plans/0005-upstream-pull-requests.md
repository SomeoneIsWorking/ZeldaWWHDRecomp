---
id: 0005
title: Send features to ZeldaWWHDRecomp as pull requests
status: done
created: 2026-12-22
---

# Send features to ZeldaWWHDRecomp as pull requests

Decided by the user on 2026-12-22 (Fedora): what other players would want goes upstream too.

- One feature per pull request, on top of upstream's `devel` (its `main` holds only releases), with a clip, after reading its contribution rules
  and checking that nobody there is already working on it.
- The first is the real cutscene skip (plan 0001). Further ones wait until upstream has answered it.
- The menu redesign and the button layout stay in this fork: they are a matter of taste.

## Progress

- 2026-12-22: the cutscene skip, [#1130](https://github.com/ZeldaWWHDRecomp/ZeldaWWHDRecomp/pull/1130), from the branch
  `pr/cutscene-skip`. Its clip is the prerelease `pr-1130-media`. Waiting for an answer before the next one.
- 2026-12-23: reviewed. Fixed on the branch and here: the Japanese build's moved offsets (`GI`), the wait's address on
  other builds (`GC`), the two missing build-identity inputs, the USA randomizer profile, and the play context, now read
  only while the option is on. The six scenes were run again with the story system and five code mods loaded: same
  state watched and skipped. The reviewers make the European and Japanese randomizer profiles and test the decomp build
  and macOS.
  The reply went out the same day, with the user's word; waiting for their answer and for them to start their checks.
- 2026-12-24: #1130 is merged; it came out in ZeldaWWHDRecomp v0.6.3 as a hold on **+**. Nothing is open there. Candidates for the
  next one: the minimap, the live language, the faster sliding. A new one gets a plan of its own once the user has picked it.
