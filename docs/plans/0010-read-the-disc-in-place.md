---
id: 0010
title: The game's files are read from the player's disc image
status: done
created: 2026-12-25
---

# The game's files are read from the player's disc image

The user, 2026-12-24: a port reads the original disc image where it is; setup makes no copy of it, and an installed copy goes
once the port on that machine reads the image. Mods, the language packs and the randomizer keep working.

## What stays on the disk

- `game/code` and `game/meta` (about 20 MB): setup compiles the program, and the icon and title are read from many places.
- `game/content` (1.7 GB, 1,007 files) goes. `game/content.txt` names the image and the key file instead, as paths; no key is
  copied, printed or logged. A file that does lie in `game/content` still wins over the image, so a folder made by an older
  setup, or a player's own changed file, works as before.

## Parts

1. `tools/wudextract/` becomes a library both the extractor and the game link: `disc.h` opens a `.wud`, `.wux` or `.wua`,
   lists the title's files and reads any part of one. The extractor keeps its commands and exit codes and gains `cat`.
   Several threads read at once: positional reads, one cache of decrypted blocks with its own lock.
2. `runtime/src/game_files.h` owns the installed game's files: is it there, its size, open, read a part, list a folder, without
   case as on the Wii U. Everything that opened a path under `game/content` goes through it: `hle/fs.cpp`,
   `game_languages.cpp`, `editor/stage_files.cpp`, `overlay/game_font.cpp`, and in `mods/` the stage, model, placement, walk
   and layout readers.
3. The mod tools in Python take `--game`: their one reader of game files asks `wwhd-extract cat` for what is not in the folder.
4. Setup: chooses the image and keys as before, writes `content.txt`, extracts only `code` and `meta`. An update removes the
   old `content` folder after the image's files have been compared with it. When the image or key file is gone at start, the
   setup window opens and says which file is missing.
5. `data/toolchain` holds a compiler cache that a finished setup does not need; setup prunes it.

## Proof

- Every file of the image read through the game's own reader has the bytes of the extracted copy, on each machine.
- Random small reads and streaming, image against loose files on the same drive, decryption included.
- The product: title, a saved game and a dungeon from the image, and one model mod and one stage mod.

## Progress

- 2026-12-24, Fedora: 1,018 files, 0 different from the extracted copy (`wwhd-extract compare`).
- 2026-12-25, Fedora, with only `code`, `meta` and `content.txt`: title, a saved game, Forbidden Woods and a cave played. A mod
  that replaces a room showed its changed textures, and two mods with stages of their own were built from the image.
- Speed, MiB/s, loose files and image (`extract_bench`, median of nine, the same drive): 4 KiB random 11.1 / 3.5, 64 KiB
  random 72 / 20 (four threads 79 / 27), streaming 270 / 255 (four threads 234 / 220). The disc is encrypted and hashed in
  64 KiB blocks, so a small read costs a whole one; the game reads whole archives.
- 2026-12-25, Ally: 1,007 files of its extracted copy, 0 different. Speed there, loose files and image: 4 KiB random 19.3 / 6.9,
  64 KiB random 188 / 50 (four threads 485 / 180), streaming 708 / 229 (four threads 1353 / 545).
- 2026-12-25: both installs updated from the v1.2.0 Linux zip; each loaded a saved game, Forbidden Woods and a cave from the
  image, then its extracted copy was deleted. The Ally's folder went from about 5.2 GB to 2.0 GB, Fedora's from 5.2 GB to 1.8 GB.
- 2026-12-25: v1.2.0 is published. The AppImage and the Windows package (under Wine) each set themselves up from the disc image
  and played a saved game, Forbidden Woods and a cave.
