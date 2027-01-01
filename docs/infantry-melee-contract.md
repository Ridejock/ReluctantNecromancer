# The Reluctant Necromancer — infantry melee atlas contract

**Status:** Approved by Ervin (2027-01-01) for integration. Timings are locked per the agreed renderer-only design. No simulation damage, range, speed, attack interval, collision or invulnerability changes.

## Runtime assets
Both atlas files are 144 × 144 transparent RGBA PNGs with nine 48 × 48 cells.
- `crown_infantry_attack.png` — orderly, brisk wind-up and confident slashing follow-through.
- `undead_infantry_attack.png` — dragging preparation, visibly effortful swing, sagging recovery.

Rows, zero-based: 0 South, 1 East, 2 North. Columns, zero-based: 0 wind-up, 1 strike, 2 recovery. West mirrors the full East cell. Fixed zero-based anchor (24,47), nearest-neighbour, no trimming or origin movement, no effects baked into sprites. The existing idle/walk sheets are unchanged. Draw weapon and body together; do not infer attack reach from blade pixels.

## Approved visual timing

| Pose | Crown | Undead |
|---|---:|---:|
| Wind-up | 90 ms | 260 ms |
| Strike | 80 ms | 140 ms |
| Recovery | 120 ms | 220 ms |
| Total visual active | 290 ms | 620 ms |
| Existing combat interval | 900 ms | 950 ms |

- First contact hit: gameplay already hits immediately on reaching the target, so enter strike on that authoritative hit, then recovery. Do not add a lead-in or delay the hit.
- Repeated hits: start wind-up when the existing next-due hit is within the relevant wind-up duration; strike pose and impact FX begin on the actual damage event/tick, not on an independently scheduled animation timer.
- Invulnerable target: if a hit remains pending because the player is invulnerable, hold the last wind-up pose until the authoritative hit actually lands, provided the target remains valid and in range. No renderer-driven damage, cooldown change, or modification to invulnerability. Don't invent a pending attack if the simulation has already cancelled/consumed it.
- When movement resumes (target steps out of reach or no longer valid), cut immediately to the existing walk/idle as appropriate, even during recovery; never delay movement to finish an animation. Do not hold a wind-up against a lost target.
- On death/raise, existing state precedence overrides the attack animation. Keep facing based on the actual attack direction, with the same mirroring/facing rules as the walk atlas.
- The comparison GIF starts both wind-ups together and restarts after 950 ms for readability; the per-pose active timings are as listed. Crown's in-game period remains 900 ms.

## Artwork and QA
- Stable original helmet and face, original tabard palette and boots. The attacking arm is articulated and the blade rebuilt as a contiguous native-pixel cluster, based on the approved concept and source colors. The small portion of cloth previously occluded by the weapon arm is revealed with existing palette shades.
- Crown keeps his head/foot positions fixed. The Undead dips his original head and upper body one pixel on wind-up and strike to convey effort, returns on recovery, while maintaining the original boots on row 47.
- All 18 frames: family palette only, binary alpha, single connected silhouette, source boot contact preserved. No isolated components, clipped weapons, duplicated blade, baked shadow or attack FX. East strike has a clearly diagonal downward slash; North strike is raised outward with separation from the helmet.
- Coder: verify on arena floor at 1x, including mirrored west, first hit, repeat hit, invulnerability hold, movement interruption and crowded combat. No balance change implied. Visual approval pending.

## Provenance
Original Crown and Undead idle art and three-pose melee references by Dot, ChatGPT ("Sol"), Ervin's AI lead designer, using ChatGPT image generation (ImageGen) after the jam started. Native packing using the original approved pixel clusters, pose reference, existing family colors, and ImageMagick / deterministic arm and blade cluster assembly; no third-party art. Record in art and AI-disclosure logs. Both atlases were approved by Ervin on 2027-01-01.

## Undead South review correction
Only the South wind-up and strike cells were revised after review. Wind-up tucks the blade low beside the hip; the actual strike is the widest pose and reaches down and outward toward the viewer. The South recovery, all East/North poses, and the full Crown atlas are pixel-identical to the preceding revision. Original head and boot pixels are preserved. Timing and renderer rules above are unchanged. Crown North remains as reviewed.

## Scope decision (Ervin, 2027-01-01)
Both Crown and Undead infantry get melee attack atlases. Ervin confirmed via the Art Director (11:31 PT) that "crown infantry is being left alone" meant the Crown sheet was unchanged in the South-correction revision; Crown uses `crown_infantry_attack.png` at 90/80/120 ms with the same renderer rules. Both atlases approved by Ervin.

## Combat facing band (Ervin, 2027-01-01)

Strike and attack facing use a hysteresis band around the diagonal instead of a relaxed reversal limit. The band is `combatAxisBandLow`..`combatAxisBandHigh` in `data/unit_sprites.json`, tuned to 0.37..0.8 (the defaults when the keys are absent are 0.45 and 0.8). `facingAxisRatio` stays 0.55 as the nominal boundary, and movement facing is unchanged.

A strike or attack frame keeps its current axis while the target's axis ratio `|dx| / |dy|` is inside the band, and switches only when the ratio leaves the band or the held facing no longer points toward the target on its own axis.

The review harness counts a strike or attack frame as matching when its facing is valid under the band: either the facing the target requires by the 0.55 rule, or the held axis while the ratio is inside the band and that axis still points toward the target. `AttackPosesFaceTargetImmediately`, `MixedFightFacingHoldsAfterAttack` and `RealCombatFacingStaysStable` use the same band-aware mismatch check. `combatFacingConfirmTicks` is 4 (was 6), and the JSON tests that pin that value were updated to match.

On the round-3 mixed fight, ticks 120..599 (2-10 s): 0.23 facing changes per unit per second, 3 reversals within 10 ticks, 0 strike mismatches, 2.65% attack mismatches, longest mismatch episode 8 ticks. Facing is presentation-only.
