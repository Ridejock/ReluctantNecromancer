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

Unknown fields, unknown layers, unresolved tile or prop references, missing files and rotation all fail with a path in the error string. There is no silent fallback.

The map must contain exactly these layers:

1. `Floor` — tile layer of slate variants from the atlas.
2. `Overlays` — tile layer drawn on top with binary alpha. Gid 0 is empty.
3. `Props_Y_Sort` — tile objects with bottom-center alignment. Tiled `y` is the bottom edge, so the base line is `y - 1` when the authored base line is the last cell row.
4. `Collision_CANDIDATE_NOT_APPROVED` — hidden candidate rectangles. The loader parses and validates them, then keeps them in data only.

Flip flags on tiles and props are kept. The diagonal / rotate bit is rejected. Object `rotation` must be 0.

Props resolve by the Tiled tileset `asset` property into `burial_grounds_prop_regions.json`. The atlas cell, base line and footprint come from that JSON, not from opaque bounds and not from the editor PNGs.

## Draw order

1. Floor
2. Overlays
3. Ground marks (raise ring, assault mark, runes)
4. Y-sorted props, corpses, units, the player and particles, keyed by base line
5. Trails, projectiles and air effects
6. HUD

Sort rules:

- Smaller base line draws first (farther up the screen).
- On a tie, the prop draws first.
- Player base line is the foot (`position.y`).
- Other units use `position.y + radius`.
- Corpses use `position.y + 8`.
- Particles use `position.y`.
- Props use the world base line from the atlas metadata.

Props stay fully opaque. There is no fade-behind.

The camera keeps the existing letterbox and uses integer nearest sampling at 1× (1 world unit = 1 px). Pixel snap is on.

## Collision

`Collision_CANDIDATE_NOT_APPROVED` never feeds movement, pathing or combat. `TerrainMap::CollisionAffectsSim()` is always false. F2 draws the candidate rectangles and prop base lines for inspection.

## Capture

```text
ReluctantNecromancer --stage map --shot map.png --hide-hud
ReluctantNecromancer --stage sort --frames 220 --capture sort-frames
ReluctantNecromancer --stage battle --shot battle.png
ReluctantNecromancer --stage battle --reduce-fx --shot battle-reduce.png
ReluctantNecromancer --stage markers --shot markers.png
```

`--reduce-fx` starts with F7 reduce-effects on. Grayscale captures are the same frames converted to luma so ally rings, corpse marks and prop outlines can be checked without hue.
