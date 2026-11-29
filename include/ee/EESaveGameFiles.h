// (RECONSTRUCTION; file name inferred; function and constant names are provisional).
// Saved-game file helpers next to EEPSaveGameHeader.cpp (0x14ce98, 0x14d5ac) and the save version constants the
// lobby stores into an EEPSaveGameHeader before LoadFromFile (.rdata 0x4420ac / 0x4420b0).
// Requires <vector>, lle/LowLevelEngine.h.
#ifndef EE_EESAVEGAMEFILES_H
#define EE_EESAVEGAMEFILES_H

class EEGameOptions;
class FSFile;
class FSFileSpec;

extern const unsigned long kSaveGameMajorVersion;   // 0x4420ac
extern const unsigned long kSaveGameMinorVersion;   // 0x4420b0
// The version saves are written with: kSaveGameMinorVersion, or a running mod's save layout (ee/EEModSaveLayout.h,
// which also says which saves above the game's own are taken)
// DEVIATION (AoC as a mod): the write version is a value
extern unsigned long gSaveGameMinorVersion;

// 0x14ce98: opens inName in data\inDirectory (the lobby's load checks); keseOK and outFile on success
// (gDataPath->FindFile(inDirectory + inName, outFile), hence FSFileSpec*&)
long EEOpenSaveGameFile(const UString& inName, const UString& inDirectory, FSFileSpec*& outFile);
// 0x14d946: re-opens inFile, loads its header and checks its options (0x14da7c); outError gets the message when not
bool EEValidateSaveGameFile(FSFile& inFile, UWideString& outError);
// DEVIATION: not in the original. Starts loading an opened saved game as the single player Load button does (checks
// it, sets the lobby options up for it and starts a local server loading it; EEUIESinglePlayerLoadEvents.cpp), and
// frees the file; false, with the reason, when the check refuses it (the file is the caller's then)
bool EEStartLoadingSavedGame(FSFileSpec* inFile, UWideString& outError);
// DEVIATION: not in the original. The saved game the command line's "loadgame" names (EECommandLine.cpp): the main
// screen starts loading it as it first opens (EEUIEMSEOpen), from the interface's thread as the Load button does
extern UString gCommandLineSavedGame;
// The minor version in the header of the open saved game inFile, which is left at its start -> 0 when the header
// cannot be read (new: the saved game's mods question asks it, ee/EEModSaveBlock.h)
unsigned long EEGetSaveGameMinorVersion(FSFileSpec& inFile);
// 0x14d5ac: compares a saved game's options with the current ones; fills outMissing with what does not match
bool EECheckSavedGameOptions(EEGameOptions& inSaved, EEGameOptions& inCurrent, bool inFlag,
                             std::vector<UWideString>& outMissing, long inCount);

#endif
