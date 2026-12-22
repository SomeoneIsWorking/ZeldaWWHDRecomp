---
id: 0001
title: Skip cutscenes for real
status: in-progress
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

Shown by comparing the state after a skip with the state after watching, on several different cutscenes.

## Known about the existing fast forward

- The Ally's setting is already the top one (`mod.fast-forward.rate=4`, `mute=0`).
- `runtime/src/mods/fast_forward.cpp` only runs the game's clock 2 to 4 times faster. Every step is still
  drawn, so 4x of a 30 fps game needs 120 drawn frames a second. That the Ally cannot reach that is the
  likely reason; it is not measured.
- Audio follows the clock and rises in pitch. Questions and prompts wait for a press.
- For comparison, the Tomba! 2 port runs 4 logic passes per shown frame, draws only the last, keeps music at
  normal speed and turns dialog pages itself.

## Progress

The skip runs in the game ([cutscene-skip.md](../cutscene-skip.md)). Compared with watching on 2026-12-22 on the Ally,
with `runtime/tools/cutscene_skip_scenario.py`:

| Cutscene | Warp | State | Time to skip |
| --- | --- | --- | --- |
| Getting the Hero's Shield | `LinkRM:0:201:9` | same | 9 s |
| Meeting the Deku Tree | `Omori:0:213:8` | same | 45 s |

Still to do:

- it is far too slow to count as over in a moment (the machine was busy, but the longer scene ran 2841 steps);
- more cutscenes: one that changes stage, a pearl, one with a question, one with gameplay inside;
- a look at the hint, the cover and the notice.
