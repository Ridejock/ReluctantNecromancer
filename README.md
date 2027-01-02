# The Reluctant Necromancer

Asmongold Initiative Game Jam entry. A persecuted necromancer starts alone, fells Crown soldiers with a soul bolt, raises their corpses, and commands the undead that result.

Emerald is pinned to `0c7530b40cc4f6746c82bdea2abffc31b7125c70`. If you change that pin in `CMakeLists.txt`, change the workflow reference in `.github/workflows/ci.yml` to the same commit.

The jam build is Windows-only.

## Build on Windows

From a 64-bit Developer PowerShell for VS 2026, or an x64 Native Tools prompt:

```powershell
cd C:\Users\rid3t\source\repos\ReluctantNecromancer
cmake --preset release
cmake --build --preset release
ctest --test-dir build/release --output-on-failure -E "ReleasePackage"
.\build\release\bin\ReluctantNecromancer.exe
```

Package a ZIP:

```powershell
cmake --build --preset release --target package
python tools/check_package.py build/release/ReluctantNecromancer-0.1.0-windows-x64.zip
```

Use the `debug` preset in place of `release` for development.

Effects tuning and capture flags are in `docs/effects.md`. Protagonist sprite tuning and capture flags are in `docs/player-sprite.md`. Infantry sprite tuning and capture flags are in `docs/unit-sprites.md`. The approved Royal Commander and Royal Priestess idle and walk previews, with their own 64×64 cells, are also documented there. The Act I burial-ground tilemap loader and sort contract are in `docs/contracts/terrain.md`. Act I encounter files and tutorial text are in `docs/act1-and-tutorials.md`. Headless simulation tests do not need a window:

```powershell
.\build\release\bin\ReluctantNecromancerTests.exe
```

Everything in `assets/` and `data/` is distributed, so put only redistributable content there.
The Windows executable uses the static C/C++ runtime.

## Controls

| Input | Action |
|---|---|
| WASD | Move |
| Mouse | Aim |
| Left mouse | Soul bolt |
| Right mouse | Raise corpses around the cursor |
| Q | Assault at the cursor |
| E | Recall allies |
| F | Release the ally nearest the cursor (after victory only) |
| Enter | Continue to the next encounter after victory |
| Esc | Pause |
| R | Retry the encounter |
| F2 | Debug overlay |
| Tab | Toggle controls strip |
| F4 | Quit |
| F5 | Screenshot |
| F6 | Toggle screen shake |
| F7 | Reduce effects |
| F8 | Toggle ambient motes, fog and vignette |
| X | Dismiss the current tutorial prompt |
| T | Toggle tutorials (pause) |
| 1–7 | Replay a tutorial prompt (pause) |

The arena floor is the Act I burial-ground art-test map. Props y-sort with units and corpses. Terrain collision stays off in normal play. Start with --terrain-collision to try the selective playtest collision; F2 shows the solid ground footprints.

## Continuous integration

The workflow builds, tests and packages for Windows only. It uploads the ZIP as a workflow artifact
and never publishes to itch.io. CTest runs the headless simulation tests and the package check.
Any separate changes to Emerald must still pass Emerald's full CI, including macOS.

Record AI tools and reused assets in `CREDITS.md` as development proceeds.
