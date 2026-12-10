// EEModCivilizations: what a civilization is to the mods, its tags, and the traits they give it (new unit, not in the
// original game; Mods/EEModCivilizations.cpp).
//
// A tag names what a civilization is, in no language: "great_britain", "england". A tag is written in any letter
// case, with spaces or underscores alike ("Great Britain" is the tag great_britain). A player's civilization has:
//   - a premade civilization's own (the premade it is, ee/EEModPlayers.h): its file's name, and the tags the mods give
//     that premade (a script's ee.civilization("Great Britain"):tag("england"));
//   - a civilization made in the Civilization Builder: the tags its file carries, after the upgrade list, where the
//     original game stops reading (the tags of the file it was made from: a premade's above, or another file's). A
//     player sends them to the others in a message of their own, only while a running mod declared a tag or a trait:
//     the original's players never see one;
//   - the tags a handler gives the player during the game (p:add_tag).
//
// A trait is what a civilization has that its upgrades do not say. A mod declares it while its scripts first run,
// with the tags that give it (free, and nowhere on the Civilization Builder's screen); a handler gives one to a
// player too (p:give_trait). Its effect: a unit replaced, the player's every unit of one unit class made as another
// class (Grenadier as British Infantry):
//   - the player's technology that makes the old unit makes the new one, with the new unit's name, picture and costs
//     (its own technology's) in the old one's place on the panel and under its hot key: the technology keeps its id,
//     its prerequisites, its epoch and its buildings (a copy of the technology's data for that player);
//   - the new unit's own technology is hidden from the player;
//   - the player's units of the old class become the new one, and so do the ones an upgrade makes: an event's effect
//     that converts units to the old class converts the player's to the new one, with the queued ones; one that
//     converts from the old class converts from the new one too;
//   - an event's effect on the old class (its attack, armor ...) has the new one too, for that player.
// A trait also gives looks: a unit class drawn with another class's model in the ages the look names (the House as
// the Asian House from the Middle Ages on). Where an age's event sets the class's model for the player (an effect
// of kind 6, SetEventUnitModel), the look's model is set in its place, drawn at the look class's size (the player's
// scale of the class, as the model was made for it); where it sets the button of the technology that makes the class
// (kind 1, SetEventButton), the look class's picture is set at that button's place and hot key, the build button and
// the portrait. The class keeps its name, stats and footprint. An age
// without the look gives the class its own size again. A player reaching an age sets the looks of that age, also of
// a class the age's event does not re-skin; a look that ends in such an age stays until an age re-skins the class.
// A trait the player has when its age already came sets its look at once.
// A trait also gives texture layers and retextures, drawing only (a unit's texture with a layer laid on it, its skin
// coloured; a unit drawn with another texture), in the ages they name; ee.texture_layer and ee.retexture give them to
// every player (EEModUnitTexture).
// A trait applies when the civilization is applied (civilization_applied, ee/EEModEvents.h), and after a saved game
// loads, from what the save keeps (its tags and given traits; the units are the save's). Applied, it stays for the
// game. One line in Mods\mods.log for each unit a player has replaced.
//
// The declarations are a simulation mod's (a cosmetic mod changes nothing of a game), and go with the scripts
// (EEModCloseScripts) and with a mod left out (EEModDropRegistrations).
#ifndef EE_MODCIVILIZATIONS_H
#define EE_MODCIVILIZATIONS_H

#include <string>
#include <utility>
#include <vector>

class EEPlayer;
class EEGraphicObject;
class EEComplexUnit;
class EECivilizationManager;
class EEUnitClassUpgrade;
class FSFile;
class NEMessage;
struct EECivilizationCategoryEntry;
struct EECivilizationEntry;
class UString;
class UWideString;
struct EEEventEffect;

// ---- what the scripts declare (while they first run)

// The tag as the mods compare it: letter case and spaces gone (lower case, a space an underscore)
std::string EEModTagKey(const std::string& inTag);
// A tag the premade civilization of that file (dbpremadecivs: "Great Britain") has, given by the mod inModID
void EEModAddPremadeTag(const std::string& inModID, const std::string& inPremade, const std::string& inTag);
// A look a trait gives: the unit class mUnit drawn with the model of the class mLook, or with the graphic mGraphic
// (its place in the graphics table, which is its media index) when mLook is -1, in the ages mAges names, else from
// mFrom to mTo (the epochs' stable ids, each -1 for no bound), by the chain of ages
struct EEModLook {
    long mUnit;
    long mLook;
    long mGraphic;
    long mFrom;
    long mTo;
    std::vector<long> mAges;
};
// A trait of the mod inModID: the units it replaces (pairs of unit classes: the old, the new), its looks, the tags
// that give it -> false and why when it is refused (a name another of the mod's traits has, a unit replaced twice).
// Two mods' traits of the same name are two traits
bool EEModDeclareTrait(const std::string& inModID, const std::string& inName,
                       const std::vector<std::pair<long, long> >& inReplacements, const std::vector<EEModLook>& inLooks,
                       const std::vector<std::string>& inTags, std::string& outWhy);
// The trait the tag gives (a tag's own trait, ee.civilization_tag): its name, made when there is none
std::string EEModTagTrait(const std::string& inModID, const std::string& inTag);
// A unit the mod's trait replaces -> false and why when it is refused
bool EEModAddTraitReplacement(const std::string& inModID, const std::string& inName, long inFrom, long inTo,
                              std::string& outWhy);
// A look the mod's trait gives -> false and why when it is refused
bool EEModAddTraitLook(const std::string& inModID, const std::string& inName, const EEModLook& inLook,
                       std::string& outWhy);
// A texture layer (lle/GETextureLayers.h) laid on a unit's texture: the layer mLayer, on the textures of the unit
// classes mUnits (none: every unit) that have a file of it (Data\Layers\<layer>\<texture>.png), laid in the way mMode
// (GETextureLayerMode) with the colour mColor (0xRRGGBB, when mHasColor), in the ages as a look's: mAges, else from
// mFrom to mTo (stable ids, each -1 for no bound)
struct EEModTextureLayer {
    std::string mLayer;
    char mMode;
    bool mHasColor;
    unsigned long mColor;
    std::vector<long> mUnits;
    long mFrom;
    long mTo;
    std::vector<long> mAges;
};
// A unit class drawn with the texture mTexture ("textures\x") in place of its graphic's own (on every part of the
// graphic that has the graphic's texture), in the ages as a look's
struct EEModRetexture {
    long mUnit;
    std::string mTexture;
    long mFrom;
    long mTo;
    std::vector<long> mAges;
};
// A texture layer, a retexture, the mod's trait gives -> false and why when it is refused. A unit has one layer of a
// name: a handler's (p:texture_layer, standing for every other of its name), else the first that covers the unit of
// the player's traits' in their order, then of every player's (ee.texture_layer); a unit's first retexture is its
// texture
bool EEModAddTraitTextureLayer(const std::string& inModID, const std::string& inName, const EEModTextureLayer& inLayer,
                               std::string& outWhy);
bool EEModAddTraitRetexture(const std::string& inModID, const std::string& inName, const EEModRetexture& inRetexture,
                            std::string& outWhy);
// A texture layer, a retexture, of every player whatever its civilization (ee.texture_layer, ee.retexture; a cosmetic
// mod's too: they change only how the game is drawn), after the traits' -> false and why when it is refused
bool EEModAddTextureLayer(const std::string& inModID, const EEModTextureLayer& inLayer, std::string& outWhy);
bool EEModAddRetexture(const std::string& inModID, const EEModRetexture& inRetexture, std::string& outWhy);
// Whether a running mod declared a tag or a trait (the game then sends a made civilization's tags)
bool EEModUsesCivilizationTags();
// What the mod declared, or every script's, dropped
void EEModDropCivilizations(const std::string& inModID);
void EEModDropScriptCivilizations();

// ---- a game's players

// The tags of the player's civilization and its own (the premade's first, then the file's, then a handler's), each
// once, as written -> false when the game has no such player
bool EEModGetPlayerTags(long inPlayer, std::vector<std::string>& outTags);
bool EEModPlayerHasTag(long inPlayer, const std::string& inTag);
// A tag, a trait, a unit replaced, given by a handler of the simulation -> false and why when it is refused. The trait
// a handler of the mod inModID names: the mod's own, else the one other mod's of that name
bool EEModAddPlayerTag(long inPlayer, const std::string& inTag, std::string& outWhy);
bool EEModGivePlayerTrait(long inPlayer, const std::string& inModID, const std::string& inName, std::string& outWhy);
bool EEModReplacePlayerUnit(long inPlayer, long inFrom, long inTo, std::string& outWhy);
// The tags of a made civilization's file, the player's from now on (the message the player sent; the file of a
// computer player's civilization, EEApplyCivilizationFile)
void EEModSetPlayerFileTags(long inPlayer, const std::vector<std::string>& inTags);
// A trait the player's civilization bought (a power of a script's category, below), the player's from now on, saved
// with the game
void EEModGrantPlayerTrait(EEPlayer* inPlayer, const std::string& inModID, const std::string& inName);
// The player's traits applied (civilization_applied, before its handlers)
void EEModApplyCivilizationTraits(EEPlayer* inPlayer);
// Every player's traits applied without converting its units: a game begun from a file (a save, a scenario, the
// scenario editor's test) trains the replacing units from then on, and the units it holds stay as they are
void EEModApplyStandingTraits();
// The model the player's traits give the unit class at the epoch inEpoch (a stable id), the first trait's that gives
// one (SetEventUnitModel) -> NULL when none does
EEGraphicObject* EEModGetPlayerLook(EEPlayer* inPlayer, long inUnitClass, long inEpoch);
// The player's size of the unit class for the model it was given in place of inOldModel: a look's model drawn at its
// class's size, the class's own size again when inOldModel was a look's and inModel is not; its units resized
void EEModSetLookScale(EEPlayer* inPlayer, long inUnitClass, EEGraphicObject* inOldModel, EEGraphicObject* inModel);
// The looks the player's traits give in the epoch inEpoch (a stable id) set, the player having reached it
void EEModApplyEpochLooks(EEPlayer* inPlayer, long inEpoch);
// After a button effect of the event of inID ran (SetEventButton): the button of a look the player's traits give the
// class its technology makes, in that event's epoch
void EEModApplyLookButton(EEEventEffect* inEffect, long inPlayerIndex, long inID, EEPlayer* inPlayer);
// Whether the technology inID is the own technology of a unit the player has in place of another: hidden from the
// player (the scenario editor's switch), the replaced unit's technology making the unit, and kept hidden (p:show_tech)
bool EEModIsReplacingUnitTechnology(long inPlayer, long inID);
// The player's own way of the texture layer inLayer.mLayer, a handler's of the simulation (p:texture_layer), saved
// with the game: inChoice kLayerLaid laid as inLayer says (its units and ages too), kLayerHidden not laid at all,
// kLayerTraits as the player's traits and the mods lay it again -> false and why when it is refused
enum EEModLayerChoice { kLayerTraits, kLayerLaid, kLayerHidden };
bool EEModSetPlayerTextureLayer(long inPlayer, const EEModTextureLayer& inLayer, long inChoice, std::string& outWhy);
// The texture the player's unit of the class inUnitClass is drawn with, the part inPart of its graphic inSource having
// inTexture: the retexture and the texture layers the mods give the class for the player in its age, the texture
// loaded once and kept for the session; inTexture when they give none (EEROUnits::DrawUnitModel). Drawing only: the
// game's simulation never asks it
class GETexture;
GETexture* EEModUnitTexture(EEGraphicObject* inSource, unsigned long inPart, long inPlayer, long inUnitClass,
                            GETexture* inTexture);
// Every player's texture layers and retextures handed to the drawing afresh, from what the mods give and the players'
// state (a saved game loaded while no simulation mod runs, EEModKeepSavedState: the traits' own way does it otherwise)
void EEModPublishAllTextureLooks();

// ---- a made civilization's file, and its tags sent (Mods/EEModCivilizationTags.cpp)

// A civilization file read where it stands, as the original reads one (EELoadCivilization) and on through its block:
// its name, its upgrade list, the block's tags and named upgrades. An upgrade of the list is kept when its category's
// number never moves (EEModIsFixedCategory: a retail file's, Art of Conquest's powers among them, numbers them as the
// game does); one of a category that is not there, or whose number depends on the mods that run, is left out, logged
// (the game's file names such an upgrade in its block, after the list: its tags, and its upgrades of the mods'
// categories by their names, EEModFindUpgrade; one no running mod has left out, logged). -> the file's error
long EEModReadCivilizationFile(FSFile& inFile, UWideString& outName, std::vector<unsigned short>& outUpgrades,
                               std::vector<std::string>& outTags);
// The block written where the file stands, when there is a tag or a named upgrade (CivBuilderWriteCivilization) ->
// the file's error
long EEModWriteCivilizationFileBlock(FSFile& inFile, const std::vector<std::string>& inTags,
                                     const std::vector<unsigned short>& inNamed);
// The upgrades of the mods' categories among a civilization's taken out of them into outNamed: a file's upgrade list
// holds the game's own categories' upgrades, whose numbers never move, as the original's does (the original's game
// reads such a file), and its block the others by their names
void EEModSplitNamedUpgrades(std::vector<unsigned short>& ioUpgrades, std::vector<unsigned short>& outNamed);
// The Civilization Builder's civilization's tags: the file's it was made from (a premade's: its own, above), sent with
// it, written in its file
void EEModSetBuilderTags(const std::vector<std::string>& inTags);
const std::vector<std::string>& EEModGetBuilderTags();
// A premade civilization's own tags, by its file's name (its name, and the mods' tags of it)
void EEModGetPremadeTags(const std::string& inPremade, std::vector<std::string>& outTags);
// The tags of the player's made civilization sent to every player, the player's own game too (the message
// kMessageCivilizationTags, ee/EEModJoin.h): the caller sends it while a running mod uses tags
// (EEModUsesCivilizationTags), so that the original's players never see one
void EEModSendCivilizationTags(unsigned char inPlayer, const std::vector<std::string>& inTags);
// The message's maker (EERegisterMessageClasses)
NEMessage* EEModBuildCivilizationTagsMessage(unsigned char* inMemory);

// ---- the game's events (EEEvent::RunEffect)

// Whether a player has a unit replaced (the events then ask below)
bool EEModHasUnitReplacements();
// The effect of kind 19 for the player, the units it converts as the player's civilization has them
long EEModConvertEventUnits(EEEventEffect* inEffect, long inPlayerIndex, long inID, EEComplexUnit* inUnit);
// The effect of kind 2 for the player, run again for the units the player has in place of the effect's
void EEModApplyEventAttributeToo(EEEventEffect* inEffect, long inPlayerIndex, EEPlayer* inPlayer);

// ---- the categories of upgrades the mods add (Mods/EEModCivilizationCategories.cpp)
//
// A mod adds a category of upgrades to the Civilization Builder's: a native module from its EEModMain
// (EEModHost::mAddCivilizationCategory, ee/EEModNative.h), a simulation mod's only. The game's table of categories
// holds 35 (EECivilizationManager::mCategories): the ones the game's file has, then the mods', in load order, as the
// categories load (EECivilizationManager::Load); one that finds the table full is left out, logged. A category's
// number is in its upgrades' ids, which a civilization file and a game's players share: a category that must have the
// number a retail game gives it (Art of Conquest's powers, 27) asks for it, and has it before the others are placed
// (logged when it cannot: the number taken or past the table's end). While a mod adds
// one, every category has all 60 levels (mLevelCount; Empire Earth's file has 37 of them): a category's levels past
// 0x25 are what Art of Conquest calls powers, each one a thing a civilization buys once (its value drawn nowhere, its
// name IDS_CIV_POWER_BASE and on, EECBUIListBox::FormatUpgrade). An upgrade of a mod's category is applied, for each
// unit class of the category's unit set, by the mod (mApplyLevel), else by the game (ApplyUpgradeLevel).
//
// A script's category (ee.civ_builder.category("Elite Infantry"):power("British Infantry", { cost = 4, replace_unit =
// { "Grenadier", "British Infantry" } })) has a power at each level from 0x26, in the order declared, its cost the
// level's bonus (no cost per pick): a power is a trait of the same name (ee.trait), which a civilization that buys it
// has. Its names are the strings civ_category_<the category's name as a tag> and civ_power_<the power's>, the mod's
// text of them where its Strings file has one, else the name as declared. A civilization file names a bought power,
// by its category's and its own name, in the block after its upgrade list.
struct EEModCivilizationCategory {
    const char* mName;                      // in Mods\mods.log
    unsigned long mNumber;                  // the number it must have in the table; 0: the next free one
    // The category's record made as the categories load, its ids given and the rest 0: its name's string id, its unit
    // set, its cost per pick, its levels' values and bonuses (a level's cost is its bonus times 100). inCategory: its
    // number in the table, the category of its upgrades' ids (EECivilizationManager::MakeUpgrade)
    void (*mMake)(unsigned long inCategory, EECivilizationCategoryEntry& ioEntry);
    // A level of the category bought, applied to the player's unit class inUnitType of its unit set -> false where the
    // game's own levels apply it (EECivilizationManager::ApplyUpgradeLevel)
    bool (*mApplyLevel)(unsigned long inCategory, EEUnitClassUpgrade* inUpgrade, unsigned long inIndex, long inUnitType,
                        float inValue, EEPlayer* inPlayer);
    // The string id of a level's name -> -1 where the game names it (IDS_CIV_BONUS_BASE and IDS_CIV_POWER_BASE and on);
    // NULL: every level the game's
    long (*mLevelNameID)(unsigned long inCategory, unsigned long inIndex);
};
// The category added for the mod inModID -> false and why when it is refused
bool EEModAddCivilizationCategory(const std::string& inModID, const EEModCivilizationCategory& inCategory,
                                  std::string& outWhy);
// Whether a running mod adds a category
bool EEModAddsCivilizationCategories();
// The mod's categories dropped (EEModDropCivilizations), or every script's (EEModDropScriptCivilizations)
void EEModDropCivilizationCategories(const std::string& inModID);
void EEModDropScriptCivilizationCategories();
// A category of the running mod inModID's scripts, by its name: made when there is none -> its handle for
// EEModAddScriptPower; -1 and why when it is refused
long EEModAddScriptCategory(const std::string& inModID, const std::string& inName, std::string& outWhy);
// A power of the script's category: its trait declared (the units it replaces, its looks) -> false and why when it is
// refused
bool EEModAddScriptPower(long inCategory, const std::string& inName, long inCost,
                         const std::vector<std::pair<long, long> >& inReplacements,
                         const std::vector<EEModLook>& inLooks, std::string& outWhy);
// An upgrade by its names, as a file's block and a script name it: its category's (a row's label of the categories'
// table, dbcivilization: "Spaceships"; a mod's category's name: "Special Powers", a script's "Elite Infantry") and
// its level's (the key of the string the game names the level with: civ_bonus_attack, civ_power_slavery). The game's
// own categories are the first kGameCivilizationCategories, whose numbers never move; a mod's category's number
// depends on the mods that run.
const unsigned long kGameCivilizationCategories = 25;   // (Empire Earth's dbcivilization.dat: its rows with an index)
// Whether the category of that number has it whatever mods run: one of the game's file's, or a mod's that asks for
// its number and has it (EEModCivilizationCategory::mNumber)
bool EEModIsFixedCategory(unsigned long inCategory);
// The names of an upgrade of a mod's category -> false for one of the game's own categories, or one with no name
bool EEModGetUpgradeName(unsigned short inUpgrade, std::string& outCategory, std::string& outLevel);
// The upgrade id of those names, of any category (letter case does not count) -> false when no category or level of
// the running game has them
bool EEModFindUpgrade(const std::string& inCategory, const std::string& inLevel, unsigned short& outUpgrade);
// Each category in Mods\mods.log, its name and its levels' string keys, as a file's block, ee.add_civilization and a
// script name an upgrade (while a mod runs; the categories loaded)
void EEModLogCivilizationCategories();
// The mods' categories added to the table after the file's, numbered after the last the file added
void EEModMakeCivilizationCategories(EECivilizationManager& ioManager, long inLastDatabaseID, long inLastIndex);
// A level of a mod's category applied (EECBProcessUpgrade::Execute) -> false where the game applies it
bool EEModApplyCivilizationLevel(unsigned long inCategory, EEUnitClassUpgrade* inUpgrade, unsigned long inIndex,
                                 long inUnitType, float inValue, EEPlayer* inPlayer);
// The string id of a mod's category's level's name (EECBUIListBox::FormatUpgrade) -> -1 where the game names it
long EEModGetCivilizationLevelNameID(unsigned long inCategory, unsigned long inIndex);

// ---- the premade civilizations the mods declare (Mods/EEModPremadeCivilizations.cpp)
//
// A simulation mod's script declares a premade civilization (ee.add_civilization("Japan", { name = "japan", era =
// "...", upgrades = { { "Infantry - Sword", "civ_bonus_attack" }, ... } })): the script adds its row to the premade
// civilizations' table (dbpremadecivs: its file name, its index after the others', its name's and its era's strings),
// unless the game's data or an earlier mod in the load order has a premade of that file name, when the declaration
// adds nothing (the first one is the civilization, in every game). Its upgrades are named (EEModFindUpgrade), or a
// civilization file of the mod's (Data\Civilizations\<file>) holds them; one the running game has no category or
// level for is left out, logged. Once the categories loaded, the row's checksum is made as the game counts a
// civilization's (EECivilizationManager::LoadPremadeCivilizations), and the game reads the civilization where it
// reads a civilization file (EELoadCivilization): a player's pick, the host's check, a computer's, a campaign's and
// the scenario editor's all take it as a premade. A computer player picks it in the epochs the declaration names.
struct EEModCivilizationDeclaration {
    std::string mFile;                                          // its file name: the name a pick carries, its tag
    std::vector<std::pair<std::string, std::string> > mUpgrades;  // its upgrades by their names: category, level
    std::string mCivilizationFile;                              // or the mod's file of them; empty: mUpgrades
    long mComputersFrom;                                        // the epochs a computer picks it in (stable ids);
    long mComputersTo;                                          // -1: none
};
// A civilization the mod declared, its row added
void EEModDeclareCivilization(const std::string& inModID, const EEModCivilizationDeclaration& inDeclaration);
// The mod that declared the premade of that file name -> empty when no mod did
std::string EEModGetCivilizationDeclarer(const std::string& inFile);
// The mod's declarations dropped (EEModDropCivilizations), or every script's (EEModDropScriptCivilizations)
void EEModDropCivilizationDeclarations(const std::string& inModID);
void EEModDropScriptCivilizationDeclarations();
// The declared civilizations' upgrades found and their rows' checksums made, in the premade civilizations as their
// table loaded (EECivilizationManager::LoadPremadeCivilizations)
void EEModMakeDeclaredCivilizations(std::vector<EECivilizationEntry>& ioCivilizations);
// A declared civilization's name and upgrades by its file name, as its file would give them -> false for any other
bool EEModLoadDeclaredCivilization(const UString& inName, UWideString& outName,
                                   std::vector<unsigned short>& outUpgrades);
// The declared civilizations a computer player may pick in its epoch inEpoch, after the game's (EEComputerPlayer::
// ChooseCivilization)
void EEModAddComputerCivilizations(long inEpoch, std::vector<UString>& ioNames);

// ---- the saved game's part, and a game's end

// Whether a running mod is a simulation mod, whose handlers may tag a civilization or replace a unit: the game's
// openings below ask it first, and are nothing without one (the original's save, load and game, byte for byte)
bool EEModKeepsCivilizations();
// Whether there is anything to save (a player has a tag, a given trait or a replaced unit)
bool EEModHasCivilizationState();
void EEModWriteCivilizations(std::vector<unsigned char>& ioData);
void EEModReadCivilizations(const std::vector<unsigned char>& inData);
// The section read (before the save's own bytes load: from then the events the load runs again have the replacing
// units too); then, the load done, the saved state the game's when the save loaded (inLoaded), its units' technologies
// made again
void EEModKeepSavedCivilizations(bool inLoaded);
// The game's players' state gone with the game
void EEModClearCivilizations();

#endif
