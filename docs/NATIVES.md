# Natives used by Hitchrail

Every native Hitchrail calls gets a row here, with what happened when it was tried in game. Hashes come from the generated `src/natives/natives.h` (RDR3 native DB, commit `e8558ab99c7e990edd7200a348379d6880c14f96`). "untested" means it compiles and is called, but nobody has confirmed the result in game yet. Update the last column from `Hitchrail.log`.

## Script Hook RDR2 exports

Confirmed on **RDR2 1.0.1491.50 / Script Hook RDR2 1.0.0.1** (Steam, M0 test, 2026-12-03): all seven decorated names resolve, the ASI loads, registers a script and the script thread runs.

| Export | Decorated name | Result |
| --- | --- | --- |
| `scriptRegister` | `?scriptRegister@@YAXPEAUHINSTANCE__@@P6AXXZ@Z` | verified |
| `scriptUnregister` | `?scriptUnregister@@YAXPEAUHINSTANCE__@@@Z` | verified |
| `scriptWait` | `?scriptWait@@YAXK@Z` | verified |
| `nativeInit` | `?nativeInit@@YAX_K@Z` | verified |
| `nativePush64` | `?nativePush64@@YAX_K@Z` | verified |
| `nativeCall` | `?nativeCall@@YAPEA_KXZ` | verified |
| `getGlobalPtr` | `?getGlobalPtr@@YAPEA_KH@Z` | verified (resolved; not called yet) |

## Natives

| Native | Hash | Used for | Tested result |
| --- | --- | --- | --- |
| `NETWORK::NETWORK_IS_SESSION_STARTED` | `0x9DE624D2FC4B603F` | Context: Story Mode check (false in Story Mode) | untested |
| `NETWORK::NETWORK_IS_IN_SESSION` | `0xCA97246103B63917` | Context: Story Mode check (false in Story Mode) | untested |
| `PLAYER::PLAYER_ID` | `0x217E9DC48139933D` | Context: player handle | untested |
| `PLAYER::PLAYER_PED_ID` | `0x096275889B8E0EE0` | Context: player ped | untested |
| `ENTITY::IS_ENTITY_DEAD` | `0x7D5B1F88E7504BBA` | Context: not while dead | untested |
| `PLAYER::IS_PLAYER_CONTROL_ON` | `0x7964097FCE4C244B` | Context: cutscene / scripted sequence proxy (no cutscene natives in the DB) | untested |
| `MISC::GET_MISSION_FLAG` | `0xB15CD1CF58771DE1` | Context: mission check (script-set flag; meaning in RDR2 unconfirmed) | untested |
| `PLAYER::GET_PLAYER_WANTED_LEVEL` | `0xABC532F9098BFD9D` | Context: not wanted | untested |
| `LAW::IS_LAW_INCIDENT_ACTIVE` | `0xAD401C63158ACBAA` | Context: not wanted (law incident running) | untested |
| `PED::IS_PED_ON_FOOT` | `0x01FEE67DB37F59B2` | Context: on foot | untested |
| `PED::IS_PED_ON_MOUNT` | `0x460BC76A0E10655E` | Context: on foot (not riding) | untested |
| `PED::IS_PED_IN_ANY_VEHICLE` | `0x997ABD671D25CA0B` | Context: on foot (not in a wagon or vehicle) | untested |
| `ENTITY::GET_ENTITY_COORDS` | `0xA86D5F069399F44D` | Context: player position, distance to the nearest stable | untested |
| `PAD::DISABLE_ALL_CONTROL_ACTIONS` | `0x5F4B6931816E599B` | Menu: freeze game input while the menu is open | untested |
| `PAD::IS_DISABLED_CONTROL_JUST_PRESSED` | `0x91AEF906BCA88877` | Menu: arrows/D-pad, Enter/A, Backspace/B | untested |
| `GRAPHICS::DRAW_RECT` | `0x405224591DF02025` | Menu: panel, highlight, notice background | untested |
| `UIDEBUG::_BG_SET_TEXT_SCALE` | `0xA1253A3C870B6843` | Menu: text size | untested |
| `UIDEBUG::_BG_SET_TEXT_COLOR` | `0x16FA5CE47F184F1E` | Menu: text colour | untested |
| `UIDEBUG::_BG_DISPLAY_TEXT` | `0x16794E044C9EFB58` | Menu: draw one line of text | untested |
| `MISC::VAR_STRING` | `0xFA925AC00EB830B9` | Menu: plain text to game string, called by hand as VAR_STRING(10, "LITERAL_STRING", text) | untested |

## Control hashes (menu input)

Passed to `PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, hash)`. These are the frontend controls, so one hash covers keyboard and controller. Source: [femga/rdr3_discoveries, Controls/README.md](https://github.com/femga/rdr3_discoveries/blob/477aaaccadb7f0c042286611d9939009636cff12/Controls/README.md) at commit `477aaaccadb7f0c042286611d9939009636cff12`.

| Control | Hash | Keyboard | Controller | Tested result |
| --- | --- | --- | --- | --- |
| `INPUT_FRONTEND_UP` | `0x6319DB71` | Arrow Up | D-pad up | untested |
| `INPUT_FRONTEND_DOWN` | `0x05CA7C52` | Arrow Down | D-pad down | untested |
| `INPUT_FRONTEND_ACCEPT` | `0xC7B5340A` | Enter | A | untested |
| `INPUT_FRONTEND_CANCEL` | `0x156F7119` | Backspace | B | untested |

| `INPUT_FRONTEND_LEFT` | `0xA65EBAB4` | Arrow Left | D-pad left | untested |
| `INPUT_FRONTEND_RIGHT` | `0xDEB34313` | Arrow Right | D-pad right | untested |
| `INPUT_FRONTEND_PAUSE_ALTERNATE` | `0x4A903C11` | Esc | | untested (Esc is also read with `GetAsyncKeyState`) |
| `INPUT_CONTEXT_B` | `0x3B24C470` | F | B | the "Hitchrail stable" prompt control, untested |

The menu key itself (`MenuKey`, default F7) is read with the Win32 `GetAsyncKeyState`, only while the game window has focus.

## Save slots (research, M1; profiles in M1.2)

**Question:** can a script tell which save slot is loaded, so each playthrough gets its own stable file?

**Finding: no reliable native found.** What the DB (commit `e8558ab`) offers:

- `SAVE::SAVEGAME_*` (`SAVEGAME_SAVE_SP`, `SAVEGAME_IS_SAVE_PENDING`, `_SAVEGAME_GET_INT/FLOAT/BOOL/TEXT_LABEL_*`): trigger a save, report that one is pending or failed, and read variables the game's own scripts stored. Nothing returns a slot or profile id.
- `MISC::_GET_STATUS_OF_SAVEGAME_OPERATION`: status of a save operation only.
- `PLAYER::GET_PLAYER_NAME`, `_GET_HAS_PLAYER_DISCOVERED_CHARACTER_NAME_SP`, `GET_TARGET_CHARACTER_NAME_*`: names and "discovered" flags, not per-slot ids.
- `NETWORK::*` ids (`GET_UNIQUE_INT_FOR_PLAYER`, session and instance ids): multiplayer, meaningless in Story Mode.
- Nothing under `STATS`, `PERSISTENCE`, `PERSCHAR` or `DLC` mentions a slot.

**Decision (M1.2, superseding the single shared file):** manual profiles, one `stable_<slug>.json` per playthrough, chosen in Settings. No automatic save detection. See docs/ARCHITECTURE.md, "Profiles".

## Stable positions (Context)

`src/data/Stables.h` hard-codes seven positions, from the stable-hand NPC coordinates in [rexshack-redm/rsg-horses](https://github.com/rexshack-redm/rsg-horses) `shared/config.lua` at commit `9f4885a472592042b3b11bdb2372ec5efb3635d2` (a RedM resource; RedM uses the game's own world coordinates). Only numbers were taken, no code. Which towns have a Story Mode stable comes from [PowerPyx](https://www.powerpyx.com/red-dead-redemption-2-stables-locations/): Valentine, Strawberry, Emerald Ranch, Van Horn, Saint Denis, Blackwater, Tumbleweed.

| Stable | x | y | z |
| --- | --- | --- | --- |
| Valentine | -360.00 | 781.00 | 116.00 |
| Strawberry | -1817.10 | -568.64 | 155.98 |
| Emerald Ranch | 1393.46 | 353.09 | 87.63 |
| Van Horn | 2968.86 | 792.97 | 51.40 |
| Saint Denis | 2512.28 | -1457.33 | 46.31 |
| Blackwater | -876.85 | -1365.55 | 43.53 |
| Tumbleweed | -5514.81 | -3040.25 | -2.39 |

**Untested except Valentine.** Valentine was corrected from the M1 test log (player used the stable at (-359.94, 781.18, 116.21); refused at (-355.42, 780.53) with 15 m). The others still mark the stable-hand as listed by rsg-horses, which was ~12 m off in Valentine, so expect corrections. `StableRadius` default is 30 m. Whenever the menu key is refused, `Hitchrail.log` prints the player position and the distance to the nearest stable; use that to correct entries or the radius.

## Text and drawing

Text is drawn the way the game's own scripts do it (changed in M1.3 after the M1.1 test): `SET_TEXT_SCALE(scale, scale)` (`0x4170B650590B3B00`, called by hand, not in the pinned DB commit; hash from the RDR2Mods native DB and scripthookrdr2dotnet `Console.cs`, Zlib), `HUD::_SET_TEXT_COLOR` (`0x50A41AD966910F03`), `MISC::VAR_STRING(10, "LITERAL_STRING", text)` (`0xFA925AC00EB830B9`) and `HUD::_DISPLAY_TEXT(text, x, y)` (`0xD79334A4BB99BAD1`), x and y in 0..1 screen fractions. **Finding (in game, M1.1):** the `UIDEBUG::_BG_DISPLAY_TEXT` path printed font tags literally (`<FONT FACE='$title1'>HITCHRAIL</FONT>`); it does not parse RDR2 text markup. The `_DISPLAY_TEXT` path is the one the community uses with markup (a RDR2Mods forum thread on changing the draw-text font wraps the string in `<FONT ...>` tags for it). **Second finding (in game, M1.3):** the `_DISPLAY_TEXT` path printed the tags literally too, so neither text path parses `<FONT FACE=...>` here (or the face names are wrong and the game prints the whole tag). From M1.4 the menu sends plain text only; `FontTitle`, `FontHeader` and `FontBody` in `Hitchrail.ini` are empty by default and a non-empty value turns tags back on as an unverified experiment.

**No native for a per-draw font or for turning wrapping off exists in the pinned DB** (searched `TEXT_FONT`, `TEXT_STYLE`, `WRAP`, `JUSTIF`, `CENTRE`: only `_SET_TEXT_COLOR`, `_DISPLAY_TEXT`, `_BG_*` text natives). The game wraps text at the screen edge, so every string is one short line fitted to its box and hints are kept well inside the screen.

There is no text-measuring native (scripthookrdr2dotnet's own `GetTextLength` just returns the string length). Alignment and fitting use a conservative estimate, `layout::kCharPx` = 34 design pixels per glyph at scale 1 (`Layout.h`, host-tested): text is shrunk to fit its box and, if it still does not fit, cut with "...". Sizes are first guesses; tune from the screenshot.

### Screen size

`GRAPHICS::GET_SCREEN_RESOLUTION` returned 1280x720 on a 2560x1440 game. The menu now takes the aspect ratio from the game window's client rect (`GetClientRect`, USER32) and logs both. Layout uses 0..1 fractions, so only the aspect matters.

## Cutscenes

The DB has no `CUTSCENE` namespace. Context treats "player control is off" (`IS_PLAYER_CONTROL_ON` false) as "in a cutscene or scripted sequence". Untested; it may also be false in other moments, and `GET_MISSION_FLAG` may not mean what its name suggests in RDR2. The Debug log shows every flag change.

## M1.1 additions

### Game textures used (all drawn at runtime from the game; none shipped)

| Dictionary | Texture | Used for | Verified in game |
| --- | --- | --- | --- |
| `generic_textures` | `menu_header_1a` | header frame (white double line, ornate corners) | untested |
| `generic_textures` | `selection_box_bg_1d` | row backgrounds and hint backgrounds (tinted dark) | untested |
| `menu_textures` | `divider_line` | thin white divider above the description | loaded in M1.1 test (dictionary); name drawn, visible |
| `generic_textures` | `selection_arrow_left`, `selection_arrow_right` | value arrows on the selected Settings row (replace the old `<` `>` characters) | untested |

Names come from the femga/rdr3_discoveries texture lists (`useful_info_from_rpfs/textures/menu_textures`, commit 477aaaccadb7f0c042286611d9939009636cff12). If a dictionary does not load in 3 s, the matching part is drawn with plain rectangles; the log says "texture dictionary ... did not load". A texture *name* that does not exist in a loaded dictionary cannot be detected (no usable native), so it draws nothing and logs nothing; check the menu visually. The red selection outline is four `DRAW_RECT` bars, not a texture (no verified red outline texture was found). No controller button glyph texture was found, so controller hints use the letters `[A]` / `[B]`.

| Native | Hash | Use |
| --- | --- | --- |
| `TXD::REQUEST_STREAMED_TEXTURE_DICT` | `0xC1BA29DF5631B0F8` | load a dictionary |
| `TXD::HAS_STREAMED_TEXTURE_DICT_LOADED` | `0x54D6900929CCF162` | wait for it |
| `TXD::SET_STREAMED_TEXTURE_DICT_AS_NO_LONGER_NEEDED` | `0x4ACA10A91F66F1E2` | release on close |
| `GRAPHICS::DRAW_SPRITE` | `0xC9884ECADE94CB34` | draw a texture |
| `GRAPHICS::GET_SCREEN_RESOLUTION` | `0x66773C92835D0909` | scale the layout |
| `PAD::IS_USING_KEYBOARD_AND_MOUSE` | `0xA571D46727E2B718` | keyboard or controller hints |
| `HUD::_UI_PROMPT_REGISTER_BEGIN` / `_SET_CONTROL_ACTION` / `_SET_TEXT` / `_REGISTER_END` / `_SET_ENABLED` / `_SET_VISIBLE` / `_IS_JUST_PRESSED` / `_DELETE` | see `natives.h` | the "Hitchrail stable" prompt (untested) |
| `PED::GET_PED_NEARBY_PEDS`, `ENTITY::GET_ENTITY_MODEL`, `ENTITY::DOES_ENTITY_EXIST` | see `natives.h` | find the stable-hand ped (untested) |

### Fonts

Text uses the game's font tags: `<FONT FACE='$title1'>...</FONT>`, drawn through `_DISPLAY_TEXT` (see Text and drawing). An empty Font* INI value means no tag and the default font. The exact tag names (`$title1`, `$title2`, `$body`) are **unverified guesses** from memory of community scripts; no source was found to confirm them. If the game ignores a tag the text shows in the default font (or the tag text shows); change `FontTitle`, `FontHeader`, `FontBody` in `Hitchrail.ini` (empty value = default font), or set `PlainMenu=1`.

### Stable-hand model

`U_M_M_BwmStablehand_01`, hash `0xA27B73FE` (scripthookrdr2dotnet PedHash list, Zlib). A RedM stable config (docs.jumpon-studios.com/RedM/stable.md) uses this model for the Valentine, Saint Denis, Strawberry, Blackwater, Tumbleweed and Emerald stables; other towns are unchecked. Detection is untested; the log line `context: stable position source is 'stablehand' ...` or `'table'` shows what happened.

### GET_MISSION_FLAG

The DB has no description for `GET_MISSION_FLAG` / `SET_MISSION_FLAG`. In the M1 test the flag went false -> true in free roam near Valentine's stable, so it is not a reliable "on a mission" signal. It is now debounced (must stay true 5 s); raw changes are logged at Info with the player position. Not resolved: collect more logs. The 5 s debounce only filters short blips; if the flag stays true in free roam the menu is still refused as "Not during a mission".
