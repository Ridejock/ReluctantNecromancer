# M1 first playable

This build is the GDD §16 proof: the necromancer starts alone, kills one Crown infantry soldier, raises the corpse, uses Recall and Assault, then faces a two-sided wave and can raise more, up to three binding slots.

## What is playable

- Top-down 2D arena with placeholder shapes. The player is a robed figure, Crown infantry are squares with a shield, and undead are cold-green copies with a glow. Corpses are desaturated bodies with an outline, highlighted when they sit in the raise area.
- WASD movement, mouse aim, soul bolt only: 10 damage, 0.65 s interval, no mana.
- Killed infantry leave corpses that persist for the encounter, including after victory.
- Right mouse Raise: targeted area, closest corpses first, at most 3 per cast, limited by free binding slots and each corpse's slot cost. Failed casts give a short reason and do not consume a corpse.
- Raised undead infantry fight on their own. After the playtest they are fodder: 20 HP and 6 damage, with the same 0.95 s attack interval and 105 speed. **E** Recalls them to the necromancer and only lets them fight enemies inside the recall leash. **Q** Assaults the cursor point.
- After victory, **F** releases the ally nearest the cursor and frees the slot. Release is refused during combat. Freed slots can be reused to raise leftover corpses.
- Wave 1 is one infantry. Wave 2 is four infantry entering from the west and east, and waits until the first raise or a short timeout. The HUD labels that wait as the upcoming wave and counts delay plus raise timeout as one countdown.
- Victory and defeat overlays. **R** retries from the encounter start.
- HUD: health, slots used/total, current order, wave and countdown, raise prompt. **Tab** toggles the controls strip. **F2** toggles a debug overlay that draws ranges, targets and the assault point. F3 stays Emerald's profiler.

## Data

Unit stats, soul bolt, raise rules, order distances and the encounter live in `data/*.json`. Binding capacity is the encounter's `bindingSlots`. Unknown fields, duplicate keys, non-finite or out-of-range numbers, empty `raisesTo`, spawns outside the arena, and unresolved unit references fail at load with a path and a reason.

## Simulation

The battle ticks at a fixed 60 Hz. Rendering reads the latest sim state. The same input sequence produces the same state hash. Soul bolts use swept collision and stop at max range.

## Headless bots

`KitingAndRaisingBots` runs two deterministic bots on the M1 encounter:

- The kiting bot never raises. It aims at the nearest enemy, fires on cooldown, backs directly away, and steers off walls. The test fails if that bot finishes wave 2 above 70% HP.
- The raising bot kills, raises, and issues Recall and Assault. The test requires a victory with more remaining HP than the kiter, and a shorter clear if the kiter also wins.

These numbers are M1 placeholders for Ervin and Dot to judge at the fun gate.

## Changes from review

- Recall now leashes fights to the player, so a distant fighting ally returns instead of staying on its target.
- Raise works after victory, including reuse of slots freed by release.
- Order distances moved into `combat.json`. Duplicate `binding.startingSlots` removed.
- JSON validation now rejects duplicate keys, non-finite or oversized numbers, zero speeds/radii, intervals that round to 0 ticks, empty `raisesTo`, and spawns outside the arena.
- Soul bolts sweep and hit the earliest contact.
- Placeholder silhouettes, corpses, hit flashes, death puffs, wave countdown, raise-block reasons, controls strip and a visual F2 overlay.
- Round 2: soul bolt damage 12→10; wave 2 is four infantry from west and east. The old flee-from-spawn kiter is replaced by a nearest-enemy kiter. Debug overlay moved from F3 to F2.
- Playtest fodder: raised undead health 30→20 and damage 7→6. Attack interval stays 0.95 s and speed stays 105. Crown infantry stay 36 HP, 10 damage, 0.90 s, 105 speed.
- Dead units stay in the pool for M1 so IDs remain stable; compacting them is noted for M2.

## Out of scope for M1

Archers, shieldbearers, campaign persistence, evolution, title screens, and final art.
