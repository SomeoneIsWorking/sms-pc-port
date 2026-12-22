# Caveats

- 2026-12-22: buttons named in words become button pictures in English text only
  (`src/button_words.cpp`). Other languages' messages keep the GameCube's names. Lifted by the same
  matching for each language's words.
- 2026-12-22: PlayStation, Steam Deck, Nintendo and keyboard prompts need SMS Launcher's pictures; without
  them those styles show Xbox buttons. Lifted by drawing those sets in `port-assets`.
