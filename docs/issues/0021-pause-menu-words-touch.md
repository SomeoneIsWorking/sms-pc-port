---
id: 0021
title: The pause menu's words touch each other and the stage's name
status: resolved
symptom: With five items (a level) the words are packed edge to edge; with four (the plaza, the airstrip) QUIT GAME runs into the name plate
state_items: [S013]
tags: [ui, pause]
created: 2026-12-22
updated: 2026-12-22
---

Found playing the first hour (plan 0015).

Cause: `PauseExtraItemsLayout` (patch `zzzzz-pause-items-01`) made room for OPTIONS and QUIT GAME by moving
the rows closer only, 28 apart for words 24 high that lean 12 degrees. Fix: the words get smaller with the
rows: 0.84 of their size for five, 0.9 for four (34 apart).
