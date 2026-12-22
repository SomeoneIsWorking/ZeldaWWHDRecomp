# State

Current focus: S007, the first release (plan 0004).

| ID | What a player gets | State | Evidence or gap | Goals |
|---|---|---|---|---|
| S001 | Skipping a cutscene ends where watching it would | partial | plan 0001; not seen: a plain yes/no question, conducting inside an event | G002 |
| S002 | Xbox buttons in play and in the pictures | partial | plan 0002; not seen: carrying, Medli and Makar; some text still names "+" and the Wii U GamePad | G001 |
| S003 | Options in the game's own menu | partial | plan 0002; save states and the randomizer are only in the overlay | G001 |
| S004 | Faster doors, climbing, pushing, running and sailing | verified | plan 0002 | G002 |
| S005 | No GamePad placeholder on the TV screen | verified | issue 0003 | G001 |
| S006 | Setup step and data folder for RecompLauncher | partial | plan 0004; not tried in the launcher itself | G003 |
| S007 | Published packages for Linux and Windows | missing | plan 0004 | G003 |
| S008 | Randomized European and Japanese games | blocked | issue 0006 | G001 |

## Comparison baseline

[ZeldaWWHDRecomp](https://github.com/ZeldaWWHDRecomp/ZeldaWWHDRecomp) v0.6.2, and the game on the Wii U. The rows above are the
differences from both.

## Releases

Built on the maintainer's own machines, never by hosted workflows (Actions are off on this repository):
`tools/release/build_linux.py` and `tools/release/build_windows.py`.

- Linux x86-64 and Windows x86-64 are built on Linux.
- macOS and Android are missing: this version has not been built or played there, and no Mac can be reached from the
  build machines. The ARM builds of Linux and Windows are missing for the same lack of a test.
