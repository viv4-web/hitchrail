# Hitchrail

A virtual stable for **Red Dead Redemption 2 Story Mode**. Store the horse you are riding in a file, bring any stored horse back later at a stable. There is no cap on how many you keep, and the game's own four-slot stable is never touched.

> **Status: 0.0.2, scaffold only.** This build loads, registers a script and writes `Hitchrail.log`. It does not store or retrieve horses yet. See the [CHANGELOG](CHANGELOG.md) and the milestones in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Requirements

- RDR2 on PC (Story Mode)
- [Script Hook RDR2](http://www.dev-c.com/rdr2/scripthookrdr2/) installed next to `RDR2.exe`

Hitchrail needs nothing else: no .NET, no Visual C++ runtime, no MinGW DLLs.

## Install

1. Download `Hitchrail-<version>.zip` from the [Releases](../../releases) page.
2. Copy `Hitchrail.asi` and `Hitchrail.ini` into the game folder, next to `RDR2.exe`.
3. Start the game in **Story Mode**. `Hitchrail.log` appears next to `RDR2.exe`. If it does not, Script Hook RDR2 is missing or does not match your game version, and Windows refused to load Hitchrail.

## Uninstall

Delete `Hitchrail.asi`, `Hitchrail.ini`, `Hitchrail.log`, `Hitchrail.old.log` and the `Hitchrail` folder (once it exists) from the game folder. Hitchrail never edits your save file.

## Story Mode only. Remove before going Online

Mods can get an account banned in RDR Online. **Delete `Hitchrail.asi` (and Script Hook RDR2) before you play Online.** Hitchrail is not built for, tested on or supported in Online or RedM.

## Settings

`Hitchrail.ini` is created on first start. `MenuKey` (default `F6`) and `LogLevel` (`Error`, `Warn`, `Info`, `Debug`).

## Report bugs

**Use [GitHub Issues](../../issues), not Nexus.** Nexus is only a download mirror and nobody reads the comments there. Attach `Hitchrail.log`; the issue forms ask for it.

## Build from source

See [CONTRIBUTING.md](CONTRIBUTING.md).

## Licence

[MIT](LICENSE). Bundles [nlohmann/json](third_party/nlohmann/LICENSE.MIT) (MIT). Hitchrail does not contain or redistribute the Script Hook RDR2 SDK.
