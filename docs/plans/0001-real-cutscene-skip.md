---
id: 0001
title: Skip cutscenes for real
status: done
created: 2026-12-22
---

# Skip cutscenes for real

Asked for on 2026-12-22 (Fedora), about the 0.6.2 install on the Ally: cutscene fast forward is hardly
faster, even at its top rate, and speeds the music up. Cutscenes should be skipped outright instead.

## Design

- One deliberate press (a hold or a confirmation, so it cannot happen by accident) takes the player to where
  the cutscene ends.
- The game ends in the state watching would have given: story flags, items, Link's position, the next event,
  music and stage.
- If the event has to run to get there, it runs undrawn and silent, over in a moment.
- A question to the player, or gameplay inside an event, stops the skip.
- A cutscene that cannot be skipped safely says so.

- Added on 2026-12-22 (Fedora): where the scene's logic has to run and that takes time, the scene is seen racing by
  instead of a black screen. This is a fallback for the wait, not a return of the old fast forward.
  - Logic keeps its full skip speed. Only a sample of frames is drawn, 15 to 30 a second, for at most about 10% more
    time, and drawing them does not change the end state.
  - Silent, or the scene's music at its own pitch and faded out. Never sped up.
  - A small "Skipping" line with progress. A skip of about 2 seconds or less keeps a plain fade.
  - No rapid flashing: hard cuts are held or blended.
- A long scene is skipped in about 10 seconds on an idle machine, or what the skipped steps do beyond the scene's logic
  is measured and removed (drawing setup, audio mixing, waits, GPU sync).

Shown by comparing the state after a skip with the state after watching, on several different cutscenes.

## Changed on 2026-12-29: hold X, as in Tomba! 2

The user dislikes the skip as built in v1.2.0. This replaces the design above where they differ:

- The scene is skipped along for as long as X (the Xbox pad's X) is held, as in the Tomba! 2 port, and goes on normally
  when it is let go. No press that runs the whole scene.
- The music is not cut: it keeps playing at its normal speed.
- The screen does not go black, and the frames are not blurred into each other: the scene is simply seen running fast.

## Known about the existing fast forward

- The Ally's setting is already the top one (`mod.fast-forward.rate=4`, `mute=0`).
- `runtime/src/mods/fast_forward.cpp` only runs the game's clock 2 to 4 times faster. Every step is still
  drawn, so 4x of a 30 fps game needs 120 drawn frames a second. That the Ally cannot reach that is the
  likely reason; it is not measured.
- Audio follows the clock and rises in pitch. Questions and prompts wait for a press.
- For comparison, the Tomba! 2 port runs 4 logic passes per shown frame, draws only the last, keeps music at
  normal speed and turns dialog pages itself.

## Progress

- 2026-12-29: rebuilt as a hold on X with the music and the picture kept; the black screen, the blended frames, the
  *Skipping* line, the notices and the silence are gone. Seen in the Hero's Shield scene: it runs along in sight, pages
  turn by themselves, and Link stands with the shield afterwards. The hint is in the game's letters. What follows is about the skip before that, which ran the same
  extra steps, more of them per shown frame.

The skip runs in the game ([cutscene-skip.md](../cutscene-skip.md)). Compared with watching on 2026-12-22 on the Ally
with `runtime/tools/cutscene_skip_scenario.py`, with the scene racing by. The times are the build's best: the first
three from a run alone on an idle machine, the next three from two runs at once.

| Cutscene | Warp | After the skip | Steps | Time |
| --- | --- | --- | --- | --- |
| Getting the Hero's Shield | `LinkRM:0:201:9` | same state | 1060 | 1.2 s |
| Meeting the Deku Tree | `Omori:0:213:8` | same state | 2937 | 6.2 s |
| Jabun, then the sea | `Pjavdou:0:200:8` | same state | 2056 | 2.5 s |
| The Master Sword | `kenroom:0:200:-1` | same state | 2579 | 6.2 s |
| Hyrule Castle's intro | `Hyroom:0:0:-1` | same state | 632 | 2.5 s |
| Caught in the mansion | `majroom:0:0:-1` | same state | 84 | 0.2 s |
| Finding the sister, to Windfall (before the racing view) | `Mjtower:0:16:-1` | same save, stage and place | 5738 | 34 s |

On a busy machine the times are up to four times as long.

In the last one Link faces another way only because the watching run pressed A at the boat after the scene.

- Beedle's greeting (`Obshop:1:0:-1`) stops where the shop begins, with the notice.
- Arriving in Hyrule by that warp (`Hyrule:0:219:-1`) never ends, watched or skipped: the skip gives up and says so.
- The hint, its fill, the fade, the scene racing by, its *Skipping* line and the notice were looked at in frames.
- What was removed from a skipped step: the models' view matrices, the layouts' pane matrices, and a wait for the
  `update_ubo` job that kept the job itself out (027F9994; 43% of the game thread's time in Jabun's scene).

- 2026-12-23: the first six scenes of the table end in the same state with the story notebook and four example code mods
  loaded too.

Published in v1.3.0. A question or a choice stops the skip, and the held button stays out of the game until it is let go
(`cutscene_skip.h` `skippable`, `takes_button`), so it answers nothing. That, conducting inside an event and the music were not
looked at in the running game (S001).
