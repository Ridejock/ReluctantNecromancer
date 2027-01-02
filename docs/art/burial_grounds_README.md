# Act I Burial Grounds — terrain artwork candidate

Native packing follows the supplied `terrain_atlas_spec.md` (Jan 1, 2027). Ready for Art Director inspection and Coder's real-engine visual gate. No gameplay implementation or collision activation is included.

## Runtime art

- `burial_grounds_atlas.png`: 128×128 transparent RGBA PNG, 16×16 grid, zero margin/spacing, no trimming, mipmaps, baked shadows or soft-alpha edges. Use nearest-neighbour. Only the cool-slate floor cells are fully opaque. All 4 variants share exactly the approved #5B6265 border on all sides. At least one is nearly blank (255/256 base pixels). Base variation recommended weighting 52/22/8/18% in the sample; final per-cell seeded random selection belongs to Coder.
- `burial_grounds_prop_regions.json`: explicit cell regions, anchor/base line and footprint rectangles in local pixel coordinates; includes floor and overlay regions. All artwork sizes follow the supplied spec. Prop cells are intentionally padded above the base line. Use one world unit per pixel.
- `props/*.png`: lossless copies of the corresponding prop atlas regions, only for variable-sized Tiled object editing. The unified atlas is the runtime art source; no duplicate art generation.
- `burial_grounds_art_test.tmj`: 80×45 orthogonal 16 px art-test map; floor and overlay tile layers use the same atlas. Prop objects use the lossless prop images, bottom-center alignment. Their Tiled y is the bottom **edge**, so the actual last-row base line is Tiled y−1. Draw props with units, corpses, player and FX by base line; tie → prop first. No rotation. Only flip when acceptable for the viewpoint. This is a visual sample layout, not an approved encounter.
- `Collision_CANDIDATE_NOT_APPROVED` is a separately hidden object layer of rectangles. Hidden visibility is not gameplay permission: Coder must explicitly exclude those rectangles from runtime collision until Ervin approves after playtest. Footprints are chosen simple local rectangles, never inferred at runtime from opaque bounds; artwork does not collide.
- `terrain_qa.txt`: independently verified atlas geometry/palette/alpha, every base edge, wall seam, prop crop and base line, footprint bounds, map JSON dimensions and tile/prop references. Tiled and the game were not available here to open or run the map. Coder must confirm import and sorting in engine.

## Grid locations (zero-based)

Four slate tiles: (0,0), (16,0), (32,0), (48,0); each 16×16. Two tiny debris overlays at (64,0), (80,0), each 16×16. Four 32×32 overlays start at x 0,32,64,96 on y16 (paving / cracked / edge / packed earth). Each 32×32 stamp is 2×2 16 px tile cells and can be placed independently over the base layer.

| Prop | Atlas x,y | Cell | Base row | Proposed footprint x,y,w,h |
|---|---|---|---|---|
| Round headstone | 0,48 | 16×32 | 31 | 2,26,12,6 |
| Cross headstone | 16,48 | 16×32 | 31 | 2,25,12,7 |
| Broken headstone | 32,48 | 16×32 | 31 | 2,26,12,6 |
| Slab | 0,80 | 32×16 | 15 | 3,6,26,10 |
| Low wall | 32,80 | 32×32 | 31 | 0,25,32,7 |
| Wall end | 0,96 | 32×32 | 31 | 1,24,30,8 |
| Pillar | 48,48 | 16×32 | 31 | 2,24,12,8 |
| Mausoleum | 64,48 | 48×64 | 63 | 4,46,40,18 |

The low wall has a 15 px opaque height and identical left/right edge profiles; the end's left edge matches it. All props have an opaque bottom contact, characters' #1C0F0F outline, no reserved necromancy-green swatch, and the original concept's upper-left light. The mausoleum should remain outside major fight paths; it is an opaque prop, not a fade-through building.

## Review images

The 1280×720 arena pictures are offline composites of actual game sprite files and this atlas, not engine screenshots. The colored version illustrates candidate green ally rings and distinct corpse diamonds; these are not baked into floor or props and are not shipped as new marker art. Grayscale and 4×4 repeats included. Coder still needs real-size and actual-speed captures with existing FX, including a headstone behind an infantryman, props in front/behind, reduced effects, and crowds. No balance or pathfinding changes approved.

## Provenance

Original ImageGen burial-ground concept by Dot following the approved visual hierarchy, generated after jam start. Native nearest-neighbour palette-restricted crop and packing with ImageMagick/technical pixel-cluster assembly; adjusted prop cell scale, common tile edges, quiet floor detail, transparent paving/earth patches, and a small wall join. No third-party assets. Include in jam art/AI disclosure log.
