# Infantry sprites

This pass replaces the Crown Infantry and Undead Infantry placeholders with the locked idle sheets. Archers and Shieldbearers of both factions keep their placeholder shapes. The simulation stays untouched: facing, rise presentation and draw order read snapshots and never write unit, hash or campaign state.

Authoritative art rules are in `docs/infantry-sprite-contract.md`. Tuning lives in `data/unit_sprites.json`. Unknown fields, missing fields, bad values, unresolved unit ids and missing sprite files fail at load with a path. Sprite paths must be relative and stay inside the asset root.

## Assets

| File | Layout | Art height |
|---|---|---|
| `assets/sprites/crown_infantry_idle.png` | 144×48, South / East / North | 38 px |
| `assets/sprites/undead_infantry_idle.png` | 144×48, South / East / North | 36 px |

West is the East cell drawn with Emerald `FlipX`, which mirrors the whole 48×48 cell. Textures load with nearest-neighbor filtering and no mipmaps. `scale` is **1**.

Each unit is placed by the fixed cell anchor `(24, 47)` at the sim feet. Placement never uses the lowest opaque pixel or trimmed bounds: Undead blade tips reach row 47 and are not foot anchors. Crown cloth stays red; Undead skin stays grey-green.

## Facing and animation

Facing uses the same rule as the protagonist, via the shared `SpriteAtlas` helpers: any nonzero horizontal component faces East/West; otherwise North/South. Diagonals therefore face East or West. Facing is kept when stopped.

Units derive facing from presentation data only:

- Movement between snapshots while seeking, regrouping or otherwise displacing.
- Direction to the current attack target while attacking.

There is no walk, melee or death animation yet. Units show their idle cell while moving. The draw origin stays on the foot anchor; this pass does not invent a bob.

## Readability kept from the placeholders

- Ally ground rings, assault/recall markers, raise runes, hit sparks, death bursts and release wisps still attach to unit positions.
- Hit flashes use the same additive overlay as the player.
- Health bars sit `characterHeight + healthBarPad` above the feet, so Crown bars sit slightly higher than Undead bars.
- The 0.4 s raise still reads: the Undead sprite fades and rises in over the remaining sim rise ticks and is fully planted when rise ends. Presentation does not extend rise time.
- F2 draws collision circles at the feet, plus the existing ranges and targets.
- Units Y-sort by feet. The player still draws on top of the army, with the warm foot ring.

## Capture

```text
ReluctantNecromancer --stage infantry --shot infantry-battle.png
```

`--stage infantry` places Crown and Undead infantry in several facings, keeps archer and shieldbearer placeholders, and puts the player in the allied crowd.

## Tests

Headless tests cover facing selection including diagonals and retention, attack facing toward the target, the fixed anchor and West mirror `x = 47 - x`, `unit_sprites.json` validation including unknown fields, unresolved unit and sprite references, absolute and parent paths, Y-sort with the player on top, rise presentation that does not exceed the sim rise time, health-bar height from data, shared player facing and anchor math, and sim-hash invariance with unit sprite presentation on or off.
