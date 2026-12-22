# Level portals

The picture inside a painted portal in Delfino Plaza is the level itself, drawn live, instead of the game's
movie (128 x 48 pixels a portal). Bianco Hills, Ricco Harbor and Gelato Beach have one; a portal without an
entry, or whose level the disc lacks, keeps the movie.

## How it works

- `game/portal_scene.cpp` (`TPortalScene`): one level, loaded from its own archive (`/data/scene/<level>.arc`)
  into the stage's heap: map, sky, sea, river and the placed scenery the level's `scene.bin` lists (an
  allow-list: windmills, trees, bridges and the like). None of the level's actors run. It has its own draw
  buffers and puts the game's view and buffers back after drawing.
- `game/portals.cpp`: which portal shows which level, the flight round it (one turn in ten seconds, as the
  movie), and when it is drawn.
  - `stageSetup` loads the levels and points the gate material's first texture at the picture; the material then
    passes that texture through instead of adding up Y, U and V.
  - `gatePicture` notes a gate that a view can show: open (the player is near), in front of the view, facing it.
  - `beforeDrawStage` draws the noted ones again into the empty frame, copies each to its texture
    (`GXPC_CopyAsPicture`: mipmaps, no write-back) and clears what it drew. A closed or unseen portal costs
    nothing.

The picture is the frame's own height at any internal resolution. Bianco's lake reflects the sky alone, not
the land: the sky is drawn once more upside down, by depth only where the water is, and the water tints it. The
game's own reflection is a mirrored second drawing of the level.

## Checking it

Open portals need a file with the levels unlocked and Mario within 1000 units: `SMS_WARP=1,5`, then walk to a
portal. The log says `[portals] Gate shows bianco0` for each.
