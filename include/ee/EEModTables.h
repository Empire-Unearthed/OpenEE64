// EEModTables: the running mods' own db tables (new, not in the original game; Database/EEDataTextFile.cpp).
//
// A mod's native module that has a table of its own, one the game has no loader for, registers the function that
// reads it, under the table's file name, in gModTableReaders (a registry of ee/EEClassRegistry.h, asked by name;
// the kind is not asked and is 0):
//
//     EEModRegisterClass(inHost, inMod, gModTableReaders, 0, &MyTableRead, "db\\mytable.dat");
//
// The game loads them with its own tables (EEInitializeDatabase), each where the running mods' files are looked up
// as for any table (EEDbFindFile: a mod's Data folder ahead of the game's), each file once, in the order of the
// files' first registrations: a later mod's reader of a file already registered takes the earlier one's place. A
// table that is not found leaves its mod out as the mods start (EEModStartNative, EEDbHasModTable, ee/EEModNative.h).
// The ESVerify in EEDbLoadModTables is the backstop: it stops the game's start as one of the game's own tables would,
// for a table not found there all the same, or whose reader gives anything but kErrorOK. The table's file is the db
// file's own bytes: the text forms (EEDbFindFile's .csv and .yaml) and the data layer (Mods/EEModDatabase.h, data.lua)
// know the game's tables only. Without a mod that registers one, nothing is loaded and nothing is asked.
#ifndef EE_MODTABLES_H
#define EE_MODTABLES_H

#include "ee/EEClassRegistry.h"
#include "ee/EEModData.h"

class FSFileSpec;
class FSPath;
class EEMod;

// A mod's table read from inFile (the game deletes the file afterwards) -> kErrorOK when it was read
typedef long (*EEModTableReader)(FSFileSpec* inFile);
extern EE_DATA EEClassRegistryOf<EEModTableReader> gModTableReaders;

// The running mods' own tables read, from the files of inPath (EEInitializeDatabase)
void EEDbLoadModTables(FSPath* inPath);

// Whether the running mod inMod's own table inName is where EEDbLoadModTables will find it: in one of the mod's own
// Data folders or on inPath, the game's path as the mods start (EEModLoadNatives, ee/EEModNative.h)
bool EEDbHasModTable(FSPath* inPath, const EEMod& inMod, const char* inName);

#endif
