// EEModSavedState: a mod's own saved state, the bytes its native module keeps in a saved game (new unit, not in the
// original game; Mods/EEModSavedState.cpp).
//
// What a module keeps in memory of its own is on none of the game's records: a saved game does not carry it, and a
// game loaded goes on without it. A value the players of a game must agree on tick by tick is a field of the saved
// property store (ee/EEModProperties.h): typed, saved, and counted in the sync checksum. What is too large or too
// loose for the store (what a computer player remembers, a module's own tables) is the module's own saved state: a
// run of bytes the module writes when a game is saved and is given back when that game is loaded.
//
// A module asks for it once, from its EEModMain (ee/EEModNative.h, EEModHost::mKeepSavedState), with two functions:
//
//     static void MyWriteState(std::vector<unsigned char>& outState) { ... }
//     static void MyReadState(const unsigned char* inState, unsigned long inSize) { ... }
//     inHost->mKeepSavedState(inMod, &MyWriteState, &MyReadState)
//
// The bytes are the module's own business: their layout, and a version of its own if it means to change it. The game
// only carries them, in the mod's entry of the saved game's mods block (ee/EEModSaveBlock.h), and never looks into
// them.
//
// Not promised:
//   - the bytes are not counted in the sync checksum: two players' modules that keep other bytes play on without a
//     word. What the players must agree on tick by tick is kept in the saved property store, or made again from the
//     game by every machine alike;
//   - a save keeps the bytes of the mods that ran when it was made, and a game gives them back only to the same mod
//     (by its id), whatever its version: a module reads what an earlier version of itself wrote, or tells by its
//     own version that it cannot;
//   - a cosmetic mod keeps none (a cosmetic mod puts nothing in a saved game), and a mod left out of this start
//     drops its two functions with its other registrations (EEModDropRegistrations, ee/EEModManager.h).
//
// With no module that asked, a save and a load are what they are without this: each mod's entry of the block holds
// no bytes, as before.
#ifndef EE_MODSAVEDSTATE_H
#define EE_MODSAVEDSTATE_H

#include <string>
#include <vector>

class EEModSavedMod;

// A module's writer of its saved state, called each time a game is saved while its mod runs (a saved game, an
// autosave, the scenario editor's scenario and its quick save), as the mods block is written: after the game's own
// bytes are made and written, so after the game_saving event (ee/EEModEvents.h), which is announced before they are
// made. It is called on the thread that saves. outState is empty when it is called and holds the mod's bytes when it
// returns; left empty, the save holds none for the mod. The block takes 64 MB with all it holds: a state that would
// take it past that is not saved (logged), and the save holds none for the mod. (Art of Conquest's text of the
// editor's quick save writes no mods block: while its mod runs, a quick save calls no writer and holds no state.)
typedef void (*EEModWriteStateFunction)(std::vector<unsigned char>& outState);

// A module's reader of its saved state, called once for every file the game loads while its mod runs: a saved game,
// a scenario or a campaign's scenario a game begins from, and a file the scenario editor loads into its world (a
// scenario to edit, its quick load, its scenario after a test). It is called once the file's own bytes are read and
// made into the game's state, the saved property store's values already the file's, and before the game is in the
// world and goes on: so before the event that follows the load (ee/EEModEvents.h), game_loaded for a saved game,
// game_started for a scenario; the editor's loads announce neither. It is called on the thread that loads. inState
// is the inSize bytes the mod's writer gave when the file was saved, the module's only during the call; NULL and 0
// when the file holds none for the mod: one saved without the mod, before it kept any or by a writer that gave
// none, and every file of the original game. So a module always learns that a game was begun from a file, and
// starts from nothing then. A game begun from no file (a random map) calls no reader, and announces game_started.
// A load that fails before that calls no reader. One that fails after it (a campaign whose file cannot be opened) has
// called it and no game follows: the module is left with what it read until the next call, as the saved property
// store is left with the file's values.
typedef void (*EEModReadStateFunction)(const unsigned char* inState, unsigned long inSize);

// Whether a running mod's module keeps a saved state: false, and all of this is nothing (the header)
bool EEModHasOwnStates();

// The writer and the reader of the mod inModID's saved state (EEModHost::mKeepSavedState, which sees to it that they
// are registered only as the mods start, for a simulation mod) -> false with outWhy when the mod registered its two
// already
bool EEModRegisterOwnState(const std::string& inModID, EEModWriteStateFunction inWrite, EEModReadStateFunction inRead,
                           std::string& outWhy);
// The two functions of the mod inModID dropped, if it registered them (EEModDropRegistrations)
void EEModDropOwnState(const std::string& inModID);

// The saved state of the mod inModID as its writer gives it now (EEModWriteSaveBlock, for the mod's entry of the
// block) -> outState; empty when the mod registered no writer
void EEModWriteOwnState(const std::string& inModID, std::vector<unsigned char>& outState);
// The mods of a saved game's block (empty when the save has none), their states kept for EEModKeepSavedOwnStates
// (EEModReadSavedState)
void EEModReadOwnStates(const std::vector<EEModSavedMod>& inMods);
// The file's load is over (EEModKeepSavedState, after the saved property store's values are the save's): when
// inLoaded, every registered reader is called once, in the load order of the mods, with the state the save's block
// holds under its mod's id, or NULL and 0. What EEModReadOwnStates kept is let go either way.
void EEModKeepSavedOwnStates(bool inLoaded);

#endif
