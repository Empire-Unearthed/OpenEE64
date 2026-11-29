// Art of Conquest's functions of Empire Earth/Calamities/EECalamityManager.cpp (tools/game_switch.py):
// the manager creates the calamity classes only Art of Conquest has and tells whether a kind of calamity is active.
#include <windows.h>
#include <stdio.h>

#include "lle/LowLevelEngine.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/FSRestorable.h"
#include "lle/FSFileSpec.h"
#include "lle/USingleton.h"

#include "ee/EEEffectManager.h"
#include "ee/EECalamity.h"
#include "ee/EECalamityClass.h"
#include "ee/EECalamityManager.h"
#include "ee/EEGlobalCalamityClass.h"
#include "ee/EELocationCalamityClass.h"
#include "ee/EEUnitCalamityClass.h"
#include "ee/EECCAreaEffect.h"
#include "ee/EECCAEExtraDamage.h"
#include "ee/EECCAEMindControl.h"
#include "ee/EECCCloaking.h"
#include "ee/EECCConscription.h"
#include "ee/EECCDropObject.h"
#include "ee/EECCEarthquake.h"
#include "ee/EECCFire.h"
#include "ee/EECCHurricane.h"
#include "ee/EECCLeprosy.h"
#include "ee/EECCLineOfSight.h"
#include "ee/EECCLogicBomb.h"
#include "ee/EECCMeteorStorm.h"
#include "ee/EECCMorale.h"
#include "ee/EECCPlague.h"
#include "ee/EECCSpecialAttack.h"
#include "ee/EECCSpecialLocation.h"
#include "ee/EECCTeleport.h"
#include "ee/EECCTimeWarp.h"
#include "ee/EECCVolcano.h"
#include "ee/EEMap.h"
#include "ee/EEPlayer.h"
#include "ee/EEAreaEffect.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"

// FUNCTION: EXE 0x4ae070
// Reads the calamity class records from the file and creates and initializes the class each one names (NULL for
// unknown kinds); returns the record-count read result
long EECalamityManager::LoadCalamityClasses(FSFileSpec* inFile)
{
    unsigned long theNumRecords = 0;
    long theResult = 0;
    inFile->Open(kFileAccessRead);
    theResult = inFile->Read(theNumRecords);
    if (theResult == 0) {
        this->mCalamityClasses.resize(theNumRecords, 0);
        for (unsigned long i = 0; i < theNumRecords; i++) {
            unsigned long theRead;
            EECalamityData theData;
            theResult = inFile->Read(reinterpret_cast<unsigned char*>(&theData), sizeof(EECalamityData), theRead);
            EECalamityClass* theCalamity = NULL;
            if (theData.mID >= 0) {
                switch (theData.mClassEnum) {
                case 1:
                     break;

                case 2:
                     break;

                case kCalamityEarthquake:
                    theCalamity = new EECCEarthquake;
                    ESVERIFY_AT(theCalamity, 128);
                    break;

                case kCalamityHurricane:
                    theCalamity = new EECCHurricane;
                    ESVERIFY_AT(theCalamity, 133);
                    break;

                case 5:
                    break;

                case 6:
                    break;

                case kCalamityPlague:
                    theCalamity = new EECCPlague;
                    ESVERIFY_AT(theCalamity, 144);
                    break;

                case kCalamityLeprosy:
                    theCalamity = new EECCLeprosy;
                    ESVERIFY_AT(theCalamity, 149);
                    break;

                case kCalamityVolcano:
                    theCalamity = new EECCVolcano;
                    ESVERIFY_AT(theCalamity, 154);
                    break;

                case kCalamityFire:
                    theCalamity = new EECCFire;
                    ESVERIFY_AT(theCalamity, 159);
                    break;

                case 11:
                    break;

                case 12:
                    break;

                case kCalamityMorale:
                    theCalamity = new EECCMorale;
                    ESVERIFY_AT(theCalamity, 170);
                    break;

                case kCalamityTimeWarp:
                    theCalamity = new EECCTimeWarp;
                    ESVERIFY_AT(theCalamity, 175);
                    break;

                case kCalamityTeleport:
                    theCalamity = new EECCTeleport;
                    ESVERIFY_AT(theCalamity, 180);
                    break;

                case kCalamityAreaEffect:
                    theCalamity = new EECCAreaEffect;
                    ESVERIFY_AT(theCalamity, 185);
                    break;

                case kCalamityAEExtraDamage:
                    theCalamity = new EECCAEExtraDamage;
                    ESVERIFY_AT(theCalamity, 190);
                    break;

                case kCalamitySpecialAttack:
                    theCalamity = new EECCSpecialAttack;
                    ESVERIFY_AT(theCalamity, 195);
                    break;

                case kCalamityAEMindControl:
                    theCalamity = new EECCAEMindControl;
                    ESVERIFY_AT(theCalamity, 200);
                    break;

                case kCalamityConscription:
                    theCalamity = new EECCConscription;
                    ESVERIFY_AT(theCalamity, 205);
                    break;

                case kCalamityLogicBomb:
                    theCalamity = new EECCLogicBomb;
                    ESVERIFY_AT(theCalamity, 210);
                    break;

                case kCalamityDropObject:
                    theCalamity = new EECCDropObject;
                    ESVERIFY_AT(theCalamity, 215);
                    break;

                case kCalamityCloaking:
                    theCalamity = new EECCCloaking;
                    ESVERIFY_AT(theCalamity, 220);
                    break;

                case kCalamityMeteorStorm:
                    theCalamity = new EECCMeteorStorm;
                    ESVERIFY_AT(theCalamity, 225);
                    break;

                case kCalamityLineOfSight:
                    theCalamity = new EECCLineOfSight;
                    ESVERIFY_AT(theCalamity, 230);
                    break;

                case kCalamitySpecialLocation:
                    theCalamity = new EECCSpecialLocation;
                    ESVERIFY_AT(theCalamity, 235);
                    break;
                }
                if (theCalamity != NULL)
                    theCalamity->Initialize(&theData);
            }
            this->mCalamityClasses[i] = theCalamity;
        }
    }
    inFile->Close();
    return theResult;
}

// FUNCTION: EXE 0x4ae80e
// Tells whether a calamity of the given kind is active
bool EECalamityManager::IsCalamityActive(long inClassEnum)
{
    for (std::vector<EECalamity*>::iterator theIterator = this->mCalamities.begin(); theIterator != this->mCalamities.end();
         ++theIterator)
        if ((*theIterator)->mClass->mClassEnum == inClassEnum)
            return true;
    return false;
}
