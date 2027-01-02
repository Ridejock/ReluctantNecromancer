# The Reluctant Necromancer — Divine Severance
**Status:** Director approved temporary severance rather than permanent unbinding, 1.2s warning, 80px radius, 2s dormancy, no direct damage, 12s cooldown. These are initial playtest values. Native action art is a review candidate; phase subdivisions and recovery are proposed. Coder owns integration, milestone planning and tests.

## Purpose
The First Paladin challenges the necromancer's ability to maintain his bond with the undead. This is a temporary, local stun, not permanent unbinding, army deletion, a binding-capacity penalty, an instant death or a way to erase experienced troops. Crown troops are unaffected and the player retains their own movement, attacks and ability to issue commands. The signature attack complements the martial sweep and sacred-ground pressure rather than replacing control with an unavoidable punishment.

## Atlas
`first_paladin_severance_candidate.png`: 480×288 transparent RGBA; five 96×96 cells per row, rows South/East/North. Columns gather, channel A, channel B, release, recovery. West mirrors East in the existing renderer. Same anchor (48,95), nearest-neighbor, no trim offsets, no baked glow/FX/shadow. Legs are planted and boots unchanged on the anchor row. The enormous sword is raised next to the head during channel, then thrust downward at release with one-pixel torso compression; the tip stays above the actual boot ground line. Both gauntlets visibly hold one blade. Preserve the 1px alternate channel movement; it sells exertion without nervous trembling.

| Phase | Column | Proposed display duration | Authority |
|---|---:|---:|---|
| Gather | 0 | 200 ms | Start stationary cast / show full warning |
| Channel | 1/2 | 1000 ms | A, one switch to B at 500 ms, hold B; progressively brighten warning |
| Release | 3 | 120 ms | Apply status once to valid targets at phase entry |
| Recovery | 4 | 450 ms | Return posture; no extra hits |

The warning remains exactly 1200 ms total. The release/recovery subdivisions are visual/gameplay proposals separate from the approved warning, cooldown and stun. The preview idle pause is not additional combat timing. Use simulation state to select the phase; the display-only channel switch must not advance or reset gameplay timing. 

### Release / FX anchors (zero-based cell local)
| Facing | Raised blade tip A/B | Release hilt | Release blade tip |
|---|---|---|---|
| South | (40,7) / (41,7) | (48,59) | (48,93) |
| East | (63,6) / (64,6) | (62,60) | (62,93) |
| North | (62,7) / (63,7) | (69,59) | (69,93) |

West x maps to 95-x. Gameplay/ground telegraph is anchored to the boss ground position, NOT blade tip or hilt. Raised blade height is up to 90px above ground, so arena/camera vertical visibility constraints must consider max animated extent instead of just the 72px idle. Do not alter the sprite anchor to address top clipping.

## Approved trial behavior
- At start, stop the Paladin and lock the pulse center to his position. Show an **80 world px radius full circle** around him for the full 1.2 seconds before release. Do not make the pulse follow a moving target or change radius while charging.
- At the authoritative release event, resolve every live, currently bound undead target with its center inside/on the fixed circle: apply a **2.0s temporary dormant/stunned state**, once per target. No damage, no Crown friendly fire, no player stun or direct damage. Units outside the radius or moving in after release are unaffected. This is a pulse, not a lingering hazard.
- While dormant, the affected unit cannot move, attack or take autonomous actions. Its identity, HP, veteran/evolution progression, allegiance, binding accounting and slot occupancy remain intact. It is still a living-in-game ally, not a corpse or a raisable target. Regular enemy damage may still hurt it under ordinary rules; no forced health drain, execution or bonus damage. Existing death rules still apply. No added player-control restriction.
- The player may issue Recall/Assault and use ordinary spells throughout. Unaffected allies respond normally. Dormant units cannot execute an order until awake; on expiry, they resume the current army command, not a stale queued move. The binding restores automatically with no payment or re-raise action. Preserve current role/combat state as appropriate; do not grant an extra immediately-due hit or reset health/cooldowns.
- **12.0s cooldown starts on authoritative release**, not the end of the stun or the beginning of the warning. No health-threshold reset, no overlapping pulses, no stack/refresh to extend the stun. Exiting/re-entering the ring after impact does not reapply it. Interrupted/dead Paladin before release cancels pending pulse (no late application); retry/act transition clears transient state. Defeating the Paladin also ends every active Divine Severance stun immediately; affected Undead resume the current army command, and the special-attack lock is cleared.
- Guard against a forced chain: no Royal Sweep, Sanctified Ground or other special attack initiated during the two-second severance interval. Ordinary attacks can resume after recovery, and a later special still requires its own normal full telegraph. No special damage simultaneously with the pulse. A zero-army player must still be able to complete the encounter using existing direct combat/ordinary enemy pressure; skip wasted severance if there is no eligible army.
- Target range, movement, HP, ordinary attack damage/interval, special-selection policy, reuse of the other two boss patterns, and numerical tuning beyond the approved initial signature values require Director playtest approval.

## Separate visual effects
Distinct shape identity from Commander's half-sector and Priestess's fixed sacred-ground sun circle: a full thin amber/ivory ring around the Paladin, angular radial ray markers and a progress ring that intensifies the entire warning. Keep the footprint stable. A brief full-circle pulse plus upward/downward light from the blade can sell the impact; any ripple motion is decorative and must not suggest delayed damage/outside reach. Reduced effects keep the important outline, no full-screen flash. 
Caught undead keep their ally ownership marker, but overlay a visibly broken-link or segmented-ring glyph and subdued green flicker during dormancy. Do not use only color or erase ownership rings completely (would be confused with enemies/corpses). Restore the ordinary marker automatically on recovery. Idle pose while dormant is sufficient for jam scope. No new undead animation family required.

## Tests
- Normal/grayscale/reduced-effects and 1× read in dense combat. Height/ground contact, West mirroring and prop sorting; top-of-arena camera margins for full raised blade.
- Verify fixed radius 80, boundary inclusion, centered pulse, warning at 1.2 seconds, status applied exactly once to all eligible live undead in zone, no target effect outside or on Crown/player, no direct HP change, no slot/XP/evolution changes.
- Recall during warning avoids the pulse; later commands are retained and usable on revival. At two seconds the unit resumes appropriate behavior; no rebind cost and no new corpse. Verify repeated/retry/interruption and status expiry deterministically.
- Cooldown release to next earliest release is at least 12 s (with full warning for each cast). No stacked status, no special chain during the dormancy interval, normal post-recovery pressure, reachable escape/recruit opportunities.
- Check weak/fresh army, veteran army and solo player. Tune for dangerous but fair casual play. Use separate approval before changing baseline gameplay or merging.

## Art provenance / QA
Original First Paladin concept and approved native idle by Dot. Source `first_paladin_idle_candidate.png` SHA-256 `4b4c5c4d28f07048553b45773de6dcb8aae3f21eeb1dc892e0a3593560446d81`. Native master-relative Node.js/ImageMagick articulation; old sword/arms reposed, obscured armor and cloth re-exposed using only existing palette colors. No third-party assets or compressed preview reconstruction. All **15 frames** pass binary alpha, single 4-connected opaque figure, master-only colors, no top/side clipping and exact boot-row contact. Helmet/crest data remains master-identical after the intentional one-pixel release dip. The two channel poses differ by one-pixel grip/blade displacement. No repository changes made; update the AI-disclosure/jam logs when integrated.

## Director review and approval (Jan 1, 2027, approved by Ervin)
Runtime file: first_paladin_severance.png (renamed from the candidate). 3 pinholes filled with outline #291615: South gather (35,38),(36,39); East channel B (59,40) (cell-local). Otherwise byte-identical to the candidate. Verified: idle palette only, binary alpha, one 4-connected shape per cell, boots on row 95, no clipping.
Initial playtest values confirmed by Ervin: 80 px radius around the Paladin, 1.2 s warning, 2 s Undead stun (dormant), no damage, 12 s cooldown from release. Phase display 200 / 1000 (A, one switch to B at 500 ms, hold B) / 120 / 450 ms.
Ervin accepts the simpler chest during the channel (it keeps the eye on the sword). Watch: the raised blade reaches row 6 (~89 px above ground), so check the arena top margin/camera.
