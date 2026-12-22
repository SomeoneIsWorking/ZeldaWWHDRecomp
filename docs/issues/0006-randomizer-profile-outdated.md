---
id: 0006
title: The randomizer's compatibility profiles do not match this fork's hooks
status: open
symptom: setup can refuse a randomized game; test_randomizer_compat.py fails on the hook digest
tags: [randomizer, hooks]
created: 2026-12-22
updated: 2026-12-22
---

# The randomizer's compatibility profiles do not match this fork's hooks

Found on 2026-12-22 while preparing the cutscene skip for upstream. `tools/recomp/randomizer-{usa,eu,jp}.json` carry a
digest of every hook, so each hook this fork adds makes them out of date: the cutscene skip's wait (027F9994) and the
two for faster pushing (02379308, 023AA7A4).

- `mk_randomizer_profile.py` rebuilds a profile from the original game of that region and reviewed randomized copies of
  it. The in-app randomizer can make the copies.
- To settle before the fork's own release (plan 0004). The EU and JP profiles need those games.
