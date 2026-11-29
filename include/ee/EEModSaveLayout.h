// EEModSaveLayout: the save layout of a running mod (new unit, not in the original game; Mods/EEModSaveLayout.cpp).
//
// A saved game carries the version of its layout, in its header and in each of its chunks (EEPSaveGameHeader,
// FSChunk), and every Load is given the version of what it reads. The game writes gSaveGameMinorVersion
// (ee/EESaveGameFiles.h). With no mod's layout that is the game's own, kSaveGameMinorVersion: the original's 231,
// which the original Empire Earth loads.
//
// A simulation mod whose code saves what the game's own layout has not registers its layout, a version above the
// game's own, through its native module while it starts (EEModHost::mRegisterSaveLayout, ee/EEModNative.h), naming
// its mod. While the mod runs, the game writes that version, and a save is written with the mods block that names
// the mod (ee/EEModSaveBlock.h). The layout is only the number: the game gives it to every Load and Save, and what
// the mod's code reads and writes by it is reached through the classes the mod registered (ee/EEClassRegistry.h):
// its own kinds, and its class for a kind of the game's own where it adds to that kind's record (the game's class
// with the mod's Load and Save, in place of the game's). Records a mod adds to the game's classes that the game makes
// by no kind (the player, a unit, the physics) are not reached that way: the mod overrides those classes' Load and
// Save, which are marked for it (ee/EEModOverride.h; DEVIATIONS.md's ledger, "save layout").
//
// The header check (CheckSaveGameHeader, Persistent/EESaveLoad.cpp) takes a save above the game's own version only
// when its mods block names the mod whose layout stands, and its version is not above that layout's: so a save
// written with a mod is read by that mod's code, and by no other mod's that took the same number. Any other is
// refused, naming the mods the save's block lists (EEModTakesSaveLayout). The layout has no name of its own and
// nothing in the game names a mod's.
//
// A file above the game's own version with no mods block: every save this game writes with a mod carries the block
// (the game's save, SaveGameToFile, and the scenario editor's quick save, EEAQuickSaveLoad::SaveToFile), so such a
// file is another program's. A layout's owner may say, as it registers, that it reads those too (the saved games,
// scenarios and campaigns of the program whose layout it is, which all pass the same check): while it runs, a file
// with no block above the game's own version and not above the layout's is taken, and read by the mod's code. A file
// with no block is counted as saved with that mod by the load screen's question (EEModGetOwnerOfSaveWithNoBlock).
// With no such owner a file with no block is refused while a layout stands, and with no layout standing it is read
// as the game's own up to the version the Empire Earth build wrote before it wrote the original's (250).
//
// One mod's layout at a time: a second running mod's is refused while the first's stands. A mod left out of this
// start (EEModDropRegistrations, ee/EEModManager.h) takes its layout with it, and the game writes its own again.
#ifndef EE_MODSAVELAYOUT_H
#define EE_MODSAVELAYOUT_H

#include <string>

class FSFile;

class EEMod;

// The layout inMinorVersion registered for the mod inModID; inReadsFilesWithNoBlock: the mod reads the files of its
// layout that carry no mods block too; inOriginalEpochCount: the epoch count of the original game whose layout it is
// (a saved option's "random epoch" value: EEModSavedEpochCount) -> false, with outWhy, when the version is not above
// the game's own or another mod's layout stands
bool EEModRegisterSaveLayout(const std::string& inModID, unsigned long inMinorVersion, bool inReadsFilesWithNoBlock,
                             unsigned long inOriginalEpochCount, std::string& outWhy);

// The layout of the mod inModID dropped, if it registered one: the game writes its own again
void EEModDropSaveLayout(const std::string& inModID);

// Whether a save of the version inMinorVersion is read here; inSave stands right after the save's own bytes, where
// its mods block is (ee/EEModSaveBlock.h) -> false, with outWhy, when it is not. outWhy is the refusal's text, which
// names the mods the save's block lists; empty for a save with no block (the original's message).
bool EEModTakesSaveLayout(unsigned long inMinorVersion, FSFile& inSave, std::string& outWhy);

// The running mod that reads a file of the version inMinorVersion with no mods block as its own: the owner of the
// layout that stands, when it said so and the version is above the game's own and not above its layout's -> NULL
// when there is none
const EEMod* EEModGetOwnerOfSaveWithNoBlock(unsigned long inMinorVersion);

// The epoch count of the original game whose layout a file of the version inMinorVersion is, a saved option's "random
// epoch" value: the standing layout's when the version is above the game's own and not above the layout's, else the
// game's own (kOriginalEpochCount)
long EEModSavedEpochCount(unsigned long inMinorVersion);

// The epochs the running game counts as its own, not ones a mod added on top of them: the original game's whose
// layout stands (the mod that registered it stands for that game: Art of Conquest's 15, its Space among them), else
// the game's own (kOriginalEpochCount). The same number as its saves' (EEModSavedEpochCount of the version the game
// writes): what the game is, it saves as
long EEModOwnEpochCount();

#endif
