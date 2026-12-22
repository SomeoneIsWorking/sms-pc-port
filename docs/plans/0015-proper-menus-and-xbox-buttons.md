---
id: 0015
title: Super Mario Sunshine in-game menus and Xbox buttons made properly
status: planned
created: 2026-12-22
---

# Super Mario Sunshine: in-game menus and Xbox buttons made properly

Asked for 2026-12-22 (Fedora): the port feels careless. What bothers the user is its overlay menus, the
lack of proper Xbox buttons, and little care taken overall. The same complaint covers Wind Waker HD, Tears
of the Kingdom, Luigi's Mansion 3 and Super Mario Sunshine.

## Design

- The port's options are part of the game: opened from its own menus, in its fonts, colours, frames, sounds
  and motion, settings grouped into submenus with their own pages. No debug-style overlay is left in what
  players see.
- Every place the game shows a button shows the Xbox one: HUD, dialog, menus, tutorials and pictures with a
  button painted in. The style changes while the game runs. Art comes from `port-assets`.
- The rest of the careless feel is found by playing the first hour as a player would and listing what looks
  or behaves unlike a finished game, each as its own issue.
- Already there: an OPTIONS item in the pause menu (0005) and Xbox pictures (0006). 0006 records only one
  prompt as shown, so the other places are unproven.

## Done when

Frames from the running game show the new menus and the Xbox buttons in every kind of place listed, and the
user accepts them.
