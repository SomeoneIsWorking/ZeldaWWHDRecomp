---
id: 0016
title: The item screen opens in a small window over the pause screen
status: resolved
symptom: pausing shows the pause banner with the GamePad's item screen as a small picture in the corner
state_items: [S003]
tags: [menu, display]
created: 2026-12-30
updated: 2026-12-30
---

# The item screen opens in a small window over the pause screen

Said by the user on 2026-12-30 (Fedora), on the picture of the pause screen: it should be the single screen way instead, as in the
copy they played on the Ally. That copy has `oneScreen=1` saved.

Cause: `runtime/src/one_screen.h:default_on` turned One screen on for Android only, although `docs/settings-verdicts.md` had it on for
everyone. It is on now, unless another view or the Pro Controller was chosen before.
