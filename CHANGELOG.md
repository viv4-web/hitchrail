# Changelog

Format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Versions follow [SemVer](https://semver.org/).

## [Unreleased]

## [1.1.0-exp2] - experiment, not released

Debug-only game writes (`DebugMenu=1`). From the exp1 log: sex feature 1.0 = female; a taken-out horse gets the game's own cores and health; saddling adds +2 rank to attributes 5 and 6; a game-named horse's name is readable.

- **Keeper** (`HorseKeeper`): after take-out (+0, 2.5, 5 s) and after saddling (+0.5, 2.5, 5 s) puts back, from the record: lock-on name, look (asset layers, preset ladder if 0 layers), sex (1.0 female / 0.0 male), health/cores/dirt (never above stored or the game maximum), attribute ranks above stored. Every step logs `keep[...]`.
- **Names**: read from the game at store (else remembered by look fingerprint), shown as "Name (Breed - Coat)", Rename in Stored horses with the game keyboard (16 characters), name memory survives the record being dropped on saddling. No global writes; the game's own horse card and stable menu do not show Hitchrail names.
- **Schema 3**: `givenName`, `names` memory, gender key only if the record had one, cores/health/dirt in `stats`. A schema 1/2 file is copied once to `stable_x.json.schemaN.bak`.
- **Honour hunt**: `honour:` log lines on every mount/dismount and at saddling, plus Debug item "Mark: honour just changed".
- Going back to 1.0.1 after a schema 3 save: delete `stable_x.json` and `stable_x.json.bak`, then rename `stable_x.json.schema2.bak` (the copy made before the first schema 3 save) to `stable_x.json`. 1.0.1 refuses schema 3 and may otherwise fall back to an older `.bak`.
- Debug items: set sex now writes the corrected values; keyboard test alternates where the title goes.

## [1.1.0-exp1] - experiment, not released

Debug-only (`DebugMenu=1`); nothing changes for normal use. Finds out how the game keeps a horse's name and sex and what a store/take-out cycle does to health, cores, dirt and attributes. Writes only to a horse Hitchrail took out and nobody has saddled (lock-on text, sex feature); never to script globals or stable data.

- New Debug menu items: Probe horses (read only), Test: set lock-on name, Test: game keyboard, Test: set sex female / male.
- Read-only `probe:` log lines at store, take-out (after spawn, settled, before/after Hitchrail's attribute write) and after saddling: sex, name readers, cores, health, dirt, attributes 0-9, 24 body morphs.
- `tools/find_in_globals.py` searches a globals dump for a name (ASCII and UTF-16).
- Host test `tests/probe_test.cpp` (added to CI).

## [1.0.1] - 2026-12-06

- **Fix: Emerald Ranch.** The table held the wrong point (1393, 353, a RedM-only entry that is not a Story Mode stable), so Hitchrail said "Go to a stablehand (nearest: Emerald Ranch, 570 m)" standing next to the stable. It now holds the real stable, (1211.55, -190.84), 7.5 m from where the bug was logged.
- **Stable detection at runtime:** a stablehand ped (known model `S_M_M_LiveryWorker_01`) within 250 m of a table stable point is used for the radius check, and the prompts use the nearer of the ped and the table point. A wrong table coordinate can no longer block a stable when the ped is found. Without a known ped the table point and `StableRadius` apply as before.
- When the menu key is refused for "not near a stable", and in "Log nearby horses", `Hitchrail.log` lists every ped within 60 m with its model (Info level), to find the stablehand model of the other stables.
- **Refusal text:** "Only the horse you just took your saddle off can be stored." is now "Only your temporary horse can be stored." (a stolen horse you only rode is the game's temporary horse too).
- Checked in game (logs/v101-test.log): the stablehand ped was found at Valentine and Emerald Ranch, both `S_M_M_LiveryWorker_01`, and the menu opened at both.
- Known limits (README): a never-saddled temp horse is not auto-stored; a mission, cutscene or wanted level drops the auto-store candidate for good (re-check planned for 1.0.2); Strawberry, Van Horn, Saint Denis, Blackwater and Tumbleweed are untested.
- Known: only Valentine is verified in game; the other stables' positions and stablehand models are not.

## [1.0.0] - 2026-12-06

First release. Everything below came in through the 0.1.0 test builds, rc1 and rc2; the rc1 in-game test and the rc2 check (logs/rc1-test.log, logs/rc2-test.log) passed.

- Store the horse you took your saddle off at a stable (**Store at Hitchrail**, or automatically when you ride away), keep as many as you like (default 50, up to 100), and **Take out** any of them from **Stored horses** later. Look, components and attributes are kept; a taken-out horse is yours again once you saddle it.
- Story gate: Hitchrail waits until the game's stables open (Chapter 2), read from two game values (RDR2.exe 1.0.1491.50 only; skipped on any other version).
- Stored horses show breed and coat ("Morgan - Bay"), one text size, long names cut with "...".
- One stable per playthrough (profiles), settings in the in-game menu, F7 opens the menu.
- Does nothing in Red Dead Online.
- Known: a taken-out horse may come back with a different gender; long labels are cut with "...".

## [1.0.0-rc2] - unreleased (release candidate, test build)

From logs/rc1-test.log (the rc1 in-game test passed: gate, rotation, reload, stolen-horse flags).

### Changed
- **Gender on take out:** no fix. An attempt to set the sex with a face feature was dropped; the README now says a taken-out horse may come back with a different gender. The take-out log line `gender at the end: ... same/DIFFERENT` stays.
- **Stored horses list:** the date column is gone from the rows (the description line has the full label and "stored <date>" or "out now"). Every row uses one text scale, 0.36 (32 characters). The longest of the 94 coat labels ("American Standardbred - Silver Tail Buckskin", 44 characters) would need about 0.26 to fit, which is too small, so the 14 labels longer than 32 characters are cut with "..." and a "(2)" counter is kept.
- **Store target:** unchanged and now pinned by a host test: when both the saddled horse and the temp horse are in range, the temp (former) horse is checked. A never-saddled horse that is not the temp horse is refused with "Only the horse you just took your saddle off can be stored."; a bonded never-saddled temp horse is still allowed.
- README: Story Mode only, wait for an updated ScriptHookRDR2 after a Rockstar update, story gate skipped on untested versions.
- Version 1.0.0-rc2; zip `Hitchrail-1.0.0-rc2.zip`.

## [1.0.0-rc1] - unreleased (release candidate, test build)

From logs/rot8-test.log: the detector read Closed, Open, Open as expected on the three loads, identically at script start and 10 s later. The game-start save (24 Feb 1899) read 35740=2, which the rot8 rule called Unknown (locked): that would have locked a late-story player out.

### Changed
- **Story detector rule:** Open = global 249 is 1 and 35740 is 1 or more (a positive 32-bit counter); Closed = both 0; anything else is Unknown, treated as locked, with one WARN line per distinct pair of values.
- **Detector on by default.** `StoryGateDetector=on|shadow|off`; an ini without the key counts as `on`. `off` now means the story gate never locks (it used to leave the gate locked). `shadow` still logs only and stays locked.
- **Untested game version never locks:** if RDR2.exe is not 1.0.1491.50 nothing is read and the story gate is skipped, with one WARN ("untested game version, story gate skipped").
- **Release defaults:** Debug items (Log nearby horses, Log story state, Dump script globals, Clear stored horses, Ignore story gate, Ctrl+menu key) show only with `DebugMenu=1` in the ini (default 0). `IgnoreStoryGate` works only then. Storing and taking out no longer need log level Debug (the old "test build needs Debug" gate is gone). Log level default stays Info; F7 is the only default key.
- **Stored horses** show the breed and coat ("Morgan - Bay") from the model; a second horse with the same look reads "(2)". Old records get the label too. New records and the store/take-out notices use it as the name. Fallback: breed only, then the old breed-and-coat text for a breed not in the table.
- "Log nearby horses" adds an `OWNER/STOLEN FLAGS` line per horse for the stolen-horse test at Valentine.
- The log says when a script run ended before its 10 s check (the rot8 game-start load had no 10 s line: the player left that save before 10 s of script time).
- **Online guard:** while a Red Dead Online session is started (`NETWORK_IS_SESSION_STARTED` or `NETWORK_IS_IN_SESSION`, the test the context has always used) Hitchrail does nothing: no prompts, no menu (F7 does nothing), no auto-store, and no stable-file read or write (the Story Mode start-up, including loading the stable file, waits until the session is gone). One INFO line "online session, Hitchrail idle" per stretch, and "online check: ..." at script start with the raw values (`NETWORK_IS_GAME_IN_PROGRESS` and `NETWORK_IS_SESSION_ACTIVE` are logged only, not used, until seen in Story Mode).
- **Upgrading from a rot8 test build:** its `Hitchrail.ini` has `StoryGateDetector=shadow` written in, which the new default does not override (shadow stays locked). Set it to `on` or delete the key.
- Known limits: the online natives are untested in Red Dead Online (only known to read 0 in Story Mode); a store or take-out caught mid-way when a session starts is not reset; the "(2)" suffix follows list order, so it can move when an earlier horse is removed; `StoryGateDetector=off` logs nothing; the detector counter cap is 0x7FFFFFFF.
- Version 1.0.0-rc1; zip `Hitchrail-1.0.0-rc1.zip`.

## [0.1.0-rot8] - unreleased (story detector in shadow mode, test build)
- New: a story detector that reads two script globals (249 and 35740, found by diffing six dumps from the rot7b build; 35253 is logged beside them for reference). Open only if both are exactly 1, Closed only if both are exactly 0, anything else (unreadable, another value, one of each) is Unknown, logged as "story gate: unexpected value (index N = 0x...)". It reads nothing unless RDR2.exe is exactly 1.0.1491.50, only touches page 0 of the globals, and checks the slot with VirtualQuery.
- Shadow mode (default): the gate does NOT change. It stays locked unless the Debug "Ignore story gate" is on. The log gets "story gate shadow: 249=X 35740=Y -> Open/Closed/Unknown (gate actually: locked/ignored)" at script start, 10 s later, and each time the F7 menu opens.
- New ini key StoryGateDetector=shadow|on|off (default shadow). "on" makes the gate follow the detector (Unknown counts as locked); "off" reads nothing.
- Host tests cover the truth table, the parsing and the "shadow never changes the gate" rule. Whether 249 and 35740 really are the unlock is not known yet: that is what the shadow log is for.

## [0.1.0-rot7b] - unreleased (globals dump crash fix, test build)
- Fixed: "Dump script globals" closed the game at once (rot7). The dump asked Script Hook for up to 16 pages of globals; Script Hook does not check its page table, so a page the game never allocated is a null dereference inside Script Hook, which no check on our side catches. The log of that run ends at "Menu opened", so how far it got is not known.
- The dump now reads only global indices below 300,000 (pages 0 and 1), one 4 KB chunk at a time, each checked with VirtualQuery (committed, readable, no guard page) before it is read. The file and the log are flushed after every 65,536-slot block ("dump: block N done"), and "dump: page N next" is logged before a page is first touched, so a crash would show where it stopped. The work is spread over frames (6 ms each) and the notice line shows "Dumping... N%" (the whole range is about 600 chunks, so it may take only a few frames). The zip still ships Hitchrail.ini.example, never Hitchrail.ini.
- The main menu subtitle now says "(story gate ignored)" while the Debug-only Ignore story gate setting is on, and the log line "Menu opened" says so too. The default is unchanged: locked, and the override works only at log level Debug.

## [0.1.0-rot7] - unreleased (globals dump, test build)

From logs/rot6-test.log: the full rotation passed on the backup save (prompt group, store, take-out, honour, sell price, auto-store, reload). Open: the story gate detector, and the zip overwrote the settings.

### Changed
- **The zip no longer overwrites your settings:** it carries `Hitchrail.ini.example` instead of `Hitchrail.ini`. Hitchrail writes its own `Hitchrail.ini` on first start (existing code). Copy the example over it only to get the commented defaults back.

### Added
- Debug item **Dump script globals**: writes every non-zero script global (Script Hook `getGlobalPtr`, first 16 pages of 0x40000 slots, each 4 KB chunk checked readable; the game stalls for a few seconds; the page layout `index >> 18` is an unverified assumption) to `Hitchrail\globals_<in-game date>_menu.txt`. `tools/globals_diff.py before.txt after.txt [--small] [--noise a.txt b.txt]` lists what differs.

### Story gate detector
- rot6 at-the-stable entries, BEFORE (Jan 22 1899 16:12, 8 m from the stablehand) against AFTER (Jan 24 1899 10:22, 7 m): mission flags 0/0/0, player model, `stablehand blip handle 0 exists=0` and the horse-model unlock probe (122 models, 0/0/0) are identical; the stablehand ped handle differs (880386 / 1678082) as any handle does. The backup save (Feb 21, stables unlocked, gate ignored) reads the same blip 0 and probe 0, so none of these values can tell locked from open (caveat: the backup entry was read at script start with control off, the blip may not exist yet then). Nothing flips; no detector; the gate stays locked by default.

## [0.1.0-rot6] - unreleased (rot5 test fixes, test build)

From logs/rot5-test.log (2026-12-05 18:16 to 18:28).

### Fixed
- **"Stored at Hitchrail" notice but nothing stored:** the log has no store attempt (no "Store requested", no store job, 0 records, the Arabian untouched). The only such text was the auto-store announce at 18:26:40, "Arabian White is no longer yours. It will be stored at Hitchrail when you leave." It said "stored" for something that had not happened and (50 m rule) would only happen after riding away. The announce now reads "... Hitchrail will take it in when you ride away, or use Store at Hitchrail now." The real "stored at Hitchrail" notice follows only a finished store: the record is in the file AND the horse is gone (`rotation::storeEnd`, host-tested); any failure rolls back and shows the reason. `beginStore` no longer pre-fills "stored" for a store that has only started. The menu now logs "Menu: Store at Hitchrail selected" and "Store requested (manual)" so a missing attempt is visible.
- A reused record is now marked stored before the horse is deleted (and set back to out if the delete fails). The host test covers the `storeEnd` truth table only; the ordering inside `finishStore` is not reachable from a host test and is checked by the in-game steps.
- **Prompts:** only the group-style prompts remain (the group style rendered at the Valentine door, the plain M1-style twin did not). Labels are "Store at Hitchrail" and "Stored horses" without "(group)".

### Story gate detector
- Compared the BEFORE ("Americans at Rest", Jan 22 1899) and AFTER ("Exit Pursued by a Bruised Ego", Jan 24 1899) "Log story state" blocks: nothing flips cleanly. Only the clock, the player's position and `control` (0 in the script-start blocks, a load transient) differ; mission flags, player model and the horse-model unlock probe (122 models, all 0/0/0 in every save, also the backup save) are identical. The gate stays locked by default. See docs/NATIVES.md for the next candidates.

## [0.1.0-rot5] - unreleased (story gate and mission safety, test build)

From the Chapter 2 run (logs/ch2-hosea.log, rot3 build): in a mission (raw `GET_MISSION_FLAG` true 17:37:46, debounced 17:37:51) the story swapped the player's saddle horse; auto-store announced at 17:38:14 and stored the story's Tennessee Walker at 17:38:36. Nothing checked the mission flag for a store (only F7 did).

### Changed
- **Story gate closed by default:** with no detector, `Story::Unknown` now means LOCKED. Hitchrail shows no prompts, refuses store and take-out, does not auto-store and does not remove re-created horses until the gate is open. The Debug-only "Ignore story gate" (Settings) is the override.
- **Missions:** manual store and auto-store use the same check as F7 (mission, cutscene = player control off, wanted, dead, online), plus a 10 s window after every change of the raw mission flag. A manual store also needs the player on foot at a stable. Every block is logged: `Store blocked (manual store|auto-store): <why>`.
- **Auto-store only after a transfer the player made at a stable:** when the saddle moves off a horse, the player must be on foot at a stable with control on, no mission or mission edge, and both horses within 10 m. Otherwise `auto-store: horse N will NOT be auto-stored: <why>`. The getters of a story swap look the same as a player transfer (rot3 Ch2 log: old horse 0.8 m, new saddle horse 1.0 m), so the data alone cannot tell them apart: the mission checks and the stable-zone rule are the guard, and no horse is auto-stored away from a stable.
- **F7 opens the menu anywhere** (not online, dead or in a cutscene): away from a stable, mounted, in a mission or with the gate closed it shows only Settings, the Debug tools and Close (plus "Stables aren't open yet" while the gate is closed). Store, Stored horses and Take out still need a stable.

- Reviewer fixes: stale-record upkeep (`outUpkeep`) is also off while the gate is locked; store checks use the cached `Context::update`.
- Known limit: a settings-only menu opened mid-mission or mounted freezes game input while open (Esc/F7/B closes it).

### Added
- Debug item **Log story state**, run automatically at script start and 10 s later (Debug level): in-game date and time, mission flags, player model, nearest stable and the stablehand's blip, and a probe of `UNLOCK_IS_UNLOCKED` / `_IS_VISIBLE` / `_UNLOCK_IS_NEW` with every horse model hash. No unlock or stat hash for the stables was found in public sources, so none is invented; the horse-model probe is a guess (see docs/NATIVES.md).

## [0.1.0-rot4b] - unreleased (rot4 plus a tighter removal rule)

### Changed
- **Re-created copy rule (Vivek's decision on the model-only risk):** a record now keeps `stats.pos` (where the horse stood when stored) and, when the auto-store watch saw it, `stats.unsaddled` (where it stood when the saddle came off). Within 3 minutes of a script start a temp horse is removed only if it was never the saddle horse this session, is not ours, is not ridden, its model matches a stored record AND it stands within 50 m of that record's stored or unsaddled position. The log says `exact` (look equal too), `model+position`, or `skipped (too far)` with the distance. A record without a position (stored before rot4b) needs model and look (fingerprint) to match; `skipped (no stored position, look differs)` otherwise. In the rot3 test the copy stood 0.9 m from the unsaddled spot.

## [0.1.0-rot4] - unreleased (fixes from the rot3 test, test build)

Verified in the rot3 log: ground spawn (spawn point z 115.2 to 115.3 with the player at 116.2 to 116.3, no roof), look 7/7 "same look" on both take-outs, taken-out horse not in the saddle slot (saddle=424706 unchanged, owned=0), saddling it dropped the record, attribute 7 stayed at rank 2 / 428 points after saddling (rot2: reset to rank 1 / 50), auto-store after leaving, despawn return ("gone from the world and was never saddled, back to stored"), prompt zone entered 19 times. The sell price ($120) is Vivek's observation, not in the log.

### Fixed
- **Duplicate after reload (cause found):** the re-created-horse check never ran. Its 3-minute window was measured from the DLL load, but Script Hook restarts the script on every save load and the DLL stays loaded: the reload was 14 minutes after the game started, so the window was over (the rot3 log has no `re-created check` line). The window now runs from the script start (`StableOps::onScriptStart`, which also resets the per-session state). Clearing the temp slot did work (`937986 -> 0`) but did not stop the game: the copy came back at the spot where the horse was unsaddled. Emptying the slot is removed (read-only log of the slot before and after the delete instead).
- **Which horse counts as the copy:** within the window, a temp horse never seen as the saddle horse this session, not taken out by us and not ridden is removed when its **model** equals the model of a stored record. The look and gender are not compared (CREATE_PED cannot give a mare, so a stored clone is male while the original mare was female). The log says whether the look matched ("exact") or only the model ("model only"). Known false positive: a never-stored former horse of the same breed as a stored one.
- **Honour loss on mounting a taken-out horse (cause NOT proven):** the getters right after spawn and 2 s later are identical in rot2 and rot3 (temp = horse, owned=0, owner-of-mount 255, animal owner = player ped), and the log has no honour event, so the log cannot name the cause. Three rot3 changes to the take-out path are undone: the gender re-create loop (up to 7 created-and-deleted mission peds beside the player), the attribute write before the owner and temp-horse calls (now after, at the end of settling), and the temp-slot clearing in Store (which ran before both take-outs). The ground spawn spot stays. If honour is still lost, the remaining difference to rot2 is where the horse stands (rot2: on or beside the stable roof, out of sight).
- **Gender:** the loop is removed. All 8 CREATE_PED tries gave a male Arabian White for a record that says female; the model's default is accepted. The gender is still logged at the end.
- **Prompts never visible (zone was entered; likely cause found by the reviewer):** the prompts were created once per DLL load, but Script Hook restarts the script on every save load, and prompts belong to the script instance that made them: the rot3 log has two `Prompt: created` lines (both at 16:32:38) and none after the script restarts at 16:33:31 and 16:46:59, so the handles were probably stale. They are now deleted and created again at every script start. Not proven in game. The zone itself was entered 19 times and both prompts were "shown". Besides that, each prompt is now built twice: "plain", exactly like the M1 "Hitchrail stable" prompt that rendered, and "(group)", the group version with `tabAmount` 1 instead of 0 (the likely rot2/rot3 fault, from the native's parameter names). Once a second while they should show, the log has `prompt state:` per prompt (valid, enabled, active) and the group's active page.

## [0.1.0-rot3] - unreleased (rotation fixes from the rot2 test, test build)

Verified in the rot2 log: refusals, store (walk, fade, delete), take out is temp (not in Manage Owned Horses), mounting it costs no honour, saddling it adopts it and drops the record, auto-store, stored record survives save + reload, the look layers matched ("same look") after preset 1.

### Fixed
- **Prompts never visible:** the rot2 log has no `prompts:` line at all, so the zone was never entered. The zone was 6 m around (-352, 770); every F7 press inside the stable was at about (-358, 796). The zone is now 10 m around the stablehand point (-364, 796) (fixed point, the worker wanders). New Debug line every 3 s within 40 m: distance, context, player position. If the zone is entered and nothing renders, the log says so.
- **Take-out spawned on the stable roof:** the ground probe started 3 m above the player's head and found the roof (z 118.7, floor 116.2). The spot is now chosen from rings of candidates around the player (3.5, 5, 6.5 m): navmesh safe coord (`GET_SAFE_COORD_FOR_PED`), ground probe from 1.5 m above the player's own ground (must be within 1.5 m of it), interior check; the valid one nearest the stablehand point wins; fallback 2 m ahead of the player. The log says how it was found and what was rejected.
- **Wrong look (gender, low confidence):** the asset layers matched 7/7, yet the stored mare came out male; both rot2 clones were male=1, so it may be that CREATE_PED always gives a stallion rather than a random gender. Take out now creates the horse again until `IS_PED_MALE` matches (up to 8 tries) and logs the gender at spawn and at the end; if the log shows 8 failures, gender cannot be set this way. The spots difference is NOT explained by anything found; the gender is the only difference seen.
- **Duplicate after save + reload:** the game keeps the last temp horse in the save and spawns it again (rot2: a stallion, `_GET_TEMP_PLAYER_HORSE`, owner-of-mount 255, animal owner = player ped). Store now empties the temp slot before deleting (`SET_PED_AS_TEMP_PLAYER_HORSE(player, 0)`, getter logged before and after), and any new temp horse that this session never saw as the saddle horse, is not one of ours, is not ridden and matches a stored record is removed (log + notice).
- **Bonding reset after saddling (untested attempt):** the bonding level itself has only setters, but the rot2 log shows attribute 7 went from rank 2 / 443 points (original) to rank 1 / 50 points (after saddling), and 0, 1, 3 dropped from rank 5 to 4 at equal points, which fits attribute 7 being the bond. Attributes 0..9 are stored; 0..7 are written back with `SET_ATTRIBUTE_POINTS` at take out, right after saddling and again 2.5 s later, with read-back in the log. Unknown: whether the game accepts it or derives the sell price from something else.
- **Re-created copy safety:** removal only runs in the first 3 minutes after the script starts (the game's copy appears at load), is re-checked when the stored set changes, and Store puts the temp slot back if the delete fails. Known risk: a different horse with an identical look (same model, gender, components) as a stored one is treated as the copy.

## [0.1.0-rot2] - unreleased (rotation fixes, test build)

### Changed (all three fixes are best guesses, untested in game until the next log; see docs/NATIVES.md)
- **Prompts never rendered** in rot1 (log said "shown"). The two prompts were free-standing and sat next to the game's own stablehand prompt group; they are now one prompt group "Hitchrail" (`_UI_PROMPT_SET_GROUP`, `_UI_PROMPT_SET_ACTIVE_GROUP_THIS_FRAME`). They show within 6 m of the stable entrance (where the game opens its stable menu), not within 3 m of the worker. Debug log line `prompts: visible/hidden ... m from the entrance`.
- **Take-out look:** the record keeps every meta-ped asset layer (drawable, albedo, normal, material, palette, tints; schema 2, old records still load). Take out dresses the horse invisibly, applies them, compares with the record (both lists and each difference in the log), tries the outfit presets if different and keeps the best.
- **Taken-out horse counted as someone else's:** `SET_PED_OWNS_ANIMAL(player ped, horse, true)` before `SET_PED_AS_TEMP_PLAYER_HORSE`, retried for a few frames; `SET_ENTITY_AS_NO_LONGER_NEEDED` only after settling (rot1 did it at once). All getters logged right after spawn and 2 s later with a GOAL line (temp = horse, owner-of-mount 255, animal owner = player ped).
- Records are now schema 2: a build older than rot2 cannot read a file saved by rot2 (it falls back to the `.bak`). Stored asset layers may include saddle or tack layers if the horse still wore them when stored (components are filtered, layers cannot be).
- `findStablehand` now looks within 60 m (was 40).
- Take-out spawns at the stablehand (the ped within 60 m, else the stable table's stablehand point, Valentine (-364, 796)), not at the table point.

### Added
- `tests/appearance_test.cpp`; schema tests.

## [0.1.0-rot1] - unreleased (rotation build, test build)

### Added
- **Rotation model:** Hitchrail stores only the temporary horse the player just took the saddle off (`handle == _GET_TEMP_PLAYER_HORSE`, not the saddle horse, exists, alive, has components; read again at the moment of storing). Refusals: "Move your saddle to another horse first." and "Only the horse you just took your saddle off can be stored."
- **Stablehand prompts** (within ~3 m of S_M_M_LiveryWorker_01, table point and radius as fallback): "Store at Hitchrail" (only when a horse can be stored, within 15 m) and "Stored horses". F7 menu and Settings stay.
- **Store at Hitchrail:** the horse walks toward the stablehand ~3 s, fades, is deleted; rolled back on any failure. **Take out:** spawns beside the stablehand as a temporary, unsaddled horse (`SET_PED_AS_TEMP_PLAYER_HORSE`), walking toward the player.
- **"out" records:** kept until the horse becomes the saddle horse (dropped) or vanishes unsaddled (back to stored, also after a restart). Counts for the duplicate check.
- **Auto-store** (Settings, default on): a former saddle horse is stored when the player is more than 50 m away.
- **Tack-free fingerprint** (model + gender + components that are not saddle or tack); old records are covered by hash.
- **Story gate** wiring ("Stables aren't open yet", Debug override "Ignore story gate"); no reliable detector found, so not enforced.
- Debug: "Clear stored horses for this profile" (with confirm). `tests/rotation_test.cpp`.

### Changed
- Store and Retrieve are now "Store at Hitchrail" and "Take out"; the "Hitchrail stable" prompt is replaced by the two stablehand prompts. Storing and taking out still work only at log level Debug.
- Release is gone from the menu (no record deletion except the Debug clear). Swap is gone.

### Removed
- The release probe and the PERSCHAR / taming-state logging (they gave no usable values).

## [0.1.0-log1] - unreleased (read-only logging build)

### Added
- **Horse logging (Debug log level only):** menu item "Log nearby horses" and Ctrl + menu key (works mounted, away from a stable). One `horselog:` block per horse within 15 m, plus the player's saddle, active, temp and owned horse wherever it is: label `horse #n <breed> <distance> m`, every ownership getter, `_GET_ACTIVE_ANIMAL_OWNER`, `_GET_HORSE_TAMING_STATE`, PERSCHAR index with validity (also for index 0), and the full component list with several ways to read each component's category (`_GET_CATEGORY_OF_COMPONENT_AT_INDEX` p2=0/1, `_GET_SHOP_ITEM_COMPONENT_CATEGORY`, `_IS_META_PED_USING_COMPONENT`, category list, asset layers).
- The same blocks are written automatically when the player's saddle horse changes (old and new horse).

### Changed
- Store and Retrieve are switched off in this build (read-only: nothing is stored, deleted or spawned).
- Stable-hand model is `S_M_M_LiveryWorker_01` (0x8649EF17), seen at Valentine near (-364, 796); the old guess was wrong.
- `*-Hitchrail.log` is git-ignored.


## [0.1.0-probe1] - unreleased (release probe, test build)

### Added
- **Release probe:** on Store, right before the horse is deleted, calls `_CLEAR_ACTIVE_ANIMAL_OWNER`, `SET_PED_OWNS_ANIMAL(false)`, `_SET_PLAYER_OWNS_MOUNT(player, 0)` and, only if `_GET_PERSCHAR_INDEX_FROM_PED_INDEX` finds one, `_DELETE_PERSCHAR`, logging the game's getters before, after each step, after the delete and again 2 s and 8 s later (`probe:` lines, Info level). If the delete fails the ownership is claimed again. Aim: find out whether any runtime native frees the game's stable slot (no dedicated native exists).
- **Fingerprint check:** Store refuses a horse whose fingerprint (model + outfit + gender + sorted components) is already stored, with a notice. Checked against every stored record, so files from 0.1.0 are covered. `stats.fingerprint` holds a short id. Two different horses with the same breed, look and tack count as the same (known false positive).
- `horse::fingerprint` / `fingerprintId` with host tests.

### Changed
- Store and Retrieve are test-only: they work only at log level Debug (Settings > Log level), otherwise a notice says so. Release and the list are unchanged.
- Zip name `0.1.0-probe1` (CMake default suffix).


## [0.1.0] - unreleased (M2, test build)

### Added
- **Store current horse:** snapshots the player's own saddle horse within 10 m (model, outfit, components, gender; bond probes logged only), writes the record atomically, shows "<name> stored", then removes the horse. A failure keeps the horse and says why.
- **Stored horses** screen (name, stored date, scrolling list) with **Retrieve** and **Release** (confirmation first).
- **Retrieve:** spawns the model 4 m in front of the player, applies outfit and components, makes it the player's saddle horse, then deletes the record. Spawn or claim failure deletes the spawned horse and keeps the record. A swap confirmation stores the horse that is out first.
- `Storage::remove` / `find`; `HorseInfo.h` (hash text, breed labels, ids) with a host test; generated `data/PedModels.h` (1,690 ped model names) and `tools/gen_ped_models.py`.
- The Debug ped dump now names each model.

### Changed
- Valentine stable point moved to (-352, 770, 116), near where the player stands; the three "stable-hand candidates" from the M1.5 ped dump are horse models, not a stable-hand.
- Version is now plain `0.1.0` (no `-m` suffix).

### Known gaps
- Untested in game. No native reads a horse's player-given name, so the name is the breed label; gender and bonding cannot be restored. See `docs/NATIVES.md`.

## [0.1.0-m1.5] - unreleased (M1.5, test build)

### Fixed
- The Debug ped-model dump now runs right after a stable approach is detected, lists every ped within 60 m whatever the distance to the stable, and always logs the count, so the stable-hand model can be found from one log.
- Docs no longer say fonts use `$title1` tags by default.

## [0.1.0-m1.4] - unreleased (M1.4, test build)

### Fixed
- Font tags were still printed literally in M1.3 (also through `_DISPLAY_TEXT`). The menu now sends plain text only: `FontTitle`/`FontHeader`/`FontBody` are empty by default, and tags are an opt-in, unverified experiment. `<` and `>` are stripped from every drawn string.
- Text, rows and hints now fit: the scene is built by a pure `MenuScene.h` (host-tested at 1080p, 1440p, ultrawide and 720p for overflow and overlap). Hints are two single lines, right-aligned ("Select  Enter", "Back  Esc"). Selection arrows on value rows are game sprites, not `<` `>` characters.
- Debug log of all ped models within 40 m once per stable approach, to identify the real stable-hand model (the guessed 0xA27B73FE found nothing).

## [0.1.0-m1.3] - unreleased (M1.3, test build, with M1.2 profiles)

### Fixed
- Font tags were printed literally: text now goes through `SET_TEXT_SCALE` + `_SET_TEXT_COLOR` + `VAR_STRING` + `_DISPLAY_TEXT`, which parses the markup.
- Layout overflow: title, subtitle, rows, description and notice are fitted to their boxes; hints are stacked one per line, right-aligned, so they cannot overlap.
- The screen aspect now comes from the game window, because `GET_SCREEN_RESOLUTION` reported 1280x720 on a 1440p game; both are logged.
- Info log "Stable approach: ..." with the position source ('stablehand' or 'table') and position, once per approach.

### Added
- Profiles: one stable file per playthrough, `Hitchrail\stable_<name>.json`. Settings > Profile cycles through them or creates "New profile..." (Playthrough 2, 3, ..., max 10). `Profile=` in `Hitchrail.ini` (default "Playthrough 1"). The menu header shows the active profile. Switching applies at once.
- An old `stable.json` is renamed to `stable_playthrough-1.json` on first start.

### Removed
- `SaveScope` (single shared file).

## [0.1.0-m1.1] - unreleased (M1.1, test build)

### Changed
- Defaults: `MenuKey=F7` (F6 clashed with the game's photo mode), `StableRadius=30`. Valentine's stable point corrected to (-360, 781, 116) from the M1 test log.
- The menu is drawn in the game's own style: black panel, framed "HITCHRAIL" header with a "Horses" subtitle, dark rows with a red selection outline, divider and one-line description, and Select/Back hints at the bottom right (controller letters when a pad is in use). Game textures are loaded at runtime from the game's own texture dictionaries (nothing is shipped), with plain rectangles as the fallback. Esc now goes back.
- "Store current horse" is greyed out until storing exists.
- `MenuKey` is limited to F7 to F11. Out-of-range INI values are clamped and logged.

### Added
- "Hitchrail stable" prompt (native UI prompt) near a stable; it opens the menu.
- In-game **Settings** (radius, max stored horses, menu key, prompt on/off, log level), saved to `Hitchrail.ini` atomically with comments kept. `MaxStoredHorses`, `ShowPrompt` INI keys.
- Context looks for the stable-hand ped at runtime and measures to it, falling back to the table; the log names the source. Debug log of the player position whenever "near stable" changes.
- `GET_MISSION_FLAG` must stay true for 5 s to count; raw changes are logged at Info with the position.
- Host tests for the layout maths, limits and INI editing.

## [0.1.0-m1] - unreleased (M1, test build)

### Added
- `Context`: Story Mode, alive, on foot, player control on, no mission, not wanted, within `StableRadius` (default 15 m) of one of seven hard-coded stables. Every change is logged at Debug level.
- `Menu`: `MenuKey` opens a native-drawn menu only when Context allows it, otherwise a notice says why. Items: "Store current horse (coming soon)", "Stored horses (N)", "Close". Keyboard (arrows, Enter, Backspace) and controller (D-pad, A, B).
- `Storage`: `Hitchrail\stable.json`, schema 1, atomic write with `.bak`, loaded at startup with the count logged. Hidden `WriteTestRecord=1` debug flag.
- `SaveScope`: research result, single shared file (no reliable save-slot native).
- `StableRadius` in `Hitchrail.ini`. An `Hitchrail.ini` created by 0.0.x has no such line; the default 15 m is then used. Delete the file to get the new one.
- Host unit test for the JSON layer, run in CI.
- `docs/NATIVES.md`: every native used, control hashes, stable positions, save-slot findings.

### Fixed (found in review)
- A stable file with a wrong-typed field no longer kills the script thread: it counts as unreadable, so the `.bak` is tried and the file is never overwritten.
- Saving no longer fails on invalid UTF-8 in a field (replaced instead).
- Unknown fields in `stable.json` (top level and per horse) are kept on re-save.
- The menu no longer closes one frame after opening because of a stale cached context.
- Distance to a stable is horizontal only.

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
