// EEModProperties: the saved property store (new unit, not in the original game; ee/EEModProperties.h).
#include <windows.h>
#include <float.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "platform/PlatString.h"
#include "platform/PlatThread.h"

#include "ee/EEPlayer.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPhysics.h"
#include "ee/EEModEvents.h"
#include "ee/EEModManager.h"
#include "ee/EEModProperties.h"

#include "EEModBlockData.h"

// One field: who declared it, what it is, and its values that are not its default
struct EEModProperty {
    std::string mModID;
    std::string mName;
    long mOn;                               // EEModPropertyOn
    long mType;                             // EEModPropertyType
    double mDefault;
    bool mIsByScript;                       // its mod's script declared it (else its native module)
    bool mIsDeclared;                       // false once dropped: its number is not given again
    std::map<long, double> mValues;         // by owner, in their order
};

// A field of a saved game's block, as EEModReadProperties read it
struct EEModSavedProperty {
    std::string mModID;
    std::string mName;
    long mOn;
    long mType;
    std::vector<std::pair<long, double> > mValues;
};

// A declared field's key in sIndex: its mod's id (in any case), what it is on, its name
struct EEModPropertyKey {
    std::string mModID;
    long mOn;
    std::string mName;

    bool operator<(const EEModPropertyKey& inOther) const
    {
        if (this->mOn != inOther.mOn)
            return this->mOn < inOther.mOn;
        if (this->mName != inOther.mName)
            return this->mName < inOther.mName;
        return PlatStrICmp(this->mModID.c_str(), inOther.mModID.c_str()) < 0;
    }
};

static const char* const kOnWords[kModPropertyOnCount] = {"the game", "a player", "a unit"};

// The fields by their numbers, every one ever declared in this session (a dropped one keeps its place): the order of
// the checksum and of the saved block
static std::vector<EEModProperty> sProperties;
// The declared fields' numbers by their keys, made as each is declared and dropped (EEModFindProperty, asked for each
// value a script reads or writes)
static std::map<EEModPropertyKey, long> sIndex;
// The units that left the game (EEModDropUnitProperties), each with the game's time it left at
static std::vector<std::pair<long, long> > sRemovedUnits;
// How many of them are declared (EEModHasProperties)
static unsigned long sDeclaredCount;
// The values of the save being loaded (EEModReadProperties), for EEModKeepSavedProperties
static std::vector<EEModSavedProperty> sSaved;
// The store's lock: the simulation's handlers write it on the physics thread, the drawing's and the interface's read
// it on theirs, the sync checksum and a save read it (made with the first field, on the main thread as the mods start,
// before any of those threads asks: a field is declared only then)
static PlatMutex* sLock;

// Holds the store's lock while it is in scope
struct EEModPropertyLock {
    EEModPropertyLock()
    {
        if (sLock != NULL)
            PlatMutexLock(sLock);
    }
    ~EEModPropertyLock()
    {
        if (sLock != NULL)
            PlatMutexUnlock(sLock);
    }
};

// Whether the value is one the type takes
static bool EEModIsPropertyValue(long inType, double inValue)
{
    if (inType == kModPropertyWhole)
        return inValue >= (double)INT32_MIN && inValue <= (double)INT32_MAX && inValue == (double)(int32_t)inValue;
    if (inType == kModPropertyNumber)
        return inValue >= -DBL_MAX && inValue <= DBL_MAX;
    return inValue == 0.0 || inValue == 1.0;
}

static const char* EEModPropertyTypeText(long inType)
{
    if (inType == kModPropertyWhole)
        return "a whole number from -2147483648 to 2147483647";
    if (inType == kModPropertyNumber)
        return "a number, finite";
    return "true or false";
}

bool EEModHasProperties()
{
    return sDeclaredCount != 0;
}

long EEModDeclareProperty(const EEMod& inMod, long inOn, const std::string& inName, long inType, double inDefault,
                          bool inIsByScript, std::string& outWhy)
{
    if (EEModIsOutsideSimulation()) {
        outWhy = "a saved property is declared as the mods start, not from a handler";
        return -1;
    }
    if (!inMod.mIsSimulation) {
        outWhy = "a cosmetic mod keeps nothing in a game: it declares no saved property (Kind = simulation in its "
                 "mod.ini for a mod that does)";
        return -1;
    }
    if (inOn < 0 || inOn >= kModPropertyOnCount || inType < 0 || inType >= kModPropertyTypeCount) {
        outWhy = "a saved property is on the game, a player or a unit, and a whole number, a number or true / false";
        return -1;
    }
    if (inName.empty()) {
        outWhy = "a saved property has a name";
        return -1;
    }
    if (EEModFindProperty(inMod.mID, inOn, inName) >= 0) {
        outWhy = "the saved property \"" + inName + "\" of " + kOnWords[inOn] + " is declared already";
        return -1;
    }
    if (!EEModIsPropertyValue(inType, inDefault)) {
        outWhy = "the saved property \"" + inName + "\": its default is " + EEModPropertyTypeText(inType);
        return -1;
    }
    if (sLock == NULL)
        sLock = PlatMutexCreate();
    EEModPropertyLock theLock;
    EEModProperty theProperty;
    theProperty.mModID = inMod.mID;
    theProperty.mName = inName;
    theProperty.mOn = inOn;
    theProperty.mType = inType;
    theProperty.mDefault = inDefault;
    theProperty.mIsByScript = inIsByScript;
    theProperty.mIsDeclared = true;
    sProperties.push_back(theProperty);
    sDeclaredCount++;
    EEModPropertyKey theKey = {inMod.mID, inOn, inName};
    sIndex[theKey] = (long)sProperties.size() - 1;
    return (long)sProperties.size() - 1;
}

long EEModFindProperty(const std::string& inModID, long inOn, const std::string& inName)
{
    EEModPropertyLock theLock;
    EEModPropertyKey theKey = {inModID, inOn, inName};
    std::map<EEModPropertyKey, long>::const_iterator it = sIndex.find(theKey);
    return it != sIndex.end() ? it->second : -1;
}

bool EEModIsPropertyOf(long inField, const std::string& inModID)
{
    EEModPropertyLock theLock;
    return inField >= 0 && (size_t)inField < sProperties.size() && sProperties[inField].mIsDeclared &&
           PlatStrICmp(sProperties[inField].mModID.c_str(), inModID.c_str()) == 0;
}

long EEModGetPropertyType(long inField)
{
    EEModPropertyLock theLock;
    if (inField < 0 || (size_t)inField >= sProperties.size() || !sProperties[inField].mIsDeclared)
        return -1;
    return sProperties[inField].mType;
}

double EEModGetProperty(long inField, long inOwner)
{
    EEModPropertyLock theLock;
    if (inField < 0 || (size_t)inField >= sProperties.size() || !sProperties[inField].mIsDeclared)
        return 0.0;
    const EEModProperty& theProperty = sProperties[inField];
    std::map<long, double>::const_iterator it = theProperty.mValues.find(inOwner);
    return it != theProperty.mValues.end() ? it->second : theProperty.mDefault;
}

bool EEModSetProperty(long inField, long inOwner, double inValue, std::string& outWhy)
{
    if (EEModIsOutsideSimulation()) {
        outWhy = "a saved property written from a handler that is not the simulation's (a presentation handler, "
                 "tech_cost's, can_afford's or can_convert's, which the interface asks too, or lobby_key_needed's): "
                 "the players' games would differ";
        return false;
    }
    EEModPropertyLock theLock;
    if (inField < 0 || (size_t)inField >= sProperties.size() || !sProperties[inField].mIsDeclared) {
        outWhy = "no saved property of that number is declared";
        return false;
    }
    EEModProperty& theProperty = sProperties[inField];
    if (inOwner < INT32_MIN || inOwner > INT32_MAX) {
        outWhy = "a saved property's owner is a player's number or a unit's id, from -2147483648 to 2147483647";
        return false;
    }
    if (theProperty.mOn == kModPropertyGame && inOwner != 0) {
        outWhy = "the saved property \"" + theProperty.mName + "\" is the game's: its owner is 0";
        return false;
    }
    if (!EEModIsPropertyValue(theProperty.mType, inValue)) {
        outWhy = "the saved property \"" + theProperty.mName + "\" is " + EEModPropertyTypeText(theProperty.mType);
        return false;
    }
    // (a whole number's or a yes / no's -0.0 is kept as 0.0: the checksum and the save take the value's bits)
    if (theProperty.mType != kModPropertyNumber)
        inValue = inValue + 0.0;
    // (only a value that is not the default is kept: the store holds the same whatever the way to it)
    if (inValue == theProperty.mDefault)
        theProperty.mValues.erase(inOwner);
    else
        theProperty.mValues[inOwner] = inValue;
    return true;
}

// Every field inModID names (every script's field when it is NULL) dropped
static void EEModDropPropertiesOf(const std::string* inModID)
{
    EEModPropertyLock theLock;
    for (size_t i = 0; i < sProperties.size(); i++) {
        EEModProperty& theProperty = sProperties[i];
        if (!theProperty.mIsDeclared)
            continue;
        if (inModID != NULL ? PlatStrICmp(theProperty.mModID.c_str(), inModID->c_str()) != 0 : !theProperty.mIsByScript)
            continue;
        theProperty.mIsDeclared = false;
        theProperty.mValues.clear();
        sDeclaredCount--;
        EEModPropertyKey theKey = {theProperty.mModID, theProperty.mOn, theProperty.mName};
        sIndex.erase(theKey);
    }
}

void EEModDropProperties(const std::string& inModID)
{
    EEModDropPropertiesOf(&inModID);
}

void EEModDropScriptProperties()
{
    EEModDropPropertiesOf(NULL);
}

void EEModClearPropertyValues()
{
    EEModPropertyLock theLock;
    for (size_t i = 0; i < sProperties.size(); i++)
        sProperties[i].mValues.clear();
    sRemovedUnits.clear();
}

void EEModDropUnitProperties(long inUnit, long inTime)
{
    EEModPropertyLock theLock;
    // (the units that left at another time go now: their unit_removed, unit_killed and unit_converted have all run,
    // each in the step the unit left in)
    size_t theKept = 0;
    for (size_t i = 0; i < sRemovedUnits.size(); i++) {
        if (sRemovedUnits[i].second == inTime) {
            sRemovedUnits[theKept++] = sRemovedUnits[i];
            continue;
        }
        for (size_t k = 0; k < sProperties.size(); k++) {
            if (sProperties[k].mOn == kModPropertyUnit)
                sProperties[k].mValues.erase(sRemovedUnits[i].first);
        }
    }
    sRemovedUnits.resize(theKept);
    sRemovedUnits.push_back(std::make_pair(inUnit, inTime));
}

// ---- the sync checksum (FNV-1a over the declared fields and their values)

static void EEModHashBytes(uint32_t& ioHash, const void* inData, size_t inLength)
{
    const unsigned char* theBytes = (const unsigned char*)inData;
    for (size_t i = 0; i < inLength; i++) {
        ioHash ^= theBytes[i];
        ioHash *= 16777619u;
    }
}

static void EEModHash32(uint32_t& ioHash, uint32_t inValue)
{
    EEModHashBytes(ioHash, &inValue, 4);
}

static void EEModHashText(uint32_t& ioHash, const std::string& inText)
{
    EEModHash32(ioHash, (uint32_t)inText.size());
    EEModHashBytes(ioHash, inText.data(), inText.size());
}

unsigned long EEModGetPropertyChecksum()
{
    EEModPropertyLock theLock;
    uint32_t theHash = 2166136261u;
    for (size_t i = 0; i < sProperties.size(); i++) {
        const EEModProperty& theProperty = sProperties[i];
        if (!theProperty.mIsDeclared)
            continue;
        EEModHashText(theHash, theProperty.mModID);
        EEModHashText(theHash, theProperty.mName);
        EEModHash32(theHash, (uint32_t)theProperty.mOn);
        EEModHash32(theHash, (uint32_t)theProperty.mValues.size());
        for (std::map<long, double>::const_iterator it = theProperty.mValues.begin(); it != theProperty.mValues.end();
             ++it) {
            EEModHash32(theHash, (uint32_t)it->first);
            EEModHashBytes(theHash, &it->second, 8);
        }
    }
    return theHash;
}

void EEModDumpProperties(FILE* inFile)
{
    EEModPropertyLock theLock;
    for (size_t i = 0; i < sProperties.size(); i++) {
        const EEModProperty& theProperty = sProperties[i];
        if (!theProperty.mIsDeclared)
            continue;
        fprintf(inFile, "OUT OF SYNCH DUMP: Saved property %s.%s of %s has %zu values\n", theProperty.mModID.c_str(),
                theProperty.mName.c_str(), kOnWords[theProperty.mOn], theProperty.mValues.size());
        for (std::map<long, double>::const_iterator it = theProperty.mValues.begin(); it != theProperty.mValues.end();
             ++it) {
            uint64_t theBits;
            memcpy(&theBits, &it->second, 8);
            fprintf(inFile, "OUT OF SYNCH DUMP: Saved property %s.%s of %ld is %.17g (%016llx)\n",
                    theProperty.mModID.c_str(), theProperty.mName.c_str(), it->first, it->second,
                    (unsigned long long)theBits);
        }
    }
}

// ---- the mods block's part

void EEModWriteProperties(std::vector<unsigned char>& ioData)
{
    EEModPropertyLock theLock;
    std::vector<unsigned char> thePart;
    EEModPut32(thePart, (uint32_t)sDeclaredCount);
    for (size_t i = 0; i < sProperties.size(); i++) {
        const EEModProperty& theProperty = sProperties[i];
        if (!theProperty.mIsDeclared)
            continue;
        EEModPutText(thePart, theProperty.mModID);
        EEModPutText(thePart, theProperty.mName);
        EEModPut32(thePart, (uint32_t)theProperty.mOn);
        EEModPut32(thePart, (uint32_t)theProperty.mType);
        EEModPut32(thePart, (uint32_t)theProperty.mValues.size());
        for (std::map<long, double>::const_iterator it = theProperty.mValues.begin(); it != theProperty.mValues.end();
             ++it) {
            uint64_t theBits;
            memcpy(&theBits, &it->second, 8);
            EEModPut32(thePart, (uint32_t)it->first);
            EEModPut32(thePart, (uint32_t)theBits);
            EEModPut32(thePart, (uint32_t)(theBits >> 32));
        }
    }
    EEModPut32(ioData, (uint32_t)thePart.size());
    ioData.insert(ioData.end(), thePart.begin(), thePart.end());
}

void EEModReadProperties(const std::vector<unsigned char>& inData)
{
    sSaved.clear();
    if (inData.empty())
        return;
    EEModBlockReader theReader(inData);
    uint32_t theCount = theReader.Read32();
    for (uint32_t i = 0; i < theCount && theReader.mIsOK; i++) {
        EEModSavedProperty theProperty;
        theProperty.mModID = theReader.ReadText();
        theProperty.mName = theReader.ReadText();
        theProperty.mOn = (long)theReader.Read32();
        theProperty.mType = (long)theReader.Read32();
        uint32_t theValues = theReader.Read32();
        for (uint32_t k = 0; k < theValues && theReader.mIsOK; k++) {
            long theOwner = (long)(int32_t)theReader.Read32();
            uint64_t theBits = theReader.Read32();
            theBits |= (uint64_t)theReader.Read32() << 32;
            double theValue;
            memcpy(&theValue, &theBits, 8);
            theProperty.mValues.push_back(std::make_pair(theOwner, theValue));
        }
        if (theReader.mIsOK)
            sSaved.push_back(theProperty);
    }
}

void EEModKeepSavedProperties(bool inLoaded)
{
    if (inLoaded) {
        EEModClearPropertyValues();
        EEModPropertyLock theLock;
        for (size_t i = 0; i < sSaved.size(); i++) {
            const EEModSavedProperty& theSaved = sSaved[i];
            long theField = EEModFindProperty(theSaved.mModID, theSaved.mOn, theSaved.mName);
            if (theField < 0 || sProperties[theField].mType != theSaved.mType) {
                gModManager.Log("the saved game's property \"%s\" of %s of the mod %s is dropped: no running mod "
                                "declares it so", theSaved.mName.c_str(),
                                theSaved.mOn >= 0 && theSaved.mOn < kModPropertyOnCount ? kOnWords[theSaved.mOn] : "?",
                                theSaved.mModID.c_str());
                continue;
            }
            EEModProperty& theProperty = sProperties[theField];
            for (size_t k = 0; k < theSaved.mValues.size(); k++) {
                double theValue = theSaved.mValues[k].second;
                if (EEModIsPropertyValue(theProperty.mType, theValue) && theValue != theProperty.mDefault)
                    theProperty.mValues[theSaved.mValues[k].first] = theValue;
            }
        }
    }
    sSaved.clear();
}

void EEModKeepLoadedUnits()
{
    EEModPropertyLock theLock;
    // (a unit with values that is not in the loaded game left in the save's last step, and its values wait to be
    // let go as in the game that went on unsaved: EEModDropUnitProperties, the save's time standing for its own; the
    // clock is the save's, read by its load, and no step has run since)
    std::set<long> theGone;
    for (size_t i = 0; i < sProperties.size(); i++) {
        if (sProperties[i].mOn != kModPropertyUnit)
            continue;
        for (std::map<long, double>::const_iterator it = sProperties[i].mValues.begin();
             it != sProperties[i].mValues.end(); ++it) {
            if (gWorld.GetUnit((unsigned long)it->first) == NULL)
                theGone.insert(it->first);
        }
    }
    long theTime = gPhysics != NULL ? gPhysics->GetGameTime() : 0;
    for (std::set<long>::const_iterator it = theGone.begin(); it != theGone.end(); ++it)
        sRemovedUnits.push_back(std::make_pair(*it, theTime));
}
