// EEModScript: what a mod's Lua files can do (new unit, not in the original game; EEModDatabase.h).
// UNIT-FLAGS: -EHsc
//
// A script names the things of the game's tables by their kind and name, one block for each thing, as the thing is in
// its table:
//
//     unit "Space Fighter" {                     a new unit: a copy of the one it is based on, under the name given.
//         based_on = "F-15 Fighter",             A name no unit has, without based_on, is an error: a name written
//         epoch    = ee.epochs.space,            wrong never makes a new thing
//     }
//     technology "Battleship" { cost2 = 450 }    a thing that is there: the block changes it (and says no based_on)
//     unit "x11 P38" {                           a unit takes another's stats: what it does in the game (combat,
//         stats_of = "a Strafe Fighter11 ME262", armor, movement, abilities), not what it is or how it looks. The
//         max_velocity = 1.1,                    source is a name, unit "Name" or a class number; a field the block
//     }                                          sets wins. With based_on: one unit's look, another's stats
//     technology "x Pillbox" { costs_of = "Inf10 - Machine Gun" }    a technology takes another's costs and time
//     unit "Old Thing":remove()                  the thing taken out of its table
//     local hp = unit "Battleship".hit_points    a field read; unit "Battleship".hit_points = 900 writes it
//     for u in unit:rows() do ... end            every unit, as the table stands when the loop reaches it
//     unit:count()   unit:find("Name")           how many there are; the one of that name, nil when there is none
//     u:name()   u:index()                       a thing's name, its place in its table
//
// The kinds, one for each of the game's tables but one (kKinds): unit (dbobjects), technology (dbtechtree), button,
// graphic, sound, calamity, unit_set, control (dbuicontrols), world_value (dbworld), effect, event, graphic_effect,
// family, terrain, terrain_type, background (dbuiback), player_color (dbcolortable), premade_civ, upgrade,
// ambient_sound, area_effect, hotkey, ai_behavior (dbcpbehavior), civ_attribute (dbcivilization), animal, form,
// control_event, form_event, ai_targeting, cliff_terrain, game_variant, music, starting_resources, to_hit
// (dbweapontohit), unit_behavior, font. A block is one thing of one table: a unit's costs are on its technology. The
// civ powers' table (dbcivpowers) has no kind, on purpose: that table and the manager that reads it belong to a mod's
// native module, not to its scripts. (tools/mod_kinds.py check, with every build: every table has a kind or is that
// one, and every kind is a table's.)
//
// A thing's name is its row's own text (its label or name), the layout's name for the row, or "#<n>", the row at the
// place n (world_value "#26"); letter case does not count and the first row of a name wins. A new thing is put at
// its table's end (a technology at the end of its epoch's). In a table whose rows have no name of their own a new
// thing is named by the place it takes: world_value "#84" { based_on = "#83" } where the table has 84 rows. A new
// technology takes the next id free in its epoch unless its block gives it one; an id another technology has is an
// error (the game finds a technology by its id).
//
// A field's name is made from the layout's name (the names the text tables show: tools/eedata export) by one rule
// (EEModTable::MakeFieldName): mIronCost -> iron_cost, mNameID -> name_id, mCost2 -> cost2; the layout's own name
// works too; no two fields of a table answer to one name (tools/mod_kinds.py check). A block sets its fields in the
// order of their names, so an error is the same one on every machine. Before anything is changed, a block is an error
// at a name the thing has no field of, at two names of one field, and at the thing's own name (its label or name
// field): the thing is the one of the name the block is on. A block that fails on a new thing takes the thing back.
// A block's order: based_on makes the thing, stats_of / costs_of copy the stats, then the block's fields are set.
// Which fields are stats is the layout's (tools/eedata/overlay.py COPY_GROUPS, with each field's reason; the design
// doc lists them), not the mod's: a unit's ammo_type is a stat (its to-hit table column), its effects are looks.
//
// name, index and remove are the thing's own (u:name()). Where the rule gives a field of the thing's table one of
// those names (a unit's mName, a game variant's mIndex), reading that name is an error that says to read the field by
// the layout's name (.mName, .mIndex); a block or an assignment of the name sets the field (index = 3).
//
//     unit "Tank" { attributes = { 7, 8 } }      a field of several values as a Lua list: each entry sets the value
//     unit "Tank" { attributes = { [5] = 3 } }   of its place, the others stay (here the first two; the fifth)
//     u.attributes[1] = 7                        one of them
//     event "E" { effects = { 34, 35 } }         a row's list (a technology's parents, an event's effects) is given
//     t.parents:append(34)   t.parents:remove(34)    whole; or a value added at its end, or taken out
//
// Epochs, and what stands for a technology's fields of them:
//     local bronze = ee.epochs.bronze            an epoch, by its internal name
//     local iron = ee.epochs.add("iron", "Iron Age", { after = bronze })     a new epoch; iron:before(other)
//     ee.epochs.stone:remove()   ee.epochs.paleo { title = "Paleolithic" }   iron:name()   iron.next
//     technology "Bronze Sword" { epoch = iron, obsolete = ee.epochs.atomic, prerequisites = { 3080, "Bronze" } }
//                                                a technology's epoch and the epoch it is obsolete from (t.epoch = nil:
//                                                it has none; t.obsolete = nil: never), its prerequisites (one list,
//                                                ids or technologies' names, no epoch: a technology is available from
//                                                its own epoch on); unit "Tank" { epoch = iron } likewise
//                                                (u.epoch = nil: none; the record counts from 1, 0 for none). An
//                                                epoch's own prerequisites are its record's four, as the game reads
//                                                them (EETechTreeEpoch::Load)
// "Never" is the number past the last epoch's, which no epoch has: a new epoch takes that number, and what held it
// holds the next one from then on (EEModMoveNever), so that it still names no epoch.
//
// A unit's roles (ee/EEUnitRoles.h: what the game's code asks of a kind of unit), one list:
//     unit "Granary" { roles = { "food_drop_site", "shore_site" } }   the unit has those roles and no other; a name
//                                                that is no role is an error. They go by its unit type, so a block sets
//                                                them after its other fields, and every unit of that unit type has
//                                                them: a copy made with based_on that keeps its source's unit type has
//                                                its roles, and may say them again. Roles that would change another
//                                                unit's (a unit of the same unit type that has others) are an error.
//                                                Once set, the unit's mUnitType is not written again (an error): its
//                                                roles would stay on the old unit type; nor does another unit take that
//                                                unit type by a write (an error): the roles would be its own too
//     local r = unit "Farm".roles                the roles it has, a list of their names (a copy): by the game's
//                                                rules for its unit type and category, then as the mods set them
//
// A string is named by its key (EEModStrings.cpp: its name in ee/EEStringIDs.h by one rule, next_graph), never by
// its id. A field of the record that holds a string's id (EEModHoldsStringID: a unit's name_string_id, a technology's
// name_id) is written as the string's key and read as it. 0 and below there are no string, read and written as the
// number (string 0 is the table's title, which no field names); a value no string has is read as its number, and a
// number above 0 written there that is a string's id is an error:
//     unit "Citizen" { name_string_id = "unit_citizen" }
//     local k = unit "Citizen".name_string_id    the key of the unit's name
// A number control's string_table_begin and string_table_end hold its number, not a string (EEModHoldsStringID). A
// control's string_table_begin .. string_table_end, when the end is not the begin, is a run of the game's strings by
// their places (UIControlsTable::SetupStringArray): its ends are the game's strings, the end not before the begin. A
// mod's new string has no place among the game's, so it is no end of a run, and a run has no entry added to it.
//
// And the rest:
//     ee.text("tech_epoch_prehistoric", "Paleolithic")    the string of that key has that text from now on (a key
//                                                no string has: a new string, its id given here, logged by its key);
//                                                a mod gives its texts by key in its Strings\<language>.txt too
//                                                (EEModStrings.cpp). While the mod's scripts first run
//     ee.mod.id, ee.mod.name, ee.mod.version, ee.mod.folder
//     ee.log("text")                             a line in Mods\mods.log
//     ee.include("units/tank.lua")               runs another file of the mod's folder now, unless it has run (a file
//                                                runs once)
//     ee.mods.active("other.mod.id")             whether that mod runs and loads before this one
//     ee.game.kind                               the kind of the game being played: "random_map", "scenario" or
//                                                "campaign" (a saved game the kind it was saved as), the same on
//                                                every machine of the game; from a handler only
//     ee.editor_actions.paint_terrain            the number editor_action gives for that action of the scenario
//                                                editor (ee/EEModEvents.h, kModEditorActionNames)
//     ee.mod.use("AoC")                          a folder of the mod with content of its own (Data, Config) is used on
//                                                top of the mod's: what the mod has for another mod, or without it;
//                                                its Strings file is read then (its next lines name its new strings)
//     ee.setting("gold_per_kill")                the mod's own setting (its config.ini), as the player has it
//     ee.on("lobby_key_needed", function() end)  the function is called when the game announces that event
//                                                (ee/EEModEvents.h: the table of the events), with what it gives:
//     ee.on("unit_killed", function(unit, killer) end)    numbers, a unit as its id (nil for none)
//     ee.on("damage_dealt", function(unit, target, damage) return damage + 1 end)
//                                                a question's handler is given the answer so far and returns its
//                                                own, a number (returning nothing leaves it). ee.on is asked while
//                                                the mod's scripts first run; from a handler it is an error
//     ee.properties.unit { charge = 0 }          fields of the saved property store (ee/EEModProperties.h): what the
//     ee.properties.player { kills = 0 }         mod keeps on every unit, every player, the game, saved with the game
//     ee.properties.game { wave = 1 }            and in its sync checksum, each with its default, whose type is the
//                                                field's (a whole number, a number as 1.0, true / false). Declared
//                                                while the mod's scripts first run
//     ee.properties.unit[unit].charge = 3        a unit's value, by the id its handler is given; a player's by its
//     local w = ee.properties.game.wave          number; the game's. Read and written from a handler only
//     local p = ee.player(n)                     a player of the game, by its number as a handler is given it (nil
//                                                when there is none; ee/EEModPlayers.h). From a handler only:
//     p.civilization   p.premade                 its civilization's name as the game shows it; the premade
//                                                civilization it is, by its file name ("Great Britain" in every
//                                                language), nil for one the player made
//     p:researched(id)   p:tech_shown(id)        a technology of the player's: researched; shown (not hidden)
//     p:hide_tech(id)   p:show_tech(id)          the scenario editor's switch of a technology for the player: a hidden
//                                                one is never available, nor researched by the AI; with the editor's
//                                                cascade (hidden: what needs it too; shown: what it needs too)
//     p:convert_units(from, to)                  the player's units of one unit class made another, as an upgrade's
//                                                event does. hide_tech, show_tech and convert_units: a simulation
//                                                mod's simulation handlers alone
//     p.tags   p:has_tag("great_britain")        the tags of its civilization (ee/EEModCivilizations.h), as written;
//                                                a tag in any letter case, a space an underscore
//     p:add_tag(t)   p:give_trait(name)          a tag, a trait (ee.trait) the player has from now on, saved with
//     p:replace_unit(from, to)                   the game; a unit class made as another, as a trait replaces it.
//                                                A simulation mod's simulation handlers alone. give_trait: the mod's
//                                                own trait of that name, else the one another mod declared
//     p:texture_layer("skin", { color = "#8d5524" })   the player's own way of a texture layer (below), saved with the
//                                                game, in place of what its traits and the mods lay of that name: a
//                                                table as ee.texture_layer's, false for none, nil for the traits' again.
//                                                A simulation handler's, as add_tag
// A civilization's tags and traits, a simulation mod's, declared while its scripts first run:
//     ee.civilization("Great Britain"):tag("england")    a tag a premade civilization has (by its file's name, whose
//                                                tag it has too: great_britain)
//     ee.trait("British Infantry", { replace_unit = { "Grenadier", "British Infantry" }, tags = { "great_britain" } })
//                                                a trait: the units it replaces (the replaced one, the one in its
//                                                place; or a list of such pairs), the tags that give it, free and
//                                                unseen. A unit, here and in a player's methods: its name, unit
//                                                "Name", or its unit class's number. A civilization applied converts
//                                                the player's replaced units; a game begun from a file (a save, a
//                                                scenario, the editor's test) trains the replacing unit from then on
//                                                and leaves its units as they are
//     ee.trait("Asian Houses", { look_of = { "b  House", "x House - Asian", from = ee.epochs.middle },
//         tags = { "asian" } })                  a trait's looks (beside replace_unit, in a power too): the unit drawn
//                                                with the other's model wherever an age sets its model (the ages'
//                                                own events), in the ages named: from and to (each optional, the
//                                                chain's order, a mod's added ages in it), or ages = { ... }, any
//                                                ages, a list of one for one age; a list of such looks. The model,
//                                                drawn at the other's size, and the other's picture on its build
//                                                button and portrait (the button's place and hot key its own): the
//                                                unit keeps its name, stats and footprint; an armed building's shots
//                                                leave from the model's points.
//     ee.trait("Egyptian Barracks", { look_of = { "b  Barracks", graphic "Egyptian Barracks", from = ee.epochs.bronze,
//         to = ee.epochs.dark }, tags = { "ancient_egypt" } })   a look may be a graphic in place of a unit: just a
//                                                model (and its textures) for the unit in those ages, drawn at the
//                                                unit's own size, its button and portrait its own. The graphic is a
//                                                row of the graphics table, a mod's new one (graphic "Name" { based_on
//                                                = ..., file_name = ..., media_index = graphic:count() }: its
//                                                media_index is the place it takes, as the game finds a graphic by its
//                                                place) or the game's
//                                                An age reached sets its looks, also where its own event does not
//                                                re-skin the unit; a look that ends in such an age stays until an age
//                                                re-skins it. A trait given after its age came sets the look at once;
//                                                the first trait's look of a unit in an age is the one
//     ee.trait("Egyptian Skin", { texture_layers = { "skin", color = "#8d5524", units = { ... }, from = ...,
//         to = ... }, retexture = { "Inf02 - Spearman", "textures\\men_egypt", from = ee.epochs.bronze },
//         tags = { "ancient_egypt" } })      a trait's texture layers and retextures (a list of each, or one), drawing
//                                                only. A layer is a mask, Data\Layers\<name>\<texture>.png (a frame of
//                                                a texture of several: <texture>@1.png and on), its alpha (else its
//                                                grey) how much of each texel it covers, laid on every texture that
//                                                has one (units: only those units'), in the ages named (from, to,
//                                                ages, as a look's). mode: "recolor" (the default with a color: the
//                                                covered texels' mean made the colour, each texel's light and shade
//                                                kept), "multiply" (texel times colour), "paint" (the colour, or the
//                                                mask's own colour without one), "scale" (texel times colour / 128:
//                                                "#808080" as drawn, a little above it a little lighter), "tone" (the covered texels' mean made the colour,
//                                                lightness only: each texel takes the colour's hue, its light and shade
//                                                kept half way between as drawn and in proportion). A retexture: the unit drawn with
//                                                another texture (on the parts that have its graphic's texture), the
//                                                layers laid on it too. A unit's layer of a name is the first that
//                                                covers it (its units) of the player's traits', then of every
//                                                player's; its first retexture of a unit
//     ee.texture_layer("skin", { color = "#8d5524", units = { "Inf02 - Spearman" }, from = ee.epochs.bronze })
//     ee.retexture("Inf02 - Spearman", "textures\\men_egypt", { from = ee.epochs.bronze, to = ee.epochs.dark })
//                                                the same for every player whatever its civilization, after the
//                                                traits' (a trait's layer of the same name that covers a unit stands
//                                                first for it):
//                                                a cosmetic mod's too, while its scripts first run
//     ee.civilization_tag("great_britain"):replace_unit("Grenadier", "British Infantry")   the tag's own trait
//     ee.civilization_tag("asian"):look_of("b  House", "x House - Asian", { from = ee.epochs.middle })   likewise
//     ee.civilization_tag("ancient_egypt"):texture_layer("skin", { color = "#8d5524" })   likewise, and
//         :retexture(unit, texture, { from = ..., to = ... })
//     local c = ee.civ_builder.category("Elite Infantry")   a category of the Civilization Builder's, of powers a
//                                                civilization buys (the same category for the same name; a name
//                                                another mod's category has is refused: a file names it alone)
//     c:power("British Infantry", { cost = 4, replace_unit = { "Grenadier", "British Infantry" } })   a power of it:
//                                                a trait of the same name (replace_unit as ee.trait's), which a
//                                                civilization that bought it has; its cost in points
//     ee.add_civilization("Japan", { name = "japan", era = "civ_era_...", upgrades = { { "Infantry - Sword",
//         "civ_bonus_attack" }, ... }, computers = { from = ee.epochs.middle, to = ee.epochs.imperial } })
//                                                a premade civilization: its file's name (its pick's name, its tag),
//                                                its name's and its era's string keys, its upgrades by category name
//                                                and level string key (or file = "japan.civ": the mod's
//                                                Data\Civilizations\japan.civ), the epochs a computer picks it in
//                                                (none without); the game's or an earlier mod's of that file name is
//                                                the one, and the call adds nothing -> the civilization (ee.civilization)
//     ee.has_civilization("Japan")               whether a premade civilization of that file name is there now
//     ee.upgrade_line("AA10 - Stinger Soldier", "x13 Missile Trooper", { epoch = ee.epochs.digital,
//         cost = { food = 115, gold = 115 } })   a unit's line of upgrades, made as the game's own are (Musketeer to
//                                                Grenadier): an upgrade researched where the old unit is trained, in
//                                                that epoch, makes every old unit a new one, the old unit's technology
//                                                obsolete and the new one's available, in the old one's slot with its
//                                                hot key (its own technology shown, else one made from the old one's).
//                                                Its name: the string <the new unit's name key>_upgrade when a mod
//                                                gives it, else "Upgrade to <unit>". cost: food, wood, stone, gold,
//                                                iron; without, the cost of the upgrade into the old unit. An upgrade
//                                                out of the old unit there already, the game's or an earlier mod's, is
//                                                hidden, logged: the later line wins -> the upgrade's technology
//     ee.map_size("Enormous", { text = "map_size_enormous", width = 300, height = 300 })   a map size after the
//                                                game's six and the sizes of the mods before (ee/EEModMapSizes.h), in
//                                                every list of sizes: the set-up screen, the lobbies, the scenario
//                                                editor's; its sides 42 to 500 tiles, its shown name the string of
//                                                text (else the name). A simulation mod's
//     ee.camera_shape{field_of_view = 50, view_distance = 100, fog_start = 0.5}   the camera's shape
//                                                (ee/EEModCamera.h): its angle in degrees (the game's 30), how far it
//                                                sees at the normal zoom (the game's 35, grown by Max Zoom), where the
//                                                haze begins as a fraction of how far it sees (in the free camera
//                                                too); a field left out is the game's, and for each field the last
//                                                mod in load order that gave it wins
//     ee.store.get("Lobby", "CDKey")             what the mod keeps for this player in its Mods\<folder>.ini, by
//     ee.store.set("Lobby", "CDKey", text)       section and name (nil when there is none)             [this machine]
//     local s = ee.machine.serials()             this machine's hardware serial numbers as the system reports them:
//                                                s.disk, s.bios, s.board ("" when it has none)          [asks first]
//     ee.machine.new_id()                        a made-up id in a GUID's form, for a mod to keep       [this machine]
//     local c, why = ee.net.connect(host, port)  a TCP connection, or nil and why not (8 seconds at most; another
//                                                number of seconds as a third argument)                 [asks first]
//     c:send(bytes)   c:receive(count)   c:close()   true / the bytes, or nil and why not               [this machine]
//     local s = ee.sound.statistics()            the sound manager's counts (ee/EEModSound.h): s.channels,
//                                                s.in_use, and s.samples[id].asked, played, replaced, paused, dropped
//                                                for each sample asked to play                          [this machine]
//
// [asks first]: the first time a mod reads the machine's serial numbers or opens a connection, the player is asked
// once whether the mod may ([Permissions] Reason in its mod.ini says what for), and the answer is kept in the mod's
// Mods\<folder>.ini. After a No those calls answer nil and "not allowed". Each of them is [this machine] too.
//
// [this machine]: what is this machine's alone, and would make the players' games differ in a simulation handler:
// taken while the mod's scripts first run and from a handler that is not the simulation's (lobby_key_needed's, the
// presentation's), never from tech_cost's, can_afford's or can_convert's (the simulation asks them too); from any
// other handler an error.
//
// What changes the game's tables or its strings is taken only while the mod's scripts first run, and from a handler
// is an error: a block, a field or a list entry written, thing:remove(), ee.epochs.add, an epoch's after, before and
// remove, ee.text, ee.upgrade_line, ee.map_size, ee.camera_shape, ee.include, ee.mod.use (and ee.on, ee.properties'
// declaration, as above). What a handler may call is in ee/EEModEvents.h.
//
// A script gets Lua's base, string, table, math and utf8 libraries, without what reaches the machine or is not the
// same on every machine: no io, os, package or debug, no dofile / loadfile / load, no math.random. A global that
// nothing has set is an error when it is read, one that names it: epoch = space (for ee.epochs.space) stops the script
// where a nil would drop out of its block without a word. Once the mod's scripts have run, its globals stay as they
// left them: a global written from a handler is an error that names the saved property store, where what a handler
// keeps goes (ee/EEModEvents.h). (They are then kept in a table behind the globals: pairs(_G) sees none.)
#include <float.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "platform/PlatFile.h"
#include "platform/PlatMessage.h"
#include "platform/PlatPath.h"
#include "platform/PlatSocket.h"
#include "platform/PlatString.h"
#include "platform/PlatThread.h"

#include "ee/EEModCivilizations.h"
#include "lle/GETextureLayers.h"
#include "ee/EEModEvents.h"
#include "ee/EEModManager.h"
#include "ee/EEModCamera.h"
#include "ee/EEModMapSizes.h"
#include "ee/EEModPlayers.h"
#include "ee/EEModProperties.h"
#include "ee/EEModSound.h"
#include "ee/EEModUI.h"
#include "ee/EEResourceType.h"
#include "ee/EEModCommands.h"
#include "ee/EEUnitRoles.h"

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

#include "EEModDatabase.h"

// (the tech tree's: ee/EETechTreeTechID.h, which this unit does not take the engine's headers for)
std::string EEEpochNameFromLabel(const char* inLabel);
#include "EEModTable.h"

static const char* const kMainScript = "main.lua";
static const char* const kKindType = "ee.kind";
// The kinds' blocks kept in the registry under this and the kind's word (ee.ui makes rows with them)
static const char* const kKindRegistry = "ee.kind.";
static const char* const kUnmadeType = "ee.unmade";
static const char* const kConnectionType = "ee.connection";
static const char* const kRowType = "ee.row";
static const char* const kListType = "ee.list";
static const char* const kPropertiesType = "ee.properties";
static const char* const kPropertyOwnerType = "ee.property_owner";
static const char* const kPlayerType = "ee.player";
static const char* const kCivilizationType = "ee.civilization";
static const char* const kCivilizationTagType = "ee.civilization_tag";
static const char* const kCivBuilderCategoryType = "ee.civ_builder.category";

// The kinds of thing a script names, one for each of the game's tables but the civ powers' (the header): the kind's
// word (a global of the script) and its table's file stem. A kind's table is read when a script first names a thing
// of it.
static const struct {
    const char* mWord;
    const char* mTable;
} kKinds[] = {
    {"unit", "dbobjects"},
    {"technology", "dbtechtree"},
    {"button", "dbbuttons"},
    {"graphic", "dbgraphics"},
    {"sound", "dbsounds"},
    {"calamity", "dbcalamity"},
    {"unit_set", "dbunitset"},
    {"control", "dbuicontrols"},
    {"world_value", "dbworld"},
    {"effect", "dbeffects"},
    {"event", "dbevents"},
    {"graphic_effect", "dbgfxeffects"},
    {"family", "dbfamily"},
    {"terrain", "dbterrain"},
    {"terrain_type", "dbterraintype"},
    {"background", "dbuiback"},
    {"player_color", "dbcolortable"},
    {"premade_civ", "dbpremadecivs"},
    {"upgrade", "dbupgrade"},
    {"ambient_sound", "dbambientsounds"},
    {"area_effect", "dbareaeffect"},
    {"hotkey", "dbuihotkey"},
    {"ai_behavior", "dbcpbehavior"},
    {"civ_attribute", "dbcivilization"},
    {"animal", "dbanimals"},
    {"form", "dbuiforms"},
    {"control_event", "dbuicontrolevents"},
    {"form_event", "dbuiformevents"},
    {"ai_targeting", "dbaiunittargeting"},
    {"cliff_terrain", "dbcliffterrain"},
    {"game_variant", "dbgamevariant"},
    {"music", "dbmusic"},
    {"starting_resources", "dbstartingresources"},
    {"to_hit", "dbweapontohit"},
    {"unit_behavior", "dbunitbehavior"},
    {"font", "dbuifonts"},
};

// A kind, as a script holds it (the global unit): its place in kKinds
struct EEModScriptKind {
    unsigned long mKind;
};

// A thing a script named that its table does not have (unit "Space Fighter"): a block that says based_on makes it.
// Its name is the handle's user value.
struct EEModScriptUnmade {
    unsigned long mKind;
};

struct EEModScriptRow {
    EEModTable* mTable;
    unsigned long mSerial;
};

struct EEModScriptList {
    EEModTable* mTable;
    unsigned long mSerial;
    char mField[64];
};

// The mod whose script is running (one script at a time): its first run, or a handler of it the game calls
static const EEMod* sRunningMod;
// The mod whose scripts are having their first run (EEModRunScripts), NULL from when they have run: ee.on is asked
// only then
static const EEMod* sStartingMod;
// The event whose handler runs (EEModCallScript), NULL in a first run
static const char* sRunningEvent;
// One script runs at a time: the simulation's handlers are called on the physics thread, the drawing's and the
// interface's on theirs, and a mod's script state is one (made with the first script state, as the mods start)
static PlatMutex* sScriptLock;

// Whether the running script is its mod's first run (EEModRunScripts), not a handler the game calls later
static bool EEModScriptIsFirstRun()
{
    return sStartingMod != NULL && sRunningMod == sStartingMod;
}

// What changes the game's tables or its strings (inWhat): a Lua error from a handler. By then a table written has no
// effect on the game, and a new string of ee.text would take its id on one machine's schedule while the interface
// reads the texts
static void EEModCheckFirstRun(lua_State* inState, const char* inWhat)
{
    if (!EEModScriptIsFirstRun())
        luaL_error(inState, "%s from the handler of %s: only while the mod's scripts first run", inWhat,
                   sRunningEvent != NULL ? sRunningEvent : "an event");
}

// What reads or writes this machine's own (inWhat: the mod's own file, the machine's serial numbers, the network): a
// Lua error from a handler of the simulation, whose players would then differ. Taken while the mod's scripts first
// run and from a handler that is not the simulation's (lobby_key_needed's, the presentation's: EEModIsOutsideSimulation),
// but never from tech_cost's, can_afford's or can_convert's: the simulation asks them too, and takes their answers
static void EEModCheckThisMachine(lua_State* inState, const char* inWhat)
{
    if (EEModScriptIsFirstRun())
        return;
    if (EEModIsOutsideSimulation() && (sRunningEvent == NULL || !EEModIsAskedBySimulationToo(sRunningEvent)))
        return;
    luaL_error(inState, "%s from the handler of %s: this machine's own, so only while the mod's scripts first run or "
               "from a handler that is not the simulation's (lobby_key_needed)", inWhat,
               sRunningEvent != NULL ? sRunningEvent : "an event");
}

const EEMod* EEModScriptRunningMod()
{
    return sRunningMod;
}

// A handler's run (EEModCallScript): the script lock held, the running mod and event its own, while it is in scope;
// both as they were after it, whatever way it is left
struct EEModScriptRun {
    EEModScriptRun(const EEMod* inMod, const char* inEvent)
    {
        PlatMutexLock(sScriptLock);
        this->mOuterMod = sRunningMod;
        this->mOuterEvent = sRunningEvent;
        sRunningMod = inMod;
        sRunningEvent = inEvent;
    }
    ~EEModScriptRun()
    {
        sRunningMod = this->mOuterMod;
        sRunningEvent = this->mOuterEvent;
        PlatMutexUnlock(sScriptLock);
    }

    const EEMod* mOuterMod;
    const char* mOuterEvent;
};
// The rows of dbobjects a script set the roles of (their serials), each with its unit type, whose roles they are: such
// a row's mUnitType is not written again, nor does another row take that unit type by a write
// (EEModCheckUnitTypeWrite). Forgotten when the scripts run again, with the roles.
static std::map<unsigned long, long> sRoleRows;
// The running mods' script states, by mod id: kept while the game runs (what a script set up stays with its mod)
static std::map<std::string, lua_State*> sStates;
// The files of the running mod that have run, as EEModScriptName writes them: a file runs once
static std::set<std::string> sRunFiles;

// A file's name inside its mod's folder in one spelling: '/' between folders, lower case
static std::string EEModScriptName(const std::string& inName)
{
    std::string theName = inName;
    for (size_t i = 0; i < theName.size(); i++) {
        if (theName[i] == '\\')
            theName[i] = '/';
        else if (theName[i] >= 'A' && theName[i] <= 'Z')
            theName[i] += 'a' - 'A';
    }
    return theName;
}

// A name a script gave for something of its own mod's folder: no way out of the folder
static bool EEModScriptNameIsInside(const std::string& inName)
{
    return !inName.empty() && inName.find("..") == std::string::npos && inName.find(':') == std::string::npos &&
           inName[0] != '\\' && inName[0] != '/';
}

static void EEModPushRow(lua_State* inState, EEModTable* inTable, long inRow)
{
    EEModScriptRow* theRow = (EEModScriptRow*)lua_newuserdatauv(inState, sizeof(EEModScriptRow), 0);
    theRow->mTable = inTable;
    theRow->mSerial = inTable->GetRowSerial(inRow);
    luaL_setmetatable(inState, kRowType);
}

// The row a script's handle stands for -> its index now; a Lua error when the row was taken out since
static long EEModCheckRow(lua_State* inState, EEModTable* inTable, unsigned long inSerial)
{
    long theRow = inTable->FindRowBySerial(inSerial);
    if (theRow < 0)
        luaL_error(inState, "%s: this row was removed", inTable->GetName().c_str());
    return theRow;
}

// A row named by a script's argument: a row handle of this table, or a name -> its index, -1 when there is none
static long EEModArgumentRow(lua_State* inState, int inArgument, EEModTable* inTable)
{
    if (lua_type(inState, inArgument) == LUA_TUSERDATA) {
        EEModScriptRow* theRow = (EEModScriptRow*)luaL_checkudata(inState, inArgument, kRowType);
        if (theRow->mTable != inTable)
            luaL_error(inState, "a row of %s where one of %s belongs", theRow->mTable->GetName().c_str(),
                       inTable->GetName().c_str());
        return EEModCheckRow(inState, inTable, theRow->mSerial);
    }
    return inTable->FindRow(luaL_checkstring(inState, inArgument));
}

static void EEModPushValue(lua_State* inState, const EEModValue& inValue)
{
    if (inValue.mIsText)
        lua_pushlstring(inState, inValue.mText.data(), inValue.mText.size());
    else if (inValue.mNumber == (double)(lua_Integer)inValue.mNumber)
        lua_pushinteger(inState, (lua_Integer)inValue.mNumber);
    else
        lua_pushnumber(inState, inValue.mNumber);
}

// A script's value for the field inName of the thing inTitle -> a Lua error when it is none of a number, true / false
// or a text
static EEModValue EEModToValue(lua_State* inState, int inArgument, const char* inTitle, const char* inName)
{
    switch (lua_type(inState, inArgument)) {
    case LUA_TNUMBER:
        return EEModValue((double)lua_tonumber(inState, inArgument));
    case LUA_TBOOLEAN:
        return EEModValue(lua_toboolean(inState, inArgument) ? 1.0 : 0.0);
    case LUA_TSTRING: {
        size_t theLength;
        const char* theText = lua_tolstring(inState, inArgument, &theLength);
        return EEModValue(std::string(theText, theLength));
    }
    default:
        luaL_error(inState, "%s: %s is a number, true / false or a text, not a %s", inTitle, inName,
                   luaL_typename(inState, inArgument));
        return EEModValue();
    }
}

// ---- things by kind and name

static bool EEModIsTechTree(const EEModTable* inTable);
static bool EEModIsEpochRow(EEModTable* inTable, long inRow);
static long EEModEpochRowOf(lua_State* inState, EEModTable* inTable, long inID);

// The kind of a table's things -> its word (the table's file stem for a table no kind is of)
static const char* EEModKindWord(const EEModTable* inTable)
{
    for (unsigned long i = 0; i < sizeof(kKinds) / sizeof(kKinds[0]); i++) {
        if (PlatStrICmp(kKinds[i].mTable, inTable->GetName().c_str()) == 0)
            return kKinds[i].mWord;
    }
    return inTable->GetName().c_str();
}

// A thing as a message names it: unit "Battleship"
static std::string EEModThingTitle(EEModTable* inTable, long inRow)
{
    return std::string(EEModKindWord(inTable)) + " \"" + inTable->GetRowName(inRow) + "\"";
}

// Whether a script's name for a value of the row (-1: a row a block makes) is one the loader keeps itself, standing for
// fields of the record that a script does not reach one by one: a technology's epoch, obsolete and prerequisites, an
// epoch's title and place, a unit's epoch; and a unit's roles, which are not in the record
static bool EEModIsOwnValue(EEModTable* inTable, long inRow, const char* inName)
{
    if (EEModIsTechTree(inTable)) {
        if (inRow >= 0 && EEModIsEpochRow(inTable, inRow))
            return strcmp(inName, "title") == 0 || strcmp(inName, "next") == 0 || strcmp(inName, "after") == 0 ||
                   strcmp(inName, "before") == 0 || strcmp(inName, "remove") == 0 || strcmp(inName, "prerequisites") == 0;
        return strcmp(inName, "prerequisites") == 0 || strcmp(inName, "epoch") == 0 || strcmp(inName, "obsolete") == 0;
    }
    return PlatStrICmp(inTable->GetName().c_str(), "dbobjects") == 0
           && (strcmp(inName, "epoch") == 0 || strcmp(inName, "roles") == 0);
}

// The control types whose mStringTableBegin is the number the control shows, not a string's id (lle/UIControlsTable.h:
// kDbControlNumberMultiLineEditBox, kDbControlNumberEditBox, kDbControlNumberTextLabel,
// kDbControlNumberMultiLineTextLabel, and the help labels kDbControlHelpTextLabel and kDbControlMultiLineHelpTextLabel,
// which UIControlsTable::CreateTextLabel gives the number too)
static const long kNumberControlTypes[] = {5, 6, 0x14, 0x15, 0x18, 0x19};
static const char kStringTableBegin[] = "mStringTableBegin";
static const char kStringTableEnd[] = "mStringTableEnd";

// The row's one-value field inField (the layout's name) as a number -> 0 when it has none
static long EEModRowNumber(EEModTable* inTable, long inRow, const char* inField)
{
    EEModValue theValue;
    std::string theError;
    return inTable->Get(inRow, inField, 0, theValue, theError) ? (long)theValue.mNumber : 0;
}

// Whether the field inField of the row inRow (a field of the record, by the layout's name) holds a string's id, which
// a script writes and reads as the string's key: EEModTable::HoldsStringID, but for a number control's
// mStringTableBegin and mStringTableEnd, which hold its number (tools/mod_kinds.py check says so)
static bool EEModHoldsStringID(EEModTable* inTable, long inRow, const char* inField)
{
    if (!EEModTable::HoldsStringID(inField))
        return false;
    if (PlatStrICmp(inTable->GetName().c_str(), "dbuicontrols") != 0
        || (strcmp(inField, kStringTableBegin) != 0 && strcmp(inField, kStringTableEnd) != 0))
        return true;
    const long theType = EEModRowNumber(inTable, inRow, "mControlType");
    for (unsigned long i = 0; i < sizeof(kNumberControlTypes) / sizeof(kNumberControlTypes[0]); i++) {
        if (theType == kNumberControlTypes[i])
            return false;
    }
    return true;
}

// A control's mStringTableBegin or mStringTableEnd (inField, the script's name inName) about to be the string inID: a
// run of strings (an end above 0 that is not the begin) goes by the strings' places, UIControlsTable::SetupStringArray
// reading every id from the begin to the end, so its ends are the game's strings and the end is not before the begin.
// The begin is checked where the row is a run, the end where it makes one (a block sets the begin first: its fields
// go in the order of their names)
static void EEModCheckStringRun(lua_State* inState, EEModTable* inTable, long inRow, const char* inField,
                                const char* inName, long inID, const char* inTitle)
{
    const long theBegin = EEModRowNumber(inTable, inRow, kStringTableBegin);
    const long theEnd = EEModRowNumber(inTable, inRow, kStringTableEnd);
    const bool theIsBegin = strcmp(inField, kStringTableBegin) == 0;
    if (theIsBegin ? (theEnd <= 0 || theEnd == theBegin) : (inID <= 0 || inID == theBegin))
        return;   // (no run)
    if (EEModIsNewString(inID) || (!theIsBegin && EEModIsNewString(theBegin)))
        luaL_error(inState, "%s: %s: the control's strings string_table_begin .. string_table_end go by their places "
                   "among the game's, and a mod's new string has none: a run's ends are the game's strings",
                   inTitle, inName);
    if (!theIsBegin && inID < theBegin)
        luaL_error(inState, "%s: %s: the control's strings string_table_begin .. string_table_end end before they "
                   "begin", inTitle, inName);
}

// A field of several values given as a Lua list (the argument inArgument). The table's trailing list (a technology's
// parents, an event's effects) is given whole: the list is that. A field of a fixed number of values: each entry sets
// the value of its place and the others keep theirs ({ 7, 8 }: the first two; { [5] = 3 }: the fifth). Either way the
// field is changed whole or not at all.
static int EEModSetValues(lua_State* inState, EEModTable* inTable, long inRow, const char* inField, const char* inName,
                          int inArgument, const char* inTitle)
{
    const long theCount = inTable->GetFieldCount(inRow, inField);
    lua_Integer theEntries = 0;
    lua_pushnil(inState);
    while (lua_next(inState, inArgument) != 0) {
        theEntries++;
        lua_pop(inState, 1);
    }
    std::string theError;
    if (inTable->IsListField(inField)) {
        const lua_Integer theLength = (lua_Integer)lua_rawlen(inState, inArgument);
        if (theLength != theEntries)
            return luaL_error(inState, "%s: %s is a list given whole: { first, second, ... }", inTitle, inName);
        std::vector<double> theValues;
        for (lua_Integer i = 1; i <= theLength; i++) {
            lua_rawgeti(inState, inArgument, i);
            if (lua_type(inState, -1) != LUA_TNUMBER)
                return luaL_error(inState, "%s: %s is a list of numbers, not of a %s", inTitle, inName,
                                  luaL_typename(inState, -1));
            theValues.push_back((double)lua_tonumber(inState, -1));
            lua_pop(inState, 1);
        }
        if (!inTable->SetList(inRow, inField, theValues, theError))
            return luaL_error(inState, "%s: %s", inTitle, theError.c_str());
        return 0;
    }
    if (theCount == 1)
        return luaL_error(inState, "%s: %s is one value, not a list", inTitle, inName);
    // the values given, each at its place (all read before one is set), and the field's values before
    std::vector<long> thePlaces;
    std::vector<EEModValue> theValues, theOld;
    for (lua_Integer i = 1; i <= theCount; i++) {
        if (lua_rawgeti(inState, inArgument, i) != LUA_TNIL) {
            thePlaces.push_back((long)i - 1);
            theValues.push_back(EEModToValue(inState, lua_gettop(inState), inTitle, inName));
        }
        lua_pop(inState, 1);
    }
    if ((lua_Integer)thePlaces.size() != theEntries)
        return luaL_error(inState, "%s: %s holds %d values: a list of them has entries at the places 1 to %d", inTitle,
                          inName, (int)theCount, (int)theCount);
    for (size_t i = 0; i < thePlaces.size(); i++) {
        EEModValue theValue;
        inTable->Get(inRow, inField, thePlaces[i], theValue, theError);
        theOld.push_back(theValue);
    }
    for (size_t i = 0; i < thePlaces.size(); i++) {
        if (!inTable->Set(inRow, inField, thePlaces[i], theValues[i], theError)) {
            std::string theUnused;
            for (size_t k = 0; k < i; k++)
                inTable->Set(inRow, inField, thePlaces[k], theOld[k], theUnused);
            return luaL_error(inState, "%s: %s", inTitle, theError.c_str());
        }
    }
    return 0;
}

// thing:remove(): the row taken out of its table (in a table whose rows are found by their place it becomes an empty
// row: EEModTable::RemoveRow)
static int EEModScript_RowRemove(lua_State* inState)
{
    EEModScriptRow* theRow = (EEModScriptRow*)luaL_checkudata(inState, 1, kRowType);
    EEModCheckFirstRun(inState, "thing:remove()");
    theRow->mTable->RemoveRow(EEModCheckRow(inState, theRow->mTable, theRow->mSerial));
    return 0;
}

// ---- a row

static int EEModScript_RowName(lua_State* inState)
{
    EEModScriptRow* theRow = (EEModScriptRow*)luaL_checkudata(inState, 1, kRowType);
    long theIndex = EEModCheckRow(inState, theRow->mTable, theRow->mSerial);
    if (strcmp(theRow->mTable->GetName().c_str(), "dbtechtree") == 0 && theRow->mTable->FindGroupHead(theIndex) == theIndex)
        lua_pushstring(inState, EEEpochNameFromLabel(theRow->mTable->GetRowName(theIndex).c_str()).c_str());   // (an epoch: its internal name)
    else
        lua_pushstring(inState, theRow->mTable->GetRowName(theIndex).c_str());
    return 1;
}

static int EEModScript_RowIndex(lua_State* inState)
{
    EEModScriptRow* theRow = (EEModScriptRow*)luaL_checkudata(inState, 1, kRowType);
    lua_pushinteger(inState, EEModCheckRow(inState, theRow->mTable, theRow->mSerial));
    return 1;
}

// A tech tree row's `prerequisites`: the techs it needs, one list of any length (the db file's record has four fields
// for them, the game a list: EETechTreeNode::Load). Read: a copy, the ids in order. Written: a list of ids or of rows'
// names; it stands for the record's four fields, which are emptied.
static const char kPrerequisites[] = "prerequisites";
static const char* const kPrerequisiteFields[] = {"mPrerequisite1", "mPrerequisite2", "mPrerequisite3", "mPrerequisite4"};

static bool EEModIsTechTree(const EEModTable* inTable)
{
    return strcmp(inTable->GetName().c_str(), "dbtechtree") == 0;
}

static bool EEModIsPrerequisiteField(const char* inField)
{
    for (unsigned long i = 0; i < sizeof(kPrerequisiteFields) / sizeof(kPrerequisiteFields[0]); i++) {
        if (strcmp(inField, kPrerequisiteFields[i]) == 0)
            return true;
    }
    return false;
}

static int EEModPushPrerequisites(lua_State* inState, EEModTable* inTable, long inRow)
{
    std::vector<long> theList;
    if (inTable->HasOwnList(inRow)) {
        theList = inTable->GetOwnList(inRow);
    } else {
        for (unsigned long i = 0; i < sizeof(kPrerequisiteFields) / sizeof(kPrerequisiteFields[0]); i++) {
            EEModValue theValue;
            std::string theError;
            if (inTable->Get(inRow, kPrerequisiteFields[i], 0, theValue, theError) && theValue.mNumber != 0.0)
                theList.push_back((long)theValue.mNumber);
        }
    }
    lua_createtable(inState, (int)theList.size(), 0);
    for (unsigned long i = 0; i < theList.size(); i++) {
        lua_pushinteger(inState, theList[i]);
        lua_rawseti(inState, -2, (lua_Integer)i + 1);
    }
    return 1;
}

static int EEModSetPrerequisites(lua_State* inState, EEModTable* inTable, long inRow, int inArgument,
                                 const char* inTitle)
{
    if (!lua_istable(inState, inArgument))
        return luaL_error(inState, "%s: %s is a list, { 3080, \"Bronze\" }", inTitle, kPrerequisites);
    std::vector<long> theList;
    lua_Integer theCount = (lua_Integer)lua_rawlen(inState, inArgument);
    for (lua_Integer i = 1; i <= theCount; i++) {
        lua_rawgeti(inState, inArgument, i);
        if (lua_type(inState, -1) == LUA_TSTRING) {
            long theOther = inTable->FindRow(lua_tostring(inState, -1));
            EEModValue theID;
            std::string theError;
            if (theOther < 0 || !inTable->Get(theOther, "mID", 0, theID, theError))
                return luaL_error(inState, "%s: there is no technology \"%s\" to be a prerequisite", inTitle,
                                  lua_tostring(inState, -1));
            theList.push_back((long)theID.mNumber);
        } else if (lua_isinteger(inState, -1) && lua_tointeger(inState, -1) != 0) {
            theList.push_back((long)lua_tointeger(inState, -1));
        } else {
            return luaL_error(inState, "%s: a prerequisite is a technology's id or its name", inTitle);
        }
        lua_pop(inState, 1);
    }
    const unsigned long theFieldCount = sizeof(kPrerequisiteFields) / sizeof(kPrerequisiteFields[0]);
    // an epoch's own row: its record's fields, which the game reads (EETechTreeEpoch::Load), never a list
    const bool theIsEpoch = EEModIsEpochRow(inTable, inRow);
    // a tech's list holds techs: the game takes an epoch there for the tech's own epoch
    // (EETechTreeNode::SetPrerequisite), so the entry would never be met and the tech never available
    for (unsigned long i = 0; i < theList.size() && !theIsEpoch; i++) {
        if (EEModEpochRowOf(inState, inTable, theList[i]) >= 0)
            return luaL_error(inState, "%s: %d is an epoch, which is no prerequisite: a tech is available from its "
                              "own epoch on (epoch = ee.epochs.bronze)", inTitle, (int)theList[i]);
    }
    if (theIsEpoch && theList.size() > theFieldCount)
        return luaL_error(inState, "%s: an epoch has %d prerequisites at most", inTitle, (int)theFieldCount);
    std::string theError;
    for (unsigned long i = 0; i < theFieldCount; i++) {
        const double theValue = theIsEpoch && i < theList.size() ? (double)theList[i] : 0.0;
        if (!inTable->Set(inRow, kPrerequisiteFields[i], 0, EEModValue(theValue), theError))
            return luaL_error(inState, "%s: %s", inTitle, theError.c_str());
    }
    if (!theIsEpoch)
        inTable->SetOwnList(inRow, theList);
    return 0;
}

// ---- epochs
//
// A script holds an epoch itself: its row in the tech tree's table (ee.epochs.bronze, or what ee.epochs.add gave).
// An epoch has an internal name (EEEpochNameFromLabel: its row's label by one rule), which never changes and is what
// ee.epochs finds it by, and a title, the name shown on screen. The numbers the game keeps for the epochs are its
// own: a script never reads or writes one.
static EEModTable* EEModTechTree(lua_State* inState)
{
    std::string theError;
    EEModTable* theTable = gModDatabase.GetTable("dbtechtree", theError);
    if (theTable == NULL)
        luaL_error(inState, "%s", theError.c_str());
    return theTable;
}

// Whether the row is an epoch's own row: the head of its group
static bool EEModIsEpochRow(EEModTable* inTable, long inRow)
{
    return inTable->FindGroupHead(inRow) == inRow;
}

static long EEModEpochField(lua_State* inState, EEModTable* inTable, long inRow, const char* inField)
{
    EEModValue theValue;
    std::string theError;
    if (!inTable->Get(inRow, inField, 0, theValue, theError))
        return luaL_error(inState, "%s: %s", EEModThingTitle(inTable, inRow).c_str(), theError.c_str());
    return (long)theValue.mNumber;
}

static void EEModSetEpochField(lua_State* inState, EEModTable* inTable, long inRow, const char* inField, long inValue)
{
    std::string theError;
    if (!inTable->Set(inRow, inField, 0, EEModValue((double)inValue), theError))
        luaL_error(inState, "%s: %s", EEModThingTitle(inTable, inRow).c_str(), theError.c_str());
}

static std::string EEModEpochInternalName(EEModTable* inTable, long inHead)
{
    return EEEpochNameFromLabel(inTable->GetRowName(inHead).c_str());
}

// The epoch's row for the number the table's fields keep for it -> -1 when it is no epoch's
static long EEModEpochRowOf(lua_State* inState, EEModTable* inTable, long inID)
{
    for (long i = 0; i < inTable->GetRowCount(); i++) {
        if (EEModIsEpochRow(inTable, i) && EEModEpochField(inState, inTable, i, "mID") == inID)
            return i;
    }
    return -1;
}

// The epoch a script hands over -> its row, -1 when the argument is none. Only an epoch itself is one: not a number,
// not a name to look up.
static const char* const kEpochGiven = "an epoch is given as itself, as ee.epochs.bronze";

static long EEModTestEpoch(lua_State* inState, int inArgument)
{
    EEModScriptRow* theRow = (EEModScriptRow*)luaL_testudata(inState, inArgument, kRowType);
    if (theRow != NULL && EEModIsTechTree(theRow->mTable)) {
        long theIndex = EEModCheckRow(inState, theRow->mTable, theRow->mSerial);
        if (EEModIsEpochRow(theRow->mTable, theIndex))
            return theIndex;
    }
    return -1;
}

static long EEModCheckEpoch(lua_State* inState, int inArgument)
{
    long theHead = EEModTestEpoch(inState, inArgument);
    if (theHead < 0)
        return luaL_error(inState, "%s", kEpochGiven);
    return theHead;
}

// The same for the field inName of the thing inTitle
static long EEModCheckFieldEpoch(lua_State* inState, int inArgument, const char* inTitle, const char* inName)
{
    long theHead = EEModTestEpoch(inState, inArgument);
    if (theHead < 0)
        return luaL_error(inState, "%s: %s: %s", inTitle, inName, kEpochGiven);
    return theHead;
}

// A field that keeps an epoch's number, for a script: the epoch itself, or nil when the number is no epoch's
static int EEModPushEpochOf(lua_State* inState, long inID)
{
    EEModTable* theTable = EEModTechTree(inState);
    long theHead = EEModEpochRowOf(inState, theTable, inID);
    if (theHead < 0)
        lua_pushnil(inState);
    else
        EEModPushRow(inState, theTable, theHead);
    return 1;
}

// A tech tree row's `epoch`: the epoch the tech belongs to, or nil: the tech has no epoch, so no epoch makes it
// available outright or researches it, nor the techs that need it (RTSTechTreeNodeData). The game: the epoch a tech
// is listed under; the db file's record: an epoch field the original never reads for a tech (it went by the id) and,
// in Art of Conquest, two fields that are both off for the techs without an epoch. `epoch` stands for the three,
// which a script does not read or write. Written: an epoch moves the row under it; nil gives the tech none.
static const char kEpoch[] = "epoch";
static const char* const kEpochFields[] = {"mEpoch", "mAvailableWithEpoch", "mResearchedWithEpoch"};

static bool EEModIsEpochField(const char* inField)
{
    for (unsigned long i = 0; i < sizeof(kEpochFields) / sizeof(kEpochFields[0]); i++) {
        if (PlatStrICmp(kEpochFields[i], inField) == 0)
            return true;
    }
    return false;
}

static int EEModPushEpoch(lua_State* inState, EEModTable* inTable, long inRow)
{
    EEModValue theValue;
    std::string theError;
    bool theHasNoEpoch = false;
    if (inTable->HasOwnMark(inRow)) {
        theHasNoEpoch = inTable->GetOwnMark(inRow);
    } else if (inTable->GetFieldCount(inRow, kEpochFields[2]) == 1) {
        theHasNoEpoch = inTable->Get(inRow, kEpochFields[2], 0, theValue, theError) && theValue.mNumber == 0;
        if (inTable->HasOwnList(inRow)) {
            theHasNoEpoch = theHasNoEpoch && inTable->GetOwnList(inRow).empty();
        } else {
            for (unsigned long i = 0; i < sizeof(kPrerequisiteFields) / sizeof(kPrerequisiteFields[0]) && theHasNoEpoch; i++)
                theHasNoEpoch = inTable->Get(inRow, kPrerequisiteFields[i], 0, theValue, theError) && theValue.mNumber == 0;
        }
    }
    if (theHasNoEpoch)
        lua_pushnil(inState);
    else
        EEModPushRow(inState, inTable, inTable->FindGroupHead(inRow));
    return 1;
}

static int EEModSetEpoch(lua_State* inState, EEModTable* inTable, long inRow, int inArgument, const char* inTitle)
{
    if (lua_isnil(inState, inArgument)) {
        inTable->SetOwnMark(inRow, true);
        return 0;
    }
    long theHead = EEModCheckFieldEpoch(inState, inArgument, inTitle, kEpoch);
    long theAt = inRow;
    if (inTable->FindGroupHead(inRow) != theHead)
        theAt = inTable->MoveToGroup(inRow, theHead);
    inTable->SetOwnMark(theAt, false);
    return 0;
}

// The epoch whose next is the epoch of that number -> its row, -1 when none names it (the chain's first, or an
// epoch out of the chain, whose next is itself)
static long EEModFindEpochBefore(lua_State* inState, EEModTable* inTable, long inID)
{
    for (long i = 0; i < inTable->GetRowCount(); i++) {
        if (EEModIsEpochRow(inTable, i) && EEModEpochField(inState, inTable, i, "mNextEpoch") == inID
            && EEModEpochField(inState, inTable, i, "mID") != inID)
            return i;
    }
    return -1;
}

static long EEModFirstEpoch(lua_State* inState, EEModTable* inTable)
{
    return gModDatabase.mFirstEpoch >= 0 ? gModDatabase.mFirstEpoch : EEModEpochField(inState, inTable, 0, "mID");
}

// A new epoch is about to take the number past the last epoch's, inNever, which no epoch had: what held it as never
// holds the next number from now on (a tech or an epoch's own row that is never obsolete, the chain's last epoch,
// which leads to no epoch), so that it still names no epoch. A unit's epoch is not among them: its record counts
// from 1, and none is 0. An empty row of the tech tree (id 0, no epoch's own) stays the table's empty row: the game
// takes no row whose id is an epoch's or below for a tech (EETechTreeEpoch::GetNodeIDs), so its obsolete epoch is
// never read.
static void EEModMoveNever(lua_State* inState, EEModTable* inTable, long inNever)
{
    for (long i = 0; i < inTable->GetRowCount(); i++) {
        if (!EEModIsEpochRow(inTable, i) && EEModEpochField(inState, inTable, i, "mID") == 0)
            continue;
        if (EEModEpochField(inState, inTable, i, "mObsoleteEpoch") == inNever)
            EEModSetEpochField(inState, inTable, i, "mObsoleteEpoch", inNever + 1);
        if (EEModIsEpochRow(inTable, i) && EEModEpochField(inState, inTable, i, "mNextEpoch") == inNever)
            EEModSetEpochField(inState, inTable, i, "mNextEpoch", inNever + 1);
    }
}

// The epoch is taken out of the chain: what led to it leads to what it led to; its own next is itself
static void EEModUnlinkEpoch(lua_State* inState, EEModTable* inTable, unsigned long inSerial)
{
    long theRow = inTable->FindRowBySerial(inSerial);
    long theID = EEModEpochField(inState, inTable, theRow, "mID");
    long theNext = EEModEpochField(inState, inTable, theRow, "mNextEpoch");
    if (theNext == theID)
        return;
    long theBefore = EEModFindEpochBefore(inState, inTable, theID);
    if (theBefore >= 0)
        EEModSetEpochField(inState, inTable, theBefore, "mNextEpoch", theNext);
    if (EEModFirstEpoch(inState, inTable) == theID) {
        if (EEModEpochRowOf(inState, inTable, theNext) < 0)
            luaL_error(inState, "the chain's only epoch stays in it");
        gModDatabase.mFirstEpoch = theNext;
    }
    EEModSetEpochField(inState, inTable, theRow, "mNextEpoch", theID);
}

// epoch:after(other) / epoch:before(other): the epoch is put in the chain there (taken out of where it was)
static int EEModPlaceEpoch(lua_State* inState, bool inIsAfter)
{
    EEModCheckFirstRun(inState, inIsAfter ? "epoch:after()" : "epoch:before()");
    EEModTable* theTable = EEModTechTree(inState);
    unsigned long theSelf = theTable->GetRowSerial(EEModCheckEpoch(inState, 1));
    unsigned long theOther = theTable->GetRowSerial(EEModCheckEpoch(inState, 2));
    if (theSelf == theOther)
        return luaL_error(inState, "an epoch is not put after or before itself");
    EEModUnlinkEpoch(inState, theTable, theSelf);
    long theRow = theTable->FindRowBySerial(theSelf);
    long theOtherRow = theTable->FindRowBySerial(theOther);
    long theID = EEModEpochField(inState, theTable, theRow, "mID");
    long theOtherID = EEModEpochField(inState, theTable, theOtherRow, "mID");
    if (inIsAfter) {
        long theNext = EEModEpochField(inState, theTable, theOtherRow, "mNextEpoch");
        EEModSetEpochField(inState, theTable, theRow, "mNextEpoch", theNext == theOtherID ? theID : theNext);
        EEModSetEpochField(inState, theTable, theOtherRow, "mNextEpoch", theID);
    } else {
        long theBefore = EEModFindEpochBefore(inState, theTable, theOtherID);
        EEModSetEpochField(inState, theTable, theRow, "mNextEpoch", theOtherID);
        if (theBefore >= 0)
            EEModSetEpochField(inState, theTable, theBefore, "mNextEpoch", theID);
        if (EEModFirstEpoch(inState, theTable) == theOtherID)
            gModDatabase.mFirstEpoch = theID;
    }
    lua_settop(inState, 1);
    return 1;
}

static int EEModScript_EpochAfter(lua_State* inState)
{
    return EEModPlaceEpoch(inState, true);
}

static int EEModScript_EpochBefore(lua_State* inState)
{
    return EEModPlaceEpoch(inState, false);
}

// epoch:remove(): out of the chain. No game reaches it; what names it stays as it is.
static int EEModScript_EpochRemove(lua_State* inState)
{
    EEModCheckFirstRun(inState, "epoch:remove()");
    EEModTable* theTable = EEModTechTree(inState);
    EEModUnlinkEpoch(inState, theTable, theTable->GetRowSerial(EEModCheckEpoch(inState, 1)));
    return 0;
}

// The title an epoch is shown by: the one a script gave it, else the game's own string for it
static int EEModPushEpochTitle(lua_State* inState, EEModTable* inTable, long inHead)
{
    long theID = EEModEpochField(inState, inTable, inHead, "mID");
    std::map<long, std::string>::const_iterator theGiven = gModDatabase.mEpochNames.find(theID);
    if (theGiven != gModDatabase.mEpochNames.end()) {
        lua_pushstring(inState, theGiven->second.c_str());
        return 1;
    }
    std::string theOwn = EEModGetOriginalEpochTitle(theID);
    lua_pushstring(inState, theOwn.empty() ? EEModEpochInternalName(inTable, inHead).c_str() : theOwn.c_str());
    return 1;
}

// ---- a unit's roles

// A unit's `roles`: the roles it has, one list of their names (ee/EEUnitRoles.h). Read: a copy, the names in the
// order of the roles, by the rules for its unit type and category, then as the running mods have set them. Written:
// a list of names, given whole: the unit's type has those roles and no other (EEModSetUnitRole), and so every unit of
// that type. A name that is no role is an error, before any role is set; so is a unit with no unit type, and roles that
// would change those of another unit of its type.
static const char kRoles[] = "roles";
static_assert(kUnitRoleCount <= 64, "a unit's roles are read and written as the bits of an unsigned long long");

// The unit type and the category of a unit's row
static void EEModUnitKind(lua_State* inState, EEModTable* inTable, long inRow, long& outType, long& outCategory)
{
    EEModValue theType;
    EEModValue theCategory;
    std::string theError;
    if (!inTable->Get(inRow, "mUnitType", 0, theType, theError)
        || !inTable->Get(inRow, "mCategory", 0, theCategory, theError))
        luaL_error(inState, "%s: %s", EEModThingTitle(inTable, inRow).c_str(), theError.c_str());
    outType = (long)theType.mNumber;
    outCategory = (long)theCategory.mNumber;
}

static int EEModPushRoles(lua_State* inState, EEModTable* inTable, long inRow)
{
    long theType;
    long theCategory;
    EEModUnitKind(inState, inTable, inRow, theType, theCategory);
    const unsigned long long theRoles = EEUnitRolesOf(theType, theCategory);
    lua_createtable(inState, 0, 0);
    lua_Integer theCount = 0;
    for (long i = 0; i < kUnitRoleCount; i++) {
        if ((theRoles >> i & 1) != 0) {
            lua_pushstring(inState, kUnitRoleNames[i]);
            lua_rawseti(inState, -2, ++theCount);
        }
    }
    return 1;
}

static void EEModSetRoles(lua_State* inState, EEModTable* inTable, long inRow, int inArgument, const char* inTitle)
{
    if (!lua_istable(inState, inArgument))
        luaL_error(inState, "%s: %s is a list of role names, { \"farm\", ... }", inTitle, kRoles);
    lua_Integer theEntries = 0;
    lua_pushnil(inState);
    while (lua_next(inState, inArgument) != 0) {
        theEntries++;
        lua_pop(inState, 1);
    }
    const lua_Integer theLength = (lua_Integer)lua_rawlen(inState, inArgument);
    if (theLength != theEntries)
        luaL_error(inState, "%s: %s is a list given whole: { \"farm\", ... }", inTitle, kRoles);
    unsigned long long theRoles = 0;
    for (lua_Integer i = 1; i <= theLength; i++) {
        lua_rawgeti(inState, inArgument, i);
        if (lua_type(inState, -1) != LUA_TSTRING)
            luaL_error(inState, "%s: %s is a list of role names, not of a %s", inTitle, kRoles,
                       luaL_typename(inState, -1));
        const long theRole = EEUnitRoleFind(lua_tostring(inState, -1));
        if (theRole < 0)
            luaL_error(inState, "%s: there is no role \"%s\"", inTitle, lua_tostring(inState, -1));
        theRoles |= 1ULL << theRole;
        lua_pop(inState, 1);
    }
    long theType;
    long theCategory;
    EEModUnitKind(inState, inTable, inRow, theType, theCategory);
    if (theType < 0)
        luaL_error(inState, "%s: it has no unit type, and its %s go by its unit type", inTitle, kRoles);
    // the roles of a unit type are the roles of every unit of that type: refused where they would change the roles
    // of another unit of it (one a copy made with based_on keeps its source's unit type, has them already)
    for (long theOther = 0; theOther < inTable->GetRowCount(); theOther++) {
        EEModValue theOtherType;
        std::string theError;
        if (theOther == inRow || !inTable->Get(theOther, "mUnitType", 0, theOtherType, theError)
            || (long)theOtherType.mNumber != theType)
            continue;
        long theOtherKind;
        long theOtherCategory;
        EEModUnitKind(inState, inTable, theOther, theOtherKind, theOtherCategory);
        if (EEUnitRolesOf(theType, theOtherCategory) != theRoles)
            luaL_error(inState, "%s: its unit type is also %s's, which has other %s, and they go by the unit type: "
                       "give it a unit type of its own", inTitle, EEModThingTitle(inTable, theOther).c_str(), kRoles);
    }
    for (long i = 0; i < kUnitRoleCount; i++)
        EEModSetUnitRole(theType, kUnitRoleNames[i], (theRoles >> i & 1) != 0);
    sRoleRows[inTable->GetRowSerial(inRow)] = theType;
}

// A write of the unit inRow's mUnitType (the argument inValue): its own number again changes nothing and is let
// through. Refused when a script set the unit's roles, which go by its unit type and would stay on the old one; and
// when the number is a unit type a script set the roles of on another unit: those roles would be this one's.
static void EEModCheckUnitTypeWrite(lua_State* inState, EEModTable* inTable, long inRow, int inValue,
                                    const char* inTitle)
{
    // (the value as the field takes it: a text is refused by the field itself)
    const EEModValue theValue = EEModToValue(inState, inValue, inTitle, "mUnitType");
    long theType;
    long theCategory;
    EEModUnitKind(inState, inTable, inRow, theType, theCategory);
    if (theValue.mIsText || theValue.mNumber == (double)theType)
        return;
    if (sRoleRows.find(inTable->GetRowSerial(inRow)) != sRoleRows.end())
        luaL_error(inState, "%s: its %s were set, and they go by its unit type: give it its unit type before its %s",
                   inTitle, kRoles, kRoles);
    for (std::map<unsigned long, long>::const_iterator it = sRoleRows.begin(); it != sRoleRows.end(); ++it) {
        if (theValue.mNumber == (double)it->second)
            luaL_error(inState, "%s: its unit type would be one whose %s a script set on another unit, and they go by "
                       "its unit type: give it a unit type of its own", inTitle, kRoles);
    }
}

static int EEModScript_RowGet(lua_State* inState)
{
    EEModScriptRow* theRow = (EEModScriptRow*)luaL_checkudata(inState, 1, kRowType);
    const char* theName = luaL_checkstring(inState, 2);
    long theIndex = EEModCheckRow(inState, theRow->mTable, theRow->mSerial);
    // the field's name in the layout, as the checks below go by (a name the loader keeps itself stays as it is)
    std::string theLayoutName = theRow->mTable->FindLayoutName(theName);
    const char* theField = theName;
    if (!theLayoutName.empty() && !EEModIsOwnValue(theRow->mTable, theIndex, theName))
        theField = theLayoutName.c_str();
    if (EEModIsTechTree(theRow->mTable)) {
        if (strcmp(theField, kPrerequisites) == 0)
            return EEModPushPrerequisites(inState, theRow->mTable, theIndex);
        if (EEModIsPrerequisiteField(theField))
            return luaL_error(inState, "a tech's prerequisites are one list: read %s", kPrerequisites);
        if (EEModIsEpochRow(theRow->mTable, theIndex)) {
            // an epoch: its title, its place in the chain; the numbers it keeps are the game's
            if (strcmp(theField, "title") == 0)
                return EEModPushEpochTitle(inState, theRow->mTable, theIndex);
            if (strcmp(theField, "next") == 0)
                return EEModPushEpochOf(inState, EEModEpochField(inState, theRow->mTable, theIndex, "mNextEpoch")
                                                     == EEModEpochField(inState, theRow->mTable, theIndex, "mID")
                                                 ? -1 : EEModEpochField(inState, theRow->mTable, theIndex, "mNextEpoch"));
            if (strcmp(theField, "after") == 0 || strcmp(theField, "before") == 0 || strcmp(theField, "remove") == 0) {
                lua_pushcfunction(inState, theField[0] == 'a' ? EEModScript_EpochAfter
                                           : (theField[0] == 'b' ? EEModScript_EpochBefore : EEModScript_EpochRemove));
                return 1;
            }
            if (strcmp(theField, "mID") == 0 || strcmp(theField, "mNextEpoch") == 0 || PlatStrICmp(theField, "mEpoch") == 0
                || strcmp(theField, "mObsoleteEpoch") == 0 || strcmp(theField, "mFirstNodeID") == 0)
            {   // (the numbers an epoch keeps are the game's: a script reads none, so a loop over the rows goes on)
                lua_pushnil(inState);
                return 1;
            }
        } else {
            if (strcmp(theField, kEpoch) == 0)
                return EEModPushEpoch(inState, theRow->mTable, theIndex);
            if (EEModIsEpochField(theField))
                return luaL_error(inState, "a tech's epoch is one value: read %s", kEpoch);
            if (strcmp(theField, "obsolete") == 0)
                return EEModPushEpochOf(inState, EEModEpochField(inState, theRow->mTable, theIndex, "mObsoleteEpoch"));
            if (strcmp(theField, "mObsoleteEpoch") == 0)
                return luaL_error(inState, "the epoch a tech is obsolete from is an epoch: read obsolete");
        }
    } else if (PlatStrICmp(theRow->mTable->GetName().c_str(), "dbobjects") == 0) {
        if (strcmp(theField, kEpoch) == 0) {
            // (the record counts from 1: an epoch's id plus one, 0 for none)
            const long theValue = EEModEpochField(inState, theRow->mTable, theIndex, "mEpoch");
            if (theValue <= 0) {
                lua_pushnil(inState);
                return 1;
            }
            return EEModPushEpochOf(inState, theValue - 1);
        }
        if (strcmp(theField, "mEpoch") == 0)
            return luaL_error(inState, "a unit's epoch is an epoch: read %s", kEpoch);
        if (strcmp(theField, kRoles) == 0)
            return EEModPushRoles(inState, theRow->mTable, theIndex);
    }
    // a thing's own: its name, its place, its taking out. A name that is also a field of the table is neither: the
    // read would mean the one and the write the other
    if (strcmp(theName, "name") == 0 || strcmp(theName, "index") == 0 || strcmp(theName, "remove") == 0) {
        if (!theLayoutName.empty())
            return luaL_error(inState, "%s: %s is the thing's own %s() and a field of the table: read the field by the "
                              "layout's name, .%s", EEModThingTitle(theRow->mTable, theIndex).c_str(), theName, theName,
                              theLayoutName.c_str());
        lua_pushcfunction(inState, theName[0] == 'n' ? EEModScript_RowName
                                   : (theName[0] == 'i' ? EEModScript_RowIndex : EEModScript_RowRemove));
        return 1;
    }
    long theCount = theRow->mTable->GetFieldCount(theIndex, theField);
    bool theIsList = false;
    if (theCount < 0)
        return luaL_error(inState, "%s has no field %s", EEModThingTitle(theRow->mTable, theIndex).c_str(), theName);
    theIsList = theRow->mTable->IsListField(theField);
    if (theCount == 1 && !theIsList) {
        EEModValue theValue;
        std::string theError;
        if (!theRow->mTable->Get(theIndex, theField, 0, theValue, theError))
            return luaL_error(inState, "%s: %s", EEModThingTitle(theRow->mTable, theIndex).c_str(), theError.c_str());
        // a string's id: its key (0 and below: no string; a field of the record, not a value the loader keeps)
        const bool theIsString = theField != theName && theValue.mNumber > 0
                                 && EEModHoldsStringID(theRow->mTable, theIndex, theField);
        const std::string theKey = theIsString ? EEModGetStringKey((long)theValue.mNumber) : "";
        EEModPushValue(inState, theKey.empty() ? theValue : EEModValue(theKey));
        return 1;
    }
    EEModScriptList* theList = (EEModScriptList*)lua_newuserdatauv(inState, sizeof(EEModScriptList), 0);
    theList->mTable = theRow->mTable;
    theList->mSerial = theRow->mSerial;
    strncpy(theList->mField, theField, sizeof(theList->mField) - 1);
    theList->mField[sizeof(theList->mField) - 1] = 0;
    luaL_setmetatable(inState, kListType);
    return 1;
}

// thing.field = value, and a block's field: the value (the argument inValue) set on the row inRow under the script's
// name inName. Every error names the thing, inTitle.
static void EEModSetNamed(lua_State* inState, EEModTable* inTable, long inRow, const char* inName, int inValue,
                          const char* inTitle)
{
    std::string theLayoutName = inTable->FindLayoutName(inName);
    const char* theField = inName;
    if (!theLayoutName.empty() && !EEModIsOwnValue(inTable, inRow, inName))
        theField = theLayoutName.c_str();
    if (EEModIsTechTree(inTable)) {
        if (strcmp(theField, kPrerequisites) == 0) {
            EEModSetPrerequisites(inState, inTable, inRow, inValue, inTitle);
            return;
        }
        if (EEModIsPrerequisiteField(theField))
            luaL_error(inState, "%s: a tech's prerequisites are one list: write %s = { ... }", inTitle, kPrerequisites);
        if (EEModIsEpochRow(inTable, inRow)) {
            if (strcmp(theField, "title") == 0) {
                if (!lua_isstring(inState, inValue))
                    luaL_error(inState, "%s: an epoch's title is a text", inTitle);
                const long theID = EEModEpochField(inState, inTable, inRow, "mID");
                gModDatabase.mEpochNames[theID] = lua_tostring(inState, inValue);
                return;
            }
            if (strcmp(theField, "mID") == 0 || strcmp(theField, "mNextEpoch") == 0 || PlatStrICmp(theField, "mEpoch") == 0
                || strcmp(theField, "mObsoleteEpoch") == 0 || strcmp(theField, "mFirstNodeID") == 0 || strcmp(theField, "next") == 0)
                luaL_error(inState, "%s: an epoch's place is set with epoch:after(other), epoch:before(other) or "
                           "epoch:remove()", inTitle);
        } else {
            if (strcmp(theField, kEpoch) == 0) {
                EEModSetEpoch(inState, inTable, inRow, inValue, inTitle);
                return;
            }
            // a tech is found by its id (EETechTree::Get): two of one id would be one tech to the game
            const long theID = lua_isinteger(inState, inValue) ? (long)lua_tointeger(inState, inValue) : 0;
            if (strcmp(theField, "mID") == 0 && theID != 0) {
                for (long i = 0; i < inTable->GetRowCount(); i++) {
                    if (i != inRow && !EEModIsEpochRow(inTable, i)
                        && EEModEpochField(inState, inTable, i, "mID") == theID)
                        luaL_error(inState, "%s: id %d is %s's: a technology's id is its own", inTitle, (int)theID,
                                   EEModThingTitle(inTable, i).c_str());
                }
            }
            if (EEModIsEpochField(theField))
                luaL_error(inState, "%s: a tech's epoch is one value: write %s = an epoch, or nil for none", inTitle,
                           kEpoch);
            if (strcmp(theField, "obsolete") == 0 || strcmp(theField, "mObsoleteEpoch") == 0) {
                if (theField[0] == 'm')
                    luaL_error(inState, "%s: the epoch a tech is obsolete from is an epoch: write obsolete = an "
                               "epoch, or nil for never", inTitle);
                long theValue = inTable->CountGroups();
                if (!lua_isnil(inState, inValue)) {
                    const long theHead = EEModCheckFieldEpoch(inState, inValue, inTitle, "obsolete");
                    theValue = EEModEpochField(inState, inTable, theHead, "mID");
                }
                EEModSetEpochField(inState, inTable, inRow, "mObsoleteEpoch", theValue);
                return;
            }
        }
    } else if (PlatStrICmp(inTable->GetName().c_str(), "dbobjects") == 0) {
        if (strcmp(theField, kEpoch) == 0) {
            // (the record counts from 1: an epoch's id plus one; nil: none, 0)
            long theValue = 0;
            if (!lua_isnil(inState, inValue)) {
                const long theHead = EEModCheckFieldEpoch(inState, inValue, inTitle, kEpoch);
                theValue = EEModEpochField(inState, EEModTechTree(inState), theHead, "mID") + 1;
            }
            EEModSetEpochField(inState, inTable, inRow, "mEpoch", theValue);
            return;
        }
        if (strcmp(theField, "mEpoch") == 0)
            luaL_error(inState, "%s: a unit's epoch is an epoch: write %s = an epoch, or nil for none", inTitle, kEpoch);
        if (strcmp(theField, kRoles) == 0) {
            EEModSetRoles(inState, inTable, inRow, inValue, inTitle);
            return;
        }
        if (strcmp(theField, "mUnitType") == 0)
            EEModCheckUnitTypeWrite(inState, inTable, inRow, inValue, inTitle);
    }
    long theCount = inTable->GetFieldCount(inRow, theField);
    if (theCount < 0)
        luaL_error(inState, "%s has no field %s", inTitle, inName);
    if (lua_istable(inState, inValue)) {
        EEModSetValues(inState, inTable, inRow, theField, inName, inValue, inTitle);
        return;
    }
    if (theCount != 1)
        luaL_error(inState, "%s: %s holds %d values: write them as a list, %s = { ... }, or one, %s[1] = ...", inTitle,
                   inName, (int)theCount, inName, inName);
    std::string theError;
    EEModValue theValue = EEModToValue(inState, inValue, inTitle, inName);
    if (theField != inName && EEModHoldsStringID(inTable, inRow, theField)) {
        // a string's id, written as its key (0 and below: no string, written as the number)
        if (theValue.mIsText) {
            const long theID = EEModFindString(theValue.mText);
            if (theID < 0)
                luaL_error(inState, "%s: %s: there is no string \"%s\" (a mod's new string is given in its Strings "
                           "file or with ee.text)", inTitle, inName, theValue.mText.c_str());
            theValue = EEModValue((double)theID);
        } else if (theValue.mNumber > 0 && !EEModGetStringKey((long)theValue.mNumber).empty()) {
            luaL_error(inState, "%s: %s holds a string: write its key, \"%s\", not its id", inTitle, inName,
                       EEModGetStringKey((long)theValue.mNumber).c_str());
        }
        if (PlatStrICmp(inTable->GetName().c_str(), "dbuicontrols") == 0
            && (strcmp(theField, kStringTableBegin) == 0 || strcmp(theField, kStringTableEnd) == 0))
            EEModCheckStringRun(inState, inTable, inRow, theField, inName, (long)theValue.mNumber, inTitle);
    }
    if (!inTable->Set(inRow, theField, 0, theValue, theError))
        luaL_error(inState, "%s: %s", inTitle, theError.c_str());
}

static int EEModScript_RowSet(lua_State* inState)
{
    EEModScriptRow* theRow = (EEModScriptRow*)luaL_checkudata(inState, 1, kRowType);
    const char* theName = luaL_checkstring(inState, 2);
    EEModCheckFirstRun(inState, "a field written");
    long theIndex = EEModCheckRow(inState, theRow->mTable, theRow->mSerial);
    EEModSetNamed(inState, theRow->mTable, theIndex, theName, 3, EEModThingTitle(theRow->mTable, theIndex).c_str());
    return 0;
}

// ---- a block: a thing's fields, unit "Battleship" { ... }

static const char* const kBasedOn = "based_on";
static const char* const kStatsOf = "stats_of";   // a unit's: another unit's stats (EEModTable::CopyStats)
static const char* const kCostsOf = "costs_of";   // a technology's: another's costs and time (the same)

static long EEModScriptUnitRow(lua_State* inState, int inArgument, const char* inWhat);

// The key of a block that copies another thing's stats onto the thing, for inTable's things -> NULL: none
static const char* EEModStatsKey(EEModTable* inTable)
{
    if (inTable->GetName() == "dbobjects")
        return kStatsOf;
    if (EEModIsTechTree(inTable))
        return kCostsOf;
    return NULL;
}

// The field that holds a row's own name: its label, or its name, where the table's rows carry one; else NULL
static const char* EEModNameField(EEModTable* inTable)
{
    if (inTable->GetFieldCount(0, "label") == 1)
        return "label";
    if (inTable->GetFieldCount(0, "mName") == 1)
        return "mName";
    return NULL;
}

// The names a block (the argument inBlock) gives the thing inTitle (inRow; -1: a row it makes), sorted: the order the
// fields are set in, the same on every machine -> outNames, and whether it says based_on. An error, before anything is
// changed, at a name the thing has no field of, at two names of one field, and at the field of the thing's own name:
// a block is on the thing of a name, so it does not change that name.
static bool EEModReadBlock(lua_State* inState, int inBlock, EEModTable* inTable, long inRow, const std::string& inTitle,
                           std::vector<std::string>& outNames)
{
    bool theHasBasedOn = false;
    outNames.clear();
    lua_pushnil(inState);
    while (lua_next(inState, inBlock) != 0) {
        if (lua_type(inState, -2) != LUA_TSTRING)
            luaL_error(inState, "%s: a block's entries are name = value", inTitle.c_str());
        std::string theName = lua_tostring(inState, -2);
        lua_pop(inState, 1);
        if (theName == kBasedOn)
            theHasBasedOn = true;
        else if (theName == kStatsOf || theName == kCostsOf) {
            const char* theKey = EEModStatsKey(inTable);
            if (theKey == NULL || theName != theKey)
                luaL_error(inState, "%s: %s is a %s's", inTitle.c_str(), theName.c_str(),
                           theName == kStatsOf ? "unit" : "technology");
        } else
            outNames.push_back(theName);
    }
    std::sort(outNames.begin(), outNames.end());
    // a unit's roles go by its unit type: they are set after the other fields, the unit type among them
    std::vector<std::string>::iterator theRoles = std::find(outNames.begin(), outNames.end(), std::string(kRoles));
    if (theRoles != outNames.end() && EEModIsOwnValue(inTable, inRow, kRoles)) {
        outNames.erase(theRoles);
        outNames.push_back(kRoles);
    }
    const char* theNameField = EEModNameField(inTable);
    std::vector<std::string> theFields;   // (the layout's name of each name before, the loader's own as it is)
    for (size_t i = 0; i < outNames.size(); i++) {
        std::string theField = outNames[i];
        if (!EEModIsOwnValue(inTable, inRow, outNames[i].c_str())) {
            theField = inTable->FindLayoutName(outNames[i]);
            if (theField.empty())
                luaL_error(inState, "%s: no field %s", inTitle.c_str(), outNames[i].c_str());
            if (theNameField != NULL && PlatStrICmp(theField.c_str(), theNameField) == 0)
                luaL_error(inState, "%s: a block does not set %s, the thing's own name (the name the block is on)",
                           inTitle.c_str(), outNames[i].c_str());
        }
        for (size_t k = 0; k < theFields.size(); k++) {
            if (PlatStrICmp(theFields[k].c_str(), theField.c_str()) == 0)
                luaL_error(inState, "%s: %s and %s are one field", inTitle.c_str(), outNames[k].c_str(),
                           outNames[i].c_str());
        }
        theFields.push_back(theField);
    }
    return theHasBasedOn;
}

// The block's fields set on the thing (inTable's row of the serial inSerial), one by one in the order of inNames, as a
// script's thing.field = value does
static void EEModApplyBlock(lua_State* inState, EEModTable* inTable, unsigned long inSerial, int inBlock,
                            const std::vector<std::string>& inNames, const std::string& inTitle)
{
    for (size_t i = 0; i < inNames.size(); i++) {
        lua_getfield(inState, inBlock, inNames[i].c_str());
        EEModSetNamed(inState, inTable, EEModCheckRow(inState, inTable, inSerial), inNames[i].c_str(),
                      lua_gettop(inState), inTitle.c_str());
        lua_pop(inState, 1);
    }
}

// A block's stats_of (a unit's) or costs_of (a technology's): the stats of the thing it names (EEModTable::CopyStats:
// a unit's combat, armor, movement and abilities, not what it is or how it looks; a technology's costs and time) set
// on the thing (inTable's row of the serial inSerial), before the block's own fields, which win
static void EEModApplyStatsOf(lua_State* inState, EEModTable* inTable, unsigned long inSerial, int inBlock,
                              const std::string& inTitle)
{
    const char* theKey = EEModStatsKey(inTable);
    if (theKey == NULL)
        return;
    lua_getfield(inState, inBlock, theKey);
    const int theSource = lua_gettop(inState);
    if (lua_isnil(inState, theSource)) {
        lua_pop(inState, 1);
        return;
    }
    const std::string theWhat = inTitle + ": " + theKey;
    long theFrom;
    if (theKey == kStatsOf) {
        theFrom = EEModScriptUnitRow(inState, theSource, theWhat.c_str());
    } else {
        if (lua_type(inState, theSource) != LUA_TSTRING && lua_type(inState, theSource) != LUA_TUSERDATA)
            luaL_error(inState, "%s is a technology's name", theWhat.c_str());
        theFrom = EEModArgumentRow(inState, theSource, inTable);
        if (theFrom < 0)
            luaL_error(inState, "%s: no technology \"%s\"", theWhat.c_str(), lua_tostring(inState, theSource));
    }
    const long theTo = EEModCheckRow(inState, inTable, inSerial);
    if (theFrom == theTo)
        luaL_error(inState, "%s names the thing itself", theWhat.c_str());
    const long theCount = inTable->CopyStats(theTo, theFrom);
    gModManager.Log("%s: %s takes the %s of %s (%d fields)", sRunningMod->mFolder.c_str(), inTitle.c_str(),
                    theKey == kStatsOf ? "stats" : "costs and time", inTable->GetRowName(theFrom).c_str(),
                    (int)theCount);
    lua_pop(inState, 1);
}

// unit "Battleship" { ... }: a block on a thing that exists changes it
static int EEModScript_RowCall(lua_State* inState)
{
    EEModScriptRow* theRow = (EEModScriptRow*)luaL_checkudata(inState, 1, kRowType);
    EEModCheckFirstRun(inState, "a block");
    long theIndex = EEModCheckRow(inState, theRow->mTable, theRow->mSerial);
    std::string theTitle = EEModThingTitle(theRow->mTable, theIndex);
    if (!lua_istable(inState, 2))
        return luaL_error(inState, "%s: a block is a table of fields, { name = value, ... }", theTitle.c_str());
    std::vector<std::string> theNames;
    if (EEModReadBlock(inState, 2, theRow->mTable, theIndex, theTitle, theNames))
        return luaL_error(inState, "%s is there already: a block that changes it has no based_on", theTitle.c_str());
    EEModApplyStatsOf(inState, theRow->mTable, theRow->mSerial, 2, theTitle);
    EEModApplyBlock(inState, theRow->mTable, theRow->mSerial, 2, theNames, theTitle);
    lua_settop(inState, 1);
    return 1;
}

// A new row of inTable, a copy of inFrom, named inName (its label, or its name, where the table's rows carry one)
static long EEModAddNamedRow(lua_State* inState, EEModTable* inTable, const std::string& inTitle,
                             const std::string& inName, long inFrom)
{
    const char* theNameField = EEModNameField(inTable);
    if (theNameField == NULL) {
        // (a table whose rows have no name of their own: a new one is named by the place it takes, the table's end,
        // as a row of it is named by its place)
        char thePlace[32];
        snprintf(thePlace, sizeof(thePlace), "#%ld", inTable->GetRowCount());
        if (inName != thePlace)
            luaL_error(inState, "%s: a %s has no name of its own: a new one is named by the place it takes, \"%s\"",
                       inTitle.c_str(), EEModKindWord(inTable), thePlace);
        return inTable->AddRow(inFrom, -1);
    }
    if (inName.empty() || inName[0] == '#')
        luaL_error(inState, "%s: a new thing's name is not empty and does not start with # (a place)", inTitle.c_str());
    long theRow = inTable->AddRow(inFrom, -1);
    std::string theError;
    if (!inTable->Set(theRow, theNameField, 0, EEModValue(inName), theError)) {
        inTable->TakeBackRow(theRow);
        luaL_error(inState, "%s: %s", inTitle.c_str(), theError.c_str());
    }
    return theRow;
}

// The name a thing that its table does not have was named by (its handle's user value)
static std::string EEModUnmadeName(lua_State* inState, int inArgument)
{
    lua_getiuservalue(inState, inArgument, 1);
    std::string theName = lua_tostring(inState, -1);
    lua_pop(inState, 1);
    return theName;
}

static EEModTable* EEModKindTable(lua_State* inState, unsigned long inKind)
{
    std::string theError;
    EEModTable* theTable = gModDatabase.GetTable(kKinds[inKind].mTable, theError);
    if (theTable == NULL)
        luaL_error(inState, "%s: %s", kKinds[inKind].mWord, theError.c_str());
    return theTable;
}

// unit "Space Fighter" { based_on = "F-15 Fighter", ... }: a block on a thing its table does not have makes it, a copy
// of the thing it is based on with the name given, and sets its fields. Without based_on it is an error: a name
// written wrong never makes a new thing.
static int EEModScript_UnmadeCall(lua_State* inState)
{
    EEModScriptUnmade* theUnmade = (EEModScriptUnmade*)luaL_checkudata(inState, 1, kUnmadeType);
    EEModCheckFirstRun(inState, "a block");
    const char* theWord = kKinds[theUnmade->mKind].mWord;
    std::string theName = EEModUnmadeName(inState, 1);
    std::string theTitle = std::string(theWord) + " \"" + theName + "\"";
    if (!lua_istable(inState, 2))
        return luaL_error(inState, "%s: a block is a table of fields, { name = value, ... }", theTitle.c_str());
    EEModTable* theTable = EEModKindTable(inState, theUnmade->mKind);
    long theRow = theTable->FindRow(theName);
    if (theRow >= 0) {   // (made since it was named: the block is on a thing that exists)
        EEModPushRow(inState, theTable, theRow);
        lua_replace(inState, 1);
        return EEModScript_RowCall(inState);
    }
    std::vector<std::string> theNames;
    if (!EEModReadBlock(inState, 2, theTable, -1, theTitle, theNames))
        return luaL_error(inState, "%s: there is no %s of that name (a new one says %s = \"the %s it is a copy of\")",
                          theTitle.c_str(), theWord, kBasedOn, theWord);
    lua_getfield(inState, 2, kBasedOn);
    long theFrom = -1;
    if (lua_type(inState, -1) == LUA_TSTRING || lua_type(inState, -1) == LUA_TUSERDATA)
        theFrom = EEModArgumentRow(inState, lua_gettop(inState), theTable);
    else
        return luaL_error(inState, "%s: %s is a %s's name", theTitle.c_str(), kBasedOn, theWord);
    if (theFrom < 0)
        return luaL_error(inState, "%s: %s = \"%s\": there is no %s of that name", theTitle.c_str(), kBasedOn,
                          lua_tostring(inState, -1), theWord);
    const bool theIsTech = EEModIsTechTree(theTable);
    const long theFromID = theIsTech ? EEModEpochField(inState, theTable, theFrom, "mID") : 0;
    const long theMadeAt = EEModAddNamedRow(inState, theTable, theTitle, theName, theFrom);
    const unsigned long theNew = theTable->GetRowSerial(theMadeAt);
    lua_settop(inState, 2);
    try {
        EEModApplyStatsOf(inState, theTable, theNew, 2, theTitle);
        EEModApplyBlock(inState, theTable, theNew, 2, theNames, theTitle);
    } catch (...) {   // (a Lua error is a C++ exception here: EEModLua.cpp) the half-made thing is taken back
        const long theMade = theTable->FindRowBySerial(theNew);
        if (theMade >= 0)
            theTable->TakeBackRow(theMade);
        throw;
    }
    // a new tech the block gave no id of its own takes the next free one of its epoch: with its source's, the game
    // would find the source for both (EETechTree::Get), its button and its prerequisites with it
    const long theMade = theTable->FindRowBySerial(theNew);
    if (theIsTech && !EEModIsEpochRow(theTable, theMade)
        && EEModEpochField(inState, theTable, theMade, "mID") == theFromID)
        EEModSetEpochField(inState, theTable, theMade, "mID",
                           theTable->FindFreeTechnologyID(theTable->FindGroupHead(theMade)));
    EEModPushRow(inState, theTable, theMade);
    return 1;
}

// A field read or written, or remove(), on a thing its table does not have: an error that names it
static int EEModScript_UnmadeGet(lua_State* inState)
{
    EEModScriptUnmade* theUnmade = (EEModScriptUnmade*)luaL_checkudata(inState, 1, kUnmadeType);
    return luaL_error(inState, "there is no %s \"%s\"", kKinds[theUnmade->mKind].mWord,
                      EEModUnmadeName(inState, 1).c_str());
}

// ---- a kind: unit "Name", unit:rows(), unit:count(), unit:find("Name")

// unit "Battleship": the thing of that name; one its table does not have stands ready for a block that makes it
static int EEModScript_KindCall(lua_State* inState)
{
    EEModScriptKind* theKind = (EEModScriptKind*)luaL_checkudata(inState, 1, kKindType);
    if (lua_type(inState, 2) != LUA_TSTRING)
        return luaL_error(inState, "a %s is named by its name: %s \"Name\"", kKinds[theKind->mKind].mWord,
                          kKinds[theKind->mKind].mWord);
    EEModTable* theTable = EEModKindTable(inState, theKind->mKind);
    long theRow = theTable->FindRow(lua_tostring(inState, 2));
    if (theRow >= 0) {
        EEModPushRow(inState, theTable, theRow);
        return 1;
    }
    EEModScriptUnmade* theUnmade = (EEModScriptUnmade*)lua_newuserdatauv(inState, sizeof(EEModScriptUnmade), 1);
    theUnmade->mKind = theKind->mKind;
    luaL_setmetatable(inState, kUnmadeType);
    lua_pushvalue(inState, 2);
    lua_setiuservalue(inState, -2, 1);
    return 1;
}

static EEModTable* EEModCheckKind(lua_State* inState)
{
    return EEModKindTable(inState, ((EEModScriptKind*)luaL_checkudata(inState, 1, kKindType))->mKind);
}

// unit:find("Name"): the thing of that name, nil when there is none
static int EEModScript_KindFind(lua_State* inState)
{
    EEModTable* theTable = EEModCheckKind(inState);
    long theRow = theTable->FindRow(luaL_checkstring(inState, 2));
    if (theRow < 0)
        lua_pushnil(inState);
    else
        EEModPushRow(inState, theTable, theRow);
    return 1;
}

static int EEModScript_KindCount(lua_State* inState)
{
    lua_pushinteger(inState, EEModCheckKind(inState)->GetRowCount());
    return 1;
}

// rows(): the for loop's step. The rows as they stand when the loop reaches them (upvalues: the table, the index)
static int EEModScript_KindRowsNext(lua_State* inState)
{
    EEModTable* theTable = (EEModTable*)lua_touserdata(inState, lua_upvalueindex(1));
    lua_Integer theIndex = lua_tointeger(inState, lua_upvalueindex(2));
    if (theIndex >= theTable->GetRowCount())
        return 0;
    lua_pushinteger(inState, theIndex + 1);
    lua_replace(inState, lua_upvalueindex(2));
    EEModPushRow(inState, theTable, (long)theIndex);
    return 1;
}

static int EEModScript_KindRows(lua_State* inState)
{
    lua_pushlightuserdata(inState, EEModCheckKind(inState));
    lua_pushinteger(inState, 0);
    lua_pushcclosure(inState, EEModScript_KindRowsNext, 2);
    return 1;
}

static int EEModScript_KindGet(lua_State* inState)
{
    EEModScriptKind* theKind = (EEModScriptKind*)luaL_checkudata(inState, 1, kKindType);
    const char* theName = luaL_checkstring(inState, 2);
    if (strcmp(theName, "rows") == 0)
        lua_pushcfunction(inState, EEModScript_KindRows);
    else if (strcmp(theName, "count") == 0)
        lua_pushcfunction(inState, EEModScript_KindCount);
    else if (strcmp(theName, "find") == 0)
        lua_pushcfunction(inState, EEModScript_KindFind);
    else
        return luaL_error(inState, "%s has rows(), count() and find(name), not %s", kKinds[theKind->mKind].mWord,
                          theName);
    return 1;
}

// ---- a field of several values

static int EEModScript_ListAppend(lua_State* inState)
{
    EEModScriptList* theList = (EEModScriptList*)luaL_checkudata(inState, 1, kListType);
    EEModCheckFirstRun(inState, "list:append()");
    std::string theError;
    const long theRow = EEModCheckRow(inState, theList->mTable, theList->mSerial);
    if (!theList->mTable->ListAppend(theRow, theList->mField, (double)luaL_checknumber(inState, 2), theError))
        return luaL_error(inState, "%s: %s", EEModThingTitle(theList->mTable, theRow).c_str(), theError.c_str());
    return 0;
}

static int EEModScript_ListRemove(lua_State* inState)
{
    EEModScriptList* theList = (EEModScriptList*)luaL_checkudata(inState, 1, kListType);
    EEModCheckFirstRun(inState, "list:remove()");
    std::string theError;
    const long theRow = EEModCheckRow(inState, theList->mTable, theList->mSerial);
    if (!theList->mTable->ListRemove(theRow, theList->mField, (double)luaL_checknumber(inState, 2), theError))
        return luaL_error(inState, "%s: %s", EEModThingTitle(theList->mTable, theRow).c_str(), theError.c_str());
    return 0;
}

static int EEModScript_ListGet(lua_State* inState)
{
    EEModScriptList* theList = (EEModScriptList*)luaL_checkudata(inState, 1, kListType);
    if (lua_type(inState, 2) == LUA_TSTRING) {
        const char* theName = lua_tostring(inState, 2);
        if (strcmp(theName, "append") == 0) {
            lua_pushcfunction(inState, EEModScript_ListAppend);
            return 1;
        }
        if (strcmp(theName, "remove") == 0) {
            lua_pushcfunction(inState, EEModScript_ListRemove);
            return 1;
        }
    }
    lua_Integer theIndex = luaL_checkinteger(inState, 2);
    EEModValue theValue;
    std::string theError;
    const long theRow = EEModCheckRow(inState, theList->mTable, theList->mSerial);
    if (!theList->mTable->Get(theRow, theList->mField, (long)theIndex - 1, theValue, theError))
        return luaL_error(inState, "%s: %s", EEModThingTitle(theList->mTable, theRow).c_str(), theError.c_str());
    EEModPushValue(inState, theValue);
    return 1;
}

static int EEModScript_ListSet(lua_State* inState)
{
    EEModScriptList* theList = (EEModScriptList*)luaL_checkudata(inState, 1, kListType);
    lua_Integer theIndex = luaL_checkinteger(inState, 2);
    EEModCheckFirstRun(inState, "a field written");
    std::string theError;
    const long theRow = EEModCheckRow(inState, theList->mTable, theList->mSerial);
    const std::string theTitle = EEModThingTitle(theList->mTable, theRow);
    const EEModValue theValue =
        EEModToValue(inState, 3, theTitle.c_str(), EEModTable::MakeFieldName(theList->mField).c_str());
    if (!theList->mTable->Set(theRow, theList->mField, (long)theIndex - 1, theValue, theError))
        return luaL_error(inState, "%s: %s", theTitle.c_str(), theError.c_str());
    return 0;
}

static int EEModScript_ListLength(lua_State* inState)
{
    EEModScriptList* theList = (EEModScriptList*)luaL_checkudata(inState, 1, kListType);
    lua_pushinteger(inState, theList->mTable->GetFieldCount(EEModCheckRow(inState, theList->mTable, theList->mSerial),
                                                            theList->mField));
    return 1;
}

// ---- ee.log, ee.include, print

static int EEModScript_Log(lua_State* inState)
{
    std::string theLine;
    int theCount = lua_gettop(inState);
    for (int i = 1; i <= theCount; i++) {
        size_t theLength;
        const char* theText = luaL_tolstring(inState, i, &theLength);
        if (i > 1)
            theLine += "\t";
        theLine.append(theText, theLength);
        lua_pop(inState, 1);
    }
    gModManager.Log("%s: %s", sRunningMod->mFolder.c_str(), theLine.c_str());
    return 0;
}

// A file of the running mod's folder -> false when it cannot be read
static bool EEModReadModFile(const std::string& inName, std::string& outText)
{
    FILE* theStream = PlatFOpen((sRunningMod->mDirectory + inName).c_str(), "rb");
    if (theStream == NULL)
        return false;
    outText.clear();
    char theChunk[4096];
    size_t theRead;
    while ((theRead = fread(theChunk, 1, sizeof(theChunk), theStream)) > 0)
        outText.append(theChunk, theRead);
    fclose(theStream);
    return true;
}

// ee.setting("key"): the running mod's own setting (its config.ini; the player's value): a number for a slider, true /
// false for a toggle, the entry's text for a choice
static int EEModScript_Setting(lua_State* inState)
{
    const char* theKey = luaL_checkstring(inState, 1);
    const EEModOption* theOption = sRunningMod->FindOption(theKey);
    if (theOption == NULL || theOption->mType == EEModOption::kHeader)
        return luaL_error(inState, "the mod's config.ini has no setting \"%s\"", theKey);
    // (this script runs once, while the data loads: a setting that applies at once would be read too early to follow)
    if (!theOption->mIsStartup)
        return luaL_error(inState, "the setting \"%s\" is read while the data loads: give it Startup = 1 in config.ini",
                          theKey);
    if (theOption->mType == EEModOption::kSlider)
        EEModPushValue(inState, EEModValue(atof(theOption->mValue.c_str())));
    else if (theOption->mType == EEModOption::kToggle)
        lua_pushboolean(inState, theOption->mValue == "1");
    else
        lua_pushstring(inState, theOption->mValue.c_str());
    return 1;
}

// Runs a file of the running mod's folder, unless it has run: an error of the script's on failure
static void EEModScriptRunFile(lua_State* inState, const std::string& inName)
{
    if (!sRunFiles.insert(EEModScriptName(inName)).second)
        return;
    std::string theText;
    if (!EEModReadModFile(inName, theText))
        luaL_error(inState, "the mod has no file \"%s\"", inName.c_str());
    std::string theChunk = "@" + sRunningMod->mFolder + "/" + inName;
    if (luaL_loadbufferx(inState, theText.data(), theText.size(), theChunk.c_str(), "t") != LUA_OK)
        lua_error(inState);
    lua_call(inState, 0, 0);
}

// ee.include("units/tank.lua"): runs another file of the mod now, if it has not run yet (a file runs once)
static int EEModScript_Include(lua_State* inState)
{
    std::string theName = luaL_checkstring(inState, 1);
    EEModCheckFirstRun(inState, "ee.include");
    if (!EEModScriptNameIsInside(theName))
        return luaL_error(inState, "ee.include takes a file of the mod's own folder, not \"%s\"", theName.c_str());
    EEModScriptRunFile(inState, theName);
    return 0;
}

// ee.mods.active("other.mod.id"): whether that mod runs and loads before this one
static int EEModScript_ModsActive(lua_State* inState)
{
    lua_pushboolean(inState, gModManager.IsActiveBefore(luaL_checkstring(inState, 1), *sRunningMod));
    return 1;
}

// ee.game.kind: the kind of the game being played, "random_map", "scenario" or "campaign" (EEModGetGameKind: a saved
// game the kind it was saved as), from a handler; ee.game has nothing else, and nothing is written into it
static int EEModScript_GameIndex(lua_State* inState)
{
    const char* theField = luaL_checkstring(inState, 2);
    if (strcmp(theField, "kind") != 0)
        return luaL_error(inState, "ee.game has no %s (ee.game.kind)", theField);
    if (EEModScriptIsFirstRun())
        return luaL_error(inState, "ee.game.kind while the mod's scripts first run: only from a handler (no game runs "
                          "yet)");
    lua_pushstring(inState, EEModGetGameKind());
    return 1;
}

static int EEModScript_GameWritten(lua_State* inState)
{
    return luaL_error(inState, "ee.game is the game's to say: nothing is written into it");
}

// ee.editor_actions.paint_terrain: the number editor_action gives a handler for the scenario editor's action of that
// name (kModEditorActionNames, ee/EEModEvents.h); nothing is written into it
static int EEModScript_EditorActionsIndex(lua_State* inState)
{
    const char* theName = luaL_checkstring(inState, 2);
    for (long i = 0; i < kModEditorActionCount; i++) {
        if (strcmp(theName, kModEditorActionNames[i]) == 0) {
            lua_pushinteger(inState, i);
            return 1;
        }
    }
    return luaL_error(inState, "ee.editor_actions has no action %s", theName);
}

static int EEModScript_EditorActionsWritten(lua_State* inState)
{
    return luaL_error(inState, "ee.editor_actions are the game's: nothing is written into them");
}

// ee.camera_shape{field_of_view = 50, view_distance = 100, fog_start = 0.5}: the camera's shape (ee/EEModCamera.h),
// each field left out the game's (or an earlier mod's), while the mod's scripts first run; a cosmetic mod's too
static int EEModScript_CameraShape(lua_State* inState)
{
    static const char* const kFields[3] = {"field_of_view", "view_distance", "fog_start"};
    luaL_checktype(inState, 1, LUA_TTABLE);
    EEModCheckFirstRun(inState, "ee.camera_shape");
    float theValues[3] = {0.0f, 0.0f, 0.0f};
    for (int i = 0; i < 3; i++) {
        const int theType = lua_getfield(inState, 1, kFields[i]);
        if (theType == LUA_TNUMBER)
            theValues[i] = (float)lua_tonumber(inState, -1);
        else if (theType != LUA_TNIL)
            return luaL_error(inState, "ee.camera_shape: %s is a number", kFields[i]);
        lua_pop(inState, 1);
    }
    const EEModCameraShape theShape = {theValues[0], theValues[1], theValues[2]};
    std::string theWhy;
    if (!EEModDeclareCameraShape(sRunningMod->mID, theShape, true, theWhy))
        return luaL_error(inState, "ee.camera_shape: %s", theWhy.c_str());
    gModManager.Log("%s: declares the camera's shape: field of view %g, view distance %g, fog start %g (0: the game's)",
                    sRunningMod->mFolder.c_str(), theValues[0], theValues[1], theValues[2]);
    return 0;
}

// ee.sound.statistics(): { channels =, in_use =, samples = { [id] = { asked =, played =, replaced =, paused =,
// dropped = } } }, the sound manager's counts of this machine (ee/EEModSound.h): the samples asked to play at least
// once, by id; nil when the game has no sound
static int EEModScript_SoundStatistics(lua_State* inState)
{
    EEModCheckThisMachine(inState, "ee.sound.statistics");
    std::vector<EEModSoundSample> theSamples;
    unsigned long theChannels;
    unsigned long theInUse;
    if (!EEModReadSoundStatistics(theSamples, theChannels, theInUse)) {
        lua_pushnil(inState);
        return 1;
    }
    lua_createtable(inState, 0, 3);
    lua_pushinteger(inState, (lua_Integer)theChannels);
    lua_setfield(inState, -2, "channels");
    lua_pushinteger(inState, (lua_Integer)theInUse);
    lua_setfield(inState, -2, "in_use");
    lua_createtable(inState, 0, (int)theSamples.size());
    for (size_t i = 0; i < theSamples.size(); i++) {
        const EEModSoundSample& theSample = theSamples[i];
        lua_createtable(inState, 0, 5);
        lua_pushinteger(inState, (lua_Integer)theSample.mAsked);
        lua_setfield(inState, -2, "asked");
        lua_pushinteger(inState, (lua_Integer)theSample.mPlayed);
        lua_setfield(inState, -2, "played");
        lua_pushinteger(inState, (lua_Integer)theSample.mReplaced);
        lua_setfield(inState, -2, "replaced");
        lua_pushinteger(inState, (lua_Integer)theSample.mPaused);
        lua_setfield(inState, -2, "paused");
        lua_pushinteger(inState, (lua_Integer)theSample.mDropped);
        lua_setfield(inState, -2, "dropped");
        lua_rawseti(inState, -2, (lua_Integer)theSample.mSampleID);
    }
    lua_setfield(inState, -2, "samples");
    return 1;
}

// ee.mod.use("AoC"): a folder of the mod that holds content of its own (Data, Config) is used on top of the mod's
static int EEModScript_ModUse(lua_State* inState)
{
    std::string theName = luaL_checkstring(inState, 1);
    EEModCheckFirstRun(inState, "ee.mod.use");
    while (!theName.empty() && (theName[theName.size() - 1] == '/' || theName[theName.size() - 1] == '\\'))
        theName.resize(theName.size() - 1);
    if (!EEModScriptNameIsInside(theName))
        return luaL_error(inState, "ee.mod.use takes a folder of the mod's own folder, not \"%s\"", theName.c_str());
    for (size_t i = 0; i < theName.size(); i++) {
        if (theName[i] == '/')
            theName[i] = '\\';
    }
    if ((PlatPathGetAttributes((sRunningMod->mDirectory + theName).c_str()) & PLAT_ATTR_DIRECTORY) == 0 ||
        PlatPathGetAttributes((sRunningMod->mDirectory + theName).c_str()) == PLAT_ATTR_INVALID)
        return luaL_error(inState, "the mod has no folder \"%s\"", theName.c_str());
    for (size_t i = 0; i < sRunningMod->mLayers.size(); i++) {
        if (PlatStrICmp(sRunningMod->mLayers[i].c_str(), theName.c_str()) == 0)
            return 0;
    }
    sRunningMod->mLayers.push_back(theName);
    gModManager.Log("%s: its folder %s is used too", sRunningMod->mFolder.c_str(), theName.c_str());
    EEModReadStrings(*sRunningMod, sRunningMod->mDirectory + theName + "\\");   // (its texts: the next lines name them)
    return 0;
}

// ---- ee.on and the calling of a handler

// ee.on("event", function): the function is called each time the game announces the event, with what the event's
// handler is given (ee/EEModEvents.h). Asked only while the mod's scripts first run: a handler the game calls later
// asks it on one machine and not on another (a presentation handler, the watching player's alone), and the players'
// games would then differ
static int EEModScript_On(lua_State* inState)
{
    const char* theName = luaL_checkstring(inState, 1);
    luaL_checktype(inState, 2, LUA_TFUNCTION);
    if (!EEModScriptIsFirstRun())
        return luaL_error(inState, "ee.on(\"%s\") from a handler: a mod asks for its events while its scripts first "
                          "run, never once they have run", theName);
    if (EEModFindEvent(theName) == NULL) {
        std::string theKnown;
        for (unsigned long i = 0; i < kModEventCount; i++)
            theKnown += std::string(i == 0 ? "" : ", ") + kModEvents[i].mName;
        return luaL_error(inState, "there is no event \"%s\" (the events: %s)", theName, theKnown.c_str());
    }
    lua_pushvalue(inState, 2);
    int theReference = luaL_ref(inState, LUA_REGISTRYINDEX);
    EEModAddHandler(*sRunningMod, theName, NULL, inState, theReference);
    gModManager.Log("%s: listens for %s", sRunningMod->mFolder.c_str(), theName);
    return 0;
}

// ee.command("name", function(player, ...) end): the handler of the mod's command "name", run in the game's tick on
// every machine when a player sends it (ee.ui.send), with the sending player's number and the values it carries
// (ee/EEModCommands.h). A simulation mod's alone, asked while its scripts first run
static int EEModScript_Command(lua_State* inState)
{
    const char* theName = luaL_checkstring(inState, 1);
    luaL_checktype(inState, 2, LUA_TFUNCTION);
    if (!EEModScriptIsFirstRun())
        return luaL_error(inState, "ee.command(\"%s\") from a handler: a mod declares its commands while its scripts "
                          "first run", theName);
    if (!sRunningMod->mIsSimulation)
        return luaL_error(inState, "ee.command(\"%s\"): a cosmetic mod has no commands (it may run on one machine of "
                          "a game and not on another): Kind = simulation in its mod.ini", theName);
    lua_pushvalue(inState, 2);
    const int theReference = luaL_ref(inState, LUA_REGISTRYINDEX);
    std::string theError;
    if (!EEModAddCommand(sRunningMod->mID, theName, inState, theReference, theError)) {
        luaL_unref(inState, LUA_REGISTRYINDEX, theReference);
        return luaL_error(inState, "ee.command(\"%s\"): %s", theName, theError.c_str());
    }
    gModManager.Log("%s: has the command %s", sRunningMod->mFolder.c_str(), theName);
    return 0;
}

void EEModCallCommand(void* inState, int inReference, const std::string& inModID, const char* inLabel, long inPlayer,
                      const std::vector<EEModCommandValue>& inValues)
{
    const EEMod* theMod = gModManager.FindActive(inModID);
    if (theMod == NULL)
        return;
    EEModScriptRun theRun(theMod, inLabel);
    lua_State* theState = (lua_State*)inState;
    const int theTop = lua_gettop(theState);
    lua_rawgeti(theState, LUA_REGISTRYINDEX, inReference);
    lua_pushinteger(theState, (lua_Integer)inPlayer);
    for (size_t i = 0; i < inValues.size(); i++) {
        const EEModCommandValue& theValue = inValues[i];
        if (theValue.mKind == EEModCommandValue::kWhole)
            lua_pushinteger(theState, (lua_Integer)theValue.mValue);
        else if (theValue.mKind == EEModCommandValue::kNumber)
            lua_pushnumber(theState, (lua_Number)theValue.mValue);
        else if (theValue.mKind == EEModCommandValue::kYesNo)
            lua_pushboolean(theState, theValue.mValue != 0.0);
        else
            lua_pushlstring(theState, theValue.mText.data(), theValue.mText.size());
    }
    if (lua_pcall(theState, 1 + (int)inValues.size(), 0, 0) != LUA_OK) {
        const char* theProblem = lua_tostring(theState, -1);
        gModManager.Log("%s: its handler of %s failed: %s", theMod->mFolder.c_str(), inLabel,
                        theProblem != NULL ? theProblem : "?");
    }
    lua_settop(theState, theTop);
}

// A question's whole answer, the range the game takes: its long as the original has it, 32 bits, on every platform (a
// long of 64 bits would take answers a long of 32 refuses, and the players of one game would differ)
static const lua_Integer kWholeAnswerLeast = -2147483647 - 1;
static const lua_Integer kWholeAnswerMost = 2147483647;

void EEModCallScript(const EEModHandler& inHandler, const char* inName, EEModScriptCall& ioCall)
{
    const EEMod* theMod = gModManager.FindActive(inHandler.mModID);
    if (theMod == NULL)
        return;
    EEModScriptRun theRun(theMod, inName);
    lua_State* theState = (lua_State*)inHandler.mState;
    int theTop = lua_gettop(theState);
    lua_rawgeti(theState, LUA_REGISTRYINDEX, inHandler.mReference);
    for (unsigned long i = 0; i < ioCall.mCount; i++) {
        if (ioCall.mIsNil[i])
            lua_pushnil(theState);
        else if (ioCall.mKinds[i] == EEModScriptCall::kNumber)
            lua_pushnumber(theState, (lua_Number)ioCall.mArguments[i]);
        else if (ioCall.mKinds[i] == EEModScriptCall::kYesNo)
            lua_pushboolean(theState, ioCall.mArguments[i] != 0.0);
        else
            lua_pushinteger(theState, (lua_Integer)ioCall.mArguments[i]);
    }
    int theCount = (int)ioCall.mCount;
    if (ioCall.mAnswerKind == EEModScriptCall::kWhole) {
        lua_pushinteger(theState, (lua_Integer)ioCall.mAnswer);
        theCount++;
    } else if (ioCall.mAnswerKind == EEModScriptCall::kNumber) {
        lua_pushnumber(theState, (lua_Number)ioCall.mAnswer);
        theCount++;
    } else if (ioCall.mAnswerKind == EEModScriptCall::kYesNo) {
        lua_pushboolean(theState, ioCall.mAnswer != 0.0);
        theCount++;
    }
    const char* theProblem = NULL;
    if (lua_pcall(theState, theCount, ioCall.mAnswerKind == EEModScriptCall::kNoAnswer ? 0 : 1, 0) != LUA_OK) {
        theProblem = lua_tostring(theState, -1);
        if (theProblem == NULL)
            theProblem = "?";
    } else if (ioCall.mAnswerKind != EEModScriptCall::kNoAnswer && !lua_isnil(theState, -1)) {
        // (a question: its answer is the handler's return; nothing returned leaves the answer as it was. A number
        // only: lua_tointegerx and lua_tonumberx would take a text of digits, "5", too)
        int theIsNumber = 0;
        const bool theIsNumberType = lua_type(theState, -1) == LUA_TNUMBER;
        if (ioCall.mAnswerKind == EEModScriptCall::kWhole) {
            lua_Integer theWhole = theIsNumberType ? lua_tointegerx(theState, -1, &theIsNumber) : 0;
            if (!theIsNumber)
                theProblem = "it answered something that is not a whole number";
            else if (theWhole < kWholeAnswerLeast || theWhole > kWholeAnswerMost)
                theProblem = "it answered a whole number outside the range the game takes";
            else
                ioCall.mAnswer = (double)theWhole;
        } else if (ioCall.mAnswerKind == EEModScriptCall::kNumber) {
            lua_Number theNumber = theIsNumberType ? lua_tonumberx(theState, -1, &theIsNumber) : 0;
            if (!theIsNumber)
                theProblem = "it answered something that is not a number";
            else if (!(theNumber >= -FLT_MAX && theNumber <= FLT_MAX))
                theProblem = "it answered a number too large for the game, or not a number";
            else
                ioCall.mAnswer = (double)theNumber;
        } else if (lua_isboolean(theState, -1)) {
            ioCall.mAnswer = lua_toboolean(theState, -1) ? 1.0 : 0.0;
        } else {
            theProblem = "it answered something that is not true or false";
        }
    }
    if (theProblem != NULL)
        gModManager.Log("%s: its handler of %s failed: %s", theMod->mFolder.c_str(), inName, theProblem);
    lua_settop(theState, theTop);
}

// ---- ee.ui: what a mod adds to the game's screens (ee/EEModUI.h)
//
// While the scripts first run: ee.ui.form, control, alert and top_button make what a screen shows (as the kinds'
// blocks do, given what tells them apart), and ee.ui.on keeps a handler. Every other ee.ui function only from a
// handler of ee.ui.on: it changes or reads what is on this machine's screen, and gives back true when it changed it,
// false (nil for what it reads) when the control's form is not open (its form's "open" handler sets it then).
// A text: a control's (ee.ui.text, a line control's tip) is a string's key, shown in the player's language (a mod's
// Strings\<language>.txt); an art layer's text and tip are the text itself, made by its handler with ee.ui.format.
// A texture is named as a row names one, "textures\\name", or by its name alone.

// The name ee.ui's handlers run under (sRunningEvent): what tells their calls from every other handler's
static const char* const kUIHandlerName = "ee.ui";

// What changes a screen (inWhat): a Lua error but from a handler of ee.ui.on. The screens are the interface's, on its
// own thread; a handler of the simulation's runs on the physics thread
static void EEModCheckUIHandler(lua_State* inState, const char* inWhat)
{
    // (the scenario editor's events are the interface's too: ee/EEModEvents.h)
    if (sRunningEvent != kUIHandlerName && (sRunningEvent == NULL || !EEModIsEditorEvent(sRunningEvent)))
        luaL_error(inState, "%s: only from a handler of ee.ui.on or of a scenario editor's event (a screen is the "
                   "interface's, on its own thread)", inWhat);
}

void EEModCallUIHandler(const EEModUIHandler& inHandler, const EEModUIEventValue& inValue)
{
    const EEMod* theMod = gModManager.FindActive(inHandler.mModID);
    if (theMod == NULL)
        return;
    EEModOutsideSimulation theOutside;
    EEModScriptRun theRun(theMod, kUIHandlerName);
    lua_State* theState = (lua_State*)inHandler.mState;
    const int theTop = lua_gettop(theState);
    lua_rawgeti(theState, LUA_REGISTRYINDEX, inHandler.mReference);
    lua_pushstring(theState, inHandler.mTarget.c_str());
    lua_pushstring(theState, inHandler.mWhat.c_str());
    if (inValue.mKind == EEModUIEventValue::kText)
        lua_pushlstring(theState, inValue.mText.data(), inValue.mText.size());
    else if (inValue.mKind == EEModUIEventValue::kWhole)
        lua_pushinteger(theState, inValue.mWhole);
    else
        lua_pushnil(theState);
    if (lua_pcall(theState, 3, 0, 0) != LUA_OK) {
        const char* theProblem = lua_tostring(theState, -1);
        gModManager.Log("%s: its handler of ee.ui.on(\"%s\", \"%s\") failed: %s", theMod->mFolder.c_str(),
                        inHandler.mTarget.c_str(), inHandler.mWhat.c_str(), theProblem != NULL ? theProblem : "?");
    }
    lua_settop(theState, theTop);
}

// kind "Name" (block): the kind's block (the argument inBlock) on the thing of that name, as the script's own line
// would be (inKind: the kind's word)
static void EEModUIKindBlock(lua_State* inState, const char* inKind, const char* inName, int inBlock)
{
    lua_getfield(inState, LUA_REGISTRYINDEX, (std::string(kKindRegistry) + inKind).c_str());
    lua_pushstring(inState, inName);
    lua_call(inState, 1, 1);
    lua_pushvalue(inState, inBlock);
    lua_call(inState, 1, 1);
    lua_pop(inState, 1);
}

// ee.ui.form("Name", { based_on = "Form", ... }): a new form, a copy of another with its own id, no controls and
// copies of the other's backgrounds
static int EEModScript_UIForm(lua_State* inState)
{
    const char* theName = luaL_checkstring(inState, 1);
    luaL_checktype(inState, 2, LUA_TTABLE);
    EEModCheckFirstRun(inState, "ee.ui.form");
    lua_getfield(inState, 2, kBasedOn);
    if (lua_type(inState, -1) != LUA_TSTRING)
        return luaL_error(inState, "ee.ui.form(\"%s\"): %s names the form it is a copy of", theName, kBasedOn);
    const std::string theSource = lua_tostring(inState, -1);
    lua_pop(inState, 1);
    EEModUIKindBlock(inState, "form", theName, 2);
    std::string theError;
    if (!EEModUIMakeForm(theName, theSource, theError))
        return luaL_error(inState, "ee.ui.form(\"%s\"): %s", theName, theError.c_str());
    gModManager.Log("%s: ee.ui.form(\"%s\"), a copy of \"%s\"", sRunningMod->mFolder.c_str(), theName,
                    theSource.c_str());
    return 0;
}

static long EEModUIButtonOf(lua_State* inState, int inIndex, const char* inWhat, const char* inName);

// The list of inCount numbers at inIndex into outValues -> false when it is not one
static bool EEModUINumbers(lua_State* inState, int inIndex, float* outValues, int inCount)
{
    if (!lua_istable(inState, inIndex) || (int)lua_rawlen(inState, inIndex) != inCount)
        return false;
    for (int i = 0; i < inCount; i++) {
        const int theType = lua_rawgeti(inState, inIndex, i + 1);
        outValues[i] = (float)lua_tonumber(inState, -1);
        lua_pop(inState, 1);
        if (theType != LUA_TNUMBER)
            return false;
    }
    return true;
}

// The numbers {a, b, ...} of the table at the top of the stack's field inField into outValues (inCount of them; none:
// left as they are)
static void EEModUIArtNumbers(lua_State* inState, const char* inField, float* outValues, int inCount,
                              const char* inWhat, const char* inName)
{
    lua_getfield(inState, -1, inField);
    if (!lua_isnil(inState, -1) && !EEModUINumbers(inState, lua_gettop(inState), outValues, inCount))
        luaL_error(inState, "%s(\"%s\"): a layer's %s is %d numbers", inWhat, inName, inField, inCount);
    lua_pop(inState, 1);
}

// Whether the table at the top of the stack has the field inField
static bool EEModUIHasField(lua_State* inState, const char* inField)
{
    const bool theHas = lua_getfield(inState, -1, inField) != LUA_TNIL;
    lua_pop(inState, 1);
    return theHas;
}

// A texture's name as the game's rows give it ("textures\\name"): a name alone is in the textures folder
static std::string EEModUITexturePath(const char* inName)
{
    static const char kFolder[] = "textures\\";
    if (PlatStrNICmp(inName, kFolder, sizeof(kFolder) - 1) == 0)
        return inName;
    return std::string(kFolder) + inName;
}

// The number of the table at the top of the stack's field inField, if it has one
static void EEModUIArtNumber(lua_State* inState, const char* inField, float& ioValue, const char* inWhat,
                             const char* inName)
{
    lua_getfield(inState, -1, inField);
    if (!lua_isnil(inState, -1)) {
        if (!lua_isnumber(inState, -1))
            luaL_error(inState, "%s(\"%s\"): a layer's %s is a number", inWhat, inName, inField);
        ioValue = (float)lua_tonumber(inState, -1);
    }
    lua_pop(inState, 1);
}

// The string field inField of the table at the top of the stack, if it has one
static void EEModUIArtString(lua_State* inState, const char* inField, std::string& outValue, const char* inWhat,
                             const char* inName)
{
    lua_getfield(inState, -1, inField);
    if (!lua_isnil(inState, -1)) {
        if (lua_type(inState, -1) != LUA_TSTRING && lua_type(inState, -1) != LUA_TNUMBER)
            luaL_error(inState, "%s(\"%s\"): a layer's %s is a text", inWhat, inName, inField);
        outValue = lua_tostring(inState, -1);
    }
    lua_pop(inState, 1);
}

// The layers of art {{texture = "name", rect = {l, t, r, b}, at = {x, y}, size = {w, h}, ...}, ...} at inIndex
// (include/ee/EEModUI.h: EEModUIArtLayer). A layer names a texture and its rectangle, or a picture (as ee.ui.picture
// takes one), or is a text (text = "...", in its color) or an area (area = "name", its size; tip = "..." shown under
// the pointer); at is where its top left goes in the control (none: its top left); size its width and height (none:
// the rectangle's). Optional: name (for ee.ui.fill), color {r, g, b}, opacity, saturation, fill, round
static std::vector<EEModUIArtLayer> EEModUIArtLayers(lua_State* inState, int inIndex, const char* inWhat,
                                                     const char* inName)
{
    std::vector<EEModUIArtLayer> theLayers;
    if (inIndex < 0)
        inIndex = lua_gettop(inState) + inIndex + 1;
    if (!lua_istable(inState, inIndex))
        luaL_error(inState, "%s(\"%s\"): art is a list of layers", inWhat, inName);
    const int theCount = (int)lua_rawlen(inState, inIndex);
    for (int i = 1; i <= theCount; i++) {
        lua_rawgeti(inState, inIndex, i);
        if (!lua_istable(inState, -1))
            luaL_error(inState, "%s(\"%s\"): art is a list of layers, each a table", inWhat, inName);
        EEModUIArtLayer theLayer;
        EEModUIArtString(inState, "name", theLayer.mName, inWhat, inName);
        EEModUIArtString(inState, "text", theLayer.mText, inWhat, inName);
        EEModUIArtString(inState, "area", theLayer.mArea, inWhat, inName);
        EEModUIArtString(inState, "tip", theLayer.mTip, inWhat, inName);
        std::string theTexture;
        EEModUIArtString(inState, "texture", theTexture, inWhat, inName);
        const bool theHasPicture = EEModUIHasField(inState, "picture");
        const int theKinds = !theLayer.mText.empty() + !theLayer.mArea.empty() + !theTexture.empty() + theHasPicture;
        if (theKinds != 1)
            luaL_error(inState, "%s(\"%s\"): a layer is one of a texture (texture = \"name\"), a picture, a text or an "
                       "area", inWhat, inName);
        const char* theNeeds = NULL;
        if (!theTexture.empty()) {
            theLayer.mTexture = EEModUITexturePath(theTexture.c_str());
            if (!EEModUIHasField(inState, "rect"))
                theNeeds = "a layer of a texture has its rect, {left, top, right, bottom}";
            EEModUIArtNumbers(inState, "rect", theLayer.mRect, 4, inWhat, inName);
        } else if (theHasPicture) {
            lua_getfield(inState, -1, "picture");
            theLayer.mButton = EEModUIButtonOf(inState, lua_gettop(inState), inWhat, inName);
            lua_pop(inState, 1);
            if (!EEModUIHasField(inState, "size"))
                theNeeds = "a layer of a picture has its size, {width, height}";
        } else if (!theLayer.mArea.empty() && !EEModUIHasField(inState, "size"))
            theNeeds = "an area has its size, {width, height}";
        if (theNeeds != NULL)
            luaL_error(inState, "%s(\"%s\"): %s", inWhat, inName, theNeeds);
        EEModUIArtNumbers(inState, "at", theLayer.mAt, 2, inWhat, inName);
        EEModUIArtNumbers(inState, "size", theLayer.mSize, 2, inWhat, inName);
        EEModUIArtNumbers(inState, "color", theLayer.mColor, 3, inWhat, inName);
        EEModUIArtNumber(inState, "opacity", theLayer.mOpacity, inWhat, inName);
        EEModUIArtNumber(inState, "saturation", theLayer.mSaturation, inWhat, inName);
        EEModUIArtNumber(inState, "fill", theLayer.mFill, inWhat, inName);
        lua_getfield(inState, -1, "round");
        theLayer.mIsRound = lua_toboolean(inState, -1) != 0;
        lua_pop(inState, 1);
        theLayers.push_back(theLayer);
        lua_pop(inState, 1);
    }
    return theLayers;
}

// ee.ui.control("Name", { based_on = "Control", form = "Form", ... }): a new control, a copy of another, on the form
// named (else its source's), at a free place of it and with an id of its own. form is where it goes, not a field
static int EEModScript_UIControl(lua_State* inState)
{
    const char* theName = luaL_checkstring(inState, 1);
    luaL_checktype(inState, 2, LUA_TTABLE);
    EEModCheckFirstRun(inState, "ee.ui.control");
    std::string theForm;
    bool theHasArt = false;
    std::vector<EEModUIArtLayer> theArt;
    EEModUIArtOptions theArtOptions;
    lua_newtable(inState);
    const int theBlock = lua_gettop(inState);
    lua_pushnil(inState);
    while (lua_next(inState, 2) != 0) {
        if (lua_type(inState, -2) == LUA_TSTRING && strcmp(lua_tostring(inState, -2), "form") == 0) {
            if (lua_type(inState, -1) != LUA_TSTRING)
                return luaL_error(inState, "ee.ui.control(\"%s\"): form is a form's name", theName);
            theForm = lua_tostring(inState, -1);
            lua_pop(inState, 1);
            continue;
        }
        if (lua_type(inState, -2) == LUA_TSTRING && strcmp(lua_tostring(inState, -2), "art") == 0) {
            theArt = EEModUIArtLayers(inState, -1, "ee.ui.control", theName);
            // its options, the art table's named fields: pixels (its layers in the screen's pixels), wheel (the
            // slider the mouse wheel moves over it)
            lua_getfield(inState, -1, "pixels");
            theArtOptions.mIsPixels = lua_toboolean(inState, -1) != 0;
            lua_pop(inState, 1);
            lua_getfield(inState, -1, "wheel");
            if (!lua_isnil(inState, -1)) {
                if (lua_type(inState, -1) != LUA_TSTRING)
                    return luaL_error(inState, "ee.ui.control(\"%s\"): art's wheel is a slider's name", theName);
                theArtOptions.mWheel = lua_tostring(inState, -1);
            }
            lua_pop(inState, 1);
            theHasArt = true;
            lua_pop(inState, 1);
            continue;
        }
        lua_pushvalue(inState, -2);
        lua_insert(inState, -2);
        lua_settable(inState, theBlock);
    }
    if (theHasArt) {   // the art control (include/ee/EEModUI.h)
        lua_pushinteger(inState, (lua_Integer)kModUIArtControl);
        lua_setfield(inState, theBlock, "control_type");
    }
    EEModUIKindBlock(inState, "control", theName, theBlock);
    std::string theError;
    if (!EEModUIPlaceControl(theName, theForm, theError))
        return luaL_error(inState, "ee.ui.control(\"%s\"): %s", theName, theError.c_str());
    if (theHasArt)
        EEModUISetArtDefine(theName, theArtOptions, theArt);
    return 0;
}

// ee.ui.on("Control or form", "click", function(name, what, value) ... end): a handler of a control's event or a
// form's ("open", "close", "command": a command of the mod has run, "tick": the game ran a tick while the form is
// open), run on this machine's interface when it comes. value: an art control's "click", the area clicked (nil: the
// control outside its areas); a slider's "changed", its value; else nil. Its event is written once every script has
// run, so the control or form may be made after it
static int EEModScript_UIOn(lua_State* inState)
{
    const char* theTarget = luaL_checkstring(inState, 1);
    const char* theWhat = luaL_checkstring(inState, 2);
    luaL_checktype(inState, 3, LUA_TFUNCTION);
    EEModCheckFirstRun(inState, "ee.ui.on");
    EEModUIHandler theHandler;
    std::string theError;
    if (!EEModUIFindTrigger(theWhat, theHandler.mIsForm, theHandler.mTrigger, theError))
        return luaL_error(inState, "ee.ui.on(\"%s\", \"%s\"): %s", theTarget, theWhat, theError.c_str());
    if (strcmp(theWhat, "command") == 0 && !sRunningMod->mIsSimulation)
        return luaL_error(inState, "ee.ui.on(\"%s\", \"command\"): a cosmetic mod has no commands (ee.command): "
                          "Kind = simulation in its mod.ini", theTarget);
    theHandler.mModID = sRunningMod->mID;
    theHandler.mState = inState;
    theHandler.mTarget = theTarget;
    theHandler.mWhat = theWhat;
    lua_pushvalue(inState, 3);
    theHandler.mReference = luaL_ref(inState, LUA_REGISTRYINDEX);
    EEModUIAddHandler(theHandler);
    return 0;
}

// What an ee.ui function that changes the screen gives back: true when done; false when its form is not open
// (outError empty); a Lua error with outError
static int EEModUIAnswer(lua_State* inState, bool inDone, const std::string& inError, const char* inWhat,
                         const char* inName)
{
    if (!inDone && !inError.empty())
        return luaL_error(inState, "%s(\"%s\"): %s", inWhat, inName, inError.c_str());
    lua_pushboolean(inState, inDone);
    return 1;
}

// ee.ui.open("Form"): the form shown over the screens open -> true
// ee.ui.open("Form", { pause = true }): and a single-player game paused while it is open, as the civilization builder
// pauses it (EEModUIOpen)
static int EEModScript_UIOpen(lua_State* inState)
{
    const char* theForm = luaL_checkstring(inState, 1);
    EEModCheckUIHandler(inState, "ee.ui.open");
    bool thePause = false;
    if (!lua_isnoneornil(inState, 2)) {
        luaL_checktype(inState, 2, LUA_TTABLE);
        lua_getfield(inState, 2, "pause");
        thePause = lua_toboolean(inState, -1) != 0;
        lua_pop(inState, 1);
    }
    std::string theError;
    return EEModUIAnswer(inState, EEModUIOpen(theForm, thePause, theError), theError, "ee.ui.open", theForm);
}

// ee.ui.close("Form"): the form closed -> true, false when it is not the one in front
static int EEModScript_UIClose(lua_State* inState)
{
    const char* theForm = luaL_checkstring(inState, 1);
    EEModCheckUIHandler(inState, "ee.ui.close");
    std::string theError;
    return EEModUIAnswer(inState, EEModUIClose(theForm, theError), theError, "ee.ui.close", theForm);
}

// The switch an ee.ui function takes at inIndex: true, false, or left out for true (shown, blinking, on, raised)
static bool EEModUISwitch(lua_State* inState, int inIndex)
{
    return lua_isnone(inState, inIndex) || lua_toboolean(inState, inIndex) != 0;
}

// ee.ui.show / blink: a control switched (inSwitch, EEModUIShow or EEModUIBlink) -> true when it was changed, false
// when its form is not open
static int EEModScript_UISwitchControl(lua_State* inState, const char* inWhat,
                                       bool (*inSwitch)(const std::string&, bool, std::string&))
{
    const char* theControl = luaL_checkstring(inState, 1);
    EEModCheckUIHandler(inState, inWhat);
    std::string theError;
    return EEModUIAnswer(inState, inSwitch(theControl, EEModUISwitch(inState, 2), theError), theError, inWhat,
                         theControl);
}

static int EEModScript_UIShow(lua_State* inState)
{
    return EEModScript_UISwitchControl(inState, "ee.ui.show", EEModUIShow);
}

static int EEModScript_UIBlink(lua_State* inState)
{
    return EEModScript_UISwitchControl(inState, "ee.ui.blink", EEModUIBlink);
}

// The text of the string whose key is at inIndex, in the player's language, with the values after it filled in
// (EEModUIFormat) -> UTF-8. A text of this machine's language: the screens' alone, never the game's values
static std::string EEModScript_UIFormatted(lua_State* inState, int inIndex, const char* inWhat)
{
    const char* theKey = luaL_checkstring(inState, inIndex);
    std::vector<std::string> theValues;
    const int theTop = lua_gettop(inState);
    for (int i = inIndex + 1; i <= theTop; i++) {
        if (lua_type(inState, i) != LUA_TSTRING && lua_type(inState, i) != LUA_TNUMBER)
            luaL_error(inState, "%s(\"%s\"): a value filled into a text is a text or a number, not a %s", inWhat,
                       theKey, luaL_typename(inState, i));
        // (a number that is whole shows as one: 2, not 2.0)
        const lua_Number theNumber = lua_tonumber(inState, i);
        if (lua_type(inState, i) == LUA_TNUMBER && !lua_isinteger(inState, i) && theNumber == std::floor(theNumber)
            && std::fabs(theNumber) < 1e15) {
            theValues.push_back(std::to_string((long long)theNumber));
            continue;
        }
        size_t theLength = 0;
        const char* theValue = luaL_tolstring(inState, i, &theLength);
        theValues.push_back(std::string(theValue, theLength));
        lua_pop(inState, 1);
    }
    std::string theText, theError;
    if (!EEModUIFormat(theKey, theValues, theText, theError))
        luaL_error(inState, "%s(\"%s\"): %s", inWhat, theKey, theError.c_str());
    return theText;
}

// ee.ui.text("Control", "key", ...): the control shows the string of that key in the player's language, {1}, {2} ...
// in it the values given (EEModUIFormat) -> true, false when its form is not open
static int EEModScript_UIText(lua_State* inState)
{
    const char* theControl = luaL_checkstring(inState, 1);
    EEModCheckUIHandler(inState, "ee.ui.text");
    const std::string theText = EEModScript_UIFormatted(inState, 2, "ee.ui.text");
    std::string theError;
    return EEModUIAnswer(inState, EEModUISetText(theControl, theText, theError), theError, "ee.ui.text", theControl);
}

// ee.ui.format("key", ...): the string of that key in the player's language with the values filled in, a text to
// fill into another (a list of names, a tech's name in a sentence)
static int EEModScript_UIFormat(lua_State* inState)
{
    EEModCheckUIHandler(inState, "ee.ui.format");
    const std::string theText = EEModScript_UIFormatted(inState, 1, "ee.ui.format");
    lua_pushlstring(inState, theText.data(), theText.size());
    return 1;
}

// ee.ui.group("Form", 1, true): a group of the form's controls switched on or off (EEModUIGroup) -> true
static int EEModScript_UIGroup(lua_State* inState)
{
    const char* theForm = luaL_checkstring(inState, 1);
    const lua_Integer theGroup = luaL_checkinteger(inState, 2);
    EEModCheckUIHandler(inState, "ee.ui.group");
    if (theGroup < 0 || theGroup > INT32_MAX)
        return luaL_error(inState, "ee.ui.group(\"%s\"): a group is 0 or above", theForm);
    std::string theError;
    return EEModUIAnswer(inState, EEModUIGroup(theForm, (long)theGroup, EEModUISwitch(inState, 3), theError),
                         theError, "ee.ui.group", theForm);
}

// The button whose picture the value at inIndex names: a unit's, a technology's (its mButton) or a button's (its row or
// its number)
static long EEModUIButtonOf(lua_State* inState, int inIndex, const char* inWhat, const char* inName)
{
    if (lua_isinteger(inState, inIndex) && lua_tointeger(inState, inIndex) >= 0
        && lua_tointeger(inState, inIndex) <= INT32_MAX)
        return (long)lua_tointeger(inState, inIndex);
    EEModScriptRow* theRow = (EEModScriptRow*)luaL_testudata(inState, inIndex, kRowType);
    if (theRow == NULL)
        luaL_error(inState, "%s(\"%s\"): a picture is a unit, a technology, a button or a button's number", inWhat,
                   inName);
    const long theIndex = EEModCheckRow(inState, theRow->mTable, theRow->mSerial);
    const std::string& theTable = theRow->mTable->GetName();
    if (PlatStrICmp(theTable.c_str(), "dbbuttons") == 0)
        return theIndex;
    if (PlatStrICmp(theTable.c_str(), "dbobjects") == 0 || PlatStrICmp(theTable.c_str(), "dbtechtree") == 0)
        return EEModEpochField(inState, theRow->mTable, theIndex, "mButton");
    luaL_error(inState, "%s(\"%s\"): a unit, a technology or a button has a picture, not a row of %s", inWhat, inName,
               theTable.c_str());
    return -1;
}

// ee.ui.picture("Image", unit "b  Granary"): an image control shows the game's picture of a unit, a technology
// (technology "Granary") or a button (button "Name", or its number): the button its mButton names, as the game shows
// it on its own buttons (EEModUIPicture) -> true, false when the control's form is not open
static int EEModScript_UIPicture(lua_State* inState)
{
    const char* theControl = luaL_checkstring(inState, 1);
    EEModCheckUIHandler(inState, "ee.ui.picture");
    const long theButton = EEModUIButtonOf(inState, 2, "ee.ui.picture", theControl);
    std::string theError;
    return EEModUIAnswer(inState, EEModUIPicture(theControl, theButton, theError), theError, "ee.ui.picture", theControl);
}

// ee.ui.art("Control", {layer, ...}, "part"): an art control's layers replaced (as ee.ui.control's art): all of them,
// or with a part only that part's (the new ones in its place, else after the rest: drawn over what is before it)
// -> true, false when its form is not open. The art's options (pixels, wheel) are the control's, given once by
// ee.ui.control
static int EEModScript_UIArt(lua_State* inState)
{
    const char* theControl = luaL_checkstring(inState, 1);
    const char* thePart = luaL_optstring(inState, 3, "");
    EEModCheckUIHandler(inState, "ee.ui.art");
    luaL_checktype(inState, 2, LUA_TTABLE);
    lua_pushvalue(inState, 2);
    if (EEModUIHasField(inState, "pixels") || EEModUIHasField(inState, "wheel"))
        return luaL_error(inState, "ee.ui.art(\"%s\"): pixels and wheel are the control's, given by ee.ui.control",
                          theControl);
    lua_pop(inState, 1);
    const std::vector<EEModUIArtLayer> theLayers = EEModUIArtLayers(inState, 2, "ee.ui.art", theControl);
    std::string theError;
    return EEModUIAnswer(inState, EEModUISetArt(theControl, theLayers, thePart, theError), theError, "ee.ui.art", theControl);
}

// ee.ui.fill("Control", "layer", 0.4, "part"): the part of an art control's layer of that name drawn, from its left,
// the art's right end at its edge (a bar's tip goes with it); the layers of that name in the part given (ee.ui.art),
// or in the whole art -> true, false when its form is not open
static int EEModScript_UIFill(lua_State* inState)
{
    const char* theControl = luaL_checkstring(inState, 1);
    const char* theLayer = luaL_checkstring(inState, 2);
    const float theFill = (float)luaL_checknumber(inState, 3);
    const char* thePart = luaL_optstring(inState, 4, "");
    EEModCheckUIHandler(inState, "ee.ui.fill");
    std::string theError;
    return EEModUIAnswer(inState, EEModUIFill(theControl, theLayer, thePart, theFill, theError), theError, "ee.ui.fill", theControl);
}

// ee.ui.tint("Control", {r, g, b}, saturation): an art control's colour multiplied (nil: as it is) and its saturation
// (1 or none: as it is, 0 grey), over its layers' own -> true, false when its form is not open
static int EEModScript_UITint(lua_State* inState)
{
    const char* theControl = luaL_checkstring(inState, 1);
    EEModCheckUIHandler(inState, "ee.ui.tint");
    float theColor[3] = {1.0f, 1.0f, 1.0f};
    if (!lua_isnoneornil(inState, 2) && !EEModUINumbers(inState, 2, theColor, 3))
        return luaL_error(inState, "ee.ui.tint(\"%s\"): the colour is {r, g, b}, 0 .. 1", theControl);
    const float theSaturation = (float)luaL_optnumber(inState, 3, 1.0);
    std::string theError;
    return EEModUIAnswer(inState, EEModUITint(theControl, theColor, theSaturation, theError), theError, "ee.ui.tint", theControl);
}

// ee.ui.scroll("Control", x, y): an art control's layers moved left by x and up by y (its layers' units; y left out:
// 0) -> true, false when its form is not open
static int EEModScript_UIScroll(lua_State* inState)
{
    const char* theControl = luaL_checkstring(inState, 1);
    const float theX = (float)luaL_checknumber(inState, 2);
    const float theY = (float)luaL_optnumber(inState, 3, 0.0);
    EEModCheckUIHandler(inState, "ee.ui.scroll");
    std::string theError;
    return EEModUIAnswer(inState, EEModUIScroll(theControl, theX, theY, theError), theError, "ee.ui.scroll", theControl);
}

// ee.ui.size("Control"): an art control's width and height in its layers' units, nil when its form is not open
static int EEModScript_UISize(lua_State* inState)
{
    const char* theControl = luaL_checkstring(inState, 1);
    EEModCheckUIHandler(inState, "ee.ui.size");
    std::string theError;
    float theWidth, theHeight;
    if (!EEModUISize(theControl, theWidth, theHeight, theError)) {
        if (!theError.empty())
            return luaL_error(inState, "ee.ui.size(\"%s\"): %s", theControl, theError.c_str());
        lua_pushnil(inState);
        return 1;
    }
    lua_pushnumber(inState, theWidth);
    lua_pushnumber(inState, theHeight);
    return 2;
}

// ee.ui.range("Slider", min, max, value, step): a slider's range, its value (none: min), and what a page or a turn of
// the mouse wheel moves it (none: 1) -> true, false when its form is not open
static int EEModScript_UIRange(lua_State* inState)
{
    const char* theControl = luaL_checkstring(inState, 1);
    const lua_Integer theMin = luaL_checkinteger(inState, 2);
    const lua_Integer theMax = luaL_checkinteger(inState, 3);
    const lua_Integer theValue = luaL_optinteger(inState, 4, theMin);
    const lua_Integer theStep = luaL_optinteger(inState, 5, 1);
    EEModCheckUIHandler(inState, "ee.ui.range");
    if (theMin < 0 || theMax < theMin || theMax > INT32_MAX)
        return luaL_error(inState, "ee.ui.range(\"%s\"): a slider's range is min .. max, 0 <= min <= max <= 2147483647",
                          theControl);
    if (theValue < theMin || theValue > theMax || theStep < 1 || theStep > INT32_MAX)
        return luaL_error(inState, "ee.ui.range(\"%s\"): its value is in its range, its step 1 or more", theControl);
    std::string theError;
    return EEModUIAnswer(inState, EEModUIRange(theControl, (long)theMin, (long)theMax, (long)theValue, (long)theStep, theError), theError, "ee.ui.range", theControl);
}

// ee.ui.value("Slider"): a slider's value, nil when its form is not open. A control of the scenario editor's: a check
// box's or a radio button's true / false, an edit box's text, a list's or a combo box's selected line from 0 (nil for
// none), a slider's value; nil when the editor is not open
static int EEModScript_UIValue(lua_State* inState)
{
    const char* theControl = luaL_checkstring(inState, 1);
    EEModCheckUIHandler(inState, "ee.ui.value");
    EEModUIEditorRead theRead;
    EEModUIReadEditorControl(theControl, theRead);
    if (theRead.mKind != EEModUIEditorRead::kNotEditor) {
        if (theRead.mKind == EEModUIEditorRead::kYesNo)
            lua_pushboolean(inState, theRead.mYes);
        else if (theRead.mKind == EEModUIEditorRead::kText)
            lua_pushlstring(inState, theRead.mText.data(), theRead.mText.size());
        else if (theRead.mKind == EEModUIEditorRead::kWhole)
            lua_pushinteger(inState, theRead.mWhole);
        else
            lua_pushnil(inState);
        return 1;
    }
    std::string theError;
    long theValue;
    if (!EEModUIValue(theControl, theValue, theError)) {
        if (!theError.empty())
            return luaL_error(inState, "ee.ui.value(\"%s\"): %s", theControl, theError.c_str());
        lua_pushnil(inState);
        return 1;
    }
    lua_pushinteger(inState, theValue);
    return 1;
}

// ee.ui.age(): the set of HUD art (1 .. 5, ingamebackground_01 .. _05) the watching player's age shows, nil when
// there is no game or the HUD shows another
static int EEModScript_UIAge(lua_State* inState)
{
    EEModCheckUIHandler(inState, "ee.ui.age");
    const long theAge = EEModUIAge();
    if (theAge == 0)
        lua_pushnil(inState);
    else
        lua_pushinteger(inState, theAge);
    return 1;
}

// The rectangle {left, top, right, bottom} of the field inField of the table inTable (none given: of inDefault, when
// one is given) into the block inBlock's fields inPrefix_left ...
static void EEModUILineRect(lua_State* inState, const char* inWhat, const char* inName, int inTable,
                            const char* inField, const char* inDefault, int inBlock, const char* inPrefix)
{
    static const char* const kSides[4] = {"left", "top", "right", "bottom"};
    if (lua_getfield(inState, inTable, inField) == LUA_TNIL && inDefault != NULL) {
        lua_pop(inState, 1);
        lua_getfield(inState, inTable, inDefault);
    }
    float theRect[4];
    if (!EEModUINumbers(inState, lua_gettop(inState), theRect, 4))
        luaL_error(inState, "%s(\"%s\"): %s is the picture's place on its art, {left, top, right, bottom}, in pixels",
                   inWhat, inName, inField);
    lua_pop(inState, 1);
    for (int theSide = 0; theSide < 4; theSide++) {
        const std::string theField = std::string(inPrefix) + "_" + kSides[theSide];
        lua_pushinteger(inState, (lua_Integer)theRect[theSide]);
        lua_setfield(inState, inBlock, theField.c_str());
    }
}

// ee.ui.alert / ee.ui.top_button: a control of the mod's in a line of the HUD (inLine), a copy of the game's last in
// it, with the mod's art (a texture of its Data\Textures and the picture's place on it, rect; pressed: shown under
// the pointer, else the same as art) and its tip (a key of its strings, or none). A top button's art may be left out:
// the civilization builder's, until the mod has its own
static int EEModScript_UILine(lua_State* inState, const char* inWhat, long inLine)
{
    const char* theName = luaL_checkstring(inState, 1);
    luaL_checktype(inState, 2, LUA_TTABLE);
    EEModCheckFirstRun(inState, inWhat);
    lua_newtable(inState);
    const int theBlock = lua_gettop(inState);
    lua_pushstring(inState, EEModUILineSource(inLine));
    lua_setfield(inState, theBlock, kBasedOn);
    lua_getfield(inState, 2, "art");
    if (lua_type(inState, -1) == LUA_TSTRING) {
        const std::string theArt = EEModUITexturePath(lua_tostring(inState, -1));
        lua_getfield(inState, 2, "pressed_art");
        const std::string thePressed = lua_type(inState, -1) == LUA_TSTRING
            ? EEModUITexturePath(lua_tostring(inState, -1)) : theArt;
        lua_pop(inState, 1);
        lua_pushstring(inState, theArt.c_str());
        lua_setfield(inState, theBlock, "normal_file_name");
        lua_pushstring(inState, thePressed.c_str());
        lua_setfield(inState, theBlock, "pressed_file_name");
        EEModUILineRect(inState, inWhat, theName, 2, "rect", NULL, theBlock, "normal");
        EEModUILineRect(inState, inWhat, theName, 2, "pressed_rect", "rect", theBlock, "pressed");
    } else if (!lua_isnil(inState, -1) || inLine == kModUIAlert)
        return luaL_error(inState, "%s(\"%s\"): art names the texture it shows", inWhat, theName);
    lua_pop(inState, 1);
    lua_getfield(inState, 2, "tip");
    if (lua_isnil(inState, -1)) {
        lua_pop(inState, 1);
        lua_pushinteger(inState, 0);
    }
    lua_setfield(inState, theBlock, "string_table_id");
    lua_pushinteger(inState, inLine == kModUIAlert ? 0 : 1);   // an alert hidden until raised
    lua_setfield(inState, theBlock, "is_visible");
    EEModUIKindBlock(inState, "control", theName, theBlock);
    std::string theError;
    if (!EEModUIPlaceControl(theName, "", theError))
        return luaL_error(inState, "%s(\"%s\"): %s", inWhat, theName, theError.c_str());
    EEModUIAddToLine(inLine, theName, sRunningMod->mID);
    return 0;
}

// ee.ui.alert("Name", { art = "texture", rect = {l, t, r, b}, pressed_art = ..., pressed_rect = ..., tip = "key" }):
// an alert in the line of the game's above the mini map, after the ones made before it (left of them). Hidden until
// raised (ee.ui.raise)
static int EEModScript_UIAlert(lua_State* inState)
{
    return EEModScript_UILine(inState, "ee.ui.alert", kModUIAlert);
}

// ee.ui.top_button("Name", { art = ..., rect = ..., tip = "key" }): a button in the top bar, after the game's on its
// left and the ones made before it (right of them). Always there; ee.ui.on(name, "click") is what it does
static int EEModScript_UITopButton(lua_State* inState)
{
    return EEModScript_UILine(inState, "ee.ui.top_button", kModUITopButton);
}

// ee.ui.raise("Alert", on): an alert of ee.ui.alert raised (on, or none given: shown, blinking) or not (hidden) -> true
static int EEModScript_UIRaise(lua_State* inState)
{
    const char* theAlert = luaL_checkstring(inState, 1);
    EEModCheckUIHandler(inState, "ee.ui.raise");
    std::string theError;
    return EEModUIAnswer(inState, EEModUIRaise(theAlert, EEModUISwitch(inState, 2), theError), theError, "ee.ui.raise",
                         theAlert);
}

// ee.ui.send("name", ...): this machine's player sends the mod's command "name" with up to five values, each a whole
// number, a number, true / false or a text (ee/EEModCommands.h). Its handler (ee.command) runs in a tick to come, on
// every machine of the game -> true; false when the game dropped it (past ten inputs a second, a game of several
// machines paused): nothing runs
static int EEModScript_UISend(lua_State* inState)
{
    const char* theName = luaL_checkstring(inState, 1);
    EEModCheckUIHandler(inState, "ee.ui.send");
    std::vector<EEModCommandValue> theValues;
    const int theTop = lua_gettop(inState);
    for (int i = 2; i <= theTop; i++) {
        EEModCommandValue theValue;
        theValue.mValue = 0.0;
        if (lua_isboolean(inState, i)) {
            theValue.mKind = EEModCommandValue::kYesNo;
            theValue.mValue = lua_toboolean(inState, i) ? 1.0 : 0.0;
        } else if (lua_isinteger(inState, i)) {
            const lua_Integer theWhole = lua_tointeger(inState, i);
            if (theWhole < INT32_MIN || theWhole > INT32_MAX)
                return luaL_error(inState, "ee.ui.send(\"%s\"): a whole number is from -2147483648 to 2147483647",
                                  theName);
            theValue.mKind = EEModCommandValue::kWhole;
            theValue.mValue = (double)theWhole;
        } else if (lua_type(inState, i) == LUA_TNUMBER) {
            const lua_Number theNumber = lua_tonumber(inState, i);
            if (!(theNumber >= -DBL_MAX && theNumber <= DBL_MAX))
                return luaL_error(inState, "ee.ui.send(\"%s\"): a number is finite", theName);
            theValue.mKind = EEModCommandValue::kNumber;
            theValue.mValue = (double)theNumber;
        } else if (lua_type(inState, i) == LUA_TSTRING) {
            size_t theLength = 0;
            const char* theText = lua_tolstring(inState, i, &theLength);
            theValue.mKind = EEModCommandValue::kText;
            theValue.mText.assign(theText, theLength);
        } else
            return luaL_error(inState, "ee.ui.send(\"%s\"): a command carries whole numbers, numbers, true / false "
                              "and texts, not a %s", theName, luaL_typename(inState, i));
        theValues.push_back(theValue);
    }
    std::string theError;
    const bool theSent = EEModSendCommand(sRunningMod->mID, theName, theValues, theError);
    if (!theError.empty())
        return luaL_error(inState, "ee.ui.send(\"%s\"): %s", theName, theError.c_str());
    lua_pushboolean(inState, theSent);
    return 1;
}

// ee.ui.show_item("resources", "iron", false): an item of a list of the HUD shown or hidden on this machine's screen,
// the rest closing up (EEModUIShowItem). The third argument left out: shown -> true
static int EEModScript_UIShowItem(lua_State* inState)
{
    const char* theList = luaL_checkstring(inState, 1);
    const char* theItem = luaL_checkstring(inState, 2);
    EEModCheckUIHandler(inState, "ee.ui.show_item");
    std::string theError;
    if (!EEModUIShowItem(theList, theItem, EEModUISwitch(inState, 3), theError))
        return luaL_error(inState, "ee.ui.show_item(\"%s\", \"%s\"): %s", theList, theItem, theError.c_str());
    lua_pushboolean(inState, 1);
    return 1;
}

// ee.ui.player(): the number of the player this machine watches, nil when no game is in play
static int EEModScript_UIPlayer(lua_State* inState)
{
    EEModCheckUIHandler(inState, "ee.ui.player");
    const long thePlayer = EEModUIWatchingPlayer();
    if (thePlayer < 0)
        lua_pushnil(inState);
    else
        lua_pushinteger(inState, thePlayer);
    return 1;
}

// ---- ee.ui and the scenario editor (ee/EEModUI.h, "the scenario editor"): declarations while the scripts first run

// A number field of the block at inBlock -> inDefault when it is not there; a Lua error when it is not a number
static float EEModUIEditorNumber(lua_State* inState, int inBlock, const char* inField, float inDefault,
                                 const char* inWhat, const char* inName)
{
    float theValue = inDefault;
    if (lua_getfield(inState, inBlock, inField) != LUA_TNIL) {
        if (!lua_isnumber(inState, -1))
            luaL_error(inState, "%s(\"%s\"): %s is a number", inWhat, inName, inField);
        theValue = (float)lua_tonumber(inState, -1);
    }
    lua_pop(inState, 1);
    return theValue;
}

// A string field of the block at inBlock -> "" when it is not there
static std::string EEModUIEditorString(lua_State* inState, int inBlock, const char* inField, const char* inWhat,
                                       const char* inName)
{
    std::string theValue;
    if (lua_getfield(inState, inBlock, inField) != LUA_TNIL) {
        if (lua_type(inState, -1) != LUA_TSTRING)
            luaL_error(inState, "%s(\"%s\"): %s is a string", inWhat, inName, inField);
        theValue = lua_tostring(inState, -1);
    }
    lua_pop(inState, 1);
    return theValue;
}

// The tab of the block's field tab -> -1 when it is not there
static long EEModUIEditorTab(lua_State* inState, int inBlock, const char* inWhat, const char* inName)
{
    const std::string theWord = EEModUIEditorString(inState, inBlock, "tab", inWhat, inName);
    if (theWord.empty())
        return -1;
    const long theTab = EEModUIFindEditorTab(theWord);
    if (theTab < 0)
        luaL_error(inState, "%s(\"%s\"): tab is \"map\", \"elevation\", \"terrain\" or \"units\"", inWhat, inName);
    return theTab;
}

// ee.ui.editor_row("Name", { tab = "terrain", height = 22, gap = 4 }): a row of the tab's band above its bottom
// panel (height: the tab's font's + 4; gap 4), made in the mod's turn of the tab's made walk
static int EEModScript_UIEditorRow(lua_State* inState)
{
    const char* theName = luaL_checkstring(inState, 1);
    luaL_checktype(inState, 2, LUA_TTABLE);
    EEModCheckFirstRun(inState, "ee.ui.editor_row");
    EEModUIEditorRow theRow;
    theRow.mModID = sRunningMod->mID;
    theRow.mName = theName;
    theRow.mTab = EEModUIEditorTab(inState, 2, "ee.ui.editor_row", theName);
    theRow.mHeight = EEModUIEditorNumber(inState, 2, "height", 0.0f, "ee.ui.editor_row", theName);
    theRow.mGap = EEModUIEditorNumber(inState, 2, "gap", 4.0f, "ee.ui.editor_row", theName);
    if (theRow.mHeight < 0.0f || theRow.mGap < 0.0f)
        return luaL_error(inState, "ee.ui.editor_row(\"%s\"): height and gap are 0 or more", theName);
    std::string theError;
    if (!EEModUIAddEditorRow(theRow, theError))
        return luaL_error(inState, "ee.ui.editor_row(\"%s\"): %s", theName, theError.c_str());
    return 0;
}

// ee.ui.editor_control("Name", { kind = "check_box", text = "key", width = 140, height = 18, row = "Row" }) or
// { ..., beside = "units.unit_list", side = "top", gap = 2, along = 0 }: a control of the editor's look (kind
// "button", "check_box", "edit_box", "label", "combo_box" with items = {"key", ...}), made by the editor in the mod's
// turn of its tab's made walk (tab: the row's or the reference's, or tab = ...) and deleted by it
static int EEModScript_UIEditorControl(lua_State* inState)
{
    static const char* const kWhat = "ee.ui.editor_control";
    static const char* const kKinds[5] = {"button", "check_box", "edit_box", "label", "combo_box"};
    const char* theName = luaL_checkstring(inState, 1);
    luaL_checktype(inState, 2, LUA_TTABLE);
    EEModCheckFirstRun(inState, kWhat);
    EEModUIEditorControl theControl;
    theControl.mModID = sRunningMod->mID;
    theControl.mName = theName;
    theControl.mKind = EEModUIEditorString(inState, 2, "kind", kWhat, theName);
    bool theKnown = false;
    for (long i = 0; i < 5; i++)
        theKnown = theKnown || theControl.mKind == kKinds[i];
    if (!theKnown)
        return luaL_error(inState, "%s(\"%s\"): kind is \"button\", \"check_box\", \"edit_box\", \"label\" or "
                          "\"combo_box\"", kWhat, theName);
    theControl.mText = EEModUIEditorString(inState, 2, "text", kWhat, theName);
    theControl.mRow = EEModUIEditorString(inState, 2, "row", kWhat, theName);
    theControl.mBeside = EEModUIEditorString(inState, 2, "beside", kWhat, theName);
    if (theControl.mRow.empty() == theControl.mBeside.empty())
        return luaL_error(inState, "%s(\"%s\"): exactly one of row and beside", kWhat, theName);
    if (!theControl.mBeside.empty()) {
        if (!EEModUIFindSide(EEModUIEditorString(inState, 2, "side", kWhat, theName), theControl.mSide))
            return luaL_error(inState, "%s(\"%s\"): side is \"left\", \"right\", \"top\" or \"bottom\"", kWhat,
                              theName);
    }
    theControl.mTab = EEModUIEditorTab(inState, 2, kWhat, theName);
    theControl.mWidth = EEModUIEditorNumber(inState, 2, "width", 0.0f, kWhat, theName);
    theControl.mHeight = EEModUIEditorNumber(inState, 2, "height", 0.0f, kWhat, theName);
    theControl.mGap = EEModUIEditorNumber(inState, 2, "gap", -1.0f, kWhat, theName);
    theControl.mAlong = EEModUIEditorNumber(inState, 2, "along", 0.0f, kWhat, theName);
    if (!(theControl.mWidth > 0.0f) || theControl.mHeight < 0.0f)
        return luaL_error(inState, "%s(\"%s\"): width is above 0, height 0 or more", kWhat, theName);
    if (lua_getfield(inState, 2, "items") != LUA_TNIL) {
        if (!lua_istable(inState, -1))
            return luaL_error(inState, "%s(\"%s\"): items is a list of string keys", kWhat, theName);
        for (lua_Integer i = 1; lua_rawgeti(inState, -1, i) != LUA_TNIL; i++) {
            if (lua_type(inState, -1) != LUA_TSTRING)
                return luaL_error(inState, "%s(\"%s\"): items is a list of string keys", kWhat, theName);
            theControl.mItems.push_back(lua_tostring(inState, -1));
            lua_pop(inState, 1);
        }
        lua_pop(inState, 1);
    }
    lua_pop(inState, 1);
    std::string theError;
    if (!EEModUIAddEditorControl(theControl, theError))
        return luaL_error(inState, "%s(\"%s\"): %s", kWhat, theName, theError.c_str());
    return 0;
}

// ee.map_size("Enormous", { text = "map_size_enormous", width = 300, height = 300 }): a map size after the game's
// six and the mods' before it (ee/EEModMapSizes.h), in every list of sizes, which the game's generator makes width x
// height tiles (sides of 42 to 500; text: its shown name's string key, else the name). A simulation mod's, while its
// scripts first run
static int EEModScript_MapSize(lua_State* inState)
{
    static const char* const kWhat = "ee.map_size";
    const char* theName = luaL_checkstring(inState, 1);
    luaL_checktype(inState, 2, LUA_TTABLE);
    EEModCheckFirstRun(inState, kWhat);
    const std::string theText = EEModUIEditorString(inState, 2, "text", kWhat, theName);
    const long theWidth = (long)EEModUIEditorNumber(inState, 2, "width", 0.0f, kWhat, theName);
    const long theHeight = (long)EEModUIEditorNumber(inState, 2, "height", 0.0f, kWhat, theName);
    std::string theWhy;
    if (!EEModAddMapSize(*sRunningMod, theName, theText, theWidth, theHeight, true, theWhy))
        return luaL_error(inState, "%s(\"%s\"): %s", kWhat, theName, theWhy.c_str());
    gModManager.Log("%s: adds the map size %s, %ld x %ld tiles", sRunningMod->mFolder.c_str(), theName, theWidth,
                    theHeight);
    return 0;
}

// ee.ui.editor_key("ctrl+f9", "press", function(key, what) end): a key of the scenario editor (what: "press" as it
// goes down, "held" at each later pass while it is down, "release" as it comes up), bound in the mod's turn of
// editor_made. Its handler runs as ee.ui.on's, never while a control has the keyboard
static int EEModScript_UIEditorKey(lua_State* inState)
{
    const char* theWords = luaL_checkstring(inState, 1);
    const char* theWhat = luaL_checkstring(inState, 2);
    luaL_checktype(inState, 3, LUA_TFUNCTION);
    EEModCheckFirstRun(inState, "ee.ui.editor_key");
    EEModUIEditorKey theKey;
    std::string theError;
    if (!EEModUIFindKey(theWords, theKey.mKey, theKey.mModifiers, theError))
        return luaL_error(inState, "ee.ui.editor_key(\"%s\"): %s", theWords, theError.c_str());
    theKey.mHandler.mModID = sRunningMod->mID;
    theKey.mHandler.mState = inState;
    theKey.mHandler.mTarget = theWords;
    theKey.mHandler.mWhat = theWhat;
    theKey.mHandler.mIsForm = false;
    theKey.mHandler.mTrigger = 0;
    lua_pushvalue(inState, 3);
    theKey.mHandler.mReference = luaL_ref(inState, LUA_REGISTRYINDEX);
    if (!EEModUIAddEditorKey(theKey, theError))
        return luaL_error(inState, "ee.ui.editor_key(\"%s\", \"%s\"): %s", theWords, theWhat, theError.c_str());
    return 0;
}

// ee.ui.refill("units.unit_list"): the list filled again, asking editor_unit_listed -> true; false when the editor is
// not open
static int EEModScript_UIRefill(lua_State* inState)
{
    const char* theList = luaL_checkstring(inState, 1);
    EEModCheckUIHandler(inState, "ee.ui.refill");
    std::string theError;
    return EEModUIAnswer(inState, EEModUIRefill(theList, theError), theError, "ee.ui.refill", theList);
}

// ee.ui.create_map(): the Create Map this mod held back (editor_create_map) let go: the mods after it are asked, and
// the map made when none holds it -> true; false when the editor is not open or the mod holds none
static int EEModScript_UICreateMap(lua_State* inState)
{
    EEModCheckUIHandler(inState, "ee.ui.create_map");
    std::string theError;
    return EEModUIAnswer(inState, EEModUICreateMap(theError), theError, "ee.ui.create_map", "");
}

// ee.ui.editor_selection(): the ids of the scenario editor's selected units, in its order; nil when the editor does
// not edit its world
static int EEModScript_UIEditorSelection(lua_State* inState)
{
    EEModCheckUIHandler(inState, "ee.ui.editor_selection");
    std::vector<unsigned long> theUnits;
    if (!EEModUIEditorSelection(theUnits)) {
        lua_pushnil(inState);
        return 1;
    }
    lua_createtable(inState, (int)theUnits.size(), 0);
    for (size_t i = 0; i < theUnits.size(); i++) {
        lua_pushinteger(inState, (lua_Integer)theUnits[i]);
        lua_rawseti(inState, -2, (lua_Integer)i + 1);
    }
    return 1;
}

// ee.ui.editor_unit(id): { x =, y =, facing =, unit_class =, player =, size = } of a unit of the editor's world (size:
// its class's inner collision sphere, what the game's formations space units by); nil when there is none or the
// editor does not edit its world
static int EEModScript_UIEditorUnit(lua_State* inState)
{
    const lua_Integer theID = luaL_checkinteger(inState, 1);
    EEModCheckUIHandler(inState, "ee.ui.editor_unit");
    EEModUIEditorUnit theUnit;
    if (theID < 0 || theID > UINT32_MAX || !EEModUIReadEditorUnit((unsigned long)theID, theUnit)) {
        lua_pushnil(inState);
        return 1;
    }
    lua_createtable(inState, 0, 6);
    lua_pushnumber(inState, theUnit.mX);
    lua_setfield(inState, -2, "x");
    lua_pushnumber(inState, theUnit.mY);
    lua_setfield(inState, -2, "y");
    lua_pushnumber(inState, theUnit.mFacing);
    lua_setfield(inState, -2, "facing");
    lua_pushinteger(inState, theUnit.mUnitClass);
    lua_setfield(inState, -2, "unit_class");
    lua_pushinteger(inState, theUnit.mPlayer);
    lua_setfield(inState, -2, "player");
    lua_pushnumber(inState, theUnit.mSize);
    lua_setfield(inState, -2, "size");
    return 1;
}

// ee.ui.editor_place{ { id = 12, x = 40.5, y = 31, facing = 1.57 }, ... }: the units that can turn put at their places
// on the ground, each facing its yaw, by one action of the editor (editor_action's place_units_at; a unit that cannot
// turn, such as a building, stays where it is) -> true; false when the editor does not edit its world. An id that is
// no unit's or a place off the map is an error (nothing is placed)
static int EEModScript_UIEditorPlace(lua_State* inState)
{
    static const char* const kFields[4] = {"id", "x", "y", "facing"};
    luaL_checktype(inState, 1, LUA_TTABLE);
    EEModCheckUIHandler(inState, "ee.ui.editor_place");
    std::vector<EEModUIUnitPlace> thePlaces;
    for (lua_Integer i = 1; lua_rawgeti(inState, 1, i) != LUA_TNIL; i++) {
        if (!lua_istable(inState, -1))
            return luaL_error(inState, "ee.ui.editor_place: place %d is { id =, x =, y =, facing = }", (int)i);
        lua_Number theValues[4];
        for (int k = 0; k < 4; k++) {
            if (lua_getfield(inState, -1, kFields[k]) != LUA_TNUMBER)
                return luaL_error(inState, "ee.ui.editor_place: place %d has no number %s", (int)i, kFields[k]);
            theValues[k] = lua_tonumber(inState, -1);
            lua_pop(inState, 1);
            if (!(theValues[k] >= -FLT_MAX && theValues[k] <= FLT_MAX))
                return luaL_error(inState, "ee.ui.editor_place: place %d: %s is a finite number", (int)i, kFields[k]);
        }
        if (!(theValues[0] >= 0 && theValues[0] <= UINT32_MAX && theValues[0] == (lua_Number)(lua_Integer)theValues[0]))
            return luaL_error(inState, "ee.ui.editor_place: place %d: id is a unit's id", (int)i);
        EEModUIUnitPlace thePlace;
        thePlace.mUnit = (unsigned long)theValues[0];
        thePlace.mX = (float)theValues[1];
        thePlace.mY = (float)theValues[2];
        thePlace.mFacing = (float)theValues[3];
        thePlaces.push_back(thePlace);
        lua_pop(inState, 1);
    }
    lua_pop(inState, 1);
    std::string theError;
    const bool thePlaced = EEModUIPlaceEditorUnits(thePlaces, theError);
    if (!theError.empty())
        return luaL_error(inState, "ee.ui.editor_place: %s", theError.c_str());
    lua_pushboolean(inState, thePlaced);
    return 1;
}

// ee.ui.string(id): the string of that number in the player's language (a unit class's name_id), "" for none
static int EEModScript_UIString(lua_State* inState)
{
    const lua_Integer theID = luaL_checkinteger(inState, 1);
    EEModCheckUIHandler(inState, "ee.ui.string");
    std::string theText;
    if (theID < INT32_MIN || theID > INT32_MAX || !EEModUIString((long)theID, theText))
        theText.clear();
    lua_pushlstring(inState, theText.data(), theText.size());
    return 1;
}

// ee.ui.scroll_camera(dx, dy): the camera scrolled as the arrow keys scroll it, each -1, 0 or 1 (dx 1 right, dy 1
// up): the directions given count as their keys held, for as long as they are asked again in time (a key bound
// ee.ui.editor_key(..., "held", ...))
static int EEModScript_UIScrollCamera(lua_State* inState)
{
    const lua_Integer theX = luaL_checkinteger(inState, 1);
    const lua_Integer theY = luaL_checkinteger(inState, 2);
    EEModCheckUIHandler(inState, "ee.ui.scroll_camera");
    if (theX < -1 || theX > 1 || theY < -1 || theY > 1)
        return luaL_error(inState, "ee.ui.scroll_camera(%d, %d): dx and dy are each -1, 0 or 1", (int)theX, (int)theY);
    EEModScrollCamera((long)theX, (long)theY);
    return 0;
}

static const luaL_Reg kUIFunctions[] = {
    {"form", EEModScript_UIForm},
    {"control", EEModScript_UIControl},
    {"on", EEModScript_UIOn},
    {"open", EEModScript_UIOpen},
    {"close", EEModScript_UIClose},
    {"text", EEModScript_UIText},
    {"format", EEModScript_UIFormat},
    {"show", EEModScript_UIShow},
    {"blink", EEModScript_UIBlink},
    {"group", EEModScript_UIGroup},
    {"picture", EEModScript_UIPicture},
    {"art", EEModScript_UIArt},
    {"fill", EEModScript_UIFill},
    {"tint", EEModScript_UITint},
    {"age", EEModScript_UIAge},
    {"scroll", EEModScript_UIScroll},
    {"size", EEModScript_UISize},
    {"range", EEModScript_UIRange},
    {"value", EEModScript_UIValue},
    {"alert", EEModScript_UIAlert},
    {"top_button", EEModScript_UITopButton},
    {"raise", EEModScript_UIRaise},
    {"send", EEModScript_UISend},
    {"show_item", EEModScript_UIShowItem},
    {"player", EEModScript_UIPlayer},
    {"editor_row", EEModScript_UIEditorRow},
    {"editor_control", EEModScript_UIEditorControl},
    {"editor_key", EEModScript_UIEditorKey},
    {"refill", EEModScript_UIRefill},
    {"create_map", EEModScript_UICreateMap},
    {"editor_selection", EEModScript_UIEditorSelection},
    {"editor_unit", EEModScript_UIEditorUnit},
    {"editor_place", EEModScript_UIEditorPlace},
    {"string", EEModScript_UIString},
    {"scroll_camera", EEModScript_UIScrollCamera},
    {NULL, NULL}};

// ---- the saved property store: ee.properties (ee/EEModProperties.h)
//
// ee.properties.game, .player and .unit stand for what a field is on (EEModPropertyOn). Called with a block they
// declare fields; .game read or written by a field's name is the game's value; .player[n] and .unit[id] are one
// player's and one unit's values (a handle read and written the same way).

static const char* const kPropertyOnWords[kModPropertyOnCount] = {"game", "player", "unit"};

// ee.properties.game / .player / .unit: what its fields are on
struct EEModScriptProperties {
    long mOn;
};

// ee.properties.unit[id]: one owner's values
struct EEModScriptPropertyOwner {
    long mOn;
    long mOwner;
};

// ee.properties.unit { charge = 0, blessed = false }: fields declared, each with its default, whose type is the
// field's: a whole number (an integer of Lua's: 0), a number (0.0) or true / false. Every field is checked before any
// is declared, in the order of their names
static int EEModScript_PropertiesDeclare(lua_State* inState)
{
    EEModScriptProperties* theKind = (EEModScriptProperties*)luaL_checkudata(inState, 1, kPropertiesType);
    const char* theWord = kPropertyOnWords[theKind->mOn];
    if (!EEModScriptIsFirstRun())
        return luaL_error(inState, "ee.properties.%s { ... } from a handler: a mod declares its saved properties while "
                          "its scripts first run", theWord);
    if (!sRunningMod->mIsSimulation)
        return luaL_error(inState, "ee.properties.%s { ... }: a cosmetic mod keeps nothing in a game, so it declares no "
                          "saved property (Kind = simulation in its mod.ini for a mod that does)", theWord);
    luaL_checktype(inState, 2, LUA_TTABLE);
    std::vector<std::string> theNames;
    lua_pushnil(inState);
    while (lua_next(inState, 2) != 0) {
        lua_pop(inState, 1);
        if (lua_type(inState, -1) != LUA_TSTRING)
            return luaL_error(inState, "ee.properties.%s { ... }: a field is named (name = default), not given by a %s",
                              theWord, luaL_typename(inState, -1));
        theNames.push_back(lua_tostring(inState, -1));
    }
    std::sort(theNames.begin(), theNames.end());
    std::vector<long> theTypes;
    std::vector<double> theDefaults;
    for (size_t i = 0; i < theNames.size(); i++) {
        const char* theName = theNames[i].c_str();
        lua_getfield(inState, 2, theName);
        if (lua_isinteger(inState, -1)) {
            lua_Integer theWhole = lua_tointeger(inState, -1);
            if (theWhole < INT32_MIN || theWhole > INT32_MAX)
                return luaL_error(inState, "ee.properties.%s { %s = ... }: a whole number is from -2147483648 to "
                                  "2147483647", theWord, theName);
            theTypes.push_back(kModPropertyWhole);
            theDefaults.push_back((double)theWhole);
        } else if (lua_type(inState, -1) == LUA_TNUMBER) {
            lua_Number theNumber = lua_tonumber(inState, -1);
            if (!(theNumber >= -DBL_MAX && theNumber <= DBL_MAX))
                return luaL_error(inState, "ee.properties.%s { %s = ... }: a number is finite", theWord, theName);
            theTypes.push_back(kModPropertyNumber);
            theDefaults.push_back((double)theNumber);
        } else if (lua_isboolean(inState, -1)) {
            theTypes.push_back(kModPropertyYesNo);
            theDefaults.push_back(lua_toboolean(inState, -1) ? 1.0 : 0.0);
        } else {
            return luaL_error(inState, "ee.properties.%s { %s = ... }: the default is a whole number, a number or true "
                              "/ false, which is the field's type, not a %s", theWord, theName,
                              luaL_typename(inState, -1));
        }
        lua_pop(inState, 1);
        if (EEModFindProperty(sRunningMod->mID, theKind->mOn, theNames[i]) >= 0)
            return luaL_error(inState, "ee.properties.%s { %s = ... }: the mod declared it already", theWord, theName);
    }
    for (size_t i = 0; i < theNames.size(); i++) {
        std::string theWhy;
        if (EEModDeclareProperty(*sRunningMod, theKind->mOn, theNames[i], theTypes[i], theDefaults[i], true, theWhy) < 0)
            return luaL_error(inState, "ee.properties.%s { %s = ... }: %s", theWord, theNames[i].c_str(), theWhy.c_str());
        gModManager.Log("%s: declares the saved property %s of a %s", sRunningMod->mFolder.c_str(), theNames[i].c_str(),
                        theWord);
    }
    return 0;
}

// The running mod's field named by the argument inName, on inOn -> its number; a Lua error when the mod declared
// none of that name, or when no handler runs: the values are a game's
static long EEModScriptFindProperty(lua_State* inState, long inOn, int inName)
{
    const char* theWord = kPropertyOnWords[inOn];
    if (lua_type(inState, inName) != LUA_TSTRING)
        luaL_error(inState, "a saved property of a %s is named, not given by a %s", theWord,
                   luaL_typename(inState, inName));
    const char* theName = lua_tostring(inState, inName);
    if (sStartingMod != NULL)
        luaL_error(inState, "the saved property %s of a %s: its values are a game's, read and written from a handler",
                   theName, theWord);
    long theField = EEModFindProperty(sRunningMod->mID, inOn, theName);
    if (theField < 0)
        luaL_error(inState, "the mod declared no saved property \"%s\" of a %s (ee.properties.%s { %s = ... })", theName,
                   theWord, theWord, theName);
    return theField;
}

static void EEModPushProperty(lua_State* inState, long inField, long inOwner)
{
    double theValue = EEModGetProperty(inField, inOwner);
    long theType = EEModGetPropertyType(inField);
    if (theType == kModPropertyWhole)
        lua_pushinteger(inState, (lua_Integer)theValue);
    else if (theType == kModPropertyNumber)
        lua_pushnumber(inState, (lua_Number)theValue);
    else
        lua_pushboolean(inState, theValue != 0.0);
}

// The value (the argument inValue) set as the field inField's for inOwner: a Lua error when the field's type does not
// take it, or when the store refuses it (a handler that is not the simulation's)
static void EEModScriptSetProperty(lua_State* inState, long inField, long inOwner, int inValue)
{
    long theType = EEModGetPropertyType(inField);
    double theValue = 0.0;
    if (theType == kModPropertyYesNo) {
        if (!lua_isboolean(inState, inValue))
            luaL_error(inState, "the saved property is true or false, not a %s", luaL_typename(inState, inValue));
        theValue = lua_toboolean(inState, inValue) ? 1.0 : 0.0;
    } else if (lua_type(inState, inValue) != LUA_TNUMBER) {
        luaL_error(inState, "the saved property is a number, not a %s", luaL_typename(inState, inValue));
    } else if (theType == kModPropertyWhole) {
        int theIsWhole = 0;
        lua_Integer theWhole = lua_tointegerx(inState, inValue, &theIsWhole);
        if (!theIsWhole || theWhole < INT32_MIN || theWhole > INT32_MAX)
            luaL_error(inState, "the saved property is a whole number from -2147483648 to 2147483647");
        theValue = (double)theWhole;
    } else {
        theValue = (double)lua_tonumber(inState, inValue);
    }
    std::string theWhy;
    if (!EEModSetProperty(inField, inOwner, theValue, theWhy))
        luaL_error(inState, "%s (the handler of %s)", theWhy.c_str(), sRunningEvent != NULL ? sRunningEvent : "?");
}

// The owner a script names (the argument inArgument): a player's number, a unit's id -> it; a Lua error for anything
// else
static long EEModCheckPropertyOwner(lua_State* inState, long inOn, int inArgument)
{
    int theIsWhole = 0;
    lua_Integer theOwner = 0;
    if (lua_type(inState, inArgument) == LUA_TNUMBER)
        theOwner = lua_tointegerx(inState, inArgument, &theIsWhole);
    if (!theIsWhole || theOwner < INT32_MIN || theOwner > INT32_MAX)
        luaL_error(inState, "ee.properties.%s[...] takes a %s's %s, as its handler is given it, not a %s",
                   kPropertyOnWords[inOn], kPropertyOnWords[inOn], inOn == kModPropertyUnit ? "id" : "number",
                   luaL_typename(inState, inArgument));
    return (long)theOwner;
}

// ee.properties.game.wave: the game's value; ee.properties.unit[id], ee.properties.player[n]: that owner's values
static int EEModScript_PropertiesGet(lua_State* inState)
{
    EEModScriptProperties* theKind = (EEModScriptProperties*)luaL_checkudata(inState, 1, kPropertiesType);
    if (theKind->mOn == kModPropertyGame) {
        EEModPushProperty(inState, EEModScriptFindProperty(inState, theKind->mOn, 2), 0);
        return 1;
    }
    long theOwner = EEModCheckPropertyOwner(inState, theKind->mOn, 2);
    EEModScriptPropertyOwner* theHandle =
        (EEModScriptPropertyOwner*)lua_newuserdatauv(inState, sizeof(EEModScriptPropertyOwner), 0);
    theHandle->mOn = theKind->mOn;
    theHandle->mOwner = theOwner;
    luaL_setmetatable(inState, kPropertyOwnerType);
    return 1;
}

// ee.properties.game.wave = 2
static int EEModScript_PropertiesSet(lua_State* inState)
{
    EEModScriptProperties* theKind = (EEModScriptProperties*)luaL_checkudata(inState, 1, kPropertiesType);
    const char* theWord = kPropertyOnWords[theKind->mOn];
    if (theKind->mOn != kModPropertyGame)
        return luaL_error(inState, "ee.properties.%s[...] = ...: one %s's values are set one by one "
                          "(ee.properties.%s[n].name = value)", theWord, theWord, theWord);
    EEModScriptSetProperty(inState, EEModScriptFindProperty(inState, theKind->mOn, 2), 0, 3);
    return 0;
}

// ee.properties.unit[id].charge
static int EEModScript_PropertyOwnerGet(lua_State* inState)
{
    EEModScriptPropertyOwner* theHandle = (EEModScriptPropertyOwner*)luaL_checkudata(inState, 1, kPropertyOwnerType);
    EEModPushProperty(inState, EEModScriptFindProperty(inState, theHandle->mOn, 2), theHandle->mOwner);
    return 1;
}

// ee.properties.unit[id].charge = 3
static int EEModScript_PropertyOwnerSet(lua_State* inState)
{
    EEModScriptPropertyOwner* theHandle = (EEModScriptPropertyOwner*)luaL_checkudata(inState, 1, kPropertyOwnerType);
    EEModScriptSetProperty(inState, EEModScriptFindProperty(inState, theHandle->mOn, 2), theHandle->mOwner, 3);
    return 0;
}

// ---- a player: ee.player (ee/EEModPlayers.h)

// A player of the game, by its number (ee.player(n))
struct EEModScriptPlayer {
    long mPlayer;
};

// The argument inArgument, a whole number from -2147483648 to 2147483647 (a player's number, a technology's id, a unit
// class) -> it; a Lua error naming inWhat for anything else
static long EEModScriptCheckWhole(lua_State* inState, int inArgument, const char* inWhat)
{
    int theIsWhole = 0;
    lua_Integer theWhole = 0;
    if (lua_type(inState, inArgument) == LUA_TNUMBER)
        theWhole = lua_tointegerx(inState, inArgument, &theIsWhole);
    if (!theIsWhole || theWhole < INT32_MIN || theWhole > INT32_MAX)
        luaL_error(inState, "%s is a whole number, not a %s", inWhat, luaL_typename(inState, inArgument));
    return (long)theWhole;
}

// ee.player(n): the player of that number, as its handler is given it -> nil when the game has none. A player is a
// game's: asked from a handler, never while the mod's scripts first run
static int EEModScript_Player(lua_State* inState)
{
    long thePlayer = EEModScriptCheckWhole(inState, 1, "ee.player(n): a player's number");
    if (EEModScriptIsFirstRun())
        return luaL_error(inState, "ee.player(%d) while the mod's scripts first run: a player is a game's, asked from "
                          "a handler", (int)thePlayer);
    if (!EEModHasPlayer(thePlayer)) {
        lua_pushnil(inState);
        return 1;
    }
    EEModScriptPlayer* theHandle = (EEModScriptPlayer*)lua_newuserdatauv(inState, sizeof(EEModScriptPlayer), 0);
    theHandle->mPlayer = thePlayer;
    luaL_setmetatable(inState, kPlayerType);
    return 1;
}

// A change of the player's (inWhat): a Lua error from a cosmetic mod, which may run on one machine of a game and not on
// another (EEModPlayers refuses the rest itself: a handler that is not the simulation's, the scenario editor)
static void EEModScriptCheckPlayerChange(lua_State* inState, const char* inWhat)
{
    if (!sRunningMod->mIsSimulation)
        luaL_error(inState, "%s: a cosmetic mod changes nothing of a game (Kind = simulation in its mod.ini for a mod "
                   "that does)", inWhat);
}

// The player's technology the argument 2 names (its id): its state -> a Lua error when the player has none of that id
static void EEModScriptTechnologyState(lua_State* inState, const char* inWhat, bool& outIsResearched, bool& outIsShown)
{
    EEModScriptPlayer* theHandle = (EEModScriptPlayer*)luaL_checkudata(inState, 1, kPlayerType);
    long theID = EEModScriptCheckWhole(inState, 2, "a technology's id");
    if (!EEModGetTechnologyState(theHandle->mPlayer, theID, outIsResearched, outIsShown))
        luaL_error(inState, "player:%s(%d): the player has no technology of that id", inWhat, (int)theID);
}

// p:researched(id)
static int EEModScript_PlayerResearched(lua_State* inState)
{
    bool theIsResearched, theIsShown;
    EEModScriptTechnologyState(inState, "researched", theIsResearched, theIsShown);
    lua_pushboolean(inState, theIsResearched);
    return 1;
}

// p:tech_shown(id)
static int EEModScript_PlayerTechShown(lua_State* inState)
{
    bool theIsResearched, theIsShown;
    EEModScriptTechnologyState(inState, "tech_shown", theIsResearched, theIsShown);
    lua_pushboolean(inState, theIsShown);
    return 1;
}

// p:available(id): whether the player may research or build the technology now, as the game's buttons ask it
static int EEModScript_PlayerAvailable(lua_State* inState)
{
    EEModScriptPlayer* theHandle = (EEModScriptPlayer*)luaL_checkudata(inState, 1, kPlayerType);
    long theID = EEModScriptCheckWhole(inState, 2, "a technology's id");
    bool theIsAvailable = false;
    if (!EEModGetTechnologyAvailable(theHandle->mPlayer, theID, theIsAvailable))
        return luaL_error(inState, "player:available(%d): the player has no technology of that id", (int)theID);
    lua_pushboolean(inState, theIsAvailable);
    return 1;
}

// p:hide_tech(id), p:show_tech(id): the scenario editor's switch, with its cascade (ee/EEModPlayers.h)
static int EEModScriptShowTech(lua_State* inState, bool inIsShown)
{
    const char* theWhat = inIsShown ? "player:show_tech()" : "player:hide_tech()";
    EEModScriptPlayer* theHandle = (EEModScriptPlayer*)luaL_checkudata(inState, 1, kPlayerType);
    long theID = EEModScriptCheckWhole(inState, 2, "a technology's id");
    EEModScriptCheckPlayerChange(inState, theWhat);
    std::string theWhy;
    if (!EEModShowTechnology(theHandle->mPlayer, theID, inIsShown, theWhy))
        return luaL_error(inState, "%s of %d: %s (the handler of %s)", theWhat, (int)theID, theWhy.c_str(),
                          sRunningEvent != NULL ? sRunningEvent : "?");
    return 0;
}

static int EEModScript_PlayerHideTech(lua_State* inState)
{
    return EEModScriptShowTech(inState, false);
}

static int EEModScript_PlayerShowTech(lua_State* inState)
{
    return EEModScriptShowTech(inState, true);
}

// p:has_tag(t): whether the player's civilization has the tag (ee/EEModCivilizations.h)
static int EEModScript_PlayerHasTag(lua_State* inState)
{
    EEModScriptPlayer* theHandle = (EEModScriptPlayer*)luaL_checkudata(inState, 1, kPlayerType);
    lua_pushboolean(inState, EEModPlayerHasTag(theHandle->mPlayer, luaL_checkstring(inState, 2)));
    return 1;
}

// The kind of kKinds that holds the table inTable
static unsigned long EEModKindOfTable(const char* inTable)
{
    unsigned long i = 0;
    while (strcmp(kKinds[i].mTable, inTable) != 0)
        i++;
    return i;
}

// The argument inArgument, a unit (its name, unit "Name", or its unit class's number) -> its unit class (the row's
// unit type, the class's place in the game's class table); a Lua error naming inWhat when there is no such unit (a
// number is the callee's to check)
static long EEModScriptUnitClass(lua_State* inState, int inArgument, const char* inWhat)
{
    if (lua_isinteger(inState, inArgument))
        return (long)lua_tointeger(inState, inArgument);
    EEModTable* theTable = EEModKindTable(inState, EEModKindOfTable("dbobjects"));
    long theRow = EEModArgumentRow(inState, inArgument, theTable);
    if (theRow < 0)
        luaL_error(inState, "%s: no unit \"%s\"", inWhat, lua_tostring(inState, inArgument));
    long theType, theCategory;
    EEModUnitKind(inState, theTable, theRow, theType, theCategory);
    return theType;
}

// A change of the player's civilization (p:add_tag, p:give_trait, p:replace_unit), refused -> a Lua error
static int EEModScriptCivilizationRefused(lua_State* inState, const char* inWhat, const std::string& inWhy)
{
    return luaL_error(inState, "%s: %s (the handler of %s)", inWhat, inWhy.c_str(),
                      sRunningEvent != NULL ? sRunningEvent : "?");
}

// p:add_tag(t): a tag the player's civilization has from now on, saved with the game; its traits applied
static int EEModScript_PlayerAddTag(lua_State* inState)
{
    EEModScriptPlayer* theHandle = (EEModScriptPlayer*)luaL_checkudata(inState, 1, kPlayerType);
    const char* theTag = luaL_checkstring(inState, 2);
    EEModScriptCheckPlayerChange(inState, "player:add_tag()");
    std::string theWhy;
    if (!EEModAddPlayerTag(theHandle->mPlayer, theTag, theWhy))
        return EEModScriptCivilizationRefused(inState, "player:add_tag()", theWhy);
    return 0;
}

// p:give_trait(name): a trait a mod declared (ee.trait), the player's from now on, saved with the game
static int EEModScript_PlayerGiveTrait(lua_State* inState)
{
    EEModScriptPlayer* theHandle = (EEModScriptPlayer*)luaL_checkudata(inState, 1, kPlayerType);
    const char* theName = luaL_checkstring(inState, 2);
    EEModScriptCheckPlayerChange(inState, "player:give_trait()");
    std::string theWhy;
    if (!EEModGivePlayerTrait(theHandle->mPlayer, sRunningMod->mID, theName, theWhy))
        return EEModScriptCivilizationRefused(inState, "player:give_trait()", theWhy);
    return 0;
}

// p:replace_unit(from, to): the player's unit class from made as the class to, as a trait replaces it
static int EEModScript_PlayerReplaceUnit(lua_State* inState)
{
    EEModScriptPlayer* theHandle = (EEModScriptPlayer*)luaL_checkudata(inState, 1, kPlayerType);
    long theFrom = EEModScriptUnitClass(inState, 2, "player:replace_unit(from, to)");
    long theTo = EEModScriptUnitClass(inState, 3, "player:replace_unit(from, to)");
    EEModScriptCheckPlayerChange(inState, "player:replace_unit()");
    std::string theWhy;
    if (!EEModReplacePlayerUnit(theHandle->mPlayer, theFrom, theTo, theWhy))
        return EEModScriptCivilizationRefused(inState, "player:replace_unit()", theWhy);
    return 0;
}

static EEModTextureLayer EEModScriptTextureLayer(lua_State* inState, int inIndex, const char* inName, const char* inWhat);

// p:texture_layer("skin", { color = "#8d5524", ... }): the player's own way of a texture layer, saved with the game, in
// place of what its traits and the mods lay of that name (ee.texture_layer's table); p:texture_layer("skin", false):
// none laid; p:texture_layer("skin"): as the traits and the mods lay it again
static int EEModScript_PlayerTextureLayer(lua_State* inState)
{
    static const char kWhat[] = "player:texture_layer(name, { color = ... } or false or nil)";
    EEModScriptPlayer* theHandle = (EEModScriptPlayer*)luaL_checkudata(inState, 1, kPlayerType);
    const char* theName = luaL_checkstring(inState, 2);
    long theChoice = kLayerLaid;
    if (lua_isnoneornil(inState, 3))
        theChoice = kLayerTraits;
    else if (lua_type(inState, 3) == LUA_TBOOLEAN && !lua_toboolean(inState, 3))
        theChoice = kLayerHidden;
    EEModTextureLayer theLayer = EEModScriptTextureLayer(inState, theChoice == kLayerLaid ? 3 : 0, theName, kWhat);
    EEModScriptCheckPlayerChange(inState, "player:texture_layer()");
    std::string theWhy;
    if (!EEModSetPlayerTextureLayer(theHandle->mPlayer, theLayer, theChoice, theWhy))
        return EEModScriptCivilizationRefused(inState, "player:texture_layer()", theWhy);
    return 0;
}

// p:convert_units(from, to): the player's units of one unit class made another, as an upgrade's event does
static int EEModScript_PlayerConvertUnits(lua_State* inState)
{
    EEModScriptPlayer* theHandle = (EEModScriptPlayer*)luaL_checkudata(inState, 1, kPlayerType);
    long theFrom = EEModScriptUnitClass(inState, 2, "player:convert_units(from, to)");
    long theTo = EEModScriptUnitClass(inState, 3, "player:convert_units(from, to)");
    EEModScriptCheckPlayerChange(inState, "player:convert_units()");
    std::string theWhy;
    if (!EEModConvertUnits(theHandle->mPlayer, theFrom, theTo, theWhy))
        return luaL_error(inState, "player:convert_units(%d, %d): %s (the handler of %s)", (int)theFrom, (int)theTo,
                          theWhy.c_str(), sRunningEvent != NULL ? sRunningEvent : "?");
    return 0;
}

// p:research(id): the player's technology researched now, its prerequisites and age the mod's to judge; p:research(
// epoch): the player taken to that epoch (ee.epochs.iron, or its number in the game, as epoch_advanced and p.epoch
// give it), each epoch before it researched in turn (ee/EEModPlayers.h)
static int EEModScript_PlayerResearch(lua_State* inState)
{
    EEModScriptPlayer* theHandle = (EEModScriptPlayer*)luaL_checkudata(inState, 1, kPlayerType);
    EEModScriptCheckPlayerChange(inState, "player:research()");
    long theID;
    bool theIsStableEpoch = lua_type(inState, 2) != LUA_TNUMBER;
    if (!theIsStableEpoch)
        theID = EEModScriptCheckWhole(inState, 2, "player:research(id): a technology's id or an epoch's number");
    else
        theID = EEModEpochField(inState, EEModTechTree(inState), EEModCheckEpoch(inState, 2), "mID");
    std::string theWhy;
    if (!EEModResearch(theHandle->mPlayer, theID, theIsStableEpoch, theWhy))
        return luaL_error(inState, "player:research(%d): %s (the handler of %s)", (int)theID, theWhy.c_str(),
                          sRunningEvent != NULL ? sRunningEvent : "?");
    return 0;
}

// The resources a script names, in the game's order from kResourceFood
static const char* const kScriptResources[] = {"food", "wood", "stone", "gold", "iron"};

// The resource the argument inArgument names -> its number (kResourceFood ..); a Lua error for anything else
static long EEModScriptResource(lua_State* inState, int inArgument, const char* inWhat)
{
    const char* theName = luaL_checkstring(inState, inArgument);
    for (long i = 0; i < 5; i++) {
        if (strcmp(theName, kScriptResources[i]) == 0)
            return kResourceFood + i;
    }
    return luaL_error(inState, "%s: no resource \"%s\" (food, wood, stone, gold, iron)", inWhat, theName);
}

// p:resource("gold"): the player's stockpile of the resource
static int EEModScript_PlayerResource(lua_State* inState)
{
    EEModScriptPlayer* theHandle = (EEModScriptPlayer*)luaL_checkudata(inState, 1, kPlayerType);
    long theResource = EEModScriptResource(inState, 2, "player:resource(name)");
    long theAmount = 0;
    if (!EEModGetResource(theHandle->mPlayer, theResource, theAmount))
        return luaL_error(inState, "player:resource(): the game has no such player");
    lua_pushinteger(inState, theAmount);
    return 1;
}

// p:spend{ food = 100, gold = 50 }: the amounts taken from the player's stockpiles, all or none -> true, or false when
// one has too little (nothing is taken then)
static int EEModScript_PlayerSpend(lua_State* inState)
{
    EEModScriptPlayer* theHandle = (EEModScriptPlayer*)luaL_checkudata(inState, 1, kPlayerType);
    luaL_checktype(inState, 2, LUA_TTABLE);
    EEModScriptCheckPlayerChange(inState, "player:spend()");
    long theAmounts[5] = {0, 0, 0, 0, 0};
    lua_pushnil(inState);
    while (lua_next(inState, 2) != 0) {
        long theResource = EEModScriptResource(inState, -2, "player:spend{...}");
        theAmounts[theResource - kResourceFood] = EEModScriptCheckWhole(inState, -1, "player:spend{...}: an amount");
        lua_pop(inState, 1);
    }
    bool theIsShort = false;
    std::string theWhy;
    if (!EEModSpendResources(theHandle->mPlayer, theAmounts, theIsShort, theWhy)) {
        if (!theIsShort)
            return luaL_error(inState, "player:spend(): %s (the handler of %s)", theWhy.c_str(),
                              sRunningEvent != NULL ? sRunningEvent : "?");
        lua_pushboolean(inState, 0);
        return 1;
    }
    lua_pushboolean(inState, 1);
    return 1;
}

static const luaL_Reg kPlayerMethods[] = {
    {"available", EEModScript_PlayerAvailable},
    {"research", EEModScript_PlayerResearch},
    {"resource", EEModScript_PlayerResource},
    {"spend", EEModScript_PlayerSpend},
    {"researched", EEModScript_PlayerResearched},
    {"tech_shown", EEModScript_PlayerTechShown},
    {"hide_tech", EEModScript_PlayerHideTech},
    {"show_tech", EEModScript_PlayerShowTech},
    {"convert_units", EEModScript_PlayerConvertUnits},
    {"has_tag", EEModScript_PlayerHasTag},
    {"add_tag", EEModScript_PlayerAddTag},
    {"give_trait", EEModScript_PlayerGiveTrait},
    {"replace_unit", EEModScript_PlayerReplaceUnit},
    {"texture_layer", EEModScript_PlayerTextureLayer},
    {NULL, NULL}};

// p.civilization, p.premade, p.tags, p.computer, p.epoch and the methods (the upvalue: a table of kPlayerMethods)
static int EEModScript_PlayerGet(lua_State* inState)
{
    EEModScriptPlayer* theHandle = (EEModScriptPlayer*)luaL_checkudata(inState, 1, kPlayerType);
    if (lua_type(inState, 2) != LUA_TSTRING)
        return luaL_error(inState, "a player's field is named, not given by a %s", luaL_typename(inState, 2));
    const char* theKey = lua_tostring(inState, 2);
    std::string theText;
    if (strcmp(theKey, "civilization") == 0 || strcmp(theKey, "premade") == 0) {
        bool theIsThere = theKey[0] == 'c' ? EEModGetCivilization(theHandle->mPlayer, theText)
                                           : EEModGetPremadeCivilization(theHandle->mPlayer, theText);
        if (theIsThere)
            lua_pushstring(inState, theText.c_str());
        else
            lua_pushnil(inState);
        return 1;
    }
    if (strcmp(theKey, "computer") == 0) {
        lua_pushboolean(inState, EEModIsComputer(theHandle->mPlayer));
        return 1;
    }
    if (strcmp(theKey, "epoch") == 0) {
        lua_pushinteger(inState, EEModGetEpoch(theHandle->mPlayer));
        return 1;
    }
    if (strcmp(theKey, "tags") == 0) {
        std::vector<std::string> theTags;
        EEModGetPlayerTags(theHandle->mPlayer, theTags);
        lua_createtable(inState, (int)theTags.size(), 0);
        for (size_t i = 0; i < theTags.size(); i++) {
            lua_pushstring(inState, theTags[i].c_str());
            lua_rawseti(inState, -2, (lua_Integer)(i + 1));
        }
        return 1;
    }
    if (lua_getfield(inState, lua_upvalueindex(1), theKey) == LUA_TNIL)
        return luaL_error(inState, "a player has no \"%s\" (civilization, premade, tags, computer, epoch, researched, "
                          "available, tech_shown, hide_tech, show_tech, research, resource, spend, convert_units, has_tag, "
                          "add_tag, give_trait, replace_unit)", theKey);
    return 1;
}

// ---- the civilizations' tags and traits (ee/EEModCivilizations.h)

// A premade civilization, by its file's name (ee.civilization)
struct EEModScriptCivilization {
    char mPremade[100];                     // (EECivilizationEntry::mFileName's size)
};

// A tag's own trait (ee.civilization_tag): the trait's name is the handle's user value
struct EEModScriptCivilizationTag {
    int mUnused;
};

// A category of the Civilization Builder's (ee.civ_builder.category)
struct EEModScriptCivBuilderCategory {
    long mCategory;                         // its handle (EEModAddScriptCategory)
};

// A declaration of the civilizations' (inWhat), from where it may not be: a Lua error from a handler, and from a
// cosmetic mod, which may run on one machine of a game and not on another
static void EEModScriptCheckCivilizationDeclaration(lua_State* inState, const char* inWhat)
{
    EEModCheckFirstRun(inState, inWhat);
    if (!sRunningMod->mIsSimulation)
        luaL_error(inState, "%s: a cosmetic mod changes nothing of a game (Kind = simulation in its mod.ini for a mod "
                   "that does)", inWhat);
}

// A tag, the argument inArgument -> it; a Lua error naming inWhat for an empty one
static std::string EEModScriptTag(lua_State* inState, int inArgument, const char* inWhat)
{
    std::string theTag = luaL_checkstring(inState, inArgument);
    if (EEModTagKey(theTag).find_first_not_of('_') == std::string::npos)
        luaL_error(inState, "%s: a tag has a letter or a digit", inWhat);
    return theTag;
}

// The row of the premade civilization of that file's name (dbpremadecivs: a row is found by its mFileName) -> -1
// when there is none
static long EEModPremadeRow(lua_State* inState, EEModTable* inTable, const char* inFile)
{
    for (long i = 0; i < inTable->GetRowCount(); i++) {
        EEModValue theValue;
        std::string theError;
        if (!inTable->Get(i, "mFileName", 0, theValue, theError))
            return luaL_error(inState, "%s", theError.c_str());
        if (PlatStrICmp(theValue.mText.c_str(), inFile) == 0)
            return i;
    }
    return -1;
}

// The civilization of the premade's file name on the stack (its name checked short enough) -> 1
static int EEModPushCivilization(lua_State* inState, const char* inFile)
{
    EEModScriptCivilization* theHandle =
        (EEModScriptCivilization*)lua_newuserdatauv(inState, sizeof(EEModScriptCivilization), 0);
    strcpy(theHandle->mPremade, inFile);
    luaL_setmetatable(inState, kCivilizationType);
    return 1;
}

// ee.civilization("Great Britain"): a premade civilization, by its file's name (dbpremadecivs)
static int EEModScript_Civilization(lua_State* inState)
{
    const char* thePremade = luaL_checkstring(inState, 1);
    EEModScriptCheckCivilizationDeclaration(inState, "ee.civilization()");
    EEModTable* theTable = EEModKindTable(inState, EEModKindOfTable("dbpremadecivs"));
    if (strlen(thePremade) >= sizeof(EEModScriptCivilization::mPremade) ||
        EEModPremadeRow(inState, theTable, thePremade) < 0)
        return luaL_error(inState, "ee.civilization(\"%s\"): no premade civilization of that file", thePremade);
    return EEModPushCivilization(inState, thePremade);
}

// A number field of the table's row
static long EEModRowNumber(lua_State* inState, EEModTable* inTable, long inRow, const char* inField)
{
    EEModValue theValue;
    std::string theError;
    if (!inTable->Get(inRow, inField, 0, theValue, theError))
        return luaL_error(inState, "%s", theError.c_str());
    return (long)theValue.mNumber;
}

// The string id of the string key at inArgument, the field inField of inWhat -> a Lua error when no string has it
static long EEModScriptStringKey(lua_State* inState, int inArgument, const char* inWhat, const char* inField)
{
    const char* theKey = lua_tostring(inState, inArgument);
    long theID = theKey != NULL ? EEModFindString(theKey) : -1;
    if (theID < 0)
        luaL_error(inState, "%s: %s is a string's key (the mod's Strings file's, ee.text's or the game's), not \"%s\"",
                   inWhat, inField, theKey != NULL ? theKey : "?");
    return theID;
}

// The upgrades field at the top of the stack: pairs of a category's name and a level's string key
static void EEModScriptCivilizationUpgrades(lua_State* inState, const char* inWhat,
                                            std::vector<std::pair<std::string, std::string> >& outUpgrades)
{
    luaL_checktype(inState, -1, LUA_TTABLE);
    for (lua_Integer i = 1; i <= (lua_Integer)lua_rawlen(inState, -1); i++) {
        lua_rawgeti(inState, -1, i);
        const char* theCategory = NULL;
        const char* theLevel = NULL;
        if (lua_type(inState, -1) == LUA_TTABLE && lua_rawlen(inState, -1) == 2) {
            lua_rawgeti(inState, -1, 1);
            lua_rawgeti(inState, -2, 2);
            theCategory = lua_type(inState, -2) == LUA_TSTRING ? lua_tostring(inState, -2) : NULL;
            theLevel = lua_type(inState, -1) == LUA_TSTRING ? lua_tostring(inState, -1) : NULL;
            if (theCategory != NULL && theLevel != NULL)
                outUpgrades.push_back(std::make_pair(std::string(theCategory), std::string(theLevel)));
            lua_pop(inState, 2);
        }
        if (theCategory == NULL || theLevel == NULL)
            luaL_error(inState, "%s: upgrades: an upgrade is { a category's name, a level's string key }", inWhat);
        lua_pop(inState, 1);
    }
}

// ee.add_civilization("Japan", { name = "japan", era = "...", upgrades = { { "Infantry - Sword", "civ_bonus_attack" },
// ... } }): a premade civilization, the first declared of its file's name (the game's own come first) -> the
// civilization
static int EEModScript_AddCivilization(lua_State* inState)
{
    const char* theFile = luaL_checkstring(inState, 1);
    luaL_checktype(inState, 2, LUA_TTABLE);
    EEModScriptCheckCivilizationDeclaration(inState, "ee.add_civilization()");
    std::string theWhat = std::string("ee.add_civilization(\"") + theFile + "\")";
    if (theFile[0] == 0 || strlen(theFile) >= sizeof(EEModScriptCivilization::mPremade) ||
        strpbrk(theFile, "\\/:*?\"<>|") != NULL)
        return luaL_error(inState, "%s: a file's name, of fewer than %u letters", theWhat.c_str(),
                          (unsigned)sizeof(EEModScriptCivilization::mPremade));
    EEModCivilizationDeclaration theDeclaration;
    theDeclaration.mFile = theFile;
    theDeclaration.mComputersFrom = -1;
    theDeclaration.mComputersTo = -1;
    long theNameID = -1;
    long theEraID = -1;
    bool theHasUpgrades = false;
    lua_pushnil(inState);
    while (lua_next(inState, 2) != 0) {
        const char* theField = lua_type(inState, -2) == LUA_TSTRING ? lua_tostring(inState, -2) : "";
        if (strcmp(theField, "name") == 0)
            theNameID = EEModScriptStringKey(inState, -1, theWhat.c_str(), "name");
        else if (strcmp(theField, "era") == 0)
            theEraID = EEModScriptStringKey(inState, -1, theWhat.c_str(), "era");
        else if (strcmp(theField, "upgrades") == 0) {
            theHasUpgrades = true;
            EEModScriptCivilizationUpgrades(inState, theWhat.c_str(), theDeclaration.mUpgrades);
        } else if (strcmp(theField, "file") == 0) {
            const char* theCivilizationFile = lua_type(inState, -1) == LUA_TSTRING ? lua_tostring(inState, -1) : NULL;
            if (theCivilizationFile == NULL || theCivilizationFile[0] == 0 ||
                strpbrk(theCivilizationFile, "\\/:") != NULL)
                return luaL_error(inState, "%s: file is a file's name in the mod's Data\\Civilizations",
                                  theWhat.c_str());
            theDeclaration.mCivilizationFile = theCivilizationFile;
        } else if (strcmp(theField, "computers") == 0) {
            luaL_checktype(inState, -1, LUA_TTABLE);
            lua_getfield(inState, -1, "from");
            lua_getfield(inState, -2, "to");
            EEModTable* theTree = EEModTechTree(inState);
            long theFrom = EEModCheckFieldEpoch(inState, lua_gettop(inState) - 1, theWhat.c_str(), "computers.from");
            long theTo = EEModCheckFieldEpoch(inState, lua_gettop(inState), theWhat.c_str(), "computers.to");
            theDeclaration.mComputersFrom = EEModEpochField(inState, theTree, theFrom, "mID");
            theDeclaration.mComputersTo = EEModEpochField(inState, theTree, theTo, "mID");
            lua_pop(inState, 2);
        } else
            return luaL_error(inState, "%s: a civilization has no \"%s\" (name, era, upgrades, file, computers)",
                              theWhat.c_str(), theField);
        lua_pop(inState, 1);
    }
    if (theNameID < 0 || theEraID < 0)
        return luaL_error(inState, "%s: a civilization has a name and an era", theWhat.c_str());
    if (theHasUpgrades == !theDeclaration.mCivilizationFile.empty())
        return luaL_error(inState, "%s: a civilization has upgrades or a file, one of them", theWhat.c_str());
    EEModTable* theTable = EEModKindTable(inState, EEModKindOfTable("dbpremadecivs"));
    if (EEModPremadeRow(inState, theTable, theFile) >= 0) {
        std::string theDeclarer = EEModGetCivilizationDeclarer(theFile);
        const EEMod* theMod = theDeclarer.empty() ? NULL : gModManager.FindActive(theDeclarer);
        gModManager.Log("%s: its civilization %s is left out: %s has it", sRunningMod->mFolder.c_str(), theFile,
                        theMod != NULL ? theMod->mFolder.c_str() : "the game's data");
        return EEModPushCivilization(inState, theFile);
    }
    // its row: a copy of the last of its era (else of the last row), after every other, its index the next one (its
    // checksum made once the categories loaded, EEModMakeDeclaredCivilizations)
    long theFrom = theTable->GetRowCount() - 1;
    long theIndex = 0;
    for (long i = 0; i < theTable->GetRowCount(); i++) {
        if (EEModRowNumber(inState, theTable, i, "mEraNameID") == theEraID)
            theFrom = i;
        theIndex = std::max(theIndex, EEModRowNumber(inState, theTable, i, "mIndex") + 1);
    }
    long theRow = theTable->AddRow(theFrom, -1);
    std::string theError;
    if (!theTable->Set(theRow, "mFileName", 0, EEModValue(std::string(theFile)), theError) ||
        !theTable->Set(theRow, "mIndex", 0, EEModValue((double)theIndex), theError) ||
        !theTable->Set(theRow, "mNameID", 0, EEModValue((double)theNameID), theError) ||
        !theTable->Set(theRow, "mEraNameID", 0, EEModValue((double)theEraID), theError) ||
        !theTable->Set(theRow, "mChecksum", 0, EEModValue(0.0), theError)) {
        theTable->TakeBackRow(theRow);
        return luaL_error(inState, "%s: %s", theWhat.c_str(), theError.c_str());
    }
    EEModDeclareCivilization(sRunningMod->mID, theDeclaration);
    return EEModPushCivilization(inState, theFile);
}

// ee.has_civilization("Japan"): whether a premade civilization of that file's name is there now (the game's, or a
// mod's declared before)
static int EEModScript_HasCivilization(lua_State* inState)
{
    const char* theFile = luaL_checkstring(inState, 1);
    EEModTable* theTable = EEModKindTable(inState, EEModKindOfTable("dbpremadecivs"));
    lua_pushboolean(inState, EEModPremadeRow(inState, theTable, theFile) >= 0);
    return 1;
}

// c:tag("england"): a tag the premade civilization has, in every game -> the civilization
static int EEModScript_CivilizationAddTag(lua_State* inState)
{
    EEModScriptCivilization* theHandle = (EEModScriptCivilization*)luaL_checkudata(inState, 1, kCivilizationType);
    std::string theTag = EEModScriptTag(inState, 2, "civilization:tag()");
    EEModScriptCheckCivilizationDeclaration(inState, "civilization:tag()");
    EEModAddPremadeTag(sRunningMod->mID, theHandle->mPremade, theTag);
    lua_settop(inState, 1);
    return 1;
}

// ee.civilization_tag("great_britain"): the trait every civilization with the tag has
static int EEModScript_CivilizationTag(lua_State* inState)
{
    std::string theTag = EEModScriptTag(inState, 1, "ee.civilization_tag()");
    EEModScriptCheckCivilizationDeclaration(inState, "ee.civilization_tag()");
    std::string theTrait = EEModTagTrait(sRunningMod->mID, theTag);
    lua_newuserdatauv(inState, sizeof(EEModScriptCivilizationTag), 1);
    lua_pushstring(inState, theTrait.c_str());
    lua_setiuservalue(inState, -2, 1);
    luaL_setmetatable(inState, kCivilizationTagType);
    return 1;
}

// t:replace_unit("Grenadier", "British Infantry"): a unit the tag's trait replaces -> the tag
static int EEModScript_CivilizationTagReplaceUnit(lua_State* inState)
{
    luaL_checkudata(inState, 1, kCivilizationTagType);
    long theFrom = EEModScriptUnitClass(inState, 2, "civilization_tag:replace_unit(from, to)");
    long theTo = EEModScriptUnitClass(inState, 3, "civilization_tag:replace_unit(from, to)");
    EEModScriptCheckCivilizationDeclaration(inState, "civilization_tag:replace_unit()");
    lua_getiuservalue(inState, 1, 1);
    std::string theTrait = lua_tostring(inState, -1);
    lua_pop(inState, 1);
    std::string theWhy;
    if (!EEModAddTraitReplacement(sRunningMod->mID, theTrait, theFrom, theTo, theWhy))
        return luaL_error(inState, "civilization_tag:replace_unit(): %s", theWhy.c_str());
    lua_settop(inState, 1);
    return 1;
}

// The ages of a look in the table at inIndex: from and to (each optional), or ages, a list of ages (its numbered
// fields are not read) -> set in ioLook; a Lua error naming inWhat when it is not that
static void EEModScriptLookAges(lua_State* inState, int inIndex, const char* inWhat, EEModLook& ioLook)
{
    EEModTable* theTree = EEModTechTree(inState);
    ioLook.mFrom = -1;
    ioLook.mTo = -1;
    ioLook.mAges.clear();
    bool theHasAges = false;
    lua_pushnil(inState);
    while (lua_next(inState, inIndex) != 0) {
        const int theValue = lua_gettop(inState);
        if (lua_type(inState, -2) != LUA_TSTRING) {
            lua_pop(inState, 1);
            continue;
        }
        const char* theField = lua_tostring(inState, -2);
        if (strcmp(theField, "from") == 0) {
            ioLook.mFrom = EEModEpochField(inState, theTree, EEModCheckFieldEpoch(inState, theValue, inWhat, "from"), "mID");
        } else if (strcmp(theField, "to") == 0) {
            ioLook.mTo = EEModEpochField(inState, theTree, EEModCheckFieldEpoch(inState, theValue, inWhat, "to"), "mID");
        } else if (strcmp(theField, "ages") == 0) {
            if (lua_type(inState, theValue) != LUA_TTABLE || lua_rawlen(inState, theValue) == 0)
                luaL_error(inState, "%s: ages is a list of ages, { ee.epochs.middle, ee.epochs.imperial }", inWhat);
            theHasAges = true;
            for (lua_Integer i = 1; i <= (lua_Integer)lua_rawlen(inState, theValue); i++) {
                lua_rawgeti(inState, theValue, i);
                const long theHead = EEModCheckFieldEpoch(inState, lua_gettop(inState), inWhat, "ages");
                ioLook.mAges.push_back(EEModEpochField(inState, theTree, theHead, "mID"));
                lua_pop(inState, 1);
            }
        } else {
            luaL_error(inState, "%s: a look has no \"%s\" (from, to, ages)", inWhat, theField);
        }
        lua_pop(inState, 1);
    }
    if (theHasAges && (ioLook.mFrom >= 0 || ioLook.mTo >= 0))
        luaL_error(inState, "%s: a look has ages, or from and to, not both", inWhat);
}

// The argument inArgument, a look's model: a unit (EEModScriptUnitClass), whose model it is, or a graphic, graphic
// "Name" (a row of the graphics table), which is the model -> into ioLook; a Lua error naming inWhat when it is
// neither, or a graphic whose media_index is not its place in its table (the game finds a graphic by its place)
static void EEModScriptLookModel(lua_State* inState, int inArgument, const char* inWhat, EEModLook& ioLook)
{
    ioLook.mLook = -1;
    ioLook.mGraphic = -1;
    if (lua_type(inState, inArgument) == LUA_TUSERDATA) {
        EEModScriptRow* theRow = (EEModScriptRow*)luaL_checkudata(inState, inArgument, kRowType);
        EEModTable* theGraphics = EEModKindTable(inState, EEModKindOfTable("dbgraphics"));
        if (theRow->mTable == theGraphics) {
            const long theIndex = EEModCheckRow(inState, theGraphics, theRow->mSerial);
            EEModValue theMedia;
            std::string theError;
            if (!theGraphics->Get(theIndex, "mMediaIndex", 0, theMedia, theError))
                luaL_error(inState, "%s: %s", inWhat, theError.c_str());
            if ((long)theMedia.mNumber != theIndex)
                luaL_error(inState, "%s: %s has media_index %ld at the place %ld: the game finds a graphic by "
                           "its place, so give it media_index = %ld", inWhat,
                           EEModThingTitle(theGraphics, theIndex).c_str(), (long)theMedia.mNumber, theIndex,
                           theIndex);
            ioLook.mGraphic = theIndex;
            return;
        }
    }
    ioLook.mLook = EEModScriptUnitClass(inState, inArgument, inWhat);
}

// t:look_of("b  House", "x House - Asian", { from = ee.epochs.middle }): a look the tag's trait gives, the unit drawn
// as the other in the ages named (from, to, or ages = { ... }; none: every age) -> the tag
static int EEModScript_CivilizationTagLookOf(lua_State* inState)
{
    static const char kWhat[] = "civilization_tag:look_of(unit, look (a unit or a graphic), { from = ..., to = ... } "
                                "or { ages = { ... } })";
    luaL_checkudata(inState, 1, kCivilizationTagType);
    EEModLook theLook;
    theLook.mUnit = EEModScriptUnitClass(inState, 2, kWhat);
    EEModScriptLookModel(inState, 3, kWhat, theLook);
    theLook.mFrom = -1;
    theLook.mTo = -1;
    if (!lua_isnoneornil(inState, 4)) {
        luaL_checktype(inState, 4, LUA_TTABLE);
        EEModScriptLookAges(inState, 4, kWhat, theLook);
    }
    EEModScriptCheckCivilizationDeclaration(inState, "civilization_tag:look_of()");
    lua_getiuservalue(inState, 1, 1);
    std::string theTrait = lua_tostring(inState, -1);
    lua_pop(inState, 1);
    std::string theWhy;
    if (!EEModAddTraitLook(sRunningMod->mID, theTrait, theLook, theWhy))
        return luaL_error(inState, "civilization_tag:look_of(): %s", theWhy.c_str());
    lua_settop(inState, 1);
    return 1;
}

// A look at the top of the stack, { unit, look, from = ..., to = ... } or { unit, look, ages = { ... } } -> the look;
// a Lua error when it is not that
static EEModLook EEModScriptLook(lua_State* inState, const char* inWhat, const char* inName)
{
    if (lua_type(inState, -1) != LUA_TTABLE || lua_rawlen(inState, -1) != 2)
        luaL_error(inState, "%s(\"%s\"): look_of is a unit and its look (a unit, or a graphic: graphic \"Name\"), "
                   "{ \"b  House\", \"x House - Asian\", from = ee.epochs.middle }, or a list of such", inWhat, inName);
    std::string theWhat = std::string(inWhat) + "(): look_of";
    EEModLook theLook;
    lua_rawgeti(inState, -1, 1);
    lua_rawgeti(inState, -2, 2);
    theLook.mUnit = EEModScriptUnitClass(inState, lua_gettop(inState) - 1, theWhat.c_str());
    EEModScriptLookModel(inState, lua_gettop(inState), theWhat.c_str(), theLook);
    lua_pop(inState, 2);
    EEModScriptLookAges(inState, lua_gettop(inState), theWhat.c_str(), theLook);
    return theLook;
}

// A look_of field at the top of the stack, of the declaration inWhat of inName: a look or a list of looks -> appended
// to ioLooks; a Lua error when it is neither
static void EEModScriptLooks(lua_State* inState, const char* inWhat, const char* inName, std::vector<EEModLook>& ioLooks)
{
    lua_rawgeti(inState, -1, 1);
    const bool theIsList = lua_type(inState, -1) == LUA_TTABLE;
    lua_pop(inState, 1);
    if (!theIsList) {
        ioLooks.push_back(EEModScriptLook(inState, inWhat, inName));
        return;
    }
    for (lua_Integer i = 1; i <= (lua_Integer)lua_rawlen(inState, -1); i++) {
        lua_rawgeti(inState, -1, i);
        ioLooks.push_back(EEModScriptLook(inState, inWhat, inName));
        lua_pop(inState, 1);
    }
}

// A colour, the value at inIndex: "#rrggbb" (or "rrggbb"), or { r, g, b } of whole numbers 0 to 255 -> 0xRRGGBB; a
// Lua error naming inWhat when it is not one
static unsigned long EEModScriptColor(lua_State* inState, int inIndex, const char* inWhat)
{
    if (lua_type(inState, inIndex) == LUA_TSTRING) {
        const char* theText = lua_tostring(inState, inIndex);
        if (theText[0] == '#')
            theText++;
        if (strlen(theText) == 6 && strspn(theText, "0123456789abcdefABCDEF") == 6)
            return strtoul(theText, NULL, 16);
    } else if (lua_type(inState, inIndex) == LUA_TTABLE && lua_rawlen(inState, inIndex) == 3) {
        unsigned long theColor = 0;
        bool theIsColor = true;
        for (lua_Integer i = 1; i <= 3; i++) {
            lua_rawgeti(inState, inIndex, i);
            int theIsWhole = 0;
            lua_Integer theValue = lua_tointegerx(inState, -1, &theIsWhole);
            lua_pop(inState, 1);
            theIsColor = theIsColor && theIsWhole && theValue >= 0 && theValue <= 255;
            theColor = (theColor << 8) | (unsigned long)(theIsColor ? theValue : 0);
        }
        if (theIsColor)
            return theColor;
    }
    luaL_error(inState, "%s: a colour is \"#rrggbb\" or { r, g, b } of 0 to 255", inWhat);
    return 0;
}

// A texture layer's table at inIndex, { "skin", color = "#8d5524", mode = "recolor", units = { ... }, from = ...,
// to = ... } or { ..., ages = { ... } } (inName: the layer's name given apart, its [1] then not read) -> the layer; a
// Lua error naming inWhat when it is not one. mode: recolor (the default with a colour), multiply, paint (the default
// without one)
static EEModTextureLayer EEModScriptTextureLayer(lua_State* inState, int inIndex, const char* inName, const char* inWhat)
{
    EEModTextureLayer theLayer;
    theLayer.mMode = 0;
    theLayer.mHasColor = false;
    theLayer.mColor = 0;
    theLayer.mFrom = -1;
    theLayer.mTo = -1;
    if (inName != NULL)
        theLayer.mLayer = inName;
    if (inIndex == 0) {
        theLayer.mMode = kTextureLayerPaint;
        return theLayer;
    }
    if (lua_type(inState, inIndex) != LUA_TTABLE)
        luaL_error(inState, "%s: a texture layer is a table, { \"skin\", color = \"#8d5524\" }", inWhat);
    EEModTable* theTree = EEModTechTree(inState);
    bool theHasAges = false;
    lua_pushnil(inState);
    while (lua_next(inState, inIndex) != 0) {
        const int theValue = lua_gettop(inState);
        if (lua_type(inState, -2) != LUA_TSTRING) {
            if (inName != NULL || !lua_isinteger(inState, -2) || lua_tointeger(inState, -2) != 1 ||
                lua_type(inState, theValue) != LUA_TSTRING)
                luaL_error(inState, "%s: a texture layer's name is its first entry, a text", inWhat);
            theLayer.mLayer = lua_tostring(inState, theValue);
            lua_pop(inState, 1);
            continue;
        }
        const char* theField = lua_tostring(inState, -2);
        if (strcmp(theField, "color") == 0 || strcmp(theField, "colour") == 0) {
            theLayer.mColor = EEModScriptColor(inState, theValue, inWhat);
            theLayer.mHasColor = true;
        } else if (strcmp(theField, "mode") == 0) {
            const char* theMode = lua_type(inState, theValue) == LUA_TSTRING ? lua_tostring(inState, theValue) : "";
            theLayer.mMode = strcmp(theMode, "recolor") == 0 ? kTextureLayerRecolor
                             : strcmp(theMode, "multiply") == 0 ? kTextureLayerMultiply
                             : strcmp(theMode, "paint") == 0 ? kTextureLayerPaint
                             : strcmp(theMode, "scale") == 0 ? kTextureLayerScale
                             : strcmp(theMode, "tone") == 0 ? kTextureLayerTone : 0;
            if (theLayer.mMode == 0)
                luaL_error(inState, "%s: a texture layer's mode is \"recolor\", \"multiply\", \"paint\", \"scale\" or "
                           "\"tone\"", inWhat);
        } else if (strcmp(theField, "units") == 0) {
            if (lua_type(inState, theValue) != LUA_TTABLE)
                luaL_error(inState, "%s: units is a list of units", inWhat);
            for (lua_Integer i = 1; i <= (lua_Integer)lua_rawlen(inState, theValue); i++) {
                lua_rawgeti(inState, theValue, i);
                theLayer.mUnits.push_back(EEModScriptUnitClass(inState, lua_gettop(inState), inWhat));
                lua_pop(inState, 1);
            }
        } else if (strcmp(theField, "from") == 0) {
            theLayer.mFrom = EEModEpochField(inState, theTree, EEModCheckFieldEpoch(inState, theValue, inWhat, "from"), "mID");
        } else if (strcmp(theField, "to") == 0) {
            theLayer.mTo = EEModEpochField(inState, theTree, EEModCheckFieldEpoch(inState, theValue, inWhat, "to"), "mID");
        } else if (strcmp(theField, "ages") == 0) {
            if (lua_type(inState, theValue) != LUA_TTABLE || lua_rawlen(inState, theValue) == 0)
                luaL_error(inState, "%s: ages is a list of ages, { ee.epochs.middle, ee.epochs.imperial }", inWhat);
            theHasAges = true;
            for (lua_Integer i = 1; i <= (lua_Integer)lua_rawlen(inState, theValue); i++) {
                lua_rawgeti(inState, theValue, i);
                const long theHead = EEModCheckFieldEpoch(inState, lua_gettop(inState), inWhat, "ages");
                theLayer.mAges.push_back(EEModEpochField(inState, theTree, theHead, "mID"));
                lua_pop(inState, 1);
            }
        } else {
            luaL_error(inState, "%s: a texture layer has no \"%s\" (color, mode, units, from, to, ages)", inWhat, theField);
        }
        lua_pop(inState, 1);
    }
    if (theHasAges && (theLayer.mFrom >= 0 || theLayer.mTo >= 0))
        luaL_error(inState, "%s: a texture layer has ages, or from and to, not both", inWhat);
    if (theLayer.mMode == 0)
        theLayer.mMode = theLayer.mHasColor ? kTextureLayerRecolor : kTextureLayerPaint;
    return theLayer;
}

// A texture_layers field at the top of the stack, of the declaration inWhat of inName: a layer or a list of layers ->
// appended to ioLayers
static void EEModScriptTextureLayers(lua_State* inState, const char* inWhat, const char* inName,
                                     std::vector<EEModTextureLayer>& ioLayers)
{
    std::string theWhat = std::string(inWhat) + "(\"" + inName + "\"): texture_layers";
    if (lua_type(inState, -1) != LUA_TTABLE)
        luaL_error(inState, "%s is a layer, { \"skin\", color = \"#8d5524\" }, or a list of such", theWhat.c_str());
    lua_rawgeti(inState, -1, 1);
    const bool theIsList = lua_type(inState, -1) == LUA_TTABLE;
    lua_pop(inState, 1);
    if (!theIsList) {
        ioLayers.push_back(EEModScriptTextureLayer(inState, lua_gettop(inState), NULL, theWhat.c_str()));
        return;
    }
    for (lua_Integer i = 1; i <= (lua_Integer)lua_rawlen(inState, -1); i++) {
        lua_rawgeti(inState, -1, i);
        ioLayers.push_back(EEModScriptTextureLayer(inState, lua_gettop(inState), NULL, theWhat.c_str()));
        lua_pop(inState, 1);
    }
}

// A retexture at the top of the stack, { unit, "textures\\name", from = ..., to = ... } or { unit, texture, ages =
// { ... } } -> the retexture; a Lua error naming inWhat when it is not one
static EEModRetexture EEModScriptRetexture(lua_State* inState, const char* inWhat)
{
    if (lua_type(inState, -1) != LUA_TTABLE || lua_rawlen(inState, -1) != 2)
        luaL_error(inState, "%s is a unit and its texture, { \"Inf02 - Spearman\", \"textures\\\\men_egypt\", "
                   "from = ee.epochs.bronze }, or a list of such", inWhat);
    EEModRetexture theRetexture;
    lua_rawgeti(inState, -1, 1);
    lua_rawgeti(inState, -2, 2);
    theRetexture.mUnit = EEModScriptUnitClass(inState, lua_gettop(inState) - 1, inWhat);
    if (lua_type(inState, -1) != LUA_TSTRING)
        luaL_error(inState, "%s: a texture is named by a text, \"textures\\\\name\"", inWhat);
    theRetexture.mTexture = lua_tostring(inState, -1);
    lua_pop(inState, 2);
    EEModLook theAges;
    EEModScriptLookAges(inState, lua_gettop(inState), inWhat, theAges);
    theRetexture.mFrom = theAges.mFrom;
    theRetexture.mTo = theAges.mTo;
    theRetexture.mAges = theAges.mAges;
    return theRetexture;
}

// A retexture field at the top of the stack, of the declaration inWhat of inName: a retexture or a list of them ->
// appended to ioRetextures
static void EEModScriptRetextures(lua_State* inState, const char* inWhat, const char* inName,
                                  std::vector<EEModRetexture>& ioRetextures)
{
    std::string theWhat = std::string(inWhat) + "(\"" + inName + "\"): retexture";
    if (lua_type(inState, -1) != LUA_TTABLE)
        luaL_error(inState, "%s is a unit and its texture, or a list of such", theWhat.c_str());
    lua_rawgeti(inState, -1, 1);
    const bool theIsList = lua_type(inState, -1) == LUA_TTABLE;
    lua_pop(inState, 1);
    if (!theIsList) {
        ioRetextures.push_back(EEModScriptRetexture(inState, theWhat.c_str()));
        return;
    }
    for (lua_Integer i = 1; i <= (lua_Integer)lua_rawlen(inState, -1); i++) {
        lua_rawgeti(inState, -1, i);
        ioRetextures.push_back(EEModScriptRetexture(inState, theWhat.c_str()));
        lua_pop(inState, 1);
    }
}

// The ages table of a call's own (the argument inArgument, optional) for a retexture -> into ioRetexture
static void EEModScriptRetextureAges(lua_State* inState, int inArgument, const char* inWhat, EEModRetexture& ioRetexture)
{
    ioRetexture.mFrom = -1;
    ioRetexture.mTo = -1;
    if (lua_isnoneornil(inState, inArgument))
        return;
    luaL_checktype(inState, inArgument, LUA_TTABLE);
    EEModLook theAges;
    EEModScriptLookAges(inState, inArgument, inWhat, theAges);
    ioRetexture.mFrom = theAges.mFrom;
    ioRetexture.mTo = theAges.mTo;
    ioRetexture.mAges = theAges.mAges;
}

// t:texture_layer("skin", { color = "#8d5524", from = ee.epochs.bronze }): a texture layer the tag's trait gives -> the
// tag
static int EEModScript_CivilizationTagTextureLayer(lua_State* inState)
{
    static const char kWhat[] = "civilization_tag:texture_layer(name, { color = ..., mode = ..., units = ..., from = ..., "
                                "to = ... })";
    luaL_checkudata(inState, 1, kCivilizationTagType);
    const char* theName = luaL_checkstring(inState, 2);
    EEModTextureLayer theLayer = EEModScriptTextureLayer(inState, lua_isnoneornil(inState, 3) ? 0 : 3, theName, kWhat);
    EEModScriptCheckCivilizationDeclaration(inState, "civilization_tag:texture_layer()");
    lua_getiuservalue(inState, 1, 1);
    std::string theTrait = lua_tostring(inState, -1);
    lua_pop(inState, 1);
    std::string theWhy;
    if (!EEModAddTraitTextureLayer(sRunningMod->mID, theTrait, theLayer, theWhy))
        return luaL_error(inState, "civilization_tag:texture_layer(\"%s\"): %s", theName, theWhy.c_str());
    lua_settop(inState, 1);
    return 1;
}

// t:retexture("Inf02 - Spearman", "textures\\men_egypt", { from = ee.epochs.bronze }): a retexture the tag's trait
// gives -> the tag
static int EEModScript_CivilizationTagRetexture(lua_State* inState)
{
    static const char kWhat[] = "civilization_tag:retexture(unit, texture, { from = ..., to = ... } or { ages = ... })";
    luaL_checkudata(inState, 1, kCivilizationTagType);
    EEModRetexture theRetexture;
    theRetexture.mUnit = EEModScriptUnitClass(inState, 2, kWhat);
    theRetexture.mTexture = luaL_checkstring(inState, 3);
    EEModScriptRetextureAges(inState, 4, kWhat, theRetexture);
    EEModScriptCheckCivilizationDeclaration(inState, "civilization_tag:retexture()");
    lua_getiuservalue(inState, 1, 1);
    std::string theTrait = lua_tostring(inState, -1);
    lua_pop(inState, 1);
    std::string theWhy;
    if (!EEModAddTraitRetexture(sRunningMod->mID, theTrait, theRetexture, theWhy))
        return luaL_error(inState, "civilization_tag:retexture(): %s", theWhy.c_str());
    lua_settop(inState, 1);
    return 1;
}

// ee.texture_layer("skin", { color = "#8d5524", from = ee.epochs.bronze }): a texture layer every player's units have,
// whatever the civilization, after the traits' (a cosmetic mod's too). While the mod's scripts first run
static int EEModScript_TextureLayer(lua_State* inState)
{
    static const char kWhat[] = "ee.texture_layer(name, { color = ..., mode = ..., units = ..., from = ..., to = ... })";
    const char* theName = luaL_checkstring(inState, 1);
    EEModCheckFirstRun(inState, "ee.texture_layer");
    EEModTextureLayer theLayer = EEModScriptTextureLayer(inState, lua_isnoneornil(inState, 2) ? 0 : 2, theName, kWhat);
    std::string theWhy;
    if (!EEModAddTextureLayer(sRunningMod->mID, theLayer, theWhy))
        return luaL_error(inState, "ee.texture_layer(\"%s\"): %s", theName, theWhy.c_str());
    return 0;
}

// ee.retexture("Inf02 - Spearman", "textures\\men_egypt", { from = ee.epochs.bronze }): a unit every player draws with
// another texture, in the ages named (none: every age), after the traits' (a cosmetic mod's too). While the mod's
// scripts first run
static int EEModScript_Retexture(lua_State* inState)
{
    static const char kWhat[] = "ee.retexture(unit, texture, { from = ..., to = ... } or { ages = ... })";
    EEModCheckFirstRun(inState, "ee.retexture");
    EEModRetexture theRetexture;
    theRetexture.mUnit = EEModScriptUnitClass(inState, 1, kWhat);
    theRetexture.mTexture = luaL_checkstring(inState, 2);
    EEModScriptRetextureAges(inState, 3, kWhat, theRetexture);
    std::string theWhy;
    if (!EEModAddRetexture(sRunningMod->mID, theRetexture, theWhy))
        return luaL_error(inState, "ee.retexture(): %s", theWhy.c_str());
    return 0;
}

// A pair of units at the top of the stack, the replaced one and the one in its place -> its pair of unit classes; a
// Lua error when it is not that
static std::pair<long, long> EEModScriptReplacement(lua_State* inState, const char* inWhat, const char* inName)
{
    if (lua_type(inState, -1) != LUA_TTABLE || lua_rawlen(inState, -1) != 2)
        luaL_error(inState, "%s(\"%s\"): replace_unit is a pair of units, the replaced one and the one in its place, "
                   "or a list of such pairs", inWhat, inName);
    std::string theWhat = std::string(inWhat) + "(): replace_unit";
    lua_rawgeti(inState, -1, 1);
    lua_rawgeti(inState, -2, 2);
    long theFrom = EEModScriptUnitClass(inState, lua_gettop(inState) - 1, theWhat.c_str());
    long theTo = EEModScriptUnitClass(inState, lua_gettop(inState), theWhat.c_str());
    lua_pop(inState, 2);
    return std::make_pair(theFrom, theTo);
}

// A replace_unit field at the top of the stack, of the declaration inWhat of inName: a pair of units ({ "Grenadier",
// "British Infantry" }) or a list of pairs ({ { "Grenadier", "British Infantry" }, { ... } }) -> its pairs of unit
// classes appended to ioReplacements; a Lua error when it is neither
static void EEModScriptReplacements(lua_State* inState, const char* inWhat, const char* inName,
                                    std::vector<std::pair<long, long> >& ioReplacements)
{
    lua_rawgeti(inState, -1, 1);
    const bool theIsList = lua_type(inState, -1) == LUA_TTABLE;
    lua_pop(inState, 1);
    if (!theIsList) {
        ioReplacements.push_back(EEModScriptReplacement(inState, inWhat, inName));
        return;
    }
    for (lua_Integer i = 1; i <= (lua_Integer)lua_rawlen(inState, -1); i++) {
        lua_rawgeti(inState, -1, i);
        ioReplacements.push_back(EEModScriptReplacement(inState, inWhat, inName));
        lua_pop(inState, 1);
    }
}

// The argument inArgument, a unit (its name, unit "Name", or its unit class's number) -> its row of dbobjects; a Lua
// error naming inWhat when there is no such unit
static long EEModScriptUnitRow(lua_State* inState, int inArgument, const char* inWhat)
{
    EEModTable* theTable = EEModKindTable(inState, EEModKindOfTable("dbobjects"));
    if (!lua_isinteger(inState, inArgument)) {
        long theRow = EEModArgumentRow(inState, inArgument, theTable);
        if (theRow < 0)
            luaL_error(inState, "%s: no unit \"%s\"", inWhat, lua_tostring(inState, inArgument));
        return theRow;
    }
    const long theClass = (long)lua_tointeger(inState, inArgument);
    for (long i = 0; i < theTable->GetRowCount(); i++) {
        long theType, theCategory;
        EEModUnitKind(inState, theTable, i, theType, theCategory);
        if (theType == theClass)
            return i;
    }
    return luaL_error(inState, "%s: no unit of class %d", inWhat, (int)theClass);
}

// ee.upgrade_line("AA10 - Stinger Soldier", "x13 Missile Trooper", { epoch = ee.epochs.digital, cost = { food = 115,
// gold = 115 } }): a line of upgrades from the old unit to the new, made as the game's own (EEModAddUpgradeLine) ->
// the upgrade's technology. While the mod's scripts first run
static int EEModScript_UpgradeLine(lua_State* inState)
{
    static const char kWhat[] = "ee.upgrade_line(old, new, { epoch = ..., cost = { ... } })";
    static const char* const kCostNames[] = {"food", "wood", "stone", "gold", "iron"};
    EEModCheckFirstRun(inState, "ee.upgrade_line");
    luaL_checktype(inState, 3, LUA_TTABLE);
    EEModUpgradeLine theLine;
    theLine.mEpoch = -1;
    theLine.mOld = EEModScriptUnitRow(inState, 1, kWhat);
    theLine.mNew = EEModScriptUnitRow(inState, 2, kWhat);
    theLine.mHasCosts = false;
    for (unsigned long i = 0; i < sizeof(theLine.mCosts) / sizeof(theLine.mCosts[0]); i++)
        theLine.mCosts[i] = 0;
    lua_pushnil(inState);
    while (lua_next(inState, 3) != 0) {
        const char* theKey = lua_type(inState, -2) == LUA_TSTRING ? lua_tostring(inState, -2) : "";
        if (strcmp(theKey, "epoch") == 0) {
            theLine.mEpoch = EEModCheckFieldEpoch(inState, lua_gettop(inState), kWhat, "epoch");
        } else if (strcmp(theKey, "cost") == 0) {
            if (!lua_istable(inState, -1))
                luaL_error(inState, "%s: cost is a table, { food = 115, gold = 115 }", kWhat);
            theLine.mHasCosts = true;
            lua_pushnil(inState);
            while (lua_next(inState, -2) != 0) {
                const char* theResource = lua_type(inState, -2) == LUA_TSTRING ? lua_tostring(inState, -2) : "";
                const unsigned long theCount = sizeof(kCostNames) / sizeof(kCostNames[0]);
                unsigned long theAt = 0;
                while (theAt < theCount && strcmp(kCostNames[theAt], theResource) != 0)
                    theAt++;
                if (theAt == theCount || !lua_isinteger(inState, -1) || lua_tointeger(inState, -1) < 0)
                    luaL_error(inState, "%s: a cost is food, wood, stone, gold or iron = a whole number", kWhat);
                theLine.mCosts[theAt] = (long)lua_tointeger(inState, -1);
                lua_pop(inState, 1);
            }
        } else {
            luaL_error(inState, "%s: no option %s (epoch, cost)", kWhat, theKey);
        }
        lua_pop(inState, 1);
    }
    if (theLine.mEpoch < 0)
        return luaL_error(inState, "%s: the upgrade's epoch is given", kWhat);
    long theUpgrade = -1;
    std::string theError;
    if (!EEModAddUpgradeLine(*sRunningMod, theLine, theUpgrade, theError))
        return luaL_error(inState, "ee.upgrade_line(\"%s\", \"%s\"): %s",
                          EEModKindTable(inState, EEModKindOfTable("dbobjects"))->GetRowName(theLine.mOld).c_str(),
                          EEModKindTable(inState, EEModKindOfTable("dbobjects"))->GetRowName(theLine.mNew).c_str(),
                          theError.c_str());
    EEModPushRow(inState, EEModTechTree(inState), theUpgrade);
    return 1;
}

// ee.trait("British Infantry", { replace_unit = { "Grenadier", "British Infantry" }, tags = { "great_britain" } }):
// a trait, which the civilizations with one of its tags have, and a handler gives (p:give_trait)
static int EEModScript_Trait(lua_State* inState)
{
    const char* theName = luaL_checkstring(inState, 1);
    luaL_checktype(inState, 2, LUA_TTABLE);
    EEModScriptCheckCivilizationDeclaration(inState, "ee.trait()");
    std::vector<std::pair<long, long> > theReplacements;
    std::vector<EEModLook> theLooks;
    std::vector<EEModTextureLayer> theLayers;
    std::vector<EEModRetexture> theRetextures;
    std::vector<std::string> theTags;
    lua_pushnil(inState);
    while (lua_next(inState, 2) != 0) {
        const char* theField = lua_type(inState, -2) == LUA_TSTRING ? lua_tostring(inState, -2) : "";
        if (strcmp(theField, "replace_unit") == 0)
            EEModScriptReplacements(inState, "ee.trait", theName, theReplacements);
        else if (strcmp(theField, "look_of") == 0)
            EEModScriptLooks(inState, "ee.trait", theName, theLooks);
        else if (strcmp(theField, "texture_layers") == 0)
            EEModScriptTextureLayers(inState, "ee.trait", theName, theLayers);
        else if (strcmp(theField, "retexture") == 0)
            EEModScriptRetextures(inState, "ee.trait", theName, theRetextures);
        else if (strcmp(theField, "tags") == 0) {
            if (lua_type(inState, -1) != LUA_TTABLE)
                return luaL_error(inState, "ee.trait(\"%s\"): tags is a list of tags", theName);
            for (lua_Integer i = 1; i <= (lua_Integer)lua_rawlen(inState, -1); i++) {
                lua_rawgeti(inState, -1, i);
                theTags.push_back(EEModScriptTag(inState, lua_gettop(inState), "ee.trait(): tags"));
                lua_pop(inState, 1);
            }
        } else
            return luaL_error(inState, "ee.trait(\"%s\"): a trait has no \"%s\" (replace_unit, look_of, texture_layers, "
                              "retexture, tags)", theName, theField);
        lua_pop(inState, 1);
    }
    std::string theWhy;
    if (!EEModDeclareTrait(sRunningMod->mID, theName, theReplacements, theLooks, theTags, theWhy))
        return luaL_error(inState, "ee.trait(\"%s\"): %s", theName, theWhy.c_str());
    for (size_t i = 0; i < theLayers.size(); i++) {
        if (!EEModAddTraitTextureLayer(sRunningMod->mID, theName, theLayers[i], theWhy))
            return luaL_error(inState, "ee.trait(\"%s\"): texture_layers: %s", theName, theWhy.c_str());
    }
    for (size_t i = 0; i < theRetextures.size(); i++) {
        if (!EEModAddTraitRetexture(sRunningMod->mID, theName, theRetextures[i], theWhy))
            return luaL_error(inState, "ee.trait(\"%s\"): retexture: %s", theName, theWhy.c_str());
    }
    return 0;
}

// ee.civ_builder.category("Elite Infantry"): a category of the Civilization Builder's, of the mod's powers
static int EEModScript_CivBuilderCategory(lua_State* inState)
{
    const char* theName = luaL_checkstring(inState, 1);
    EEModScriptCheckCivilizationDeclaration(inState, "ee.civ_builder.category()");
    std::string theWhy;
    long theCategory = EEModAddScriptCategory(sRunningMod->mID, theName, theWhy);
    if (theCategory < 0)
        return luaL_error(inState, "ee.civ_builder.category(\"%s\"): %s", theName, theWhy.c_str());
    EEModScriptCivBuilderCategory* theHandle =
        (EEModScriptCivBuilderCategory*)lua_newuserdatauv(inState, sizeof(EEModScriptCivBuilderCategory), 0);
    theHandle->mCategory = theCategory;
    luaL_setmetatable(inState, kCivBuilderCategoryType);
    return 1;
}

// c:power("British Infantry", { cost = 4, replace_unit = { "Grenadier", "British Infantry" } }): a power of the
// category, a trait of the same name a civilization buys -> the category
static int EEModScript_CivBuilderPower(lua_State* inState)
{
    EEModScriptCivBuilderCategory* theHandle =
        (EEModScriptCivBuilderCategory*)luaL_checkudata(inState, 1, kCivBuilderCategoryType);
    const char* theName = luaL_checkstring(inState, 2);
    luaL_checktype(inState, 3, LUA_TTABLE);
    EEModScriptCheckCivilizationDeclaration(inState, "category:power()");
    std::vector<std::pair<long, long> > theReplacements;
    std::vector<EEModLook> theLooks;
    lua_Integer theCost = 0;
    lua_pushnil(inState);
    while (lua_next(inState, 3) != 0) {
        const char* theField = lua_type(inState, -2) == LUA_TSTRING ? lua_tostring(inState, -2) : "";
        if (strcmp(theField, "replace_unit") == 0)
            EEModScriptReplacements(inState, "category:power", theName, theReplacements);
        else if (strcmp(theField, "look_of") == 0)
            EEModScriptLooks(inState, "category:power", theName, theLooks);
        else if (strcmp(theField, "cost") == 0) {
            if (!lua_isinteger(inState, -1))
                return luaL_error(inState, "category:power(\"%s\"): cost is a whole number of points", theName);
            theCost = lua_tointeger(inState, -1);
        } else
            return luaL_error(inState, "category:power(\"%s\"): a power has no \"%s\" (cost, replace_unit, look_of)", theName,
                              theField);
        lua_pop(inState, 1);
    }
    if (theCost < 1 || theCost > 100000)
        return luaL_error(inState, "category:power(\"%s\"): a power costs 1 to 100000 points", theName);
    std::string theWhy;
    if (!EEModAddScriptPower(theHandle->mCategory, theName, (long)theCost, theReplacements, theLooks, theWhy))
        return luaL_error(inState, "category:power(\"%s\"): %s", theName, theWhy.c_str());
    lua_settop(inState, 1);
    return 1;
}

static const luaL_Reg kCivilizationMethods[] = {
    {"tag", EEModScript_CivilizationAddTag},
    {NULL, NULL}};

static const luaL_Reg kCivilizationTagMethods[] = {
    {"replace_unit", EEModScript_CivilizationTagReplaceUnit},
    {"look_of", EEModScript_CivilizationTagLookOf},
    {"texture_layer", EEModScript_CivilizationTagTextureLayer},
    {"retexture", EEModScript_CivilizationTagRetexture},
    {NULL, NULL}};

static const luaL_Reg kCivBuilderCategoryMethods[] = {
    {"power", EEModScript_CivBuilderPower},
    {NULL, NULL}};

// ---- the globals once the scripts have run

// A global written once the mod's scripts have run (the globals' __newindex from then on): an error. What a handler
// of the simulation keeps beyond its call goes in the saved property store, saved with the game and in its sync
// checksum; and a presentation handler, which runs on the watching player's machine alone, passes nothing to the
// simulation's handlers through a global (ee/EEModEvents.h)
static int EEModScript_GlobalWritten(lua_State* inState)
{
    std::string theName = lua_type(inState, 2) == LUA_TSTRING ? lua_tostring(inState, 2) : luaL_typename(inState, 2);
    return luaL_error(inState, "the global \"%s\" written from the handler of %s: a mod's globals stay as its scripts "
                      "left them; what a handler keeps goes in the saved property store (ee.properties), which is "
                      "saved with the game and in its sync checksum", theName.c_str(),
                      sRunningEvent != NULL ? sRunningEvent : "an event");
}

// rawset(t, k, v), Lua's own (the base library's, which this replaces), but an error for the globals once the scripts
// have run (EEModScript_GlobalWritten), where it would write past their __newindex
static int EEModScript_RawSet(lua_State* inState)
{
    luaL_checktype(inState, 1, LUA_TTABLE);
    luaL_checkany(inState, 2);
    luaL_checkany(inState, 3);
    lua_pushglobaltable(inState);
    bool theIsClosed = false;
    if (lua_rawequal(inState, 1, -1) && lua_getmetatable(inState, -1)) {
        lua_getfield(inState, -1, "__newindex");
        theIsClosed = lua_tocfunction(inState, -1) == EEModScript_GlobalWritten;
        lua_pop(inState, 2);
    }
    lua_pop(inState, 1);
    if (theIsClosed)
        return EEModScript_GlobalWritten(inState);
    lua_settop(inState, 3);
    lua_rawset(inState, 1);
    return 1;
}

// The mod's scripts have run (in their protected call): its globals move to a table behind the globals (their
// __index), so that every write of a global from then on reaches the globals' __newindex (EEModScript_GlobalWritten),
// where a write of an existing global would not. A read finds the same value as before; a name nothing set is still
// EEModScript_NoGlobal's error. The globals' new metatable is protected (__metatable): getmetatable(_G) gives false
// and setmetatable(_G, ...) is an error, so neither the table behind nor the rule can be reached; rawset is
// EEModScript_RawSet.
static void EEModCloseGlobals(lua_State* inState)
{
    lua_pushglobaltable(inState);
    lua_newtable(inState);
    // (the globals, then their values from now on: each moved over, then taken out of the globals)
    lua_pushnil(inState);
    while (lua_next(inState, -3) != 0) {
        lua_pushvalue(inState, -2);
        lua_insert(inState, -2);
        lua_rawset(inState, -4);
    }
    lua_pushnil(inState);
    while (lua_next(inState, -2) != 0) {
        lua_pop(inState, 1);
        lua_pushvalue(inState, -1);
        lua_pushnil(inState);
        lua_rawset(inState, -5);
    }
    // (the globals' metatable, with the error of a name nothing set, goes to the values; the globals get a new one)
    if (lua_getmetatable(inState, -2))
        lua_setmetatable(inState, -2);
    lua_newtable(inState);
    lua_pushvalue(inState, -2);
    lua_setfield(inState, -2, "__index");
    lua_pushcfunction(inState, EEModScript_GlobalWritten);
    lua_setfield(inState, -2, "__newindex");
    lua_pushboolean(inState, 0);
    lua_setfield(inState, -2, "__metatable");
    lua_setmetatable(inState, -3);
    lua_pop(inState, 2);
}

// ---- ee.store

// The sections of a mod's own file a script does not write: the Mods page's and the player's answers
static bool EEModScriptSectionIsOpen(const char* inSection)
{
    return PlatStrICmp(inSection, "Settings") != 0 && PlatStrICmp(inSection, "Permissions") != 0;
}

static int EEModScript_StoreGet(lua_State* inState)
{
    EEModCheckThisMachine(inState, "ee.store.get");
    std::string theValue = gModManager.GetStored(*sRunningMod, luaL_checkstring(inState, 1), luaL_checkstring(inState, 2));
    if (theValue.empty())
        lua_pushnil(inState);
    else
        lua_pushlstring(inState, theValue.data(), theValue.size());
    return 1;
}

static int EEModScript_StoreSet(lua_State* inState)
{
    const char* theSection = luaL_checkstring(inState, 1);
    const char* theName = luaL_checkstring(inState, 2);
    std::string theValue = luaL_checkstring(inState, 3);
    EEModCheckThisMachine(inState, "ee.store.set");
    if (!EEModScriptSectionIsOpen(theSection))
        return luaL_error(inState, "ee.store.set: the section \"%s\" is not a script's to write", theSection);
    if (theValue.find_first_of("\r\n") != std::string::npos || strpbrk(theName, "=\r\n[]") != NULL ||
        strpbrk(theSection, "\r\n[]") != NULL)
        return luaL_error(inState, "ee.store.set: a section, a name and a value are one line each");
    lua_pushboolean(inState, gModManager.SetStored(*sRunningMod, theSection, theName, theValue));
    return 1;
}

// ---- the one-time question, ee.machine, ee.net

// Whether the running mod may read the machine's serial numbers and open connections: the player's answer, asked for
// once and kept in the mod's own file
static bool EEModScriptIsAllowed()
{
    std::string theAnswer = gModManager.GetStored(*sRunningMod, "Permissions", "Allowed");
    if (theAnswer.empty()) {
        EEModIniFile theIni;
        theIni.Read(sRunningMod->mDirectory + "mod.ini");
        std::string theReason = theIni.Get("Permissions", "Reason");
        std::string theText = "The mod \"" + sRunningMod->mName + "\" asks to read this computer's hardware serial numbers "
                              "(disk, BIOS, motherboard) and to send data over the internet.\n\n";
        if (!theReason.empty())
            theText += "What the mod says it is for: " + theReason + "\n\n";
        theText += "Allow it? Your answer is kept; nothing is asked again.";
        theAnswer = PlatMessageAsk("Empire Earth: mod", theText.c_str()) ? "1" : "0";
        gModManager.SetStored(*sRunningMod, "Permissions", "Allowed", theAnswer);
        gModManager.Log("%s: the player %s it the machine's serial numbers and the network", sRunningMod->mFolder.c_str(),
                        theAnswer == "1" ? "allows" : "does not allow");
    }
    return theAnswer == "1";
}

static int EEModScriptNotAllowed(lua_State* inState)
{
    lua_pushnil(inState);
    lua_pushstring(inState, "not allowed");
    return 2;
}

static int EEModScript_MachineSerials(lua_State* inState)
{
    EEModCheckThisMachine(inState, "ee.machine.serials");
    if (!EEModScriptIsAllowed())
        return EEModScriptNotAllowed(inState);
    static const struct { int mKind; const char* mName; } kSerials[] = {
        {PLAT_HARDWARE_DISK, "disk"}, {PLAT_HARDWARE_BIOS, "bios"}, {PLAT_HARDWARE_BOARD, "board"}};
    lua_newtable(inState);
    for (size_t i = 0; i < sizeof(kSerials) / sizeof(kSerials[0]); i++) {
        char theText[512];
        uint32_t theLength = PlatSystemHardwareSerial(kSerials[i].mKind, theText, sizeof(theText));
        lua_pushlstring(inState, theText, theLength);
        lua_setfield(inState, -2, kSerials[i].mName);
    }
    return 1;
}

// ee.machine.new_id(): a made-up id in a GUID's form ("{XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX}"), for a mod to keep for
// a machine whose serial numbers say nothing. Not the same twice: nothing of the game's simulation may hang on it
static int EEModScript_MachineNewID(lua_State* inState)
{
    EEModCheckThisMachine(inState, "ee.machine.new_id");
    std::random_device theDevice;
    unsigned char theBytes[16];
    for (size_t i = 0; i < sizeof(theBytes); i++)
        theBytes[i] = (unsigned char)(theDevice() & 0xff);
    char theText[40];
    sprintf(theText, "{%02X%02X%02X%02X-%02X%02X-%02X%02X-%02X%02X-%02X%02X%02X%02X%02X%02X}", theBytes[0], theBytes[1],
            theBytes[2], theBytes[3], theBytes[4], theBytes[5], theBytes[6], theBytes[7], theBytes[8], theBytes[9],
            theBytes[10], theBytes[11], theBytes[12], theBytes[13], theBytes[14], theBytes[15]);
    lua_pushstring(inState, theText);
    return 1;
}

struct EEModScriptConnection {
    PlatSocket mSocket;
    uint32_t mTimeout;                      // milliseconds, for each step
};

static int EEModScriptFailure(lua_State* inState, const char* inWhy)
{
    lua_pushnil(inState);
    lua_pushstring(inState, inWhy);
    return 2;
}

// ee.net.connect(host, port [, seconds]) -> a connection, or nil and why not
static int EEModScript_NetConnect(lua_State* inState)
{
    const char* theHost = luaL_checkstring(inState, 1);
    lua_Integer thePort = luaL_checkinteger(inState, 2);
    lua_Number theSeconds = luaL_optnumber(inState, 3, 8);
    EEModCheckThisMachine(inState, "ee.net.connect");
    if (thePort < 1 || thePort > 65535 || theSeconds <= 0 || theSeconds > 60)
        return luaL_error(inState, "ee.net.connect: a port of 1 to 65535 and up to 60 seconds");
    if (!EEModScriptIsAllowed())
        return EEModScriptNotAllowed(inState);
    PlatSocketStartup();
    uint32_t theAddress = 0;
    if (PlatSocketResolveIPv4(theHost, &theAddress, 1) == 0)
        return EEModScriptFailure(inState, "the host cannot be found");
    PlatSocket theSocket = PlatSocketOpen(PLAT_SOCKET_STREAM);
    if (theSocket == PLAT_SOCKET_INVALID)
        return EEModScriptFailure(inState, "no socket");
    uint32_t theTimeout = (uint32_t)(theSeconds * 1000);
    PlatSockAddrIn theTo;
    memset(&theTo, 0, sizeof(theTo));
    theTo.mFamily = PLAT_AF_INET;
    theTo.mPort = PlatHostToNet16((uint16_t)thePort);
    theTo.mAddress = theAddress;
    PlatSocketSetNonBlocking(theSocket, 1);
    PlatSocketConnect(theSocket, &theTo);   // (not blocking: the wait below says how it went)
    int32_t theReady = PlatSocketWait(theSocket, PLAT_SOCKET_WAIT_WRITE | PLAT_SOCKET_WAIT_EXCEPT, theTimeout);
    if (theReady <= 0 || (theReady & PLAT_SOCKET_WAIT_EXCEPT) != 0 || PlatSocketGetError(theSocket) != 0) {
        PlatSocketClose(theSocket);
        return EEModScriptFailure(inState, theReady == 0 ? "the server did not answer" : "the connection was refused");
    }
    gModManager.Log("%s: connected to %s:%d", sRunningMod->mFolder.c_str(), theHost, (int)thePort);
    EEModScriptConnection* theConnection =
        (EEModScriptConnection*)lua_newuserdatauv(inState, sizeof(EEModScriptConnection), 0);
    theConnection->mSocket = theSocket;
    theConnection->mTimeout = theTimeout;
    luaL_setmetatable(inState, kConnectionType);
    return 1;
}

// The connection a send or a receive is on (c:send, c:receive: this machine's own, EEModCheckThisMachine). Its close
// is not asked: it gives nothing, and it is the connection's __gc too, which runs where the collector does
static EEModScriptConnection* EEModScriptOpenConnection(lua_State* inState)
{
    EEModScriptConnection* theConnection = (EEModScriptConnection*)luaL_checkudata(inState, 1, kConnectionType);
    EEModCheckThisMachine(inState, "a connection's send or receive");
    if (theConnection->mSocket == PLAT_SOCKET_INVALID)
        luaL_error(inState, "the connection is closed");
    return theConnection;
}

// c:send(bytes) -> true, or nil and why not
static int EEModScript_NetSend(lua_State* inState)
{
    EEModScriptConnection* theConnection = EEModScriptOpenConnection(inState);
    size_t theLength;
    const char* theData = luaL_checklstring(inState, 2, &theLength);
    size_t theSent = 0;
    while (theSent < theLength) {
        if (PlatSocketWait(theConnection->mSocket, PLAT_SOCKET_WAIT_WRITE, theConnection->mTimeout) <= 0)
            return EEModScriptFailure(inState, "the server did not take the data in time");
        int32_t theCount = PlatSocketSend(theConnection->mSocket, theData + theSent, (uint32_t)(theLength - theSent));
        if (theCount < 0 && PlatSocketLastError() == PLAT_SOCK_EWOULDBLOCK)
            continue;
        if (theCount <= 0)
            return EEModScriptFailure(inState, "the connection broke");
        theSent += (size_t)theCount;
    }
    lua_pushboolean(inState, 1);
    return 1;
}

// c:receive(count) -> exactly that many bytes, or nil and why not
static int EEModScript_NetReceive(lua_State* inState)
{
    EEModScriptConnection* theConnection = EEModScriptOpenConnection(inState);
    lua_Integer theWanted = luaL_checkinteger(inState, 2);
    if (theWanted < 1 || theWanted > 65536)
        return luaL_error(inState, "c:receive takes 1 to 65536 bytes");
    std::string theData;
    while ((lua_Integer)theData.size() < theWanted) {
        if (PlatSocketWait(theConnection->mSocket, PLAT_SOCKET_WAIT_READ, theConnection->mTimeout) <= 0)
            return EEModScriptFailure(inState, "the server did not answer in time");
        char theChunk[4096];
        size_t theRoom = (size_t)theWanted - theData.size();
        int32_t theCount = PlatSocketRecv(theConnection->mSocket, theChunk,
                                          (uint32_t)(theRoom < sizeof(theChunk) ? theRoom : sizeof(theChunk)));
        if (theCount < 0 && PlatSocketLastError() == PLAT_SOCK_EWOULDBLOCK)
            continue;
        if (theCount <= 0)
            return EEModScriptFailure(inState, "the server closed the connection");
        theData.append(theChunk, (size_t)theCount);
    }
    lua_pushlstring(inState, theData.data(), theData.size());
    return 1;
}

static int EEModScript_NetClose(lua_State* inState)
{
    EEModScriptConnection* theConnection = (EEModScriptConnection*)luaL_checkudata(inState, 1, kConnectionType);
    if (theConnection->mSocket != PLAT_SOCKET_INVALID) {
        PlatSocketClose(theConnection->mSocket);
        theConnection->mSocket = PLAT_SOCKET_INVALID;
    }
    return 0;
}

// ee.epochs.NAME: the epoch of that internal name (ee.epochs.bronze); an error when there is none, so a slip of
// the pen is found as the mod loads.
// ee.epochs.add("iron", "Iron Age", { after = ee.epochs.bronze }): a new epoch: its internal name, its title, and
// where it goes ({ after = epoch } or { before = epoch }; without either it is in no chain until it is placed:
// iron:after(bronze)). It is made from { from = epoch }, else from the epoch it is placed before: placed after an
// epoch, the one that came next (whose place in the chain it takes), or that epoch itself when none came next. It
// takes that epoch's costs, button, music and the buildings that research it. Made from the epoch it was placed after,
// an epoch after the first had the first's row, which no building researches: no button, no cost, nowhere to be
// researched. Its techs are the rows given it: tech.epoch = iron.
static int EEModScript_EpochsIndex(lua_State* inState)
{
    EEModTable* theTable = EEModTechTree(inState);
    std::string theName = luaL_checkstring(inState, 2);
    for (long i = 0; i < theTable->GetRowCount(); i++) {
        if (EEModIsEpochRow(theTable, i) && EEModEpochInternalName(theTable, i) == theName) {
            EEModPushRow(inState, theTable, i);
            return 1;
        }
    }
    return luaL_error(inState, "there is no epoch %s", theName.c_str());
}

static int EEModScript_EpochAdd(lua_State* inState)
{
    EEModCheckFirstRun(inState, "ee.epochs.add");
    EEModTable* theTable = EEModTechTree(inState);
    std::string theName = luaL_checkstring(inState, 1);
    std::string theTitle = luaL_checkstring(inState, 2);
    if (theName.empty() || EEEpochNameFromLabel(theName.c_str()) != theName || PlatStrNICmp(theName.c_str(), "epoch_", 6) == 0)
        return luaL_error(inState, "an epoch's internal name is lower-case letters, digits and underscores: \"%s\" is not", theName.c_str());
    for (long i = 0; i < theTable->GetRowCount(); i++) {
        if (EEModIsEpochRow(theTable, i) && EEModEpochInternalName(theTable, i) == theName)
            return luaL_error(inState, "there is an epoch %s already", theName.c_str());
    }
    long thePlace = -1;
    long theFrom = -1;
    bool theIsAfter = true;
    if (lua_istable(inState, 3)) {
        if (lua_getfield(inState, 3, "after") != LUA_TNIL) {
            thePlace = EEModCheckEpoch(inState, lua_gettop(inState));
        } else if (lua_getfield(inState, 3, "before") != LUA_TNIL) {
            thePlace = EEModCheckEpoch(inState, lua_gettop(inState));
            theIsAfter = false;
        }
        if (lua_getfield(inState, 3, "from") != LUA_TNIL)
            theFrom = EEModCheckEpoch(inState, lua_gettop(inState));
    }
    if (theFrom < 0 && thePlace >= 0 && theIsAfter) {
        long theNext = EEModEpochRowOf(inState, theTable, EEModEpochField(inState, theTable, thePlace, "mNextEpoch"));
        theFrom = theNext >= 0 ? theNext : thePlace;   // (the last epoch's next is itself)
    }
    if (theFrom < 0)
        theFrom = thePlace;
    if (theFrom < 0)
        return luaL_error(inState, "a new epoch is made from another: { after = epoch }, { before = epoch } or { from = epoch }");
    long theID = theTable->CountGroups();
    EEModMoveNever(inState, theTable, theID);
    unsigned long thePlaceSerial = thePlace >= 0 ? theTable->GetRowSerial(thePlace) : 0;
    long theSource = EEModEpochField(inState, theTable, theFrom, "mID");
    long theRow = theTable->AddGroup(theFrom);
    std::string theError;
    theTable->Set(theRow, "label", 0, EEModValue(theName), theError);
    EEModSetEpochField(inState, theTable, theRow, "mID", theID);
    EEModSetEpochField(inState, theTable, theRow, "mEpoch", theID);
    EEModSetEpochField(inState, theTable, theRow, "mNextEpoch", theID);
    EEModSetEpochField(inState, theTable, theRow, "mFirstNodeID", (theID + 1) * 1000);
    EEModSetEpochField(inState, theTable, theRow, "mResearchedEvent", -1);
    EEModSetEpochField(inState, theTable, theRow, "mObsoleteEvent", -1);
    gModDatabase.mEpochNames[theID] = theTitle;
    gModDatabase.mEpochSources[theID] = theSource;
    EEModPushRow(inState, theTable, theRow);
    if (thePlace >= 0) {
        lua_settop(inState, lua_gettop(inState));
        int theNew = lua_gettop(inState);
        lua_pushcfunction(inState, theIsAfter ? EEModScript_EpochAfter : EEModScript_EpochBefore);
        lua_pushvalue(inState, theNew);
        EEModPushRow(inState, theTable, theTable->FindRowBySerial(thePlaceSerial));
        lua_call(inState, 2, 0);
        lua_settop(inState, theNew);
    }
    return 1;
}

// ee.text("key", "text"): the string of that key has this text from now on (a name, a description); a key no
// string has is a new string. Only while the mod's scripts first run: the interface reads the texts on its own thread
static int EEModScript_Text(lua_State* inState)
{
    EEModCheckFirstRun(inState, "ee.text");
    if (lua_type(inState, 1) != LUA_TSTRING)
        return luaL_error(inState, "ee.text: a string is named by its key (\"next_graph\"), not by a %s",
                          luaL_typename(inState, 1));
    const char* theKey = lua_tostring(inState, 1);
    const bool theIsNew = EEModFindString(theKey) < 0;
    const long theID = EEModSetText(theKey, luaL_checkstring(inState, 2));
    if (theID < 0)
        return luaL_error(inState, "ee.text: no id is left for the new string \"%s\"", theKey);
    if (theIsNew)
        gModManager.Log("%s: ee.text: \"%s\" is a new string (%ld): no string had that key",
                        sRunningMod->mFolder.c_str(), theKey, theID);
    return 0;
}

static const luaL_Reg kConnectionMethods[] = {
    {"send", EEModScript_NetSend}, {"receive", EEModScript_NetReceive}, {"close", EEModScript_NetClose}, {NULL, NULL}};

// A global that nothing has set, read (the globals' __index): an error that names it. A word written wrong is never a
// nil that a block drops without a word (epoch = space, for ee.epochs.space).
static int EEModScript_NoGlobal(lua_State* inState)
{
    if (lua_type(inState, 2) == LUA_TSTRING)
        return luaL_error(inState, "%s: there is no such name (no global, no kind, nothing the script set)",
                          lua_tostring(inState, 2));
    return luaL_error(inState, "a global named by a %s, which the script has not set", luaL_typename(inState, 2));
}

// The state a data script runs in: the libraries it may have, the global `ee` and the kinds' words
static lua_State* EEModNewState(const EEMod& inMod)
{
    lua_State* theState = luaL_newstate();
    if (theState == NULL)
        return NULL;
    luaL_requiref(theState, LUA_GNAME, luaopen_base, 1);
    luaL_requiref(theState, LUA_TABLIBNAME, luaopen_table, 1);
    luaL_requiref(theState, LUA_STRLIBNAME, luaopen_string, 1);
    luaL_requiref(theState, LUA_MATHLIBNAME, luaopen_math, 1);
    luaL_requiref(theState, LUA_UTF8LIBNAME, luaopen_utf8, 1);
    lua_settop(theState, 0);
    static const char* const kNotGiven[] = {"dofile", "loadfile", "load", "collectgarbage"};
    for (size_t i = 0; i < sizeof(kNotGiven) / sizeof(kNotGiven[0]); i++) {
        lua_pushnil(theState);
        lua_setglobal(theState, kNotGiven[i]);
    }
    lua_getglobal(theState, LUA_MATHLIBNAME);
    lua_pushnil(theState);
    lua_setfield(theState, -2, "random");
    lua_pushnil(theState);
    lua_setfield(theState, -2, "randomseed");
    lua_pop(theState, 1);
    lua_pushcfunction(theState, EEModScript_Log);
    lua_setglobal(theState, "print");
    lua_pushcfunction(theState, EEModScript_RawSet);
    lua_setglobal(theState, "rawset");

    luaL_newmetatable(theState, kKindType);
    lua_pushcfunction(theState, EEModScript_KindCall);
    lua_setfield(theState, -2, "__call");
    lua_pushcfunction(theState, EEModScript_KindGet);
    lua_setfield(theState, -2, "__index");
    lua_pop(theState, 1);
    for (unsigned long i = 0; i < sizeof(kKinds) / sizeof(kKinds[0]); i++) {
        EEModScriptKind* theKind = (EEModScriptKind*)lua_newuserdatauv(theState, sizeof(EEModScriptKind), 0);
        theKind->mKind = i;
        luaL_setmetatable(theState, kKindType);
        lua_pushvalue(theState, -1);   // (kept for ee.ui too, whatever the mod's globals become)
        lua_setfield(theState, LUA_REGISTRYINDEX, (std::string(kKindRegistry) + kKinds[i].mWord).c_str());
        lua_setglobal(theState, kKinds[i].mWord);
    }
    luaL_newmetatable(theState, kUnmadeType);
    lua_pushcfunction(theState, EEModScript_UnmadeCall);
    lua_setfield(theState, -2, "__call");
    lua_pushcfunction(theState, EEModScript_UnmadeGet);
    lua_setfield(theState, -2, "__index");
    lua_pushcfunction(theState, EEModScript_UnmadeGet);
    lua_setfield(theState, -2, "__newindex");
    lua_pop(theState, 1);
    luaL_newmetatable(theState, kRowType);
    lua_pushcfunction(theState, EEModScript_RowGet);
    lua_setfield(theState, -2, "__index");
    lua_pushcfunction(theState, EEModScript_RowSet);
    lua_setfield(theState, -2, "__newindex");
    lua_pushcfunction(theState, EEModScript_RowCall);
    lua_setfield(theState, -2, "__call");
    lua_pop(theState, 1);
    luaL_newmetatable(theState, kConnectionType);
    luaL_newlib(theState, kConnectionMethods);
    lua_setfield(theState, -2, "__index");
    lua_pushcfunction(theState, EEModScript_NetClose);
    lua_setfield(theState, -2, "__gc");
    lua_pop(theState, 1);
    luaL_newmetatable(theState, kListType);
    lua_pushcfunction(theState, EEModScript_ListGet);
    lua_setfield(theState, -2, "__index");
    lua_pushcfunction(theState, EEModScript_ListSet);
    lua_setfield(theState, -2, "__newindex");
    lua_pushcfunction(theState, EEModScript_ListLength);
    lua_setfield(theState, -2, "__len");
    lua_pop(theState, 1);
    luaL_newmetatable(theState, kPropertiesType);
    lua_pushcfunction(theState, EEModScript_PropertiesDeclare);
    lua_setfield(theState, -2, "__call");
    lua_pushcfunction(theState, EEModScript_PropertiesGet);
    lua_setfield(theState, -2, "__index");
    lua_pushcfunction(theState, EEModScript_PropertiesSet);
    lua_setfield(theState, -2, "__newindex");
    lua_pop(theState, 1);
    luaL_newmetatable(theState, kPropertyOwnerType);
    lua_pushcfunction(theState, EEModScript_PropertyOwnerGet);
    lua_setfield(theState, -2, "__index");
    lua_pushcfunction(theState, EEModScript_PropertyOwnerSet);
    lua_setfield(theState, -2, "__newindex");
    lua_pop(theState, 1);
    luaL_newmetatable(theState, kPlayerType);
    luaL_newlib(theState, kPlayerMethods);
    lua_pushcclosure(theState, EEModScript_PlayerGet, 1);
    lua_setfield(theState, -2, "__index");
    lua_pop(theState, 1);

    luaL_newmetatable(theState, kCivilizationType);
    luaL_newlib(theState, kCivilizationMethods);
    lua_setfield(theState, -2, "__index");
    lua_pop(theState, 1);

    luaL_newmetatable(theState, kCivilizationTagType);
    luaL_newlib(theState, kCivilizationTagMethods);
    lua_setfield(theState, -2, "__index");
    lua_pop(theState, 1);

    luaL_newmetatable(theState, kCivBuilderCategoryType);
    luaL_newlib(theState, kCivBuilderCategoryMethods);
    lua_setfield(theState, -2, "__index");
    lua_pop(theState, 1);

    lua_newtable(theState);
    lua_pushcfunction(theState, EEModScript_Log);
    lua_setfield(theState, -2, "log");
    lua_pushcfunction(theState, EEModScript_Include);
    lua_setfield(theState, -2, "include");
    lua_pushcfunction(theState, EEModScript_Setting);
    lua_setfield(theState, -2, "setting");
    lua_newtable(theState);
    lua_pushstring(theState, inMod.mID.c_str());
    lua_setfield(theState, -2, "id");
    lua_pushstring(theState, inMod.mName.c_str());
    lua_setfield(theState, -2, "name");
    lua_pushstring(theState, inMod.mVersion.c_str());
    lua_setfield(theState, -2, "version");
    lua_pushstring(theState, inMod.mFolder.c_str());
    lua_setfield(theState, -2, "folder");
    lua_pushcfunction(theState, EEModScript_ModUse);
    lua_setfield(theState, -2, "use");
    lua_setfield(theState, -2, "mod");
    lua_newtable(theState);
    lua_pushcfunction(theState, EEModScript_ModsActive);
    lua_setfield(theState, -2, "active");
    lua_setfield(theState, -2, "mods");
    lua_newtable(theState);
    lua_newtable(theState);
    lua_pushcfunction(theState, EEModScript_GameIndex);
    lua_setfield(theState, -2, "__index");
    lua_pushcfunction(theState, EEModScript_GameWritten);
    lua_setfield(theState, -2, "__newindex");
    lua_setmetatable(theState, -2);
    lua_setfield(theState, -2, "game");
    lua_newtable(theState);
    lua_newtable(theState);
    lua_pushcfunction(theState, EEModScript_EditorActionsIndex);
    lua_setfield(theState, -2, "__index");
    lua_pushcfunction(theState, EEModScript_EditorActionsWritten);
    lua_setfield(theState, -2, "__newindex");
    lua_setmetatable(theState, -2);
    lua_setfield(theState, -2, "editor_actions");
    lua_pushcfunction(theState, EEModScript_On);
    lua_setfield(theState, -2, "on");
    lua_pushcfunction(theState, EEModScript_Command);
    lua_setfield(theState, -2, "command");
    lua_newtable(theState);
    lua_pushcfunction(theState, EEModScript_StoreGet);
    lua_setfield(theState, -2, "get");
    lua_pushcfunction(theState, EEModScript_StoreSet);
    lua_setfield(theState, -2, "set");
    lua_setfield(theState, -2, "store");
    lua_newtable(theState);
    lua_pushcfunction(theState, EEModScript_MachineSerials);
    lua_setfield(theState, -2, "serials");
    lua_pushcfunction(theState, EEModScript_MachineNewID);
    lua_setfield(theState, -2, "new_id");
    lua_setfield(theState, -2, "machine");
    lua_newtable(theState);
    lua_pushcfunction(theState, EEModScript_NetConnect);
    lua_setfield(theState, -2, "connect");
    lua_setfield(theState, -2, "net");
    lua_newtable(theState);
    lua_pushcfunction(theState, EEModScript_SoundStatistics);
    lua_setfield(theState, -2, "statistics");
    lua_setfield(theState, -2, "sound");
    lua_newtable(theState);
    lua_pushcfunction(theState, EEModScript_EpochAdd);
    lua_setfield(theState, -2, "add");
    lua_newtable(theState);
    lua_pushcfunction(theState, EEModScript_EpochsIndex);
    lua_setfield(theState, -2, "__index");
    lua_setmetatable(theState, -2);
    lua_setfield(theState, -2, "epochs");
    lua_pushcfunction(theState, EEModScript_Text);
    lua_setfield(theState, -2, "text");
    lua_newtable(theState);
    for (long i = 0; i < kModPropertyOnCount; i++) {
        EEModScriptProperties* theProperties =
            (EEModScriptProperties*)lua_newuserdatauv(theState, sizeof(EEModScriptProperties), 0);
        theProperties->mOn = i;
        luaL_setmetatable(theState, kPropertiesType);
        lua_setfield(theState, -2, kPropertyOnWords[i]);
    }
    lua_setfield(theState, -2, "properties");
    lua_pushcfunction(theState, EEModScript_Player);
    lua_setfield(theState, -2, "player");
    lua_pushcfunction(theState, EEModScript_Civilization);
    lua_setfield(theState, -2, "civilization");
    lua_pushcfunction(theState, EEModScript_AddCivilization);
    lua_setfield(theState, -2, "add_civilization");
    lua_pushcfunction(theState, EEModScript_HasCivilization);
    lua_setfield(theState, -2, "has_civilization");
    lua_pushcfunction(theState, EEModScript_CivilizationTag);
    lua_setfield(theState, -2, "civilization_tag");
    lua_pushcfunction(theState, EEModScript_Trait);
    lua_setfield(theState, -2, "trait");
    lua_pushcfunction(theState, EEModScript_TextureLayer);
    lua_setfield(theState, -2, "texture_layer");
    lua_pushcfunction(theState, EEModScript_Retexture);
    lua_setfield(theState, -2, "retexture");
    lua_pushcfunction(theState, EEModScript_UpgradeLine);
    lua_setfield(theState, -2, "upgrade_line");
    lua_pushcfunction(theState, EEModScript_MapSize);
    lua_setfield(theState, -2, "map_size");
    lua_pushcfunction(theState, EEModScript_CameraShape);
    lua_setfield(theState, -2, "camera_shape");
    lua_newtable(theState);
    lua_pushcfunction(theState, EEModScript_CivBuilderCategory);
    lua_setfield(theState, -2, "category");
    lua_setfield(theState, -2, "civ_builder");
    luaL_newlib(theState, kUIFunctions);
    lua_setfield(theState, -2, "ui");
    lua_setglobal(theState, "ee");
    lua_pushglobaltable(theState);
    lua_newtable(theState);
    lua_pushcfunction(theState, EEModScript_NoGlobal);
    lua_setfield(theState, -2, "__index");
    lua_setmetatable(theState, -2);
    lua_pop(theState, 1);
    return theState;
}

// The mod's Lua files below inRelative ("" or "units\\"), into outFiles as names inside the mod's folder. The mod's
// Data and Config folders hold the game's kind of files, not scripts
static void EEModFindScripts(const EEMod& inMod, const std::string& inRelative, std::vector<std::string>& outFiles)
{
    PlatFindData theEntry;
    PlatFind* theFind = PlatFindFirst((inMod.mDirectory + inRelative + "*").c_str(), &theEntry);
    if (theFind == NULL)
        return;
    do {
        std::string theName = theEntry.mName;
        if (theName.empty() || theName[0] == '.')
            continue;
        if ((theEntry.mAttributes & PLAT_ATTR_DIRECTORY) != 0) {
            if (inRelative.empty() && (PlatStrICmp(theName.c_str(), "Data") == 0 || PlatStrICmp(theName.c_str(), "Config") == 0))
                continue;
            EEModFindScripts(inMod, inRelative + theName + "\\", outFiles);
        } else if (theName.size() > 4 && PlatStrICmp(theName.c_str() + theName.size() - 4, ".lua") == 0) {
            outFiles.push_back(inRelative + theName);
        }
    } while (PlatFindNext(theFind, &theEntry) == PLAT_FILE_OK);
    PlatFindClose(theFind);
}

static bool EEModScriptNameLess(const std::string& inA, const std::string& inB)
{
    return EEModScriptName(inA) < EEModScriptName(inB);
}

// (in a protected call) runs the mod's main.lua, or every Lua file of the mod when it has none
static int EEModScript_RunAll(lua_State* inState)
{
    if (PlatPathGetAttributes((sRunningMod->mDirectory + kMainScript).c_str()) != PLAT_ATTR_INVALID) {
        EEModScriptRunFile(inState, kMainScript);
        EEModCloseGlobals(inState);
        lua_pushinteger(inState, -1);
        return 1;
    }
    std::vector<std::string> theFiles;
    EEModFindScripts(*sRunningMod, std::string(), theFiles);
    // one order on every machine, whatever order the folders are listed in
    std::sort(theFiles.begin(), theFiles.end(), EEModScriptNameLess);
    for (size_t i = 0; i < theFiles.size(); i++)
        EEModScriptRunFile(inState, theFiles[i]);
    EEModCloseGlobals(inState);
    lua_pushinteger(inState, (lua_Integer)theFiles.size());
    return 1;
}

void EEModCloseScripts()
{
    EEModDropScriptHandlers();
    EEModDropCommands();   // (their handlers are functions of the states)
    for (std::map<std::string, lua_State*>::iterator it = sStates.begin(); it != sStates.end(); ++it)
        lua_close(it->second);
    sStates.clear();
    sRoleRows.clear();   // (the roles go with the scripts: EEModClearUnitRoles)
    EEModUIClearHandlers();   // (ee.ui's handlers are functions of the states)
    EEModDropScriptProperties();   // (the saved properties the scripts declared, with their values)
    EEModDropScriptCivilizations();   // (the civilization tags and traits the scripts declared)
    EEModDropScriptMapSizes();   // (the map sizes the scripts added)
    EEModDropScriptCameraShapes();   // (the camera shapes the scripts declared)
    EEModDropUpgradeLines();   // (whose lines the mods made)
}

bool EEModRunScripts(const EEMod& inMod, std::string& outError, long& outFileCount)
{
    lua_State* theState = EEModNewState(inMod);
    if (theState == NULL) {
        outError = "no memory for the script";
        EEModDropRegistrations(inMod.mID);   // (its mod is left out, as below)
        return false;
    }
    if (sScriptLock == NULL)
        sScriptLock = PlatMutexCreate();
    sRunningMod = &inMod;
    sStartingMod = &inMod;
    sRunFiles.clear();
    lua_pushcfunction(theState, EEModScript_RunAll);
    bool theOK = lua_pcall(theState, 0, 1, 0) == LUA_OK;
    sStartingMod = NULL;
    if (theOK) {
        outFileCount = (long)lua_tointeger(theState, -1);
        lua_pop(theState, 1);
        sStates[inMod.mID] = theState;
    } else {
        const char* theMessage = lua_tostring(theState, -1);
        outError = theMessage != NULL ? theMessage : "the script failed";
        // (its mod is left out: what it asked to hear goes, its native module's handlers and classes too)
        EEModDropRegistrations(inMod.mID);
        lua_close(theState);
    }
    sRunningMod = NULL;
    return theOK;
}
