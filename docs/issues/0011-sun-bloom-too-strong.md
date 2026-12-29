---
id: 0011
title: The sun's glow is too strong
status: resolved
symptom: the bloom around the sun is more than it should be
state_items: []
tags: [picture, bloom]
created: 2026-12-29
updated: 2026-12-29
---

# The sun's glow is too strong

Reported by the user on 2026-12-29 (device not said): the bloom of the sun is somewhat too much.

The look wanted: the user believes they played with the preset "Less sky bloom" of the Cemu graphic pack "Contrasty"
(Enhancements/WindWakerHD_Contrasty, CC0). What that preset does, read from its shaders:

- the sky dome's colour is drawn at 0.53 / 0.55 / 0.58 of the game's (red / green / blue);
- the copy pass the bloom levels go through is drawn at 0.58;
- the finished picture gets a gamma of 1.05 and a slight contrast curve (0.2).

Done in v1.3.0: the glow starts at 50% and the sky at 70%, both on the Graphics page. The sea was compared with the original
(100%) in the running game: the sky is a deeper blue, the clouds keep their shape and the glare is gone. At the pack's 55% the
haze over the sea turned olive and the far islands were lost in it, so the default stays above it. The pack's gamma and
contrast curve were not taken over. Not looked at: the sun itself low in the sky.
