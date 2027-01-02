# M2 core loop

This build completes the M2 brief: three roles for both factions, mixed-army orders, an in-memory three-encounter test campaign, retry from the encounter entry snapshot, and the victory HUD fix. M1 encounter 1 remains the regression fight.

## Controls

| Input | Action |
|---|---|
| WASD | Move |
| Mouse | Aim |
| Left mouse | Soul bolt |
| Right mouse | Raise corpses around the cursor |
| Q | Assault at the cursor |
| E | Recall allies |
| F | Release the ally nearest the cursor (after victory only) |
| Enter | Continue to the next encounter after victory |
| R | Retry the current encounter from its entry snapshot |
| Esc | Pause |
| F2 | Debug overlay |
| Tab | Toggle controls strip |
| F4 | Quit |
| F5 | Screenshot |
| F6 | Toggle screen shake |
| F7 | Reduce effects |
| F8 | Toggle ambient effects |

## How to reach each encounter

1. Launch the game. Encounter 1 is the M1 infantry proof, 3 slots.
2. Clear both waves. The HUD reads `WAVES COMPLETE 2/2`. Raise leftover corpses and press **F** to release if you want a different roster.
3. Press **Enter** to continue. Encounter 2 is the archer test, 5 slots. Living and carried allies start near the west entry on Recall.
4. Clear encounter 2, reorganize, press **Enter**. Encounter 3 is the shieldbearer test, 7 slots, with all three Crown roles.
5. After encounter 3 victory, **Enter** marks the test campaign complete. There is no disk save.

On death, combat stops and the overlay shows **DEFEAT** and **R RETRY**. Retry restores that encounter's entry roster, identities, health, capacity and wave state. Raises, kills and releases from the failed attempt are discarded.

## Acceptance criteria

- Each living archetype raises into the matching undead role. Every standard undead occupies 1 slot and is weaker than its living counterpart.
- Archers keep a shooting distance, stop for a visible windup, fire arrows at speed 320, and make a short reposition with hysteresis when an enemy closes in.
- Arrows pass through their own faction and hit the first opposing eligible target on a swept path. Frontline undead can intercept arrows aimed at the player. No friendly fire.
- Shieldbearers are slow, durable anchors. No block, parry or damage types.
- Recall and Assault apply to the whole army. Recall archers shoot targets already in weapon range from inside the leash and do not chase. Assault units gather and hold around the point.
- Allies soft-push and pass through the player so a crowded army cannot permanently trap the necromancer.
- Placeholder shapes distinguish infantry (square), archer (triangle with a bow line) and shieldbearer (square with a wide shield). Crown units are red/gold; undead are cold green with a glow. Corpses carry the raised role's mark and highlight on hover or in the raise area.
- After victory the scene stays until **Enter**. Raise and F-release still work.
- Advancing carries living bound allies with the same identity and role, restores player and ally HP, applies the new capacity, resets cooldowns, projectiles, waves, the assault point and corpses, places the army near the entry, and defaults to Recall. Dead and released units are not revived. The roster is not duplicated.
- Retry restores the encounter entry snapshot.
- Completed battles show `WAVES COMPLETE n/n`, not `Wave 1/2`.

## Tuning

Player, soul bolt, raise and M1 infantry values are unchanged from the approved M1 baseline.

| Archetype | HP | Damage | Interval | Speed | Range |
|---|---:|---:|---:|---:|---:|
| Crown Infantry | 36 | 10 | 0.90 s | 105 | 20 |
| Undead Infantry | 20 | 6 | 0.95 s | 105 | 20 |
| Crown Archer | 24 | 8 | 1.40 s | 95 | 220 |
| Undead Archer | 14 | 4 | 1.40 s | 95 | 200 |
| Crown Shieldbearer | 64 | 8 | 1.15 s | 85 | 20 |
| Undead Shieldbearer | 36 | 4 | 1.15 s | 85 | 20 |

Archer extras, all in `data/units.json`:

| Field | Crown Archer | Undead Archer |
|---|---:|---:|
| projectileSpeed | 320 | 320 |
| projectileRadius | 4 | 4 |
| windup | 0.28 s | 0.28 s |
| preferredRange | 160 | 145 |
| minRange | 72 | 68 |
| repositionDistance | 56 | 52 |
| hysteresis | 28 | 28 |

Crowd handling in `data/combat.json`: `playerPassPush` 1.35, `allySoftPush` 18. Arrow remaining range padding is `arrows.rangePadding` 40. Carried allies spawn on a grid from `carry.offsetX` 40, `carry.offsetY` -48, `carry.spacing` 28, `carry.columns` 6.

### Test encounters

These are M2 test fights, not Act I content. Each opens with one accessible Crown infantry recruit. Act I placeholder encounters reuse these layouts; see `docs/act1-and-tutorials.md`.

**Encounter 1 — `m1_first_playable` (3 slots).** Unchanged M1 waves: one infantry, then four infantry from west and east.

**Encounter 2 — `m2_archer_test` (5 slots).** Player at (280, 360).
- Wave 1, delay 1.0 s: infantry at (860, 360).
- Wave 2, delay 2.0 s, require raise, timeout 12 s: infantry at (90, 180) and (90, 540); archers at (1160, 200) and (1160, 520).
- Wave 3, delay 2.2 s: infantry at (1180, 360) and (100, 360); archer at (1200, 140).

**Encounter 3 — `m2_shieldbearer_test` (7 slots).** Player at (260, 360).
- Wave 1, delay 1.0 s: infantry at (820, 360).
- Wave 2, delay 2.0 s, require raise, timeout 12 s: infantry at (100, 200) and (100, 520); shieldbearer at (1140, 360); archer at (1180, 180).
- Wave 3, delay 2.4 s: shieldbearer at (1160, 280); infantry at (1180, 440) and (90, 360); archer at (1200, 140).

A nearly empty army can still raise the opening infantry and rebuild. Later waves stay small enough that a depleted mixed roster can finish.

## Design calls and deviations

- **Continue is Enter**, matching the GDD's provisional binding. The brief asked to keep the scene until Continue; M1 had no Continue key.
- **Identity** is a persistent campaign id assigned at first spawn or raise. Encounter-local unit ids restart each fight so the sim stays deterministic.
- **Arrow remaining range** is the shooter's attack range plus `arrows.rangePadding` (40), so a shot at max range still arrives. Speed 320 is exact.
- **Recall archers do not chase.** If the target is outside weapon range they regroup instead of walking out to preferred range. That is stricter than melee Recall, and matches "shoot from inside the leash without chasing."
- **No in-combat healing.** Health returns only when advancing, as the brief requires.
- **Dead units stay in the pool** so ids remain stable, same as M1. Compacting is still deferred.
- **Crowd tuning** lives in `combat.json` because trapping is a global movement rule, not a per-unit stat.
- Encounter spawn counts, positions and timers are Coder proposals for the three test fights.

## Tests

Headless tests cover role stats, raise mapping, archer range/windup/hysteresis, arrow interception and no friendly fire, Recall leash for archers, Assault gathering, crowded-army pass-through, carry-over, Retry snapshot, victory HUD state, three-encounter determinism, and an 18-ally smoke run. JSON validation still rejects unknown fields and unresolved references with a path.

## Out of scope

Final Acts I–III, defend objectives, evolution, equipment, new spells, unit selection, formations, final menus, disk saves, final art and bosses.

## Optional Crown presence

A Crown unit in data/units.json may define "presence": {"radius": 36, "strength": 0.25}.
Both fields are required when the block is present. radius is the center-to-center distance in
pixels and must be greater than the unit's own radius. strength is a fraction of the yielding
soldier's speed, greater than 0 and at most 1. Unknown fields and invalid values fail to load.

During separation, ordinary Crown soldiers steer away from a living superior on their side and walk
around him. Units that have their own presence do not yield because of this rule. The combined
movement of a yielding soldier, including normal separation, is limited to that soldier's normal
movement speed. Presence does not steer Undead or the player, and a yielding soldier skips the extra
steering if it would move closer into an overlapping Undead unit or the player. Existing physical
separation still applies between units. The effect ends when the superior dies.

The suggested values for the future Royal Commander are radius 36 and strength 0.25. No current
shipping unit defines presence, so the rule is dormant until that unit is added.
