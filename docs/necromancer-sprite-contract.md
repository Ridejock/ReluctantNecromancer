# The Reluctant Necromancer — protagonist sprite contract

**Art direction:** Three-quarter top-down, whimsical dark fantasy; approved disheveled native-world nerd, dirty white T-shirt, unkempt brown hair, oversized dark glasses, worn trousers, brown shoes. The army grows; he remains himself.

## Frame and orientation contract

- Cell: 48×48 px; baseline character height: 36 px.
- Foot anchor: (24, 47), zero-based local cell coordinates. Feet meet the bottom row in idle. Walking/casting poses use this same ground anchor; do not move the sprite origin when animating.
- Source texture: transparent RGBA PNG, nearest-neighbor filtering, no mipmaps or anti-aliasing at gameplay scale.
- Source facings: South, East, North. West mirrors the entire 48×48 East source cell horizontally in the renderer. Raster mirror axis is x=23.5 (between columns 23 and 24); the logical placement anchor remains (24,47). Align lateral foot contact to the raster mirror axis to avoid a turn-induced hop.
- Eight-direction movement, four visual facings: any nonzero horizontal component uses East/West; otherwise North/South. Retain last facing when stopped. Casting faces the aiming direction using the same diagonal rule, then resumes the movement/idle facing.
- No baked ground shadow or spell effects; those remain separate from the character sprite.

## Production assets

`necromancer_idle.png`: 144×48 px, three consecutive 48×48 cells in one row, left to right: South, East, North. One idle frame per authored facing; mirrored East supplies West. Actual opaque artwork sits on the foot baseline in each cell. East's contact row spans x=22–25 (center 23.5) in both East and whole-cell-mirrored West. The corrected alignment is official. The Director-approved trouser revision is the exact PNG supplied for this pass.

`necromancer_walk.png`: 192×144 px, twelve 48×48 cells in a 4-column × 3-row atlas. Rows top to bottom: South, East, North. Columns left to right: contact A, passing A, contact B, passing B. Mirror the East row for West. Select the frame by facing row and walk phase column; use the original 48×48 cell, not the trimmed artwork bounds. Use the updated `necromancer_walk.png` with North passing frame 4 corrected as the authoritative runtime atlas. The standalone 192×48 direction sheets now match their respective atlas rows. The South row is the Director-approved trouser-revised South walk.

All facings use the canonical idle head and upper torso, a 1 px vertical bob (35 px high on contact frames, 36 px on passing frames), alternate leg contact, restrained arm motion, and the approved trouser accent. Each frame's head is pixel-identical to its direction's idle after bob normalization. Every frame has one connected opaque silhouette, exact palette membership, binary alpha and at least one foot touching y=47. The Director approved the full walk atlas for integration after technical review. The supplied ZIP contained the preceding atlas byte-for-byte, so Dot made the requested North passing-frame ground-contact correction directly. Only five pixels in North frame 4 were changed: two boot interior pixels recolored, three sole outline pixels added on row 47. Both shoes now meet the baseline, while all other frames are pixel-identical. Technical validation passed; visual/gameplay approval of this specific correction is still pending.

- Walk: distance-driven. Advance one of four walk frames every 7.5 px of actual movement, an initial tuning value equivalent to 16 fps at 120 px/s. Accumulate actual movement magnitude, not input or elapsed time; avoid advancing when blocked or stopped. Preserve phase through directional changes while moving, and show the appropriate idle cell when stationary. Feet stay on the common ground anchor; bob the body in the art rather than shifting the draw origin. Confirm cadence and stride feel in the engine before locking the tuning value.
- `necromancer_walk_preview.gif` (South, East, North side by side) and `necromancer_walk_south_preview.gif` are zoomed looping review previews at roughly 16 fps on the placeholder floor, not runtime assets. The full-walk preview has been regenerated from the corrected atlas.

## Approved cast atlas

`necromancer_cast.png`: 144×144 px, nine 48×48 cells in a 3-column × 3-row atlas. Rows top to bottom: South, East, North (West mirrors the entire East cell). Columns left to right: hesitant anticipation, open-hand release, quick recovery. All frames use the canonical planted feet/legs, 36 px height, and original head/face with local casting-arm poses. The release reaches outside the ordinary idle silhouette. North release (row 3, column 2) has been widened: the palm is now visually isolated from the hair by a transparent gap, with a connected arm and sleeve. The remaining eight cells are pixel-identical to the prior reviewed cast atlas. The 14-color palette, binary alpha, and continuous silhouette pass technical checks. The revised North hand remains separated from the hair by 1–2 transparent pixels at native resolution; the palm anchor is verified on a skin-highlight pixel. The Lead Designer approves the reviewed atlas for integration. No baked-in magic or particles; Coder's FX remain independent.

- Play once per cast at about 12 fps (83 ms/frame, nominal three-frame presentation 250 ms); do not loop. Frame 2 is the release key pose. Use the current combat event to trigger the release visual and existing FX; do not delay a previously immediate shot, change cooldowns, or lock movement for this animation without Director approval. If a cast currently resolves on input, display the release pose immediately, then recovery; only show the anticipation first when there is an existing lead-in or approved timing change. Preserve the same aim/facing and anchor contract. Reuse the cast presentation for raising when appropriate rather than adding mandatory animation time to the raise.
- `necromancer_cast_preview.gif` is a zoomed review preview (South, East, North together, with idle pause); not a runtime asset.
- An optional second idle frame can be added if needed; prioritize walk and cast first.
- Hurt/defeat: separate future assets; avoid scope creep in the initial sprite task.

### Release-frame visual FX anchors

Use the center of the visible open palm in frame 2 as the origin for hand-casting particles, muzzle glow, and the rendered bolt departure. These are zero-based **local 48×48 cell pixel coordinates**, not coordinates in the entire atlas. All three authored positions are on a skin-highlight pixel in the revised release frame. West is derived from the full-cell East mirror, so x_W = 47 - x_E.

| Facing | Local palm (x, y) | Offset from foot anchor (24, 47) |
|---|---:|---:|
| South | (13, 35) | (-11, -12) |
| East | (35, 35) | (+11, -12) |
| North | (38, 27) | (+14, -20) |
| West (mirrored East) | (12, 35) | (-12, -12) |

In the renderer, apply the same sprite scale and translation as the foot-anchored sprite: hand world position = foot world position + scaled local offset. Choose the hand anchor from the actual cast facing, even when aiming diagonally; retain the true aim vector for travel and targeting. Preserve existing combat mechanics, hit detection, ability range and timing. This is a presentation anchor, not a request to change physics or projectile collision start. Keep the corpse-raise rune/target effects on the corpse; only caster-side particles originate at the palm.

## Locked protagonist palette

The canonical protagonist palette is now 14 opaque colors (plus transparency). The Director approved #82796F as a cool trouser accent for contrast against the dark floor. Keep the original 13 colors and this new accent; do not introduce extra colors in later protagonist sheets. Other units may require a limited complementary faction palette, but should share the same lighting and outline logic. Boots and very dark outlines may still need review on the final arena floor; do not revise them speculatively.

| Hex | Usage |
|---|---|
| #1C0F0F | Deep outline, glasses, darkest accents |
| #291615 | Secondary outline/shadow |
| #3B221F | Hair/deep brown shadow |
| #4C3029 | Brown mid-shadow |
| #533229 | Hair base |
| #63392B | Brown warm shade |
| #704736 | Hair/shoe highlight |
| #795846 | Muted brown/cloth highlight |
| #9D6A51 | Warm hair/skin shade |
| #CA9172 | Skin shadow |
| #E1B194 | Skin highlight |
| #C6AF9D | Dirty white shirt shadow |
| #DBC9B8 | Dirty white shirt highlight |
| #82796F | Cool grey-brown trouser highlight |
| Transparent | Empty space |

**Provenance:** Original AI-generated character and directional walk references created by Dot using ImageGen after the jam began, derived from the Game Director-approved reference. Technical cell packing, palette reduction, stable-head/torso walk-frame compositing, and limited limb pixel corrections performed with ImageMagick. The official idle and South walk use the exact approved trouser-revised PNGs supplied by the Director/Coder; East/North use the same palette and canonical body block over generated leg pose references. Dot corrected North passing frame 4 by a targeted five-pixel boot correction in ImageMagick after the Director supplied the original atlas in a ZIP. The cast reference was generated by Dot with ImageGen using the approved idle sprite as reference, then isolated casting-arm pose regions were composited onto the original idle head, torso and legs with ImageMagick. The North release arm was repositioned and its exposed edge outlined in a targeted pixel-level correction based on review feedback. No spells or effects are baked in. Record in the art and AI-disclosure logs. No third-party game assets used.

**Status:** Official corrected idle and South walk are supplied. The complete three-direction walk atlas is approved for integration, with the targeted North frame 4 boot correction awaiting final visual sign-off; the updated atlas and North direction sheet are supplied. Engine-scale evaluation of mirrored turns, distance-driven cadence, and final floor contrast remains. The three-direction cast atlas and all four facing FX anchors are art-approved by the Lead Designer and ready for integration. Verify animation readability, cast timing, mirrored West, FX alignment, and responsiveness in-game before final playtest sign-off.
