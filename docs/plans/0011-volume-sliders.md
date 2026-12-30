---
id: 0011
title: Separate volume sliders for music and effects
status: done
created: 2026-12-30
---

# Separate volume sliders for music and effects

The user, 2026-12-30: volume sliders may come over from ZeldaWWHDRecomp v0.6.3, as long as the work does not crowd the
shared build and run queue.

- Only the sliders come over; the rest of v0.6.3 (online co-op, anti-aliasing) stays out and is not merged.
- They sit in Audio and language next to Volume, and act at once, without a restart.
- Do it when the queue is quiet: one incremental build, the focused test and one hidden run.

## Done on 2026-12-31

- Upstream's two commits (`ade441bb`, `e4c68273`, by Luke Anthony) without their settings window: `runtime/src/audio_mix.cpp` holds the
  values, `runtime/src/hooks_audio_mix.cpp` applies them in the game's sound engines (five hooks). The rows are in
  `runtime/src/mods/player_menu.cpp`.
- Seen on the page in the running game. Measured in the sound of a silent run on Outset: with the other three at 0 only music is left,
  and turning Music down while playing takes it to silence. Nobody has listened to it.
