# Changelog

Format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Versions follow [SemVer](https://semver.org/).

## [Unreleased]

## [0.0.1] - unreleased

### Added
- Project scaffold: CMake + Ninja, MinGW-w64 cross-build, static runtime (no MinGW DLLs needed).
- `Hitchrail.asi` that binds the Script Hook RDR2 exports at runtime (export names not yet confirmed against a real Script Hook RDR2 DLL), registers a script and writes `Hitchrail.log`: timestamp, mod version, `RDR2.exe` and Script Hook file versions, binding result, and an "alive" line.
- `Hitchrail.ini` with `MenuKey` and `LogLevel`.
- Native declarations generated from the public RDR3 native DB (`tools/gen_natives.py`).
- GitHub Actions build on every pull request; tagged builds attach the zip to a GitHub release.
