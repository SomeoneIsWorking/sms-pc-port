# Codemap

Direction: `decomp-patches` call `src/`; `src/` calls `platform/` through `src/port_include/*.h`;
`platform/` never calls game code except through hooks it is given.

| Module | Owns | Entry point |
|---|---|---|
| `platform/gx/src/gx_prompts.cpp`, `gx_prompt_art.cpp`, `gx_key_art.cpp` | button prompts: style, device in use, pictures from `port-assets` | `port_button_glyph`, `gx::promptImage` |
| `platform/gx/src/gx_texture.cpp` | texture decoding, swapping a disc picture for a button or controller | `promptTexture` |
| `src/button_words.cpp` | buttons and sticks named in words in messages | `port_button_words`, `port_button_words_label` |
| `platform/misc/menu_letters.cpp`, `letter_art.cpp` | the menu words' lettering, letter by letter; decoding and measuring word pictures | `port_menu_letter` |
| `platform/pad/gyro_aim.*` | the controller's motion sensors as a turn: rest error, gravity, speed | `port_gyro_take` |
| `platform/pad/player_devices.*` | which device plays for which player, over Lucent's `player_devices` | `PlayerDevices` |
| `platform/pad/pad.cpp` | reading the devices; when a controller joins, leaves or takes over | `PADRead`, `port_coop_*`, `pad_device_give` |
| `platform/pad/device_rows.*` | the Devices page of OPTIONS | `port_device_settings` |
| `src/gyro_fludd.cpp` | what the gyro's turn aims, by what Mario does | `port_gyro_fludd.h` |
| `src/pause_item_art.cpp` | the pause menu's added words (OPTIONS, QUIT GAME) | `port_pause_item_art.h` |
| `src/menu_draw.cpp` | drawing for menus made by the port: text, lettering, headings, art, fills, sounds | `PortMenu` |
| `src/settings_menu.cpp` | OPTIONS: pages, rows, motion | `SettingsMenuOpen` |
| `src/savestate_menu.cpp` | the save state list | `port_savestate_menu.h` |
| `platform/misc/port_settings.cpp` | the options' pages, presets and saving | `port_settings_*` |
| `ext/multiplayer/net/mp_browse.*` | finding the games on the local network | `mp::Browser` |
| `ext/multiplayer/sync/mp_lan.*`, `mp_settings.cpp` | the Multiplayer page: its rows for games, its options | `port_lan.h` |
| `platform/misc/port_cheats.cpp` | the cheats and their page of OPTIONS | `port_cheat_settings` |
| `platform/gx/src/gx_settings*.cpp`, `platform/pad`, `platform/audio` | each module's own options | its `PortSetting` table |
| `platform/gx/src/gx_window_art.cpp` | drawing for windows over the picture (quit, feedback, notices, names, co-op's card): panel, the game's font, lettering, buttons | `gx::WindowArt` |
| `platform/misc/quit_hold.cpp`, `platform/bugreport` | holding the game under the quit prompt; feedback and its folder | `port_quit_hold`, `port_bug_report_run`; presents `gx::heldPresent` |
| `ext/portals/game` | the levels seen through the plaza's portals: loading a level's scenery, drawing it to a texture | `TPortalScene`; hooks `beforeDrawStage`, `gatePicture` |
| `platform/paths` | where the player's files, caches and shipped files are: the checkout, a package, RecompLauncher's folder | `port_paths::data`, `cache`, `playerFile`, `assetRoots` |
| `platform/thp/install` | installing the HD movies: catalog, download, patching, the HD Movies option | `hd_movies::Installer`; `port_movie_settings` |
| `platform/thp/hd_movie_pack.cpp` | which HD movie pack plays; `platform/dvd/dvd.cpp` opens its movies | `port_hd_cutscene_directory` |
| `platform/disc/disc_choice_window.cpp`, `setup/` | asking for the disc image: the game starts `sms-setup` (SDL3, `shared/setup-ui`) and reads its answer; which discs are taken | `port_choose_disc`; `disc_choice.h` |
| `packaging/`, `cmake/product.cmake` | the product's name and version (`product.json`), the desktop entry, metainfo, icon and RecompLauncher's setup file | `sms_product.h` |
| `tools/release` | building and packing the releases; `archives.py` pins every download | `release.py` |
| `platform/gx/src/gx_overlay.cpp`, `gx_warp_menu.cpp` | developer tools: performance panel, warp list; uploading panels | `developerTools`, `drawOverlayPanel` |

The rest of `platform/` is listed in `docs/DEVELOPMENT.md`.
