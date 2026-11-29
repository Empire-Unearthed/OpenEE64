// Art of Conquest's functions of Empire Earth/Empire Earth/EEAmbientSoundManager.cpp (tools/game_switch.py): the
// ambient sounds without the base game's dawn and dusk animal call
#include <windows.h>
#include <mbstring.h>
#include <algorithm>
#include <string>
#include <list>
#include <map>
#include <vector>
#include <stdlib.h>
#include "lle/LowLevelEngine.h"
#include "lle/GEColor.h"
#include "lle/GESurface.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GETextureManager.h"
#include "lle/GETexture.h"
#include "GEWindow.h"
#include "lle/GEScreen.h"
#include "lle/GEViewport.h"
#include "lle/GEVertexArray.h"
#include "lle/GERasterizer.h"
#include "lle/GERhombus.h"
#include "lle/GEBitmap.h"
#include "lle/FSFileSpec.h"
#include "lle/FSArchive.h"
#include "lle/FSPath.h"
#include "lle/TMPoll.h"
#include "lle/TSCriticalSection.h"
#include "lle/TSScheduler.h"
#include "lle/SESample.h"
#include "lle/SESMInstanceNode.h"
#include "lle/SESoundManager.h"
#include "lle/Input System.h"
#include "lle/ISKeyboard.h"
#include "lle/ISMouse.h"
#include "lle/UIControl.h"
#include "lle/UIEvent.h"
#include "lle/UIEntityGroup.h"
#include "lle/UIBackground.h"
#include "lle/UIFontTable.h"
#include "lle/UIHotKey.h"
#include "lle/UIIMECandidate.h"
#include "lle/UIForm.h"
#include "lle/UIManager.h"
#include "lle/UIButton.h"
#include "lle/UIBlinkingButton.h"
#include "lle/NEMessage.h"
#include "lle/NESynchronousCommunications.h"
#include "lle/NESynchronousServer.h"
#include "lle/NESynchronousClient.h"
#include "lle/GEFont.h"
#include "lle/GEText.h"
#include "lle/UIFormManager.h"
#include "lle/UResourceFile.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GETransformation.h"
#include "lle/GETerrainMesh.h"
#include "lle/GE3DLine.h"
#include "lle/GEPhysicalModel.h"
#include "lle/SESoundManager.h"
#include "ee/EEGlobalConstants.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEMap.h"
#include "ee/EEMedia.h"
#include "ee/EESoundObject.h"
#include "ee/EEGameSound.h"
#include "ee/EEAmbientSound.h"
#include "ee/EEAmbientSoundManager.h"
static const float kAmbientTerrainPitchLow1 = 0.825f;
static const float kAmbientTerrainPitchHigh1 = 1.11f;
static const float kAmbientTerrainPitchLow2 = 0.805f;
static const float kAmbientTerrainPitchHigh2 = 1.096f;
static const float kAmbientTerrainPitchLow3 = 0.865f;
static const float kAmbientTerrainPitchHigh3 = 1.066f;
static const float kAmbientAnimalPitchHigh = 1.065f;
static const float kAmbientCricketPitchLow = 0.795f;
static const float kAmbientCricketPitchHigh = 1.125f;

// FUNCTION: EXE 0x52580b
// Plays the dawn/dusk animal calls and the citizen chatter (more than 3 citizens visible) when due; these play when
// the random draw is above the sound's probability, unlike the other ambient sounds
// port: thePitch is a double: the original keeps it on the x87 stack, unrounded
void EEAmbientSoundManager::UpdateAnimals(float inTimeOfDay, long inTime)
{
    float theRatio;
    if (gWorld.mMap->mTerrainMesh.GetNumVisibleTiles() != 0)
        theRatio = (float)this->mAnalyzer.mNumTrees / (float)gWorld.mMap->mTerrainMesh.GetNumVisibleTiles();
    else
        theRatio = 0.0f;
    if (this->mState == 4 || this->mState == 2) {
        if (this->mSounds[10].mNextTime <= inTime) {
            float theRandom = this->Random();
            // play with chance p, as every other ambient sound (the test was reversed: chance 1 - p)
            if (theRandom <= this->mSounds[10].mProbability) {
                float theVolume;
                float thePan;
                if (theRatio >= 0.11f) {
                    theVolume = this->mSounds[10].mMaximumVolume * this->RandomRange(1.0f, 1.3f);
                    thePan = 0.0f;
                } else {
                    theVolume = this->mSounds[10].mMaximumVolume * this->RandomRange(0.25f, 0.65f);
                    thePan = this->RandomRange(-1.0f, 1.0f);
                }
                EEAmbientSound* theSound = &this->mSounds[10];
                double thePitch = this->RandomRange(0.9f, kAmbientAnimalPitchHigh);
                gSoundManager->Play(theSound->mSound->GetSampleID(), theVolume, thePan, thePitch, false, NULL);
                this->mSounds[10].mNextTime = this->mSounds[10].mInterval + inTime;
            }
        }
    }
    if (this->mState == 4 || this->mState == 2) {
        if (this->mSounds[14].mNextTime <= inTime) {
            float theRandom = this->Random();
            // play with chance p, as every other ambient sound (the test was reversed: chance 1 - p)
            if (theRandom <= this->mSounds[14].mProbability) {
                float thePan = this->RandomRange(-1.0f, 1.0f);
                gSoundManager->Play(this->mSounds[14].mSound->GetSampleID(),
                                    this->mSounds[14].mMaximumVolume, thePan,
                                    this->RandomRange(kAmbientCricketPitchLow, kAmbientCricketPitchHigh), false, NULL);
                this->mSounds[14].mNextTime = this->mSounds[14].mInterval + inTime;
            }
        }
    }
    if (!(this->mAnalyzer.mNumCitizens > 3))
        return;
    if (!(this->mSounds[18].mNextTime <= inTime))
        return;
    if (this->mSounds[18].mInterval + 12000 < inTime - this->mSounds[18].mNextTime) {
        this->mSounds[18].mNextTime = this->RandomInteger(100, this->mSounds[18].mInterval) + inTime;
    } else {
        float theRandom = this->Random();
        // play with chance p, as every other ambient sound (the test was reversed: chance 1 - p)
        if (theRandom <= this->mSounds[18].mProbability) {
            float thePan = this->RandomRange(-1.0f, 1.0f);
            gSoundManager->Play(this->mSounds[18].mSound->GetSampleID(),
                                this->mSounds[18].mMaximumVolume, thePan,
                                this->RandomRange(0.6f, 1.2f), false, NULL);
            this->mSounds[18].mNextTime = this->mSounds[18].mInterval + inTime;
        }
    }
}

// FUNCTION: EXE 0x525fcc
// Sets the terrain ambience from the visible units and tiles: crowd and battle noise, farm/goat/eagle calls, air
// raid sirens, wind over water, space sounds, forest sounds and the quiet background
// port: theWater, theSpace are doubles: the original keeps them on the x87 stack, unrounded
void EEAmbientSoundManager::UpdateTerrain(float inTimeOfDay, long inTime)
{
    double theWater = gWorld.mMap->mTerrainMesh.GetVisibleWaterTilePercentage();
    double theSpace = gWorld.mMap->mTerrainMesh.GetVisibleSpaceTilePercentage();
    float theRatio;
    float theBase;
    if (gWorld.mMap->mTerrainMesh.GetNumVisibleTiles() != 0)
        theRatio = (float)this->mAnalyzer.mNumTrees / (float)gWorld.mMap->mTerrainMesh.GetNumVisibleTiles();
    else
        theRatio = 0.0f;
    if (this->mAnalyzer.mNumCitizens >= 4) {
        theBase = this->mSounds[1].mStartVolume;
        this->mSounds[1].SetTargetVolume((float)this->mAnalyzer.mNumCitizens * 0.02f + theBase);
    } else {
        if (this->mSounds[1].mInstance != NULL)
            this->mSounds[1].SetTargetVolume(0.0f);
    }
    if (this->mAnalyzer.mNumAttackers >= 5) {
        this->mSounds[1].SetTargetVolume(0.0f);
        theBase = this->mSounds[2].mStartVolume;
        this->mSounds[2].SetTargetVolume((float)this->mAnalyzer.mNumAttackers * 0.02f + theBase);
    } else {
        if (this->mSounds[2].mInstance != NULL)
            this->mSounds[2].SetTargetVolume(0.0f);
    }
    if (this->mAnalyzer.mNumFarms != 0 && (this->mState == 3 || this->mState == 1)) {
        if (this->mSounds[11].mNextTime <= inTime) {
            float theRandom = this->Random();
            if (theRandom <= this->mSounds[11].mProbability) {
                this->mSounds[11].mNextTime = this->mSounds[11].mInterval + inTime;
                float theVolume = this->mSounds[11].mMaximumVolume;
                EEAmbientSound* theSound = &this->mSounds[11];
                float thePitch = this->RandomRange(kAmbientTerrainPitchLow3, kAmbientTerrainPitchHigh3);
                float thePan = this->RandomRange(-1.0f, 1.0f);
                gSoundManager->Play(theSound->mSound->GetSampleID(), this->Random() * theVolume, thePan, thePitch, false, NULL);
            }
        }
    }
    if (this->mAnalyzer.mNumGoats != 0 && (this->mState == 3 || this->mState == 1)) {
        if (this->mSounds[19].mNextTime <= inTime) {
            float theRandom = this->Random();
            if (theRandom <= this->mSounds[19].mProbability) {
                this->mSounds[19].mNextTime = this->mSounds[19].mInterval + inTime;
                float theVolume = this->mSounds[19].mMaximumVolume;
                EEAmbientSound* theSound = &this->mSounds[19];
                float thePitch = this->RandomRange(kAmbientTerrainPitchLow2, kAmbientTerrainPitchHigh2);
                float thePan = this->RandomRange(-1.0f, 1.0f);
                gSoundManager->Play(theSound->mSound->GetSampleID(), this->Random() * theVolume, thePan, thePitch, false, NULL);
            }
        }
    }
    if (this->mAnalyzer.mNumEagles != 0 && (this->mState == 3 || this->mState == 1)) {
        if (this->mSounds[15].mNextTime <= inTime) {
            float theRandom = this->Random();
            if (theRandom <= this->mSounds[15].mProbability) {
                this->mSounds[15].mNextTime = this->mSounds[15].mInterval + inTime;
                float theVolume = this->mSounds[15].mMaximumVolume;
                EEAmbientSound* theSound = &this->mSounds[15];
                float thePitch = this->RandomRange(kAmbientTerrainPitchLow1, kAmbientTerrainPitchHigh1);
                float thePan = this->RandomRange(-1.0f, 1.0f);
                gSoundManager->Play(theSound->mSound->GetSampleID(), this->Random() * theVolume, thePan, thePitch, false, NULL);
            }
        }
    }
    if (this->mAnalyzer.mNumAirRaiders == 0) {
        if (this->mSounds[8].mTargetVolume != 0.0f)
            this->mSounds[8].SetTargetVolume(0.0f);
    } else {
        this->mSounds[8].SetTargetVolume(this->mSounds[8].mMaximumVolume);
    }
    bool theWindy = theWater > 0.7f || (theWater > 0.2f && theWater > theRatio * 1.5f);
    if (theWindy) {
        this->mSounds[3].SetTargetVolume(this->mSounds[3].mMaximumVolume);
    } else {
        if (this->mSounds[3].mInstance != NULL)
            this->mSounds[3].SetTargetVolume(0.0f);
    }
    bool theSpaceSounds = theSpace > 0.7f || (theSpace > 0.2f && theSpace > theRatio * 1.5f);
    if (theSpaceSounds) {
        if (this->mSounds[26].mTargetVolume == 0.0f && this->mSounds[27].mTargetVolume == 0.0f) {
            float theRandom = this->Random();
            if (theRandom <= this->mSounds[26].mProbability)
                this->mSounds[26].SetTargetVolume(this->mSounds[26].mMaximumVolume);
            else
                this->mSounds[27].SetTargetVolume(this->mSounds[27].mMaximumVolume);
        }
        for (long i = 23; i <= 25; i++) {
            if (!(this->mSounds[i].mNextTime <= inTime))
                continue;
            float theRandom = this->Random();
            if (theRandom <= this->mSounds[i].mProbability) {
                this->mSounds[i].mNextTime = this->mSounds[i].mInterval + inTime;
                float theVolume = this->mSounds[i].mMaximumVolume;
                EEAmbientSound* theSound = &this->mSounds[i];
                float thePitch = this->RandomRange(kAmbientTerrainPitchLow1, kAmbientTerrainPitchHigh1);
                float thePan = this->RandomRange(-1.0f, 1.0f);
                gSoundManager->Play(theSound->mSound->GetSampleID(), this->Random() * theVolume, thePan, thePitch, false, NULL);
            }
        }
    } else {
        if (this->mState == 3 || this->mState == 1) {
            if (this->mSounds[12].mNextTime <= inTime) {
                float theRandom = this->Random();
                // play with chance p, as every other ambient sound (the test was reversed: chance 1 - p)
                if (theRandom <= this->mSounds[12].mProbability) {
                    float theVolume = this->mSounds[12].mMaximumVolume;
                    EEAmbientSound* theSound = &this->mSounds[12];
                    float thePitch = this->RandomRange(0.8f, kAmbientAnimalPitchHigh);
                    float thePan = this->RandomRange(-1.0f, 1.0f);
                    gSoundManager->Play(theSound->mSound->GetSampleID(), this->Random() * theVolume, thePan, thePitch, false, NULL);
                    this->mSounds[12].mNextTime = this->mSounds[12].mInterval + inTime;
                }
            }
        }
    }
    bool theQuiet = this->UpdateWater(inTimeOfDay, inTime, false, theRatio) || theWindy || theSpaceSounds || this->mState == 4 ||
                    this->mState == 2;
    this->mSounds[13].SetTargetVolume(theQuiet ? 0.0f : this->mSounds[13].mMaximumVolume);
}
