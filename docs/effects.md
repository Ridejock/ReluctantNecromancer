# Effects and game feel

This pass is presentation only. The simulation stays deterministic: effects read snapshots after each tick and never write unit, corpse, projectile, hash or campaign state. Tuning lives in `data/effects.json`. Unknown fields, missing fields and out-of-range values fail at load with a path.

The player uses the protagonist sprites in `docs/player-sprite.md`. Crown and Undead infantry, archers and shieldbearers use the sprites in `docs/unit-sprites.md`. Shieldbearers currently show walk art while moving and melee art while attacking. Effects attach to unit positions and radii, corpse positions, projectile positions and HUD values. Soul-bolt muzzle sparks, the muzzle ring and the rendered bolt start `muzzleOffsetPx` out from the caster palm along the shot. Raise cast sparks and the raise cast line still start at the palm. Raise runes stay on the corpse. With effects fully disabled, surviving soul bolts still draw from that offset muzzle point; only the muzzle particles and ring are omitted.

## Toggles

| Input | Action |
|---|---|
| F5 | Save a screenshot of the current frame (`effects-shot.png` next to the working directory) |
| F6 | Toggle subtle screen shake, the player-hit camera kick, and HUD health jitter. A short toast reads `Shake on` or `Shake off` |
| F7 | Reduce effects: fewer particles, dimmer flashes/runes/trails/HUD pulses, and no player-hit shake or health jitter. Toast: `Reduce effects on` / `Reduce effects off` |
| F8 | Toggle ambient motes, drifting fog and the vignette. Turning it off clears existing motes immediately. Toast: `Ambient on` / `Ambient off` |
| Tab | Toggle the controls strip, which lists the effect keys |

Screen shake is trauma-based and capped in `effects.json` (`camera.shakeMaxOffset` at most 8, `hit.playerTrauma` and `hit.traumaCap` at most 0.4, `hit.playerKick` and `hud.healthShake` at most 8). Hits on allies or enemies flash and spark; only player damage adds a light kick.

## Capture flags

```text
ReluctantNecromancer --stage raise --shot raise.png
ReluctantNecromancer --stage battle --shot battle.png
ReluctantNecromancer --stage release --shot release.png
```

`--stage raise` kills a nearby infantry soldier, raises the corpse and saves a frame mid-rise. `--stage battle` places 18 allies against a mixed wave. `--stage release` raises, waits for victory, releases the ally, and waits until the victory banner has fully faded in. `--stage player` captures the protagonist walking or casting; see `docs/player-sprite.md`. `--stage infantry` captures a mixed Crown versus Undead battle; see `docs/unit-sprites.md`. Emerald `--screenshot` and `--frames` still work.

## What plays

1. **Raise.** Successful raises draw a rune at the corpse, rising particles, a flash on the ally during the 0.4 s rise, and a cast line from the necromancer. Failed raises spawn none of that.
2. **Soul bolt.** Muzzle sparks, a trail, impact sparks, and a dissipate burst at max range.
3. **Hits.** A short flash using `hit.flashColor` and directional sparks. Player hits also flash and nudge the health bar.
4. **Deaths.** Enemy deaths burst and leave a faint corpse glow while the corpse can be raised. Ally combat deaths release soul wisps. Slot counts pulse when a slot is freed.
5. **Release (F).** Rising wisps, distinct from combat deaths.
6. **Orders.** Assault pulses the marker. Recall ripples around the player.
7. **Arrows.** Thin trails keyed by projectile id, impact sparks, and a windup glint. Each archer keeps at most one live glint, with `arrows.windupCooldown`, and the glint follows the unit.
8. **Ambient.** Cheap drifting motes, slowly drifting fog puffs, and a light vignette.
9. **HUD.** Slot pulse on raise and release, health flash on player hit, victory and defeat banners fade in.

Ground effects draw once under corpses and units. Air effects draw once on top.

Particles come from a pool with a hard cap (`pool.capacity`). Raise, release and player feedback use high priority and are never dropped while a lower-priority particle can be replaced. Enemy-death debris and motes are low priority and are dropped or thinned first.

## Tuning

Every number below is in `data/effects.json`.

| Group | Fields |
|---|---|
| `pool` | `capacity`, `seed` (presentation RNG only) |
| `reduce` | `particleScale`, `flashScale`, `runeScale`, `trailScale`, `hudPulseScale` in (0, 1] |
| `burst` | shared particle spawn jitter, lift and drag |
| `raise` | rune size/scale/duration/spin, particle count/life/speed/size, flash and cast duration, cast spark speed, colors |
| `soulBolt` | trail life/width, muzzle radius/speed, impact speed, dissipate speed/pad, colors |
| `hit` | flash, sparks, bias pad, player kick and trauma cap, colors |
| `death` | enemy burst, ally wisps, corpse glow radii, ring pad, colors |
| `release` | wisp count/life/speed/size, ring life scale and pad, color |
| `orders` | assault pulse, recall ripple, colors |
| `arrows` | trail, impact speed, windup glint life/cooldown/pad, colors |
| `ambient` | mote count/speed/size/life/drag, fog puff count/size/speed/alpha, vignette, colors |
| `hud` | slot pulse, health flash/shake, banner fade, toast duration |
| `camera` | shake max offset/angle and decay |

Colors are `{r, g, b, a}` objects with channels in `[0, 1]`. Durations are seconds.

## Tests

Headless tests cover `effects.json` validation, the particle cap and priority, trails keyed by projectile, bolt impacts, hit flashes, enemy versus ally deaths, release wisps, order markers, glint dedup and follow, reduce-effects scaling, F8 mote clear, that observing the sim never changes its hash, that the same input sequence hashes the same with effects on or off, that a failed raise spawns no rune, that a successful raise does, and a 18-ally battle smoke run that prints tick cost and peak particles.
