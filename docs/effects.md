# Effects and game feel

This pass is presentation only. The simulation stays deterministic: effects read snapshots after each tick and never write unit, corpse, projectile, hash or campaign state. Tuning lives in `data/effects.json`. Unknown fields, missing fields and out-of-range values fail at load with a path.

Placeholder shapes can be replaced later. Effects attach to unit positions and radii, corpse positions, projectile positions and HUD values.

## Toggles

| Input | Action |
|---|---|
| F5 | Save a screenshot of the current frame (`effects-shot.png` next to the working directory) |
| F6 | Toggle subtle screen shake and the player-hit camera kick. Off by default is not required; shake starts on and stays subtle |
| F7 | Reduce effects: fewer particles, no player-hit shake or kick |
| F8 | Toggle ambient motes, floor fog and the vignette |
| Tab | Toggle the controls strip, which lists the effect keys |

Screen shake is trauma-based and capped in `effects.json` (`camera.shakeMaxOffset` at most 8, `hit.playerTrauma` at most 0.4). Hits on allies or enemies flash and spark; only player damage adds a light kick.

## Capture flags

```text
ReluctantNecromancer --stage raise --shot raise.png
ReluctantNecromancer --stage battle --shot battle.png
ReluctantNecromancer --stage release --shot release.png
```

`--stage raise` kills a nearby infantry soldier, raises the corpse and saves a frame mid-rise. `--stage battle` places 18 allies against a mixed wave. `--stage release` raises, waits for victory, then releases the ally. Emerald `--screenshot` and `--frames` still work.

## What plays

1. **Raise.** Successful raises draw a rune at the corpse, rising particles, a flash on the ally during the 0.4 s rise, and a cast line from the necromancer. Failed raises spawn none of that.
2. **Soul bolt.** Muzzle sparks, a trail, impact sparks, and a dissipate burst at max range.
3. **Hits.** A short white flash and directional sparks. Player hits also flash and nudge the health bar.
4. **Deaths.** Enemy deaths burst and leave a faint corpse glow while the corpse can be raised. Ally combat deaths release soul wisps. Slot counts pulse when a slot is freed.
5. **Release (F).** Rising wisps, distinct from combat deaths.
6. **Orders.** Assault pulses the marker. Recall ripples around the player.
7. **Arrows.** Thin trails, impact sparks, and a windup glint.
8. **Ambient.** Cheap drifting motes, a few fog bands, and a light vignette.
9. **HUD.** Slot pulse on raise and release, health flash on player hit, victory and defeat banners fade in.

Particles come from a pool with a hard cap (`pool.capacity`). When the pool is full, extra spawns are dropped.

## Tuning

Every number below is in `data/effects.json`.

| Group | Fields |
|---|---|
| `pool` | `capacity`, `seed` (presentation RNG only) |
| `reduce` | `particleScale` in (0, 1] |
| `raise` | rune size/duration/spin, particle count/life/speed/size, flash and cast duration, colors |
| `soulBolt` | trail, muzzle, impact, dissipate, colors |
| `hit` | flash, sparks, player kick and trauma, colors |
| `death` | enemy burst, ally wisps, corpse glow, colors |
| `release` | wisp count/life/speed/size, color |
| `orders` | assault pulse, recall ripple, colors |
| `arrows` | trail, impact, windup glint, colors |
| `ambient` | mote count/speed/size, fog bands/alpha, vignette, colors |
| `hud` | slot pulse, health flash/shake, banner fade |
| `camera` | shake max offset/angle and decay |

Colors are `{r, g, b, a}` objects with channels in `[0, 1]`. Durations are seconds.

## Tests

Headless tests cover `effects.json` validation, the particle cap, that observing the sim never changes its hash, that the same input sequence hashes the same with effects on or off, that a failed raise spawns no rune, that a successful raise does, and a 18-ally battle smoke run that prints tick cost and peak particles.
