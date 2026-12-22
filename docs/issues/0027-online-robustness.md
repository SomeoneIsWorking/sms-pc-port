---
id: 0027
title: Online play takes what other games send more carefully
status: resolved
symptom: What another player's game sends was not checked everywhere it is used
state_items: [S018]
tags: [multiplayer]
created: 2026-12-22
updated: 2026-12-23
---

Asked for by the coordinator before the first release was listed: read all that a game and its host take from others.

Every message of `net/`, `sync/` and `game/` was read, and the checks it needed are at the reader of each: what it
takes is held to what the game can use (`ext/multiplayer/README.md`, What the others send). The details follow once
the port this one is made from has had time to answer; they were sent there privately.

Checked by `mp_net_test`, `mp_flags_test` and an online session.
