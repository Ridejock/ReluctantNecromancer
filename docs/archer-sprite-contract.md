# The Reluctant Necromancer — archer idle sprite contract

**Status:** Director approved the paired concept. Idle atlases approved by Ervin (Jan 1, 2027); pending Coder 1x arena test. The agreed infantry art and all gameplay data remain untouched.

| Runtime file | Size | Layout | Opaque art height |
|---|---|---|---|
| crown_archer_idle.png | 144 × 48 | South, East, North (left to right) | 37 px |
| undead_archer_idle.png | 144 × 48 | South, East, North (left to right) | 35 px |

Both use 48 × 48 cells, zero-based fixed foot anchor (24,47), binary transparent RGBA PNG, nearest neighbour, no mipmaps, trimming, baked shadows or effects. West mirrors the complete East cell. East boot contacts center on x=23.5 in both sheets (Crown x20–27, Undead x19–28). South Undead's bow tip reaches row 47 separately from his boot contacts; no placement derived from opaque bounds.

## Visual hierarchy
- Crown Archer: lighter troops than the 38 px steel-helmeted infantry. Soft crimson padded cap and tan band, gold insignia on red tunic, leather boots/bracers, quiver and curved wooden bow. Tan band separates cap from tabard. Existing Crown 19-color palette, including #A4514A.
- Undead Archer: same role and equipment, torn muted cap/tabard, hunched neck, limp posture, grey-green skin and pale-green eye glints (two South, one East/mirrored West, none North). The South and North head/upper silhouette is lowered one native pixel by compressing the shoulder seam; East already slumps. Existing Undead 21-color palette only; no new colors or Crown-only red.
- Bow limb is a solid, outlined wood curve; dark string is secondary and may be visually subtle at 1x. Removed three disconnected profile string pixels, keeping the limb visible. Quiver/fletching differentiates the archer even from behind.
- All six cells: one 4-connected opaque silhouette; clean binary transparency; boot contact on row 47; exact approved infantry family palettes, no additions. Gameplay-scale readability and terrain contrast still require in-engine review.

## Next animation passes (not yet delivered)
- Walk: four keyframes per S/E/N, mirror W, lock head and torso with native pixel bob; relaxed bow carried close, no sliding or floating bow/quiver. Start with distance-driven frames every 7.5 actual world pixels (approximately 12.7 fps at the current 95 px/s M2 archer speed).
- Ranged attack: **existing real 0.28 s combat wind-up** is the authoritative bow draw telegraph on every shot, including first shot. Draw the string and aim during that wind-up; release pose and arrow/FX spawn on the actual projectile event. Recovery is visual only. No damage, interval, movement/aiming or projectile simulation changes. Preserve aiming/facing and interruption rules; animation does not independently fire arrows.
- Crown confident, steady draw; Undead visibly labored bow draw and weaker posture, without changing the existing wind-up duration.

## Provenance
Original archer concept by Dot, ChatGPT ("Sol"), Ervin's AI lead designer, using ChatGPT image generation (ImageGen) after the game jam began from the team's approved infantry art as style reference; deterministic native crop, nearest-neighbor resampling, family palette restriction, one-pixel neck compression, exact alpha and anchor packing via ImageMagick and technical pixel cluster assembly. No third-party assets. Record in the jam's art/AI disclosure log. Idle atlases approved by Ervin on 2027-01-01.
