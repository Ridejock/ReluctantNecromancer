# The Reluctant Necromancer — Sanctified Ground
**Status:** Native Priestess cast candidate for Director approval. All combat parameters below are starting proposals, not approved balance or existing implementation. Coder controls implementation and milestones.

## Design intent
The Royal Commander overwhelms an army by force; the Priestess wins by moving lightly, creating distance, and forcing the necromancer to relocate his army. Her signature sacred-ground cast is a controllable positional problem, not unavoidable global undead damage. A warm ivory/gold sun-ring heralds her invocation: shape and brightness distinguish it from necromancy green.

## Runtime sprite
`royal_priestess_cast_candidate.png`: 256×192 transparent RGBA PNG. Twelve 64×64 native cells: rows South/East/North, columns gather/invocation/release/recovery. West mirrors entire East cell. Anchor (32,63), hard alpha, nearest-neighbor, no trimming, no baked FX. Keep feet planted for the committed cast; boots and face/veil source pixels are unchanged. Staff ring is the exact master pixel cluster translated; shaft and arms articulated in the original palette. The ring opening is intentionally transparent. Her free hand opens and gestures toward the target while the sun staff lifts above her veil; staff angles forward on release especially in East.

| Phase | Column | Proposed duration | Behavior |
|---|---:|---:|---|
| Gather | 0 | 160 ms | Lock cast point; show warning at point |
| Invocation | 1 | 540 ms | Raise staff; warning brightens |
| Release | 2 | 100 ms | Authoritative activation of sacred-ground zone |
| Recover | 3 | 300 ms | Lower staff; no second activation |

Total 700 ms warning and 1100 ms cast. Short visible recovery and light movement between casts contrast with the Commander's 1470 ms heavy sweep. Preview-only 300 ms idle pause is not a simulation cooldown.

## Effect anchors (local zero-based cell coordinates)

Staff ring center can be transparent; it is a geometric center emitter, not an opaque-pixel test. Palm is the center of the hand gesture. West mirrors x to 63-x.

| Facing | Gather ring | Invocation ring | Release ring | Recovery ring | Release palm |
|---|---|---|---|---|---|
| S | (21,18) | (17,12) | (16,21) | (22,19) | (47,47) |
| E | (48,17) | (49,12) | (53,20) | (47,19) | (54,40) |
| N | (43,18) | (47,12) | (48,20) | (42,19) | (16,30) |

## Proposed signature spell
- At start of wind-up pick a reachable, meaningful position near the player's undead army using existing targeting (e.g. nearest active undead or a simple cluster target). Lock the ground-center coordinate. Do not chase or attach the danger zone to a moving target; don't aim at every member separately. The range is a configurable gameplay value selected by Coder and Director.
- Show a clear, restrained ivory/gold thin circle with four radial sun marks and a broken inner ring during the full warning. Use an active rune texture and different outline pattern after activation, not only a hue change. Keep it visible in grayscale and reduced-effects mode; avoid green, full-screen flashes and fog that obscures units. The floor marker represents the actual affected geometry, not the arm position.
- On release, emit a small golden light from the staff ring or palm (decorative only). Activate the fixed circular hazardous ground on the authoritative spell event. Visual particles may travel the short displacement, but never control the damage event.
- Suggested test zone: **48 world px radius, 2.4 s lifetime, 3 damage every 0.4 s to raised undead inside it**, first tick after 0.4 s in the active zone. A full uninterrupted stay can therefore take six ticks / 18 damage if the last tick is included at expiration; define the endpoint behavior explicitly in implementation/tests. The aim is to hurt units whose positions are neglected, leave time to Recall them, and avoid instant full-health army wipes. This is a provisional balance suggestion, not a new approved rule.
- Check current overlap on each authoritative tick. Exiting before the next tick avoids it; entering later can be hit only by subsequent ticks. No duplicate activation or per-frame damage, no Crown friendly fire, no instant despawn, percentage-health destruction, global undead suppression, loss of binding slots, or lingering damage after leaving the zone. Max one zone active at a time in the first test.
- The zone specifically threatens raised allies under the proposed baseline. The player can still fight her and her Crown escorts normally; ensure a zero-army entry is playable and does not block the encounter. Reuse standard troops/reinforcements and their ordinary eligible corpses. If solo players can trivially kite an otherwise helpless priestess, review existing ordinary attack/reposition behavior and agree on a minimal fallback rather than silently adding new spells.
- Cast locks only for 1100 ms once begun. Use the in-engine authoritative state for render phases; no damage in the sprite renderer. Interruptions/death before the release cancel the pending zone. Designer preference: active ground has a finite independent lifetime; on boss defeat clear harmful zones for the act transition.
- Optional living-Crown heal pulse remains deferred, not part of this art contract. Boss remains non-raisable under current jam scope.

## Checks before integration
1. Cast/facing and West mirror hold the ground line; staff/face remain distinguishable, with readable free-palm silhouette on release, no staff clipping or hand detachment.
2. Actual-size test on slate, grayscale and reduced effects. The staff rises during invocation; check the side-view hand if its free hand overlaps the staff. The magic marker must make it clear where the spell lands even when troops obscure the casting pose.
3. Verify the warning, activation, exact zone footprint, tick count, active lifetime and no hits outside zone. Recall during warning and active ground gives actual counterplay. No overlapping/spamming zones, no weird target switches, no erroneous spawn after cancellation, and no forced loss of binding.
4. Keep movement speed, cast interval, range, health and damage in data; confirm Director playtest sign-off before finalizing balance. No stat/AI/code changes were made by the artist.

## Source and provenance
Official `assets/sprites/royal_priestess_idle.png` from merged PR #10 commit `b4e8a19e6683a11e702509956b239dabc3df29fb`, SHA-256 `3372fae7026c7a60a635c7455b0cfb0727e8be1dc5cbeba6b249f3a3b8339053`. Native Node.js/ImageMagick pose construction by Dot from the team's own master; no compressed preview reconstruction. All 12 poses pass binary-alpha, 4-connected silhouette, master-only palette, edge, and master face/veil/boot-contact checks. Original staff and moving forearms were replaced with articulated versions; original ring motif retained. The GIF shows S/E/N at 4× with 1× underneath. No repository modifications; update CREDITS/AI disclosure at integration.

## Director review and approval (Jan 1, 2027, approved by Ervin)
Runtime file: royal_priestess_cast.png (renamed from the candidate). Verified: master palette only, binary alpha, one 4-connected shape per cell, no edge clipping; face/veil/boots match the idle (feet-row diffs are only the moving staff base).
Timing confirmed: gather 160, invocation 540, release 100, recovery 300 ms (700 ms warning, 1100 ms cast).
Sanctified Ground playtest values approved by Ervin: 48 px radius, 2.4 s lifetime, 3 damage every 400 ms to raised Undead inside. EXCLUDE the expiration tick: exactly 5 ticks (at 0.4/0.8/1.2/1.6/2.0 s after activation), 15 max, and no damage once the fade begins. Still subject to his playtest.
1× watch items: (1) the 540 ms invocation is one held pose, so check it doesn't look frozen; (2) in crowds her pose is hidden, so the floor marker must carry the warning (grayscale/reduced modes too).

## v2 invocation reach (approved by Ervin Jan 1 2027)

This section supersedes the four-column layout and the held single-frame invocation above. Previous sheet and contract: `_superseded_priestess_cast_v1/` (previous sheet SHA-256 `867484378a381293cfdc858db8d669f16f88323f37897ea2ba1addc700e6fb69`).

Runtime file: `royal_priestess_cast.png`, **320×192** transparent RGBA atlas, fifteen 64×64 cells. Rows remain South, East, North; West mirrors East. Anchor (32,63), nearest-neighbor, no trimming, binary alpha, existing palette only.

| Column | Frame | Timing |
|---|---|---|
| 0 | Gather | 160 ms |
| 1 | Invocation A | First 270 ms of the 540 ms invocation |
| 2 | Invocation B | Last 270 ms of the 540 ms invocation |
| 3 | Release | 100 ms |
| 4 | Recovery | 300 ms |

Columns 0, 1, 3 and 4 are pixel-identical to previous columns 0, 1, 2 and 3; release moves to column 3 and recovery to column 4. In invocation B, the whole staff (shaft and exact 9×9 sun-ring cluster) and the gripping hand rise 1 px. The free hand lifts 1 px and its upper fingers spread 1 px outward. Wrist joints are repaired; the head, veil, face, torso, robe and boots remain unchanged.

**Single visual switch:** show invocation A at the start of the invocation, switch once to invocation B at the **270 ms** midpoint, and hold B until release. Do not alternate. A = [0, 270) ms, B = [270, 540) ms. Round the 270 ms switch to the nearest simulation tick, like the Commander's `sweepWindupFrameMs`; at 60 Hz this is tick 16 (about 266.7 ms), so A shows on ticks 0–15 and B from tick 16 until release. This is visual only: the authoritative simulation state still drives the phase. Invocation remains 540 ms, warning remains 700 ms and the full cast remains 1100 ms; damage, timing and the floor zone are unchanged.

**Effect anchors (local zero-based cell coordinates):** follow the currently displayed invocation frame. West mirrors x to 63−x. Other effect anchors remain as listed above.

| Facing | Invocation A ring | Invocation B ring |
|---|---|---|
| S | (17,12) | (17,11) |
| E | (49,12) | (49,11) |
| N | (47,12) | (47,11) |
| W | (14,12) | (14,11) |

New SHA-256: `c64f15d01f96931f1c16da43a471078f27902859a5b7b42ed19b60932cf8b16a`.
