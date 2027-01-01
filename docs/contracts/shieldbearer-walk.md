# The Reluctant Necromancer — Shieldbearer walk atlas

**Status:** Approved by Ervin for integration (Jan 1, 2027 1:46 PM); pending Coder 1x check. No gameplay, speed, collision, or combat changes.

| File | Dimensions | Contents |
|---|---|---|
| `crown_shieldbearer_walk.png` | 192 × 144 | S/E/N rows; four frames per row |
| `undead_shieldbearer_walk.png` | 192 × 144 | S/E/N rows; four frames per row |

Each cell is 48 × 48, with no padding between cells. The entire East cell mirrors for West. Fixed zero-based ground anchor (24,47), no trim offsets, nearest-neighbor, binary transparent RGBA, no shadow, marker, or baked FX. Stop on the existing approved idle and retain facing.

## Gait and cadence

- Crown: disciplined shield-first march. Two equal contact poses (frames 1 and 3) alternate with 1-pixel raised passing poses (frames 2 and 4). On East the boots spread apart on each contact; the shield and sword remain rigidly attached to the upper-body rig. Contact height 38 px; passing height 39 px.
- Undead: short, asymmetrical drag step. Low/up/low/low body pattern (36/37/36/36 px), drag-foot planted in frames 1, 2 and 4, opposite foot planted in frame 3; foot identity reverses between front and rear. The shield's face/edge/attachment pixel cluster stays one pixel lower relative to the raised torso during frame 2, suggesting heavy equipment lagging the lurch. The chipped silhouette and scarred insignia remain intact. Sword follows the body; neither weapon is a ground anchor.
- Recommended starting cadence: advance a frame every 7.5 actual world pixels travelled (about 11.3 frames/s at the M2 brief's proposed 85 px/s). Confirm actual speed with Coder. Use distance accumulation and no animation-induced changes to movement or AI. The preview loops at 90 ms/frame (~11.1 fps), with 3× nearest-neighbor and native 1× views on slate #5B6265. Preview is not an in-engine capture.

## Validation (24 frames)

- Each cell is one 4-connected opaque shape; hard 0/255 alpha; opaque colors restricted to the exact respective approved idle palettes. No side or top edge clipping, and at least one actual boot contact on row 47 in every frame.
- Source rows 0–27 (helmet/head and face) are pixel-identical in every frame after the intended 1 px upward bob is accounted for. Original torso, tabard, helmet, shoulders, shield and sword are reused rather than regenerated; native boot clusters are transformed and the far profile boot reuses a narrower/shaded form of the same boot using locked colors.
- Slate 1× mixed crowd, behind-prop visibility, West mirror/turn, North-side faction readability, and sufficient visible boot motion still need in-engine confirmation. Check the subtle shield lag during the Undead passing pose, and leave it unless it visibly flickers.

## Attribution

Art by Dot during the jam, based entirely on the approved original AI-generated shieldbearer idles. Native animation assembled from the original pixel clusters with Node.js/ImageMagick, with exact palette, shape, foot-contact and helmet position validation. No new third-party assets, no new AI concept generation, no rule changes. Log in the existing jam art and AI disclosure records.

## Art Director fix (approved)
Shifting the shield down on Undead frame 2 (col 1) opened 1 px see-through slits. These were bridged with the outline colour #1C0F0F (25 px: S 8, E 11, N 6), and only col 1 of the Undead sheet changed. The shield lag and the damaged silhouette are kept.
