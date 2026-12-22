---
id: 0019
title: The co-op card names the Start button in words
status: resolved
symptom: The card says START where every other prompt shows the controller's button picture
state_items: [S013]
tags: [ui, coop, prompts]
created: 2026-12-22
updated: 2026-12-22
---

Seen in the restyled card (plan 0015). An Xbox controller has no Start: it is the Menu button, and the card
is to show its picture.

Cause: `gx_coop_overlay.cpp` drew the button's name as a word. Fix: it draws the Menu button's picture
(`promptStartImage`) whenever the prompts are Xbox's; other styles have no picture of Start and keep the word.
