// EEModManager: the mods' own settings (new unit, not in the original game; ee/EEModManager.h): a mod's config.ini
// and the player's values in Mods\<the mod's folder>.ini, beside the mod's folder.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "platform/PlatFile.h"
#include "platform/PlatString.h"

#include "ee/EEModManager.h"

static std::string EEModOptionTrim(const std::string& inText)
{
    size_t theFirst = inText.find_first_not_of(" \t\r\n");
    if (theFirst == std::string::npos)
        return std::string();
    return inText.substr(theFirst, inText.find_last_not_of(" \t\r\n") - theFirst + 1);
}

// A number as the settings show and keep it: no trailing zeros
static std::string EEModOptionNumber(double inValue)
{
    char theText[400];   // (the largest double's 309 digits, its sign, its point and 6 more: a mod's config.ini may give it)
    snprintf(theText, sizeof(theText), "%.6f", inValue);
    std::string theResult = theText;
    theResult.erase(theResult.find_last_not_of('0') + 1);
    if (!theResult.empty() && theResult[theResult.size() - 1] == '.')
        theResult.erase(theResult.size() - 1);
    return theResult == "-0" ? std::string("0") : theResult;
}

// A value made one the setting can take: a slider's in its range and on its step, a toggle's 0 or 1, a choice's one
// of its entries (letter case ignored); anything else gives the setting's default, and that failing its first value
static std::string EEModOptionValue(const EEModOption& inOption, const std::string& inValue, bool inIsDefault)
{
    std::string theValue = EEModOptionTrim(inValue);
    switch (inOption.mType) {
    case EEModOption::kSlider: {
        char* theEnd = NULL;
        double theNumber = strtod(theValue.c_str(), &theEnd);
        if (theValue.empty() || *theEnd != 0)
            return inIsDefault ? EEModOptionNumber(inOption.mMin) : EEModOptionValue(inOption, inOption.mDefault, true);
        if (theNumber < inOption.mMin)
            theNumber = inOption.mMin;
        if (theNumber > inOption.mMax)
            theNumber = inOption.mMax;
        if (inOption.mStep > 0.0)
            theNumber = inOption.mMin + floor((theNumber - inOption.mMin) / inOption.mStep + 0.5) * inOption.mStep;
        if (theNumber > inOption.mMax)
            theNumber = inOption.mMax;
        return EEModOptionNumber(theNumber);
    }
    case EEModOption::kToggle:
        if (theValue == "0" || theValue == "1")
            return theValue;
        return inIsDefault ? std::string("0") : EEModOptionValue(inOption, inOption.mDefault, true);
    case EEModOption::kChoice:
        for (size_t i = 0; i < inOption.mChoices.size(); i++) {
            if (PlatStrICmp(inOption.mChoices[i].c_str(), theValue.c_str()) == 0)
                return inOption.mChoices[i];
        }
        if (!inIsDefault)
            return EEModOptionValue(inOption, inOption.mDefault, true);
        return inOption.mChoices.empty() ? std::string() : inOption.mChoices[0];
    default:
        return std::string();
    }
}

const EEModOption* EEMod::FindOption(const std::string& inKey) const
{
    for (size_t i = 0; i < this->mOptions.size(); i++) {
        if (PlatStrICmp(this->mOptions[i].mKey.c_str(), inKey.c_str()) == 0)
            return &this->mOptions[i];
    }
    return NULL;
}

// Reads a mod's config.ini (no file: no settings) and the player's values of its settings
void EEModManager::ReadOptions(EEMod& ioMod)
{
    ioMod.mOptions.clear();
    EEModIniFile theConfig;
    if (!theConfig.Read(ioMod.mDirectory + "config.ini"))
        return;
    EEModIniFile theValues;
    theValues.Read(this->mModsDirectory + ioMod.mFolder + ".ini");
    static const long kDeepestHeader = 3;
    long theHeaderLevel = 0;   // the last header's depth (none yet: the first may be the top's only)
    for (size_t i = 0; i < theConfig.mSections.size(); i++) {
        const char* theKey = theConfig.mSections[i].mName.c_str();
        if (theConfig.mSections[i].mName.size() > kLongestName) {
            ioMod.mProblem = "a setting's key in its config.ini is longer than " + std::to_string(kLongestName) +
                             " characters";
            continue;
        }
        EEModOption theOption;
        theOption.mKey = theKey;
        theOption.mLabel = theConfig.Get(theKey, "Label", theKey);
        theOption.mHelp = theConfig.Get(theKey, "Help", "");
        std::string theType = theConfig.Get(theKey, "Type", "slider");
        if (PlatStrICmp(theType.c_str(), "toggle") == 0)
            theOption.mType = EEModOption::kToggle;
        else if (PlatStrICmp(theType.c_str(), "choice") == 0)
            theOption.mType = EEModOption::kChoice;
        else if (PlatStrICmp(theType.c_str(), "header") == 0)
            theOption.mType = EEModOption::kHeader;
        else
            theOption.mType = EEModOption::kSlider;
        theOption.mMin = atof(theConfig.Get(theKey, "Min", "0").c_str());
        theOption.mMax = atof(theConfig.Get(theKey, "Max", "100").c_str());
        theOption.mStep = atof(theConfig.Get(theKey, "Step", "1").c_str());
        if (theOption.mMax < theOption.mMin)
            theOption.mMax = theOption.mMin;
        theOption.mIsStartup = theConfig.Get(theKey, "Startup", "0") == "1";
        theOption.mIsCosmetic = theConfig.Get(theKey, "Cosmetic", "0") == "1";
        if (theOption.mType == EEModOption::kHeader) {
            // a header's depth: 1..3, and at most one below the header before it (the first is the top's); a depth
            // out of that is taken as the nearest one it may have, and the log says so (the mod runs on)
            long theLevel = atol(theConfig.Get(theKey, "Level", "1").c_str());
            long theDeepest = theHeaderLevel + 1 > kDeepestHeader ? kDeepestHeader : theHeaderLevel + 1;
            theOption.mLevel = theLevel < 1 ? 1 : theLevel > theDeepest ? theDeepest : theLevel;
            if (theOption.mLevel != theLevel)
                this->Log("%s: its setting %s has Level = %s, taken as %ld", ioMod.mFolder.c_str(), theKey,
                          theConfig.Get(theKey, "Level", "1").c_str(), theOption.mLevel);
            theHeaderLevel = theOption.mLevel;
            theOption.mIsOpen = theConfig.Get(theKey, "Open", "1") != "0";
        }
        std::string theChoices = theConfig.Get(theKey, "Choices", "");
        size_t theStart = 0;
        while (theStart <= theChoices.size()) {
            size_t theComma = theChoices.find(',', theStart);
            if (theComma == std::string::npos)
                theComma = theChoices.size();
            std::string theChoice = EEModOptionTrim(theChoices.substr(theStart, theComma - theStart));
            if (!theChoice.empty())
                theOption.mChoices.push_back(theChoice);
            theStart = theComma + 1;
        }
        theOption.mDefault = EEModOptionValue(theOption, theConfig.Get(theKey, "Default", ""), true);
        theOption.mValue = EEModOptionValue(theOption, theValues.Get("Settings", theKey, theOption.mDefault.c_str()), false);
        ioMod.mOptions.push_back(theOption);
    }
}

void EEModManager::SetOption(unsigned long inIndex, unsigned long inOption, const std::string& inValue)
{
    if (inIndex >= this->mMods.size() || inOption >= this->mMods[inIndex].mOptions.size())
        return;
    EEModOption& theOption = this->mMods[inIndex].mOptions[inOption];
    theOption.mValue = EEModOptionValue(theOption, inValue, false);
}

void EEModManager::ResetOptions(unsigned long inIndex)
{
    if (inIndex >= this->mMods.size())
        return;
    for (size_t i = 0; i < this->mMods[inIndex].mOptions.size(); i++)
        this->mMods[inIndex].mOptions[i].mValue = this->mMods[inIndex].mOptions[i].mDefault;
}

bool EEModManager::ApplyLiveOptions()
{
    bool theChanged = false;
    for (size_t i = 0; i < this->mActive.size(); i++) {
        for (size_t k = 0; k < this->mMods.size(); k++) {
            if (this->mMods[k].mFolder != this->mActive[i].mFolder ||
                this->mMods[k].mOptions.size() != this->mActive[i].mOptions.size())
                continue;
            for (size_t n = 0; n < this->mActive[i].mOptions.size(); n++) {
                EEModOption& theRunning = this->mActive[i].mOptions[n];
                // (while the game plays the host's value, the player's own waits for the game to be over)
                // (a cosmetic setting is always the player's own)
                bool isHosts = this->mHasHostSettings && this->mActive[i].mIsSimulation && !theRunning.mIsCosmetic;
                std::string& theValue = isHosts ? theRunning.mOwnValue : theRunning.mValue;
                if (theRunning.mIsStartup || theValue == this->mMods[k].mOptions[n].mValue)
                    continue;
                theValue = this->mMods[k].mOptions[n].mValue;
                theChanged = true;
                this->Log("%s: %s is now %s%s", this->mActive[i].mFolder.c_str(), theRunning.mKey.c_str(),
                          theValue.c_str(), &theValue == &theRunning.mValue ? "" : " (once the host's game is over)");
            }
        }
    }
    return theChanged;
}

std::string EEModManager::GetSetting(const std::string& inModID, const std::string& inKey) const
{
    const EEMod* theMod = this->FindActive(inModID);
    const EEModOption* theOption = theMod != NULL ? theMod->FindOption(inKey) : NULL;
    return theOption != NULL ? theOption->mValue : std::string();
}

std::vector<EEModManager::HostSetting> EEModManager::GetHostSettings() const
{
    std::vector<HostSetting> theSettings;
    for (size_t i = 0; i < this->mActive.size(); i++) {
        if (!this->mActive[i].mIsSimulation)
            continue;
        for (size_t k = 0; k < this->mActive[i].mOptions.size(); k++) {
            const EEModOption& theOption = this->mActive[i].mOptions[k];
            if (theOption.mIsStartup || theOption.mIsCosmetic || theOption.mType == EEModOption::kHeader)
                continue;
            HostSetting theSetting;
            theSetting.mModID = this->mActive[i].mID;
            theSetting.mKey = theOption.mKey;
            theSetting.mValue = theOption.mValue;
            theSettings.push_back(theSetting);
        }
    }
    return theSettings;
}

unsigned long EEModManager::SetHostSettings(const std::vector<HostSetting>& inSettings)
{
    if (!this->mHasHostSettings) {
        for (size_t i = 0; i < this->mActive.size(); i++) {
            for (size_t k = 0; this->mActive[i].mIsSimulation && k < this->mActive[i].mOptions.size(); k++)
                this->mActive[i].mOptions[k].mOwnValue = this->mActive[i].mOptions[k].mValue;
        }
        this->mHasHostSettings = true;
    }
    unsigned long theCount = 0;
    for (size_t n = 0; n < inSettings.size(); n++) {
        EEMod* theMod = NULL;
        for (size_t i = 0; i < this->mActive.size() && theMod == NULL; i++) {
            if (this->mActive[i].mIsSimulation && PlatStrICmp(this->mActive[i].mID.c_str(), inSettings[n].mModID.c_str()) == 0)
                theMod = &this->mActive[i];
        }
        EEModOption* theOption = NULL;
        for (size_t k = 0; theMod != NULL && k < theMod->mOptions.size() && theOption == NULL; k++) {
            if (PlatStrICmp(theMod->mOptions[k].mKey.c_str(), inSettings[n].mKey.c_str()) == 0)
                theOption = &theMod->mOptions[k];
        }
        if (theOption == NULL || theOption->mIsStartup || theOption->mIsCosmetic ||
            theOption->mType == EEModOption::kHeader) {
            this->Log("the host's %s of %s is not a setting this game can take: left out", inSettings[n].mKey.c_str(),
                      inSettings[n].mModID.c_str());
            continue;
        }
        theOption->mValue = EEModOptionValue(*theOption, inSettings[n].mValue, false);
        theCount++;
    }
    this->Log("the host's settings for this game: %lu value(s) taken (your own are kept)", theCount);
    return theCount;
}

void EEModManager::EndHostSettings()
{
    if (!this->mHasHostSettings)
        return;
    for (size_t i = 0; i < this->mActive.size(); i++) {
        for (size_t k = 0; this->mActive[i].mIsSimulation && k < this->mActive[i].mOptions.size(); k++) {
            // (a cosmetic setting kept the player's own value, changes included)
            if (!this->mActive[i].mOptions[k].mIsCosmetic)
                this->mActive[i].mOptions[k].mValue = this->mActive[i].mOptions[k].mOwnValue;
        }
    }
    this->mHasHostSettings = false;
    this->Log("the host's settings dropped: your own apply again");
}

static const char* const kSettingsSection = "Settings";

// The head of a mod's own file
static std::string EEModStoreHead(const EEMod& inMod)
{
    return inMod.mName + ": this player's settings and what the mod keeps for this player (the game writes this file)";
}

bool EEModManager::SaveOptions() const
{
    bool theOK = true;
    for (size_t i = 0; i < this->mMods.size(); i++) {
        const EEMod& theMod = this->mMods[i];
        if (theMod.mOptions.empty())
            continue;
        // (the file's other sections are the mod's own: they stay as they are)
        std::string thePath = this->mModsDirectory + theMod.mFolder + ".ini";
        EEModIniFile theFile;
        theFile.Read(thePath);
        for (size_t k = 0; k < theMod.mOptions.size(); k++) {
            if (theMod.mOptions[k].mType != EEModOption::kHeader)
                theFile.Set(kSettingsSection, theMod.mOptions[k].mKey.c_str(), theMod.mOptions[k].mValue);
        }
        theOK = theFile.Write(thePath, EEModStoreHead(theMod).c_str()) && theOK;
    }
    return theOK;
}

std::string EEModManager::GetStored(const EEMod& inMod, const std::string& inSection, const std::string& inName) const
{
    EEModIniFile theFile;
    theFile.Read(this->mModsDirectory + inMod.mFolder + ".ini");
    return theFile.Get(inSection.c_str(), inName.c_str());
}

bool EEModManager::SetStored(const EEMod& inMod, const std::string& inSection, const std::string& inName,
                             const std::string& inValue) const
{
    if (PlatStrICmp(inSection.c_str(), kSettingsSection) == 0)
        return false;
    std::string thePath = this->mModsDirectory + inMod.mFolder + ".ini";
    EEModIniFile theFile;
    theFile.Read(thePath);
    theFile.Set(inSection.c_str(), inName.c_str(), inValue);
    return theFile.Write(thePath, EEModStoreHead(inMod).c_str());
}
