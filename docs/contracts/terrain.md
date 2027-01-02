# Terrain loader and sort contract

This pass draws the Act I burial-ground art-test map. It is presentation only. The simulation, movement, pathing and M2 balance tables stay unchanged.

## Files

| File | Role |
|---|---|
| `assets/terrain/burial_grounds_atlas.png` | Runtime atlas. Nearest filtering, binary alpha. |
| `assets/terrain/burial_grounds_prop_regions.json` | Grid, atlas size, ground tiles, overlay rects, prop cell rects, base lines and footprints. |
| `assets/terrain/burial_grounds_art_test.tmj` | 80×45 orthogonal map, 16 px tiles. |
| `assets/terrain/props/*.png` | Tiled editor copies only. The game never loads them. |

JSON parsing stays in `TerrainData.cpp`. Public headers expose no third-party types.

## Load rules

Unknown fields, unknown layers, unknown custom properties, unresolved tile or prop references, missing files and rotation all fail with a path in the error string. There is no silent fallback. The map may keep its existing `purpose` property; when present it must be a string with the art-test disclosure value. Layers and props must be visible, opacity 1, and offset 0. The hidden `Collision_CANDIDATE_NOT_APPROVED` layer is the one allowed exception for visibility. Duplicate prop tile ids, duplicate tileset properties, repeated `sortY` properties, and duplicate collision `propObjectId` values fail. Vertical flips on props fail; horizontal flips stay allowed. Each collision candidate rectangle must match its prop footprint. Atlas paths are compared as resolved full paths.

Each encounter names a `terrain` map. The field must exist, and the map pixel size must match the arena.

The map must contain exactly these layers:

1. `Floor` — tile layer of slate variants from the atlas.
2. `Overlays` — tile layer drawn on top with binary alpha. Gid 0 is empty.
3. `Props_Y_Sort` — tile objects with bottom-center alignment. Tiled `y` is the bottom edge, so the base line is `y - 1` when the authored base line is the last cell row.
4. `Collision_CANDIDATE_NOT_APPROVED` — hidden candidate rectangles. The loader parses and validates them, then keeps them in data only.

Tile flip flags are kept. Horizontal prop flips are kept. Vertical prop flips, the diagonal / rotate bit, and object `rotation` are rejected.

Props resolve by the Tiled tileset `asset` property into `burial_grounds_prop_regions.json`. The atlas cell, base line and footprint come from that JSON, not from opaque bounds and not from the editor PNGs.

## Draw order

1. Floor and Overlays, pre-baked into one texture at load
2. Ground marks (raise ring, assault mark, runes)
3. Y-sorted props, corpses, undead death animations, units, the player and non-rise particles, keyed by base line
4. Trails, projectiles and air FX, drawn above props
5. HUD

Sort rules:

- Smaller base line draws first (farther up the screen).
- On a tie, the prop draws first.
- The player is y-sorted with the other units.
- Player and sprite units, including shieldbearers, use the foot (`position.y`).
- Placeholder units with no sprite use `position.y + radius`.
- Sprite corpses and undead death animations use the same foot line as the live unit (`position.y`), so a death just behind a prop stays behind that prop.
- Placeholder corpses use `position.y + 8`.
- Corpses hidden by an in-progress raise are skipped.
- Rise particles stay in the ground-effects pass and are not sorted again.
- Other particles use `position.y` and keep the raise dimming from `RiseFxScaleAt`.
- Props use the world base line from the atlas metadata.

Props stay fully opaque. There is no fade-behind.

The camera keeps the existing letterbox and uses integer nearest sampling at 1× (1 world unit = 1 px). Pixel snap is on.

## Collision

`Collision_CANDIDATE_NOT_APPROVED` never feeds movement, pathing or combat. Nothing under `src/Sim` includes terrain headers.

Selective collision is opt-in for playtest only, via `--terrain-collision`. Normal play leaves it off. Each prop in `burial_grounds_prop_regions.json` has a required boolean `solid`. When the switch is on, solid props block units at their ground `footprintRect`, not at the full sprite height. The mausoleum, pillars and low walls are solid. Headstones and grave slabs are not. A missing or non-boolean `solid` fails with a path in the error string.

F2 draws solid ground footprints in red. While collision is off, non-solid candidate footprints are drawn faintly so the selective set can be compared.

## Capture

```text
ReluctantNecromancer --stage map --shot map.png --hide-hud
ReluctantNecromancer --stage sort --shot-tick 12 --shot sort.png --hide-hud
ReluctantNecromancer --stage battle --shot battle.png
ReluctantNecromancer --stage battle --reduce-fx --shot battle-reduce.png
ReluctantNecromancer --stage markers --shot markers.png
ReluctantNecromancer --stage raisenearprop --shot raise.png --hide-hud
```

`--reduce-fx` starts with F7 reduce-effects on. `--grayscale` is a runtime presentation mode: colours and sprite textures are converted to luma while the frame is drawn.
