# M1 first playable

This build is the GDD §16 proof: the necromancer starts alone, kills one Crown infantry soldier, raises the corpse, uses Recall and Assault, then faces a group of three and can raise more, up to three binding slots.

## What is playable

- Top-down 2D arena with placeholder shapes. Living units are warm (tan player, red/gold infantry). Undead are cold green. Corpses are flat markers that highlight when they sit in the raise area.
- WASD movement, mouse aim, soul bolt only: 12 damage, 0.65 s interval, no mana.
- Killed infantry leave corpses that persist for the encounter.
- Right mouse Raise: targeted area, closest corpses first, at most 3 per cast, limited by free binding slots. Failed casts give a short reason and do not consume a corpse.
- Raised undead infantry fight on their own. **E** Recalls them to the necromancer. **Q** Assaults the cursor point.
- After victory, **F** releases the ally nearest the cursor and frees the slot. Release is refused during combat.
- Wave 1 is one infantry. Wave 2 is three infantry, and waits until the first raise or a short timeout.
- Victory and defeat overlays. **R** retries from the encounter start.
- HUD: health, slots used/total, current order, raise prompt. **F3** toggles a debug overlay.

## Data

Unit stats, soul bolt, raise rules and the encounter live in `data/*.json`. Unknown fields and unresolved unit references fail at load with a path and a reason.

## Simulation

The battle ticks at a fixed 60 Hz. Rendering reads the latest sim state. The same input sequence produces the same state hash.

## Out of scope for M1

Archers, shieldbearers, campaign persistence, evolution, title screens, and final art.
