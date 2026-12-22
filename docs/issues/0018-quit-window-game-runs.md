---
id: 0018
title: The game runs on behind the quit window
status: resolved
symptom: The quit window opened during play leaves the game running under it
state_items: [S013]
tags: [ui, quit]
created: 2026-12-22
updated: 2026-12-22
---

Found in the first hour's look at the port's windows (plan 0015). Mario can be hurt while the player reads
the question. The bug report's window already holds the game.

Cause: `GXPC_RequestQuit` only opened the prompt; nothing stopped the frame loop. Fix: `port_quit_hold`
(`platform/misc/quit_hold.cpp`) holds the loop between frames while the prompt is open, on the same held
presents as the feedback window (`gx::heldPresent`). An online game runs on: its world is shared.
