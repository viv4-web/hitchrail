# Hitchrail

A virtual stable for **Red Dead Redemption 2 Story Mode**. Store the horse you are riding in a file, bring any stored horse back later at a stable. There is no cap on how many you keep, and the game's own four-slot stable is never touched.

> **Status: 0.1.0-m1, pre-release.** The menu opens at a stable and the storage file works, but **storing and retrieving horses is not implemented yet** (planned for v0.1). See the [CHANGELOG](CHANGELOG.md). It does not store or retrieve horses yet. See the [CHANGELOG](CHANGELOG.md) and the milestones in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Requirements

- RDR2 on PC (Story Mode)
- [Script Hook RDR2](http://www.dev-c.com/rdr2/scripthookrdr2/) installed next to `RDR2.exe`

Hitchrail needs nothing else: no .NET, no Visual C++ runtime, no MinGW DLLs.

## Install

1. Download `Hitchrail-<version>.zip` from the [Releases](../../releases) page.
2. Copy `Hitchrail.asi` and `Hitchrail.ini` into the game folder, next to `RDR2.exe`.
3. Start the game in **Story Mode**. `Hitchrail.log` appears next to `RDR2.exe`. If it does not, Script Hook RDR2 is missing or does not match your game version, and Windows refused to load Hitchrail.

## Uninstall

Delete `Hitchrail.asi`, `Hitchrail.ini`, `Hitchrail.log`, `Hitchrail.old.log` and the `Hitchrail` folder (it holds your stored horses) from the game folder. Hitchrail never edits your save file.

## Story Mode only. Remove before going Online

Mods can get an account banned in RDR Online. **Delete `Hitchrail.asi` (and Script Hook RDR2) before you play Online.** Hitchrail is not built for, tested on or supported in Online or RedM.

## Using it (current build)

Walk up to a stable (on foot, not in a mission or cutscene, not wanted) and press `F6`. Arrow keys or D-pad to move, Enter or A to select, Backspace or B to close. Away from a stable the key shows a short notice instead. The menu items are placeholders for now.

## Settings

`Hitchrail.ini` is created on first start. `MenuKey` (default `F6`), `StableRadius` (metres, default `15`) and `LogLevel` (`Error`, `Warn`, `Info`, `Debug`).

## Report bugs

**Use [GitHub Issues](../../issues), not Nexus.** Nexus is only a download mirror and nobody reads the comments there. Attach `Hitchrail.log`; the issue forms ask for it.

## Build from source

See [CONTRIBUTING.md](CONTRIBUTING.md).

## Licence

[MIT](LICENSE). Bundles [nlohmann/json](third_party/nlohmann/LICENSE.MIT) (MIT). Hitchrail does not contain or redistribute the Script Hook RDR2 SDK.
