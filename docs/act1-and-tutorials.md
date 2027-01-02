# Act I and organic tutorials

Act I is encounters 1–3 of the campaign. Dot, the AI lead designer (ChatGPT, called Sol), can replace the placeholder fights and tutorial lines by editing files in `data/`. No code change is required for new spawn layouts, capacities, or prompt text.

Placeholder strings are tagged with `PLACEHOLDER` so they are easy to find and replace. The current Act I files reuse the M2 test layouts until Dot supplies final encounter designs.

## Campaign order

`data/campaign.json` lists the encounter files in play order:

```json
{
  "encounters": [
    "encounters/act1_culling.json",
    "encounters/act1_purge.json",
    "encounters/act1_cemetery_road.json"
  ]
}
```

`data/catalog.json` names `campaign.json` and `tutorial.json`. Unknown fields fail at load.

The M2 test encounters remain in `data/encounters/` as `m1_first_playable.json`, `m2_archer_test.json` and `m2_shieldbearer_test.json`. Point `campaign.json` at those files to replay the M2 sequence.

## Encounter files

Each encounter file defines the arena, player entry, binding capacity, objective and waves.

| Field | Meaning |
|---|---|
| `id` | Stable encounter id |
| `title` | Player-facing name. Tag placeholders with `PLACEHOLDER` |
| `placeholder` | `true` while the fight is stand-in content |
| `objective` | `eliminate` for Act I. Any other value fails at load |
| `arena.width` / `arena.height` | Arena size in pixels |
| `player.unit` / `player.x` / `player.y` | Necromancer entry |
| `bindingSlots` | Capacity applied on entry. Act I uses 3, then 5, then 7 |
| `waves` | Ordered enemy groups |

Each wave has:

| Field | Meaning |
|---|---|
| `delay` | Seconds to wait after the previous wave is cleared |
| `requireRaise` | If true, wait until the player has raised, or until `raiseTimeout` |
| `raiseTimeout` | Seconds to wait for that first raise |
| `side` | Designer note: `west`, `east`, `north`, `south`, `center` or `mixed` |
| `spawns` | `{ "unit", "x", "y" }` entries. `unit` must be a living Crown id from `units.json` |

Spawn positions still decide where soldiers appear. `side` is validated and kept for encounter design; it does not move units by itself.

On victory the scene stays until **Enter**. Surviving bound allies carry forward with the same identity and role. Player and ally health restore to full. The next encounter applies its own `bindingSlots`. Unraised corpses are cleared. **R** restores that encounter's entry snapshot, including roster, identities and capacity. Enemies defeated in the failed attempt are not kept.

## Tutorial text

`data/tutorial.json` holds every prompt. Prompts are presentation only. They do not pause or change the simulation unless a prompt sets `"pause": true`. The shipped placeholders all use `"pause": false`.

```json
{
  "placeholder": true,
  "dismissHint": "PLACEHOLDER: X dismiss",
  "pauseTitle": "PLACEHOLDER: TUTORIALS",
  "pauseReplayHint": "PLACEHOLDER: 1-7 replay a prompt",
  "pauseToggleHint": "PLACEHOLDER: T tutorials on/off",
  "capacityIncrease": "PLACEHOLDER: BINDING CAPACITY {max}",
  "prompts": [
    {
      "id": "move_attack",
      "text": "PLACEHOLDER: Move with WASD. Aim with the mouse and fire a soul bolt with left click.",
      "trigger": "playing",
      "complete": "moved_and_fired",
      "pause": false
    }
  ]
}
```

`{max}` in `capacityIncrease` is replaced with the new binding capacity when the player continues into a larger army.

`panel` sets the prompt size and position: `width`, `height`, `marginX`, `bottom`, `textScale`, `hintScale`, and `pauseScale`. The shipped values keep the prompt above the controls strip and off the left HUD.

### Triggers

Triggers read game state. They are not timers.

| Trigger | Shows when |
|---|---|
| `playing` | The encounter is in combat |
| `first_corpse` | An eligible corpse is on the field |
| `has_allies_in_combat` | At least one living undead ally is present during combat |
| `at_capacity` | Used binding slots equal the current maximum |
| `victory_with_allies` | Victory, and at least one ally remains |
| `victory` | The encounter is won |

### Completion

A prompt completes when the player does the thing it teaches.

| Complete | Player action |
|---|---|
| `moved_and_fired` | Moved and fired a soul bolt |
| `raised` | Raised at least one corpse |
| `issued_assault` | Pressed Assault |
| `issued_recall` | Pressed Recall |
| `raise_at_capacity` | Tried to Raise while the army was full |
| `released` | Released an ally after victory |
| `continued` | Continued after victory |

Each prompt shows once per campaign. **X** dismisses the current prompt. Pause lists the prompts: **T** turns tutorials off or on, and **1–7** replay a prompt. Unknown trigger names, unknown completion names, unknown fields and duplicate prompt ids fail at load.

## HUD and capacity

The HUD shows `SLOTS used/max` and `UNDEAD count` separately. Raise at capacity reports `ARMY AT CAPACITY`. Continuing into a higher capacity shows the `capacityIncrease` line and updates the HUD.

## Capture

```text
ReluctantNecromancer --stage tutorial --shot tutorial.png
ReluctantNecromancer --stage capacity --shot capacity.png
```

`--stage tutorial` waits until the first Crown soldier is on the field, then saves a frame with the first contextual prompt. `--stage capacity` clears encounter 1, continues, and saves the capacity-increase feedback.

## Tests

Headless tests cover tutorial load and validation, show-once completion, dismiss/replay/toggle, that observing tutorials does not change the sim hash, Act I placeholder metadata, retry snapshot equality, stuck-ally recovery, capacity feedback, and a seeded campaign soak of encounters 1–3 with retries.

The soak also raises with one free slot while a test shieldbearer costs 2 slots. That raise must leave the army at 2/3 and keep the corpse. Removing the per-corpse slot-cost check lets that raise overflow capacity, and the soak fails.

`M2BotTableMatchesBaseline` loads `m1_first_playable.json`, `m2_archer_test.json`, and `m2_shieldbearer_test.json`, then runs the kite, raise, raise+assault, and raise+recall bots. Those 28 rows match main.

The accepted wall-stuck change is recorded separately. Encounter 3, raising+assault, finishes in 33.88 s on main and 33.75 s here (2025 ticks). The independent harness attributed that change to ally 105 recovering off the top wall at tick 2024 with its target kept. `M2AcceptedWallRecoveryRow` checks the 33.75 s result on the real `m2_shieldbearer_test.json` file and checks that a recovering ally keeps its target.
