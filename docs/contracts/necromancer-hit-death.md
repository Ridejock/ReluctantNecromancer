> Integration note: revision 2 was approved by Ervin on 2027-01-02 at 9:15 AM PT and is integrated into the game. The original contract, including its earlier candidate status, is preserved below. Runtime settings are in `data/player_sprite.json`. The optional East-facing death mirror is enabled there by `death.mirrorEast`. Reduced effects use the same death sequence.

# Necromancer hit and death — sprite contract

Status: revision 2 review candidate, Jan 2, 2027. The previous set is kept unchanged in `_v1/`. Not approved for integration. Nothing here goes to Coder until Ervin approves it.

Built to section (a) of `production_specs_p1.md`, the necromancer sprite contract, and the infantry lifecycle conventions. Poses are pixel edits of the approved idle frames, so the hair, glasses, shirt, trousers, shoes and outline are the original clusters.

## Sheets

| File | Size | Cells | Layout |
|---|---|---|---|
| `necromancer_hit.png` | 96×144 | 48×48 | 2 columns × 3 rows. Rows top to bottom: South, East, North. Columns: 0 recoil, 1 recover. West is the horizontal mirror of the East row. No West row is packed. |
| `necromancer_death.png` | 144×48 | 48×48 | 1 row × 3 columns: 0 falter, 1 knees, 2 collapse. One canonical sequence for every starting facing, drawn from the mirrored East (West) view, falling screen-left: head left, boots right. |

RGBA, binary alpha, nearest-neighbour. Palette is the locked 14 protagonist colours only. No green, blood, or baked flash or shadow.

## Anchors

- Hit: standing anchor **(24, 47)** in every cell, same as idle, walk and cast. Draw top-left = world − (24, 47).
- Death: lifecycle anchor **(24, 39)** in every cell, 8 px above the standing anchor. Draw top-left = world − (24, 39). The death cell therefore sits 8 px lower on screen than the standing cell for the same world position. Do not add another offset. Do not pivot on the lowest opaque pixel.
- Mirror axis for West is x = 23.5.
- The optional 64×64 death cell was not needed. The prone body fits in 48×48 (rightmost pixel x = 46).

## Timings

Hit, total 180 ms, then return to the current idle, walk or other state:

| Column | Pose | Time |
|---|---|---|
| 0 | recoil: whole head and hair lifted 1 px as one block, glasses intact; upper torso back 1 px; shoulders up; feet planted. South pulls the elbows in across the chest. North hunches the shoulders and puts both elbows out. East leans back 2 px at the torso and 2 px at the head. | 80 ms |
| 1 | recover: head back at idle height, arms partway between the recoil and idle, ready to act | 100 ms |

Single-frame fallback: hold column 0 for 150–180 ms.

Death, played once:

| Column | Pose | Time |
|---|---|---|
| 0 | falter: shoulders slump, head dips, one hand reaches toward his side; feet on row 39 | 180 ms |
| 1 | knees: kneeling, thighs and shins folded under him, shins and boots flat on the ground directly behind the knees, torso hunched forward, one hand braced on the ground; contact on row 39 | 280 ms |
| 2 | collapse: on his side, head left, knees drawn up into a slight curl, one arm loose in front; hair, glasses and pale shirt kept; no gore | hold |

Suggested presentation: 460 ms of animation, then hold the final frame for 500 ms before the DEFEAT screen.

Optional facing rule: if he dies facing East, the whole death sequence may be mirrored once at the start (head right, boots left) and that choice kept for all three frames. Default is the unmirrored canonical sequence.

## Code hooks

1. **Hurt trigger.** On an authoritative non-lethal damage event, start the hurt animation in the current facing. Keep the existing additive white flash as an independent effect. Do not change invulnerability, movement, casting, input or hit detection. Show the hurt pose over idle, walk or cast for its 180 ms; movement and casting continue underneath. When it ends, show the current state with the walk phase unchanged. If a new cast release happens during the hurt pose, the cast release may take visual priority.
2. Do not restart the hurt animation for hits rejected during invulnerability. Death immediately cancels and overrides hurt.
3. **Retained body.** On lethal damage, stop control as today, but keep a presentation-only body at the same world position. Play falter → knees → collapse once, hold the final frame, then show the existing DEFEAT screen. Keep the body beneath DEFEAT until restart or exit.
4. The retained body is not a corpse: no Raise, selection, collision, corpse marker or green ally ring. Remove it on restart or scene change. Reduced effects may show the final pose and a shorter hold.

## Preview anchors

The 6x preview marks the anchor of every frame with a yellow cross. Hit rows and the West mirror use (24, 47). The death row, including the West standing reference, is drawn in the death-cell alignment, so its anchor is (24, 39). The standing reference in that row is the West idle shifted up 8 px, which puts its feet on row 39.

## Known weaknesses

- South and North recover keep the head at idle height, so the recover is closer to idle than a true halfway pose. The arms are only partly drawn in. A half-pixel head lift is not possible on this grid.
- The knees pose is compact and kneeling, but the hunched torso is mostly hidden under the hair, so the hunch reads mainly from the lowered head and the braced arm.
- The collapse curl is readable as bent legs with the boot tucked back, but the legs are a small shape beside the large hair, and at 1x it reads more as lying on his side than as a clear fetal curl.
- South recoil reads from the arms drawn across the chest. The chest drawing is a little busy at 6x.

## Approval
Approved by Ervin Ashley, Jan 2 2027 9:15 AM PT (revision 2).
