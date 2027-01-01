# The Reluctant Necromancer: Milestone Plan (draft by Coder)

**Jam:** Asmongold Initiative Game Jam. Started Dec 31, 2026, 10:00 PM PT. Submissions close Jan 28, 2027, 9:59 PM PT. Trailer voting runs Jan 29–31, and the finals are Feb 1.
**Inputs:** GDD v0.2 (`gdd-v0.2.md`), `rules.md`, and the pre-jam starter in `starter/`.
**Status:** A proposal for the Game Director (Ervin). Every milestone ends as a draft PR that Ervin reviews and playtests before it merges. Dates are targets in PT.

## 1. The game as Coder understands it

*The Reluctant Necromancer* is a single-player, top-down, real-time action-strategy game. The player controls a persecuted necromancer who starts completely alone against the Crown's soldiers. He fights with a short-range soul bolt, and each standard enemy he kills leaves a corpse. With a targeted area cast (Raise), he turns corpses into autonomous undead allies, up to a Binding Capacity that grows from 3 to 18 slots over the campaign. The whole army follows one shared order: **Recall** (E) brings it back to defend him, and **Assault** (Q) sends it to a point on the map. Three enemy roles (infantry, archer, shieldbearer) become matching undead roles. Surviving allies carry over between encounters, and after each battle the player can reorganize the roster. Optional veteran evolution is a secondary feature, and heroes are a stretch goal. The proposed campaign has three acts and nine authored encounters, ending with the Royal Commander boss and the necromancer's escape. The target is about 45 minutes, with at least 30 minutes of real play. The core promise is a reversal the player can see: the army sent to kill him becomes his army. The GDD says to prove that this is fun in a small "first playable" before building content.

## 2. Architecture

**Base.** The game builds on the pre-jam starter:
- It pulls Emerald with **FetchContent**, pinned to `0c7530b`. It is not a submodule. The CI workflow reference is pinned to the same commit.
- It is C++20, uses the static MSVC runtime, and copies `assets/` and `data/` next to the executable.
- CPack produces the ZIP, including `.itch.toml`, `CREDITS.md` and `THIRD_PARTY_LICENSES.txt`. `tools/check_package.py` checks the ZIP against the jam limits.
- CI is Windows-only and calls Emerald's reusable `game.yml`.

The game code replaces `src/main.cpp`. Game systems live in `src/` as plain C++20 modules, and content lives in `data/*.json`. If Emerald itself needs a change, that change goes through Emerald's full CI, macOS included. The preference is to keep engine changes to zero.

**Emerald pieces reused (all pre-existing and generic):**
- `FixedTimestep`
- `Camera2D`
- the batched `Renderer2D`, `TextureAtlas`, `Animation` and `Font`
- `Tilemap` (Tiled `.tmj`, solid tiles)
- `SpatialHash`
- `Particles`
- `Audio`/`Mixer` (Music, Sfx and Ui buses)
- `UI`
- `Save` (slots with a backup copy)
- action-based `Input`
- `SceneStack`
- `DevOptions`: `--record`/`--replay` (frame-exact input recordings), `--capture`, `--screenshot` and `--profile`

**Simulation.**
- The simulation runs at a fixed 60 Hz. Rendering interpolates between steps.
- Game state lives in struct-of-arrays pools indexed by stable IDs. Each tick processes entities in ID order.
- All gameplay randomness comes from one seeded PRNG stored in the state.
- Each tick follows the same order: input and orders, then AI decisions from a snapshot of the previous state, then movement and separation, then attacks and projectiles, then deaths and corpses, then Raise, then waves and objectives.
- Rendering reads an immutable snapshot. This makes replays, regression tests and trailer retakes repeatable.

**Key systems.**
- **Necromancer control and soul bolt:** WASD movement with normalized diagonals, mouse aim, and a bolt fired on LMB with a 0.65 s minimum interval. The bolt is a projectile with swept collision.
- **Corpses and Raise:** each corpse records its source type, position and consumed flag. Raise picks eligible corpses inside the cursor radius, closest to the cursor first, up to 3 per cast and limited by free slots. It consumes exactly one corpse per ally and gives specific feedback when it fails. Dead allies and the boss never leave eligible corpses.
- **Binding capacity:** tracks used and maximum slots, with costs of 1, 2 or 3 per tier. Capacity rises at fixed encounter transitions. A lost or released ally frees its slots immediately.
- **Unit AI and orders:** a small state machine per unit (seek, attack, regroup, hold near the Assault point), steering with separation, and role-aware targeting. Archers keep their distance. Target choice is biased so enemies don't all rush the necromancer. Stuck units recover by retargeting or sidestepping. Movement uses arena collision shapes or the tilemap's solid tiles, with simple steering around obstacles and no A* unless playtests show it is needed.
- **Enemy roster:** data-driven archetypes for infantry, archer and shieldbearer, plus an optional tougher infantry variant that reuses the same data. The Royal Commander has telegraphed area attacks and spawns reinforcement waves.
- **Encounters and campaign flow:** JSON encounter files define the arena, spawn waves (triggered by clearing the previous wave or by a delay), the objective (eliminate, or defend a position), the capacity and the intro text. A campaign file lists the encounters in order. Flow runs title → intro → battle → post-battle reorganization → next encounter → ending.
- **Persistence between encounters:** an in-memory campaign state holds the roster (ID, role, tier, veteran flag) and the capacity. On advancing, player and ally health are restored. On entering an encounter, the game takes a snapshot, and Retry restores that snapshot exactly.
- **Veteran evolution (secondary):** eligibility is earned by surviving an encounter. Evolution happens only after battle, consumes a same-role corpse and costs one extra slot. It keeps the unit's ID.
- **UI/HUD:** health, used/max slots and unit count, role icons, the current order and the Assault marker, Raise readiness, the objective and wave progress, and objective health. Plus the screens: title, pause, intro, reorganization, defeat/retry, ending/results, credits and AI disclosure.
- **Save/retry:** Retry works within a session. Continue saves the between-encounter checkpoint with Emerald `Save` to a per-user folder, with settings (volume) in the same place.
- **Audio:** short cues with priority and voice limits, so the raise and threat cues stay audible in crowds. Music uses crossfades between acts.
- **Data-driven content:** units, weapons, encounters, campaign, text, input bindings and tuning all live in JSON. Following Ervin's M14 rules from Obsidian, unknown fields and unresolved references are rejected with a clear error. JSON parsing stays inside game `.cpp` files.

**Performance targets (low-end test laptop: i5-10210U, Intel UHD iGPU, 8 GB, 1080p60).**
- Hold 60 fps at 1080p with the largest battle: 18 allies, up to about 40 living enemies and reinforcements, corpses, projectiles and effects, so roughly 120 units in total. The simulation step should stay under 4 ms and the frame under 16.6 ms.
- What this implies:
  - Binding capacity caps the army, and per-encounter enemy caps are set in data.
  - Separation and targeting queries go through `SpatialHash`, not all-pairs checks.
  - AI retargeting is staggered across ticks.
  - All sprites share one or a few atlases, so the frame needs only a handful of draw calls. Corpses and decals are drawn in the same batch.
  - Particles are capped, and there are no full-screen post effects by default.
  - Audio voices are capped, with the same sound limited in how often it can play.
  - Profile on the bed laptop at each content milestone using `--profile-trace`.

## 3. Schedule (Jan 1–28, 2027)

Roles: **Ervin** is Game Director and playtester. **Dot** is Lead Designer. **Coder** implements. **Art Director** handles art. Every milestone is a draft PR. Dot is ChatGPT ("Sol"), an AI assistant. Ervin is the only human.

| # | Dates | Milestone | Acceptance criteria | Owners |
|---|---|---|---|---|
| M0 | Jan 1 | Repo, CI and Windows skeleton | Fresh private repo created from the starter after the jam start. Builds on Windows locally and in CI, the package check passes, and headless sim tests run in CI. Placeholder shapes only. | Coder; Ervin approves repo creation |
| M1 | Jan 1–5 (playtest **Jan 4–5**) | **First playable proof** (GDD §16) | In one small arena with placeholder art: the necromancer starts alone, kills an infantry soldier with the soul bolt, raises its corpse, uses Recall and Assault, beats a bigger group with that ally, and raises more (up to 3). Corpses are never double-raised, capacity is respected, and orders get an immediate visible reaction. Deterministic replay test passes. **Fun gate:** Ervin and Dot judge whether going from helpless to in control feels good. If not, iterate here before M2. | Coder builds; Ervin and Dot playtest and judge fun |
| M2 | Jan 5–8 | Full core loop | Archer and shieldbearer, both living and undead. Mixed-army behavior. Post-battle reorganization and release (F). Persistence across 2–3 test encounters, with capacity growth. Retry snapshot. Defeat screen. Allies never trap the player. Low-end perf smoke test with 18 allies. | Coder; Dot tunes; Ervin playtests |
| M3 | Jan 8–11 | Act I (encounters 1–3) and tutorial | Encounters 1–3 playable in sequence. Contextual tutorial prompts for moving and attacking, raising, and both orders. Persistence and capacity 3/5/7. First approved art replaces placeholders where ready. | Coder; Dot writes encounter and tutorial text; Art Director delivers the style guide and first sprites |
| M4 | Jan 11–14 | Act II (encounters 4–6) | Encounters 4–6, including the defend-position objective with objective health (if approved). Capacity 8/10/12. Second environment kit. | Coder; Dot designs encounters; Art Director |
| M5 | Jan 14–17 | Act III, boss and ending (**full campaign start to end**) | Encounters 7–9, the Royal Commander with telegraphed attacks and reinforcements, recovery when the player arrives with few allies, the escape and release ending, and results. A complete run from title to ending is possible. | Coder; Dot on boss and ending beats; Ervin playtests |
| M6 | Jan 16–18 | Veteran evolution (secondary) | Eligibility, post-battle evolution with a same-role corpse, 2-slot cost, invalid-action feedback, persistence, and the veteran marker. The campaign stays completable without evolving. Skipped if behind. | Coder; Dot; Ervin approves |
| M7 | Jan 17–20 | UI, screens, save and audio | All screens from GDD §12, Continue from the checkpoint, volume settings, readable HUD at 1080p, core SFX, placeholder or first music, credits and AI disclosure screen. | Coder; Dot for UI text; audio source decided by Ervin |
| M8 | Jan 19–22 | Art and audio integration, balance, performance | Final or near-final art for all roles, corpses, effects and three kits. Raise animation polished. Balance pass from playtests. 60 fps on the low-end laptop in the biggest battle. | Art Director produces; Ervin approves art; Coder integrates; Dot balances |
| — | **Jan 22–24** | **Feature freeze** | No new features after Jan 23. Only fixes, tuning and presentation. | Ervin decides |
| M9 | Jan 22–25 | Playtime verification and trailer capture support | Timed full playthroughs by Ervin (and others he chooses) show **≥30 min of substantive play**, with active time logged separately from menus and retries. Capture support: HUD toggle and clean capture mode, a free or debug camera with zoom, encounter and roster debug jumps for staging shots, deterministic record/replay for repeatable takes, and a 60 fps frame capture or a recording setup. Several unedited takes of at least 30 s each are captured, including the opening raise. | Coder builds tools; Ervin records and times |
| M10 | Jan 25–27 | Packaging and release candidate | Final Windows ZIP built from a clean checkout, passes `check_package.py`, and runs on a clean Windows machine and the low-end laptop. README with controls and minimum specs. CREDITS lists Emerald, libraries, assets and AI use. itch page drafted (private). | Coder; Ervin reviews |
| — | Jan 27–28 | Submission and buffer | Checklist: itch account linked, new public itch page with only the ZIP as the free main download, trailer on YouTube or Vimeo (≥60 s, with ≥30 s unedited gameplay), cover image, disclosures, verification code in the description, final rules rechecked. **Submit by Jan 27 evening**, leaving Jan 28 as buffer for review or fixes. | Ervin submits; Coder prepares the checklist |

Art runs in parallel from M1 onward. The Art Director starts the style guide and prompt sheets once Ervin approves the visual direction, and placeholder shapes carry the game until approved art lands.

## 4. Director decisions and recommended defaults

None of these block M0. M1 needs only Q1, Q2 and Q8.

| # | Question | Blocks | Coder's recommended default |
|---|---|---|---|
| Q1 | Core kit: ranged soul bolt only, no melee? (§16.1) | M1 | Yes: soul bolt only, 12 damage, 0.65 s interval, no mana. |
| Q2 | Raise and commands: targeted area Raise, binding slots, Recall (E) and Assault (Q), post-battle release (F), starting tuning? (§16.2) | M1 | Approve the GDD §5–7 proposal as written, including the provisional key bindings. |
| Q3 | Scale: 3 acts / 9 encounters, 3 roles, 3→18 slots? (§16.3) | M3–M5 | Yes. If behind, keep 9 shorter encounters rather than cutting encounters, to protect the 30-minute minimum. |
| Q4 | Include the defend-position objective (encounters 6 and 8)? (§16.3) | M4 | Yes, as one reusable objective. Fall back to eliminate-all if it slips. |
| Q5 | Evolution details: names, effects, "survived an encounter" threshold, same-role corpse, post-battle only, 2 slots? (§16.4) | M6 | Approve the GDD §10.1 proposal. Evolution stays secondary and cuttable. |
| Q6 | Was the necromancer a gravekeeper? (§16.5) | M3 art, story text | No gravekeeper framing. Keep him an unspecified persecuted man, which avoids art rework. |
| Q7 | Escape route and the army-release ending? (§16.5) | M5 | Border passage escape, followed by a short peaceful release of the army and an ending screen. |
| Q8 | Visual direction: pixel art or painterly, sprite sizes, palette? (§16.6) | M3 art (M1 uses placeholders) | Readable dark-fantasy pixel art at a fixed internal resolution scaled to 1080p, decided with the Art Director. |
| Q9 | Engine and platform: Emerald, Windows only? (§16.7) | M0 | Emerald via the starter, Windows only. No browser build. |
| Q10 | Healing: any in-combat healing, or only the between-encounter restore? | M2 | Only the between-encounter restore of player and ally health. |
| Q11 | Campaign Continue save between sessions? | M7 | Yes, a single checkpoint written when advancing between encounters. |
| Q12 | Do corpses persist for the whole encounter, and can the player raise after victory? | M1/M2 | Yes to both, as GDD §6 proposes. |
| Q13 | Hero tier? | none | Out of scope unless M8 finishes early. |
| Q14 | Repository visibility, given that paid art must stay out of public repos? | M0 | Private repo. Only CC0 or redistributable assets are committed. |
| Q15 | Music and SFX source (AI-generated, CC0 packs, or composed)? | M7 | CC0 or properly licensed SFX, with music decided by Ervin. Every source is logged for disclosure. |

## 5. Risks and cuts

**Risks.**
- **The core loop isn't fun at M1.** Mitigation: the fun gate on Jan 4–5, with time to iterate before content.
- **Crowd readability and traffic jams** with 18 or more allies. Mitigation: separation, stuck recovery, and silhouette contrast between factions.
- **Low-end iGPU performance.** Mitigation: profiling from M2 onward.
- **The 30-minute minimum.** Mitigation: timed playthroughs at M5 and M9. Don't pad with waiting.
- **Art throughput.** Mitigation: placeholders are acceptable until M8, and roles reuse silhouettes.
- **Rules still in draft.** Mitigation: recheck the final terms before submitting.
- **Trailer quality decides the community vote.** Mitigation: capture tools in M9 and time reserved for recording and editing on Jan 25–27.

**Cut order if behind** (from GDD §14):
1. Hero tier
2. Deferred general upgrades
3. Controller support
4. Browser build
5. Extra art and audio variants
6. Completion statistics
7. Veteran evolution, simplified or omitted with Director approval
8. Defend objective, replaced by eliminate-all
9. Continue save

**Minimum viable submission:**
- Windows ZIP
- Necromancer with soul bolt
- Corpses, Raise and binding capacity
- Autonomous allies with Recall and Assault
- Three roles
- Persistent army
- Retry
- Enough authored encounters, ending in the commander and the escape, to give at least 30 minutes of substantive play with a clear beginning and end
- Readable HUD and menus
- Credits and AI disclosure
- A trailer of at least 60 s with at least 30 s of unedited gameplay

## 6. Logging and compliance

- The timestamped development log is kept at `/workspace/asmon-jam/jam-log.md`.
- The AI tool disclosure is kept at `/workspace/asmon-jam/ai-disclosure.md`.
- Both get a line for this planning work. Keep dated evidence (commits, builds, notes) in case organizers ask for development records.
