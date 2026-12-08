// EEModManager: the game's mods (new unit, not in the original game).
//
// A mod is a folder in the data root's Mods\ folder holding a mod.ini:
//
//     [Mod]
//     Id = unearthed.neoee          (unique; the folder's name when missing)
//     Name = Unearthed NeoEE
//     Version = 1.0
//     Description = ...
//     Kind = simulation             (simulation: changes how the game plays, every player of a game needs it;
//                                    cosmetic: changes only what its own player sees and hears. The author's word:
//                                    nothing checks it. Missing: simulation)
//     Requires = other.id, another.id
//     Native = MyMod                (its C++: the native module MyMod.dll in its folder, ee/EEModNative.h; none when
//                                    missing)
//     WindowTitle = My Game         (the game window's title while the mod runs; the game's own when missing)
//     GameVersion = 1.0.2           (the version string the game shows and that a client presents to a host and a host
//                                    compares with its own, as the game's own: ee/EEJoinIdentity.h keeps it from its
//                                    "v" on and adds the join checksum's low bits; the game's own when missing)
//     JoinChecksums = 237718113, 237717621
//                                   (the join checksums of the retail game the mod plays as, the one presented first
//                                    first: ee/EEJoinIdentity.h; the game's own when missing)
//     Community = EEAOC             (the online lobby's community the game logs into, which an original game's players
//                                    meet in; the game's own when missing)
//     DefaultOn = 1                 (1: switched on the first time the game finds the mod; 0 or missing: off. After
//                                    that the player's choice in [Mods] stands)
//     Sync = data/*.txt, data/x/*.txt
//                                   (a simulation mod's files below its folder that every player of a game reads
//                                    alike, the host's: its native module reads them from the game, never from its
//                                    folder. Data only, never code: ee/EEModSync.h. None when missing)
// WindowTitle, GameVersion, JoinChecksums and Community are taken from the running simulation mods that state one (a
// cosmetic mod's are not: the version decides whom a game may play with); where two do, the later in the load
// order's, and Mods\mods.log says so. With no such mod the game's own.
//
// Which mods run, and in which order, is the player's: the [Mods] section of the game's config.ini
// (platform/PlatConfig.h) lists the mod folders, top first, each with 1 (on) or 0 (off). A later mod wins over an
// earlier one. A folder the section does not list yet is added at its end, off unless its mod.ini says DefaultOn = 1:
// otherwise a mod never runs before its player turned it on. The section is written back whenever that happens.
//
// Mods apply when the game starts; a change of the list takes effect at the next start. Mods\mods.log says what the
// start found and did.
//
// A mod may have settings of its own: a config.ini beside its mod.ini declares them, one section per setting, shown
// on the game's Mods page in the file's order:
//
//     [gold_per_kill]               the setting's key: what the mod's script asks for
//     Type = slider                 slider | toggle | choice | header (a heading line, no value)
//     Label = Gold per kill         shown; the key when missing
//     Help = Gold paid per kill.    shown when the setting is touched
//     Min = 0                       a slider's range and step
//     Max = 50
//     Step = 1
//     Choices = Food, Wood, Gold    a choice's entries
//     Default = 5                   a slider: a number; a toggle: 0 or 1; a choice: one of its entries
//     Startup = 1                   the setting is read while the game's data loads (the mod's Lua files): a changed
//                                   value takes effect when the game starts again
//     Cosmetic = 1                  the setting changes only how the game looks, never what happens in it: each
//                                   player keeps their own value in a game with others (see below)
//     Level = 2                     a header's depth, 1 to 3 (1 when missing): it holds the rows after it up to the
//                                   next header of its own depth or less, and the page folds them shut and open. At
//                                   most one deeper than the header before it (the first: 1); a deeper one is taken
//                                   as the deepest it may be, and Mods\mods.log says so
//     Open = 0                      a header's group starts shut (1, open, when missing); the page remembers the
//                                   player's folds while the game runs
//
// The player's values are kept beside the mod's folder, in Mods\<the folder's name>.ini (Mods\NeoEE.ini for
// Mods\NeoEE), so a new version of a mod keeps them and they are no part of the mod's files. A setting takes effect at once, as soon as the Mods page's OK is pressed: whoever asks for it from then on
// (GetSetting) gets the new value. Only a setting marked Startup = 1 waits for the next start, because what read it
// (the mod's Lua files, which may read no other kind while loading) has already run. A running simulation mod's
// Startup values count in the mods' checksum: they cannot change once the data has loaded, so the players of a game
// must have them the same.
//
// A setting marked Cosmetic = 1 is always the player's own: a host never sends it and a joining player never takes the
// host's, it never counts in the mods' checksum (Startup or not), and it stays changeable in a game in play. Mark only
// a setting that cannot change what happens in a game (how the ground is drawn, not what a unit costs): players whose
// values differ play the same game, so a cosmetic setting that changed the simulation would put them out of step.
//
// A game with other players plays the host's values of the rest (ee/EEModJoin.h): a joining player gets them from the
// host as he joins, and his game uses them (GetSetting) until a game of his own starts or the main menu opens. His own
// values are never written over: Mods\<folder>.ini keeps them, and the Mods page shows and changes them.
#ifndef EE_MODMANAGER_H
#define EE_MODMANAGER_H

#include <string>
#include <utility>
#include <vector>

#include "ee/EEModOwnNumbers.h"

// One setting of a mod (its config.ini) and the player's value of it
class EEModOption {
public:
    enum Type { kSlider, kToggle, kChoice, kHeader };

    EEModOption()
        : mType(kSlider), mMin(0.0), mMax(100.0), mStep(1.0), mIsStartup(false), mIsCosmetic(false), mLevel(1),
          mIsOpen(true)
    {
    }

    std::string mKey;
    std::string mLabel;
    std::string mHelp;
    Type mType;
    double mMin;
    double mMax;
    double mStep;
    std::vector<std::string> mChoices;
    std::string mDefault;
    std::string mValue;                     // as text: a number, "0" / "1", or the chosen entry
    bool mIsStartup;                        // read while the data loads: a change waits for the next start
    bool mIsCosmetic;                       // changes only how the game looks: always the player's own value
                                            // (never the host's, never in the mods' checksum, never locked)
    long mLevel;                            // a header's depth, 1..3: its group is the rows up to the next header of
                                            // its depth or less
    bool mIsOpen;                           // a header's group starts open on the Mods page
    std::string mOwnValue;                 // a running mod's, while the game plays the host's value: the player's own
};

class EEMod {
public:
    EEMod() : mIsSimulation(true), mIsEnabled(false), mIsDefaultOn(false) {}

    std::string mFolder;                    // the folder's name in Mods\ (what the load order file lists)
    std::string mDirectory;                 // the folder in the game's form, with a trailing separator
    std::string mID;
    std::string mName;
    std::string mVersion;
    std::string mDescription;
    std::vector<std::string> mRequires;     // the ids of the mods this one needs running before it
    std::string mNative;                    // its native module's name (mod.ini's Native), empty when it has none
    std::string mWindowTitle;               // mod.ini's WindowTitle (empty: none stated)
    std::string mGameVersion;               // mod.ini's GameVersion (empty: none stated)
    std::string mJoinChecksums;             // mod.ini's JoinChecksums, as written (empty: none stated)
    std::string mCommunity;                 // mod.ini's Community (empty: none stated)
    std::vector<std::string> mSync;         // mod.ini's Sync, its entries (ee/EEModSync.h; a cosmetic mod's: none)
    bool mIsSimulation;
    bool mIsEnabled;
    bool mIsDefaultOn;                      // mod.ini's DefaultOn: on the first time the game finds it
    std::string mProblem;                   // why it cannot run though it is on (empty: nothing wrong)
    std::vector<EEModOption> mOptions;      // its settings, in config.ini's order, each with the player's value
    // The folders of the mod its script chose to use on top of the mod's own (ee.mod.use: its content for another
    // mod, as "AoC"): each holds what the mod's folder holds (Data, Config), and wins where both have a file
    mutable std::vector<std::string> mLayers;

    // A setting by its key -> NULL when the mod has none of that name
    const EEModOption* FindOption(const std::string& inKey) const;
    // The folders the mod's content is read from, the one that wins last: the mod's own, then its layers
    std::vector<std::string> GetRoots() const;
};

class EEModManager {
public:
    // The longest mod Id (mod.ini's Id) and setting key (a config.ini section's name), in characters: a host sends both
    // with the setting's value in a joining player's package (ee/EEModJoinWire.h). A mod with a longer one does not
    // run (mProblem says why)
    static const unsigned long kLongestName = 64;

    EEModManager();

    // Reads Mods\ and its load order (once, at the game's start); the mods that run are fixed from here on. The mod
    // list only, and called from one place: EEModDatabase::Start (Mods/EEModDatabase.h), where the mods start. What
    // asks for the running mods before then (nothing does) finds none.
    void Startup();

    // The window title, the game version, the join checksums and the lobby community the running simulation mods
    // state (mod.ini's WindowTitle, GameVersion, JoinChecksums, Community): the later in the load order's -> NULL when
    // none states one (the game keeps its own)
    const char* GetWindowTitle() const;
    const char* GetGameVersion() const;
    const char* GetJoinChecksums() const;
    const char* GetCommunity() const;
    // Logs which running mod's title, version, join checksums and community the game takes, and the others that
    // state one (EEModDatabase::Start, once the running mods are known)
    void LogStatedNames();

    // The mods that run, in load order.
    unsigned long GetActiveCount() const { return (unsigned long)this->mActive.size(); }
    const EEMod& GetActive(unsigned long inIndex) const { return this->mActive[inIndex]; }
    const EEMod* FindActive(const std::string& inID) const;
    // Whether the mod of that id runs and loads before inThan (what a script's ee.mods.active asks)
    bool IsActiveBefore(const std::string& inID, const EEMod& inThan) const;
    // The running mods' layers forgotten (their scripts are about to run again)
    void ClearLayers();
    // A running mod taken out of the running ones for this start, and with it the running mods that require it: what
    // can fail on one machine and not on another with the same mods (its native module, ee/EEModNative.h). From
    // here on it is not running at all: its Data folders are not searched, its scripts do not run, and it counts in
    // neither the mods' checksum nor the saved game's mods block, so a game whose other players run it refuses this
    // one. Each mod taken out is logged NOT RUNNING with inWhy (its requirers with their requirement's name) -> the
    // names of the requirers taken out with it. Its registrations are dropped (EEModDropRegistrations, below); it
    // undoes nothing else of what the mod already did: it is safe only while a mod has done nothing yet but
    // register, before its scripts run and its Data folders are added (EEModDatabase::Start, where the native
    // modules load). A failed script leaves its mod among the running ones instead (ee/EEModNative.h).
    std::vector<std::string> LeaveOut(const std::string& inID, const std::string& inWhy);
    // The running mods that require the mod inID, then those that require them, and so on, each once in the order
    // they are found: their ids added to outIDs, each with why it goes with inID added to outWhy ("it requires
    // <id>, which is not running"). The mods LeaveOut takes out with inID, and those a failed script fails with its
    // mod (EEModDatabase::RunScripts).
    void FindRequirers(const std::string& inID, std::vector<std::string>& outIDs,
                       std::vector<std::string>& outWhy) const;

    // The running simulation mods' checksum, which a game of ours compares with that of a joining player of ours
    // (ee/EEModJoin.h: it refuses one whose mods differ): their ids and versions (a mod's files are not read: its
    // version stands for them), their Startup settings, and what their native modules registered in the class
    // registries (ee/EEClassRegistry.h), the load order counting. Not the functions a module overrides: their names
    // differ per platform (ee/EEModOverride.h), and the version stands for them. 0 when none runs. Cosmetic mods and
    // Cosmetic settings do not count; nor do the other settings, which a joining player takes from the host
    // (ee/EEModJoin.h). Made once, at the first call (what counts cannot change while the game runs), and logged then.
    unsigned long GetModsChecksum();

    // The running mods' lines for one of the game's config files (their Config\<file name>: "Key: value" lines, each
    // replacing the file's line of the same key, or added) -> true when ioText, the file's text, was changed
    bool PatchConfigText(const std::string& inFileName, std::string& ioText);
    // A whole file of the last running mod that has it in its Config folder, standing for the game's own file of that
    // name beside the exe (the lobby's verifier key, _wonkver.pub) -> its path, empty when no running mod has one
    std::string FindConfigFile(const std::string& inFileName);
    // A whole file of the last running mod that has it at inPath below its folder, a mod's layers ahead of its own
    // (inPath with '\\' or '/': "Data/WONLobby Resources/images/a.jpg"), standing for the game's file at that path
    // below the game's folder (the lobby's files: WONGUI's ComponentConfig::GetResourceFile) -> its path, empty when
    // no running mod has one
    std::string FindFile(const std::string& inPath);
    // The file that stands at inPath, a file's path below the game's folder inGameFolder (with its trailing
    // separator) or below a running mod's folder: where the file sits in the game's layout, then the last running
    // mod's file there (FindFile), else the game's own -> inPath itself when it is below neither. So a file one of the
    // lobby's files names, its includes too, is a mod's when a mod has it, and a mod's lobby file that names a file
    // the mod does not have reads the game's.
    std::string FindStandIn(const std::string& inPath, const std::string& inGameFolder);

    // Every mod found, in the load order file's order (the Mods tab's list).
    unsigned long GetModCount() const { return (unsigned long)this->mMods.size(); }
    const EEMod& GetMod(unsigned long inIndex) const { return this->mMods[inIndex]; }
    // The Mods tab: switches a mod on or off / moves it to another place of the list. Nothing is written yet.
    void SetEnabled(unsigned long inIndex, bool inEnabled);
    void Move(unsigned long inFrom, unsigned long inTo);
    // The Mods tab: a mod's setting given a value (made one the setting can take: in its range, on its step, one of
    // its entries) / every setting of a mod back to its default. Nothing is written yet.
    void SetOption(unsigned long inIndex, unsigned long inOption, const std::string& inValue);
    void ResetOptions(unsigned long inIndex);
    // Writes the mods' values (Mods\<folder>.ini) -> false when a file cannot be written.
    bool SaveOptions() const;
    // What a mod keeps for itself in its Mods\<folder>.ini beside its settings (a script's ee.store: the key an
    // online service gave this player), by section and name. The [Settings] section is the Mods page's.
    std::string GetStored(const EEMod& inMod, const std::string& inSection, const std::string& inName) const;
    bool SetStored(const EEMod& inMod, const std::string& inSection, const std::string& inName,
                   const std::string& inValue) const;
    // The Mods page's OK: the running mods take the list's values of their settings that apply at once (every one not
    // marked Startup) -> true when a value changed
    bool ApplyLiveOptions();
    // A running mod's setting as it stands now, as text (a number, "0" / "1", a choice's entry) -> empty when the mod
    // is not running or has no such setting
    std::string GetSetting(const std::string& inModID, const std::string& inKey) const;
    // The host's side of a game with other players (ee/EEModJoin.h): the running simulation mods' settings that apply
    // at once (not Startup, not Cosmetic, not a heading), in load order and config.ini's order, each as its mod's id,
    // its key and its value as this player has it now
    struct HostSetting {
        std::string mModID;
        std::string mKey;
        std::string mValue;
    };
    std::vector<HostSetting> GetHostSettings() const;
    // A joining player's side: the host's values taken by the running mods for this game (a setting this start's
    // mods do not have, a Startup one or a heading is left out and logged; a value made one the setting can take),
    // each mod's other settings as they were -> how many were taken
    unsigned long SetHostSettings(const std::vector<HostSetting>& inSettings);
    // The player's own values back in the running mods (nothing when the game does not play the host's)
    void EndHostSettings();
    bool HasHostSettings() const { return this->mHasHostSettings; }
    // Whether the list as it stands would run other mods, or the same in another order, or with other values of
    // the settings read while the data loads, than this start runs.
    bool NeedsRestart() const;
    // Writes the list to config.ini's [Mods] -> false when the file cannot be written.
    bool SaveLoadOrder() const;
    // Puts the list back as the file has it (the Mods tab left without OK).
    void ReloadLoadOrder();

    // A line into Mods\mods.log (printf form).
    void Log(const char* inFormat, ...);

private:
    void FindMods();
    void ReadOptions(EEMod& ioMod);
    void ApplyLoadOrder();
    std::vector<EEMod> ResolveActive() const;

    std::string mModsDirectory;             // the data root's Mods\ in the game's form, with a trailing separator
    std::vector<EEMod> mMods;
    std::vector<EEMod> mActive;
    std::vector<std::string> mLeftOut;      // the folders LeaveOut took out of mActive (the list still runs them)
    bool mHasStarted;
    bool mHasHostSettings;                  // the running mods' settings are the host's (SetHostSettings)
    bool mHasModsChecksum;                  // GetModsChecksum has made mModsChecksum
    unsigned long mModsChecksum;
};

extern EEModManager gModManager;

// Every registration of the mod inModID dropped, of every kind: its handlers of the events (ee/EEModEvents.h), the
// classes its native module registered (ee/EEClassRegistry.h), its fields of the saved property store with their
// values (ee/EEModProperties.h), its save layout (ee/EEModSaveLayout.h), the writer and the reader of its own saved
// state (ee/EEModSavedState.h) and the slots of the marked functions its native module overrides
// (ee/EEModOverride.h: what lay under them again). The one call for a mod left out of this start
// (EEModManager::LeaveOut, a failed script: ee/EEModNative.h): a new kind of registration is dropped here.
void EEModDropRegistrations(const std::string& inModID);

// Puts the running mods' own Data folders on the game's data search path, ahead of what is on it, a later mod's
// ahead of an earlier one's: a file there stands for the game's file of the same name (a mod's Data\Textures\a.sst
// for the game's Data\Textures\a.sst). Whole files only; the db tables are changed by a mod's script instead
// (Mods/EEModDatabase.h).
class FSPath;
void EEModAddDataDirectories(FSPath* inPath);

// The tech tree's question as it loads a tech (EETechTreeNode::Load): the prerequisites a running mod's script gave
// the tech inID (a row's `prerequisites`) are put in ioPrerequisites, in place of what the record's four fields
// gave. Nothing is touched when no script gave any (Mods/EEModDatabase.h).
void EEModGetPrerequisites(long inID, std::vector<long>& ioPrerequisites);
// The tech tree's question when a tech is researched (EETechTree::TellModDependents): the techs whose script-given
// prerequisites name inID, in the tech tree's row order
void EEModGetDependents(long inID, std::vector<long>& outDependents);
// (a tech's epoch word and the rows' own numbers: ee/EEModOwnNumbers.h)
// The epochs' questions (a script's ee.epochs): the name a running mod gave the epoch of that stable id -> false
// when none did; the id of a string with that name (what names an epoch by a string's id: a control's tool tip) -> -1
// when none did; the epoch a mod's new epoch was made from (its music, the buildings that research it) -> -1 for
// an epoch of the game's own; the epoch the chain starts at -> -1 when no mod said (the table's first)
bool EEModGetEpochName(long inStableID, std::string& outName);
long EEModGetEpochNameID(long inStableID);
long EEModGetEpochSource(long inStableID);
long EEModGetFirstEpoch();

// The start-up's first call: a copy of the game the Mods page's Restart started waits here for the closing one
// (Mods/EEModSettingsPage.cpp)
void EEModWaitForRestart();

// An INI file (a mod.ini, a mod's settings, config.ini's [Mods]) as read: its sections in the file's order, each with its values in the file's order.
// Names are matched ignoring ASCII case. Lines starting with ';' or '#' are comments.
class EEModIniFile {
public:
    struct Section {
        std::string mName;
        std::vector<std::pair<std::string, std::string> > mValues;
    };

    // -> false when the file cannot be read (the object is then empty)
    bool Read(const std::string& inPath);
    const Section* FindSection(const char* inName) const;
    // The value's text, or inDefault when the section or the value is missing
    std::string Get(const char* inSection, const char* inName, const char* inDefault = "") const;
    // Sets a value (its section made when there is none)
    void Set(const char* inSection, const char* inName, const std::string& inValue);
    // Writes the sections and their values under inHead (a comment line, or NULL) -> false when it cannot be written
    bool Write(const std::string& inPath, const char* inHead) const;

    std::vector<Section> mSections;
};

#endif
