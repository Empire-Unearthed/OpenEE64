// EEModDatabase: the db tables as the running mods change them (new unit, not in the original game).
//
// A mod's Lua files change the game's tables: they run once, as the game builds its data path at its start, before it
// reads any table (EEModDatabase::Start), the mods' scripts in load order, each on what the earlier ones left. A script
// reaches the tables through the global `ee` (EEModScript.cpp); a table is read from the game's own file the first
// time a script asks for it, and EEDbFindFile then gives the game every table a script changed in place of that file.
// Nothing is written to disk.
//
// A script that fails does not stop the game: the mod is left out, with the running mods that require it (its message
// is shown and logged; ee/EEModNative.h), and the tables are made again without them.
#ifndef EE_MODDATABASE_H
#define EE_MODDATABASE_H

#include <map>
#include <string>
#include <vector>

#include "ee/EEModManager.h"   // EEModOwnNumber

class FSPath;
class FSFileSpec;
class UString;
class EEModTable;

// The game's own title of one of the original's epochs, by its number in the table -> empty when it has none
std::string EEModGetOriginalEpochTitle(long inStableID);

class EEModDatabase {
public:
    EEModDatabase();

    // EEDbFindFile's question: the table inName ("db\dbworld.dat") as the mods leave it, as an in-memory file ->
    // false when no running mod changed it (the game's own file is then the table). It does not start the mods
    // (Start)
    bool FindFile(const UString& inName, FSFileSpec*& outFile);

    // A table for a script, by its file stem ("dbworld", any case), read from the game's own file when no script
    // had it yet -> NULL with outError when there is no such table
    EEModTable* GetTable(const std::string& inName, std::string& outError);

    // Forgets a table a script or the game's own additions had, with what was changed in it
    void DropTable(const std::string& inName);

    // Why a running mod's data script failed, or the script of a mod it requires -> empty when neither did
    std::string GetFailure(const std::string& inModID) const;

    // The prerequisites a script gave the tech inID -> false when none did (EEModGetPrerequisites)
    bool GetPrerequisites(long inID, std::vector<long>& outList);
    // The techs whose script-given prerequisites name inID (EEModGetDependents)
    void GetDependents(long inID, std::vector<long>& outList);
    // What a script said of the tech inID's epoch, true for none -> false when no script said (EEModGetHasNoEpoch)
    bool GetHasNoEpoch(long inID, bool& outHasNoEpoch);
    // The number a script gave the unit class inUnitType (a units' row's own number) -> 0 when none did
    // The number a script gave the row inKey (a unit: its unit type; another table's row: its place) -> false when none
    // did (EEModGetOwnNumber)
    bool GetOwnNumber(EEModOwnNumber inNumber, long inKey, double& outValue) const;
    // the least key whose row has inNumber not 0 (EEModFirstOwnNumberKey) -> false when none has
    bool FirstOwnNumberKey(EEModOwnNumber inNumber, long& outKey) const;
    // What scripts said of the epochs (ee.epochs), by stable id: a name, the epoch a new one was made from, the
    // chain's first epoch (-1: the table's)
    std::map<long, std::string> mEpochNames;
    std::map<long, long> mEpochSources;
    long mFirstEpoch;

    // The mods' start, once, from one place: EEModAddDataDirectories, as the game builds its data path at its start
    // (EEShowSinglePlayerScreen, which EERun calls before the game reads any table, its strings aside); a later call
    // does nothing. The mod list is read (EEModManager::Startup, called from here alone), then the running mods'
    // native modules are loaded and started in load order (ee/EEModNative.h), then their scripts run in load order on
    // the tables of inPath. Nothing reads a table, runs a script or asks for the mods before: what would ask earlier
    // (a table's lookup, the mods' checksum, a config file's lines, the lobby's key) finds no mod.
    void Start(FSPath* inPath);

    // The message that the mod inName is left out of this game, why, and the mods inWithIt that go with it (the one
    // box of a failing script and of a failing native module)
    static void ShowLeftOut(const std::string& inName, const std::string& inWhy,
                            const std::vector<std::string>& inWithIt = std::vector<std::string>());

private:
    void RunScripts();
    void Clear();

    FSPath* mPath;                                  // the path the game looks its tables up on, the first one (held)
    std::map<std::string, EEModTable*> mTables;     // by lower-case stem
    std::map<std::string, std::string> mFailures;   // by mod id
    std::map<long, std::vector<long> > mPrerequisites;   // by tech id, read from the tech tree's rows when first asked
    std::map<long, std::vector<long> > mDependents;      // the same lists the other way round, by prerequisite
    std::map<long, bool> mWithoutEpoch;                       // by tech id, the rows' own marks
    std::map<long, double> mOwnNumbers[kModOwnNumberCount];   // the rows' own numbers a script gave, by key
    void ReadOwnNumbers();
    bool mHasPrerequisites;
    void ReadPrerequisites();
    bool mHasStarted;
};

extern EEModDatabase gModDatabase;

// EEModStrings.cpp: the game's strings by key (a string's name in ee/EEStringIDs.h by one rule, tools/lang_strings.py)
// and the texts the mods give them, by key: a mod's Strings\<language>.txt and its scripts' ee.text
class EEMod;
class UWideString;
// The id of the string of that key, the game's or a mod's new one (letter case does not count) -> -1 when there is none
long EEModFindString(const std::string& inKey);
// The key of the string of that id -> empty when no string has that id
std::string EEModGetStringKey(long inID);
// Whether the string of that id is a mod's new one (its id above the game's last)
bool EEModIsNewString(long inID);
// The string of that key has the text inText (UTF-8) from now on, given by the mod inMod (NULL: the mod whose texts
// were read last, whose scripts run); a key no string has is a new string, given a simulation mod's next id up from
// the one above the game's last, or a cosmetic mod's next down from the one below the last -> its id, -1 when no id
// is left (an id is 16 bits)
long EEModSetText(const std::string& inKey, const std::string& inText, const EEMod* inMod = NULL);
// The same for a text of the game's own interface that no mod gives (the Mods page's tool tips): a new string takes
// a cosmetic id, as a cosmetic mod's does, so it is no part of what the players of a game share
long EEModSetInterfaceText(const std::string& inKey, const std::string& inText);
// The texts of the mod's Strings\0409.txt and, over them, its Strings\<language>.txt in its folder inRoot (its own or
// one it uses), of the files it has; its new strings given their ids in the order of the keys of both
void EEModReadStrings(const EEMod& inMod, const std::string& inRoot);
// Every text and new string of the mods forgotten (their scripts are about to run again)
void EEModClearStrings();
// The game's own text of the key inKey, in the game's code page: the game's own Strings\0409.txt in its data root and,
// over it, its Strings\<language>.txt (a mod's file's form; read when first asked, also with no Mods folder) -> the
// key itself when neither file has it. The texts the game adds to the original's (the join refusal's) are there, not
// in the code; they are no strings of the string table and take no id
std::string EEModGameString(const char* inKey);
// A text of the game's (its code page) as a script is given it: UTF-8
std::string EEModScriptText(const char* inText);
// A script's text (UTF-8) as the game is given it: its code page (a character the page lacks becomes '?')
std::string EEModGameText(const std::string& inText);
// A text a running mod gave the string inID, else the install's language's (UResourceFile::sStringOverride) -> false
// when neither did
bool EEModGetText(long inID, UWideString& outString);
// The install's language (a Windows LANGID) and its texts of the game's strings by key, the file inPath (a mod's
// Strings file's form; none when empty), read once at the start, after the game's code page is set and before any
// string is asked for: the strings no mod gives have these texts, and the mods' and the game's Strings\<language>.txt
// are read in this language
void EEModReadGameLanguage(unsigned int inLanguage, const std::string& inPath);
unsigned int EEModGameLanguage();

// EEModScript.cpp: runs a mod's scripts against gModDatabase: its main.lua, which pulls in what it wants of the mod's
// other files (ee.include); a mod without a main.lua has every Lua file of its folder run, in the alphabetical order
// of their paths (the mod's Data and Config folders aside). -> false with outError ("<mod folder>/main.lua:12: ...").
// outFileCount: how many files were found to run, -1 with a main.lua. The mod's script state is kept for the session.
bool EEModRunScripts(const EEMod& inMod, std::string& outError, long& outFileCount);
// Ends every mod's script state (the scripts are about to run again); their handlers of the events are dropped
void EEModCloseScripts();

// EEModUpgradeLines.cpp: a unit's line of upgrades a script declares (ee.upgrade_line), made in the tables as the
// game's own upgrades are: an upgrade researched at the buildings that train the old unit, in the epoch mEpoch, whose
// event makes the new unit's technology available, the old one's obsolete and every old unit a new one; the new
// unit's technology (its own, shown; else one made from the old unit's) in the old unit's slot with its hot key, the
// upgrade in the slot above. An upgrade out of the old unit there already, the game's or an earlier mod's, is hidden:
// the later line wins (logged).
struct EEModUpgradeLine {
    long mOld;              // dbobjects rows
    long mNew;
    long mEpoch;            // the epoch's own row of dbtechtree
    bool mHasCosts;         // false: the costs of the upgrade into the old unit
    long mCosts[5];         // food, wood, stone, gold, iron
};
// -> false with outError (nothing made) when the line cannot be made; else outUpgrade, the upgrade's dbtechtree row
bool EEModAddUpgradeLine(const EEMod& inMod, const EEModUpgradeLine& inLine, long& outUpgrade, std::string& outError);
// The mods' lines forgotten (the scripts are about to run again)
void EEModDropUpgradeLines();

// What a script's handler of an event is given (EEModEvents.cpp): whole numbers (ids, numbers of players, amounts),
// numbers (a scale) and yes / no, as mKinds says, each one nil when mIsNil says; for a question, then, the answer so
// far, which the handler's return replaces
struct EEModScriptCall {
    enum AnswerKind { kNoAnswer, kWhole, kNumber, kYesNo };

    EEModScriptCall() : mCount(0), mAnswerKind(kNoAnswer), mAnswer(0.0) {}

    double mArguments[6];                   // a yes / no as 1 or 0
    AnswerKind mKinds[6];                   // kWhole, kNumber or kYesNo
    bool mIsNil[6];
    unsigned long mCount;
    AnswerKind mAnswerKind;
    double mAnswer;                         // a yes / no as 1 or 0
};
// Calls a script's handler of the event inName with ioCall's arguments; a question's answer back in ioCall.mAnswer.
// A handler that fails, or answers what the question does not take, is logged (Mods\mods.log) and leaves the answer.
struct EEModHandler;
void EEModCallScript(const EEModHandler& inHandler, const char* inName, EEModScriptCall& ioCall);
// The mod whose script runs now on this thread's handler -> NULL when none runs (the scenario editor's names are the
// running mod's: Mods/EEModUI.cpp)
class EEMod;
const EEMod* EEModScriptRunningMod();
// A mod's place in the load order -> past the last when it is not running (EEModEvents.cpp; what the mods register is
// kept in this order: handlers, map sizes, camera shapes)
unsigned long EEModLoadPlace(const std::string& inModID);

#endif
