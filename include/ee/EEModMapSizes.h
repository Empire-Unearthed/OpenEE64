// EEModMapSizes: the map sizes the mods add after the game's six (new unit, not in the original game;
// Mods/EEModMapSizes.cpp).
//
// A simulation mod adds a size as it starts: a script's ee.map_size while the mod's scripts first run, a native
// module's EEModHost::mAddMapSize from its EEModMain (ee/EEModNative.h):
//
//     ee.map_size("Enormous", { text = "map_size_enormous", width = 300, height = 300 })
//
//     // a native module's, in its EEModMain(inHost, inMod):
//     inHost->mAddMapSize(inMod, "Enormous", "map_size_enormous", 300, 300);
//
// The sizes follow the game's six (Tiny .. Gigantic, 0 .. 5) in load order, a mod's in the order it added them:
// 6, 7 ... A size is its number in the game options (EEGameOptions::mMapSize), which every list of sizes offers (the
// set-up screen and the lobby, the online lobby, the scenario editor's map tab: ee/EEGameOptionChoices.h,
// kEEChoiceMapSize), the players of a game send and a saved game keeps: the same mods give the same numbers. Its
// sides, 42 to 500 tiles, are what EEGameOptions::GetMapDimensions answers for it, and the random map generator makes
// it with Gigantic's scripts (a side past 220 is in Gigantic's size class: EERandomMap::InitializeValues). A cosmetic
// mod adds none: the map's sides are the simulation's.
#ifndef EE_MODMAPSIZES_H
#define EE_MODMAPSIZES_H

#include <string>

class UWideString;
class EEMod;

// The game's own sizes, Tiny .. Gigantic, before the mods'
static const long kGameMapSizeCount = 6;
// A mod's size's least and most side, in tiles
static const long kModMapSideLeast = 42;
static const long kModMapSideMost = 500;

// A size the mod inMod adds, after the sizes of the mods before it in load order and its own (inName: the size's
// name in Mods\mods.log and the name shown when no text has the key; inText: its shown name's string key, the mod's
// Strings file's) -> false and why not when it is refused: a cosmetic mod, a side outside 42 .. 500, a name the mod
// gave a size of its already
bool EEModAddMapSize(const EEMod& inMod, const std::string& inName, const std::string& inText, long inWidth,
                     long inHeight, bool inIsScript, std::string& outWhy);
// How many sizes the mods added
unsigned long EEModGetMapSizeCount();
// A mod's size's sides, by its number in the game options (6 and on) -> false for a number that is no mod's size
bool EEModGetMapSizeDimensions(long inSize, long& outWidth, long& outHeight);
// A mod's size's shown name, in the player's language -> false for a number that is no mod's size
bool EEModGetMapSizeName(long inSize, UWideString& outName);
// Every size of the mod inModID dropped (its mod is left out: EEModDropRegistrations, ee/EEModManager.h)
void EEModDropMapSizes(const std::string& inModID);
// Every size a script added dropped (the script states are about to close; the scripts that run again add theirs)
void EEModDropScriptMapSizes();

#endif
