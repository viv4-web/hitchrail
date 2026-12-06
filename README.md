# Hitchrail

A virtual stable for **Red Dead Redemption 2 Story Mode**. The game keeps only four horses. Hitchrail keeps the rest: when you move your saddle to another horse, the horse you took it off can be stored at Hitchrail and taken out again later. You can keep up to 100 (default 50, see Settings). The game's own four-slot stable and your save file are never touched.

> **Version 1.0.1.** Tested in game on RDR2 1.0.1491.50 with Script Hook RDR2 1.0.0.1. **Back up your save files before you try it** (see below). A picture-by-picture walkthrough is in the [tutorial](https://buildplanner.net/hitchrail/). See the [CHANGELOG](CHANGELOG.md) and the milestones in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Compatibility

- **Story Mode only.** Hitchrail does nothing in Red Dead Online.
- **After a Rockstar update**, wait for an updated ScriptHookRDR2 before you play with mods. Hitchrail itself reads two game values to tell whether the stables are open; they are known only for RDR2.exe 1.0.1491.50, so on any other game version that check is skipped (one warning in `Hitchrail.log`) and Hitchrail works from the start of the game.

## Requirements

- RDR2 on PC (Story Mode)
- [Script Hook RDR2](http://www.dev-c.com/rdr2/scripthookrdr2/) installed next to `RDR2.exe`

Hitchrail needs nothing else: no .NET, no Visual C++ runtime, no MinGW DLLs.

## Install

1. Install [Script Hook RDR2](http://www.dev-c.com/rdr2/scripthookrdr2/) next to `RDR2.exe` (see Requirements).
2. Download `Hitchrail-<version>.zip` from the [Releases](../../releases) page (or from [Nexus Mods](https://www.nexusmods.com/reddeadredemption2/mods/12124), a download mirror).
3. Copy `Hitchrail.asi` into the game folder, next to `RDR2.exe`. `Hitchrail.ini` is optional: Hitchrail writes its own on first start. The zip carries it as `Hitchrail.ini.example` so an update never overwrites your settings; to edit the settings by hand, copy the example to `Hitchrail.ini` in the game folder (or just use the in-game Settings).
4. Start the game in **Story Mode**. `Hitchrail.log` appears next to `RDR2.exe`. If it does not, Script Hook RDR2 is missing or does not match your game version, and Windows refused to load Hitchrail.

## Uninstall

Delete `Hitchrail.asi`, `Hitchrail.ini`, `Hitchrail.ini.example`, `Hitchrail.log`, `Hitchrail.old.log` and the `Hitchrail` folder (it holds your stored horses) from the game folder. Hitchrail never edits your save file.

## Story Mode only. Remove before going Online

Mods can get an account banned in RDR Online. **Delete `Hitchrail.asi` (and Script Hook RDR2) before you play Online.** Hitchrail is not built for, tested on or supported in Online or RedM.

## Back up your saves first

Hitchrail never edits your save file, but it deletes and spawns horses in the live game. **Copy your save folder (`Documents\Rockstar Games\Red Dead Redemption 2\Profiles\...`) somewhere safe before you use it**, and use it on a backup save at first. A stored horse's record is written before the horse is removed, and a failed store puts everything back.

## How it works: rotation

The game owns four horse slots and Hitchrail never changes them. Hitchrail stores only a **temporary** horse: the one you just took your saddle off, or a horse you rode that is not yours (a stolen one, say). So:

1. Ride a horse you want to keep (a stolen one, say) and move your saddle onto it in the game. Your old horse is no longer yours; the game now treats it as a temporary horse.
2. Walk into the stable and use **Store at Hitchrail**. The horse walks toward the stablehand, fades and is stored. Or just ride away: when you are more than 50 m from the horse that wore your saddle, it is stored automatically (**Auto-store** in Settings, on by default; skipped during missions, cutscenes and wanted levels).
3. Later, **Stored horses > Take out** puts it beside the stablehand, unsaddled, walking toward you. Put your saddle on it in the game and it is yours again, in the game's own slots; Hitchrail then drops its record, so a horse is never both in the game and at Hitchrail.

Rules: the horse you are saddled on and any other horse are refused ("Move your saddle to another horse first." / "Only your temporary horse can be stored."). Saddle and tack are never stored, so a taken-out horse comes back bare.

## Using it

Inside or at the stable (on foot, within about 10 m of the stablehand, not in a mission or cutscene, not wanted) a **Hitchrail** prompt group appears with two prompts: **Store at Hitchrail** (F, only when a horse you just took your saddle off is within 15 m) and **Stored horses** (R). You can also press `F7` to open the menu (arrow keys or D-pad, Enter or A to select, Esc, Backspace or B to go back). Since rot5 it opens anywhere except online, dead or in a cutscene; away from a stable, mounted, in a mission or while the story gate is closed it shows Settings only (Store, Stored horses and Take out need a stable).

- **Store at Hitchrail:** as above. If anything fails the horse stays and you see why. Hitchrail holds up to **Max stored horses** (Settings, default 50).
- **Stored horses:** your horses named by breed and coat ("Morgan - Bay"; a second horse with the same look reads "(2)"), all in one text size (very long names are cut with "..."; the description line at the bottom has the full name and "stored <date>" or "out now"). Pick one, then **Take out**: the horse appears on the ground outside, near the stablehand, with the look it was stored with (unverified, see the CHANGELOG). Bonding level cannot be read, but the attribute values that follow it (index 7 looks like the bond) are stored and written back at take out and after saddling (untested). A taken-out horse that you never saddle and that disappears goes back to "stored" (also after a restart of the game).
- **Auto-store:** see above; Settings > Auto-store.
- **Story gate:** the game's stables open in Chapter 2. Since rot5 Hitchrail stays out of the way until then: no prompts, store, take-out or auto-store, and F7 shows "Stables aren't open yet" with Settings only. Hitchrail reads two values from the game to tell (`StoryGateDetector=on`, the default; see docs/NATIVES.md). It only knows them for RDR2.exe **1.0.1491.50**: on any other game version the check is skipped (one warning in the log) and Hitchrail always works. `StoryGateDetector=off` also skips it.
- Only with `DebugMenu=1` in `Hitchrail.ini` (default `0`, for testing): **Dump script globals** (writes Hitchrail\globals_*.txt over a few frames, the menu line shows the progress), **Log story state**, **Log nearby horses** (also Ctrl+menu key; it logs the owner and stolen flags), **Clear stored horses** (asks first), Settings > **Ignore story gate**.

What is kept: the model (breed), its components other than saddle and tack, the exact look (every asset layer with its tints, since 0.1.0-rot2; older records keep a random coat on take-out), and gender. A horse taken out of Hitchrail may come back with a different gender (the game can't set it when re-creating the horse). **Not kept yet:** the name you gave the horse (no way to read it was found, so the breed name is used), bonding level, stats, cores, saddlebag contents.

## Settings

You can change everything in the game: menu > **Settings**. Left/Right (or D-pad) changes a value, Enter saves, Esc/B cancels. Changes apply at once and are written to `Hitchrail.ini`, which keeps your comments.

`Hitchrail.ini` is created on first start; you can also edit it by hand. Values outside the limits are moved to the nearest allowed value and a warning goes to `Hitchrail.log`.

| Key | Allowed | Default |
| --- | --- | --- |
| `MenuKey` | `F7`, `F8`, `F9`, `F10`, `F11` (F6 is the game's photo mode) | `F7` |
| `StableRadius` | 5 to 50 metres, steps of 5 | `30` |
| `MaxStoredHorses` | 10 to 100, steps of 10; Store is refused when full | `50` |
| `AutoStore` | `1` stores a former saddle horse when you are more than 50 m away, `0` turns that off | `1` |
| `StoryGateDetector` | `on` follows the game, `off` never locks, `shadow` only logs (test mode); a missing key means `on` | `on` |
| `DebugMenu` | `1` shows the Debug items and Ctrl+menu key (testing) | `0` |
| `IgnoreStoryGate` | Testing only, needs `DebugMenu=1`: `1` ignores the "stables not open yet" check | `0` |
| `Profile` | Name of the active profile (see below); change it in Settings | `Playthrough 1` |
| `ShowPrompt` | `1` shows the stablehand prompts, `0` hides them | `1` |
| `LogLevel` | `Error`, `Warn`, `Info`, `Debug` | `Info` |

The limits live in `src/Limits.h`; forks may change them.

## Profiles: one stable per playthrough

The game gives mods no way to tell save slots apart, so you choose. Each profile is a separate stable file, `Hitchrail\stable_<name>.json`, and the menu header shows the active one ("Horses - Playthrough 2").

- **Start a fresh playthrough:** menu > **Settings** > **Profile**, press Right until it says "New profile...", press Enter. This creates "Playthrough 2" (then 3, ...) with an empty stable and switches to it at once. Up to 10 profiles.
- **Switch back:** Settings > Profile, Left/Right to the profile, Enter.
- **Delete a profile:** not in the menu. Close the game and delete `Hitchrail\stable_<name>.json` (and its `.bak`). Profile names are automatic for now (no rename).
- **Upgrading:** an old `Hitchrail\stable.json` is renamed to `stable_playthrough-1.json` on first start.

## Known limitations

- A horse taken out of Hitchrail may come back with a different gender (the game can't set it when re-creating the horse).
- Long breed-and-coat names in Stored horses are cut with "..." (the description line at the bottom has the full name).
- The story gate (Hitchrail waits until the game's stables open in Chapter 2) works only on RDR2.exe 1.0.1491.50; on any other game version it is skipped.
- A stolen horse you only rode is not auto-stored (auto-store watches only the horse that wore your saddle); store it by hand.
- A mission, cutscene or wanted level that interrupts an auto-store makes Hitchrail forget that horse; store it by hand. (A re-check after the mission is planned for 1.0.2.)
- Stables other than Valentine and Emerald Ranch have not been tested in game.
- Story Mode only.

## Report bugs

**Use [GitHub Issues](../../issues), not Nexus.** Nexus is only a download mirror and nobody reads the comments there. Attach `Hitchrail.log`; the issue forms ask for it.

## Build from source

See [CONTRIBUTING.md](CONTRIBUTING.md).

## Credits

Hitchrail is built on the work of others. Thank you.

- **[Script Hook RDR2](http://www.dev-c.com/rdr2/scripthookrdr2/)** by Alexander Blade: the plugin loader and native interface Hitchrail runs on (required, not included; its SDK is not used or redistributed).
- **[alloc8or/rdr3-nativedb-data](https://github.com/alloc8or/rdr3-nativedb-data)**: the RDR3 native database (names, hashes, signatures) that `src/natives/natives.h` is generated from. The repository states no licence.
- **[femga/rdr3_discoveries](https://github.com/femga/rdr3_discoveries)**: input control hashes and the menu texture names. The repository states no licence.
- **[ScriptHookRDR2DotNet](https://github.com/slipzdev/ScriptHookRDR2DotNet)** (originally by crosire, Zlib licence): the ped model name list (1690 names) used for horse breed and coat labels.
- **[rexshack-redm/rsg-horses](https://github.com/rexshack-redm/rsg-horses)** (GPL-3.0): only the seven stable-hand map coordinates were read (game-world facts); no code was copied. Which towns have a Story Mode stable: [PowerPyx](https://www.powerpyx.com/).
- **[nlohmann/json](https://github.com/nlohmann/json)** by Niels Lohmann (MIT): compiled into `Hitchrail.asi`.

The licence texts that require a notice (nlohmann/json, Zlib) are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md), which is also in the zip. Details per source: [docs/NATIVES.md](docs/NATIVES.md).

## Licence

[MIT](LICENSE). Bundles [nlohmann/json](third_party/nlohmann/LICENSE.MIT) (MIT); see Credits. Hitchrail does not contain or redistribute the Script Hook RDR2 SDK.
