# Codemap

Direction: `decomp-patches` call `src/`; `src/` calls `platform/` through `src/port_include/*.h`;
`platform/` never calls game code except through hooks it is given.

| Module | Owns | Entry point |
|---|---|---|
| `platform/gx/src/gx_prompts.cpp`, `gx_prompt_art.cpp` | button prompts: style, device in use, pictures from `port-assets` | `port_button_glyph`, `gx::promptImage` |
| `platform/gx/src/gx_texture.cpp` | texture decoding, swapping a disc picture for a button or controller | `promptTexture` |
| `src/button_words.cpp` | buttons and sticks named in words in messages | `port_button_words`, `port_button_words_label` |
| `platform/misc/menu_letters.cpp`, `letter_art.cpp` | the menu words' lettering, letter by letter; decoding and measuring word pictures | `port_menu_letter` |
| `src/pause_item_art.cpp` | the pause menu's added words (OPTIONS, QUIT GAME) | `port_pause_item_art.h` |
| `src/menu_draw.cpp` | drawing for menus made by the port: text, lettering, headings, art, fills, sounds | `PortMenu` |
| `src/settings_menu.cpp` | OPTIONS: pages, rows, motion | `SettingsMenuOpen` |
| `src/savestate_menu.cpp` | the save state list | `port_savestate_menu.h` |
| `platform/misc/port_settings.cpp` | the options' pages, presets and saving | `port_settings_*` |
| `platform/misc/port_cheats.cpp` | the cheats and their page of OPTIONS | `port_cheat_settings` |
| `platform/gx/src/gx_settings*.cpp`, `platform/pad`, `platform/audio` | each module's own options | its `PortSetting` table |
| `platform/gx/src/gx_window_art.cpp` | drawing for windows over the picture (quit, feedback, notices, names, co-op's card): panel, the game's font, lettering, buttons | `gx::WindowArt` |
| `platform/misc/quit_hold.cpp`, `platform/bugreport` | holding the game under the quit prompt; feedback and its folder | `port_quit_hold`, `port_bug_report_run`; presents `gx::heldPresent` |
| `ext/portals/game` | the levels seen through the plaza's portals: loading a level's scenery, drawing it to a texture | `TPortalScene`; hooks `beforeDrawStage`, `gatePicture` |
| `platform/gx/src/gx_overlay.cpp`, `gx_warp_menu.cpp` | developer tools: performance panel, warp list; uploading panels | `developerTools`, `drawOverlayPanel` |

The rest of `platform/` is listed in `docs/DEVELOPMENT.md`.
