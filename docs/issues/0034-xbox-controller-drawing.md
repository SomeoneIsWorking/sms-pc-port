---
id: 0034
title: The Xbox style's controller drawing does not fit the others
status: investigating
symptom: The picture of the controller among the Xbox prompts is tilted and drawn like a cartoon, beside the plain, straight PlayStation one
state_items: [S012]
tags: [prompts, art]
created: 2026-12-30
updated: 2026-12-30
---

The user finds the drawing annoying (2026-12-30, on a sheet of all prompt pictures).

Cause: `platform/gx/CMakeLists.txt` took `devices/gamepad_picture`, an icon made for lists, for the Xbox and Steam Deck
styles, and `controllers/` for the other two.

Fix: both take `controllers/xbox`, drawn from the front like the PlayStation and Nintendo ones. `port-assets` has no
drawing of a Steam Deck.
