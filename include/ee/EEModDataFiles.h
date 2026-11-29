// EEModDataFiles: a file of the game's Data folder that a running mod's own Data folder holds instead (new header, not
// in the original game; Mods/EEModDatabase.cpp), and a string a mod's data file names by its key. Narrow, so that a
// reader that opens its files by their path itself, not through the game's data search path, can ask it without the
// mod manager: the random map scripts.
#ifndef EE_EEMODDATAFILES_H
#define EE_EEMODDATAFILES_H

#include <string>
#include <vector>

// The running simulation mods' own Data folders, each a full path ending in a backslash, in the order the game's data
// search path searches them (EEModAddDataDirectories: a later mod's ahead of an earlier one's); empty with no mod. A
// cosmetic mod's are not among them: what a reader of these files reads is the simulation's (the random map: its
// list of map types and its scripts), which every machine of a game must have alike, and the join's checksum leaves
// a cosmetic mod out
const std::vector<std::string>& EEModDataFolders();
// The first of those folders that holds inRelative (a path below Data\, "Random Map Scripts\\Earth.rmv") -> true and
// outPath its full path; false with no mod, or none holds it, outPath then as it was
bool EEModFindDataFile(const std::string& inRelative, std::string& outPath);
// A string of the game or of a running mod by its key (Mods/EEModStrings.cpp: a data file names a mod's new string by
// its key, as it has no number the file could name) -> its id, -1 when no string has that key
long EEModFindString(const std::string& inKey);

#endif
