---
id: 0031
title: Some options need a restart or the next area
status: resolved
symptom: 120 fps cannot be chosen, or HD Textures is missing from OPTIONS, unless the game started with it
state_items: [S021]
tags: [menu, frame-rate, textures, widescreen]
created: 2026-12-29
updated: 2026-12-30
---

The user wants every option to take effect while the game runs, with no note about a restart (2026-12-29, Fedora desktop).
For the release after 1.1.0.

Causes and fixes (patches `live-options-01` to `03`):

- Frame Rate: the game read `port_frame_rate` only as a director started, and animations kept the speed worked out for the
  old rate. The stage now takes the rate up in the frame it changes; `J3DFrameCtrl` remembers which rate its speed is for.
- 120: the retrace clock was latched at the start. Its counter now always counts 119.88 Hz steps (`platform/vi`).
- HD Textures: the pack was not looked for when the game started with textures off (`gx_hires.cpp`, `scan`). It now is.
- Screen Format: the width waited for an area to load. The frame is rebuilt at once; camera, map screen and title card follow.
- Character: the option only selected. The choice now goes through the switch F4 uses, once play resumes.
- `PortSetting::deferred`, which marked an option that waits, is gone.
