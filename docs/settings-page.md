# The options page

The item menu's **Options** button opens this version's options in place of the game's own Options window. They look like
that window: its frame, plates, arrows and letters are read from your game files while the game runs, and the sounds are
the menu sounds of your game. The window's own options (targeting, camera, gyroscope, button names) are on these pages
too, so every setting is in one place.

## Opening it

- Press **+** for the item menu and choose **Options**.
- Or use the Settings shortcut from anywhere: **Esc**, **F1**, **Home**, or **Select / Minus** held for half a second. In
  play it goes through the item menu by itself and back to the game when the page closes. On the title screen and in
  scenes, where the item menu cannot open, the page shows over the picture.

## Using it

| | Controller / keyboard | Touch / mouse |
|---|---|---|
| Open a page | A on a button | Tap the button |
| Choose a setting | Up / Down (or the stick) | Tap its row |
| Raise or lower it | Right / Left; A goes one step on | Tap the right or the left half of its value |
| Back a page | B | Tap **Back** |
| Close | +, or B on the first page | Tap **Close** |

The buttons follow **Button layout** and their pictures follow **Button icons**. Changes apply at once and are saved.

## The pages

| Page | Rows |
|---|---|
| Options | the nine pages below, as buttons |
| Controls | Button layout, Button icons, Targeting, Vibration, Controller buttons, Keyboard; on Android the touch buttons |
| Controller buttons | one row per use (action, sword, the three items, target, shield, first-person view, inventory); a button in use elsewhere swaps places |
| Keyboard | walking and the same uses on the keyboard: A on a row, then the new key; Esc keeps the old one |
| Camera | Camera speed, Invert camera up/down, Invert camera left/right, Gyro aiming (with a controller that can), Mouse speed (once the mouse turned the camera) |
| Graphics | Resolution, Frame rate, Anti-aliasing, Bloom, Sky brightness, Sky haze, HDR (on a system that offers it), Aspect ratio, Fullscreen |
| Interface | Minimap, HUD, Button hints, GamePad screen |
| Audio and language | Volume, Music, Sound effects, Voices, Ambience, Text speed, Skip cutscenes, Language |
| Speed | Running and swimming, Climbing, Sliding, Pushing, Sailing, Sailing wind, Doors, Area transitions, Quick items |
| Save states | the slot, Save state, Load state |
| Mods | Manage mods, Randomizer, and the options installed mods put here |
| More | Progress, Achievements, Link's name, Jump button, Quit the game |

A row stands for the settings below it; a value the row has no word for keeps working and shows as the nearest choice.
Targeting, the gyroscope and the button names are the save file's own options and travel with it. Which setting went
where and why: [settings-verdicts.md](settings-verdicts.md).

**Resolution** on Auto draws the pixels the window really has and follows it when it is resized
(`runtime/src/gfx/auto_resolution.h`). Settings that only a developer needs are not on these pages and a value saved for
one is not in effect unless `developerPages=1`; the list is `kPortsOwn` in `runtime/src/player_settings.h`.

### Speed

Every speed is an amount: **Original**, then in steps of a quarter up to 3x (running 4x). Doors and loading go in whole
steps to 4x, and doors can also open by themselves as Link walks up (**Walk through**).

| Row | What it speeds up | Settings |
|---|---|---|
| Running and swimming | while the left stick is held in | `mod.move-speed.land`, `.swim` |
| Climbing | ladders, ivy, moving along a ledge by the hands | `mod.ladder-speed.factor`, `mod.ivy-speed.factor`, `mod.hang-speed.factor` |
| Sliding | sliding down slopes, sidling along walls and narrow ledges | `mod.sidle-speed.factor` |
| Pushing | pushing and pulling blocks | `mod.push-speed.factor` |
| Sailing | both sails | `mod.sail-speed.normal`, `.swift` |
| Doors | the scenes of doors | `mod.quick-doors.times`, `.mode` |
| Area transitions | the picture closing and opening again | `mod.fast-scenes.times` |

A row at Original switches its mods off. Settings from before the amounts carry over: a speed keeps its value, and doors
and loading that were on run at 4x, as they did.

## The item page's arrow

The item menu's yellow arrow at the edge turns to the second page of items. The original does that by touch or by moving
the cursor onto the arrow; here **ZR** turns to the second page and **ZL** back, from any item while the item menu is open, and the arrow shows the button by
its name on the controller in use. `runtime/src/mods/item_page_turn.cpp`: it runs after each step of the two pages' own
state functions (`0268F790`, `02690AE4`) and makes the call the arrow makes (`0268EC54`).

## The window with the mods

**Manage mods** and **Randomizer** open a window over the game with those two tabs; B or Esc goes back. Every other tab of
it is for developers: `developerPages=1` in settings.ini or `WWHD_DEVELOPER_PAGES=1`.

## How it works

- `runtime/src/mods/game_settings_page.h`: the page (input in, drawing out). `player_menu.cpp`: the pages and rows.
  `game_settings_text.h`: their French, German, Italian and Spanish; other languages show English.
- `runtime/src/mods/game_settings_route.h`: the way in and out. The Options button puts the in-game UI in its ToOption
  state; the hook on that state's execute (`0270EBA0`, `tools/recomp/hooks_options_page.txt`) keeps it there while the page
  is up, then goes on to the Option state without a window, which gives the menu back. When no controller read comes for 30
  steps the game's own window opens instead.
- `runtime/src/mods/options_art.h`: the boxes, composed from the window's pictures in the game's layout archives.
- `game_settings_page_test` checks all of it without the game. `WWHD_TEST_SETTINGS_PAGE=<page>` opens that page as soon as Link can be played;
  `WWHD_TEST_GAME_SETTINGS_SHOTS=1` takes a screenshot after it opened and after each change.

## The settings below the rows

Mods read these by id (`wwhd_setting_get("settings.<id>")`); the developers' window shows them with the rest.

- **Camera:** invert up/down, right stick up/down (Zoom (original) / Look up and down; `camera.stick-pitch`, #661) and
  zoom while holding (Off / L / ZL; `camera.zoom-hold`, #688, dimmed with Zoom),
  first-person aiming (Right stick (HD) / Left stick (classic); `camera.aim-stick`, #666), direct camera and its
  speed, mouse camera and its sensitivity, mouse wheel (First person / Zoom / Bindings; `camera.mouse-wheel`, #696),
  wheel zoom (Original / Distance only; `camera.wheel-zoom`, dimmed unless Zoom) and
  wheel zoom smoothing (Off / 0.15 s / 0.3 s / 0.5 s / 1 s; `camera.wheel-smoothing`, dimmed unless Zoom),
  letterbox while targeting.
- **Controls:** face buttons, button prompts (Nintendo is the last choice, so the values of the others stay as
  they were; #584), shoulder names, face button colours (Off / Xbox / GameCube, for the Xbox and Nintendo looks;
  `controls.prompt-colours`, a choice whose values 0 and 1 are the former toggle's off and on) and coloured face
  button text, rumble, stick dead zone, slow walk speed (#626), skip controller selection.
- **Screen:** gameplay field of view, the boost bar, song list while conducting (Show / Hide;
  `screen.auto-pip-song-list`, #694, dimmed unless the GamePad screen is Automatic picture-in-picture),
  Minimal HUD (`screen.minimal-hud`, #453: all HUD fades at once) and the fades one by one
  (`screen.hud-fade-hearts`, `screen.hud-fade-rupees`, `screen.hud-fade-magic`, `screen.hud-fade-buttons`).
  On Android also the touch buttons and the on-screen controls.
- **Graphics:** internal resolution, frame rate (30, 40, 60, 90, 120 or 240 fps), dynamic
  resolution, bloom, edge smoothing (FXAA), sharpening (CAS), colour saturation, sharper text, anisotropic filtering, clouds, cloud shadows and
  full-size torchlight. They apply at once.
- **Game:** *Change Link's name* gives the save file being played a new name of up to 16 characters.
  The game itself keeps 8: the file select shows the first 8, and so does a copy of the save in the
  original game. The whole name is kept with the save (in the port's part of `cking.sav`, which
  backups, the save folder and save exports carry along) and the game's texts use it. (Idea from
  the GreenNaugahyde Android fork.)
- **Game:** the built-in gameplay mods that apply while the game runs: quick doors, fast scene
  changes, fast forward, instant text, no pauses in texts, jump anywhere, Deku Leaf: wave to rise, climbing, run/swim speed, enemy lock-on, quick-use items,
  ladders, sliding, ivy, ledges, sailing speed, automatic wind.
  - *Quick doors*: Off, Faster or Walk through. Faster runs every door scene at the chosen speed.
    Walk through: dungeon shutters and house doors open as Link walks up, he walks through without the
    door scene and the door shuts behind him; leaving a house is quicker too. Locked doors, boss doors
    and doors with bars keep their scene, sped up as with Faster. *Walk-through doors open with A*
    makes those doors wait for A on their Open prompt instead. (From the GreenNaugahyde Android fork.)
  - *Instant text*: message boxes show their whole text at once instead of letter by letter; each box
    still waits for A. *No pauses in texts*: the short pauses written into some texts are left out.
    (Ideas from the GreenNaugahyde Android fork.)
  - *Deku Leaf: wave to rise*: while Link glides on the Deku Leaf, each wave of the leaf (its button
    again) lifts him a little; holding the button waves on. The height of one wave (50 %, 100 %,
    150 % or 200 %) is in the Mods tab. The glide still uses magic. (Idea from the GreenNaugahyde
    Android fork.)
- **Mods:** options of your enabled mods that their authors put on the page. An option that only
  applies at the next start says so.

## For mod authors

To put an option on the **Mods** page, add `"menu": true` to it in your manifest. See
[mod-sdk-v2.md](mod-sdk-v2.md#package-and-install) for the optional `"section"` and `"live"` fields.
