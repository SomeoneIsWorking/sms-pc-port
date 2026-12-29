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
  `sms_button_words_test`, `sms_gyro_aim_test`. Scripted runs of the game are in `tools/regress/`.
- A scripted run needs `SMS_HIDDEN_WINDOW=1`, its own `SMS_SAVE_DIR`, and a copy of
  `tools/regress/empty-settings.txt` as `SMS_SETTINGS`: the options menu writes to that file.
- `SMS_WARP`, `SMS_AUTOPRESS`, `SMS_WINDOW_SHOTS` and the rest are in `docs/DEVELOPMENT.md`.
- Packages: `python3 tools/release/release.py linux|windows` (`docs/DEVELOPMENT.md`, Releases).
