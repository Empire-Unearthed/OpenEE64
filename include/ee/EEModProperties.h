// EEModProperties: the saved property store, the values a mod keeps on the game, a player and a unit (new unit, not
// in the original game; Mods/EEModProperties.cpp).
//
// A mod's handlers run on every machine of a game alike, but what a handler keeps for later in a variable of its own is
// on none of the game's records: a saved game does not carry it and the sync checksum does not see it, so a game
// loaded, or a player whose handler kept another value, goes on differently without a word. What a mod keeps beyond
// one handler is a field of this store instead: declared by the mod, typed, a value of it for the game, for each player
// or for each unit, saved with the game (the mods block, ee/EEModSaveBlock.h) and counted in the sync checksum
// (EEPhysics::GetOutOfSynchChecksum).
//
// A field is declared as the mods start, by its mod's script while it first runs or by its native module from its
// EEModMain (ee/EEModNative.h, EEModHost::mDeclareProperty), with its default, whose type is the field's; a
// declaration at any other time is refused, so the fields are the same on every machine of a game from its start:
//
//     ee.properties.unit { charge = 0, blessed = false }      every unit has a charge (a whole number) and blessed
//     ee.properties.player { kills = 0 }                       every player has kills
//     ee.properties.game { wave = 1, speed = 1.0 }             the game has a wave and a speed (a number)
//
// and read and written from the mod's handlers, a unit by the id and a player by the number its handler is given:
//
//     ee.on("unit_killed", function(unit, killer)
//         if killer then
//             local values = ee.properties.unit[killer]
//             values.charge = values.charge + 1
//         end
//     end)
//     ee.properties.game.wave = ee.properties.game.wave + 1
//
// The types: a whole number (from -2147483648 to 2147483647), a number (finite) and true / false; a field has no text
// type (a mod that keeps one of its texts keeps its number in a whole number). A value that is not one the field's type
// takes is an error. A value no handler set is the field's default; a value set back to the default is no longer kept.
// A unit's id is never given to another unit in a game (a player numbers its units in turn: RTSPlayer::AddUnit), and
// its values are dropped once it has left the game: they are there for the handlers of its unit_removed, unit_killed
// and unit_converted, and go when a unit leaves at a later time of the game (EEModDropUnitProperties). The unit a
// conversion makes has an id of its own and starts with the defaults; unit_converted hands both ids, so a mod that
// would have the new unit go on with the old one's values copies them over in its handler.
//
// A mod reads and writes only the fields it declared itself; another mod's field of the same name is another field.
// A cosmetic mod declares none: what it keeps would differ between the players of a game (a cosmetic mod may run on
// one machine and not on another) and it puts nothing in a save. What a handler that is not the simulation's writes
// is refused: a presentation handler (unit_opacity, command_buttons, run on one player's machine alone),
// tech_cost's, can_afford's and can_convert's (asked by the interface too, for the buttons and the pointer) and
// lobby_key_needed's (EEModIsOutsideSimulation, ee/EEModEvents.h).
//
// Their life:
//   - a game's values go when its world is cleared (EEWorld::Clear), but while a saved game loads;
//   - a unit's go after it left the game (above); a saved game carries those of the units that left at its last time
//     and keeps them once loaded, the same on every machine that loads it (they are the units with values that the
//     loaded game has not, once it is in the world: EEModKeepLoadedUnits);
//   - a saved game that loads brings its own values and only those (EEGameStateLoader::Load): a field of the save
//     whose mod does not run now, or that the mod no longer declares with the same type, is dropped; a field the save
//     has not starts at its default;
//   - a mod left out of this start drops its fields with its other registrations (EEModDropRegistrations,
//     ee/EEModManager.h), and the fields its script declared go when the scripts run again (EEModCloseScripts).
//
// With no field declared the store is nothing: every opening in the game's code asks EEModHasProperties first, and the
// sync checksum, a save and a load are what they are without it, byte for byte.
#ifndef EE_MODPROPERTIES_H
#define EE_MODPROPERTIES_H

#include <stdio.h>

#include <string>
#include <vector>

class EEMod;
class FSFile;

// What a field is on (a script's word: game, player, unit)
enum EEModPropertyOn {
    kModPropertyGame,
    kModPropertyPlayer,
    kModPropertyUnit,
    kModPropertyOnCount
};

// A field's type
enum EEModPropertyType {
    kModPropertyWhole,                      // a whole number from -2147483648 to 2147483647
    kModPropertyNumber,                     // a number, finite
    kModPropertyYesNo,                      // true or false, as 1 or 0
    kModPropertyTypeCount
};

// Whether a running mod declared a field: false, and the store is nothing (the header)
bool EEModHasProperties();

// A field declared for inMod: on inOn, named inName, of the type inType, with the default inDefault; inIsByScript for
// its script's (dropped when the scripts run again) -> its number; -1 with outWhy when it is refused (a cosmetic mod,
// no name, a name the mod declared already on inOn, a default the type does not take, a handler that is not the
// simulation's). The callers see to it that a field is declared only as the mods start (the header)
long EEModDeclareProperty(const EEMod& inMod, long inOn, const std::string& inName, long inType, double inDefault,
                          bool inIsByScript, std::string& outWhy);
// The field inName of the mod inModID on inOn -> its number, -1 when the mod declared none of that name
long EEModFindProperty(const std::string& inModID, long inOn, const std::string& inName);
// Whether inField is a declared field of the mod inModID
bool EEModIsPropertyOf(long inField, const std::string& inModID);
// A field's type, its number given -> -1 for a number that is no declared field
long EEModGetPropertyType(long inField);

// The value of the field inField for inOwner (a player's number, a unit's id; 0 for the game): the default when no
// handler set one
double EEModGetProperty(long inField, long inOwner);
// The value set -> false with outWhy when it is refused: a value the field's type does not take, an owner other than 0
// for a field of the game, or a handler that is not the simulation's (the header)
bool EEModSetProperty(long inField, long inOwner, double inValue, std::string& outWhy);

// Every field of the mod inModID dropped, with its values (EEModDropRegistrations)
void EEModDropProperties(const std::string& inModID);
// Every field a script declared dropped, with its values (the scripts are about to run again: EEModCloseScripts)
void EEModDropScriptProperties();
// Every value dropped: the fields stay, at their defaults (the world is cleared: EEWorld::Clear)
void EEModClearPropertyValues();
// The unit inUnit left the game at the game's time inTime (EEPlayer::UnitTaken, after unit_removed's handlers; not
// while a save loads or the world is cleared): its values are dropped when a unit leaves at another time, after the
// handlers that name it in the step it left in have run
void EEModDropUnitProperties(long inUnit, long inTime);

// The values' share of the sync checksum: the declared fields, in the order they were declared, and their values
unsigned long EEModGetPropertyChecksum();
// The declared fields and their values, written into the out-of-sync dump (EEPhysics::GetOutOfSynchChecksum)
void EEModDumpProperties(FILE* inFile);

// The store's part of the mods block (ee/EEModSaveBlock.h), added to ioData: a length, then
//     u32                     the fields; each:
//         text mod id, text name                  (a text: a u32 length, then its bytes)
//         u32 on, u32 type                        (EEModPropertyOn, EEModPropertyType)
//         u32                                     its values; each:
//             u32 owner, u32 x 2                  the owner (a player's number, a unit's id, 0), the value's 8 bytes
//                                                 (a double, low half first)
void EEModWriteProperties(std::vector<unsigned char>& ioData);
// The store's part of a saved game's mods block (what EEModWriteProperties wrote, without its length; empty when the
// block has none, or the save no block) kept for EEModKeepSavedProperties
void EEModReadProperties(const std::vector<unsigned char>& inData);
// The game's load is over: when inLoaded, the values EEModReadProperties kept are the game's, and only those
void EEModKeepSavedProperties(bool inLoaded);
// The loaded game is in the world (EEWorld::StartGame of it is over: EEDataPreLoading::LoadGame, ReloadSavedGame; its
// players and units are the world's only then): the values of a unit not in it wait to be dropped at the save's time,
// as EEModDropUnitProperties's would (the list of units waiting is not saved: a unit with values that is not in the
// game is one of them)
void EEModKeepLoadedUnits();

#endif
