# What the game does, for any port

Facts about the game itself, free of this repository's runtime, so that another port can use them. Every address is for
the **USA disc, version 0, no update** (`cking.rpx` sha256 `c4f0ab30…f16153`, the canonical build of
`tools/recomp/builds.py`). `tools/recomp/builds/{eu,jp}.json` map them to the other regions.

## Is a cutscene running, and what does it wait for?

`gameInfo` is at 1046F0B0. The full list of offsets, with names, is in the head of `runtime/src/mods/play_context.h`.

| What | Where |
|---|---|
| An event runs (a talk, a cutscene, an item being shown) | `gameInfo` + 0x5292 (u8, `dEvt_control_c` mode) not 0 |
| A stage change is asked for | `gameInfo` + 0x514C not 0 |
| Link, 0 while a stage loads | `gameInfo` + 0x5B2C |
| Message status: 2 opening, 6 typing, 18 closing; any other but 0 waits | `gameInfo` + 0x5BB2 |
| The words on A, B and ZR | `gameInfo` + 0x5BB7, 0x5BB6, 0x5BB5; what they stand for is `Action` in `play_context.h` |
| Link conducts | bit 0 of `gameInfo` + 0x5CDC |
| The event manager | `gameInfo` + 0x52C4; playing event at +0x53C, its staffs at +0x8 (0x50 each) |
| The demo's frame | `*101D5FE4` + 0x24 |

What the scene asks can only be read from what is drawn: the layout panes `L_KeyIcon_00` (a page waits for A),
`W_Choise2_00` and `W_Choise3_00` (a choice), `P_SelNumber_00` (a number), `P_WindDirectionBase_00` (the wind compass).

## Skipping a cutscene

The game has no skip for its cutscenes, and what an event gives is spread over its actors. Running every logic step undrawn
and silent keeps the end state; jumping over anything does not.

- The rules (what may be skipped, what ends a skip, when a page takes A) are `runtime/src/mods/cutscene_skip.h`. It needs only
  `play_context.h`, not this runtime.
- 0203593C is the whole frame: call it once per extra step.
- An unpainted step still has to run the draw methods. The play scene's draw (025AF8A0) moves the collision and changes
  the stage, and an actor's draw (025D4654) decides whether the actor runs on the next step.
- Only the preparation of the picture can be left out: 027F55FC (a model's view matrices) and 028766CC (a layout's pane
  matrices).
- What painting would end, the step must end itself: the jobs of the `update_ubo` thread (027F9AC0, 027F9A10, 027F9A7C)
  and the draw lists (025F03C4). Otherwise a job outlives its model.
- 027F9994 waits for those jobs without a lock. On host threads this can starve the job that would set the flag.
- A page takes no A before its icon has been up for 15 steps.
- Checked by comparing a watched with a skipped run in six scenes (`runtime/tools/cutscene_skip_scenario.py`).

Warps that start a scene, as stage:room:entry:layer: `LinkRM:0:201:9` (the Hero's Shield), `Omori:0:213:8` (the Deku
Tree), `Pjavdou:0:200:8` (Jabun), `kenroom:0:200:-1` (the Master Sword), `Hyroom:0:0:-1`, `majroom:0:0:-1`.

## Buttons and items

- Save data is at `*101F84DC`. The items on X, Y and R are at +0x29, +0x2A and +0x2B, the sword at +0x2E, the bag at
  +0x5C (one byte per slot).
- The game's B does more than swing the sword: it goes back in first person, with the telescope and the Picto Box, stops
  and puts away in the boat, and throws. The word at `gameInfo` + 0x5BB6 says which (`ctxbtn::back_word` lists the ones
  that mean back).
- An item is aimed while its button is held and used when it is let go, so a swap of buttons must wait for that.

## Pushing blocks

- A box (`daObjMovebox::Act_c`): mode_wait (02379308) counts at +0x754 (4 x s16, one per direction) how long Link leans
  on it, then starts one square of 75 units. The length in steps is at +0x75C (s16) and the easing step, 0x8000 / length,
  at +0x748 (f32). The mode is at +0x41C, 1 while it moves.
- The triangular block (`daObjTribox::Act_c`): mode_block_walk (023AA7A4) counts down from 20 at +0x4E8 (s16).
- Link follows the block's position. His procedures are 0x33 (push) and 0x34 (pull).

## The GamePad placeholder on the TV

While the game plays on the GamePad (Off-TV Play) it draws the layout `Information_00` on the TV. The GamePad picture is
the game itself, so a port without a second screen shows that picture and never draws this layout.
