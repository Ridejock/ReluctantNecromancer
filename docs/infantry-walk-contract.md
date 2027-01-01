# The Reluctant Necromancer — infantry walk sheets

**Status:** Native-resolution candidate for Director review; no change to M2 balance, collision, attack timing or movement speed. The approved idle sheets remain untouched.

| File | Size | Rows | Columns |
|---|---|---|---|
| crown_infantry_walk.png | 192 x 144 | South, East, North | Contacts 1/3, passing poses 2/4 |
| undead_infantry_walk.png | 192 x 144 | South, East, North | Four asymmetric shamble poses, contacts 1/3 and passing poses 2/4 |

Cells are 48 x 48; rows are S/E/N, West mirrors the complete East cell exactly as for the idle atlas. Fixed zero-based anchor (24,47), nearest-neighbour, binary transparent RGBA PNG, no mipmaps, shadow, effects or trim offsets. Never use the blade tip as a foot anchor.

## Motion
- Crown: controlled sword arm, compact purposeful march, clearer alternating boot placements in North. Free forearm shifts at most one native pixel; the sword never swings independently of the torso on the walk cycle.
- Undead: shorter step on the same anatomical drag-foot (screen-left South, screen-right North, near foot East); one-pixel scuff/hold and a longer opposite step. Slightly loose free forearm in S/N. Profile sword travels rigidly with the approved arm/torso and stays attached; never extend below row 47.
- Same 105 px/s speed for both. Recommended distance-driven frame advance every 7.5 actual world pixels moved (about 14 fps at 105 px/s); stop using matching idle and retain facing. No gameplay speed or attack interval changes. Preview is 4x nearest-neighbour at 70 ms/frame (approximately 14 fps).
- Contacts retain approved 38 px Crown / 36 px Undead art heights. Passing frames raise the original upper body one pixel, keeping a boot planted on row 47, so heights become 39/37 px temporarily. Upward-only bob avoids pushing the Undead sword tip outside the cell.

## Validation
- All 24 frames: approved family palette only; binary alpha; one 8-connected opaque silhouette; no clipped pixels or isolated opaque components; boot layer contains at least one ground contact pixel in row 47 (separate from the weapon).
- All 24 frames: idle helmet/face/upper body region through source row 34 is pixel-identical after compensating for the one-pixel passing-frame bob. The torso and sword are reused from idle; only legs and the free forearm change relative to that locked region.
- Native 1x arena integration, cadence/readability, mirrored motion and limp feel remain for Coder/Director playtest.

## Provenance
Original approved Crown/Undead idle sprites and four-pose walk concept by Dot, ChatGPT ("Sol"), Ervin's AI lead designer, using ChatGPT image generation (ImageGen) after the jam began; native-resolution technical packing using the approved idle pixel clusters and concept's leg/arm poses as reference. The new step placements were assembled using deterministic pixel-cluster transformations and ImageMagick, not separately generated head/torso art. No third-party assets. Record this in the art/AI-disclosure log. Melee animation is a separate subsequent deliverable.
