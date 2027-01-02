# Infantry sprites

This pass replaces the Crown and Undead infantry placeholders with the locked idle, walk, and melee sheets, the archer placeholders with the locked idle and walk sheets, and the shieldbearer placeholders with the locked idle, walk, and melee sheets. The simulation stays untouched: facing, rise presentation and draw order read snapshots and never write unit, hash or campaign state.

Authoritative art rules are in `docs/infantry-sprite-contract.md`, `docs/archer-sprite-contract.md`, `docs/contracts/shieldbearer-sprite.md`, `docs/contracts/shieldbearer-walk.md`, `docs/contracts/shieldbearer-attack.md`, `docs/contracts/shieldbearer-lifecycle.md` and `docs/contracts/archer-lifecycle.md` and `docs/contracts/royal-commander-sprite.md` and `docs/contracts/royal-priestess-sprite.md` and `docs/contracts/boss-walk.md`. Tuning lives in `data/unit_sprites.json`. Unknown fields, missing fields, bad values, unresolved unit ids and missing sprite files fail at load with a path. Sprite paths must be relative and stay inside the asset root.

## Assets

| File | Layout | Art height |
|---|---|---|
| `assets/sprites/crown_infantry_idle.png` | 144×48, South / East / North | 38 px |
| `assets/sprites/undead_infantry_idle.png` | 144×48, South / East / North | 36 px |
| `assets/sprites/crown_infantry_walk.png` | 192×144, 4 columns × South / East / North | 38 px contact, 39 px passing |
| `assets/sprites/undead_infantry_walk.png` | 192×144, 4 columns × South / East / North | 36 px contact, 37 px passing |
| `assets/sprites/crown_infantry_attack.png` | 144×144, wind-up / strike / recovery × South / East / North | 38 px |
| `assets/sprites/undead_infantry_attack.png` | 144×144, wind-up / strike / recovery × South / East / North | 36 px |
| `assets/sprites/crown_archer_idle.png` | 144×48, South / East / North | 37 px |
| `assets/sprites/undead_archer_idle.png` | 144×48, South / East / North | 35 px |
| `assets/sprites/crown_archer_walk.png` | 192×144, 4 columns × South / East / North | 37 px contact, 38 px passing |
| `assets/sprites/undead_archer_walk.png` | 192×144, 4 columns × South / East / North | 35 px contact, 36 px passing |
| `assets/sprites/crown_archer_attack.png` | 192×144, nock / full draw / release / recovery × South / East / North | 37 px |
| `assets/sprites/undead_archer_attack.png` | 192×144, nock / full draw / release / recovery × South / East / North | 35 px |
| `assets/sprites/crown_shieldbearer_idle.png` | 144×48, South / East / North | 38 px |
| `assets/sprites/undead_shieldbearer_idle.png` | 144×48, South / East / North | 36 px |
| `assets/sprites/crown_shieldbearer_walk.png` | 192×144, 4 columns × South / East / North | 38 px contact, 39 px passing |
| `assets/sprites/undead_shieldbearer_walk.png` | 192×144, 4 columns × South / East / North | 36 px contact, 37 px passing |
| `assets/sprites/crown_shieldbearer_attack.png` | 144×144, wind-up / strike / recovery × South / East / North | 38 px |
| `assets/sprites/undead_shieldbearer_attack.png` | 144×144, wind-up / strike / recovery × South / East / North | 36 px |
| `assets/sprites/crown_shieldbearer_death.png` | 96×48, fall then eligible corpse | 40×17 footprint |
| `assets/sprites/undead_shieldbearer_death.png` | 48×48, transient defeat | 40×17 footprint |
| `assets/sprites/undead_shieldbearer_raise.png` | 96×48, low then kneel | lifecycle anchor `(24, 39)` |
| `assets/sprites/crown_archer_death.png` | 96×48, fall then eligible corpse | 38×18 footprint |
| `assets/sprites/undead_archer_death.png` | 48×48, transient defeat | 38×18 footprint |
| `assets/sprites/undead_archer_raise.png` | 96×48, low then kneel | lifecycle anchor `(24, 39)` |
| `assets/sprites/royal_commander_idle.png` | 192×64, three 64×64 cells: South / East / North | 58 px |
| `assets/sprites/royal_priestess_idle.png` | 192×64, three 64×64 cells: South / East / North | 48 px |
| `assets/sprites/royal_commander_walk.png` | 256×192, four 64×64 cells × South / East / North | 58 px contact, 59 px passing |
| `assets/sprites/royal_priestess_walk.png` | 256×192, four 64×64 cells × South / East / North | 48 px contact, 49 px passing |

West is the East cell drawn with Emerald `FlipX`, which mirrors the whole cell (`x = cellWidth - 1 - x`). Textures load with nearest-neighbor filtering and no mipmaps. `scale` is **1**.

Standard troops are placed by the default cell anchor `(24, 47)` at the sim feet. The Royal Commander and Royal Priestess use 64×64 cells and anchor `(32, 63)`. Placement never uses the lowest opaque pixel or trimmed bounds: Undead blade tips reach row 47 and are not foot anchors. Crown cloth stays red; Undead skin stays grey-green.

## Per-unit and per-sheet geometry

Top-level `cellWidth`, `cellHeight`, `anchorX` and `anchorY` are the defaults. Death and raise sheets default to `lifecycleAnchorX` and `lifecycleAnchorY`. A unit may set any of `cellWidth`, `cellHeight`, `anchorX` and `anchorY` to override those values for all of its sheets. Its optional `sheetGeometry` object can override the same fields for an individual `idle`, `walk`, `attack`, `death` or `raise` sheet. The loader validates each sheet against its resolved cell size, and the renderer uses that geometry for cropping and placement. These values affect presentation only; hitboxes, reach, speed, health and damage come from the simulation catalog.

## Royal Commander

The Royal Commander idle art is approved by Ervin. No Royal Commander gameplay unit exists yet, so its sprite entry is marked `previewOnly: true`. This allows that sprite to load before a matching unit exists in `data/units.json`; other unresolved unit references still fail. Once `royal_commander` is added to the catalog, the same sprite entry is used, provided the unit has one of the supported sprite roles. The normal game does not spawn a Commander.

He uses the approved walk sheet described below. Attacking uses the existing fallback for missing animations: the Idle sprite for the current facing. He cannot be raised, and there is no Undead variant or raise art. Death art has not been supplied.

`--stage commander` is a capture preview, stationary unless a walk scene is selected. Its in-memory Commander borrows Crown infantry stats but cannot be raised. Add `--life lineup`, `--life behind`, `--life front` or `--life dense` to change the default mixed-army crowd, and `--facing s|e|n|w` for direction (South by default).

```
ReluctantNecromancer --stage commander --shot commander-crowd.png
ReluctantNecromancer --stage commander --life lineup --facing w --shot commander-west.png
ReluctantNecromancer --stage commander --life priestess-lineup --facing w --shot priestess-west.png
```

### Royal Commander sweep

`assets/sprites/royal_commander_sweep.png` is 320x192: rows South, East, North and columns brace, wind-up A, wind-up B, sweep, recovery, in 64x64 cells with anchor (32, 63). West mirrors East. The optional `sweep` field on a sprite entry names this sheet; unless `sheetGeometry.sweep` overrides it, the sweep sheet uses those 64 px cells. The loader requires exactly five columns and three rows.

The sweep sheet is presentation only. Columns are brace, wind-up A, wind-up B, sweep and recovery, chosen from the unit's simulation sweep phase; the facing is the locked sweep direction. During the 470 ms wind-up, A shows first and switches once to B after 235 ms (sweepWindupFrameMs), rounded to the nearest simulation tick. At 60 Hz that is wind-up tick 14: A for ticks 0-13 and B for ticks 14-27, until the strike. No sprite timer deals damage.

`data/units.json` has a top-level `attackTypes` object. `royal_sweep` is dormant: no shipping unit names an `attackType`. A Crown enemy may opt in with `"attackType": "royal_sweep"`. Unknown attack types, unknown fields and out-of-range values fail at load.

Initial playtest values: radius 54 px, 180 degree frontal sector locked when the brace starts, 18 damage to each opposing unit whose center is inside the sector, once per swing, no Crown friendly fire, and 7 px knockback on surviving undead. The knockback moves in 0.5 px steps and stops before leaving the arena or moving deeper into another unit. Brace, wind-up, sweep and recovery last 11, 28, 7 and 42 ticks (180, 470, 120 and 700 ms).

The amber/ivory telegraph is drawn during brace and wind-up from the same sector the strike tests. The brace uses the initial intensity. The first wind-up tick starts from a clearly visible floor (outline opacity 0.75, fill 0.15), and the fill and outline brighten with a quadratic ease-in curve to full intensity (1.0 and 0.30) on the last tick before the strike, keeping the same footprint. During the sweep an arc crosses that sector. Reduced effects lower the telegraph and arc opacity but keep the outline.

Capture preview: `--stage commander --life commander-sweep --facing s|e|n|w` places one undead target in the requested direction. `--life commander-sweep-crowd` places a mixed crowd. Both give the preview Commander the dormant sweep only for that capture.

### Royal Priestess cast

`assets/sprites/royal_priestess_cast.png` is 320x192: rows South, East, North and columns gather, invocation A, invocation B, release, recovery, in 64x64 cells with anchor (32, 63). West mirrors East. The optional `groundCast` field on a sprite entry names this sheet. The drawn column follows the unit's simulation cast phase. During the 540 ms invocation, A shows first and switches once to B after 270 ms (`castInvocationFrameMs`), rounded to the nearest simulation tick. At 60 Hz that is invocation tick 16: A for ticks 0-15 and B for ticks 16-31, until release. The staff ring anchor follows the displayed frame. `castInvocationFrameMs` must be a positive integer.

`data/units.json` defines dormant `attackTypes.sanctified_ground`. No shipping unit uses it. A Crown enemy may opt in with `"attackType": "sanctified_ground"`. The ground point locks on the target's position when the cast starts. Gather, invocation, release and recovery last 10, 32, 6 and 18 ticks (160, 540, 100 and 300 ms). The zone activates on entry to release, has radius 48 px and lasts 144 ticks (2.4 s). It deals 3 damage to each raised Undead whose center is inside it at zone ages 24, 48, 72, 96 and 120 ticks, and never at expiry. One zone per caster at a time. Death before release cancels the pending zone; a zone already active keeps its own lifetime. Crown units and the necromancer are never damaged by it.

The floor marker is ivory and gold. During gather and invocation it is a thin circle with four radial sun marks and a broken inner ring. While active it is a double ring with inward ticks, and it fades over the last 24 ticks. Reduced effects lower its opacity but keep the outlines. On release a small gold light appears at the staff ring anchor.

Capture preview: `--stage commander --life priestess-cast --facing s|e|n|w`, or `--life priestess-cast-crowd`.

## Royal Priestess

The revised Royal Priestess idle art is approved by Ervin. Like the Commander, she is `previewOnly: true`: there is no Priestess gameplay unit, Undead variant or raise art. Her 64×64 cells and anchor `(32, 63)` use the same per-unit geometry. Her body is 42 px tall, and her raised staff makes the full artwork 48 px tall.

Use the same capture stage with `--life priestess-crowd`, `priestess-dense`, `priestess-lineup`, `priestess-behind` or `priestess-front`, and `--facing s|e|n|w`. The in-memory preview borrows Crown infantry stats and cannot be raised.

## Royal Commander and Royal Priestess walks

Ervin approved both boss walk sheets on 2027-01-01. Each is 256×192: four frames (contact, passing, contact, passing) × South / East / North, with 64×64 cells and anchor (32, 63). West mirrors the whole East cell. Both entries remain `previewOnly: true`; the normal game spawns neither boss. See `docs/contracts/boss-walk.md`.

An optional positive per-unit `walkPixelsPerFrame` overrides the atlas default in the same distance-driven animation used by troops. Troops keep the global 7.5 px per frame. An optional per-unit `note` is documentation text and does not affect rendering.

No boss movement speeds are specified yet. The preview uses a documented stand-in speed of 105 px/s, taken from Crown infantry:

| Boss | Proposed preview time per frame | `walkPixelsPerFrame` |
|---|---|---|
| Royal Commander | 120 ms | 105 × 0.120 = 12.6 |
| Royal Priestess | 80 ms | 105 × 0.080 = 8.4 |

These distances are preview tuning only. Retune them to the real boss speeds once the bosses become gameplay units. At 60 Hz, frame changes occur on the nearest following simulation tick.

```
ReluctantNecromancer --stage commander --life commander-walk --facing s --hide-hud --hold --capture commander-walk --capture-fps 60 --frames 64
ReluctantNecromancer --stage commander --life priestess-walk --facing e --hide-hud --hold --capture priestess-walk --capture-fps 60 --frames 64
ReluctantNecromancer --stage commander --life commander-stop-turn --facing s --hide-hud --hold --capture commander-stop-turn --capture-fps 60 --frames 98
ReluctantNecromancer --stage commander --life priestess-stop-turn --facing s --hide-hud --hold --capture priestess-stop-turn --capture-fps 60 --frames 98
```

The walk previews move one preview character in a straight line at the stand-in speed. The stop-turn previews repeat a 24-tick cycle for each direction: 8 ticks walking, then stop, and turn in place while idle before walking in the next direction. Stopping shows the exact idle for the current facing; the drawn anchor stays fixed. The passing frames contain the one-pixel upward bob.

## Facing and animation

The protagonist still uses the instant rule: any nonzero horizontal component faces East/West; otherwise North/South. Infantry use the same shared helpers with data-driven hysteresis so crowd separation does not flicker facing:

- `facingHold` keeps a new facing for a short time.
- `facingMinSpeed` and `facingMinDistance` ignore slow separation pushes.
- `facingAxisRatio` requires `|dx| > ratio * |dy|` before switching to East/West.
- `facingConfirmTicks` requires a candidate facing to persist before it replaces the current one.
- `combatAxisBandLow` and `combatAxisBandHigh` bound the diagonal hysteresis band used by combat facing (optional; defaults 0.45 and 0.8, the shipped data uses 0.37 and 0.8).

Movement facing uses that smoothing. `facingAxisRatio` (0.55) stays the nominal boundary for movement facing.

Combat facing (wind-up, strike, recovery and the gaps between swings) adds a hysteresis band around the diagonal, `combatAxisBandLow` to `combatAxisBandHigh` (0.37 to 0.8). A combat facing is valid when it is the facing the 0.55 rule requires for the current target, or when the target's axis ratio `|dx| / |dy|` lies inside the band and the held facing still points toward the target on its own axis (East needs `dx > 0`, West `dx < 0`, South `dy > 0`, North `dy < 0`). While the current facing is valid, the unit keeps it.

- Strike: every strike frame faces the current target, but only turns when the held facing is not valid under the band. A strike that starts without a wind-up aims the same way.
- Wind-up: at wind-up start the unit aims at the target unless the held facing is already valid, or it still points toward the target, or the turn would undo a facing change from fewer than 10 ticks earlier. During wind-up, a facing that is not valid is corrected after `combatFacingConfirmTicks`, or after 8 ticks when the held facing still points toward the target. Units without a melee attack sheet, including archers, aim at wind-up start as before.
- Recovery and between swings: a facing that is not valid is corrected after `combatFacingConfirmTicks`, unless that turn would undo a facing change from fewer than 10 ticks earlier.
- A one-tick drop out of Attack or Wind-up (Seek/Regroup retarget flicker) keeps the combat facing.
- When combat facing ends, the unit keeps that facing and movement must pass the normal hold and confirm before turning. Facing is kept when stopped. The player keeps instant input facing.

Melee attack art is optional per unit in `unit_sprites.json`. A unit with no `attack` entry keeps idle and walk. Crown uses wind-up 90 ms, strike 80 ms, recovery 120 ms. Undead uses 260 / 140 / 220 ms. The first hit enters strike on the sim damage tick, then recovery. Later hits start wind-up when the remaining cooldown is within the wind-up duration and the target is valid and in range. Strike begins on the damage tick. An invulnerable target holds the wind-up pose until the hit lands. Leaving range, losing the target, death, or raise cuts the attack pose immediately. West mirrors the East row. The foot anchor stays `(24, 47)`.

Archers use the same walk cadence as infantry: one frame every 7.5 px of actual movement, last-facing idle when stopped, West mirrored from East, anchor `(24, 47)`. During wind-up and fire they keep the idle pose and face the target. `attack` stays optional so a later bow-draw atlas can map onto the existing 0.28 s wind-up. The Undead South bow tip reaches row 47, so archers are placed by the foot anchor.

Shieldbearer sprites are optional per unit in `unit_sprites.json`. Walks use the same cadence as infantry and archers: one frame every 7.5 px of actual movement, about 11.3 fps at the 85 px/s shieldbearer speed. On stop they return to the approved idle and keep facing. Melee uses the infantry rules: Crown 90 / 80 / 120 ms, Undead 260 / 140 / 220 ms. The first hit enters strike on the damage tick. Repeat swings start wind-up from the remaining cooldown. An invulnerable target holds wind-up. Losing the target cuts to walk or idle immediately. Death and raise take precedence. The 1.15 s attack interval is 69 ticks; both visual totals fit inside it. West mirrors East. The foot anchor stays `(24, 47)`. Crown shieldbearer corpses use the death sheet: a 100 ms cosmetic fall, then the eligible corpse. Undead shieldbearer defeat is transient and never eligible. The raise shows the low pose for 0–179 ms and the kneel from 180 ms, then the directional idle. Lifecycle poses use anchor `(24, 39)` and return to `(24, 47)` at the same world position. A raise hides only the corpse it consumed.

Walk uses the same shared distance accumulator as the player. One of `walkFrames` frames advances every `walkPixelsPerFrame` (7.5) of actual movement, about 14 fps at 105 px/s for infantry, about 12.7 fps at 95 px/s for archers, and about 11.3 fps at 85 px/s for shieldbearers. Blocked or tiny jostle below `walkMinDistance` does not advance. Phase is kept across turns. Idle is shown when stopped. Walk rows are South / East / North; West is a whole-cell `FlipX` of East. The passing-frame bob is baked upward in the art; the draw origin stays on `(24, 47)`.

## Readability kept from the placeholders

- Ally ground rings, assault/recall markers, raise runes, hit sparks, death bursts and release wisps still attach to unit positions. Ally and windup ring size and color live in `unit_sprites.json`. A cool Undead foot tint keeps allies readable against the floor.
- Hit flashes use the same additive overlay as the player.
- Health bars sit `characterHeight + healthBarPad` above the feet, so Crown bars sit slightly higher than Undead bars. Bars are thinner, and `hideFullHealthBar` hides a full-health bar.
- Crown infantry corpses use the death sheet. The fall pose is cosmetic and lasts `fallMs`; the corpse is eligible immediately. Undead infantry show a transient defeat pose for `undeadDeathMs` and never become corpses. The 0.4 s infantry raise shows the low pose for 0–179 ms and the kneel from `raiseLowMs` until activation, then the directional idle. Lifecycle poses use anchor `(24, 39)`. Idle returns to `(24, 47)` at the same world position. Raise particles and the ground flash are dimmed and shrunk by `riseFxDim` while they overlap the rising unit. Presentation does not extend rise time.
- Crown archer corpses, Undead archer defeats and Undead archer raises use the archer lifecycle sheets with the same anchors and timing as infantry and shieldbearers. These replace the archer placeholder corpse marker. Ervin approved the archer lifecycle and the revised Undead Shieldbearer kneel via the Game Art Director on 2027-01-01.
- F2 draws collision circles at the feet, plus the existing ranges and targets.
- Units Y-sort by feet. The player still draws on top of the army, with the warm foot ring.

## Capture

```text
ReluctantNecromancer --stage infantry --shot infantry-battle.png
ReluctantNecromancer --stage infantrywalk --facing e --shot infantry-walk-e.png
ReluctantNecromancer --stage infantrymelee --melee first --shot infantry-melee-first.png
```

`--stage infantry` places Crown and Undead infantry in several facings, with archers and shieldbearers in the same crowd, and puts the player in the allied crowd.

```text
ReluctantNecromancer --stage shieldbearer --melee crowd --shot shieldbearer-crowd.png
ReluctantNecromancer --stage shieldbearer --facing n --shot shieldbearer-north.png
ReluctantNecromancer --stage shieldbearer --melee west --shot shieldbearer-west.png
ReluctantNecromancer --stage shieldbearerwalk --facing e --shot shieldbearer-walk-e.png
ReluctantNecromancer --stage shieldbearermelee --facing e --shot shieldbearer-melee-e.png
ReluctantNecromancer --stage shieldbearerlife --life raise --shot shieldbearer-raise.png
ReluctantNecromancer --stage shieldbearerlife --life crowd --shot shieldbearer-life-crowd.png
ReluctantNecromancer --stage archerlife --life raise --shot archer-raise.png
ReluctantNecromancer --stage archerlife --life crowd --shot archer-life-crowd.png
```

## Archer attacks

Both archer factions use optional four-column `attack` sheets in `data/unit_sprites.json`: nock, full draw, release and recovery, in South / East / North rows. West mirrors East. The 48×48 cells use foot anchor (24, 47). See `docs/contracts/archer-attack.md`.

The first two poses divide the simulation's existing wind-up in the ratio `nockMs` : `fullDrawMs` (100 : 180). Release begins on the simulation's projectile-spawn signal and lasts `releaseMs` (80), followed by `recoveryMs` (140). Movement cuts release or recovery to walking. A cancelled wind-up does not play a release. Death, raising and a new wind-up supersede the cosmetic animation. Existing archer aiming and facing rules are unchanged.

The arrow and its trail first appear at `releaseAnchors` for the facing shown at release, drawn above the shooter while they leave the bow. They then converge linearly on the unchanged simulation projectile over `arrowAlignMs` (100). The simulation still spawns arrows at the archer's feet plus `radius + 2` along the shot direction.

| Faction | Facing | Visual cell | Visual offset from feet | Simulation offset from feet | Visual minus simulation |
|---|---|---|---|---|---|
| Crown | S | (11, 37) | (-13, -10) | (0, 13) | (-13, -23), 26.42 px |
| Crown | E | (41, 30) | (17, -17) | (13, 0) | (4, -17), 17.46 px |
| Crown | N | (36, 27) | (12, -20) | (0, -13) | (12, -7), 13.89 px |
| Crown | W | (6, 30) | (-18, -17) | (-13, 0) | (-5, -17), 17.72 px |
| Undead | S | (12, 39) | (-12, -8) | (0, 13) | (-12, -21), 24.19 px |
| Undead | E | (39, 32) | (15, -15) | (13, 0) | (2, -15), 15.13 px |
| Undead | N | (35, 29) | (11, -18) | (0, -13) | (11, -5), 12.08 px |
| Undead | W | (8, 32) | (-16, -15) | (-13, 0) | (-3, -15), 15.30 px |

## Arrow projectiles

Each archer's optional `attack.arrow` in `data/unit_sprites.json` defines `sprite`, `cellWidth`, `cellHeight`, `pivotX` and `pivotY`. Both approved sheets are 128×16 px with eight 16×16 cells ordered E, NE, N, NW, W, SW, S, SE, and pivot (8, 8). Crown archers fire `assets/sprites/crown_arrow.png`; Undead archers fire `assets/sprites/undead_arrow.png`. The arrow retains its firing unit's art if that unit dies. Arrows without a recorded firing unit use the configured arrow for their faction.

The nearest of the eight cells is chosen from the actual travel vector. Screen +y is down, so north is negative y. Exact boundaries between sectors choose the next direction counterclockwise; a zero vector keeps the previous direction. Cells are drawn directly, nearest-neighbour and snapped to pixels. The existing additive trail is unchanged. Without configured arrow art, the previous line drawing remains as a fallback. See [`contracts/arrow.md`](contracts/arrow.md).

Capture at 1×:

```text
ReluctantNecromancer --stage archer --life archer-attack --facing w --hold --hide-hud --capture archer-west --capture-fps 60 --frames 34
ReluctantNecromancer --stage archer --life arrow-flight-crown --hold --hide-hud --capture arrow-flight-crown --capture-fps 60 --frames 30
ReluctantNecromancer --stage archer --life arrow-flight-undead --hold --hide-hud --capture arrow-flight-undead --capture-fps 60 --frames 30
```

## Tests

Headless tests cover signed movement facing, dead-zone diagonals, attack and windup facing toward a perpendicular target, crowd jostle flicker, instant player facing, the fixed anchor and West mirror `x = 47 - x`, `unit_sprites.json` validation including unknown fields, missing fields, bounds, unresolved unit and sprite references, absolute and parent paths, optional shieldbearer entries, Y-sort with the player on top, rise presentation that does not exceed the sim rise time, health-bar height and full-health hiding, shared player anchor math, shieldbearer walk cadence, melee timing, and lifecycle fall, defeat, raise, and corpse hiding, the placeholder fallback when a shieldbearer sprite is omitted, and sim-hash invariance with unit sprite presentation on or off.

## First Paladin

Preview-only entries. `first_paladin_idle.png` is 288x96 and `first_paladin_walk.png` is 384x288, with 96x96 cells and anchor (48, 95). The walk is distance-driven at 14.7 px/frame, tuned for a 105 px/s Crown infantry stand-in.

`assets/sprites/first_paladin_severance.png` is 480x288: rows South, East, North and columns gather, channel A, channel B, release, recovery, in 96x96 cells with anchor (48, 95). West mirrors East. The optional `severance` field names this sheet. The drawn column comes from the simulation severance phase; during channel, A shows from the channel start, switches once to B at the tick nearest `severanceChannelFrameMs` (500 ms, tick 30 of the channel at 60 Hz) and holds B until release.

`data/units.json` defines dormant `attackTypes.divine_severance`. No shipping unit uses it. A Crown enemy may opt in with `"attackType": "divine_severance"`. The ring is an 80 px circle centered on the caster and locked at cast start. Gather lasts 12 ticks and channel 60 ticks, so the warning is 72 ticks (1.2 s). Release lasts 7 ticks and recovery 27. On entry to release, each live raised Undead whose center is inside the ring becomes dormant for 120 ticks (2 s), once per target, with no damage. The cooldown is 720 ticks (12 s) from release. For 120 ticks after release no special attack (sweep, Sanctified Ground or Divine Severance) may start. The caster skips the cast when no bound Undead is alive, and death before release cancels it. Death of the caster also ends active Divine Severance stuns and clears the special-attack lock.

The warning is a thin amber/ivory ring with eight radial ray markers and a progress arc that fills and brightens with an eased curve through the warning. Dormant Undead show a broken-link glyph above them, keeping their ally ring. The optional `severanceGlyph` object sets its `scale` (1.3), `offsetY` (-58) and `outlinePx` (1 px dark outline). Reduced effects lower opacity and keep the outlines.

The optional per-unit `topClearance` (world px, First Paladin 96) is presentation only: while a live unit stands closer to the arena top than its clearance, the camera view grows upward by the shortfall and is letterboxed at the sides, so that much room stays above its ground anchor. Sprite anchors and the simulation are unchanged.

Capture preview: `--stage commander --life paladin-severance --facing s|e|n|w`, or `--life paladin-severance-crowd`.

### Boss defeats

`data/unit_sprites.json` has a top-level `bossDefeats` object, keyed by unit id, so it does not depend on a standing sprite entry. `fadeMs` is the act-transition fade. Each unit has `sprite`, `buckleMs`, `cellWidth`, `cellHeight`, `anchorX`, `anchorY` and `mirrorEast`. Unknown fields fail. Each sheet is two columns (buckle, final pose) and one row.

| Unit | Sheet | Cell | Defeat anchor | Buckle |
|---|---|---|---|---|
| royal_commander | 128x64 | 64x64 | (32,55) | 180 ms |
| royal_priestess | 128x64 | 64x64 | (32,55) | 140 ms |
| first_paladin | 192x96 | 96x96 | (48,87) | 300 ms |

The defeat anchor is 8 px above the standing anchor. The body is placed by its own anchor on the unit's unchanged world position, so the ground line stays put. The buckle shows for `buckleMs`, rounded to the nearest simulation tick (11, 8 and 18 ticks at 60 Hz), then the final pose holds. Commander and Priestess are drawn facing screen-left and mirror once if the boss was facing East at defeat; the mirror then holds. The Paladin faces South and never mirrors.

A unit opts in with `bossDefeat: true` in `units.json`. No shipping unit does. On death it leaves no corpse, so it cannot be raised, and its sweep, Sanctified Ground cast, active zone and Divine Severance stop at once. Defeating a unit with Divine Severance also ends every active Divine Severance stun immediately and clears the special-attack lock; woken Undead resume the current army command. The body is presentation only. It holds until `UnitSprites::BeginActTransition`, then fades over `fadeMs`. Nothing in the simulation waits on it, and there is no act-transition caller yet outside the capture preview.

Capture preview: `--stage commander --life boss-defeat`, `boss-defeat-priestess`, `boss-defeat-paladin` or `boss-defeat-crowd`, with `--facing s|e|n|w`. The preview gives Crown infantry stand-ins the boss ids and the defeat flag, kills them on stage tick 30, and starts the fade on stage tick 150.

