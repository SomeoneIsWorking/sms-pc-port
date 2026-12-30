---
id: 0032
title: The game crashes in split screen when the second player pulls something
status: resolved
symptom: SIGSEGV in TMario::pulling, called from the second player's perform, ten minutes into a co-op game
state_items: []
tags: [co-op, crash]
created: 2026-12-30
updated: 2026-12-30
---

The user played 1.2.0 on the Ally and the game crashed ten minutes in (2026-12-30, 17:09, Ally).

In the Gooper Blooper fight both players pulled his mouth. The mouth lets a second taker take it from the first; then
`TMario::considerTake` cleared the first player's `mHeldObject`, their status stayed "pulling", and `TMario::pulling` read
the null actor.

Fixes (patch `zzzzzzzzzz-coop-held`, `port_coop_other_has`), in 1.2.1:

- A player no longer takes what the other holds: the Blooper's mouth and tentacles, Chain Chomps' tails, balls and nozzles.
- `considerTake` ends pulling and being carried when what they work on is gone. A carried player could lose their carrier the
  same way, as one who blinks after a hit ignores being thrown.
- A gate that has one player does not take the other: it would have forgotten the first in the middle of their warp.

Check: `tools/regress/coop_held.py` (1.2.0 crashes in it).
