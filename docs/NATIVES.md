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

`src/data/Stables.h` hard-codes seven positions, from the stable-hand NPC coordinates in [rexshack-redm/rsg-horses](https://github.com/rexshack-redm/rsg-horses) `shared/config.lua` at commit `9f4885a472592042b3b11bdb2372ec5efb3635d2` (a RedM resource; RedM uses the game's own world coordinates). Only numbers were taken, no code. Which towns have a Story Mode stable comes from [PowerPyx, Red Dead Redemption 2 Stables Locations](https://www.powerpyx.com/red-dead-redemption-2-stables-locations/) (Valentine, Strawberry, Emerald Ranch, Van Horn, Saint Denis, Blackwater, Tumbleweed).

| Stable | x | y | z | Verified in Story Mode |
| --- | --- | --- | --- | --- |
| Valentine | -352.00 | 770.00 (stablehand point -364, 796) | 116.00 | yes (positions and the ped model) |
| Strawberry | -1817.10 | -568.64 | 155.98 | no |
| Emerald Ranch | 1211.55 | -190.84 | 101.39 | position only: the player stood 7.5 m away (logs/emerald-stable.log); stablehand not seen yet |
| Van Horn | 2968.86 | 792.97 | 51.40 | no |
| Saint Denis | 2512.28 | -1457.33 | 46.31 | no |
| Blackwater | -876.85 | -1365.55 | 43.53 | no |
| Tumbleweed | -5514.81 | -3040.25 | -2.39 | no |

**1.0.0 bug, fixed in 1.0.1:** the Emerald Ranch row held (1393.46, 353.09), the rsg-horses entry `emeraldranch`, a RedM-only addition (different NPC model, `mp_de_u_f_m_doverhill_01`) and not a Story Mode stable. The real stable south of the town is the entry that config labels `rhodes`, (1211.55, -190.84, 101.39). The config also has `colter`. Neither is a Story Mode stable under that name: there is no Rhodes or Colter stable. Beecher's Hope (Epilogue) is not in the table: no evidence that it has a stable (rsg-horses has no entry, PowerPyx lists seven).

**Runtime detection (1.0.1).** `PED::GET_PED_NEARBY_PEDS` (works at Valentine) lists the peds around the player. A ped counts as the stablehand only with a known model (`S_M_M_LiveryWorker_01`, `0x8649EF17`; the rsg-horses model `U_M_M_BwmStablehand_01` is wrong for Valentine) AND within 250 m of a table stable point (`StableRules.h`: covers the RedM coordinate offsets, stops the same model elsewhere from making a stable). When found, the radius check uses the ped's position; the prompts use the nearer of the ped and the table's stablehand point (the ped wanders about 15 m). When no known model is found near a table point, the table point and the normal `StableRadius` apply, and when the menu key is refused for "not near a stable" (and for "Log nearby horses") `Hitchrail.log` lists every ped within 60 m with its model at Info level, so a stable with another model can be added. There is no native to list map blips in the pinned DB (only `GET_BLIP_COORDS` and `GET_BLIP_FROM_ENTITY`), so blip detection is not possible. `StableRadius` default is 30 m.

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

Text is plain by default: `FontTitle`, `FontHeader` and `FontBody` in `Hitchrail.ini` are empty and nothing is sent as markup. The tag syntax `<FONT FACE='NAME'>...</FONT>` is kept only as an opt-in experiment (a non-empty value turns it on); it printed literally in the M1.1 and M1.3 tests, so treat it as unverified and likely not working. No font-selecting native exists in the DB.

### Stable-hand model

`U_M_M_BwmStablehand_01`, hash `0xA27B73FE` (scripthookrdr2dotnet PedHash list, Zlib). A RedM stable config (docs.jumpon-studios.com/RedM/stable.md) uses this model for the Valentine, Saint Denis, Strawberry, Blackwater, Tumbleweed and Emerald stables; other towns are unchecked. Detection is untested; the log line `context: stable position source is 'stablehand' ...` or `'table'` shows what happened.

### GET_MISSION_FLAG

The DB has no description for `GET_MISSION_FLAG` / `SET_MISSION_FLAG`. In the M1 test the flag went false -> true in free roam near Valentine's stable, so it is not a reliable "on a mission" signal. It is now debounced (must stay true 5 s); raw changes are logged at Info with the player position. Not resolved: collect more logs. The 5 s debounce only filters short blips; if the flag stays true in free roam the menu is still refused as "Not during a mission".

## M2: store and retrieve (all UNTESTED in game)

None of these has been run in the game yet; every call and its result is logged at Debug (`snapshot:`, `remove:` and `retrieve:` lines), the full record at Info. The pinned native DB (commit e8558ab) is the only source for names and signatures.

| Native | Used for |
| --- | --- |
| `PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER`, `GET_MOUNT_OWNED_BY_PLAYER`, `_GET_ACTIVE_HORSE_FOR_PLAYER`, `_GET_TEMP_PLAYER_HORSE`, `_GET_PLAYER_OWNER_OF_MOUNT` | find the player's own horse and refuse a borrowed or unowned one (all five are logged) |
| `ENTITY::DOES_ENTITY_EXIST`, `IS_ENTITY_DEAD`, `GET_ENTITY_MODEL`, `GET_ENTITY_COORDS`, `GET_ENTITY_HEADING`, `SET_ENTITY_AS_MISSION_ENTITY` | checks, 10 m distance, keeping a spawned horse from despawning |
| `PED::_IS_THIS_MODEL_A_HORSE` | refuse anything that is not a horse |
| `PED::_GET_PED_META_OUTFIT_HASH` / `_EQUIP_META_PED_OUTFIT` | the horse's outfit (coat/look preset), stored in the record's `stats.outfit` |
| `PED::_GET_NUM_COMPONENTS_IN_PED`, `_GET_SHOP_ITEM_COMPONENT_AT_INDEX`, `_GET_CATEGORY_OF_COMPONENT_AT_INDEX` | read every component (saddle, blanket, mane, tail, ...) |
| `PED::_APPLY_SHOP_ITEM_TO_PED`, `_UPDATE_PED_VARIATION`, `_SET_RANDOM_OUTFIT_VARIATION` | dress the spawned horse (a ped from `CREATE_PED` stays invisible until it has an outfit) |
| `PED::IS_PED_MALE` | gender (log and store only; no native sets it) |
| `ATTRIBUTE::GET_ATTRIBUTE_RANK` / `GET_ATTRIBUTE_POINTS` (indices 0-9) | exploratory log lines looking for the bonding level (log only, restore is M4) |
| `STREAMING::REQUEST_MODEL`, `HAS_MODEL_LOADED`, `SET_MODEL_AS_NO_LONGER_NEEDED` | stream the model in |
| `PED::CREATE_PED`, `DELETE_PED`, `ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS`, `MISC::GET_GROUND_Z_FOR_3D_COORD` | spawn 4 m in front of the player, remove a stored horse |
| `PLAYER::_SET_PED_AS_SADDLE_HORSE_FOR_PLAYER`, `_SET_PLAYER_OWNS_MOUNT`, `_SET_PLAYER_MOUNT_STATE_ACTIVE`, `PED::SET_PED_OWNS_ANIMAL` | make the horse the player's own (whistle), then read it back to check |

### Gaps in the native DB

- **Horse name:** no native reads the name a player gave a horse (`SET_PED_NAME_DEBUG` only writes, and only in debug builds). A record's `name` is the breed label ("Arabian White"), with `stats.nameSource` = `model`.
- **Gender:** `IS_PED_MALE` reads it; nothing sets it, so a horse comes back with whatever its model spawns as.
- **Bonding level:** only setters exist (`_SET_MOUNT_BONDING_LEVEL`, `COMPENDIUM_HORSE_BONDING`); the attribute probe lines in the log are guesses at where it lives.
- **Coat / tints:** only the outfit hash and the shop-item components are captured.

## M2.1: release probe (all UNTESTED in game)

No native frees a Story Mode stable slot (pinned DB e8558ab, whole DB searched). The probe (`src/ReleaseProbe.cpp`) runs on Store, before the horse is deleted, and logs the getters after every step. Lines start `probe:` and are written at Info.

| Step | Native | Arguments | Note |
| --- | --- | --- | --- |
| 1 | `PED::_CLEAR_ACTIVE_ANIMAL_OWNER` | `(horse, true)` | the DB names one BOOL `clear`; `true` is a guess |
| 2 | `PED::SET_PED_OWNS_ANIMAL` | `(player ped, horse, false)` | |
| 3 | `PLAYER::_SET_PLAYER_OWNS_MOUNT` | `(player, 0)` | takes a mount, not a flag, so "false" is passed as no mount |
| 4 | `PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX`, then `_DELETE_PERSCHAR` | `(horse)`, `(perschar)` | delete only if the index is not 0 or -1 and `_IS_PERSISTENT_CHARACTER_VALID` says 1; the miss value of the lookup is undocumented, so the raw value is logged |

Getters logged before, after each step, after the delete, and 2 s and 8 s later: `_GET_SADDLE_HORSE_FOR_PLAYER`, `GET_MOUNT_OWNED_BY_PLAYER`, `_GET_ACTIVE_HORSE_FOR_PLAYER`, `_GET_TEMP_PLAYER_HORSE`, `_GET_PLAYER_OWNER_OF_MOUNT(horse)`, `_GET_PERSCHAR_INDEX_FROM_PED_INDEX(horse)`, and for a found PERSCHAR `_IS_PERSISTENT_CHARACTER_VALID`, `_IS_PERSISTENT_CHARACTER_DEAD`, `_GET_PERSCHAR_PED_INDEX`. The handle of the deleted horse is not passed to any native afterwards.

The getters only show the script-side view; whether the game's save still lists the horse is read in game (stable menu, save and reload).

### Plan B (not built): let the game own the slots
Needs: detect the player selling or giving up a horse in the game's stable menu, and snapshot the horse just before. No native or event for that is in the pinned DB (no stable-menu, sale or "horse removed from stable" event). Without it the only trigger is indirect: poll `GET_MOUNT_OWNED_BY_PLAYER` / `_GET_SADDLE_HORSE_FOR_PLAYER` and watch for the owned horse changing or vanishing, which cannot tell a sale from death, a lost horse or a mission swap, and by then the horse is gone so its look cannot be read. Retrieve as an unowned horse then needs the game's normal "stable a found horse" flow, which is reached by walking to the stable with a horse the game treats as the player's; no script native to start it was found.

## 0.1.0-log1: ownership evidence (read-only)

probe1 (Vivek, 2026-12-05) showed: for the saddled, owned Arabian White `_GET_TEMP_PLAYER_HORSE`=0, `GET_MOUNT_OWNED_BY_PLAYER`=0, `_GET_PLAYER_OWNER_OF_MOUNT`=0 (player id is also 0, so 0 is ambiguous), `_GET_PERSCHAR_INDEX_FROM_PED_INDEX`=0, and `_GET_CATEGORY_OF_COMPONENT_AT_INDEX(horse, i, 0)`=0 for all 12 components. So none of those separates owned from temporary yet. The `horselog:` blocks log the other candidates side by side for an owned, an unsaddled former and a stolen horse; the ownership test is chosen from those values. Stable-hand ped: `S_M_M_LiveryWorker_01`.

## 0.1.0-rot1: rotation (all UNTESTED in game except the log1 getters)

- Ownership test: `_GET_TEMP_PLAYER_HORSE`, `_GET_SADDLE_HORSE_FOR_PLAYER` (log1 captures, see above). `_GET_PLAYER_OWNER_OF_MOUNT` returns 255 for "no owner" and 0 for the player; PERSCHAR index was 0 and `valid(0)=0` for every horse, taming state 0 everywhere: dropped.
- Saddle and tack by `_GET_SHOP_ITEM_COMPONENT_CATEGORY(component, _GET_META_PED_TYPE, false)`: `0xEFB31921` (component `0x18BB6B30`), `0xBAA7E618` (`0xC76C46D9`, twice), `0x17CEB41A` (`0x41D52CD8`), `0x80451C25` (`0xC019F804`). The horse's own remaining component was `0xCFEDE17C`.
- Take out: `PLAYER::SET_PED_AS_TEMP_PLAYER_HORSE(player, horse)` (result logged), `TASK::TASK_GO_TO_ENTITY`, `TASK::TASK_FOLLOW_NAV_MESH_TO_COORD` (fallback), `ENTITY::SET_ENTITY_ALPHA` / `RESET_ENTITY_ALPHA`, `ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED`.
- Prompts: `INPUT_CONTEXT_B` `0x3B24C470` (F) and `INPUT_CONTEXT_X` `0xE3BF959B` (R), femga/rdr3_discoveries Controls/README.md at commit 477aaac.
- Game observation: while the saddle moves, the old horse reports 0 components for a moment, and mounting a stolen horse makes it briefly the temp horse with saddle = 0. Hence "has components" in the test, and auto-store watches only former saddle horses.

### Story gate: can a script tell that the stables are open? (research, not found)

Searched the pinned native DB (alloc8or/rdr3-nativedb-data e8558ab, `src/natives/natives.h`) for anything that says "Chapter 2 / the stables are unlocked":

| Option | What it would need | Verdict |
| --- | --- | --- |
| Chapter or story-progress native | none exists in the DB | not available |
| Mission completion flag or stat | `STATS::STAT_ID_GET_*` needs a stat id, `UNLOCK_IS_UNLOCKED` needs an unlock hash; none for the stable or the Hosea mission is documented in the DB | cannot be used without a source for the hash; guessing one would give a gate that looks right and is not |
| `MISC::GET_MISSION_FLAG` | true only while a mission runs | does not say whether a mission was done |
| Stable blip on the map | blips cannot be enumerated (only `GET_BLIP_FROM_ENTITY` for an entity); the stable blips are not on the stablehand entity as far as known | not reliable |
| The game's own stable prompt being active | prompts of other scripts cannot be read | not available |
| Presence of the stablehand ped | the stablehand is probably in the world before the unlock too | not a signal |

Confidence that none of these is usable today: high for the first, second-to-last and last rows (no native), medium for the unlock/stat rows (a hash may exist in game scripts that is not in this DB). Result: `StoryGate::state()` returns Unknown and the gate is **not enforced**. Everything around it is built (prompts hidden, "Stables aren't open yet" menu, auto-store off, Debug-only "Ignore story gate", Debug log of the gate state on load and on change), so a detector only has to change `StoryGate.cpp`. To find one, compare two fresh Chapter 2 saves (before and after the Hosea mission) with a candidate hash logged in both.

## 0.1.0-rot2: fixes (UNTESTED in game)

- Prompt group: `_UI_PROMPT_SET_GROUP(prompt, group, 0)` and `_UI_PROMPT_SET_ACTIVE_GROUP_THIS_FRAME(group, label, 0, 0, 0, 0)` every frame. Why rot1 did not render is not proven; best guess: only one prompt group is drawn at a time and a free-standing prompt loses to the game's own group at the worker. Confidence medium.
- Look: `GET_META_PED_ASSET_GUIDS` + `GET_META_PED_ASSET_TINT` per index (stored), `_SET_META_PED_TAG(ped, drawable, albedo, normal, material, palette, tint0, tint1, tint2)` and `_UPDATE_PED_VARIATION` (restored), `_EQUIP_META_PED_OUTFIT_PRESET(ped, preset, false)` tried per preset up to `GET_NUM_META_PED_OUTFITS`. No native to disable the random variation was found; the horse is made visible with `_SET_RANDOM_OUTFIT_VARIATION` and then overwritten. Confidence low to medium: the compare log will show what is left over.
- Former-horse state: log1 showed temp = horse, owner-of-mount 255, animal owner = player ped for a real former horse. `SET_PED_OWNS_ANIMAL(playerPed, horse, true)` is the only setter for the animal owner in the DB; `_SET_PLAYER_OWNS_MOUNT` and `_SET_PED_ACTIVE_PLAYER_HORSE` are not used (they would make an owned slot). No native for the law/honour "stolen horse" reaction was found, so the honour fix rests on the owner state. Confidence low to medium.

## 0.1.0-rot3: fixes from the rot2 test (UNTESTED in game)

From the rot2 log: `SET_PED_OWNS_ANIMAL(player ped, horse, true)` + `SET_PED_AS_TEMP_PLAYER_HORSE` gave exactly the former-horse state (temp = horse, owner-of-mount 255, animal owner = player ped, `GOAL` line) and mounting cost no honour. Preset 1 of `GET_NUM_META_PED_OUTFITS` = 4 gave 7/7 matching asset layers.

- Spawn spot: `PATH::GET_SAFE_COORD_FOR_PED(x, y, z, onGround=true, &out, flags=16)`, `MISC::GET_GROUND_Z_FOR_3D_COORD` from the player's own height + 1.5 m, `INTERIOR::GET_INTERIOR_AT_COORDS`. The flags value 16 is a guess (GTA's default for this native).
- Gender: `PED::IS_PED_MALE` right after `CREATE_PED` + `_SET_RANDOM_OUTFIT_VARIATION`. Whether it is already final at that moment is unknown; the log prints it at spawn and at the end.
- Temp slot: `PLAYER::SET_PED_AS_TEMP_PLAYER_HORSE(player, 0)` to empty it. Whether the game then forgets the horse in the save is unknown; the removal of the re-created copy is the safety net.
- Bonding (research): the DB has only setters (`_SET_MOUNT_BONDING_LEVEL`, `COMPENDIUM_HORSE_BONDING`), no getter. In the rot2 log attribute 7 went rank 2/443 points to rank 1/50 after saddling, and attributes 0, 1, 3 dropped from rank 5 to 4 at equal points; that fits 7 being the bond (unconfirmed, from the log only). Indices 0..7 are stored and written back with `SET_ATTRIBUTE_POINTS`; the read-back is logged. It is unknown whether `GET_ATTRIBUTE_POINTS` includes a bonus, whether ranks follow, and whether the sell price follows. Attribute 8 and 9 are not restored (meaning unknown).

## 0.1.0-rot4: fixes from the rot3 test (UNTESTED in game)

- Prompts: `_UI_PROMPT_SET_ACTIVE_GROUP_THIS_FRAME(hash, name, tabAmount, tabDefaultIndex, p4, prompt)`: the parameter names come from the pinned DB; rot2 and rot3 passed tabAmount 0 (guess: no tab, nothing drawn; confidence about 60 %). rot4 builds every prompt twice, "plain" like M1 (no group, rendered in the M1.1 test away from the game's own prompts) and "(group)" with tabAmount 1. `_UI_PROMPT_IS_VALID`, `_UI_PROMPT_IS_ENABLED`, `_UI_PROMPT_IS_ACTIVE` and `_UI_PROMPT_GET_GROUP_ACTIVE_PAGE` are logged once a second. There is no `is visible` getter.
- Temp slot: `SET_PED_AS_TEMP_PLAYER_HORSE(player, 0)` returned 1 and `_GET_TEMP_PLAYER_HORSE` went 937986 -> 0, yet after save + reload the game spawned the horse again where it was unsaddled. Emptying the slot does not stop the copy; not used any more. The copy is removed after the load (model match, see Rotation.h).
- Gender: `IS_PED_MALE` after `CREATE_PED` was 1 on 8 of 8 tries for an Arabian White (a mare in the original); `CREATE_PED` gives no mare here. No native sets it.
- Attributes: after saddling, attribute 7 stayed rank 2 / 428 points (rot2: rank 1 / 50); attributes 5 and 6 were raised by the game from rank 5 to 7 at 550 points and are written back to rank 7 (the same).
- Honour: no native for it was found; the take-out order is again create, dress, `SET_PED_OWNS_ANIMAL`, `SET_PED_AS_TEMP_PLAYER_HORSE`, attributes last.

## 0.1.0-rot5: story gate and missions (UNTESTED in game)

- The game's stables unlock with the Hosea stable mission "Exit Pursued by a Bruised Ego" (Chapter 2); saves: BEFORE "Americans at Rest (7.6%)" 16:18, AFTER "Exit Pursued by a Bruised Ego (8.3%)" 18:01 (both 2026-12-05).
- Public sources (Nexus "Shop Horses Unlocker" and "Unlock Horses Early", "Unlock That Stable" on allmods) give no unlock or stat hash: the first two edit the shop catalogue file `catalog_sp`, the last is a closed ASI. So no hash is used.
- Candidates logged by `StoryGate::logCandidates` (compare the BEFORE and AFTER logs): `CLOCK::GET_CLOCK_*` (a proxy), `MISC::GET_MISSION_FLAG`, `IS_MINIGAME_IN_PROGRESS`, `_IS_MISSION_CREATOR_ACTIVE`, the player model, `MAP::GET_BLIP_FROM_ENTITY` of the stablehand, and `UNLOCK_IS_UNLOCKED` / `UNLOCK_IS_VISIBLE` / `_UNLOCK_IS_NEW` for every `A_C_Horse*` model hash (guess: chapter-locked breeds use the model hash). `STAT_ID_GET_*` is not probed: its stat id structure is undocumented.
- Mission edges: `Context::lastMissionEdgeMs()` is the time of the last raw `GET_MISSION_FLAG` change; stores keep 10 s away from it.

## 0.1.0-rot6: rot5 test result for the story gate (log of 2026-12-05)

Three loads were logged: BEFORE (Jan 22 1899 14:34), AFTER (Jan 24 1899 10:07/10:11/10:42) and the backup save (Feb 21 1899, gate ignored). Compared values: GET_MISSION_FLAG, IS_MINIGAME_IN_PROGRESS, _IS_MISSION_CREATOR_ACTIVE (all 0), player model (Player_Zero), horse-model UNLOCK_IS_UNLOCKED / UNLOCK_IS_VISIBLE / _UNLOCK_IS_NEW (122 models, 0/0/0 everywhere, so the model hash is not the unlock hash, or the natives do not report these), stablehand blip (not read: the logs were taken 105 to 844 m from the stable, no stablehand ped in reach). **No value flips. No detector was added and the gate stays locked by default.** The in-game date differs but is not a detector (the player can wait or play days either way).

Next candidates, not implemented (a build for each needs a plan from Vivek):
1. Run "Log story state" standing at the Valentine stable in both saves, so the stablehand ped, its blip and the Debug-visible stable state are read.
2. A Debug "dump script globals" item (`getGlobalPtr` exists in ScriptHook.h): write a range of global ids to a file in each save and diff. The standard way to find a progress flag; the range to scan is unknown.
3. Unlock hashes from a game-data dump (names are not in any source found so far).

## 0.1.0-rot7: rot6 test result and the globals dump

At the stable, BEFORE against AFTER (and the backup save) read identical except the clock and ped handles: stablehand blip handle 0 (no blip) and the horse-model probe 0/0/0 everywhere, even in the save where the stables are open. These candidates are dead. Next step, built in rot7: Debug "Dump script globals" writes the non-zero globals to `Hitchrail\globals_*.txt` in each save; `tools/globals_diff.py --small` lists flag-sized differences. Expect noise (clock, positions, counters): dump twice in one save a minute apart and pass them as `--noise`. A flag that is 0 before and 1 after in both the BEFORE/AFTER pair and stays stable in the noise pair is a detector candidate; it is then confirmed with a second pair of saves before it is used. Risk: `getGlobalPtr` for an index outside the game's allocated pages. rot7 only checked the returned pointer (`IsBadReadPtr`), which is too late: the lookup itself crashed the game.

## 0.1.0-rot8: shadow detector (globals 249 and 35740)

Diffs of six dumps (A1/A2/A3 locked, C locked at the stable door, B and D open at the stable door): exactly 0 in A1, A2, A3 and C and exactly 1 in B and D at indices 249, 2019, 2455, 2817, 11079, 12235, 35253, 35254, 35740. 2019 and 2455 sit beside horse model hash tables that move (1145/1146 become 2017/2018), so they are entity data. Indices above about 49,000 are only populated in some game runs and are never used. 249 is isolated; 35740 is in a flag table that gains entries with progress. rot8 reads 249 and 35740 and logs 35253 for reference. No native reports the stable's blip or shop state (see the earlier blip rows). Expected shadow results: Closed in "Americans at Rest", Open in "Exit Pursued by a Bruised Ego" and in the Feb 21 save.

## 0.1.0-rot7b: the dump crash

rot7's "Dump script globals" closed the game. Script Hook's `getGlobalPtr(i)` is assumed to index a page table with `i >> 18` and no bounds check (unverified: Script Hook has no public source), so asking for a page that does not exist faults inside Script Hook, where no check of ours runs. Script Hook exposes no page count, so rot7b caps the range at index 300,000 (pages 0 and 1), checks each 4 KB chunk with VirtualQuery, flushes and logs per 65,536-slot block, and logs "dump: page N next" before first touching a page. If the game still closes, the last "dump:" line in Hitchrail.log names the page that did it and the file holds every block before it. Limit: globals above 300,000 are not dumped; if the flag is not in range, the cap goes up one page at a time.

## 1.0.0-rc1: detector rule from the rot8 test (UNTESTED in game)

rot8 test log (2026-12-06): "Americans at Rest" read 249=0 35740=0 (Closed), "Exit Pursued" 1/1 and a 7 Feb 1899 save 1/1 (Open), identical at script start and +10 s, so no delay is needed. The game-start save (24 Feb 1899) read 249=1 35740=2: 35740 is a progress counter, not a flag. Rule now: Open = 249 == 1 and 35740 >= 1; Closed = both 0; anything else Unknown (locked, one WARN with both values). Any other RDR2.exe version: not read, story gate skipped, one WARN. Owner and stolen candidates for the stolen-horse test: the `OWNER/STOLEN FLAGS` line of "Log nearby horses" (no dedicated "stolen" native was found; these are `_GET_PLAYER_OWNER_OF_MOUNT`, `_GET_ACTIVE_ANIMAL_OWNER`, `_IS_ENTITY_OWNED_BY_PERSISTENCE_SYSTEM`, `_GET_HORSE_TAMING_STATE`, `_GET_ANIMAL_IS_WILD`, `IS_PED_LASSOED`, `_IS_ANIMAL_CONTROLLED_BY_A_PLAYER`, `_GET_LAST_MOUNT`).


## 1.1.0-exp1: name and sex probes (all UNTESTED in game)

Debug-only experiment (`DebugMenu=1`). It writes nothing into the game except the lock-on text and the sex feature of a horse Hitchrail took out and nobody has saddled (the "test horse"); everything else is read-only. Sources: the RDR3 native DB (`_SET_CHAR_EXPRESSION` comment: "This native also allows you to change a horse's gender", feature list `0xA28B - horse gender (0.0 = female, 1.0 = male)`; the DB has no native that reads or sets a horse's saved name). `tools/find_in_globals.py` searches a globals dump for a name.

| Native | Hash | Used for | Tested result |
| --- | --- | --- | --- |
| `PED::_SET_CHAR_EXPRESSION` | `0x5653AB26C82938CF` | Test horse only: sex face feature 0xA28B (0.0 female, 1.0 male). Needs _UPDATE_PED_VARIATION after. | untested |
| `PED::_GET_CHAR_EXPRESSION` | `0xFD1BA1EEF7985BB8` | Read the sex feature and 24 horse body morphs (read only, every probe). | untested |
| `PED::_UPDATE_PED_VARIATION` | `0xCC8CA3E88256E58F` | After the sex feature is set (same arguments as dress()). | untested |
| `PED::_SET_PED_PROMPT_NAME` | `0x4A48B6E03BABB4AC` | Test horse only: lock-on text. Called _SET_INFO_NAME_FROM_STRING in newer DB commits. Plain string. | untested |
| `PED::_SET_PED_PROMPT_NAME_2` | `0x19B14E04B009E28B` | Test horse only: the same with a VAR_STRING (newer DB name _SET_INFO_NAME_FROM_STRING_2). | untested |
| `PLAYER::GET_TARGET_CHARACTER_NAME_SCRIPT_OVERRIDE_RAW_STRING` | `0x755E08680F21EF30` | Read: does it return what the lock-on text was set to? (the string pointer is checked with VirtualQuery before it is read) | untested |
| `PLAYER::GET_TARGET_CHARACTER_NAME_SCRIPT_OVERRIDE_HASH` | `0x0335106F3ACABBED` | Read: name override as a label hash. | untested |
| `PLAYER::GET_TARGET_CHARACTER_NAME_FOR_LOCAL_PLAYER` | `0x36E3D8B5A6552FE8` | Read: the name hash the game shows the local player for this ped. | untested |
| `MISC::DISPLAY_ONSCREEN_KEYBOARD` | `0x044131118D8DB3CD` | Keyboard test: textType 0, title, max length 65. | untested |
| `MISC::UPDATE_ONSCREEN_KEYBOARD` | `0x37DF360F235A3893` | Keyboard test: 0 editing, 1 finished, 2 cancelled, 3 not active. | untested |
| `MISC::GET_ONSCREEN_KEYBOARD_RESULT` | `0xAFB4CF58A4A292B1` | Keyboard test: valid only on the tick UPDATE returned 1. | untested |
| `MISC::CANCEL_ONSCREEN_KEYBOARD` | `0x58A39BE597CE99CD` | Keyboard test: on timeout and on script restart. | untested |
| `ATTRIBUTE::_GET_ATTRIBUTE_CORE_VALUE` | `0x36731AC041289BB1` | Read cores 0..2 (0..100). | untested |
| `ATTRIBUTE::_IS_ATTRIBUTE_CORE_OVERPOWERED` | `0x200373A8DF081F22` | Read cores 0..2. | untested |
| `ATTRIBUTE::GET_ATTRIBUTE_BONUS_RANK` | `0x0EFA71F4B4330E04` | Read; the argument is a core index (RDR3 DB name coreIndex). | untested |
| `ATTRIBUTE::GET_ATTRIBUTE_BASE_RANK` | `0x147149F2E909323C` | Read, attributes 0..9 (the attribute 5/6 rank question). | untested |
| `ATTRIBUTE::GET_MAX_ATTRIBUTE_RANK` | `0x704674A0535A471D` | Read, attributes 0..9. | untested |
| `ATTRIBUTE::GET_MAX_ATTRIBUTE_POINTS` | `0x223BF310F854871C` | Read, attributes 0..9. | untested |
| `ENTITY::GET_ENTITY_HEALTH` | `0x82368787EA73C0F7` | Read. | untested |
| `ENTITY::GET_ENTITY_MAX_HEALTH` | `0x15D757606D170C3C` | Read. | untested |
| `PED::_GET_PED_DIRT_LEVEL` | `0x0105FEE8F9091255` | Read both layers (0.0..1.0; the RDR3 DB comment says scripts pass true). | untested |
| `PED::_GET_PED_DAMAGE_CLEANLINESS` | `0x88EFFED5FE8B0B4A` | Read (0 poor, 1 good, 2 perfect). | untested |


## 1.1.0-exp2: keeper, names, honour hunt (all UNTESTED in game)

Debug-only (`DebugMenu=1`): every write below is skipped without it. exp1 result that changed a value: the sex feature 0xA28B reads **1.0 = female, 0.0 = male** (3 mares, 5+ stallions in logs/exp1-test.log), the reverse of the DB comment. Names: `GET_TARGET_CHARACTER_NAME_SCRIPT_OVERRIDE_RAW_STRING` returned the name given at a game stable (documented above), `_SET_PED_PROMPT_NAME` text sticks to the ped through saddling but the game's horse card ignores it. No script global is written.

| Native | Hash | Used for | Tested result |
| --- | --- | --- | --- |
| `ATTRIBUTE::SET_ATTRIBUTE_BONUS_RANK` | `0x920F9488BD115EFB` | Keeper: bring an attribute above its stored rank back down (exp1: attributes 5/6 get +2 on saddling). | untested |
| `ATTRIBUTE::SET_ATTRIBUTE_BASE_RANK` | `0x5DA12E025D47D4E5` | Keeper: second try for the same. | untested |
| `ATTRIBUTE::_SET_ATTRIBUTE_CORE_VALUE` | `0xC6258F41D86676E0` | Keeper: put cores 0 (health) and 1 (stamina) back to the stored value, never above it. | untested |
| `ENTITY::SET_ENTITY_HEALTH` | `0xAC2767ED8BDFAB15` | Keeper: health back to the stored value, never above the game's maximum. | untested |
| `PED::_SET_PED_DIRT_CLEANED` | `0xE3144B932DFDFF65` | Keeper: dirt back to the stored value (arguments level, -1, true, true; unverified meaning). | untested |
| `PED::_EQUIP_META_PED_OUTFIT_PRESET` | `0x77FF8D35EEC6BBC4` | Keeper: last step only, when a horse still has 0 layers. | untested |
| `PED::_SET_META_PED_TAG` | `0xBC6DF00D7A4A6819` | Keeper: the stored asset layers, again after take-out and saddling. | untested |
| `PED::GET_MOUNT` | `0xE7E11B8DCBED1058` | Honour hunt: which horse the player rides (mount watch). | untested |
| `PED::IS_PED_ON_MOUNT` | `0x460BC76A0E10655E` | Honour hunt. | untested |
| `PED::_GET_HORSE_TAMING_STATE` | `0x454AD4DA6C41B5BD` | Honour hunt: ownership line. | untested |
| `PLAYER::GET_MOUNT_OWNED_BY_PLAYER` | `0xF49F14462F0AE27C` | Honour hunt: ownership line. | untested |
| `ENTITY::IS_ENTITY_DEAD` | `0x7D5B1F88E7504BBA` | Honour hunt: ownership line. | untested |
