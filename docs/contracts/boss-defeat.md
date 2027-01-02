# The Reluctant Necromancer — Boss defeat art (native master rebuild)

**Status:** New native candidates, replacing the earlier concept-packed candidates after Director approval. Director has explicitly approved all three bosses being non-raisable. No repository or simulation changes.

## Assets and geometry

| Candidate | Atlas | Cell | Standing anchor | Defeat anchor |
|---|---|---|---|---|
| royal_commander_defeat_native.png | 128 × 64 | 64 × 64 | (32,63) | (32,55) |
| royal_priestess_defeat_native.png | 128 × 64 | 64 × 64 | (32,63) | (32,55) |
| first_paladin_defeat_native.png | 192 × 96 | 96 × 96 | (48,95) | (48,87) |

Columns are buckle (0), final defeat (1). One canonical orientation per boss, no facing rows. Commander and Priestess are authored facing screen-left, from mirrored approved East masters, with head left and boots right in the prone pose. If using the mirror, choose it once on defeat and hold through both frames. Paladin is South-facing, no facing flip needed. Set cell dimensions and per-sheet anchors from data; no trimming, padding, interpolation, resizing or use of last opaque pixel as pivot. RGBA with binary alpha; no baked FX.

The vertical ground origin is identical in world space. When changing from standing to defeat, place the sprite by its **own** anchor: world origin minus (32,55) or (48,87), not standing anchor. The 8 px difference is intentional, matching the existing lifecycle convention. The preview shifts the idle by 8 px solely for side-by-side ground alignment. Buckle supporting foot/knee row 55 or 87; prone artwork may extend to row 62 while its ground origin remains row 55. No movement of entity, collision, camera, or effect origin is implied by this sprite offset. Paladin's planted blade reaches the same anchor line.

## Art and playback

- Commander: heavy plated buckle; exact plume/helmet/face follows the same fall into a horizontal face-down pose; sword drops beside him. No new armor design.
- Priestess: knees give way into a seated/slumped pose with the staff; veil and sun ring retain their native pixels, then rotate as one into the fallen side-facing silhouette.
- First Paladin: one knee down, then both knees down with hands resting on the sword's pommel. The helmet sits substantially lower between the shoulders. Bow is achieved by lowering the whole exact helmet/crest silhouette rather than resampling or changing the original crest; lower face is naturally obscured by the hands and armor. This is a deliberate trade-off to preserve approved native crest pixels. The resting gloves are articulated separately. The final pose is not a release or channel pose. His narrative fate is not implied beyond defeat.

Suggested initial visual buckle lengths, not approved simulation values: Commander 180 ms, Priestess 140 ms, Paladin 300 ms. Hold final pose as a quiet scene beat and fade during the act transition; Coder may use the existing scene transition timing. No independent timer may delay a victory/act transition, wave clear, save, reward, enemy behavior, or combat state. Defeat event immediately stops attacks and damaging telegraphs according to authoritative combat state. No corpse entity, marker, targeting, Raise, green magic, resurrected ally, or hero slot for any of these bosses. Crown troops and ally death/revival mechanics unchanged. Existing reduced-effects settings apply.

## Local QA

Native sheets are built from locked idle master pixel clusters (rigid integer translations, mirror and quarter-turn); new knee/arm/robe joints articulated at native resolution with only the same approved palette. Earlier ImageGen concept is a pose reference only; no concept sampling/tracing is used for these sheets.

- Six of six cells: one 4-connected opaque shape, binary alpha, master palette only, no outer cell clipping, existing gold/ivory/red identity; no new green or blood.
- Commander helmet/plume/face cluster: all 330 reference pixels preserved in each pose (exact after translation or 90° rotation). Priestess staff ring and veil/head cluster: all 251 reference pixels preserved in each pose. Staff shaft follows the raised ring with the grip region re-exposed.
- Paladin buckle: 351/351 checked head/crest pixels exact after translation. Final: all crest pixels on source rows 24–40 exact after translation; 36 lower helmet/chin pixels are occluded by pauldrons or resting hands (one source row 41 pixel, the remainder rows 45–47). No crest redesign, no color remap.
- Native opaque bounds (inclusive, x0,y0,x1,y1): Commander buckle (11,11,48,55), prone (1,32,58,62); Priestess buckle (15,9,46,55), prone (3,34,50,62); Paladin buckle (25,29,70,87), final (25,39,70,87). No edge clipping. Commander prone width 58, Priestess 48; 64 px cells sufficient.
- Horizontal silhouette centroids, measured at original native size with the canonical standing view and then buckle/final: Commander 30.559 → 32.236 → 33.559 px (1.677 and 1.323 px shifts); Priestess 26.936 → 28.868 → 29.037 (1.932 and 0.169); Paladin 47.535 → 47.556 → 47.529 (0.021 and 0.027). All consecutive horizontal centroid shifts below 2 px. Root anchor stays fixed; a physically falling head moves deliberately, not an arbitrary sprite shift.
- Paladin's final 49 px silhouette is visibly below the approximately 72 px release pose. Compare color, grayscale and real-size views in paladin_defeat_vs_severance.png; the mockups have no engine FX. No claim of actual runtime verification.

## Coder acceptance

Run all starting facings, both mirror states (if used), 1× crowded/slate/gray/reduced-effects captures. Validate no baseline hop or horizontal snap, canonical-facing switch, draw order, weapon/prop occlusion and viewport top-margin handling. Quarter-turn head motion in falling bosses is intentional (never a left-right head flip); check real-speed readability. Confirm Paladin final is not mistaken for a second Severance. Confirm no selectable corpse, Raise eligibility, green marker, simulation effect or forced transition delay. On approval install runtime filenames without _native suffix. Log art and AI disclosure.

## Provenance

Dot (ChatGPT) rebuilt these using Node.js and ImageMagick at exact native pixel scale from the team's own approved masters (no third-party art). The earlier ImageGen concept and earlier packed candidates are not the source of these actual pixels. The new articulation uses direct integer pixel copies, pose-specific layering and polygons from master palette. Master hashes:
4bd9f81dbf10f9866e6dd0030b27a92adccfc7346195d21dc647854cae7cb88e  boss_walk_work/royal_commander_idle_master.png
3372fae7026c7a60a635c7455b0cfb0727e8be1dc5cbeba6b249f3a3b8339053  boss_walk_work/royal_priestess_idle_master.png
4b4c5c4d28f07048553b45773de6dcb8aae3f21eeb1dc892e0a3593560446d81  first_paladin_idle_candidate.png

Runtime candidate checksums:
9b67e8e1680a5f4845708000c9f602ea0bea033dc46ab90a5eb00da4a4f36a14  royal_commander_defeat_native.png
46877383789ab3b2abc5d84d57354cd4b763b86c4412c3e0be5d0f4f2ce05865  royal_priestess_defeat_native.png
586e4bedd49c5eade0fd384b3faca288451d5be3df20acd1703deda02ff33b4d  first_paladin_defeat_native.png


---
# The Reluctant Necromancer — First Paladin defeat: bowed helmet candidate

**Status:** Narrow final-frame revision for Director approval. Supersedes only the Paladin candidate in boss_defeat_native_contract.md upon approval; Commander and Priestess art remain untouched. No gameplay or repository changes.

The prior native rebuild lowered the Paladin's head between his shoulders but left the visor visible. In this candidate, a 12 × 8 pixel patch (x42–53, y53–60 in the second 96 px cell, inclusive, local coordinates) repaints the old visor area to continue the rounded upper helmet's steel surface downwards. The eye slit is concealed as he bows forward. The original five golden crest rays, helmet silhouette, torso, arms, hands, sword, legs, cape, anchor and first frame are unchanged. No resampling or new palette colors. The crest silhouette is unchanged; the forward tilt is expressed by showing the top of the helmet rather than by geometrically rotating the entire crest.

QA: 78 changed opaque pixels, alpha unchanged byte for byte across the entire sheet. Both cells retain their existing one connected figure and exact bounds; all colors are in the approved Paladin idle palette. Cell size 96 × 96; 192 × 96 RGBA atlas; fixed lifecycle anchor (48,87). All non-raisable and scene-transition rules still apply. No timing, visual footprint or centroid shift. The supplied comparison shows Severance release, prior defeat and bowed version, in color and grayscale at enlarged and native sizes. Preview is not an engine capture; Coder should confirm the bow at 1× and real speed. Install as first_paladin_defeat.png only upon Director approval.

Art provenance: Dot, ChatGPT, revised the approved native-source candidate's helmet using direct native pixel articulation with the existing gray steel ramp, Node.js and ImageMagick. No third-party art, no changes to other boss sheets.

Checksums:
586e4bedd49c5eade0fd384b3faca288451d5be3df20acd1703deda02ff33b4d  first_paladin_defeat_native.png
2fc3e39eb8a6cd2d6a61dfbd978ab2b277158178539833886095e8234022993a  first_paladin_defeat_bowed_candidate.png

## Director review and approval (Jan 1, 2027, approved by Ervin)
Runtime files: royal_commander_defeat.png (9b67e8e1…4a14), royal_priestess_defeat.png (46877383…5865), first_paladin_defeat.png = Dot's bowed candidate (2fc3e39e…993a; Ervin chose it to keep the crest exact). Verified: own-master palettes, binary alpha, one 4-connected shape per cell, 0 pinholes, no clipping; consecutive centroid shifts under 2 px; Paladin final (49 px) clearly distinct from the Severance release (~72 px), colour and grayscale.
Defeat anchors are (32,55) / (48,87), intentionally 8 px above the standing anchors; place by the sheet's own anchor. All three bosses are NOT raisable: no corpse entity/marker/Raise eligibility, no green; bodies hold as a scene beat, then fade at the act transition; nothing waits on the animation.
1× checks: fallen Commander/Priestess read as fallen bodies (busy up close); the Paladin's bow reads; no hop or snap from any starting facing.
