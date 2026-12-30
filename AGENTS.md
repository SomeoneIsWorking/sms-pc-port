# Super Mario Sunshine port

The shared rules are the global `AGENTS.md`; this file holds the repository's facts.

- `decomp/` is the pinned decompilation, never edited. `decomp-patches/*.patch` apply over it in name
  order at configure time, into `<build>/patched`. A patch starts with a `Reason:` line; `tools/mkpatch.sh`
  makes one.
- `src/` is the port's code inside the game library (its statics are saved by save states), `platform/`
  the host's, `ext/` optional features. `docs/codemap.md` says where a concept belongs.
- Build: `cmake -S . -B build/linux-64`, then `make -C build/linux-64 -j4 sms`. A patch or new file needs
  the configure step again.
- Focused tests: configure with `-DSMS_GX_BUILD_TESTS=ON`; `sms_port_settings_test`,
  `sms_button_words_test`, `sms_gyro_aim_test`, `sms_movie_installer_test`. Checks that run the game are in `tools/regress/`.
- Nothing here simulates input: a run starts in its stage (`SMS_WARP` with `SMS_WARP_DIRECT=1`) or loads a state
  (`SMS_LOAD_STATE`), and a check sets the game's own data under gdb.
- A run needs `SMS_HIDDEN_WINDOW=1`, its own `SMS_SAVE_DIR`, and a copy of
  `tools/regress/empty-settings.txt` as `SMS_SETTINGS`: the options menu writes to that file.
- `SMS_WARP`, `SMS_LOAD_STATE`, `SMS_WINDOW_SHOTS` and the rest are in `docs/DEVELOPMENT.md`.
- Packages: `python3 tools/release/release.py linux|windows` (`docs/DEVELOPMENT.md`, Releases).
