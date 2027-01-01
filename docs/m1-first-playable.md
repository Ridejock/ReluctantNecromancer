# M1 first playable

This build is the GDD §16 proof: the necromancer starts alone, kills one Crown infantry soldier, raises the corpse, uses Recall and Assault, then faces a group of three and can raise more, up to three binding slots.

## What is playable

- Top-down 2D arena with placeholder shapes. The player is a robed figure, Crown infantry are squares with a shield, and undead are cold-green copies with a glow. Corpses are desaturated bodies with an outline, highlighted when they sit in the raise area.
- WASD movement, mouse aim, soul bolt only: 12 damage, 0.65 s interval, no mana.
- Killed infantry leave corpses that persist for the encounter, including after victory.
- Right mouse Raise: targeted area, closest corpses first, at most 3 per cast, limited by free binding slots. Failed casts give a short reason and do not consume a corpse.
- Raised undead infantry fight on their own. **E** Recalls them to the necromancer and only lets them fight enemies inside the recall leash. **Q** Assaults the cursor point.
- After victory, **F** releases the ally nearest the cursor and frees the slot. Release is refused during combat. Freed slots can be reused to raise leftover corpses.
- Wave 1 is one infantry. Wave 2 is three infantry, and waits until the first raise or a short timeout.
- Victory and defeat overlays. **R** retries from the encounter start.
- HUD: health, slots used/total, current order, wave and countdown, raise prompt. **Tab** toggles the controls strip. **F3** toggles a debug overlay that draws ranges, targets and the assault point.

## Data

Unit stats, soul bolt, raise rules, order distances and the encounter live in `data/*.json`. Binding capacity is the encounter's `bindingSlots`. Unknown fields, duplicate keys, non-finite or out-of-range numbers, empty `raisesTo`, spawns outside the arena, and unresolved unit references fail at load with a path and a reason.

## Simulation

The battle ticks at a fixed 60 Hz. Rendering reads the latest sim state. The same input sequence produces the same state hash. Soul bolts use swept collision and stop at max range.

## Changes from review

- Recall now leashes fights to the player, so a distant fighting ally returns instead of staying on its target.
- Raise works after victory, including reuse of slots freed by release.
- Order distances moved into `combat.json`. Duplicate `binding.startingSlots` removed.
- JSON validation now rejects duplicate keys, non-finite or oversized numbers, zero speeds/radii, intervals that round to 0 ticks, empty `raisesTo`, and spawns outside the arena.
- Soul bolts sweep and hit the earliest contact.
- Placeholder silhouettes, corpses, hit flashes, death puffs, wave countdown, raise-block reasons, controls strip and a visual F3 overlay.
- Tuning: player speed 150→120, infantry 92→105, undead 88→105, infantry damage 8→10, hit invulnerability 0.4 s→0.2 s. A non-raising kiting bot no longer wins wave 2 at full health.
- Dead units stay in the pool for M1 so IDs remain stable; compacting them is noted for M2.

## Out of scope for M1

Archers, shieldbearers, campaign persistence, evolution, title screens, and final art.
