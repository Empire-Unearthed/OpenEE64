// EEDbFindFile: the game's seam for the text db tables (new unit, not in the original game). The database loaders
// look their files up through this instead of FSPath::FindFile. When a table's text form (tools/eedata: the .dat's
// name with .csv or .yaml) is on the path, it is compiled (EEDataText.cpp) into the binary db file and served as an
// FSMemoryFile, so the loaders read the same record stream as from the .dat; otherwise the .dat is found as before.
// The path's own order applies: a loose Data\db\<table>.csv wins over the archive. When both the text and a .dat
// are loose, the text wins.
// The mods' changes to a table go on top of whichever of the two was found (Mods/EEModDatabase.h): EEDbFindBaseFile is
// the table without them.
// The running mods' own tables, the ones the game has no loader for, are looked up as the mods start and read here
// too (ee/EEModTables.h).
#include <windows.h>
#include <set>
#include <string>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "platform/PlatFile.h"
#include "platform/PlatMessage.h"
#include "lle/GEColor.h"
#include "lle/FSFileSpec.h"
#include "lle/FSMemoryFile.h"
#include "lle/FSArchive.h"
#include "lle/FSPath.h"

#include "ee/EEDatabaseTables.h"
#include "ee/EECPBehavior.h"
#include "ee/EETechTreeRecord.h"
#include "ee/EEUnitClassRecord.h"
#include "ee/EEModManager.h"
#include "ee/EEModTables.h"

#include "EEDataText.h"
#include "EEDataTextSpecs.h"
#include "../Mods/EEModDatabase.h"

// The generated specs against the record structs the loaders read (the rest are checked by eedata.py check (c)
// against their sources' static_asserts)
static_assert(sizeof(EEWorldTableEntry) == kEEDTSize_EEWorldTableEntry, "dbworld record layout");
static_assert(sizeof(EECPBehavior) == kEEDTSize_EECPBehavior, "dbcpbehavior record layout");
static_assert(sizeof(EETechTreeRecord) == kEEDTSize_EETechTreeRecord, "dbtechtree record layout");
static_assert(sizeof(EEUnitClassRecord) == kEEDTSize_EEUnitClassRecord, "dbobjects record layout");

// Reads a whole file -> its bytes; false when it cannot be read
static bool EEReadWholeFile(FSFileSpec& inFile, std::string& outData)
{
    if (inFile.Open(kFileAccessRead) != kErrorOK)
        return false;
    unsigned long theLength = 0;
    bool theOK = inFile.GetLength(theLength) == kErrorOK;
    if (theOK) {
        outData.resize(theLength);
        unsigned long theRead = 0;
        theOK = theLength == 0 ||
                (inFile.Read(reinterpret_cast<unsigned char*>(&outData[0]), theLength, theRead) == kErrorOK &&
                 theRead == theLength);
    }
    inFile.Close();
    return theOK;
}

long EEDbFindBaseFile(FSPath* inPath, const UString& inName, FSFileSpec*& outFile)
{
    // "db\dbworld.dat" -> directory "db\", table "dbworld"
    std::string theName = (const char*)inName;
    size_t theSlash = theName.find_last_of("\\/");
    std::string theDirectory = theSlash == std::string::npos ? std::string() : theName.substr(0, theSlash + 1);
    std::string theStem = theName.substr(theDirectory.size());
    if (theStem.size() > 4 && PlatStrICmp(theStem.c_str() + theStem.size() - 4, ".dat") == 0) {
        theStem.resize(theStem.size() - 4);
        const char* theExtension = EEDataText::TextExtension(theStem.c_str());
        FSFileSpec* theText = NULL;
        if (theExtension != NULL &&
            inPath->FindFile(UString((theDirectory + theStem + theExtension).c_str()), theText) == kErrorOK &&
            theText != NULL) {
            std::string theSource;
            bool theRead = EEReadWholeFile(*theText, theSource);
            delete theText;
            std::vector<unsigned char> theData;
            std::string theError;
            if (!theRead)
                theError = theDirectory + theStem + theExtension + ": cannot be read";
            else if (!EEDataText::Compile(theStem.c_str(), theSource.data(), (unsigned long)theSource.size(),
                                          theData, theError))
                theError = theDirectory + theStem + theExtension + ": " + theError;
            if (!theError.empty()) {
                // a broken text table stops the game, with the place of the problem
                PlatMessageShow("Empire Earth: db text table", theError.c_str(), PLAT_MESSAGE_ERROR);
                ESVerify(__FILE__, __LINE__, theError.c_str());
                outFile = NULL;
                return kErrorFailed;
            }
            unsigned char* theBuffer = new unsigned char[theData.size() ? theData.size() : 1];
            if (!theData.empty())
                memcpy(theBuffer, &theData[0], theData.size());
            outFile = new FSMemoryFile(theBuffer, (unsigned long)theData.size(), 1000, true);   // owns theBuffer
            return kErrorOK;
        }
    }
    return inPath->FindFile(inName, outFile);
}

bool EEDbReadBaseFile(FSPath* inPath, const UString& inName, std::vector<unsigned char>& outData)
{
    FSFileSpec* theFile = NULL;
    if (EEDbFindBaseFile(inPath, inName, theFile) != kErrorOK || theFile == NULL)
        return false;
    std::string theBytes;
    bool theRead = EEReadWholeFile(*theFile, theBytes);
    delete theFile;
    outData.assign(theBytes.begin(), theBytes.end());
    return theRead;
}

long EEDbFindFile(FSPath* inPath, const UString& inName, FSFileSpec*& outFile)
{
    // a table the mods changed is served as they leave it (Mods/EEModDatabase.h)
    if (gModDatabase.FindFile(inName, outFile))
        return kErrorOK;
    return EEDbFindBaseFile(inPath, inName, outFile);
}

// The readers of the running mods' own tables, by file name (ee/EEModTables.h)
EEClassRegistryOf<EEModTableReader> gModTableReaders;

// Whether the running mod inMod's own table inName is where EEDbLoadModTables will find it: in one of the mod's own
// Data folders (on the game's path ahead of the game's once the mods have started) or on inPath, the game's path as
// the mods start (EEModLoadNatives, ee/EEModNative.h, where a mod can still be left out)
bool EEDbHasModTable(FSPath* inPath, const EEMod& inMod, const char* inName)
{
    FSPath* theOwn = new FSPath;
    std::vector<std::string> theRoots = inMod.GetRoots();
    for (size_t i = 0; i < theRoots.size(); i++) {
        std::string theData = theRoots[i] + "Data\\";
        if (PlatPathGetAttributes(theData.c_str()) != PLAT_ATTR_INVALID)
            theOwn->AddDirectory(FSFileSpec(UString(theData.c_str())), false);
    }
    bool theFound = theOwn->FindFile(UString(inName)) == kErrorOK || inPath->FindFile(UString(inName)) == kErrorOK;
    theOwn->Dereference();
    return theFound;
}

void EEDbLoadModTables(FSPath* inPath)
{
    // the registrations oldest first (GetFirst: the latest first)
    std::vector<const EEClassRegistry::Entry*> theEntries;
    for (const EEClassRegistry::Entry* theEntry = gModTableReaders.GetFirst(); theEntry != NULL;
         theEntry = theEntry->mNext)
        if (theEntry->mName != NULL)   // (a reader with no file name reads nothing)
            theEntries.insert(theEntries.begin(), theEntry);
    // each file once, where it was first registered, with its latest reader
    std::vector<const EEClassRegistry::Entry*> theReaders;
    for (size_t i = 0; i < theEntries.size(); i++) {
        size_t j = 0;
        while (j < theReaders.size() && PlatStrICmp(theReaders[j]->mName, theEntries[i]->mName) != 0)
            j++;
        if (j < theReaders.size())
            theReaders[j] = theEntries[i];
        else
            theReaders.push_back(theEntries[i]);
    }
    for (size_t i = 0; i < theReaders.size(); i++) {
        std::string theWhat = std::string(theReaders[i]->mName) + ": a running mod's table";
        FSFileSpec* theFile = NULL;
        long theResult = EEDbFindFile(inPath, UString(theReaders[i]->mName), theFile);
        if (theResult != kErrorOK || theFile == NULL) {
            // (a mod whose table is not found is left out as the mods start, EEDbHasModTable: this is the backstop)
            ESVerify(__FILE__, __LINE__, (theWhat + ", not found").c_str());
            delete theFile;
            continue;
        }
        theResult = reinterpret_cast<EEModTableReader>(theReaders[i]->mFunction)(theFile);
        if (theResult != kErrorOK)
            ESVerify(__FILE__, __LINE__, (theWhat + ", not read").c_str());
        delete theFile;
    }
}
