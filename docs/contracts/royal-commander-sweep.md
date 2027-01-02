# The Reluctant Necromancer — The Royal Sweep

**Status:** Director approved the multi-target sweeping attack and the initial 650/120/700 ms timing direction. Native animation candidate for art review. Gameplay values and integration require playtest sign-off; no code or gameplay data changed here.

## Player-facing intent

The first miniboss feels like a concentrated unit of power rather than an oversized health pool. His deliberate, visible preparation gives the novice enough time to answer with Recall or repositioning. The strike punishes a packed army; recovery invites Assault and coordinated attacks. Standard Crown reinforcements and their ordinary raisable corpses remain available to help recover losses.

## Runtime sprite

`royal_commander_sweep_candidate.png`: 256×192 transparent RGBA atlas, twelve 64×64 cells; rows South, East, North and columns brace, full wind-up, sweep, recovery. Mirror East for West exactly as idle/walk. Anchor (32,63), nearest-neighbor, no trimming, no baked effects. The boss stays planted throughout. Both hands grip one large sword; the silhouette goes from braced to drawn-back to extended to follow-through. Head, helmet, pale plume, and planted boots are exact master pixels. No new palette colors. Use standard idle or fallback when no sweep is active.

| Phase | Frame | Proposed duration | Behavior |
|---|---:|---:|---|
| Brace | 0 | 180 ms | Plant, lock target direction and telegraph |
| Full wind-up | 1 | 470 ms | Hold dangerous silhouette; no damage |
| Sweep | 2 | 120 ms | Authoritative impact on entry; one hit per valid target per attack |
| Recovery | 3 | 700 ms | Reset weapon; no further sweep damage; counterattack opportunity |

650 ms total warning; 1470 ms total animation from start through recovery. These are the design baseline, not permission to change ordinary troop attacks. Preview-only idle pause 300 ms is not a gameplay cooldown. The separate visual renderer should derive phase directly from authoritative attack state/event; no damage tied to a sprite timer.

## Implementation notes for Coder

- Lock sweep aim at start of wind-up; telegraph and actual attack use the same facing vector, footprint and origin. Avoid following a target through its dodge. If gameplay aim is continuous, use existing directional art selection but the telegraph and damage orientation remain identical.
- 180° frontal sector; finite reach. Use existing unit positions/collision convention consistently. Suggested initial radius **54 world px** (provisional; adjust to the actual boss hit footprint and real playtest). Front-half test and reach test apply to the authoritative target geometry, not the transparent picture.
- Resolve every eligible opposing target in the sector once at the strike event, including the necromancer and raised allies. No arbitrary target cap and no Crown friendly fire. Never repeatedly damage a unit during the 120 ms visible strike. Existing player invulnerability and death/target validity rules remain authoritative.
- The wind-up should show a restrained, readable amber/ivory outlined half-sector matching the actual danger area, including in grayscale and reduced effects; reserve green for necromancy. Telegraph does not inherit body/weapon motion. On strike an authored sweeping arc can sell the full range beyond the blade silhouette; no baked FX in this sheet. Keep it distinct from sacred ground.
- Direction is sampled once; let Recall pull the undead away and Assault re-engage during recovery. Commander should not drift or reposition during the active sweep. Avoid chaining/overlapping the next special or standard melee damage inside this committed phase.
- Initial damage/knockback tuning is not locked. Aim for badly damaged fodder to fall, fresh fodder to be severely threatened, and shieldbearers to meaningfully survive. If current undead infantry HP is still 20, a first test at 18 damage is a reasonable option rather than an automatic full-health wipe. Minor impact displacement only on surviving undead, e.g. up to 6–8 px if the solver supports it safely; avoid cascading shoves, hard stuns, collision clipping or forced damage. Keep effect-only feedback if knockback introduces risk. Director must playtest/approve the actual balance.
- Boss remains non-raisable in standard jam scope. Keep the existing presence-space behavior separate from sweep damage and knockback.

## Acceptance
1. All S/E/N/W sprites stay rooted, no clipped weapon or mirror hop; real-time readable wind-up/strike/recovery on slate.
2. Match the danger shape to actual victims in normal, grayscale and reduced effects. A tightly packed army can take multiple hits from the same swing; each eligible unit takes damage no more than once. Opponents behind or beyond the actual sector are unaffected; Crown units are unaffected.
3. Retreat/Recall during the visible 650 ms warning works; victims moving out before impact are not hit. Entering after the authoritative impact does not take another hit from that swing; units entering before impact can be hit. Check aim does not snap after dodge, player invulnerability, and interrupted/dead boss cancellation.
4. Recovery is a real opening, not a hidden second hit or perpetual attack chain. Test low/zero army entry, ordinary reinforcement replenishment and low-end laptop performance; preserve the casual pacing.
5. Any new simulation behavior, stat, collision/knockback or timing value beyond the approved design direction needs Director sign-off before merge.

## Native QA and provenance

Source: official `assets/sprites/royal_commander_idle.png` at merged PR #10 commit `b4e8a19e6683a11e702509956b239dabc3df29fb`; SHA-256 `4bd9f81dbf10f9866e6dd0030b27a92adccfc7346195d21dc647854cae7cb88e`. Native 64 px pixel articulation by Dot using Node.js and ImageMagick; no compressed source reconstruction. All 12 poses have one 4-connected opaque figure, strictly the master palette, binary alpha, no edge clipping, no master head/crest or boot contact drift. Arms/sword were articulated and previously occluded torso/cloth pixels re-exposed with existing Crown colors. The GIF shows the three authored directions and the same poses at 1× underneath; no simulation gameplay or damage is embedded. Log the art process in CREDITS/AI disclosure. No repository edits here: Coder controls implementation and milestone planning.

## Director review and approval (Jan 1, 2027, approved by Ervin)
Runtime file: royal_commander_sweep.png (replaces the candidate name). Verified: master palette only, binary alpha, one 4-connected shape per frame, no edge clipping, head/helmet/plume identical to the master except where the sword passes in front.
Timing confirmed by Ervin: brace 180 ms, full wind-up 470 ms, sweep 120 ms, recovery 700 ms (650 ms warning, 1470 ms total).
Initial playtest values approved by Ervin: 54 px radius, 180° frontal sector, 18 damage per opposing unit hit (once per swing), minor knockback on survivors (suggested up to 6–8 px if safe; effect-only otherwise). Still subject to his playtest.
1× watch items (not blockers): (1) the sweep is a single 120 ms frame, so the arc FX and telegraph must sell the 180° width (East pose reads more like a thrust on its own); (2) the 470 ms wind-up is one held frame, so check it doesn't look frozen (a 1 px tremble frame is the cheap fallback); (3) frame 0 widens the stance, so check the idle-to-brace foot shift has no hop.

## v2 wind-up tension (approved by Ervin Jan 1 2027)

This section supersedes the four-column layout and the held single-frame wind-up above. Previous sheet and contract: `_superseded_commander_sweep_v1/` (previous sheet SHA-256 `e2017388618fd2a667d23da4238f0475d2ff8116307bb1b61a2b5f2cda4291d8`).

Runtime file: `royal_commander_sweep.png`, **320×192** transparent RGBA atlas, fifteen 64×64 cells. Rows remain South, East, North; West mirrors East. Anchor (32,63), nearest-neighbor, no trimming, binary alpha, existing palette only.

| Column | Frame | Timing |
|---|---|---|
| 0 | Brace | 180 ms |
| 1 | Wind-up A | Start of the 470 ms wind-up; alternates with wind-up B |
| 2 | Wind-up B | Alternates with wind-up A during the same 470 ms wind-up |
| 3 | Sweep | 120 ms |
| 4 | Recovery | 700 ms |

Columns 0, 1, 3 and 4 are pixel-identical to previous columns 0, 1, 2 and 3. Wind-up B shows the sword arm tensing under the weight: the raised outer sword arm, hand and sword dip 1 px downward, while the upper plume sways 1 px toward its trailing side. The shoulder joints are cleaned up; the head/helmet, torso, cape, legs and boots remain planted.

**Wind-up alternation:** the wind-up phase stays **470 ms total**. Rendering alternates A/B every **120 ms**, starting on A, relative to the start of the wind-up phase:

| Time within wind-up | Frame | Duration |
|---|---|---|
| [0, 120) ms | A, column 1 | 120 ms |
| [120, 240) ms | B, column 2 | 120 ms |
| [240, 360) ms | A, column 1 | 120 ms |
| [360, 470) ms | B, column 2 | 110 ms |

This alternation is purely visual. The authoritative attack state still drives the phase. At 470 ms of wind-up, enter the sweep (column 3). Warning remains 650 ms total and the full animation remains 1470 ms; damage and gameplay timing are unchanged.

**Telegraph:** gradually intensify through the wind-up with an **unchanged footprint**. Keep the existing amber/ivory colour, outline, position, orientation and 180° sector; do not inherit sprite motion. South, East, North and mirrored West use the same schedule.

New SHA-256: `9135d848f64072b6b6ae3481b372960db7bfcf6f4bdd6d5d6836ef8e645778d0`.

## v3 single wind-up shift (approved by Ervin Jan 1 2027)

This section supersedes the v2 wind-up alternation and telegraph ramp. The same 320×192 sheet is unchanged. During the 470 ms wind-up, wind-up A gathers strength and switches once to wind-up B (straining) at the midpoint, 235 ms. At 60 Hz, ticks 0–13 show A and ticks 14–27 show B until the strike. The telegraph starts the wind-up at a clearly visible floor and brightens with an accelerating ease-in curve. Footprint, timing, damage and knockback are unchanged.
