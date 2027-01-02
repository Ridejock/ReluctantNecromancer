# The Reluctant Necromancer — Royal Commander sprite contract

**Status:** Director approved the original visual concept and 50 px target. Native idles packed for approval and Coder's in-engine read; no implementation or gameplay change included.

## Runtime asset

| File | Dimensions | Layout | Height |
|---|---|---|---|
| `royal_commander_idle.png` | 192 × 64 | South, East, North | 50 px |

- 64 × 64 transparent RGBA cells, no spacing. West mirrors entire East cell. Fixed zero-based foot anchor (32,63), same ground-based convention as standard troops but a distinct cell size. Nearest-neighbor, binary alpha, no mipmaps, baked shadow, FX, or trim offsets.
- 50 native opaque pixels tall vs 38 px Crown infantry, approximately 31.6% taller. Broader shoulders, open helmet, weathered human face, neutral steel plate, antique gold trim, crimson cape, practical longsword and no shield. No neon green or undead hues.
- Strict subset of the current Crown infantry idle palette. No new colors. The Commander is an elite human officer, not a monster or enlarged ordinary infantryman.
- The sprite dimensions are visual only. Coder should confirm data-driven 64px cells and anchor support. No scaling of hitboxes, attack reach, health, speed, damage, collision or reinforcement rules from art geometry.

## QA

All three 64px cells have 50 opaque art rows (14–63); actual boot pixels occupy row 63. Full 4-connected silhouette, no stray pixels or side/top clipping, exact family palette subset and 0/255 alpha. Horizontal bounds (inclusive) South 10–47, East 18–48, North 17–53. Bottom boot-contact bounds South 22–42, East 27–36, North 22–42. East boot contact midpoint 31.5 (mirror line), South and North 32. Source concept mapped at native resolution with selective gold/cloth color grouping and three tiny internal sampling holes closed in original outline color. No gameplay modifications.

## Production and review (proposed)

1. In-engine idle read in a mixed army at actual size on the real floor, normal/grayscale/reduced effects. Check adjacent standard troops and West mirroring, including draw-order and ground alignment for a 64px cell.
2. Walk: 4 frames × S/E/N, stable helmet/torso, shieldless longsword with cape kept attached, deliberate authoritative gait; upward-only bob and distance-driven frames. Pick cadence based on actual Commander speed and Coder's current movement model. No gameplay speed change.
3. Attacks: derive the animation poses and timings from the actual boss spec/implementation. The GDD requires readable dangerous area attack wind-ups. A pronounced sword wind-up and broad strike should communicate where the hit happens; reinforce with the existing authored telegraph and effect, never independently drive damage. Do not invent additional damage phases, shield mechanics or reinforcement behavior in the art.
4. Defeat: recognizable fallen Commander, no gore. GDD identifies the final Commander as **not raisable**; no undead variant or revival atlas in jam scope. If design is revised, Game Director must approve separately. Existing ending/escape rules remain unchanged.

## Provenance

Original ImageGen Royal Commander concept by Dot during the jam, referencing the team's approved Crown infantry, shieldbearer and protagonist art. Native packing with Node.js and ImageMagick: exact cell geometry, palette restriction, boot placement, color mapping and QA. No third-party art. Add to jam art/AI-disclosure logs.

## Director revision (Jan 1, 2027, approved by Ervin)
South greave cleanup only: 80 px changed within x24–39/y50–59 using the existing steel ramp (#5B5450, #817671, #A3948B, #C8BDB0) plus #291615 for a continuous dark gap between the legs. Opaque mask unchanged; same 19 colours; East and North untouched. Helmet and crest deliberately unchanged until the crowd test (a plume is the fallback if he gets lost in a crowd). The pre-cleanup candidate is boss_review/idle.png.

## Revision: helmet plume (Jan 1, 2027, approved by Ervin)
The in-engine crowd test (PR #10) showed him blending into dense Crown crowds, especially in grayscale. He now has a pale horsehair plume (#C8BDB0 main, #A3948B shade, #1C0F0F outline) curving toward screen-left in S/N and swept back in E. Rows 14–63 are byte-identical to the previous sheet (the 50 px body is unchanged); the art now starts at row 6, so the total height is 58 px. Cell 64×64 and anchor (32,63) are unchanged. Each cell is one 4-connected shape, binary alpha, with no new colours. The previous sheet is in _superseded_commander_idle_v1/.

## Integration

Ervin approved the latest revision of this idle sheet on 2027-01-01. The latest revision supersedes earlier pending-approval notes and measurements where they differ. `assets/sprites/royal_commander_idle.png` is an unchanged copy; SHA-256 `4bd9f81dbf10f9866e6dd0030b27a92adccfc7346195d21dc647854cae7cb88e`.
