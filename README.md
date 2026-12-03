# Hitchrail

A virtual stable for **Red Dead Redemption 2 Story Mode**. Store the horse you are riding in a file, bring any stored horse back later at a stable. There is no cap on how many you keep, and the game's own four-slot stable is never touched.

> **Status: 0.1.0-m1, pre-release.** The menu opens at a stable and the storage file works, but **storing and retrieving horses is not implemented yet** (planned for v0.1). See the [CHANGELOG](CHANGELOG.md) and the milestones in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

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

Walk up to a stable (on foot, not in a mission or cutscene, not wanted) and press `F7`, or use the **Hitchrail stable** prompt that appears near the stable. Arrow keys or D-pad to move, Enter or A to select, Esc, Backspace or B to go back. Away from a stable the key shows a short notice instead. "Store current horse" is greyed out and "Stored horses" only shows the count for now; they arrive in later versions.

## Settings

You can change everything in the game: stable menu > **Settings**. Left/Right (or D-pad) changes a value, Enter saves, Esc/B cancels. Changes apply at once and are written to `Hitchrail.ini`, which keeps your comments.

`Hitchrail.ini` is created on first start; you can also edit it by hand. Values outside the limits are moved to the nearest allowed value and a warning goes to `Hitchrail.log`.

| Key | Allowed | Default |
| --- | --- | --- |
| `MenuKey` | `F7`, `F8`, `F9`, `F10`, `F11` (F6 is the game's photo mode) | `F7` |
| `StableRadius` | 5 to 50 metres, steps of 5 | `30` |
| `MaxStoredHorses` | 10 to 100, steps of 10; Store is refused when full | `50` |
| `Profile` | Name of the active profile (see below); change it in Settings | `Playthrough 1` |
| `ShowPrompt` | `1` shows the "Hitchrail stable" prompt, `0` hides it | `1` |
| `LogLevel` | `Error`, `Warn`, `Info`, `Debug` | `Info` |

The limits live in `src/Limits.h`; forks may change them.

## Profiles: one stable per playthrough

The game gives mods no way to tell save slots apart, so you choose. Each profile is a separate stable file, `Hitchrail\stable_<name>.json`, and the menu header shows the active one ("Horses - Playthrough 2").

- **Start a fresh playthrough:** stable menu > **Settings** > **Profile**, press Right until it says "New profile...", press Enter. This creates "Playthrough 2" (then 3, ...) with an empty stable and switches to it at once. Up to 10 profiles.
- **Switch back:** Settings > Profile, Left/Right to the profile, Enter.
- **Delete a profile:** not in the menu. Close the game and delete `Hitchrail\stable_<name>.json` (and its `.bak`). Profile names are automatic for now (no rename).
- **Upgrading:** an old `Hitchrail\stable.json` is renamed to `stable_playthrough-1.json` on first start.

## Report bugs

**Use [GitHub Issues](../../issues), not Nexus.** Nexus is only a download mirror and nobody reads the comments there. Attach `Hitchrail.log`; the issue forms ask for it.

## Build from source

See [CONTRIBUTING.md](CONTRIBUTING.md).

## Licence

[MIT](LICENSE). Bundles [nlohmann/json](third_party/nlohmann/LICENSE.MIT) (MIT). Hitchrail does not contain or redistribute the Script Hook RDR2 SDK.
