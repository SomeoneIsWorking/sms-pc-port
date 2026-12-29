# Caveats

- 2026-12-22: buttons named in words become button pictures in English text only
  (`src/button_words.cpp`). Other languages' messages keep the GameCube's names. Lifted by the same
  matching for each language's words.
- 2026-12-22: PlayStation, Steam Deck, Nintendo and keyboard prompts need SMS Launcher's pictures; without
  them those styles show Xbox buttons. Lifted by drawing those sets in `port-assets`.
- 2026-12-22: Bianco's lake inside its portal reflects the sky but not the land round it
  (`ext/portals/game/portal_scene.cpp`, `reflectSky`). Lifted by drawing the level mirrored first, at twice
  the portal's cost.
- 2026-12-22: the packages have no radar maps (`assets/maps`): they are drawn from the disc's own models, so
  they are game data. The radar shows its marks on a plain ground. Lifted by drawing them from the player's disc.
- 2026-12-22: a disc image whose path has " #" in it cannot be kept in `settings.txt`, where that starts a
  comment (`platform/port_runtime.cpp`). The game asks again each time. Lifted by quoting values.
- 2026-12-22: RecompLauncher's `RECOMPLAUNCHER_PAD` is not read: only Xbox pictures come with the game. Lifted
  with the other sets (above).
- 2026-12-29: in split screen the gyro aims for the first player only (`src/gyro_fludd.cpp`). Lifted by keeping a
  turn for each controller.
- 2026-12-29: with openSU's own "Gyro as mouse while held" mapped, mouse and gyro both turn the aim. Lifted by turning
  one of them off.
