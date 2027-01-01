# Generic Emerald starter

This folder was prepared before the Asmongold Initiative Game Jam on December 31, 2026.
It contains only Emerald's existing "Hello, Emerald!" example, build configuration,
Windows packaging, and license notices. It has no game content and no history from another game.
Copy this folder into a new repository after the jam starts at 10:00 PM PT on December 31, 2026,
and replace `src/main.cpp` with the new game.

Emerald itself is pinned to `0c7530b40cc4f6746c82bdea2abffc31b7125c70`.
If you change that pin in `CMakeLists.txt`, change the workflow reference in
`.github/workflows/ci.yml` to the same commit.

## Build on Windows

From the CMake extension, a 64-bit Developer PowerShell, or an x64 Native Tools prompt:

```powershell
cmake --preset release
cmake --build --preset release --target package
python tools/check_package.py build/release/JamGame-0.1.0-windows-x64.zip
```

Use the `debug` preset in place of `release` for development.

Everything in `assets/` and `data/` is distributed, so put only redistributable content there.
The Windows executable uses the static C/C++ runtime.

## Continuous integration

The workflow builds and packages for Windows only. It uploads the ZIP as a workflow artifact
and never publishes to itch.io. If Python 3 is available, CTest also creates and checks the ZIP.
Any separate changes to Emerald must still pass Emerald's full CI, including macOS.

Record AI tools and reused assets in `CREDITS.md` as development proceeds.
