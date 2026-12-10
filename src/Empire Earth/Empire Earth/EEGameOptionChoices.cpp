// DEVIATION (new): the choices of the game options a mod's tables may change, one list for the game's set-up screen
// and the online lobby (ee/EEGameOptionChoices.h).
#include <windows.h>

#include "lle/LowLevelEngine.h"
#include "lle/UResourceFile.h"

#include "ee/EmpireEarth.h"
#include "ee/EEPlayer.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEGameVariant.h"
#include "ee/EEStartingResources.h"
#include "ee/EERandomMapGenerators.h"
#include "ee/EETechTreeTechID.h"
#include "ee/EEStringIDs.h"
#include "ee/EEGameOptionChoices.h"

// the world values of the unit limit's range (its least and most) and of the most wonders for victory
static const long kWorldUnitLimit = 26;
static const long kWorldMostWonders = 77;
static const long kUnitLimitStep = 50;

// -> whether a game variant row may be chosen
static bool EEIsChoosableVariant(unsigned long inRow)
{
    return inRow < EEGetNumberOfGameVariants() && gGameVariants[inRow] != NULL && gGameVariants[inRow]->mSelectable == true;
}

unsigned long EEGetGameOptionChoiceCount(EEGameOptionChoice inChoice)
{
    switch (inChoice) {
    case kEEChoiceMapType:
        return EERMGetNumberOfGenerators();
    case kEEChoiceResources:
        return EEGetNumberOfResourceLevels();
    case kEEChoiceEpochStart:
        return gEpochChoiceCount + 1;
    case kEEChoiceEpochEnd:
        return gEpochChoiceCount;
    case kEEChoiceUnitLimit: {
        long theLeast = gWorldTable.GetLongValue(kWorldUnitLimit);
        long theMost = gWorldTable.GetLongValue2(kWorldUnitLimit);
        return theMost < theLeast ? 0 : (theMost - theLeast) / kUnitLimitStep + 1;
    }
    case kEEChoiceWonders:
        return gWorldTable.GetLongValue(kWorldMostWonders) + 1;
    case kEEChoiceVariant: {
        unsigned long theCount = 0;
        for (unsigned long i = 0; i < EEGetNumberOfGameVariants(); i++)
            if (EEIsChoosableVariant(i))
                theCount++;
        return theCount;
    }
    }
    return 0;
}

long EEGetGameOptionChoiceValue(EEGameOptionChoice inChoice, unsigned long inEntry)
{
    if (inEntry >= EEGetGameOptionChoiceCount(inChoice))
        return 0;
    switch (inChoice) {
    case kEEChoiceUnitLimit:
        return gWorldTable.GetLongValue(kWorldUnitLimit) + (long)inEntry * kUnitLimitStep;
    case kEEChoiceVariant: {
        unsigned long theCount = 0;
        for (unsigned long i = 0; i < EEGetNumberOfGameVariants(); i++)
            if (EEIsChoosableVariant(i) && theCount++ == inEntry)
                return (long)i;
        return 0;
    }
    default:
        return (long)inEntry;
    }
}

bool EEFindGameOptionChoice(EEGameOptionChoice inChoice, long inValue, unsigned long& outEntry)
{
    unsigned long theCount = EEGetGameOptionChoiceCount(inChoice);
    for (unsigned long i = 0; i < theCount; i++)
        if (EEGetGameOptionChoiceValue(inChoice, i) == inValue) {
            outEntry = i;
            return true;
        }
    return false;
}

void EEGetGameOptionChoiceText(EEGameOptionChoice inChoice, long inValue, UWideString& outText)
{
    outText = "";
    switch (inChoice) {
    case kEEChoiceMapType:
        if (inValue >= 0 && (unsigned long)inValue < EERMGetNumberOfGenerators())
            outText = EERMGetGeneratorDisplayName((unsigned long)inValue);
        break;
    case kEEChoiceResources:
        if (inValue >= 0 && (unsigned long)inValue < EEGetNumberOfResourceLevels())
            gResource->GetString(EEGetResourceLevel(inValue)->GetNameID(), outText);
        break;
    case kEEChoiceEpochStart:
    case kEEChoiceEpochEnd:
        EETechTree::GetEpochName(inValue, outText);
        break;
    case kEEChoiceUnitLimit:
        sprintf(outText, "%ld", inValue);
        break;
    case kEEChoiceWonders:
        if (inValue > 0)
            sprintf(outText, "%ld", inValue);
        else
            gResource->GetString(IDS_LOBBY_OFF, outText);
        break;
    case kEEChoiceVariant:
        if (inValue >= 0 && (unsigned long)inValue < EEGetNumberOfGameVariants() && gGameVariants[inValue] != NULL)
            gResource->GetString(gGameVariants[inValue]->mNameID, outText);
        break;
    }
}
