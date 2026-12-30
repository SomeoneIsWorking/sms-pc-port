---
id: 0032
title: The game crashes in split screen when the second player pulls something
status: investigating
symptom: SIGSEGV in TMario::pulling, called from the second player's perform, ten minutes into a co-op game
state_items: []
tags: [co-op, crash]
created: 2026-12-30
updated: 2026-12-30
---

The user played 1.2.0 on the Ally and the game crashed ten minutes in (2026-12-30, 17:09, Ally).

The dump shows `TMario::pulling` under `TCoopMario::perform`: the second player's Mario was pulling something.
