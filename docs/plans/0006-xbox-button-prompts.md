---
id: 0006
title: Xbox button prompts with Xbox shapes
status: done
created: 2026-12-15
---

# Xbox button prompts with Xbox shapes

Requested by the user on 2026-12-15 (Fedora desktop), item 6 of their list for the port.

## Request

Button prompts show Xbox buttons, drawn in the Xbox buttons' shapes.

## Design

The port already had an Xbox prompt style (platform/gx/src/gx_prompts.cpp), but its pictures came
only from `SMS_BUTTON_PROMPT_DIR`, which SMS Launcher fills; without the launcher nothing showed
(plan 0012). The pictures now come from the shared port-assets repo's `gamepad-xbox360` SVGs (the
`port-assets/` submodule), embedded at build time (platform/gx/CMakeLists.txt) and rasterised with
nanosvg (platform/gx/src/gx_prompt_art.cpp).

- A, B, X, Y: green, red, blue and yellow discs with white round-stroke letters.
- Z: the right bumper (RB); L and R: the triggers (LT, RT); the C-stick: the right stick (RS).
- A picture folder, when set, still replaces them.
- Xbox is the default style; the settings menu's Button Prompts option is always shown.
- The save state list draws its buttons (LB + RB) as pictures; a keyboard's key is written.

On 2026-12-15 (Fedora desktop) the user liked the stroke-lettered drawings first made for this
plan better than port-assets' set, and pointed at port-assets as the home for such art; the
drawings moved there (port-assets 725a1a2) instead of staying in the port.

## Progress

- Xbox pictures from port-assets, the Xbox default: the airstrip's talk prompt (`SMS_WARP=0,0`,
  field 1100) shows the port-assets B where the GameCube style shows the game's own.
- 2026-12-22 (Fedora): reopened, since the user says the buttons are not right. Only one prompt had been
  shown. Messages that name a button in words, and the rumble picture, still showed the GameCube's;
  plan 0015 has the audit and finishes this one.
- 2026-12-22: talk balloons, subtitles, words, the file select and the style change follow the setting
  (plan 0015, part 1). The quit window's keys are left.
- 2026-12-22: the quit window has the menus' buttons too; done with plan 0015.
