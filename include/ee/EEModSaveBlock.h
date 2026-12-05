// EEModSaveBlock: the mods of a saved game (new unit, not in the original game).
//
// A saved game file is a length and that many bytes; the original game, and this one, read exactly those and stop.
// When simulation mods run, a block follows them (in the game's save and in the scenario editor's quick save):
//
//     "EEMODS"  2 bytes 0     the mark
//     u32                     the block's format (1)
//     u32                     the bytes after this number
//     u32                     the simulation mods that ran, in load order; each:
//         text id, text name, text version      (a text: a u32 length, then its bytes)
//         u32, bytes                            the mod's own saved state (a length, then it: what its native
//                                               module's writer gave, ee/EEModSavedState.h; 0 when it has none)
//     sections, to the block's end; each:
//         u32 kind, u32, bytes                  what it is, a length, then it; a kind the reading game does not know is
//                                               passed over. The kinds:
//             1                                 the saved property store's values (ee/EEModProperties.h:
//                                               EEModWriteProperties), only when a running mod declared a field
//     A block with no section ends after the mods (a block made before the store, and every block with no field
//     declared: the same bytes as then).
//
// So a game without the mods reads such a save as it reads any other and never sees the block, and a save made with
// no simulation mod running is the original's file exactly. Cosmetic mods are never written: a save does not depend
// on them.
//
// A mod's own saved state is the other half of a mod's saved bytes. A save layout (ee/EEModSaveLayout.h) serves one
// mod at a time, the one that changes the game's own records; any mod's state of its own is its native module's
// bytes, kept in its mod's entry of this block: the module registers a writer and a reader of them
// (ee/EEModSavedState.h, EEModHost::mKeepSavedState). The game carries the bytes and never looks into them; they are
// not counted in the sync checksum, as the saved property store's values are. A mod whose module registered none has
// an empty state, the bytes of a block made before there was one. A block is at most 64 MB with all it holds: a
// longer one is not read as a block.
//
// A save whose mods are not the ones running (missing, another version, added, another order) is asked about before
// it loads: EEModSaveWarning gives the question.
#ifndef EE_MODSAVEBLOCK_H
#define EE_MODSAVEBLOCK_H

#include <string>
#include <vector>

class FSFile;
class FSFileSpec;

class EEModSavedMod {
public:
    std::string mID;
    std::string mName;
    std::string mVersion;
    std::vector<unsigned char> mState;
};

// Writes the block where the file stands (right after a saved game's own bytes), each native module's writer of its
// saved state called for its mod's entry (EEModWriteOwnState); nothing when no simulation mod runs -> the file's
// error code
long EEModWriteSaveBlock(FSFile& inFile);

// Reads the block of an open saved game file (from its start; the position is left at the start again) -> the mods
// it names; empty when the save has no block
void EEModReadSaveBlock(FSFileSpec& inFile, std::vector<EEModSavedMod>& outMods);

// Whether the running mods keep state in a saved game: the saved property store's values (ee/EEModProperties.h), the
// players' civilizations (ee/EEModCivilizations.h), a native module's own saved state (ee/EEModSavedState.h). The
// game's load asks it first; without it the load is the original's
bool EEModHasSavedState();
// The game's load (EEGameStateLoader::Load), right after it read a saved game's own bytes: the block where the file
// stands, its sections given to their parts (EEModReadProperties, EEModReadCivilizations) and its mods' own states
// kept for their readers (EEModReadOwnStates); none when the save has no block, or a block without them
void EEModReadSavedState(FSFile& inFile);
// The load done (inLoaded: it worked): the parts keep what the save had, or drop it (EEModKeepSavedProperties,
// EEModKeepSavedCivilizations), and then, when it worked, each native module's reader of its saved state is called
// (EEModKeepSavedOwnStates)
void EEModKeepSavedState(bool inLoaded);

// Reads the block where inFile stands, right after a saved game's own bytes (the header check's, ee/EEModSaveLayout.h)
// -> the mods it names; empty when there is no block there. The position is left where the read stopped.
void EEModReadSaveBlockHere(FSFile& inFile, std::vector<EEModSavedMod>& outMods);

// The open saved game's mods against the running simulation mods -> empty when they are the same; else the text
// that says what differs, for a yes / no question before the load
std::string EEModSaveWarning(FSFileSpec& inFile);

#endif
