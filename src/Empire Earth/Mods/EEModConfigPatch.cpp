// EEModManager: the mods' lines for the game's config files (new unit, not in the original game; ee/EEModManager.h).
//
// A running mod's Config\ folder holds files named like a config file the game reads (WONLobby.cfg,
// zzWONVersion.cfg ...), each with only the lines the mod changes, "Key: value". A line replaces the game's file's
// top-level line with the same key (letter case ignored), or is added at the end when the file has none. The mods
// apply in load order, so a later mod's line wins. The merged text is what the game reads; the file itself is never
// written.
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "platform/PlatFile.h"
#include "platform/PlatString.h"

#include "ee/EEModManager.h"

#include "EEModDatabase.h"

// "Key: value" -> the key, lower case; empty for a line that is not one (a comment, a blank line, a group's brace)
static std::string EEModConfigKey(const std::string& inLine)
{
    size_t theFirst = inLine.find_first_not_of(" \t");
    if (theFirst == std::string::npos || inLine.compare(theFirst, 2, "//") == 0)
        return std::string();
    size_t theColon = inLine.find(':', theFirst);
    if (theColon == std::string::npos)
        return std::string();
    std::string theKey = inLine.substr(theFirst, theColon - theFirst);
    theKey.erase(theKey.find_last_not_of(" \t") + 1);
    for (size_t i = 0; i < theKey.size(); i++) {
        if (theKey[i] >= 'A' && theKey[i] <= 'Z')
            theKey[i] += 'a' - 'A';
        else if (theKey[i] == ' ' || theKey[i] == '\t' || theKey[i] == '{' || theKey[i] == '}')
            return std::string();
    }
    return theKey;
}

static void EEModConfigLines(const std::string& inText, std::vector<std::string>& outLines)
{
    outLines.clear();
    size_t theStart = 0;
    while (theStart < inText.size()) {
        size_t theEnd = inText.find('\n', theStart);
        if (theEnd == std::string::npos)
            theEnd = inText.size();
        std::string theLine = inText.substr(theStart, theEnd - theStart);
        if (!theLine.empty() && theLine[theLine.size() - 1] == '\r')
            theLine.erase(theLine.size() - 1);
        outLines.push_back(theLine);
        theStart = theEnd + 1;
    }
}

bool EEModManager::PatchConfigText(const std::string& inFileName, std::string& ioText)
{
    size_t theSlash = inFileName.find_last_of("\\/");
    std::string theName = theSlash == std::string::npos ? inFileName : inFileName.substr(theSlash + 1);
    bool theChanged = false;
    std::vector<std::string> theLines;
    // (each running mod's own folder, then the folders its script chose on top of it: a later one wins. A mod whose
    // script failed, or the script of a mod it requires, is gone here as a mod left out is: ee/EEModNative.h)
    std::vector<std::pair<std::string, std::string> > theRoots;
    for (size_t i = 0; i < this->mActive.size(); i++) {
        if (!gModDatabase.GetFailure(this->mActive[i].mID).empty())
            continue;
        std::vector<std::string> theModRoots = this->mActive[i].GetRoots();
        for (size_t k = 0; k < theModRoots.size(); k++)
            theRoots.push_back(std::make_pair(this->mActive[i].mFolder, theModRoots[k]));
    }
    for (size_t i = 0; i < theRoots.size(); i++) {
        FILE* theFile = PlatFOpen((theRoots[i].second + "Config\\" + theName).c_str(), "rb");
        if (theFile == NULL)
            continue;
        std::string thePatch;
        char theChunk[4096];
        size_t theRead;
        while ((theRead = fread(theChunk, 1, sizeof(theChunk), theFile)) > 0)
            thePatch.append(theChunk, theRead);
        fclose(theFile);
        if (!theChanged)
            EEModConfigLines(ioText, theLines);
        std::vector<std::string> thePatchLines;
        EEModConfigLines(thePatch, thePatchLines);
        unsigned long theCount = 0;
        for (size_t k = 0; k < thePatchLines.size(); k++) {
            std::string theKey = EEModConfigKey(thePatchLines[k]);
            if (theKey.empty())
                continue;
            bool theFound = false;
            for (size_t n = 0; n < theLines.size() && !theFound; n++) {
                if (EEModConfigKey(theLines[n]) == theKey) {
                    theLines[n] = thePatchLines[k];
                    theFound = true;
                }
            }
            if (!theFound)
                theLines.push_back(thePatchLines[k]);
            theCount++;
        }
        if (theCount != 0) {
            theChanged = true;
            this->Log("%s: %lu line(s) of %s are the mod's", theRoots[i].first.c_str(), theCount, theName.c_str());
        }
    }
    if (!theChanged)
        return false;
    ioText.clear();
    for (size_t i = 0; i < theLines.size(); i++)
        ioText += theLines[i] + "\n";
    return true;
}

std::string EEModManager::FindConfigFile(const std::string& inFileName)
{
    return this->FindFile("Config\\" + inFileName);
}

std::string EEModManager::FindStandIn(const std::string& inPath, const std::string& inGameFolder)
{
    // (the place in the game's layout: below the longest running mod root inPath begins with, else below the game's
    // folder; a mod's roots are below the game's folder too, so they are tried first)
    std::string thePlace;
    size_t theLongest = 0;
    for (size_t i = 0; i < this->mActive.size(); i++) {
        std::vector<std::string> theRoots = this->mActive[i].GetRoots();
        for (size_t k = 0; k < theRoots.size(); k++) {
            if (theRoots[k].size() > theLongest && inPath.compare(0, theRoots[k].size(), theRoots[k]) == 0) {
                theLongest = theRoots[k].size();
                thePlace = inPath.substr(theLongest);
            }
        }
    }
    if (theLongest == 0) {
        if (inGameFolder.empty() || inPath.compare(0, inGameFolder.size(), inGameFolder) != 0)
            return inPath;
        thePlace = inPath.substr(inGameFolder.size());
    }
    std::string theModFile = this->FindFile(thePlace);
    return theModFile.empty() ? inGameFolder + thePlace : theModFile;
}

std::string EEModManager::FindFile(const std::string& inPath)
{
    for (size_t i = this->mActive.size(); i > 0; i--) {
        if (!gModDatabase.GetFailure(this->mActive[i - 1].mID).empty())
            continue;   // (gone here as a mod left out is: ee/EEModNative.h)
        std::vector<std::string> theRoots = this->mActive[i - 1].GetRoots();
        for (size_t k = theRoots.size(); k > 0; k--) {
            std::string thePath = theRoots[k - 1] + inPath;
            if (PlatPathGetAttributes(thePath.c_str()) != PLAT_ATTR_INVALID)
                return thePath;
        }
    }
    return std::string();
}
