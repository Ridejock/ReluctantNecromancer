# The Reluctant Necromancer — Shieldbearer idle sprite contract

**Status:** Approved by Ervin for integration (Jan 1, 2027 1:30 PM); pending Coder's 1x readability check. The kite shield concept is approved; this revision incorporates the requested Undead faction damage and posture changes. No combat or collision changes.

## Runtime assets

| File | Dimensions | Layout | Opaque height |
|---|---|---|---|
| `crown_shieldbearer_idle.png` | 144 × 48 | South, East, North | 38 px |
| `undead_shieldbearer_idle.png` | 144 × 48 | South, East, North | 36 px |

- 48 × 48 cells with no spacing, left to right S/E/N; West is whole-cell mirroring of East. Fixed ground anchor (24,47), zero-based, matching infantry. East's boot contact spans x17–30, centered around the 23.5 mirror axis. Use the explicit anchor, never an inferred lowest opaque point or cropped bounding box.
- Transparent PNG, binary alpha, nearest-neighbor sampling, no mipmaps, no baked shadow, aura, or ground. No new colors: opaque colors are strictly subsets of the respective approved infantry idle palettes.
- Crown: heavier shoulders, same infantry helmet family, intact red kite shield and gold crown motif, neutral steel rim, purposeful stance.
- Undead: same recognizable equipment and role; lower head/body, faded brown-red shield face, chipped outer edge, scored/partly lost crown motif, neutral worn rim, grey-green face. Pale-green eye glints only: two South, one East, none North. Entire shield still recognizable as a kite shield.
- Shield stays on one arm in the authored facings; mirrored West follows the existing sprite convention.

## Native validation

All six cells contain one 4-connected opaque silhouette, binary alpha, no stray pixels, no new palette colors, and planted boots on row 47. Crown minimum opaque y=10; Undead y=12. Per-cell x bounds (inclusive): Crown S 9–38, E 15–36, N 10–38; Undead S 9–38, E 16–40, N 10–37. No artwork touches side edges. The Crown rim and Undead chipped rim remain neutral steel; the Undead chip has an intentional inset outline. Shield tips stop above the boot row. The preview is a local composite on the approved slate base #5B6265, not an engine capture.

## Acceptance at 1×

1. Confirm recognizable tank/anchor role against infantry and archers at gameplay scale on actual terrain.
2. Crown and Undead must be separable by shape, posture, equipment wear and ally marker, not hue or one eye pixel alone. Check in mixed crowds, grayscale and reduced-effects mode. Ensure the intact rim and damaged shield distinguish both even on slate and behind headstones.
3. Confirm West mirror and stop/turn do not hop. Verify shield and sword are entirely inside each cell.
4. No shield-size-driven changes to collision, range, damage, health, attack timing, navigation, or block rules.

## Next animation pass (proposed)

- Walk: three authored directions × four frames, retaining the locked helmet/torso and shield attachment. Crown advances with a steady shield-first march; Undead shambles with a shorter dragging step and small shield sag. Distance-driven frames as with infantry. Use Coder's actual movement speed; the M2 brief proposes 85 px/s, so 7.5 px per frame would yield ~11.3 fps. Tune after real-scale capture.
- Melee: three poses per direction, shield stays in place as support while the sword attacks. Crown controlled, Undead labored. Align strike to the current damage event. Preserve first-hit behavior and existing interval; M2 proposes 1.15 s, subject to Coder confirmation. No new active block, shield bash, or mechanical delay.
- Lifecycle: readable Crown fallen body and attached shield, non-raisable Undead defeat, and two orientation-consistent rise poses with no ground hop. Reuse infantry lifecycle timing and fixed anchor rules, with separate eligibility FX.

## Provenance / disclosure

Original AI-generated paired shieldbearer concept created by Dot during the jam, guided by approved original infantry art and Director's shield silhouette/faction brief. Native packing and targeted palette, posture, chipped geometry, rim and heraldry corrections done with Node.js and ImageMagick at pixel resolution. No third-party assets. Record in the jam art and AI disclosure logs.
