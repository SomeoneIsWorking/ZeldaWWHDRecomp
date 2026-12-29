# Skipping cutscenes

What has been shown in the running game: plan [0001](plans/0001-real-cutscene-skip.md).

Hold **X** (Square, or the key the sword is on) during a cutscene and it runs along at up to eight times its speed, its
pages turning by themselves, until the button is let go. The picture stays, and the music plays on at its own speed. When
the scene asks something or a part has to be played, it waits; with the button still held it goes on after that. Any
other button but A and B shows which button it is. The option is *Skip cutscenes* (`mod.cutscene-skip.enabled`,
`WWHD_MOD_CUTSCENE_SKIP`), on by default. The Tomba! 2 port does the same.

The button is the game button the pad's X presses with the bindings in use (`input_map::skip_action`), Y when X is on
none. A press that began in play stays the game's; one that began in a scene never reaches the game, so Link does not
draw his sword when the scene ends under it.

## How it works

The game has no skip of its own for its cutscenes, and an event's effects are spread over the actors that take part.
So nothing is jumped over: every logic step of the event runs, and flags, items, positions, the next event and
the music are the event's own.

| File | Owns |
|---|---|
| `runtime/src/mods/cutscene_skip.h` | the rules: when it runs, the pages, the hint (pure, `cutscene_skip_test`) |
| `runtime/src/mods/cutscene_skip.cpp` | reading the event and the button, how many steps run per shown frame |
| `runtime/src/interp.cpp` `hook_0203593C` | the extra steps before the shown one |
| `runtime/src/mods/fast_forward.cpp` | `fast_forward_skip`: no frame interpolation or display wait meanwhile |
| `runtime/src/mods/cutscene_skip_hint.cpp` | the hint, on the plate of `game_prompt.h` |

- Up to seven steps run before each shown one, for 24 ms at most, so a slow machine skips more slowly instead of showing
  fewer frames.
- The game's clock keeps its own rate. The audio thread follows the clock, not the logic steps, so music is not sped up.
- An extra step is a whole frame of the game that is never painted. What painting would end, the step ends itself: the
  models' jobs on the `update_ubo` thread (027F9AC0, 027F9A10, 027F9A7C) and the draw lists (025F03C4). Without that a
  job or a list outlives the model it belongs to.
- An extra step keeps the game's draw methods, a third of its cost, because they are part of the logic: the play scene's
  draw moves the collision and changes the stage (025AF8A0), and an actor's draw decides whether it runs on the next
  step (`fopAc_Draw` 025D4654, `fopAcCnd_NODRAW_e`).
- What only prepares the picture is left out of an extra step: the models' view matrices (027F55FC) and the layouts'
  pane matrices (028766CC).
- While a scene is skipped, the wait for the `update_ubo` job (027F9994) reads the job's flag without the queue's lock.
  The game's loop takes the lock again at once, which on host threads keeps the job from setting the flag.
- Before each extra step the game's loader threads are waited for (at most 200 ms).
- While a stage loads (no Link yet) no extra steps run: they would only wait for the loader and audio threads.
- The icon of a waiting page, and a question, are read from what the game draws. So a page is painted until its icon is
  seen, and once more on the step before A.
- A page gets A for one frame once its icon has been up for 15 steps: the game takes no A sooner. Text appears at once
  (`instant_text.cpp`), as with the Instant text option.
