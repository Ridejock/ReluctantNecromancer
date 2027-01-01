# Protagonist sprites

This pass replaces the player placeholder with the approved necromancer idle, walk and cast atlases. The simulation stays untouched: animation reads snapshots and previous/current positions and never writes unit, projectile, hash or campaign state.

Authoritative art rules are in `docs/necromancer-sprite-contract.md`. Tuning lives in `data/player_sprite.json`. Unknown fields, missing fields, bad values and missing sprite files fail at load with a path.

## Assets

| File | Layout |
|---|---|
| `assets/sprites/necromancer_idle.png` | 144×48, South / East / North |
| `assets/sprites/necromancer_walk.png` | 192×144, 4 columns × South / East / North |
| `assets/sprites/necromancer_cast.png` | 144×144, 3 columns × South / East / North |

West is the East cell drawn with Emerald `FlipX`, which mirrors the whole 48×48 cell. Textures load with nearest-neighbor filtering and no mipmaps.

## Scale

`scale` is **1**. The arena and the 1280×720 window map one world unit to one pixel, the authored body is 36 px tall, and the previous placeholder drew at about 43 px. Integer scale 1 keeps the sprite inside that current player scale, leaves the 12 px collision radius at the feet, and stays crisp with nearest-neighbor sampling. Scale 2 would double the body relative to soldiers and the collision circle.

The player is drawn after every other unit so a packed army cannot hide him. A warm ground ring from `marker` sits under the feet, can be turned off in data, and is dimmed by `marker.reduceAlpha` in reduce-effects mode. The health bar uses `characterHeight` and `healthBarPad` so it sits just above the hair.

## Animation

- Foot anchor `(24, 47)` stays fixed. The sim position is the foot point.
- Facing: any nonzero horizontal displacement uses East/West; otherwise North/South. Diagonals therefore face East or West. Facing is kept when stopped. The same rule lives in the shared `SpriteAtlas` helpers used by infantry.
- Walk advances one of `walkFrames` frames every `walkPixelsPerFrame` (7.5) of **actual** displacement. Blocked or zero movement does not advance. Phase is kept across turns. Idle is shown when stationary.
- Cast plays once at `castFps` (12, about 83 ms/frame) and does not loop. The soul bolt still resolves on input, so the release frame (column 2) is shown immediately, then recovery. The starting tick does not advance the cast timer, so release and recovery each last about 83 ms. Anticipation is skipped. A shot is detected from the soul-bolt cooldown restarting, so a point-blank bolt that dies in the same step still plays the cast. Casting faces the bolt velocity, or the aim from the pre-move position, then resumes the movement facing.
- Raise (RMB) reuses the same release/recovery presentation and does not add time, lock movement, or change cooldowns.

## Palm FX

Local palm pixels: South `(13, 35)`, East `(35, 35)`, North `(38, 27)`, West `(12, 35)` (`47 - east.x`). The palm stays the reference point. Muzzle sparks, the muzzle ring and the rendered bolt start `muzzleOffsetPx` out from the palm along the shot direction, so the open hand stays visible on the release frame. `muzzleRadius` keeps that flash smaller than the old 10 px ring. The same offset is used when effects are fully disabled. `boltDrawDecay` eases the presentation offset back to the sim path. Projectile spawn and collision stay on the sim path. Raise rune and target effects stay on the corpse. Player hit flash draws a brief additive overlay in the flash color and is dimmed in reduce-effects mode.

Sprite paths must be relative and stay inside the asset root. Absolute paths and `..` fail at load.

## Capture

```text
ReluctantNecromancer --stage player --pose walk --facing s --shot player-walk-s.png
ReluctantNecromancer --stage player --pose walk --facing e --shot player-walk-e.png
ReluctantNecromancer --stage player --pose walk --facing n --shot player-walk-n.png
ReluctantNecromancer --stage player --pose walk --facing w --shot player-walk-w.png
ReluctantNecromancer --stage player --pose cast --facing s --shot player-cast-s.png
ReluctantNecromancer --stage player --pose cast --facing e --shot player-cast-e.png
ReluctantNecromancer --stage player --pose cast --facing n --shot player-cast-n.png
ReluctantNecromancer --stage player --pose cast --facing w --shot player-cast-w.png
```

`--facing` also accepts `south`, `east`, `north` and `west`. F2 still draws ranges and targets, plus the collision circle, foot anchor and palm point.

## Tests

Headless tests cover facing selection including diagonals and retention, North atlas rows, foot placement, palm scaling, the distance accumulator (no advance when blocked, phase kept across turns), cast timing including the held first frame and recovery, point-blank shots, cast facing while moving, West mirror palm `x = 47 - x_E`, `player_sprite.json` validation including rejected absolute and parent paths, palm bolt starts with effects off, marker and health-bar data, and sim-hash invariance with sprite presentation on or off.
