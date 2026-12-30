# State

Current focus: separate volume sliders (plan 0011). The rest of ZeldaWWHDRecomp v0.6.3 (2026-12-29) stays out; online co-op is
not wanted in this game at all (user, 2026-12-30).

| ID | What a player gets | State | Evidence or gap | Goals |
|---|---|---|---|---|
| S001 | Holding X runs a cutscene along fast, with its music, and it ends where watching would | partial | plan 0001; the hold was seen through the Hero's Shield scene (1004 steps in under three seconds) without sound; its music is not heard yet; not seen: a plain yes/no question, conducting inside an event | G002 |
| S002 | Xbox buttons in play and in the pictures | partial | plan 0002; the boat was looked at; not seen: carrying, Medli and Makar; messages that named the Wii U GamePad are reworded in English, French and Spanish, German and Italian are not | G001 |
| S003 | Options in the game's own Options menu | partial | plan 0002; published in v1.3.0; its pages were looked at in the running game; the language changes while the game runs (seen from English to French; "GAME OVER" follows with the next area); the minimap was seen on two islands and in Dragon Roost Cavern; the mod list and the randomizer still open in a window of their own; not seen by the player yet | G001 |
| S004 | Faster doors, climbing, sliding, pushing, running and sailing, each by an amount | partial | plan 0002; sliding down a slope is proven in `traversal_runtime_test`, not seen in play | G002 |
| S005 | No GamePad placeholder on the TV screen | verified | issue 0003 | G001 |
| S006 | Setup step and data folder for RecompLauncher | partial | plan 0004; both v1.1.0 packages set up and played by their `recomplauncher.json`; not tried in the launcher itself | G003 |
| S007 | Published packages for Linux and Windows | verified | release v1.3.1; Windows seen under Wine at v1.3.0, not on Windows itself | G003 |
| S009 | Published packages for macOS, Android and ARM | missing | see Releases below | G003 |
| S010 | Shaders ready before play | verified | plan 0007, release v1.1.0; Windows seen under Wine; places the sweep does not reach still compile in play | G001 |
| S011 | The game is read from the disc image or archive, no second copy | verified | plan 0010, release v1.2.0; compared and played from the image on Fedora and the Ally, both installs without a copy; Windows seen under Wine | G003 |
| S012 | Music, sound effects, voices and ambience each have a volume | partial | plan 0011; Music measured in play; which sounds count as voices or ambience is not checked by ear | G001 |
| S008 | Randomized games | missing | issue 0006: refused since v1.3.0; the user does not care about them | G001 |

Decompilation: `decomp/`, the fork SomeoneIsWorking/wwhd (branch `port`); findings about the game go there first (plan 0009).

## Comparison baseline

[ZeldaWWHDRecomp](https://github.com/ZeldaWWHDRecomp/ZeldaWWHDRecomp) v0.6.2, and the game on the Wii U. The rows above are the
differences from both.

## Releases

Built on the maintainer's own machines, never by hosted workflows (Actions are off on this repository):
`tools/release/build_linux.py` and `tools/release/build_windows.py`. A finished build leaves its archives and the downloads; the
archives in `build/dist` go once the published files have the same checksums. The game copy, save and states for tests are in
`env-assets/`.

- Linux x86-64 and Windows x86-64 are built on Linux.
- macOS and Android are missing: this version has not been built or played there, and no Mac can be reached from the
  build machines. The ARM builds of Linux and Windows are missing for the same lack of a test.
