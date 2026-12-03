# Changelog

Format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Versions follow [SemVer](https://semver.org/).

## [Unreleased]

## [0.1.0-m1] - unreleased (M1, test build)

### Added
- `Context`: Story Mode, alive, on foot, player control on, no mission, not wanted, within `StableRadius` (default 15 m) of one of seven hard-coded stables. Every change is logged at Debug level.
- `Menu`: `MenuKey` opens a native-drawn menu only when Context allows it, otherwise a notice says why. Items: "Store current horse (coming soon)", "Stored horses (N)", "Close". Keyboard (arrows, Enter, Backspace) and controller (D-pad, A, B).
- `Storage`: `Hitchrail\stable.json`, schema 1, atomic write with `.bak`, loaded at startup with the count logged. Hidden `WriteTestRecord=1` debug flag.
- `SaveScope`: research result, single shared file (no reliable save-slot native).
- `StableRadius` in `Hitchrail.ini`.
- Host unit test for the JSON layer, run in CI.
- `docs/NATIVES.md`: every native used, control hashes, stable positions, save-slot findings.

### Verified
- M0 passed in game on RDR2 1.0.1491.50 / Script Hook RDR2 1.0.0.1: all seven Script Hook export names resolve.

## [0.0.2] - 2026-12-03

### Changed
- Script Hook RDR2 is now a **load-time** dependency instead of a runtime lookup. 0.0.1 looked for `ScriptHookRDR2.dll` with `GetModuleHandle` while the ASI loaded and did not find it (RDR2 1.0.1491.50). `Hitchrail.asi` now imports the seven Script Hook exports, so Windows loads Script Hook first.
- The import library is generated at build time from `src/scripthook/ScriptHookRDR2.def` with `dlltool`. Still no Script Hook SDK in the repo.
- `Hitchrail.log` starts with "starting" before anything else and reports the module path of `ScriptHookRDR2.dll` once the script thread runs.
- If a Script Hook export cannot be resolved, Windows refuses to load the ASI and no `Hitchrail.log` is written.

## [0.0.1] - never released

### Added
- Project scaffold: CMake + Ninja, MinGW-w64 cross-build, static runtime (no MinGW DLLs needed).
- `Hitchrail.asi` that binds the Script Hook RDR2 exports at runtime (replaced in 0.0.2), registers a script and writes `Hitchrail.log`: timestamp, mod version, `RDR2.exe` and Script Hook file versions, binding result, and an "alive" line.
- `Hitchrail.ini` with `MenuKey` and `LogLevel`.
- Native declarations generated from the public RDR3 native DB (`tools/gen_natives.py`).
- GitHub Actions build on every pull request; tagged builds attach the zip to a GitHub release.
