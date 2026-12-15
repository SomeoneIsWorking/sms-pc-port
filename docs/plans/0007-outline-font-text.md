---
id: 0007
title: Text from a scalable outline font
status: dropped
created: 2026-12-15
---

# Text from a scalable outline font

Requested by the user on 2026-12-15 (Fedora desktop), item 7 of their list for the port.

## Request

Text is drawn from a scalable outline font (the user calls it SVG text: crisp at any resolution, from TTF/OTF or SDF/MSDF rendering, not the SVG file format).

## Design

The game draws all its text from one bitmap font, `standard_fontEx.bfn`: a 512x512 sheet of 30 px
cells, 17 to a row from code 0x20, bold italic white letters with a black outline. Two ways were
previewed: the game's own letters with their edges rebuilt as distance fields at the screen's
resolution, or a TTF outline font styled like them.

## Progress

- Dropped on 2026-12-15 (Fedora desktop): shown the preview, the user found the HD texture pack's
  8x font sheets (GMS `gui/fonts`, installed by plan 0001) sharp enough.
