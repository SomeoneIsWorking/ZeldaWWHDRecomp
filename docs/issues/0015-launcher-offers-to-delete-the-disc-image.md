---
id: 0015
title: RecompLauncher offers to delete the disc image the game reads
status: resolved
symptom: Free Up Space in RecompLauncher lists the player's .wux, .wud or .wua as no longer needed; without it the game does not start
state_items: []
tags: [setup, launcher]
created: 2026-12-30
updated: 2026-12-30
---

# RecompLauncher offers to delete the disc image the game reads

Reported and fixed by Xarishark in pull request 1 (2026-12-30).

Cause: `recomplauncher.json` sets `keeps_copy` and gave `{data}/game` as `folders.game` without a condition. The launcher takes
that folder for a whole copy. Since v1.2.0 a disc image or archive is read where it is, and `data/game` holds only `code`, `meta`
and `content.txt`.

Fix: the entry counts only when `{data}/game/content` exists (`if`, from the launcher's schema), which only a copied game folder has.
`test_recomplauncher.py` checks both cases. RecompLauncher itself was not run.
