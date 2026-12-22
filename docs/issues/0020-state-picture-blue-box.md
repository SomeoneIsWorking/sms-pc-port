---
id: 0020
title: An empty blue box in a save state's picture
status: wontfix
symptom: A state's picture in the SAVE STATES list has a flat blue rectangle beside Mario
state_items: [S013]
tags: [ui, save-state, hud]
created: 2026-12-22
updated: 2026-12-22
---

Seen in the restyled list (plan 0015), Delfino Plaza, soon after arriving.

Cause: the game's own FLUDD hint balloon ("Try bounding off two walls...", `TGCConsole2::processAppearBalloon`),
which fades in, grows empty and then types its text. The state was saved in the quarter second before the text.
Frames 1286 to 1420 of the same input show the whole opening. The picture is what was on screen; nothing to fix.
