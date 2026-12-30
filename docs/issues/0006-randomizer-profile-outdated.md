---
id: 0006
title: The randomizer profiles do not match this fork's hooks
status: wontfix
symptom: setup refuses every randomized game since v1.3.0; test_randomizer_compat.py fails on the hook digest
tags: [randomizer, hooks]
created: 2026-12-22
updated: 2026-12-30
---

# The randomizer's compatibility profiles do not match this fork's hooks

Found on 2026-12-22 while preparing the cutscene skip for upstream. `tools/recomp/randomizer-{usa,eu,jp}.json` carry a
digest of every hook, so each hook this fork adds makes them out of date: the cutscene skip's wait (027F9994) and the
two for faster pushing (02379308, 023AA7A4).

- `mk_randomizer_profile.py` rebuilds a profile from the original game of that region and reviewed randomized copies of
  it. The in-app randomizer can make the copies.
- The USA profile was rebuilt on 2026-12-22 from the seed `MenuFocus336` (Quiet Swift Sail, Classic Mode, dungeon
  entrance shuffle). It gained the three hooks and their functions; every function hash from before is the same.
- The EU and JP profiles need those games, which are not at hand. Until then a randomized game of those regions is
  refused by the setup, and two tests of `test_randomizer_compat.py` fail.

Since v1.3.0 the USA profile is out of date too: the hooks of the options, the page turn, the minimap and the live language came
after it, so randomized games of all three regions are refused. The user does not care about the randomizer (2026-12-30), so this
is left.

If it is taken up: setup always has the original game a seed is made from. Comparing each hooked function with that original, and
shipping only the hashes of the reviewed differences, needs no profile per hook set and no European or Japanese game.
