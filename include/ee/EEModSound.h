// EEModSound: what a mod reads of the game's sounds (new unit, not in the original game; Mods/EEModSound.cpp).
//
// The sound manager counts each sample's plays (SESoundManager::GetStatistics, lle/SESoundManager.h): what a mod
// reads to find the sounds a game drops or cuts short. A script's ee.sound.statistics(), from a handler that is not
// the simulation's (the counts are this machine's alone):
//
//     local s = ee.sound.statistics()   -- s.channels, s.in_use, s.samples[id].asked, played, replaced, paused, dropped
//
// A native module calls the manager itself (gSoundManager, ee/EEGameSound.h):
//
//     std::vector<SESoundStatistics> theSamples;   // by sample id
//     unsigned long theChannels;
//     unsigned long theInUse;
//     if (gSoundManager != NULL)
//         gSoundManager->GetStatistics(theSamples, theChannels, theInUse);
//
// This unit is the script's reader: the scripts' unit (Mods/EEModScript.cpp) reaches the game through readers of this
// kind and includes none of the Low-Level Engine's headers, which SESoundStatistics needs.
#ifndef EE_MODSOUND_H
#define EE_MODSOUND_H

#include <vector>

// A sample's plays, as the sound manager counted them since it started (SESoundStatistics, with the sample's id): each
// asked (but a silent one, or one of no sample) is played on a free channel, played in place of another instance at
// the sample's or its category's limit, queued paused (a looping one with no channel) or dropped
struct EEModSoundSample {
    unsigned long mSampleID;
    unsigned long mAsked;
    unsigned long mPlayed;
    unsigned long mReplaced;
    unsigned long mPaused;
    unsigned long mDropped;
};

// The samples asked to play at least once, by id, the sound manager's channels and how many of them hold an instance
// -> false when the game has no sound manager
bool EEModReadSoundStatistics(std::vector<EEModSoundSample>& outSamples, unsigned long& outChannels,
                              unsigned long& outInUse);

#endif
