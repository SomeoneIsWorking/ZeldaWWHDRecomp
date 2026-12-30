---
id: 0002
title: Options in the game's own menus, and Xbox buttons everywhere
status: done
created: 2026-12-22
---

# Options in the game's own menus, and Xbox buttons everywhere

Asked for on 2026-12-22 (Fedora): the overlay menus and the missing Xbox buttons bother the player, and the
port feels careless as a whole. The settings menu is far too convoluted, closer to the advanced settings of
professional design software than to a game's options. Starts after plan 0001; the list of settings and the
first menu design are made while the test device is off.

## Fewer settings

- Every setting players can reach today is listed with a verdict: keep, decide automatically, or move out of
  the player's menu (settings.ini or a developer mode).
- Players see a short first page and a few submenus of plain choices, worded by what they change on screen.
  No renderer terms, tuning sliders, or editor, mod-maker and diagnostic tools.
- Each setting has one good default, picked for the device, so most players never open the menu.
- Values already in a player's settings.ini keep working.
- Everything is quick to reach with a gamepad alone.
- Conveniences that save the player time, such as faster climbing and faster pushing, stay reachable in the menu
  (2026-12-22). A faster boat and a wind that always blows forward belong to them (2026-12-22): **Faster Link ›
  Sailing** and **Sailing wind**.

## The game's own look

- The options live in the game's own menus, with its fonts, colours, frames and sounds, grouped in submenus.
- Players never see a debug-style overlay.

## Xbox buttons

- Every place that shows a button has its Xbox version: HUD, dialog, menus, tutorials and painted pictures.
- The buttons switch while the game runs.

### Layout on an Xbox pad

Decided by the player on 2026-12-22 (Fedora): on Xbox pads the sword swings on X, A confirms and talks, and B goes
back. This is the default for Xbox pads. The original positions stay as the other choice in Controls, and hand-edited
bindings are kept.

That the item of the old X moves to B, and the rules for B under the table, are the fedora coordinator's decisions; the
player can still object.

| Xbox | In play | In menus, dialogs and the item screen |
|---|---|---|
| A | the game's A | OK |
| B | the item the game keeps on X | back (the game's B) |
| X | the game's B (sword) | does not go back |
| Y | the item the game keeps on Y | its item slot |
| RB | the item the game keeps on R | its item slot |

The game's B does more in play than swing the sword. Decided by the fedora coordinator on 2026-12-22, not by the
player, who can still object:

- First person, the telescope, the Picto Box, and controlling Medli or Makar: B goes back (the game's B) and X takes
  B's item for that time.
- While B is held to aim the item on it, X cancels.
- In the boat, Stop and Put away stay on X; so does Throw while carrying.
- A prompt always shows the button that works at that moment.

Every prompt follows it: HUD, item slots (B, Y, RB), dialog and tutorials. To check: talking, aiming an item, reading
signs, sailing, carrying, and the cutscene skip.

## Audit

- Two frames start it, with an Xbox 360 pad: gameplay HUD and one prompt, with Button prompts on Automatic and
  then on Xbox.
- After the menu and the buttons, the first hour is played through and everything that feels unfinished is
  listed, each as its own issue.

Designs are shown as frames, one at a time; the first comes with the list of verdicts.

## Asked for on 2026-12-29 (Fedora)

- The options sit in a menu beside the game's own Options. They belong in the game's own one: opened from it, looking like
  it, walked with the controller, with the pad's own button pictures. Few clear pages, and no setting in two places. The
  separate menu goes once this one has all a player needs.
- Sliding is to be faster too, as an option. Which movement was not said; everything a player would call sliding is covered.
- Every faster option takes an amount the player raises and lowers, instead of only on and off. Saved settings carry over to
  the matching amount.
- Cutscene skip, the sword on X, A to confirm and B to go back stay as they are.
- Passed on by the fedora coordinator the same day, for every port: menus offer what a PC game has (display, picture
  quality, sound, controls, language, gameplay extras, saves). Emulator and engine internals (CPU modes, accuracy, sync,
  caches, threads, rendering shortcuts, hacks) are not shown; the port picks the value, and developers use the settings
  file or switches. A value a player had changed there returns to the port's choice, and the list of what went is reported.
- Resolution has Auto as its default: it follows the window's real pixels while the game runs. With an upscaler on, the
  game renders at the window's size divided by the factor of the chosen quality.

- Passed on by the fedora coordinator later the same day: of all the options the player uses the minimap and aiming by
  gyro. Both have to be in the menu, easy to find, working in v1.3.0, and a saved value stays. The mod list and the randomizer may stay in
  their window, and none of the removed options comes back.
  - Found: no install holds a saved minimap setting. The minimap is not part of the port: it is the downloadable mod "HD
    minimap" 0.2.7 (ZeldaWWHDMods, MPL-2.0, after the Cemu pack "Minimap HD" by Chironeyes, MIT), and it needs game code built
    with mod support, which the Ally's install does not have.
  - To build: the minimap as a part of the port (`runtime/src/mods/minimap.cpp`, written anew from the game's own map data), so
    it needs no download and no rebuild. A row **Minimap** (Off, Small, Large) near the top of the Picture page. It steps
    behind Link's own step (`hook_0240EBB0`) and is drawn beside `guestmods::draw_frame`; without the lease on the boat's
    compasses it stands above them. Not drawn when the downloaded mod itself is on.
  - Licence limit: the mod's MPL files are never copied into the port's own files. Either the mod is pinned as a submodule
    and built in, or the minimap is written anew; parts under MIT may be copied with attribution.
  - Written, and seen on 2026-12-29 on Outset, on Windfall and in Dragon Roost Cavern: [minimap.md](../minimap.md), its row on Interface (it starts on
    Small) and the renamed Camera row.
  - Changed: the Camera page's row "Aim by tilting" is called **Gyro aiming**. The saved source and the save file's own
    gyroscope option are kept already.

- Passed on by the fedora coordinator the same day, from the user:
  - The resolution's automatic choice reads **Auto** with nothing behind it, and the other names in the menu are the words PC
    games use. The pages are now Graphics, Interface, Audio and language, and Speed; the rows are named after Anti-aliasing, Bloom,
    Aspect ratio, HUD, Fullscreen, Invert camera, Save state and so on.
  - Labels, help lines and messages do without "you" and "your": "Save the game first", "The chosen GPU". Questions games
    usually ask ("What do you want to do?") keep it, and so does the game's own dialogue. What is left is in
    [issue 0013](../issues/0013-help-lines-with-you.md).
  - Every option works at once, with no note about a restart and no restart made by the port. Two rows did not: Language now
    changes in play ([language-packs.md](../language-packs.md)), and HDR is offered only where it can be switched on at
    once (not in an X11 window under a Wayland desktop). A mod whose own option is read at its start still takes it at the next one, and only such an option says so.
- Said by the user the same day (Fedora): the minimap does not belong on the Graphics page. What is drawn over the game gets a
  page of its own, **Interface**: Minimap, HUD, Button hints, GamePad screen. Graphics keeps what changes the picture.

## Progress

- The new menu is written: a first page and the pages Picture, Controls, Change buttons, Faster Link, More and Mods
  ([settings-page.md](../settings-page.md)). Every page was looked at in the running game (Ally, 2026-12-22): it reads
  like the game's own menus, with Xbox letters, and is walked with the pad alone.
- A setup that never chose a picture starts on Automatic quality and Smooth motion, in `settings.ini` and in the menu.
- Pulling the block at the entrance of Dragon Roost Cavern takes about half the time with **Pushing** on Fast; it stops on
  the same squares.
- The page's own button pictures follow the Xbox layout with Smooth motion too: Back shows B.
- Sailing, measured on one course: 41 units a step as in the original, 55 with **Sailing wind** always behind the boat,
  82 with the faster boat as well.
- Aiming by tilting and mouse speed are on Controls, each only with that hardware. Quit has no empty value box, and the
  help line is about as large as the rows (asked on 2026-12-22, for a handheld screen).
- 2026-12-29: the options stand in the place of the game's Options window, in its look, and the page left of the items is
  gone. The game's own options are on the same pages (its Controller choice is left out: the port sees by itself which pad
  is used). Save states have a page. The settings window keeps only the mod list and the randomizer for players, opened
  from the Mods page.
- 2026-12-29: every faster option is an amount. **Sliding** covers slides down slopes and sidling along walls and narrow
  ledges; ladders are part of Climbing.
- 2026-12-29, seen in the game: with the GamePad's picture alone in a 16:9 window the options drew nothing. The picture leaves
  bars under a pixel high there, and the port's pages were drawn into the first bar (`gamepad_overlay_quad`, now the
  picture itself). The arrows beside a value were white tiles: their shape is in the picture's alpha (`thin_arrow`).

- The settings are listed with proposed verdicts in [settings-verdicts.md](../settings-verdicts.md), waiting for a
  decision together with the first menu design.
- The first frames of the audit (Ally, v0.6.2, 360 pad, one-screen play): Automatic and Xbox show the same Xbox
  letters on the HUD and in the item menu. Found: the buttons keep the game's pale round art, "Crouch" covers the RT
  label, and the game's A action is on Xbox B (confirm on the right-hand button).
- The Xbox layout works in the running game (Ally, 2026-12-22, raw pad inputs, frames looked at): talking and *Next* on A,
  the sword on X, B's item on B, *Back* on B in the item screen, the telescope, the Picto Box and first person, X
  cancelling a boomerang aimed with B, and dialog text naming the buttons that work in play. With Xbox pads connected
  and no controls file, Automatic picks it.
- 2026-12-30, seen in the boat with the Xbox layout: *Set Sail* on A, *Get Out* on X, *Cruise* on RT. Carrying, Medli and Makar are
  not seen (S002).
- Open: the item screen labels B's slot X, because B is *Back* there. It is what works on that screen, but the item is
  used with B afterwards.

Messages that send the player to the Wii U GamePad or ask for a touch (telescope, Hero's Charm, dungeon map, two of Sturgeon's
lessons, the sea chart, the treasure charts, the pause screen) are reworded as the game looks them up
(`runtime/src/mods/screen_words.h`), in the words of the US disc: English, French, Spanish. Left: German and Italian and any
European line that reads otherwise (no such disc here), and Sturgeon's third lesson, which is about playing on the GamePad. "+"
in a message is a button picture and follows the pad; the skip's hint is the X hold.
