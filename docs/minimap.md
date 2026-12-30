# The minimap

A map in the left bottom corner of the picture: the island Link is at, or the dungeon floor he is on. **Interface ›
Minimap** sets it: Off, Small (the start value) or Large. `minimap=0..2` in settings.ini, `WWHD_MINIMAP=0..2` for tests.

| Where | What it shows |
|---|---|
| The Great Sea, near the island of a square Link has been to | the island's map, Link or the boat, and where the wind blows |
| Out at sea, a square he has not been to, houses and caves | nothing |
| A dungeon whose map he has | the floor with its doors; his room bright, rooms he has not seen dark; the floor's name; Medli or Makar |
| ... with the compass | the chests still closed on this floor, and the boss at its door until it is beaten |
| Menus, talks, cutscenes, first person, the telescope, conducting, the Picto Box | hidden |

Aboard the boat it stands above the boat's compasses. Forsaken Fortress is drawn as on the first visit, turned, as the
GamePad does. Outside it, the island's map is shown. With One screen it is drawn too (looked at on Outset, 2026-12-30). It is not
drawn while another view shows only the GamePad's picture, or when the downloadable mod "HD minimap" is on, which draws the same map with more to set.

## How it works

- `runtime/src/mods/minimap_places.h`: pure rules (squares, floors, from the world to a plan); `minimap_places_test`.
- `runtime/src/mods/minimap.cpp`: `logic_step` runs once a logic step after the actors (`interp.cpp`, `025DE788`). It reads
  the game and never writes to it. Doors, chests and seen rooms are looked up again when Link changes room or floor and
  every 15 steps.
- Pictures come from the game's own layout archives while it runs (`game_layouts.h`): `BtnMapBalloon_00` the islands,
  `DungeonMapFloor_00` to `_05` the floors, `DungeonMapLink_00` and its neighbours the marks. Those of one place are kept.
- What it shows follows the Cemu graphic pack [Minimap HD](https://github.com/Chironeyes/The.Wind.Waker.HD-Minimap.HD) by
  Chironeyes (MIT). The code is this repository's own; the game's addresses were checked against the "HD minimap" mod.
