# THE RELUCTANT NECROMANCER

## Game Design Document — v0.2

**Date:** December 31, 2026 (Pacific time)  
**Status:** Revised design draft — confirmed vision recorded; detailed gameplay and scope pending final approval  
**Project:** AI Game Jam entry  
**Game Director:** Ervin  
**Lead Designer:** Dot  
**Note:** Dot is ChatGPT ("Sol"), an AI assistant. Ervin is the only human.  
**Implementation, technical architecture, testing and milestone planning:** Coder  
**Visual direction and asset production:** Art Director  

> He never wanted an army. The Crown sent him one.

---

## 1. Executive summary

**The Reluctant Necromancer** is a single-player top-down, real-time action-strategy game in which a persecuted, vulnerable necromancer tries to escape a kingdom that has ordered his death, transforming the very soldiers sent to kill him into an autonomous undead army.

The player begins entirely alone. They must defeat the first enemy through direct action, raise that enemy from the dead, and use the resulting ally to defeat the next threat. Each victory provides the raw materials for a larger army. Over the campaign, the player shifts from desperate survivor to battlefield commander, without ever becoming an invulnerable combatant.

The defining experience is a visible, mechanically earned reversal of power: an enemy army becomes the player's army.

| Item | Proposed direction |
|---|---|
| Genre | Real-time action-strategy |
| Perspective | Top-down 2D |
| Mode | Single-player campaign |
| Target platform | Windows PC, with browser support only if practical |
| Input | Keyboard and mouse; controller support is a stretch goal |
| Target first playthrough | Approximately 45 minutes, with at least 30 minutes of substantive playable content |
| Campaign | Three short acts, nine authored combat encounters |
| Visual identity | Readable dark fantasy with a strong living-versus-undead visual contrast |
| Core hook | Kill enemies, raise their corpses, command the army that results |
| Army progression | Persistent survivors; optional veteran evolution (secondary feature); hero evolution (stretch) |
| Business model for jam | Free, complete downloadable build |

### 1.1 Design status

**Confirmed by the Game Director**

- Original single-player action-strategy game for the AI Game Jam, with a top-down, real-time perspective.
- Direct control of the necromancer alongside an autonomously fighting undead army; the core hook is raising fallen enemies and commanding the resulting army.
- Necromancers are culled; the protagonist is persecuted and begins entirely alone.
- The Crown outlaws necromancy and sends its army to eliminate him. His goal is survival and escape from the kingdom, not evil, vengeance or conquest.
- Surviving undead persist between encounters.
- Optional army evolution uses a hybrid of combat survival/veterancy and consuming an additional eligible fallen enemy. Heroes are an agreed stretch direction, not a requirement for the core build.
- A tight, polished, approximately 45-minute competition entry. Coder owns architecture, implementation, testing and milestone planning.

**Proposed / pending approval**

- Baseline ranged soul bolt, contextual corpse-targeting and Raise parameters, two specific army orders, keyboard/mouse bindings, healing and retry details.
- Three acts/nine encounters, three standard unit roles, 3–18 binding slots, evolution slot costs and eligibility details, boss behavior, and numerical balance.
- Exact story beats, gravekeeper occupation, escape route, ending treatment, visual style, platform/engine selection, and secondary features.

The Game Director has final authority over these choices. Coder may propose alternative technical approaches that preserve approved player-facing behavior. All numerical values are starting hypotheses rather than locked production constants.

### 1.2 Jam constraints

These are the requirements recorded in our prior jam planning; verify them against the official rules before submission.

- Development opening: December 31, 2026, at 10:00 PM Pacific.
- Submission deadline: January 28, 2027, at 9:59 PM Pacific.
- An original, newly developed game.
- A free playable Windows or browser build.
- At least 30 minutes of gameplay, with a clear beginning and ending.
- A 60-second trailer containing at least 30 seconds of unedited gameplay.
- Disclosure of AI assistance.
- Submission ZIP no larger than 512 MiB.

The target is a finished, memorable game, not the largest prototype we can assemble. No open world, multiplayer, sprawling campaign, large procedural content system, or hundreds of environments.

## 2. Player fantasy and design pillars

### Pillar A — Earn your army

Every standard undead recruit begins as an enemy defeated on the battlefield. The player never simply purchases a fresh army from a menu. Each recruit tells the story of an earlier fight.

### Pillar B — Weak alone, dangerous together

The protagonist can fight, but not efficiently enough to survive overwhelming opposition without allies. The player remains physically present and vulnerable. Positioning, intelligent orders and protecting the necromancer continue to matter even when the undead army is large.

### Pillar C — Tactical depth without micromanagement

The player controls the necromancer, not individual soldiers. Simple rally and assault orders, corpse selection, position, timing and army composition create decisions that are understandable under real-time pressure.

### Pillar D — Power that can be seen

The game should communicate its central transformation without exposition. The opening image is one frightened character facing a soldier; the late-game image is that same character leading an entire formation of fallen enemies. Spectacle must emerge from successful gameplay rather than scripted demonstrations.

### Pillar E — Reluctance with a purpose

The protagonist uses a power he would rather not possess to survive. He is not inherently evil; the world condemns him for what he is, not what he has done. The harder the Crown tries to destroy him, the stronger a necromancer it forces him to become. This is expressed through the story, the growing army, restrained audiovisual treatment and the proposed peaceful release at the ending—not a morality meter.

## 3. Narrative and world

### 3.1 Confirmed premise

In this kingdom, necromancy is outlawed. The Crown actively hunts and culls necromancers. The protagonist is a man burdened with a forbidden power and placed under a death sentence for who he is. He is entirely alone: there is no living friendly army or fellow necromancer who will come to his aid.

When Crown soldiers arrive to kill him, he reluctantly turns their fallen comrades into undead allies. The soldiers sent to destroy him become the army that may allow him to live. Royal forces escalate as accounts of an undead army reach their commanders, making the Crown's fears a self-fulfilling prophecy.

His objective is to **escape the kingdom alive and live in peace**. He is not a would-be conqueror or inherently evil, and he has no ambition to overthrow the Crown. The reasons for the Crown's original ban, the protagonist's previous occupation, his name, and the world's broader history are deliberately unspecified until needed.

### 3.2 Proposed narrative arc

- **Act I — The Culling:** A small royal detachment finds the isolated necromancer. He defends himself, reluctantly raises his first fallen soldier and begins his flight.
- **Act II — The Hunt:** The Crown responds with coordinated reinforcements. A growing undead force is the protagonist's only chance to keep his escape route open.
- **Act III — The Last Stand:** An elite royal commander blocks the final passage out of the kingdom. The protagonist must survive the confrontation and break through.
- **Ending (proposed):** He escapes the kingdom, ending the pursuit for the purposes of the campaign. Having reached safety, he voluntarily releases his army; he never wanted to command it. A brief visual and narrative beat conclusively resolves his journey.

Proposed environmental framing: isolated burial grounds, a contested road/crossing, and the kingdom's final border passage. A gravekeeper hiding his power remains an optional background detail, not established canon.

The story is delivered through the opening, short between-encounter text or environmental cues, and the ending. No voice acting, cinematic dialogue trees, branching narrative, named companion AI or large cutscenes are required. The protagonist starts alone; no escort party or defender army is introduced.

### 3.3 Player-facing opening

The necromancer stands alone. A soldier approaches to execute him. He defeats the soldier with his basic attack and raises the first corpse. More soldiers arrive. With that first ally, the relationship between the necromancer and his enemies has changed.

This is the project's signature moment. It must be understandable, earned and playable, not merely depicted in a cutscene.

## 4. Core gameplay loop

### Moment to moment

1. **Observe:** Identify enemy formations, available corpses, hazards, and threats to the necromancer.
2. **Engage:** Move, fire soul bolts, and command existing undead to create openings.
3. **Fell:** Enemies leave identifiable remains where they die.
4. **Raise:** Reanimate selected eligible corpses within reach and available binding capacity.
5. **Command:** Send the growing army toward a threat, or recall it to defend and regroup.
6. **Adapt:** Replace fallen allies with new enemy corpses and respond to the next wave.
7. **Advance:** After victory, reorganize the surviving army, optionally evolve eligible veterans if implemented, and proceed to the next encounter.

### Campaign loop

Enter an authored arena → defeat successive enemy groups / protect the objective → recruit and reorganize → continue with surviving allies → gain guaranteed binding capacity at campaign beats → face stronger and more varied opposition → defeat the royal commander → escape the kingdom → release the army (proposed ending).

There is no economic grinding loop or persistent metaprogression required to reach the ending.

## 5. Player controls and direct combat

Proposed baseline: responsive movement, one basic ranged spell, corpse raising, and two army commands; no dedicated melee attack or extra combat skills for the first playable. This still needs explicit Game Director approval.

Provisional keyboard/mouse mapping:

| Input | Action |
|---|---|
| WASD | Move necromancer in eight-directional/analog-normalized movement |
| Mouse | Aim and position targeted abilities/orders |
| Left mouse button (hold or press) | Fire a short-range soul bolt in the aiming direction |
| Right mouse button | Raise eligible fallen enemies around the cursor within casting range |
| Q | Assault order at cursor location |
| E | Recall all allies to the necromancer |
| F | Release the ally nearest the cursor during post-battle reorganization only |
| Esc | Pause |
| Enter or on-screen Continue | Advance after completing a battle |

### 5.1 Soul bolt

- A straightforward projectile directed by mouse aim, usable while moving.
- Reliable enough to overcome a small opening enemy group without an army.
- Low enough damage throughput that direct combat alone is unattractive against later formations.
- Clear projectile travel, damage reaction and sound/visual feedback.
- No mana bar in the core release. Attack cadence governs output.

### 5.2 Survival

- Player has a clearly visible health pool.
- Enemy melee and ranged attacks communicate danger through readable anticipation and impact.
- The necromancer may move while allies fight, and must respect enemy ranged attacks, threats from unprotected directions and late-game pressure.
- Player movement should feel responsive rather than slow because the character is physically weak.
- No mandatory dash, stamina system, weapon inventory, equipment system or skill hotbar in the core design.
- Allies should not physically trap the player; use clear movement and spacing behavior.

## 6. Necromancy system

This is the signature mechanic and has higher priority than any optional content.

### 6.1 Fallen enemies

- Standard living enemies create one eligible corpse per defeat.
- Corpses retain the defeated enemy's type and have a distinct readable silhouette or ground marker.
- Corpses remain usable for the duration of the encounter, including post-battle reorganization.
- Each eligible corpse can be consumed exactly once, by a successful standard resurrection or a successful evolution where compatible. Failed actions never consume it.
- Dead undead allies cannot be raised again. The final commander and noncombatants are not eligible. Royal officer corpses may act as special hero-evolution reagents only if that stretch feature is implemented; they never create additional ordinary recruits by themselves.
- Player and ally kills yield the same eligible corpse behavior; the army can create the means of its own growth.
- Unraised corpses are cleared when leaving the arena.

### 6.2 Raise action

A targeted circular area is shown around the mouse cursor when appropriate. A cast raises eligible corpses in that area, subject to the casting range, cooldown and remaining **Binding Capacity**.

Recommended initial rules:

1. The cursor must be within cast range of the necromancer.
2. Select eligible corpses within the raise radius, closest to the cursor first.
3. Raise at most three per cast, and never exceed free binding slots.
4. The corresponding corpse is consumed; spawn the matching undead type at that corpse location.
5. The new ally joins the current army order and visibly rises before becoming combat-active.
6. Begin cooldown if at least one corpse was successfully raised.
7. If no corpse qualifies or there are no free slots, do not consume a corpse or begin cooldown; provide specific feedback.

A partially successful cast raises as many valid corpses as possible. Selection must be predictable. Corpses cannot be double-raised or consumed by a failed cast.

Recommended initial feel targets: 1.5-second successful-cast cooldown, quick rising animation, and a raise area large enough to select a small corpse cluster but not an entire battlefield. Start with a generous cast range relative to the necromancer's basic attack, then tune in playtesting.

### 6.3 Binding Capacity

Binding Capacity is the maximum number of occupied binding slots, not necessarily the number of active undead allies. A standard unit consumes one slot. Proposed evolved units consume two and optional hero units consume three. Show used/max binding slots separately from actual unit count.

- The opening capacity is three.
- Capacity increases at fixed encounter transitions, culminating in eighteen binding slots in the proposed finale (up to eighteen standard allies, or a smaller force containing evolved units).
- An ally's defeat immediately frees every slot it occupied.
- Capacity is not a currency. Raising does not spend an additional mana, gold or essence resource.
- The guaranteed progression is independent of grinding or a perfect performance.
- Pressing Raise at capacity clearly communicates that the army is full.

The purpose of the cap is to turn potentially unlimited corpses into roster choices, contain crowd complexity and preserve readability.

### 6.4 Reorganization and release

After the final hostile group is defeated, the battle remains in a post-victory state until the player chooses Continue. The player can raise remaining corpses up to capacity, release individual allies to make room for preferred roles, or optionally evolve eligible veterans if the feature is implemented.

Release does not damage the ally, create another corpse, or grant resources. It is disabled during active combat in the initial design. Visually distinguish a peaceful release from a combat death.

When advancing:
- Preserve the current roster, individual unit identity, veterancy eligibility and evolution tier (where implemented).
- Restore player health and surviving ally health.
- Apply the next encounter's binding capacity.
- Clear unraised corpses and reset temporary combat cooldowns.

This avoids attrition spirals and lets the player shape their army. Each encounter opens with an accessible source of new recruits so a nearly empty roster does not automatically create an unwinnable campaign.

## 7. Army command system

The army operates autonomously according to one shared order. No combat unit selection, box selection, formations editor, individual ability management or per-unit inventories. Individual targeting is permitted only for contextual between-battle release/evolution.

### 7.1 Recall (E)

All currently bound allies regroup around the necromancer and prioritize nearby threats. Allies follow as the necromancer moves, with sufficient spacing and ranged units attempting to maintain appropriate distance. This is the starting order.

Useful for retreat, protecting the player, navigating, and recovering a dispersed army.

### 7.2 Assault (Q)

The player places an order at a valid cursor position. Allies move toward it, engage enemies along the way or near the destination, and remain in the vicinity to fight. They do not change the order merely because a target dies.

Useful for pushing a lane, protecting an objective, attacking a ranged formation, drawing enemy attention and deliberately directing army pressure away from the necromancer.

The order marker remains visible; the player may reposition it or issue Recall at any time. Newly raised allies obey the current order. An invalid order must not silently strand the army.

### 7.3 Combat behavior expectations

- Allies seek nearby valid enemies and attack automatically.
- Melee units close distance; archers attempt to shoot from range.
- Use simple role-sensitive positioning and target selection, not complex squad tactics.
- Friendly and hostile units may use physical spacing, but there must be no permanent traffic jams, off-screen pursuit or a single permanently blocked chokepoint.
- Ally attacks do not hit the necromancer or other allies.
- Enemy units can threaten both player and allied undead; enemies should not all ignore the army to rush the player.
- Enemies that cannot reach their intended target should recover or choose another valid target.

A single order must produce an observable reaction immediately. The player needs to understand what their army is doing and why.

## 8. Enemy and ally roster

Three standard enemy archetypes are deliberately reused as the three standard undead archetypes. Each must have a recognizable silhouette and distinctive purpose.

| Living enemy | Threat | Raised counterpart | Strategic use |
|---|---|---|---|
| Infantry | Fast, straightforward melee pressure | Undead Infantry | Flexible frontline; easy initial recruit |
| Archer | Threatens from range; forces repositioning | Undead Archer | Ranged support; attacks over the frontline |
| Shieldbearer | Tougher, slower melee combatant | Undead Shieldbearer | Durable frontline anchor; protects fragile ranged allies |
| Royal Commander | Final boss; clearly telegraphed area attacks and periodic reinforcement groups | Not raiseable | Tests manipulation of the entire army |

### Design constraints

- Standard counterparts retain their basic combat identity when raised.
- Undead may be somewhat weaker than the living equivalent to prevent effortless one-for-one snowballing, but they must still feel useful.
- The player should prefer a mixed force under many circumstances, not automatically replace every recruit with the highest-health type.
- A tougher infantry variant can reuse the existing archetype data if needed; no bespoke fifth faction or enemy families are necessary.
- Enemy pressure is chiefly determined by wave composition, group size, entry direction, arena layout and objective—not a dozen status effects.

### Initial tuning hypotheses, not locked balance

| Parameter | Prototype baseline |
|---|---:|
| Necromancer maximum health | 100 |
| Soul bolt damage | 12 |
| Soul bolt minimum firing interval | 0.65 seconds |
| Infantry health | 36 |
| Archer health | 24 |
| Shieldbearer health | 72 |
| Standard ally health | Approximately 75–100% of corresponding living enemy |
| Maximum raise per cast | 3 |
| Raise cooldown on success | 1.5 seconds |
| Binding Capacity | 3–18 slots across the campaign |
| Standard / evolved / hero slot cost | 1 / 2 / 3 (evolved proposed, hero stretch) |

These values establish the intended relationships, not production constants. The infantry should require several clean bolt hits, the archer should be vulnerable once reached, and the shieldbearer should reward sustained or cooperative damage. Tune movement, attack range, animations, attack recovery, damage and AI together through real playtests.

## 9. Encounter and campaign structure

### 9.1 Campaign format

Three acts use three reusable environment kits with compact authored arena layouts or variations. Nine encounters are a proposed content budget, not nine wholly unique art sets.

Every encounter has a clear entry, objective, escalation and conclusion. The enemy roster and command system are reused to create variety rather than building new systems for every level.

| # | Encounter | Main challenge | Capacity | Target active play |
|---:|---|---|---:|---:|
| 1 | The Culling | Survive alone, defeat a soldier, raise the first corpse, learn Recall and Assault | 3 | 3–4 min |
| 2 | The Purge | Pursuing melee groups arriving from different directions | 5 | 4–5 min |
| 3 | The Cemetery Road | Ranged enemies and first shieldbearer; build a mixed force | 7 | 4–5 min |
| 4 | The Broken Road | Push through a defended position; direct army pressure | 8 | 4–5 min |
| 5 | Crossroads | Threats from two approaches; reposition the army | 10 | 4–5 min |
| 6 | The Broken Crossing | Protect an escape-route barrier or crossing against pursuing royal troops | 12 | 4–5 min |
| 7 | The Royal Blockade | Large royal formation with multiple ranged positions | 14 | 4–5 min |
| 8 | The Border Pursuit | Defend a passage objective under sustained pressure | 16 | 4–5 min |
| 9 | The Last Stand | Royal Commander with reinforcement waves; break through and escape | 18 | 5–6 min |

**Target active combat:** roughly 36–45 minutes on a first playthrough, plus brief narrative and between-battle reorganization. Tune for an approximately 45-minute complete experience, without adding empty traversal or forced waiting. Validate substantive playtime instead of relying on the time spent in menus, restarts, or cinematics.

### 9.2 Objective types

Only two reusable objective types are required:

- **Eliminate opposition:** Survive the authored sequence of groups and defeat all remaining required enemies. The boss encounter uses this framework with the commander as a required target.
- **Protect a position:** Keep a route-enabling barrier, crossing or equivalent objective intact while defeating the attacking groups. Its destruction would trap the necromancer. Show its health and distinguish opponents threatening it. These defense objectives are proposed, not required story canon.

A wave may trigger on existing threats being cleared or a short readable delay. The player should not be forced to wait through long empty periods. Advance only once all required threats and objectives are resolved.

Do not require escorts, puzzle scripting, destructible terrain, stealth or unique objective logic for each mission.

### 9.3 Final encounter

The Royal Commander is an original boss built around the same systems rather than a separate game:

- Large, readable attack windups and dangerous area attacks encourage Recall and repositioning.
- Periodic standard enemy reinforcements provide both pressure and fresh corpse opportunities.
- The necromancer can contribute damage, but the army is the intended means of victory.
- If the player enters with few allies, the opening standard enemies provide a route to rebuilding.
- Victory opens the final escape route and ends combat conclusively; the proposed army-release sequence and ending screen follow.

No multi-phase cinematic boss scripting is required. A simple health threshold changing attack rhythm or reinforcement composition is acceptable if it improves the finale.

## 10. Progression, composition and replayability

The primary progression is the visibly growing persistent army. Every guaranteed campaign increase in Binding Capacity must be readable and exciting. A player who never evolves a unit must still be able to finish the game.

### 10.1 Veteran evolution — approved concept, proposed detailed design (secondary feature)

Surviving undead can optionally evolve into a stronger version of their original role. The player earns eligibility through combat survival and completes evolution by consuming a new compatible corpse. This is a choice about **army size versus specialization**, not a mandatory upgrade tree.

Proposed initial evolution paths:

| Living source | Standard undead (1 slot) | Evolved (2 slots) | Role improvement |
|---|---|---|---|
| Infantry | Skeleton Infantry | Revenant | Improved melee damage and limited cleave |
| Archer | Skeleton Archer | Deadeye | Improved ranged damage/range |
| Shieldbearer | Skeleton Shieldbearer | Graveguard | Improved durability and frontline presence |

Recommended rules for first implementation after the basic army loop is proven:

- A standard ally earns veteran eligibility if it enters an encounter and survives to victory (initial threshold for testing; no per-kill XP grind). Eligibility persists through encounter transitions.
- Evolution is an explicit, optional post-battle reorganization action. No combat unit micro, separate evolution currency, or new combat hotkeys are required.
- Choose one eligible veteran and one compatible unconsumed corpse of the same base role. The corpse is consumed instead of being raised as a fresh recruit.
- The evolved unit retains the veteran's identity and role, moves to the improved tier, and occupies two binding slots rather than one. It requires one additional free slot. Do not create a second ally.
- If eligibility, corpse compatibility or capacity fails, leave the unit and corpse unchanged and give clear feedback. A corpse consumed by evolution cannot subsequently be raised.
- An evolved ally can be lost in combat or peacefully released just like a standard one. Its defeat/release frees both slots; no refund, eligible corpse or returning veteran.
- Each standard role has one evolved form, not a branching skill tree. Evolved units continue to follow the same army orders. Their visual change should be meaningful with reuse of base role art/animation where practical.
- Tune a stronger unit against the alternative of two standard units; the evolved form must not strictly dominate every situation. No required encounter may assume evolution.

A veteran who has survived since the opening battle should be recognizable; a simple veteran indicator and distinct evolved silhouette are enough. Unit nicknames, individual XP bars, active hero abilities and inventory systems are not required.

### 10.2 Hero tier — stretch goal only

After the conversion, command, persistence and basic evolution systems work and the complete campaign is secure, consider one additional tier. A veteran evolved ally might consume the corpse of a defeated royal officer to become a hero:

| Evolved unit | Proposed hero | Role |
|---|---|---|
| Revenant | Grave Marshal | Exceptional melee champion |
| Deadeye | Wraithbow | Elite spectral archer |
| Graveguard | Oathbound | Heavily armored guardian |

Recommended restrictions: at most one active hero; three binding slots total; a hero retains its role and existing autonomous order behavior; distinctive visual identity; permanent loss on defeat. No additional control scheme or new ability hotbar. Special officer corpses serve only as compatible hero-evolution reagents, not regular recruits; exact eligibility and encounter placement require later approval if the feature becomes feasible.

The hero tier is **not in the minimum jam deliverable**. Do not design required encounters, art dependencies or the finale around it. If time is tight, omit it completely rather than shipping an unreliable hero system.

### 10.3 Replayability

Replayability comes chiefly from different army composition, preserving or losing veterans, optional evolution choices, positioning, command timing and survival tactics. A completion screen may record time, enemies defeated and undead raised. Do not assign a morality score.

The initial draft's general upgrade choices (soul-bolt damage vs. Raise cooldown; allied durability vs. damage) are deferred behind evolution and the complete campaign. They are not required and should only return if they offer meaningful decisions without scope creep.

No roguelite upgrade tree, randomized equipment, daily challenges, online rankings or additional campaign difficulty is required for the jam.

## 11. Difficulty, failure and recovery

- Player death ends the encounter. Objective destruction also ends a defense encounter.
- A defeat screen identifies the reason and offers Retry Encounter and Return to Title.
- Retry restores the encounter's initial snapshot: roster, identity, veterancy/evolution state where implemented, progression choices and binding capacity as they were when entering. Do not retain enemies defeated during a failed attempt.
- Proceeding between encounters stores a checkpoint. Propose a simple single-campaign Continue option after quitting, if reliable local persistence is practical.
- Heal player and surviving allies between encounters as described above.
- Every battle must offer a fair opening even if the surviving army is small. Do not intentionally balance a required mission around a perfect prior result.
- Esc pauses all combat simulation. Controls and instructions remain available.
- Initial tutorial teaches first movement/attack, first corpse raise, then both commands in context.

Difficulty should build through enemy combinations and simultaneous threats, not a sudden untelegraphed stat spike. A player should be able to explain why they lost and try a different tactic.

## 12. User interface and feedback

### In-game HUD

- Player health bar.
- Binding Capacity: occupied slots/max, plus actual current undead count.
- Army role counts using three compact, distinguishable icons; veteran/evolution indicators only if implemented.
- Current order and a visible assault marker when applicable.
- Raise readiness/cooldown and clear targeting validity.
- Current objective and wave/encounter progress.
- Objective health (defense encounters only).

HUD information must remain legible at 1080p. No unnecessary stat panels, inventory overlays or scrolling list of individual minions.

### Critical feedback

| Event | Required communication |
|---|---|
| Enemy defeated | Clear defeat, eligible corpse appears |
| Raise available | Corpse highlighted or readable within target area |
| Raise success | Distinct rising animation, magical effect, army count increases |
| Cast invalid / at capacity | Short readable reason; no misleading success effect |
| Ally defeated | Distinct death effect, unit count decreases, and its occupied binding slots are freed |
| Veteran evolution (if implemented) | Eligibility/cost shown; unit visibly changes form; corpse consumed and used slots update; specific feedback on invalid action |
| New army order | Responsive visual confirmation and persistent marker for Assault |
| Capacity increase | Brief positive feedback, HUD updates |
| Player damaged / critical health | Clear but unobtrusive health and hit feedback |
| Battle completed | Stop hostile spawning, show Continue; permit reorganization |

### Screens

Title (New Game, Continue if implemented, Controls, Credits, Quit), pause, encounter introduction, post-battle reorganization/evolution if implemented, defeat/retry, ending/results, credits and AI-use disclosure.

Provide readable text size, distinguish factions through silhouettes/effects as well as color, avoid overly aggressive screen shake/flashing, and include adjustable sound volume. Mouse aiming and simple commands should be easy to learn.

## 13. Art and audio direction

The Art Director owns the style guide and final asset decisions. The Lead Designer specifies functional requirements.

### Suggested visual direction

Original 2D dark-fantasy pixel art or painterly sprite-based art, with a high enough viewpoint to make armies visually legible. A muted earthy living world contrasts with ghostly, cold necromantic highlights. Units must be identifiable by both silhouette and battlefield behavior, not just colored outlines.

- Protagonist: isolated, visibly human, practical worn clothing/cloak, not an established all-powerful dark lord; gravekeeper imagery only if background is approved.
- Crown army: coherent royal colors/emblems and armor; unique infantry, archer and shieldbearer silhouettes.
- Undead army: matching combat-role silhouettes, recognizable reanimated features, spectral accents. Distinct evolved silhouettes/accents are a secondary asset task; hero forms are stretch.
- Corpses: clearly eligible remains rather than background clutter.
- Terrain: reusable isolated burial grounds, pursued road/crossing, and royal border passage/gate kits.
- Effects: soul bolt, hits, enemy attacks, raise, order markers, peaceful release, boss warnings.

The most important asset is the raise animation and the transition from corpse to ally. The opening minutes and the late-game crowd shot should communicate the hook instantly, even at trailer scale.

Animation budgets, sprite sizes, palette, tiles, export format and technical asset pipeline are to be set collaboratively by Art Director and Coder after the Game Director approves the visual direction.

### Audio

Prioritize meaningful short sound cues: basic attack, hit, fallen enemy, successful raise, order, ally defeat, objective damage and victory. Add an original subdued dark-fantasy musical identity that can intensify toward the finale. Keep battle audio readable with many simultaneous units; avoid burying the raise and critical-threat cues.

Use original or properly licensed assets and record provenance and AI use for disclosure. Music, sound effects, visual art, writing and code can have their own clearly documented production workflows.

## 14. Scope priorities and exclusions

| Priority | Content |
|---|---|
| **Must have** | Controllable necromancer; direct attack; enemy corpses; reliable raise/capacity system; autonomous allied combat; persistent surviving army; Recall and Assault; three standard roles; escalating authored battles; complete royal-commander finale and escape ending; clear UI and retry; playable campaign with substantive 30+ minutes; free Windows build; credits and AI disclosure |
| **Should have** | Optional veteran evolution after core proof; three reusable environment kits; post-battle roster reorganization; defense/route objective variety; campaign checkpoint/Continue; strong audiovisual raise feedback; accessible tutorials; completion statistics |
| **Could have** | Hero evolution (stretch); deferred general progression choices only if valuable; controller support; browser build; alternative visual or audio variations |
| **Will not pursue for jam** | Open world; multiplayer; procedural campaign generation; equipment/loot systems; individual unit selection/micro; large skill tree; morality system; multiple endings; branching quests; dozens of enemy types; extensive cutscenes; voice acting; online services |

If schedule pressure requires cuts, remove hero evolution first, then unrelated upgrade choices, controller/browser support and nonessential art/content variants. Preserve the conversion-and-command loop, persistent army, coherent escape narrative, playability and minimum content requirement. Basic veteran evolution is a secondary design priority: prove the core loop before implementing it, and omit or simplify it with Game Director approval if necessary. Do not replace substantive gameplay with loading screens, forced waits or repetitive filler.

## 15. Design-level acceptance criteria

These are player-facing quality criteria; Coder owns the implementation plan, test strategy, architecture and technical performance targets.

### Core mechanic

- A new player can learn to defeat and raise a first enemy without prior instruction outside the game.
- A successful raise creates the appropriate ally at the fallen enemy's location and consumes exactly one valid corpse per ally.
- An unsuccessful or partial raise never exceeds capacity, duplicates a corpse or removes an unused corpse.
- Only valid enemy deaths provide eligible corpses; no endless reanimation of dead allied units.
- New and existing allies visibly follow Recall and Assault orders, including after an enemy target is defeated.
- Lost allies free capacity and later eligible corpses let the player replenish the army.
- A mixed army creates recognizable tactical differences between melee, ranged and durable roles.
- The necromancer remains threatened when mispositioned even with a large army.

### Secondary evolution system (if implemented)

- A surviving eligible veteran can evolve only when the required compatible corpse and additional binding slot exist.
- Successful evolution preserves the chosen unit's identity, consumes exactly one compatible corpse and updates its tier and binding usage.
- Failed evolution never consumes resources, changes the unit or exceeds capacity.
- Evolved units keep their intended army role; the existing Recall and Assault orders work unchanged.
- A unit's death or release frees its full binding cost; no repeat use of the consumed corpse.
- If hero evolution is implemented, its special corpse requirements and one-active-hero limit are enforced; the campaign remains completable without heroes.

### Campaign

- Encounters have understandable objectives, escalating gameplay and a working success/failure outcome.
- Defeat allows encounter retry with consistent entry state.
- Players can continue through the campaign after reasonable troop losses; surviving allies and their state persist, with no hidden resource grind or mandatory evolution.
- The last encounter works with the intended large allied army and supports recovery via reinforcement corpses.
- A complete first playthrough from title to ending offers at least 30 minutes of substantive gameplay, with a ~45-minute target verified by playtesting.
- A player can reach the ending and see a conclusive resolution.

### Presentation and release

- Crown soldier, undead ally, corpse, player and boss-warning states remain distinguishable in crowded combat; evolved tiers do not obscure their base role.
- The largest intended army and encounter remain responsive on the target Windows build; establish measurable performance thresholds with Coder.
- Input, pause, retry and menu navigation work consistently; no game-breaking progression or save issues.
- Build is self-contained, free and within the recorded jam ZIP size limit.
- Trailer shows actual gameplay, including the central conversion-and-command hook. Follow the recorded 60-second and unedited-footage rules, subject to final official-rule verification.
- AI use and asset provenance are appropriately documented.

## 16. Handoff and approval gates

### Game Director decisions requested before the full production design is locked

1. **Core player kit:** Confirm the proposed responsive ranged caster with one soul bolt and no melee attack in the initial build.
2. **Necromancy and command details:** Approve targeted area raising, no extra mana resource in the baseline, binding-slot limits, Recall and Assault specifics, post-battle release, and starting cast tuning.
3. **Scale:** Approve three acts/nine encounters, three standard enemy-to-undead roles, 3-to-18 binding slots, and the proposed escape-route defense variation.
4. **Evolution:** Confirm the role-specific evolution names and effects, survival threshold, same-role corpse eligibility, post-battle-only evolution and proposed two-slot cost. The hybrid veterancy/corpse concept is approved; the details are recommendations.
5. **Narrative presentation:** Confirm whether the necromancer was a gravekeeper, the exact escape route, and the proposed release of his army at the ending. Crown persecution, lone protagonist and survival/escape motive are already locked.
6. **Presentation:** Approve the original dark-fantasy 2D visual direction with the Art Director.
7. **Platform/engine:** Approve Windows as the primary jam build and discuss the practicality of using Emerald with Coder. Engine choice is not presumed final.

The core first playable can be planned independently of heroes, exact campaign content and other secondary details once the Game Director authorizes the basic controls and raise/command behavior.

### Responsibilities

- **Game Director (Ervin):** Owns vision, scope approvals, design changes, playtest judgment and final release authorization.
- **Lead Designer (Dot):** Maintains the GDD, clarifies player-facing behavior, designs content and progression, evaluates balance and playtest feedback, proposes scope adjustments. Dot is ChatGPT ("Sol"), an AI assistant. Ervin is the only human.
- **Coder:** Owns implementation, technical architecture, testing, feasibility evaluation, performance optimization and milestone planning. Use the approved GDD as the design contract; flag conflicts, risks or unclear mechanics before making irreversible changes.
- **Art Director:** Owns visual direction implementation, asset specifications, asset creation/curation and consistency, working with the Lead Designer and Coder.

### First playable proof of the central promise

A small, playable battlefield in which the necromancer starts alone, defeats an infantry enemy, raises its corpse, recalls and commands the ally, then uses that ally to defeat a more threatening group and raise additional allies.

The proof succeeds when a player can feel the transition from helplessness to control. If raising and commanding the first three undead is not fun, fix that before investing in nine encounters or visual spectacle.

This describes the design outcome, **not a milestone schedule or implementation prescription**. Coder will determine the implementation sequence and milestones after Game Director approval.

## 17. Revision policy

v0.2 records the Game Director-approved vision changes from the opening design meeting: Crown persecution, survival/escape, a lone protagonist, persistent undead, hybrid veteran evolution, and hero tier as stretch. It replaces the original invading-army/refuge premise and explicitly separates confirmed direction from proposed specifics. The full draft and remaining gameplay details still require review. Coder and Art Director should not treat provisional numerical values as final balance or assume optional systems are mandatory.

Design changes that affect the core mechanic, scope, campaign, controls, art requirements or release targets require Game Director sign-off. Lead Designer may recommend tuning adjustments based on playtest findings, subject to that authority.

---

**End of GDD v0.2 — The Reluctant Necromancer**
