// EEModSound: what a mod reads of the game's sounds (new unit, not in the original game; ee/EEModSound.h).
#include <windows.h>

#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/SESoundManager.h"

#include "ee/EEGameSound.h"
#include "ee/EEModSound.h"

bool EEModReadSoundStatistics(std::vector<EEModSoundSample>& outSamples, unsigned long& outChannels,
                              unsigned long& outInUse)
{
    outSamples.clear();
    if (gSoundManager == NULL)
        return false;
    std::vector<SESoundStatistics> theCounts;
    gSoundManager->GetStatistics(theCounts, outChannels, outInUse);
    for (size_t i = 0; i < theCounts.size(); i++) {
        if (theCounts[i].mAsked == 0)
            continue;
        EEModSoundSample theSample;
        theSample.mSampleID = (unsigned long)i;
        theSample.mAsked = theCounts[i].mAsked;
        theSample.mPlayed = theCounts[i].mPlayed;
        theSample.mReplaced = theCounts[i].mReplaced;
        theSample.mPaused = theCounts[i].mPaused;
        theSample.mDropped = theCounts[i].mDropped;
        outSamples.push_back(theSample);
    }
    return true;
}
