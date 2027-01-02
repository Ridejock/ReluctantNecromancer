# The Reluctant Necromancer — arrow projectile candidate

**Status:** Original native pixel art for Ervin's approval; not integrated. Replaces the current 16 px code-drawn arrow only after approval.

## Runtime layout

| Candidate | Size | Cells |
|---|---|---|
| crown_arrow_candidate.png | 128×16 px | 8 × 16×16 px |
| undead_arrow_candidate.png | 128×16 px | 8 × 16×16 px |

One row, no margin or spacing. Source rectangle for column `i` is `(16×i, 0, 16, 16)`. Do not trim.

| Column | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| Direction | E | NE | N | NW | W | SW | S | SE |

E, NE, N, S and SE are authored as native pixel lines. W, NW and SW are exact full-cell horizontal mirrors of E, NE and SE respectively. Draw the supplied cells directly; do not mirror them again or rotate a cell at runtime.

## Pivot and rendering

- Pivot: **(8,8)** in every cell, including mirrored cells. At 1×, cell top-left = visual position − (8,8). Scale the offset with the sprite if scaled.
- Mirroring is `x' = 15 − x`, around the continuous midpoint of the 16 px cell. Keep the logical pivot (8,8), following the existing whole-cell mirroring convention.
- RGBA, binary alpha, nearest-neighbour, no mipmaps, no antialiasing. Draw on integer screen pixels at 1×.
- Flight remains at ground height and 320 px/s. No baked shadow, glow or trail. The engine adds its existing 1 px additive trail behind the tail; respect reduced-effects settings.
- On expiry, impact or removal of the projectile, remove the arrow sprite on the same event.

## Direction selection

Use the projectile's actual travel vector, not the archer's four-way facing. Screen space: +x is right, +y is down.

Sectors:

```text
angle = atan2(-dy, dx) normalized to [0, 360)
index = floor((angle + 22.5) / 45) mod 8
```

E is 0°, NE 45°, N 90°, and so on counterclockwise. Each sector spans ±22.5°. An exact boundary selects the next direction counterclockwise. If the vector is zero, retain the last direction, or use the firing facing on spawn. Straight shots select once at launch; reselect only if velocity changes.

## Visual release origin

Use the release-frame anchors from `archer_attack_contract.md`. These are zero-based local coordinates; foot anchor is (24,47).

| Family | S | E | N | W (mirrored E) |
|---|---|---|---|---|
| Crown | (11,37) | (41,30) | (36,27) | (6,30) |
| Undead | (12,39) | (39,32) | (35,29) | (8,32) |

- West local x = 47 − East local x. Use the facing associated with the actual shot to select the release anchor, even when the arrow travels diagonally.
- Release world position = archer foot world position + scaled (release local anchor − (24,47)).
- On the authoritative projectile event, place the arrow's **(8,8) pivot** at that release position, and start the engine trail there.
- The simulation still spawns 13 px from the archer's feet and retains its own timing, travel, collision and damage. Store the initial difference between the visual release position and the simulation position. Add that visual offset when rendering, and reduce it to zero over the first 100 ms of flight (proposed), or sooner if the arrow ends earlier. Snap the remainder to zero at impact so the projectile never displays beyond its authoritative end.
- Do not add an arrow to the archer's release or recovery frames.

## Palettes

- Crown, from the Crown archer: wood #C3A06C; steel #C8BDB0 / #A3948B; muted fletching #C8BDB0 / #A3948B; selective dark edge #1C0F0F.
- Undead, from the Undead archer: identical silhouette; wood #C3A06C with worn #9C754A patches; weathered grey-beige feathers; exactly three pale-green #B8D18B pixels per cell, two at the head and one on the fletching.
- A selective #1C0F0F underside separates the arrows from lighter paving and earth. No full outline.

## QA and acceptance

See `arrow_qa.json`. Review `arrow_preview_6x.png` and the offline 1× composite `arrow_burial_grounds_1x.png`. Faction identity in flight also relies on the existing ally cues; do not rely on arrow colour alone in mixed crowds. Coder should capture the first shot and a repeat shot in S/E/N/W, plus diagonal shots, at 1× in colour, grayscale and reduced effects.

Checksums (SHA-256):
- crown_arrow_candidate.png: `331e37cca88d8c84cd07618503b505e9de27dc3d2bc97cf40104833c487d0462`
- undead_arrow_candidate.png: `afa300d9616849ccb2364c91803fa91d53d67e10c90c4386ebe354b937079793`

## Approval
Approved by Ervin Ashley, Jan 2 2027 8:45 AM PT.
