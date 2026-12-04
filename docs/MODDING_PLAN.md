# OpenEE64: data-driven content and modding plan

Status: describes the repository as it is (branch `x64-mods`, checked 2026-12-04), then proposes the next phases.
Paths are relative to the repository. `src/EE` stands for `src/Empire Earth`, `src/AoC` for `src/Art of Conquest`,
`M/` for `src/Empire Earth/Mods/`. The base game is Empire Earth; *The Art of Conquest* (AoC) is a mod.

Companion documents: `docs/DATA_FORMATS.md` (the field-level layout of the `db\*.dat` tables), `docs/MODEL_FORMATS.md`,
`docs/DEVIATIONS.md` (every place the code differs from the original, including the `## Hooks` entry of each event),
`docs/FIXES.md`.

This plan grew out of Protryon's original modding plan for `empire_earth_next`. Its inventory of hard-coded rules
(§1.2) and caps (§2.3) is kept, re-counted against today's code. Its target architecture is replaced by what was
actually built (§3).

---

## 0. Executive summary

- **The game data is already open.** `tools/open_data.py` turns an install into one loose `Data` tree: the 36 db tables
  as text (31 CSV, 5 YAML), models as glTF, textures as PNG. The game reads the text forms directly. Every table field
  the game reads has a name.
- **Mods exist and stack.** A mod is a folder in `Mods\` with a `mod.ini`. It can have:
  - `Data\` files that replace whole files;
  - sandboxed Lua 5.4 scripts that change any of 36 tables per row and field, add epochs and give units roles;
  - texts by key;
  - civilizations: tags, traits that give a civilization its own units and looks, new Civilization Builder categories
    and premade civilizations;
  - handlers on 32 events;
  - saved per-game state;
  - settings shown on a Mods tab;
  - a native C++ module.
  Several mods run together. They load in an order the player sets; handlers stack; data changes merge in that order.
- **AoC is a mod, but mostly a code mod.** Its data is ~5,100 generated Lua statements with nothing left over. Its
  rules are AoC's own C++: `aoc.dll` overrides **403** of the **412** functions the game marks overridable.
  - An override replaces a whole function, and the first mod in load order keeps it.
  - A second mod overriding the same function is refused. Overrides therefore do not stack, and AoC holds almost all
    of them.
- **The modding gap now has three parts.**
  1. *Overrides instead of hooks*: what AoC changes is expressed as whole-function swaps. An outside mod (Grille's
     *Age of AI* is the worked example, §3.7) collides with AoC instead of joining it.
  2. *Caps*: unit classes, events/effects, epochs and family rows now grow with the data. Weapon kinds (6), resources
     (7), terrain types (17), players (16), difficulty levels (3), AI behaviour slots (129) and civ categories (35) do
     not.
  3. *Logic in code*: world constants still read by bare number (~100 sites), ~760 `kUnitType*` tests (30 roles
     replace the converted ones), the civ-builder attribute map, scenario triggers, victory rules, and the AI's
     literals.
- **The path.**
  - First make hooks able to veto and take over a single case, so that AoC's overrides can become stacking handlers
    and outside modders can join without colliding.
  - Then retire AoC's overrides family by family, each one proven identical to retail AoC.
  - Then carry on lifting caps and moving hard-coded rules into data.
  - The far goal is AoC as nothing but data and Lua. Not all of it can get there: some of AoC is a different
    algorithm, and its save layout is retail's.

---

## 1. What is data-driven today and what is hard-coded

### 1.1 Data-driven today

**Db tables.**
- 34 file keys are defined in `src/EE/Database/EEDbObject.cpp:12-45`. They are loaded by `EEInitializeDatabase`
  (`src/EE/Empire Earth/Empire Earth.cpp:2631-2843`). `dbobjects` is loaded by `EEUnitClass::CreateUnitClasses`
  (`src/EE/Units/EEUnitClass.cpp:2721`).
- The 7 UI tables are loaded by `UIManager::LoadDatabase` (`src/Low-Level Engine/User Interface/UIManager.cpp:618`).
- **Every loader goes through `EEDbFindFile`** (`src/EE/Database/EEDataTextFile.cpp:114`). It serves:
  - a table the mods changed (in memory);
  - else a `.csv`/`.yaml` text form compiled to the binary record stream (`EEDataText*`, specs generated into
    `EEDataTextSpecs.h`);
  - else the `.dat`.
- Text forms keep only the fields the game reads (`tools/eedata`). The gates are "every value the game reads equals
  retail" and a text → db → text round trip.

Counts are given as EE / AoC data.

| Table | Shape | Controls | Notes |
|---|---|---|---|
| dbobjects | 724 / 848 rows; record 1948 / 1960 bytes; 257 / 263 named fields | Every unit, building, resource, projectile and ambient | Unit type == row index; 112 / 110 rows are holes (`mUnitType = -1`), so 612 / 738 real types. Max type 723 / 847. |
| dbtechtree | 14 / 15 epoch groups | Techs and epochs | Epochs are a chain with stable ids (§2.2). AoC's Space is added by its script (`ee.epochs.add`). |
| dbevents + dbeffects | 1500 events (256 / 289 with effects); 2000 effects (highest used 1381 / 1565) | What researching a tech does | **Already a small effect language**: 22 kinds (`src/EE/Scenario Manager/EEEvent.cpp:257-328`), 35 attribute cases up to 45 (`:541-714`). Both tables grow past the original sizes. |
| dbworld | 84 / 95 rows | Global constants (pop limits, wonder countdown, game speeds, elevation, cloak damage, difficulty scaling …) | **Still read by number** (§1.2 B). `GetFloatValue(i, default)` covers rows a table lacks. |
| dbfamily | 55 / 60 rows × 68 attack kinds | Damage multipliers | Rows come from the file, up to 68. |
| dbweapontohit | 6×6 | Weapon vs armour to-hit | 6 is a hard size |
| dbcpbehavior | 124 / 126 rows in 129 slots | Strategic AI tuning, Easy/Medium/Hard per record | Records 16, 17, 60, 74-76, 79-81, 83-85 still unnamed |
| dbcalamity | 23 / 36 | Calamities and prophet powers | Kind → class is a registry (§1.2 L) |
| dbcivpowers | — / 23 | AoC's civ powers | **The AoC module's own table** (`src/AoC/Mod/EEAoCMod.cpp:69`). The base game has none. |
| dbcivilization | 27 / 29 categories (cap 35); levels 37 / 60 | Civ-builder categories | `mLevelCount` tells the record forms apart |
| dbunitset | 146 / 173 | Named sets of classes | |
| dbareaeffect, dbupgrade, dbanimals, dbunitbehavior, dbstartingresources, dbgamevariant, dbterrain* , dbcliffterrain, dbcolortable | | Area effects, upgrade chains, herds, start resources, variants, terrain | `dbrandommap` is read and dropped |
| dbgraphics, dbgfxeffects, dbsounds, dbmusic, dbambientsounds, dbbuttons | | Media, command buttons | |
| dbuicontrols, dbuiforms, dbuiback, dbuifonts, dbuicontrolevents, dbuiformevents, dbuihotkey | | **The whole UI and the hotkeys** | Scriptable (kinds `control`, `form`, `hotkey` …). Events bind to C++ handlers (`src/EE/UI Events/`). |

**Text formats.**
- **`.tai` unit AI scripts** (59 base, 73 with AoC). These are state machines parsed by `EELoadScript`
  (`src/EE/Units/EEUnitAction.cpp:820-928`).
  - The vocabulary is C++: 242 triggers (`EEUnitTrigger::RegisterAll`, `:146`) and 162 actions
    (`EEUnitAction::RegisterAll`, `:585`).
  - A native module can add triggers (AoC adds 9, `src/AoC/Mod/EEAoCClasses.cpp:185-199`) and replace the action
    list. A Lua mod cannot.
- **`.rmv` random-map scripts.**
  - About 147 keywords, parsed by the Default generator (`.../Random Map Generators/Default/Unit10.cpp`).
  - The scripts are still listed outside `gDataPath`. But running simulation mods' `Data\Random Map Scripts` folders
    are listed first, and a mod's file is opened first (`src/EE/Random Map/EERandomMap.cpp:873-907`;
    `Unit10.cpp:861-875`).
- **Scenario triggers** are binary, inside scenario and save files, and edited with the Scenario Editor (§1.2 H).
- **Localisation.**
  - `src/EE/Language/Language.rc` holds the base game's strings (4,563 lines).
  - Every string has a key made from its `EEStringIDs.h` name (`src/EE/Language/LanguageKeys.cpp`).
  - A mod adds or replaces texts by key in `Strings\<langid>.txt`, and new ids are given out automatically. AoC's own
    strings are its mod's `Strings\0409.txt`.

**The data path** (`src/EE/Empire Earth/Empire Earth.cpp:1265-1293`; `FSPath::FindFile` searches folders, then
archives, `src/Low-Level Engine/File System/FSPath.cpp:150-175`):
- the last running mod's layers, then the last mod … the first mod (`M/EEModDatabase.cpp:77-107`);
- then the game's single loose `Data\`;
- then `Data\data.ssa` if present.

Campaign archives are appended at load (`src/EE/Empire Earth/EEGameState.cpp:206,249`).

### 1.2 Hard-coded game rules (ranked)

Value = modding value (H/M/L). Effort = extraction difficulty (L = constants or a table lookup, M = a mapping table
plus call-site edits, H = new mechanism, save/network format changes or many sites). **Done** = what the repository
already has.

| # | System | Value | Effort | Done | Still open (evidence) |
|---|---|---|---|---|---|
| A | **Content caps** | H | M-H | Unit classes, events/effects, epochs and family rows grow | §2.3 |
| B | **Magic `dbworld` indices** | H | **L** | A default for missing rows (`include/ee/EEDatabaseTables.h:73-80`) | 100 sites in 33 files of the exe and 38 in AoC's texts read `gWorldTable.Get*(<n>)`, e.g. `src/EE/Empire Earth/EEVCWonder.cpp:73` (0x22), `EEGameOptions.cpp:290-297,389` (26/27/77), `EEGameState.cpp:383-393` (0x51/0x52). Row names exist only in the tool spec. |
| C | **Combat pipeline literals and rules** | H | L-M | `damage_dealt` question after the formula | below |
| D | **Civ powers** | H | M | Moved out of the exe: AoC's module owns the table and the behaviour, and adds the powers as a Civilization Builder category of its own (`EEModHost::mAddCivilizationCategory`), not as overrides of the civilization manager | The behaviour is still a `switch` on power ids in AoC's text (`src/AoC/Empire Earth/Civilization Builder/EECivPowersManager.cpp`) |
| E | **Civ-builder attribute map** (category level → stat) | H | M | Mods add categories of their own, whose levels give powers or traits (`ee.civ_builder.category(...)`, §3.2) | The game's own categories' map is code: `EECivilizationManager::ApplyUpgradeLevel` (`src/EE/Civilization Builder/EECivilizationManager.cpp:475`) |
| F | **Unit-type special cases** | H | H (many small edits) | **30 unit roles** (`include/ee/EEUnitRoles.h`), settable by mods (`unit "X" { roles = {...} }`). 128 code tests converted, each checked against both games' original tests (`tools/unit_roles.py`) | 758 `kUnitType*` refs in the exe (1,092 originally) and 646 in AoC's texts; 725 / 349 `kUnitCategory*` refs |
| G | **AI: epoch→unit tables, building kinds, composition heuristics, tuning literals** | H | M | Epoch tables answer an added epoch | ~1,167 float literals in `src/EE/AI Thread` (275 more in AoC's), 195 `GetRandom` ranges |
| H | **Scenario triggers** | H | H | — | `include/ee/EEScenarioIDs.h` is unchanged |
| I | **Victory conditions** | M-H | M | — | `EEWorld::CheckGameOver` (`src/EE/Empire Earth/EEWorld.cpp:2139-2218`); no mod event |
| J | **Difficulty**: 3 levels in record layouts and tactical ifs | M | M | — | `include/ee/EEComputerPlayer.h:515-517` |
| K | **Game options enums** | M | L | The epoch range follows the chain (`gEpochChoiceCount`) | Map sizes, speeds, load types: `src/EE/Empire Earth/EEGameOptions.cpp:245-338` |
| L | **Calamity kind → C++ class** | M | M | **Registry first** (`gCalamityClasses`, `src/EE/Calamities/EECalamityManager.cpp:70-98`); AoC registers 7 | Per-calamity literals |
| M | **Resource model**: 5 real resources in 7 slots, gold≡iron | M | H | — | `src/EE/Player/EEPlayer.cpp:3771-3774`; gather-slot map `EEFOFindNewTargetNearOldTarget.cpp:2997-3011` |
| N | **Epoch-keyed media** | L-M | L | Music lists follow the epoch count; an added epoch plays its source epoch's music | The music record still holds 14 epoch flags (`src/EE/Data Pre-Loading Thread/EEMusicObject.cpp:40`) |
| O | **Unit category → C++ class factory** | M | H | **Registry first** (`gUnitCategoryClasses`, `src/EE/Units/EEUnitClass.cpp:2748`); AoC registers 4 | Behaviour stays C++ (a native module) |
| P | **`.tai` vocabulary** | M | M | A native module can add triggers | Lua cannot |
| Q | **Random-map algorithm** and map-size table | M | M / H | Mods' `.rmv` are read | The generator is native |
| R | **UI** | L | L | All UI tables are scriptable | Event → handler binding is code |

**C. Combat.** `EEUnitClass::ApplyHit` (`src/EE/Units/EEUnitClass.cpp:959-1029`):
- `hit = GetAttackFactor(ammo, targetClass) × gWeaponToHitFactors[target][attacker]`, then `dmg = hit × attack`;
- minus `mArmor[weapon]`;
- the elevation factor, which always moves damage by at least ±1 (:990-1008);
- minimum damage 1 (:1009-1011);
- an ally or own unit takes 0, or `ceil(dmg × 0.1)` if the attacker is a herd animal (:1011-1016);
- then the **`damage_dealt` question** (:1017-1019);
- a dead land food source keeps `0.25f` of its food (:1026).

Further combat points:
- Cloaked damage (world 0x58) is AoC's text only.
- Duplicates of the formula remain: `ApplyAreaDamage` (:869-946, not asked) and the physics crush
  (`src/EE/Physics Thread/EEPhysicsModel.cpp:828`).
- Elevation applies to a fixed category list (:1161-1180).
- Morale is `0.8f`/`0.6f` (`src/EE/Units/EEComplexUnit.cpp:2565,2567`). Morale from buildings counts `kUnitTypeHouse`
  (`EEAEMoraleFromBuildings.cpp:47,73`).
- Ticks: regeneration 1000 ms, power 5000 ms, garrison heal 1000 ms (`EEUnitClass.cpp:4574,4595,4620`).
- The difficulty damage tables take their scales from world 0x59 with defaults 0.714 / 1.4
  (`src/EE/Database/EETerrainTypeTable.cpp:263-264`).

**F. Type special cases.**
- What is left in the exe:
  - Volcano projectile (`EEUnitClass.cpp:900,965`);
  - Granary (`EEComplexUnit.cpp:3466`);
  - House (`EEPlayer.cpp:1044,3995`).
- Most-referenced types (exe / AoC): Airport 62/31, Farm 56/22 (a role), PathPoint 50/12, Dock 41/23,
  NavyYard 40/29, Granary 33/15, TownCenter 23/23, Capitol 20/22.
- AoC-only now (in AoC's texts): Teleporter, Roman Legionnaire special attack, slavery, exploration pulses, Robotic
  Farm, Capitol cloaking, Radio Man.
- Fix pattern, unchanged: a role checked instead of an id. Roles are class data, rebuilt at start, never saved; at
  most 64.

**G. AI** (`src/EE/AI Thread`, 84 files; AoC's texts of 29 of them).
- Epoch → class tables (anti-air, fishing boat, gate, tower, wall; `EECPCivilizationManager.cpp:544-731`) give 0 for a
  class past the table.
- Default favourite units 20/242/72/730 (`EEComputerPlayer.cpp:1111-1116`).
- Extra population 50 for classes 0x20/0x1e0 (:1012-1016).
- Counter weights 3/2/1 (`EECPUnitSelector.cpp:1206`).
- Target scoring ×9 / cap 20 / ×3 (`EECPAttackSubGroupUnit.cpp:255-347`).
- None of this tuning has moved to data.

**H. Scenario triggers** (`include/ee/EEScenarioIDs.h`).
- Vocabulary: 8 condition types; 7 effect types with 13 object actions, 13 player actions, media, game and AI
  actions; 67 player values; 75 unit attributes.
- Evaluation: conditions are dispatched in `EESMCondition.cpp:127`, effects in `EESMEffect.cpp:960`.
- Logic is a flat AND/OR chain (`EESMObject.cpp:1897-1908`), polled every 500 ms (`EEScenarioManager.cpp:92`).
- State: 10 variables per player (`include/ee/EEPlayer.h:1218`); unit variables are a vector.

**I. Victory.**
- `EEWorld::CheckGameOver` knows three rules: the wonder countdown (`EEVCWonder`), conquest by vital units
  (`EEPlayer.cpp:704-707`), and no humans left. Scenario effects add Victory/Defeat (`EESMEffect.cpp:1010-1015`).
- `EEVictoryCondition` (`include/ee/EEVictoryCondition.h`) is a ready extension point, still unused by mods.

**M. Resources.**
- `EEResourceType`: none, any, food, wood, stone, gold, iron.
- Slots: `mResourceCaps[7]`, `mCosts[7]`, `mGatherTimes[7]`.
- AoC's carbon is AoC text, not a new resource.

---

## 2. Load-time data flow, ID spaces and caps

### 2.1 Start order

1. **Mods start first** (`EEModAddDataDirectories` → `EEModDatabase::Start`, `M/EEModDatabase.cpp:77-128`):
   - read the mod list and order, and resolve `Requires`;
   - register the game's classes;
   - load the native modules in load order (check each module's override table, call `EEModMain`, set its overrides);
   - apply `GameVersion`;
   - run the Lua scripts in load order;
   - put each running mod's `Data\` in front of the path.
2. `EEInitializeDatabase` (`src/EE/Empire Earth/Empire Earth.cpp:2631`; AoC overrides it). The tables load in this
   order:
   1. startingresources, unitbehavior, sounds, graphics, gfxeffects, music;
   2. family;
   3. buttons, techtree, events + effects, animals, colortable, aiunittargeting;
   4. terrain tables;
   5. **the mods' own tables** (`EEDbLoadModTables`, :2743);
   6. civilization, randommap, **world**, weapontohit, calamity, unitset, areaeffect, upgrade, cpbehavior;
   7. gamevariant, premadecivs;
   8. `UIInitialize`;
   9. user folders, ambient sounds, pools.
3. `EEInitializeGameObjects` (:2850) builds the unit classes from dbobjects (`CreateUnitClasses`).

A script's changes reach each loader through `EEDbFindFile` as an in-memory file. Tables are compiled on first use, and
nothing is written to disk.

### 2.2 ID spaces and cross-references

- **Unit type = dbobjects row = `gUnitClassTable` slot.**
  - The table grows to the largest type (`EEGrowUnitClassTable`, `src/EE/Units/EEUnitClass.cpp:3186-3211`).
  - Scripts name units by name (`unit "Battleship"`). A row copied with `based_on` keeps its source's ids, so the
    script sets `unit_type` itself (AoC's data does: `unit "Emissary" { based_on = "Priest", unit_type = 724, … }`).
- **Epochs.**
  - Each epoch has a stable id (its place in the tech table) and a game number (its place in the chain)
    (`include/ee/EETechTreeTechID.h:31-42`).
  - Scripts hold epoch objects (`ee.epochs.bronze`). Saves write added epochs by name.
  - `ee.epochs.add(name, title, {after|before|from})` copies its source epoch's costs, music and research buildings.
    The new epoch's id is the current epoch count.
- **Events and effects** grow past 1500 / 2000 (`include/ee/EEEvent.h:91`).
- **Strings** have keys. New ids are given out automatically: simulation mods count up, cosmetic mods count down, in a
  16-bit space.
- **Still plain integers:** button, media, sound and graphic ids; unit set ids; area effects; terrain type (a bit index
  below 17); family rows; civ upgrade ids `(category<<6)|level`.
  - Scripts write these as numbers. Only technology prerequisites also take names.
  - **Copied rows are not given new ids automatically**, except technologies: a copy takes the next free id in its
    epoch (`EEModTable::FindFreeTechnologyID`), as do the upgrades `ee.upgrade_line` makes. This is the main remaining
    friction for a data mod that adds content.

### 2.3 Caps that block adding content

| Cap | Value | Status | Where |
|---|---|---|---|
| Unit classes | grows (starts 768 base / 871 with AoC) | **Lifted**, except six `0x300` loops in save loading and two elsewhere | `include/ee/EEUnit.h:1086-1089`; leftovers `src/EE/Player/EEPlayer.cpp:1900-2233`, `EEWorld.cpp:1199`, `EERandomMap.cpp:1021` |
| Event effects / events | grow | **Lifted** | `include/ee/EEEvent.h:63-97`; `EEEvent.cpp:111-176` |
| Epochs | the table's count; a chain | **Lifted**: 14 base, 15 with AoC's Space | `gEpochCount`; `EETechTree::mEpochs` is a deque; AI managers size by it; music record keeps 14 flags |
| Family rows × attack kinds | rows ≤ 68 from the file × 68 columns | Rows lifted; columns fixed | `src/EE/Database/EETerrainTypeTable.cpp:148,170-188` |
| Unit categories (→ C++ class) | 35 for the game; a mod's registered kind may use any number | Registry | `include/ee/EEUnitClassIDs.h:72`; `EEUnitClass.cpp:2748` |
| Civ-builder categories / levels | 35 / 60 | Levels follow the record | `include/ee/EECivilizationManager.h:47-93` |
| Weapon/armour kinds | 6 | Fixed | `src/EE/Database/EEUnitBehavior.cpp:22`; `mArmor[6]` |
| Terrain types | 17, in a 32-bit mask | Fixed | `EEEvent.cpp:~664` |
| Resources | 7 slots, 5 real | Fixed | `include/ee/EEPlayer.h:321,1234`; `include/ee/EEUnit.h:159` |
| AI behaviour records | 129 slots | Fixed | `include/ee/EECPBehavior.h:39` |
| Players | 16 + nature | Fixed | `include/ee/RTSWorld.h:62`; `EEGameOptions.h:78`; network and save formats |
| Scenario variables | 10 per player | Fixed | `include/ee/EEPlayer.h:1218` |
| Difficulty | 3 | Fixed | `EEComputerPlayer.h:515-517`; options `< 3` |
| Map sizes / speeds | 6 / 4 | Fixed | `src/EE/Empire Earth/EEGameOptions.cpp:278-338` |
| Unit roles | 64 (30 used) | One bit each | `M/EEModScript.cpp:1048` |
| String ids | 16-bit, shared | | `M/EEModStrings.cpp:62` |

Triggers, conditions, effects, scenario objects, unit sets, civilisations and unit variables are vectors and have no
cap.

### 2.4 Saves and multiplayer

- **Multiplayer is lockstep.** Peers exchange commands and per-tick checksums (`src/EE/Communications/EEClient.cpp:355`,
  `EEServer.cpp:636`). The sync checksum also covers the mods' saved property store.
- **The join identity** (`include/ee/EEJoinIdentity.h`). The game sums nothing: it presents a retail install's join
  checksum and version text, constants, whatever mods run.
  - Empire Earth's list: a NeoEE install's, then the Empire Earth Community's, then GOG's and Steam's. A retail host
    that refuses one is asked again with the next.
  - A simulation mod that plays as another game states that game's list (`mod.ini` `JoinChecksums`). AoC's mod states
    retail AoC's, so AoC-mod players meet retail AoC players.
  - Hosting, a player presenting any identity of the list is taken.
  - The identity does not check the data: tables that differ from the host's desync, as between two retail installs.
- **The mods' check** (`include/ee/EEModJoin.h`), on a channel a retail game does not read.
  - Our join request carries, after the original's fields, a marker and the simulation mods' checksum: their ids,
    versions, start-up settings and class registrations, in load order. Overrides, cosmetic mods and file contents do
    not count: a mod's id and version stand for its code.
  - A request with no marker is a retail player's, taken whatever mods the host runs. One with it and another mods'
    checksum is refused, and the refusal names the host's mods.
  - Only the lobby's join is checked so; a direct connection is checked by the original's fields alone.
- **Host settings.** A simulation mod's live settings go to joining players of ours (message 0xfd), never to a retail
  player, and apply before load. A made civilization's tags go in their own message (0xfc) while a mod declares a tag
  or a trait.
- **Saves.**
  - Saves still store integer ids.
  - A mods block (`EEMODS`) follows the original bytes and lists the simulation mods and the property store's values.
    A save made with no simulation mod is byte-identical to the original's.
  - One native module may own a save *layout* (a minor version above the game's). AoC's is 250, which reads and
    writes retail AoC saves.
  - A per-mod "own state" section exists in the format, but nothing writes it yet.
  - Loading a save whose mods differ asks first.

---

## 3. The mod layer as built

### 3.1 A mod

- **The folder.** `Mods\<folder>\mod.ini`, section `[Mod]` (`include/ee/EEModManager.h`; `M/EEModManager.cpp:51-208`):
  - `Id`, `Name`, `Version`, `Description`;
  - `Kind` = `simulation` (default) or `cosmetic`;
  - `Requires` (ids that must be on and load first);
  - `Native` (module base name);
  - `DefaultOn` (on the first time the game finds the mod);
  - `WindowTitle`, `GameVersion`, `JoinChecksums` (§2.4), `Community`.
- **Contents** (any of):
  - `main.lua`, which includes other files (else every `.lua` file runs);
  - `Data\`;
  - `Strings\<langid>.txt`;
  - `Config\` (line patches to the lobby's config files);
  - `config.ini` (settings);
  - the native module;
  - sub-folders a script switches on with `ee.mod.use("X")` (layers).
- **Kind** decides what a mod may do:
  - a cosmetic mod is left out of the join checksum;
  - it may override only presentation functions;
  - it declares no saved state, owns no save layout, and its random-map scripts are ignored.
  - Nothing checks that a mod is what it says.
- **Order and on/off** live in the game's `config.ini` `[Mods]`. New folders are added at the end, off unless their
  `mod.ini` has `DefaultOn = 1`. Mods apply at the next start.
- **The Mods tab** (`M/EEModSettingsPage.h`) is a 4th Game Settings tab:
  - a load-order list with up/down arrows and on/off;
  - the chosen mod's details and its settings (`slider | toggle | choice | header`, with `Startup` and `Cosmetic`
    flags);
  - OK becomes Restart when needed.
- `Mods\mods.log` is rewritten at each start: what ran, what was refused and why, tables changed, overrides set, join
  checksum steps.

### 3.2 Data scripts (Lua)

- **Kinds.** 36 kind words, one per table: `unit`, `technology`, `effect`, `event`, `world_value`, `family`, `control`,
  `form`, … (`M/EEModScript.cpp:282-322`). `dbcivpowers` has none, by design.
- **Operations.**
  - `kind "Name" { field = v }` changes a row.
  - `kind "New" { based_on = "Old", … }` copies one.
  - `kind "Name":remove()`.
  - `unit "X".hit_points = 900`.
  - Row iteration: `:rows()`, `:count()`, `:find()`.
  - Arrays (`{7,8}`, `{[5]=3}`) and row lists (`t.parents:append(34)`).
  - `stats_of` copies another unit's stats (`unit "x11 P38" { stats_of = "a Strafe Fighter11 ME262" }`) and
    `costs_of` a technology's costs and time; the block's own fields are set after. Which fields are stats is the
    layout's (`tools/eedata/overlay.py` `COPY_GROUPS`).
- **Fields** use one snake_case rule over the layout's names (`mIronCost` → `iron_cost`). `tools/mod_kinds.py check`
  keeps them unique.
- **Merge.**
  - A block sets only the fields it names, checked before anything changes.
  - Scripts run in load order, each on what the earlier ones left. A later mod wins per field, not per file.
- **Also available.**
  - `ee.epochs.*` (add, after, before, remove);
  - `roles = {…}` on a unit;
  - 8 "own numbers" a record has no field for (`include/ee/EEModOwnNumbers.h`);
  - `ee.text(key, text)`;
  - `ee.upgrade_line(old, new, { epoch, cost })`: a line of upgrades made as the game's own are.
- **Civilizations** (`include/ee/EEModCivilizations.h`).
  - Tags name what a civilization is: `ee.civilization("Japan"):tag("asian")`.
  - A trait gives a civilization's players something, by tag, by a handler or bought as a Civilization Builder
    power: `ee.trait(name, { replace_unit = { old, new }, look_of = { unit, look, from = E.middle }, tags = {...} })`.
    - `replace_unit`: the new unit is made by the old one's technology, in its slot and under its hot key;
      upgrades, events' conversions and attributes follow it.
    - `look_of`: the unit is drawn with another unit's model, at that unit's size, with its picture on the build
      button and portrait, in the ages named (`from`/`to`, or `ages = {...}`). The unit keeps its name, stats and
      footprint.
  - `ee.civilization_tag(tag)` has the same `replace_unit` and `look_of`.
  - `ee.civ_builder.category(name)` adds a category of upgrades; `:power(...)` a level that gives a trait.
  - `ee.add_civilization(name, {...})` declares a premade civilization; `ee.has_civilization(name)`.
  - `ee.player(n)` in a handler: the player's civilization, premade and tags, `researched`, `tech_shown`,
    `hide_tech`/`show_tech`, `convert_units`, `has_tag`/`add_tag`, `give_trait`, `replace_unit`.
  - A game begun from a save or scenario applies the players' traits without converting their units.
- **Generated data mods.** `tools/data_mod.py make` writes a second install's tables as changes against Empire Earth's.
  - `check` proves offline that applying them gives the other game's tables, and `--negative` proves broken files
    are caught.
  - AoC's output is 5,084 statements, with 0 cells not taken.

### 3.3 Events

- **32 events**, one table (`M/EEModEvents.cpp:64-162`). Each call site carries a `// DEVIATION` line, and each event
  has a `### name` entry under `docs/DEVIATIONS.md` `## Hooks`. `tools/mod_events.py check` keeps these in agreement
  on every build.
- **Registration.** Lua uses `ee.on(name, fn)`; native code uses `EEModHost::mOn`. Both go into one list per event,
  **in load order**: handlers stack.
- **Questions** hand each handler the answer so far, and the game takes the last.
- **Safety.**
  - A failing handler is logged and the rest still run.
  - Notifications are not announced while a save loads.
  - Handlers outside the simulation (presentation; `tech_cost`, `can_afford` and `can_convert` when the UI asks)
    may not write saved state.
- **The events:**

| Group | Events |
|---|---|
| Units | `unit_placed`, `unit_completed`, `unit_removed`, `unit_killed`, `unit_damaged`, `unit_converted`, `unit_action_changing`, `unit_action_changed` |
| Research | `research_queued`, `research_cancelled`, `research_completed`, `epoch_advanced` |
| Combat and cargo | `shot_fired`, `projectile_hit`, `cargo_loaded`, `cargo_unloaded` |
| Game and players | `players_created`, `civilization_applied`, `player_tick` (per player, mid-step) |
| Questions | `damage_dealt`, `conversion_chance`, `tech_cost`, `payment`, `can_afford`, `can_convert` |
| Presentation | `unit_opacity`, `command_buttons` |
| Editor (native) | `editor_game_page_made`, `_loaded`, `_saved`, `_closed` |
| Outside the game | `lobby_key_needed` |

- **What the mechanism lacks.**
  - **No veto that stacks.** A yes/no question folds in load order, so a later mod can overturn an earlier "no".
  - **No per-case take-over.** `payment` does it ad hoc.
  - **No native-only flag** for hot paths.
  - **No "also while loading"** for handlers that keep derived state.
  - **Announce code is hand-written per event**, about 20 lines each.
  - **No game-flow events** (game started, loaded, saving, end of step) and **no victory event**.

### 3.4 Native modules and overrides

- **The module.** `mod.ini Native = X` loads `X.dll`/`.so`/`.dylib` before the scripts.
  - `EEModMain(const EEModHost*, const EEMod&)` runs once.
  - The host offers: `mOn`, `mLog`, `mGetSetting`, `mRegisterClass`, `mDeclareProperty`, `mGetProperty`,
    `mSetProperty`, `mRegisterSaveLayout`, `mFindString`, `mAddCivilizationCategory` (`include/ee/EEModNative.h`).
  - No build stamp ties a module to an exe build.
- **Class registries** (14: unit categories, physics models, calamities, 6 effect kinds, attack sub-groups and their
  units, messages, table readers, unit trigger names; `include/ee/EEClassRegistry.h`).
  - A later mod's registration replaces earlier ones, silently.
  - Registrations count in the join checksum.
- **Overrides** (`include/ee/EEModOverride.h`).
  - `EE_OVERRIDABLE(simulation|ai|presentation)` above a definition makes it a slot: **412 marks in 125 files** (265
    simulation, 61 ai, 86 presentation; 4 are test probes).
  - A module overrides a function by defining one of the same name and signature. The game's own text stays callable
    as `F$base`.
  - **Cost:** one indirect jump, and no inlining of the marked function. Unmarked code compiles exactly as before
    (`tools/override_same.py`).
  - **Conflict rule:** the first mod in load order keeps a function. A later mod that overrides it is refused
    whole, with the reason in `mods.log`.
- **Build.** `tools/build.py --native-mod <folder>` (Windows) or `tools/xbuild.py` (macOS, Linux), through
  `tools/native_mod.py`. Its `module.build` names the override texts' tree and the groups that must move together.

### 3.5 State and saves

- **The property store** (`include/ee/EEModProperties.h`).
  - Typed fields (whole number, number, yes/no) declared per mod on the game, a player or a unit.
  - Read and written from handlers, saved with the game, and **counted in the sync checksum**.
  - Lua globals are locked after the first run, so state has to go here.
- **Save sections** are covered in §2.4.

### 3.6 Lua

- Lua 5.4.7, unchanged, compiled as C++.
- **Libraries:** base, table, string, math, utf8. No io, os, package or debug. `load`, `dofile`, `collectgarbage` and
  `math.random` are removed.
- **Determinism:** fixed string-hash seed, fixed `table.sort` pivot, `.` as the decimal point, no addresses in text.
- **API:**
  - the 36 kinds, `ee.epochs`, `ee.text`, `ee.upgrade_line`, `ee.mod.*`, `ee.mods.active`, `ee.setting`, `ee.on`,
    `ee.properties`, `ee.log`, `ee.include`;
  - civilizations: `ee.civilization`, `ee.civilization_tag`, `ee.trait`, `ee.civ_builder`, `ee.add_civilization`,
    `ee.has_civilization`, `ee.player`;
  - machine-local only: `ee.store`, `ee.machine.serials`, `ee.net` (asks the player first).
- **Known gap:** a script's presentation handlers share its Lua state with its simulation handlers (stated at
  `include/ee/EEModEvents.h:40-46`).

### 3.7 The mods that exist, and what they show

- **NeoEE** (`mods/NeoEE`) is data and Lua only. It picks an `AoC` or `Classic` layer by
  `ee.mods.active("unearthed.aoc")`, then changes game variants, starting resources, UI and world values. It adds 164
  map scripts, lobby config patches and a lobby-key handler. **It runs together with AoC.**
- **Art of Conquest** (`src/AoC/Mod`, built per machine from the installs):
  - `data.lua` (generated), `dbcivpowers.dat`, `Strings`, AoC-only media;
  - `aoc.dll`: AoC's retail text of 403 marked functions, plus about 40 class registrations (unit categories,
    calamities, effects, messages, its table reader), and its powers as a Civilization Builder category;
  - its Japan and Korea, declared as premade civilizations in `data.lua`;
  - a save layout;
  - handlers on `can_afford`, `player_tick`, `unit_action_changing` and the editor page events.
  - It is built this way so that a game with the mod plays bit for bit as retail AoC.
- **What AoC's overrides could become** (first pass, one reader, over the 404 it then held, from the reasons the
  ledger records):

| Class | Count | Examples |
|---|---|---|
| Data: a field, table, role, setting or registered class | 109 | the epoch's tech storage as a map by id (24), swimming at cruise altitude, missile lifetime, attack frames, scenario attribute tables, path machine kinds |
| A notification | 32 | `unit_tick` (8, native-only), `game_started`, `ai_tick`, `projectile_landed`, existing `unit_action_changed` |
| A question, veto or per-case take-over at a spot | 101 | `can_reach` (22: "connected continents for this unit"), `can_target` (11), `unit_condition` (8), `command_received` (5), `area_effect_covers` (5), `tech_allowed` (4), `unit_moved` (4) |
| Stays a whole override | 81 | AoC's save layout (29), the random map generator, AI decisions that differ by rounding, formations, turning physics, wire formats, retail bugs kept for sync |
| Presentation | 81 | terrain family, effects, sky and sound; the edge-scroll feel; base fixes AoC already has |

  The 133 hook-shaped overrides need 50 hook names, of which 9 exist. The 12 most used names cover 80 of them.

- **The example mods**, each its own repository: *Civilization Units* (traits: a civilization's own units with
  `replace_unit`, its own buildings with `look_of`; `stats_of`; new premade civilizations; `ee.upgrade_line`),
  *Extended Ages* (two new epochs and renamed ones; `ee.text`) and *Extra Animals* (25 new units copied with
  `based_on`, with their own graphics and animals rows).
- **Grille's *Empire Earth: Age of AI*** (GPL-3.0) is a 32-bit DLL that patches the retail exe. It has **111 hooks live
  in a normal game**, and it is the measure of what an outside modder needs.
  - Most of its patches are "run the original, then adjust": they need an event at that spot, not an override.
  - 37 of them land on functions AoC overrides. Sorted:
    - 14 need a plain listener;
    - 9 need a listener that can take over one case;
    - 5 are base-game bug fixes;
    - 7 fall away (his renderer, retail window code);
    - 1 is an AoC setting;
    - **1 is a real conflict**: edge scrolling, cosmetic, settled by a setting.
  - He also needs:
    - an AI per player slot (his brain replaces `EEComputerPlayer::Update`);
    - a mod's own block in saves;
    - his ~366 settings on the Mods tab;
    - headers that expose the functions and fields he reads (the bulk of his API layer).

---

## 4. Phased plan

The order: make hooks stack properly → retire AoC's overrides into hooks and data → bring outside mods in → keep lifting
caps and moving rules into data. Each step is proven unchanged before it merges.

### Phase 0: gates

The gates are in `tools/harness/gates/` (see its README):
- **G1, replay** (`wtgate.sh ROOT big`, `replay.sh`): base-game replays against retail recordings. Run it after any
  change to the simulation.
- **G2, AoC cross** (`aocmod_cross.sh`): a game with the AoC mod against the stored retail AoC recording.
- **G3, mod probe** (`modprobe.sh`): the test mods in `tests/` (native, override, property probes).
- **Every build:** `mod_events.py`, `mod_kinds.py`, `unit_roles.py` and `override_entry.py` checks.

Still open:
- The retail recordings stay outside the repository (`EE_GATES_RECORDINGS`). A contributor needs a way to make their
  own, from a retail install.
- The gate scripts are bash and Windows-only (`cygpath`, `attrib`). Port them to Python, like every other tool, so
  they run on macOS and Linux.

### Phase 1: the hook mechanism, version 2 (no behaviour change)

1. **Event kinds** in the table:
   - `notification`;
   - `question` (fold in load order, as today);
   - **`veto`**: any handler's "no" stands, whatever the order;
   - **`take-over`**: the first handler in load order that claims a case handles it. The base text is skipped for
     that call only, and later handlers are told.
2. A **native-only** flag for hot paths (per unit tick, per shot, per path step). `ee.on` refuses these events.
3. An **also-while-loading** flag for native handlers that keep derived state.
4. **Announce code generated from the table** (an X-macro or `tools/mod_events.py`), so the table stays the only list.
5. **Lua:** a veto returns `false`; a take-over returns `true` plus the case's results.
6. **Registry collisions logged** in `mods.log`, like refused overrides.
7. **Optional:** override chaining. A later mod's override may call the previous holder (`F$next`) instead of being
   refused, so wrappers stack. Two replacing overrides would still be reported as a conflict.

- **Retires:** AoC's `EEComplexUnit::StartAction` (needed only for the loading case); `payment`'s ad-hoc take-over
  becomes a real one.
- **Gates:** G1 identical with no handler; a two-mod probe (both listen, one vetoes, one takes over; swapping the order
  gives the documented result); G2 unchanged.

### Phase 2: the shared hooks (base side only)

The order is by value: AoC overrides each would retire, plus Age of AI hooks served.

| Hook | Kind | Retires (AoC) | Serves (Age of AI) |
|---|---|---|---|
| `can_target` | veto | 11 | target filter (4 sites) |
| `can_reach` | question, native-only; one base continent query | 22 | — |
| `unit_condition` | question | 8 | build-repair retry |
| `command_received` | veto / take-over per player command | 5 | 5 (load split, tribute, chat, resign, select) |
| `game_started`, `game_loaded`, `game_saving`, `tick_end` | notification | 2 | 6 |
| `attack_step`, `shot_launch` / `aim_point` | question / take-over | 4 | 2 |
| `unload_tiles` | take-over | 3 | 3-4 |
| `unit_tick`, `unit_moved` | notification, native-only | 12 | 1 |
| `area_effect_covers`, `tech_allowed` | question | 9 | — |
| `population_cap`, `resource_gained`, `citizen_next_resource`, `victory_check` | question / notification | 2 | 5 |

- **Retires:** nothing yet. The hooks sit in the base text with no handler.
- **Gates:** G1 identical (one gate for the batch); a probe mod that listens on every new event and answers the base's
  answer changes nothing.

### Phase 3: retire AoC's overrides, family by family

- **The rule.** Replace AoC's text with a handler only where the base text plus the handler equals AoC's text in every
  case. Record each one in `module.build`'s `Same` list with the reason, and respect the `Together` groups.
- **Order:**
  1. the data class first (109: the epoch map by id, roles, fields, tables, registries);
  2. then the hook classes by family (`can_reach`, `can_target`, `unit_condition`, `unit_tick`, `command_received` …).
- **Ceiling:** 242 of the 404 sorted in §3.7. The 81 whole overrides and the 81 presentation overrides stay or move
  later.
- **Gates:** G2 per family. G1 when a family changes base text. A family that cannot pass stays an override, and its
  ledger line says why. Batch families to keep the gate count low.

### Phase 4: platform features for outside mods

1. **AI per player slot.** A computer-player registry chosen per slot in the setup screen and consulted at
   `EEComputerPlayer::Update`. The choice travels with the host settings.
   - This also gives per-slot difficulty. Retail already keeps difficulty per computer player and saves it; only the
     lobby sends one value. A retail client in the lobby keeps the slots together.
2. **A mod's own save section** in the `EEMODS` block, beside the property store. It counts in the sync checksum only if
   declared simulation state.
3. **His ~366 settings as his mod's `config.ini`** on the Mods tab (it already scrolls, and `header` rows group
   settings). Whether hundreds of rows need more than that is a question for when they're there.
4. **An SDK:** the `include/ee` headers a module needs for plain calls and field reads, with `EE_DATA`/`LLE_API`
   exports where missing.
5. **Done:** a mod that plays as a retail game presents that game's join identity (`JoinChecksums`, §2.4), so AoC-mod
   players meet retail AoC players.

- **Gates:**
  - the save cases: a modded save with a section loads in the unmodded game without crashing;
  - a multiplayer join with an AI slot choice;
  - G3.

### Phase 5: Age of AI as a mod

- **Port order:**
  1. the AI brain on the registry;
  2. game flow;
  3. combat;
  4. commands and transports;
  5. UI and camera, with AoC's scroll as a setting (the far zoom is the base game's already: Max Zoom);
  6. editor.
- **The rest:**
  - His renderer does not port: the base game's own draws the way his does (the terrain in chunks kept on the GPU,
    the models' parts kept on the GPU and drawn instanced; `docs/DEVIATIONS.md`).
  - His 15 engine fixes go into the base game (`docs/FIXES.md`), not into the mod.
  - His 13 platform patches (window, DirectDraw, registry) fall away.
- **Target:** zero simulation overrides in his mod.
- **Gates:**
  - AoC and Age of AI on together, in both orders, with nothing refused;
  - with his AIs off, G2 unchanged;
  - with his AIs on, a two-machine game stays in sync.

### Phase 6: lift the caps (in order of content value)

Each item: replace the fixed array with one sized from content, fix every literal bound, and run G1/G2.

1. **Leftover unit-class bounds:** the `0x300` loops in save loading, `EEWorld.cpp:1199` and `EERandomMap.cpp:1021`.
2. **Automatic ids for copied rows** (unit type, button, graphic, sound, unit set …; technologies have them), so a
   data mod adding content does not pick numbers by hand. References by name in scripts, wherever a field holds an id.
3. **AI behaviour slots (129)** and the unnamed records; **families' columns (68)**; **civ categories (35)**.
4. **Terrain types** (17 in a 32-bit mask) and **music's 14 epoch flags**.
5. **Weapon/armour kinds 6, resources 7:** large surface (unit stats, AI, UI, network). Only if a mod needs it.
6. **Players 16:** network messages and the save format. Last.

### Phase 7: move hard-coded rules into data (ranked; each an independent change with G1)

1. **Named world constants (B).** Give `dbworld`'s rows names in the base spec too. Replace the ~100 numeric reads with
   named ones and expose the names to scripts (`world_value "pop_limit"`). Then add named constants for the combat and
   AI literals (morale 0.8/0.6, food 0.25, tick lengths, AI timers). Mechanical; the biggest immediate value.
2. **Roles for the rest of the type tests (F):** House, Granary, Airport, Dock, NavyYard, TownCenter, Capitol, PathPoint
   first. Each conversion checked by `tools/unit_roles.py` against both games.
3. **Damage pipeline (C):** `ApplyAreaDamage` asked like `ApplyHit`; the elevation category list as a role.
4. **Civ-builder attribute map (E)** and **civ powers (D)** as data. This retires AoC's power `switch` into its
   `data.lua`.
5. **AI data (G):** epoch roles, building kinds and composition weights as tables. Difficulty levels (J) as arrays.
6. **Victory (I):** `victory_check` plus registered victory types (`EEVictoryCondition`).
7. **Scenario triggers (H):** the existing condition and effect vocabulary reachable from Lua. The trigger files stay
   as they are.
8. **`.tai` vocabulary (P)** extended from Lua for new unit behaviours.

### First three concrete steps

1. **Write the two-mod probe** (Phase 0) that the hook kinds will be judged by, beside the existing probes in `tests/`.
2. **Hook mechanism v2** (Phase 1): veto, take-over, native-only, also-while-loading, generated announce code. Retire
   `StartAction`.
3. **`can_target` and `can_reach`** (Phase 2 → 3): the two families that retire 33 AoC overrides and give Age of AI its
   target filter. One base continent query replaces 22 copies.

---

## 5. Risks and open questions

- **Determinism.**
  - A handler runs inside the lockstep step on every machine, so handler order must be the same everywhere. Today the
    join checksum's mod list and order guarantee it.
  - Veto and take-over must not depend on anything machine-local.
  - Lua answers are 32-bit integers or finite floats. Float arithmetic in handlers must give identical bits on
    Windows, macOS and Linux.
- **Equality with retail AoC.**
  - Every retired override must be proven identical by G2, which needs the stored retail recording.
  - Some AoC texts differ in ways a hook after the base cannot reproduce (e.g. `ScoreTarget`'s rounding). Those stay
    overrides, with the reason recorded.
- **Hot paths.**
  - `unit_tick`, `unit_moved`, `can_reach` and path costs run per unit or per step. Native-only keeps Lua off them.
  - Even native, an empty-list test per site must stay the whole cost when no mod listens (it is one test today).
- **Reopened rulings.** The data and hook classes reopen earlier "leave as overrides" decisions (targeting, reach,
  AI managers, path costs). Approve family by family.
- **Load order still decides some things.** Overrides are first-wins; registries are later-wins, silently; questions
  are last-wins. Make the rules agree, or at least log every collision.
- **Retail multiplayer with mods on.** An unmodded game meets retail Empire Earth players, and AoC as a mod meets
  retail AoC players: both present retail identities. AoC's games with retail stay in sync only while its simulation is
  retail's exactly (G2). Another simulation mod running beside AoC is not seen by a retail player, so such a game
  desyncs with one.
- **AoC as only data and Lua.** This is the direction, not a promise. The save layout (29 overrides) is retail's
  interleaved format. Some algorithms (random map, formations, continents) are genuinely different code. Expect a
  small native core to remain.
- **Upstream.** Age of AI keeps changing. Keep the port's game-facing layer thin, so updates merge. Ask him to keep raw
  memory reads inside his own API layer.
