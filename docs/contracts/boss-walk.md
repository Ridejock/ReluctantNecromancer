# Royal Commander & Royal Priestess — walk cycle candidates
**Review status:** Visual candidates, not approved runtime replacements.

## Atlases
- `royal_commander_walk_candidate.png` and `royal_priestess_walk_candidate.png`: 256×192 RGBA, 4 frames per row, S/E/N from top to bottom. Every cell is 64×64; anchor (32,63); mirror whole East cell for West. Nearest-neighbor, no trimming, no baked effects or shadows.
- Contact / passing / contact / passing. At least one actual boot lands on row 63 in every frame. Passing poses lift the head and torso one pixel.
- Commander: 58 px high in contact (including approved curved pale crest), 59 in passing. Stately planted greaves, measured wide side stride, steady sword and body, one-pixel cape lag and plume-tip sway.
- Priestess: 48 px high including raised staff in contact, 49 in passing. Body remains 42 px tall, nimble steps, robe hem trails, staff tilts outward by one pixel in the upper portion without moving the grip relative to her body. Boots, not the staff, are the placement reference.

## Timing
Visual preview uses 120 ms per Commander frame and 80 ms per Priestess frame (480 ms and 320 ms loops). These are proposed display cadences, not simulation speeds. Use actual distance traveled to advance walk frames, as with the existing troops; tune distance per frame against boss movement speeds when implemented. No changes to movement, attacks, damage, targeting, collision or hitbox dimensions. Idle resets to its own exact facing. Attack/cast timing belongs to the authoritative combat events.

## Source and QA
The official transparent updated PNGs were not yet available in the shared repo/Library when the candidates were created. The Commander was reconstructed from the approved lossless 6× plume comparison and the corrected pre-plume PR #10 PNG. The entire 50px body matches the PR asset exactly; the plume colors and pixels were sampled from the lossless approved comparison. The Priestess candidate was reconstructed from the approved compressed staff comparison and the prior native approved body; new staff pixels were mapped to the locked Crown palette. Compression means those staff pixels are not proven identical to the official transparent master. Do not overwrite the official idle or integrate these candidates without comparing against the masters; if differences are found, repack the poses from the masters.

Automated candidate QA: all 24 frames have binary alpha, a single 4-connected opaque component, only existing Crown palette colors, no top or side edge clipping, and an actual boot touching row 63. Upper body is source-identical except one-pixel bob and animated accessory tips. Keep the priestess ring opening as intentional negative space. Test S/N strides and equipment clearance at 1× on slate, in grayscale and reduced-effects mode. Confirm West turn anchor and no new pinholes at cape/staff joins. Preview timing and collision remain unapproved.

## Provenance
Dot: native deterministic pixel-art pose construction from the team's own approved boss designs and visual comparison images, using Node.js and ImageMagick. Initial concepts generated in the jam, then packed and corrected by the art team. No third-party assets. Log candidate construction and final master verification in AI disclosure.

## Director repack (Jan 1, 2027, approved by Ervin)
Runtime files: royal_commander_walk.png and royal_priestess_walk.png (candidate names superseded). Accessories were repacked from the approved idle masters: Commander 9 px changed (plume matches the master, including the East outline fix), Priestess 56 px changed (the 9×9 sun-ring matches the master in every frame). In all 12 contact frames the accessories are pixel-identical to the masters. Passing frames keep the 1 px bob, the plume-tip sway and the 1 px staff tilt. No new outline gaps, one 4-connected shape per frame, binary alpha, master palettes, a boot on row 63 every frame. Poses, cadence (proposed 120 ms Commander / 80 ms Priestess, distance-driven) and personality unchanged.
Ervin's call: Coder's 1× test decides whether the S/N strides (contact frames differ only slightly) need exaggerating. No revision if they read well in motion.

## Integration (2027-01-01)

Ervin approved both repacked sheets. They are staged unchanged. The earlier candidate status is superseded. Both entries remain preview-only.

- `assets/sprites/royal_commander_walk.png`: SHA-256 `558515c783852427651e2b2976d2170dc8353f8106a88b1ab6c72b28be50eede`.
- `assets/sprites/royal_priestess_walk.png`: SHA-256 `35efd99c956da69e55f27acea234d9621f1ee7a23b39772b3ed60a5d7a6099f1`.

Comparison with the merged idle sheets: none of the twelve contact frames is identical to its idle over the whole cell. The Commander plume (rows 6–13) and the Priestess sun-ring (rows 16–24) are pixel-identical to the merged idles in all contact frames. Commander differences are confined to the legs and feet. Priestess differences are at the feet, robe hem and hands or staff.

| Boss | Facing | Contact 0 differing pixels | Contact 2 differing pixels |
|---|---|---|---|
| Royal Commander | S | 87 | 84 |
| Royal Commander | E | 84 | 87 |
| Royal Commander | N | 40 | 43 |
| Royal Priestess | S | 24 | 30 |
| Royal Priestess | E | 43 | 42 |
| Royal Priestess | N | 27 | 24 |

The approved art was left unchanged.

Preview tuning uses the Crown infantry stand-in speed of 105 px/s: Royal Commander 12.6 px/frame (120 ms), Royal Priestess 8.4 px/frame (80 ms). Retune both to the real speeds when the bosses become gameplay units.
