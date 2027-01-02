# The Reluctant Necromancer: Act I terrain atlas spec

**Status:** Agreed between the Art Director and Coder on Jan 1, 2027. The palette hierarchy is locked by Ervin. This is for native packing of the burial-ground concept.

## Grid and render
- The game renders at 1280×720, with 1 world unit = 1 px at 1×. Units use 48×48 cells, which is 3 tiles tall.
- **Tiles are 16×16 px.** An arena is an 80×45 grid.
- Pack a PNG atlas on a 16 px grid with no spacing or margin. Use binary alpha (0/255), nearest-neighbour, and no baked shadows, mipmaps or trimming.
- Maps are Tiled `.tmj`. Tile flip flags are allowed, but 90° rotation is not.

## Palette hierarchy (locked)
| Role | Base | Use |
|---|---|---|
| Cool slate | #5B6265 | main combat floor |
| Weathered stone | #777D7D | paths, foundations, paved accents |
| Packed earth | #817B6E | selective road sections only |
| Sickly green | #4C7050 / #80B577 / #B8D18B / #D8E9BA | necromancy FX and ally cues only; **never on the ground or on props** |
Keep floor texture low in contrast, with small value steps around each base. No warm reds and no green in walkable space. Dead grass stays tan and brown. Approved character palettes don't change.

## Layers
1. **Base floor:** one tile layer of 16×16 slate. Make at least 4 variants, including one almost blank. **Every variant must wrap seamlessly against every other variant** on all four edges, because the game picks variants per cell with a seeded random. Avoid repeating motifs such as the same three-pebble cluster. Before approval, check a 4×4 random repeat.
2. **Overlay:** a second tile layer drawn on top with binary alpha. It holds the stone paving patches (including a cracked version), packed-earth streaks and small debris. Patches span multiple tiles, with edges that break up irregularly rather than fading softly.
3. **Props:** Tiled object layer tile objects. These **y-sort with units, players, corpses and FX by base line.** When base lines are equal, the prop draws first.

## Props
- Cells come in whole-tile multiples, with the base on the bottom row and transparent padding kept. Use the characters' dark outline (#1C0F0F) and their light direction. Use one consistent 3/4 angle for every prop, so flat slabs match the upright stones.
- Target sizes, with units at 36–38 px:
  - Headstones (round, cross, broken): 20–26 px tall, in 16×32 cells.
  - Flat grave slab: 32×16 or 32×32.
  - Low wall segments: under unit waist height, in 16×32 or 32×32 cells, tileable horizontally.
  - Pillar: 16×32.
  - Mausoleum: about 48×64 (3 tiles wide). Place it at edges or where units won't linger behind it, because props never fade or turn see-through.
- Sit steel-grey props a little apart from Crown helmets and Undead skin in value. The outline must carry separation.

## Metadata (JSON next to the atlas)
For each prop, give:
- its cell rectangle in the atlas,
- its **base line** (a y value within the cell),
- its **footprint rectangle**, the ground contact under the base used for collision. Keep it a simple rectangle.
Never derive these from opaque bounds. The sprite itself never collides.

## Gameplay boundary
Prop collision changes how units move, so it goes through Ervin's playtest and sign-off like any combat change. The art itself doesn't depend on it.

## Acceptance
- Coder captures the arena at 1× on the real floor: a crowd of Crown infantry and archers, raised allies, eligible corpses and the necromancer, with props in front and behind.
- Include grayscale and reduced-effects checks.
- Boots and legs stay readable. Ally and corpse status is obvious without relying on hue alone, and nothing important hides behind props.
