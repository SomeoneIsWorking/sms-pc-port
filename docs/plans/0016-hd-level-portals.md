---
id: 0016
title: The picture inside the level portals in high definition
status: done
created: 2026-12-22
---

# The picture inside the level portals in high definition

Asked for 2026-12-22 (Fedora), with a frame from a video of the Bianco Hills portal: the view of the level
inside a painted portal looks very low quality, perhaps a small movie. The user would like it sharp, maybe
drawn from the level's own geometry.

## What the game does

- Every portal plays one looping movie, `data/ex128x144_q0.thp` (`MarDirectorLoadResource.cpp`): 300 frames of
  128x144, three strips of 128x48, one each for Bianco Hills, Ricco Harbor and Gelato Beach. A portal shows 128x48
  pixels.
- `TModelGate::perform` binds the movie's Y, U and V planes as the gate model's first three textures.
- The HD movie pack makes the strips 384x144. The texture pack has 4x frames of the same movie, but the portal
  looks the same with the pack on.
- The movie is a camera flight over the levels' own maps and skies, which are on the disc
  (`data/scene/<level>0.szs`: `map/map/map.bmd`, `sky.bmd`, `sea.bmd`).

## Design

The portals show the levels themselves, drawn live from their own geometry (`ext/portals/README.md`), on flights
that follow the movie's: round Bianco's windmill, past Ricco's ship, over Gelato's beach.

## Progress

- 2026-12-22: built. Shown in the plaza at all three portals: 4:3 and widescreen, split-screen co-op, the HD
  texture pack, a save state saved and loaded, OpenGL and Vulkan, and the jump into Bianco. An open portal in view adds
  6% to the plaza's instructions; with none, the draw count is the old one. Loading adds under 0.2 s.
- 2026-12-30: the user has seen the portals in the game and likes how they look.
