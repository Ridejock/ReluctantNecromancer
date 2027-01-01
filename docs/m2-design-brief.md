# The Reluctant Necromancer — M2 Design Brief

**Date:** January 1, 2027  |  **Author:** Dot, Lead Designer  
**Note:** Dot is ChatGPT ("Sol"), an AI assistant. Ervin is the only human.
**Status:** Proposed M2 design for Game Director approval; Coder owns implementation, architecture, testing and milestone planning.

## 1. Objective

M1 proved that raising corpses and using them to block or fight the Crown is enjoyable. M2 completes the core combat loop by introducing archers and shieldbearers, genuinely mixed undead armies, persistence across encounters, post-battle reorganization, and reliable retry.

The game must retain its casual accessibility: an ordinary, vulnerable necromancer leading an autonomous army through two simple orders. Living soldiers are individually superior; early undead succeed through numbers, positioning and being expendable. Veteran and hero evolution remain outside M2.

## 2. Preserve the approved M1 baseline

The current main-branch data matches the first playable's approved tuning below.

| Stat | Crown infantry | Undead infantry |
|---|---:|---:|
| HP | 36 | 20 |
| Damage | 10 | 6 |
| Attack interval | 0.90 s | 0.95 s |
| Movement speed | 105 | 105 |
| Attack range | 20 | 20 |

Player: 100 HP, speed 120, Soul Bolt damage 10, 0.65 s fire interval, projectile speed 420 and range 300. Raise uses cast range 240, radius 72, up to 3 recruits, 1.5 s cooldown, 0.4 s time to rise. These are the existing M1 values, not requests for new changes.

Maintain M1 input, corpse validity, binding accounting, cooldown and failure feedback. Avoid nerfing direct combat simply to force a preferred strategy.

## 3. Three basic roles

All six standard archetypes use one binding slot when raised. No upgrade, equipment, active unit ability or individual command system is added.

| Archetype | HP | Damage | Attack interval | Move speed | Attack range |
|---|---:|---:|---:|---:|---:|
| Crown Infantry (approved) | 36 | 10 | 0.90 s | 105 | 20 |
| Undead Infantry (approved) | 20 | 6 | 0.95 s | 105 | 20 |
| Crown Archer (proposed) | 24 | 8 | 1.40 s | 95 | 220 |
| Undead Archer (proposed) | 14 | 4 | 1.40 s | 95 | 200 |
| Crown Shieldbearer (proposed) | 64 | 8 | 1.15 s | 85 | 20 |
| Undead Shieldbearer (proposed) | 36 | 4 | 1.15 s | 85 | 20 |

These are **playtest starting values**, not final balance. Units of the same role share broadly similar behavior. The undead are meaningfully weaker, without sluggish or unresponsive command behavior. Coder should keep tuning in data and flag values that produce poor interactions.

### Infantry — flexible frontline

- Closes distance and attacks with ordinary melee.
- Fastest of the three combat roles.
- Remains the most straightforward disposable recruit for engaging and blocking enemies.

### Archer — ranged pressure and support

- Attempts to fight from a useful shooting distance.
- Stops to make a readable shot; fire projectiles with clear hit feedback. Suggested initial arrow speed: 320; brief visible aim/windup if practical.
- If an enemy gets very close, attempts a short reposition when feasible; does not kite perfectly forever or endlessly oscillate.
- Living archers encourage the necromancer to stop relying exclusively on backpedaling against infantry.
- Undead archers contribute from behind the frontline. They are fragile and weaker individually.
- Arrows should pass through their own faction and hit an opposing eligible target; a frontline undead can intercept arrows meant for the player. Avoid friendly fire.

### Shieldbearer — anchor

- Slower and much more durable than infantry, with modest offensive output.
- Engages nearby enemies and creates space for the necromancer and fragile archers.
- Living shieldbearers require more sustained or combined fire.
- Undead shieldbearers make better temporary blockers, but still lose against healthy equivalent Crown units in isolated combat.
- No directional shield block, parry, damage-type system or complex taunt in M2. Its durability and positioning are enough to establish the role.

### Orders and readability

Recall and Assault continue to affect the entire army. Archers honor the Recall movement leash and may shoot from inside it at targets within their own weapon range without chasing out of formation. Assault units gather and engage around the commanded area rather than wandering indefinitely. Melee units close; ranged units seek practical shooting positions; slower shieldbearers remain useful without requiring micro.

The player must never be permanently trapped by friendly units, including a crowded mixed army. Placeholder shapes should visibly distinguish all three roles and both factions; eligible corpse types should be understandable with hover/highlight or simple markings. Ensure hit/raise feedback and corpse eligibility remain clear amid multiple units.

## 4. In-memory campaign loop

Use 2–3 short test encounters to prove the systems before authoring Act I. Suggested sequence:

1. **Infantry proof (3 slots):** retain the M1 encounter as a regression.
2. **Archer test (5 slots):** open with an accessible infantry recruit, then a mixed infantry/archer group. Demonstrate ranged pressure, recruiting archers and carrying survivors forward.
3. **Shieldbearer test (7 slots):** include an accessible opening recruit, then a mixed formation with all three Crown roles. Demonstrate forming a durable frontline with ranged support.

Exact spawn counts, positions, timers and arena layout are test content for Coder to propose. These are test encounters, not final campaign content. Each should be possible with a substantially depleted surviving army.

On victory, retain the scene until the player explicitly chooses Continue. Permit Raise and F release under M1 rules. Let the player rebuild or selectively release allies before moving forward.

On advancing:

- Carry forward living, currently bound allies with their identity and role; do not carry defeated or released units.
- Restore the necromancer's health and surviving allies' health to full. No in-combat healing in M2.
- Apply the next encounter's capacity (3 → 5 → 7 in this test sequence).
- Reset temporary combat cooldowns, projectiles, wave state, assault location and remaining corpses.
- Start at the next encounter's designated entry position with a sensible nearby allied grouping and Recall as the default command.
- Never duplicate the roster or resurrect previously lost allies through the transition.

Do not add persistent disk saves yet; the campaign state only needs to survive encounter transitions within the current session.

## 5. Retry and defeat

On death, stop combat and provide a clear defeat state with Retry. Retry restores the current encounter's entry snapshot, including the identity and roles of its starting allies, initial health and capacity, encounter state, and deterministic starting conditions. All kills, new summons, releases, or other changes since that encounter began are discarded. No farming corpses or allies by deliberately failing.

Fix or log the M1 visual issue from the Director's recording: the victory HUD showed Wave 1/2 after completing Wave 2. Completed battles should show an accurate completed state.

## 6. Design acceptance and playtest gate

- Each living archetype produces exactly its matching undead role. The ordinary undead is individually weaker than its living counterpart; each occupies one slot.
- Archers force a different player movement/combat response than infantry. Shieldbearers make a distinct durable frontline. Mixed armies are more interesting than pure infantry, but no composition is mandatory.
- Recall and Assault remain responsive for all roles. Allies adapt to threats without excessive chasing, oscillations or player trapping.
- Raising/releasing remains enjoyable and works after victory. Mixed surviving rosters persist correctly into the next encounter with restored health and updated capacity.
- An emptied or nearly emptied army can recover from a fair opening.
- Retry restores the correct current encounter snapshot, including roster and slots, without duplication. Defeat/continue states are understandable.
- Coder's 18-ally performance smoke test and regression tests pass; final performance tuning remains a later milestone.
- Game Director plays through the test sequence and evaluates role distinction, readability, recovery, and whether army composition creates decisions without micromanagement.

## 7. Explicitly out of scope

Final Acts I–III content, defend-position objectives, veteran evolution, hero tier, equipment, additional spells, unit selection, elaborate formations, final menus, disk saves, final art integration and boss mechanics.

Art production runs alongside coding: three-quarter top-down whimsical dark fantasy; a disheveled native-world protagonist in a dirty white T-shirt, unkempt hair and glasses. Do not use the placeholder robe as final character direction. Lead Designer/Art Director will establish art specifications with Coder before producing the final sprite sheets.

**M2 goal:** Prove that a mixed, persistent army makes the little necromancer feel like a resourceful survivor, not a solitary ranged damage dealer. Once the Director approves this brief, Coder determines implementation sequence and test plan.
