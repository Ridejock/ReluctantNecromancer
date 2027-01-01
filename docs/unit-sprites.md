# Infantry sprites

This pass replaces the Crown Infantry and Undead Infantry placeholders with the locked idle and walk sheets. Archers and Shieldbearers of both factions keep their placeholder shapes. The simulation stays untouched: facing, rise presentation and draw order read snapshots and never write unit, hash or campaign state.

Authoritative art rules are in `docs/infantry-sprite-contract.md`. Tuning lives in `data/unit_sprites.json`. Unknown fields, missing fields, bad values, unresolved unit ids and missing sprite files fail at load with a path. Sprite paths must be relative and stay inside the asset root.

## Assets

| File | Layout | Art height |
|---|---|---|
| `assets/sprites/crown_infantry_idle.png` | 144×48, South / East / North | 38 px |
| `assets/sprites/undead_infantry_idle.png` | 144×48, South / East / North | 36 px |
| `assets/sprites/crown_infantry_walk.png` | 192×144, 4 columns × South / East / North | 38 px contact, 39 px passing |
| `assets/sprites/undead_infantry_walk.png` | 192×144, 4 columns × South / East / North | 36 px contact, 37 px passing |

West is the East cell drawn with Emerald `FlipX`, which mirrors the whole 48×48 cell. Textures load with nearest-neighbor filtering and no mipmaps. `scale` is **1**.

Each unit is placed by the fixed cell anchor `(24, 47)` at the sim feet. Placement never uses the lowest opaque pixel or trimmed bounds: Undead blade tips reach row 47 and are not foot anchors. Crown cloth stays red; Undead skin stays grey-green.

## Facing and animation

The protagonist still uses the instant rule: any nonzero horizontal component faces East/West; otherwise North/South. Infantry use the same shared helpers with data-driven hysteresis so crowd separation does not flicker facing:

- `facingHold` keeps a new facing for a short time.
- `facingMinSpeed` and `facingMinDistance` ignore slow separation pushes.
- `facingAxisRatio` requires `|dx| > ratio * |dy|` before switching to East/West.
- `facingConfirmTicks` requires a candidate facing to persist before it replaces the current one.

A new attack or windup target may override the hold. Facing is kept when stopped. The player keeps instant input facing.

Walk uses the same shared distance accumulator as the player. One of `walkFrames` frames advances every `walkPixelsPerFrame` (7.5) of actual movement, about 14 fps at 105 px/s. Blocked or tiny jostle below `walkMinDistance` does not advance. Phase is kept across turns. Idle is shown when stopped. Walk rows are South / East / North; West is a whole-cell `FlipX` of East. The passing-frame bob is baked upward in the art; the draw origin stays on `(24, 47)`.

## Readability kept from the placeholders

- Ally ground rings, assault/recall markers, raise runes, hit sparks, death bursts and release wisps still attach to unit positions. Ally and windup ring size and color live in `unit_sprites.json`. A cool Undead foot tint keeps allies readable against the floor.
- Hit flashes use the same additive overlay as the player.
- Health bars sit `characterHeight + healthBarPad` above the feet, so Crown bars sit slightly higher than Undead bars. Bars are thinner, and `hideFullHealthBar` hides a full-health bar.
- The 0.4 s raise still reads: the Undead sprite fades and reveals from the feet up over the remaining sim rise ticks. The foot anchor stays put. Raise rune and flash dim so the unit reads by about half the rise. Presentation does not extend rise time.
- F2 draws collision circles at the feet, plus the existing ranges and targets.
- Units Y-sort by feet. The player still draws on top of the army, with the warm foot ring.

## Capture

```text
ReluctantNecromancer --stage infantry --shot infantry-battle.png
ReluctantNecromancer --stage infantrywalk --facing e --shot infantry-walk-e.png
```

`--stage infantry` places Crown and Undead infantry in several facings, keeps archer and shieldbearer placeholders, and puts the player in the allied crowd.

## Tests

Headless tests cover signed movement facing, dead-zone diagonals, attack and windup facing toward a perpendicular target, crowd jostle flicker, instant player facing, the fixed anchor and West mirror `x = 47 - x`, `unit_sprites.json` validation including unknown fields, missing fields, bounds, unresolved unit and sprite references, absolute and parent paths, Y-sort with the player on top, rise presentation that does not exceed the sim rise time, health-bar height and full-health hiding, shared player anchor math, and sim-hash invariance with unit sprite presentation on or off.
