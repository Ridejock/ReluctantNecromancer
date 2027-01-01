# The Reluctant Necromancer — infantry sprite contract

**Approval:** Game Director approved the paired infantry visual design. Idle sheets below retain the approved geometry with the targeted Crown tabard and Undead eye-glint readability correction. The revised palette and eye pass was approved and locked by Ervin on 2027-01-01. Animation proposals remain subject to gameplay-scale review. No combat tuning changes are requested.

## Visual identity

- Crown Infantry: ordinary royal foot soldier, open-face steel helmet, muted red-burgundy tabard with gold crown insignia, light shoulder armour, brown boots, simple sword held ready, upright posture. No shield—reserve that silhouette for the Shieldbearer.
- Undead Infantry: the same soldier, visibly reanimated; cooler grey-green skin, hollow eyes with one small pale-green glint per visible eye, slack expression, dented helmet, torn faded tabard, slumped posture, dangling free hand and lowered sword. Weak, expendable but sympathetic; no graphic gore. The sword preserves his melee role.
- Readable visual hierarchy: 38 px tall Crown Infantry, 36 px tall Undead Infantry, matching the protagonist's 36 px scale; silhouettes and faction colours are deliberate. No collision, range, HP, damage or speed changes follow from these art proportions.

## Delivered assets

| Runtime file | Dimensions | Layout | Opaque art height |
|---|---|---|---|
| `crown_infantry_idle.png` | 144 × 48 | South, East, North | 38 px |
| `undead_infantry_idle.png` | 144 × 48 | South, East, North | 36 px |

Both use three 48 × 48 cells, left to right S/E/N, West produced by mirroring the entire East cell. Foot anchor (24,47), zero-based, nearest-neighbour, binary alpha, transparent PNG, no mipmaps or baked ground/shadow/FX. On East the main boot contact is centered on the mirror axis (23.5); the Undead blade tips reach the bottom row in all three authored facings but are not foot anchors. Never derive ground placement from the lowest opaque pixel or trimmed bounds: use the explicit fixed cell anchor (24,47). Retain the game's existing facing and aiming rules, stop with the last facing. Avoid changing sprite origin when animating.

The current `infantry_idle_candidate.png` is a paired review atlas (Crown top / Undead bottom), and `infantry_scale_preview.png` shows protagonist, Crown, Undead at 6× native pixels on the placeholder floor. Neither is required in the runtime.

Validation: S/E/N for both families match the updated paired atlas pixel-for-pixel. All six frames retain identical alpha masks to the approved geometry, one connected silhouette, the intended art height, and boots meeting row 47. Crown: 147 pixels recolored within the tabard above/below the belt; new #A4514A mid-tone gives visibly red cloth, with #834C48 used for cloth shadow. No boot, helmet, weapon, skin, or outline changes. Undead: exactly two additional #B8D18B eye-glint pixels, in South and East, yielding two glints in South, one in East (and mirrored West), none in North.

## Locked infantry palette for follow-up animation

23 opaque colours across the pair, plus transparent. Crown uses 19 of these colours; its steel must remain neutral rather than green. Undead uses 21, with the cooler greens restricted to its skin/decayed gear. The protagonist's own 14-colour palette remains unchanged.

| Swatch group | Hex colours |
|---|---|
| Outline and shared browns | #1C0F0F, #291615, #3B221F, #4C3029, #63392B, #795846 |
| Crown cloth | #5B3432, #834C48, #A4514A (Crown-only red mid-tone), #A46A5A |
| Steel | #5B5450, #817671, #A3948B, #C8BDB0 |
| Gold insignia/hilt | #9C754A, #C3A06C |
| Warm skin/shading | #9D6A51, #CA9172, #E1B194 |
| Undead skin/decay | #5F6653, #858D77, #AAB19A, #B8D18B (visible eye glints only) |

## Animation production plan (proposed, no rules changes)

1. Walk: 4 frames per authored direction, shared canonical head and torso; Crown has purposeful marching steps, Undead has a less coordinated shuffle with sagging weapon hand. Both presently move at 105 px/s by gameplay design. Start with distance-driven cadence of 7.5 actual pixels per frame (14 fps at baseline speed) and tune in engine if necessary. Do not make Undead slower solely for its animation.
2. Melee: 3 poses per direction (wind-up, strike, recovery), readable blade silhouette; the Crown swing is controlled, the Undead swing awkward. Release/impact aligns with the existing attack event, never adds unapproved delay or changes damage/range.
3. Death and corpse: fallen Crown Infantry visually identifiable as a Crown soldier's remains, single reusable lying corpse sprite if readable. Undead death has no recruitable Crown corpse; follow existing gameplay eligibility. No gore. Hand the corpse reference to Coder for eligibility effects.
4. Raise: if practical, one or two simple rise poses transitioning from eligible remains to standing Undead Infantry; independent raise rune/particles from Coder. Use the existing rise timing; do not extend it without Director approval. Prioritize role and faction readability over elaborate animation.

**Provenance:** Original AI-generated paired infantry visual reference created by Dot, ChatGPT ("Sol"), Ervin's AI lead designer, using ChatGPT image generation (ImageGen) after the jam began, referencing the approved custom necromancer idle art for style. Technical packing, palette restriction, alpha threshold, and exact production-cell splitting via ImageMagick; candidate-to-production pixel comparison and validation performed locally. The targeted post-review tabard recolor and two eye glints were added by Dot via ImageMagick at native pixel resolution. No third-party assets. Record in jam art and AI disclosure logs.
