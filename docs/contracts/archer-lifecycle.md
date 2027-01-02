# The Reluctant Necromancer — Archer lifecycle

**Status:** Approved by Ervin via the Game Art Director on 2027-01-01 and integrated. Completes the planned core archer sprite set; no gameplay changes.

| Runtime file | Dimensions | Cells left to right |
|---|---|---|
| `crown_archer_death.png` | 96 × 48 | 0 cosmetic buckling fall, 1 persistent eligible Crown corpse |
| `undead_archer_death.png` | 48 × 48 | 0 transient non-eligible defeated Undead |
| `undead_archer_raise.png` | 96 × 48 | 0 low revival, 1 supporting-knee rise |

48 × 48 cells, transparent RGBA PNG, binary alpha, nearest-neighbor, no spacing, trimming, shadows, baked effects or gore. Single canonical head-left/boots-right prone orientation across all initial facings; rise progresses from left toward standing center. Original red cap/tan band, quiver and wooden bow distinguish the archer role even in a crowd. Defeated Undead has torn faded cloth, gray-green skin and dull eyes; each rise pose restores one pale-green eye glint. The bow remains in contact with the hand/body.

## Ground alignment

Same lifecycle-only fixed zero-based anchor (24,39) as infantry and shieldbearers. Normal standing anchor stays (24,47). Both prone bodies have matching 38 × 18 opaque bounds, x5–42, y30–47. Fall ends on row 39. Low revival reaches row 42 while still partly lying down. The kneeling boot was extended to row 39 so the final rise and actual standing pose use the same ground line. The bow/hand may also touch that row but are not the ground anchor. Do not infer placement from bounds. At activation switch to the real approved directional idle/walk with the same world position and normal anchor. The preview raises the actual South standing idle 8 px solely to demonstrate anchor alignment; the idle file is unchanged.

## Existing lifecycle contract — no new gameplay rules

- Authoritative Crown defeat creates an eligible corpse immediately; optional ~100 ms fall is render-only. If raised before fall ends, cancel fall and start the low revival on the authoritative Raise event. If cosmetic fall unavailable, use persistent corpse immediately.
- Draw defeated Undead only for existing death FX lifetime, never as eligible corpse. Peaceful release remains the existing separate effect.
- Existing 400 ms rise: low (0–179 ms), kneel (180–399 ms), then real directional idle/walk as the existing authoritative activation state takes over. No timing, targeting, resource, movement, collision, damage, invulnerability, or corpse eligibility change.
- Keep separate rune, ally marker, death and release effects. No duplicate corpse and rising ally at same position. Preview corpse/idle hold is illustrative 650 ms and not a gameplay duration.

## QA and review

All five runtime cells pass exact approved family idle palette subsets, binary alpha, one 4-connected opaque silhouette, no stray pixels and cell bounds. Both corpses match footprint. Crown fall retains intentional negative space inside the carried bow/arm; tiny internal corpse seams closed with the existing outline color. The Undead low bow grip was recolored to the locked green skin ramp, and the kneel has one eye glint and a planted boot on row 39. Defeat has no green glints. Coder should verify the recognizable bow/quiver and distinct corpses at 1× on actual slate, normal/grayscale/reduced effects, rapid Raise during cosmetic fall, no hop at final activation, and smooth progression of the head at real speed. Local preview is not an engine capture.

## Provenance

Original ImageGen archer lifecycle concept by Dot, using the team's approved original archer sprites and shieldbearer lifecycle pose reference. Cropping, palette-restricted native pixel mapping, targeted hand/eye/boot refinements, matching corpse footprint and QA performed with Node.js and ImageMagick. No third-party art. Record in jam art/AI disclosure logs.

## Director review and approved correction (Jan 1, 2027, approved by Ervin)
- Verified: approved idle palette subsets (Undead cells use Undead-only colours; no cap emblem), binary alpha, one 4-connected shape per cell, corpses x5–42/y30–47, fall and kneel to row 39, one #B8D18B glint per rise pose and none on defeat.
- Kneel correction: the candidate kneel sat at mean x ≈17.9 against the idle's ≈22.5 (about a 6 px lurch from the low pose, then a 4.6 px slide into idle). The kneel cell is shifted 5 px right, pixel-identical otherwise: bbox x11–34/y10–39, mean x ≈22.9 (low ≈24.0). The low cell, palettes, anchors and timings are unchanged.

## Standard lifecycle acceptance check (from now on)
Low, kneel and standing idle must line up horizontally (mean opaque x within about 1 px at native scale), in addition to no vertical hop and no head flip. Measured in engine at real speed.
