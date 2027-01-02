# The Reluctant Necromancer — Shieldbearer lifecycle

**Status:** Native candidates for Director approval, then Coder in-engine confirmation. No gameplay changes.

| File | Dimensions | Cells, left to right |
|---|---|---|
| `crown_shieldbearer_death.png` | 96 × 48 | 0 fall, 1 persistent eligible Crown corpse |
| `undead_shieldbearer_death.png` | 48 × 48 | 0 transient non-eligible defeated ally |
| `undead_shieldbearer_raise.png` | 96 × 48 | 0 low rising pose, 1 supporting-knee pose |

48 × 48 cells, binary transparent RGBA, nearest-neighbor, no trimming or baked FX. One canonical head-left/boots-right prone orientation and one rise sequence for all starting facings, as with the already-integrated infantry lifecycle. Red shield/crown motif on living remains; darker chipped shield and dull eyes on defeated Undead. Pale green eye accents return only while rising.

**Lifecycle anchor (24,39)**, zero-based, identical to infantry. Normal directional standing anchor stays (24,47). The Crown corpse and defeated Undead have matching 40 × 17 bounds x4–43/y31–47. The fall and kneel reach row 39; the low revival reaches row 42 as the body is still partly on the ground. The head progresses gradually from the left toward standing center, not a reversal of orientation. Kneeling and supporting boot contact are on row 39. At activation switch to actual approved directional idle/walk with unchanged entity world position and normal standing anchor. Never infer ground placement from lowest opaque pixel. Review animation shifts existing South idle up 8 px solely to show anchor alignment; runtime idle untouched.

## Existing lifecycle timing and rules (unchanged)

- Crown defeat creates its eligible corpse immediately at authoritative defeat. Optional 100 ms fall is cosmetic only. If Raise consumes corpse early, cancel the fall and go directly to revival; without cosmetic fall, simply show corpse cell. Use existing corpse eligibility and targeting marker.
- Undead defeat uses transient cell only for the existing death FX lifetime. Not a new raisable corpse. Peaceful release stays separate.
- At existing authoritative Raise event, consume corpse/spawn ally as already implemented. During existing 400 ms rise, low = 0–179 ms, kneel = 180–399 ms, then existing approved directional idle/walk at activation. No new resource, collision, range, cooldown, invulnerability, targeting, army size, or attack rules. Avoid duplicate corpses and allies at same world position.
- Keep all existing rune, particle, death and release FX separate. Preview includes illustrative pauses of 650 ms corpse and idle, not gameplay timings.

## QA and handoff

All five native cells strictly use approved respective shieldbearer idle palette subsets, binary alpha, one 4-connected opaque shape each, no isolated fragments. Both corpses have matching footprint. Defeat has no green eye glint; both rise frames have glints. No gore. Fixed lifecycle anchor and kneel ground line validated locally; Coder must check real-speed transitions, including the modest horizontal head movement from corpse to low to kneel to upright, no upward hop on activation, mixed corpse-role readability and reduced effects. Prototype on slate preview is not an engine capture.

## Provenance

Original ImageGen shieldbearer lifecycle concept by Dot using the approved original shieldbearer and infantry references during the jam. Native pose cropping, palette restriction, eye accents, common footprint, ground alignment and QA via deterministic Node.js/ImageMagick technical assembly. No third-party art. Record in jam disclosure/art logs.

## Director review (Jan 1, 2027) — approved by Ervin for integration
- All three sheets verified: approved idle palettes only, binary alpha, one 4-connected shape per cell, no glint on defeat cells, glints on both rise frames (2 / 1 px #B8D18B).
- Crown fall x9–38/y10–39 (centre x≈24.7); both corpses x4–43/y31–47; low pose to row 42; kneel contacts on row 39.
- Watch item: the kneel's mass sits left of centre (mean x≈17 vs idle ≈24), so the body slides about 7 px right on activation (infantry kneel: under 1 px). Keep it if it reads as standing up in motion at real speed. If it snaps, the fix is to pull in the trailing boot and shift the kneel about 5 px right, keeping knee contact on row 39.
- Minor: the defeated Undead reads as a helmet-and-shield heap; it's transient, so check it only in the crowd capture.

## Revision v2 (Jan 1, 2027, approved by Ervin)
The engine capture showed the v1 kneel popping +6.09 px sideways into idle. In v2 the kneel cell (cell 1) is shifted 6 px right, pixel-identical otherwise: no redraw, palette or timing change. Kneel bbox x8–35/y10–39, mean x ≈23.2 (low ≈23.7, idle ≈24.4). Knee/boot contact is still row 39. The low cell is unchanged. v1 is kept in _superseded_shield_raise_v1/.

## Standard lifecycle acceptance check (from now on)
Low, kneel and standing idle must line up horizontally (mean opaque x within about 1 px at native scale), in addition to no vertical hop and no head flip.
