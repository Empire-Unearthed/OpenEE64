// Art of Conquest's functions of Empire Earth/Empire Earth/EEWorld.cpp (tools/game_switch.py): The world as Art of
// Conquest has it
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <deque>
#include <map>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GEVector.h"
#include "lle/GERectangle.h"
#include "lle/NEMessage.h"
#include "lle/U2DPoint.h"
#include "lle/UIEvent.h"
#include "lle/UResourceFile.h"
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
#include "lle/GEModelManager.h"
#include "lle/FSFileSpec.h"
#include "lle/FSFile.h"
#include "lle/FSMemoryFile.h"
#include "lle/ESChecksum.h"
#include "lle/TSScheduler.h"
#include "lle/GETerrainMesh.h"
#include "lle/U2DRectangle.h"
#include "lle/USingleton.h"
#include "lle/SESoundManager.h"
#include "lle/UIControl.h"
#include "lle/UIEntityGroup.h"
#include "lle/UIBackground.h"
#include "lle/UIFontTable.h"
#include "lle/Input System.h"
#include "lle/ISKeyboard.h"
#include "lle/ISMouse.h"
#include "lle/UIHotKey.h"
#include "lle/UIForm.h"
#include "lle/UIManager.h"
#include "lle/UIFormManager.h"
#include "lle/GELine.h"
#include "lle/FSRestorable.h"
#include "lle/FSPersistent.h"
#include "lle/NESynchronousClient.h"
#include "lle/NESynchronousServer.h"

#include "ee/EmpireEarth.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEMap.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEGhostUnit.h"
#include "ee/EEHumanPlayer.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EETeam.h"
#include "ee/EEVictoryCondition.h"
#include "ee/EEVCWonder.h"
#include "ee/EEGameState.h"
#include "ee/EEGameOptions.h"
#include "ee/EEStatisticsRecord.h"
#include "ee/EEDatabase.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEUnitPicker.h"
#include "ee/EEMiniMap.h"
#include "ee/EEUserInterface.h"
#include "ee/EECommunications.h"
#include "ee/EEClient.h"
#include "ee/EEServer.h"
#include "ee/EEWonNet.h"
#include "ee/EEMedia.h"
#include "ee/EESoundObject.h"
#include "ee/EEPhysics.h"
#include "ee/EEScenarioManager.h"
#include "ee/EEEnvironmentManager.h"
#include "ee/EEEffectManager.h"
#include "ee/EECalamityManager.h"
#include "ee/EEPCalamityHelper.h"
#include "ee/EEPathManager.h"
#include "ee/RTSRegionTable.h"
#include "ee/EEInfluenceTable.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEArtificialIntelligence.h"
#include "ee/EEPPatrolGroup.h"
#include "ee/EECPCivilizationManager.h"
#include "ee/EECPWallManager.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEButtonObject.h"
#include "ee/EEGameSound.h"
#include "ee/RTSGraphics.h"
#include "ee/EEGraphics.h"
#include "ee/EEMusicManager.h"
#include "ee/EEAmbientSoundManager.h"
#include "ee/EECampaignProgress.h"
#include "ee/EECBEditableCivilization.h"
#include "ee/EECivilization.h"
#include "ee/EEGameVariant.h"
#include "ee/EEColorTable.h"
#include "ee/EEStartingResources.h"
#include "ee/EEUIEPostGameSummaryEvents.h"
#include "ee/EERenderLists.h"
#include "ee/EEUIFScenarioEditor.h"
#include "ee/EEUIManager.h"
#include "ee/EEUIEChatLogEvents.h"
#include "ee/EEUIMiniMap.h"
#include "ee/EEAEManager.h"
#include "ee/EEE2DLightGlow.h"
#include "ee/EEStringIDs.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads
void EEUpdateLandContinents();              // 0x23d76c
void EEUpgradeHitPoints(EEUnitClassUpgrade* inUpgrade, long inType, float inFactor, EEPlayer* inPlayer);  // 0x24f0e9
static const float kWorldLoadProgress29 = 0.96666664f;
static const float kWorldLoadProgress28 = 0.93333334f;
static const float kWorldLoadProgress27 = 0.89999998f;
static const float kWorldLoadProgress26 = 0.86666667f;
static const float kWorldLoadProgress25 = 0.83333331f;
static const float kWorldLoadProgress24 = 0.80000001f;
static const float kWorldLoadProgress23 = 0.76666665f;
static const float kWorldLoadProgress22 = 0.73333335f;
static const float kWorldLoadProgress21 = 0.69999999f;
static const float kWorldLoadProgress20 = 0.66666669f;
static const float kWorldLoadProgress19 = 0.63333333f;
static const float kWorldLoadProgress18 = 0.60000002f;
static const float kWorldLoadProgress17 = 0.56666666f;
static const float kWorldLoadProgress16 = 0.53333336f;
void EEReportLoadFailure(const UString& inMessage, bool inArg, ESChecksum* inChecksum);  // 0x148362

extern EE_DATA bool gLocalPlayerOut;                // 0x4e6099 (ee/EEMessage.h)
extern EE_DATA bool gSightUpdatesEnabled;           // 0x4c76ec
extern EE_DATA bool& gAmbientSoundEnabled;           // 0x5308de (the ambient sound switch)
extern EE_DATA bool& gDisplayWeatherEffects;         // 0x5308e6
extern EE_DATA long gL4E5E40;                       // 0x4e5e40 (only use: cleared with `and dword ptr, 0`: an integer)
extern float gViewportHalfWidth;            // 0x530b5c
extern float gViewportXCenter;              // 0x530b64
extern float gViewportYCenter;              // 0x530b68
extern EE_DATA UWideString& gWonPlayerName;          // 0x53077c (the WON player name)
extern EE_DATA UString gDefaultCampaignUser;        // 0x52a170 ("default"; defined below, its init chain mid-file)
extern EE_DATA char gEmptyString[];                 // 0x4e5b98 (pooled "")

// EEGameState's team count: inline (its refused copy 0x13cff7 sits in this unit's template tail); defined here where
// EETeam is complete
inline unsigned long EEGameState::GetNumTeams() const
{
    return this->mTeams.size();
}

// FUNCTION: EXE 0x539749
// Sets up the world from a game state (map, players, teams, local player, camera, sight, minimap, calamities, music,
// media), reporting load progress; in multiplayer it finds the local player by name
void EEWorld::StartGame(EEGameState* inState, bool inLocked)
{
    EECampaignProgress theProgress;
    EEGameOptionsPlayer theOptionsPlayer;
    UWideString theCivilizationName;
    UWideString theLocalName;
    unsigned long theLocal = 0;
    bool theLoaded = inState->mIsLoadedGame;
    bool theMoved = false;
    if (!inLocked)
        gWorld.mLock->WriteLock();
    this->mStatistics.Reset();
    inState->ReadLock();
    gUserInterface->SetLoadProgress(0.5f);
    this->mGameOptions = gGameState.mGameOptions;
    gSightUpdatesEnabled = false;
    gUserInterface->mRandomSeed = inState->mRandomSeed;
    this->SetMap(inState->mMap);
    gGraphics->PostReleaseScene();
    this->SetEffectManager(inState->mEffectManager);
    if (inState->mInScenarioEditor == true)
        this->SetNumPlayers(17);
    else
        this->SetNumPlayers(inState->GetNumPlayers());
    gUserInterface->SetLoadProgress(kWorldLoadProgress16);
    this->mInCinematic = false;
    this->mSavedGameSpeed = 0.0f;
    this->mMaxPlayers = inState->mNumPlayersMade;
    this->mTownIDCounter = inState->mTownIDCounter;
    this->mHerdIDCounter = inState->mHerdIDCounter;
    gL4E5E40 = 0;
    this->CreateInfluenceTable(this->mMap);
    gUserInterface->SetLoadProgress(kWorldLoadProgress17);
    if (gCommunications->GetNumHumanPlayers() > 1) {
        if (gWonNet != NULL) theLocalName = gWonPlayerName; else theLocalName = gPlayerName;
        for (unsigned long i = 0; i < inState->GetNumPlayers(); i++) {
            if (PlatMbsICmp(reinterpret_cast<const unsigned char*>((const char*)inState->mPlayers[i]->mName),
                    reinterpret_cast<const unsigned char*>((const char*)theLocalName)) != 0)
                continue;
            theLocal = i;
            if (inState->mLocalPlayer != (long)i)
                theMoved = true;
            break;
        }
    } else {
        theLocal = inState->mLocalPlayer;
    }
    this->mCurrentPlayer = theLocal;
    gCommunications->SetPlayerNumber(theLocal);
    this->SetPopulationLimit(inState->mGameOptions.mUnitLimit);
    gUserInterface->SetLoadProgress(kWorldLoadProgress18);
    this->ClearContinents();
    gUserInterface->SetLoadProgress(kWorldLoadProgress19);
    this->CreateMiniMap(inState);
    gUserInterface->SetLoadProgress(kWorldLoadProgress20);
    this->mUsingCarbon = inState->mUsingCarbon;
    this->CreatePlayers(inState);
    gUserInterface->SetLoadProgress(kWorldLoadProgress21);
    if (inState->mInScenarioEditor == true)
        this->SetNumPlayers(17);
    else
        this->SetNumPlayers(inState->GetNumPlayers());
    unsigned long i;
    for (i = 0; i < this->mNumPlayers; i++)
        this->mPlayers[i]->mCivilization.ApplyDeferred(this->mPlayers[i], inState->mMajorVersion, inState->mMinorVersion);
    gArtificialIntelligence->CollectComputerPlayers();
    gUserInterface->SetLoadProgress(kWorldLoadProgress22);
    if (inState->GetNumTeams() > 0) {
        for (i = 0; i < inState->GetNumTeams(); i++)
            this->mTeams.push_back(inState->mTeams[i]);
        for (i = this->mNumPlayers; i <= 16; i++) {
            if (this->mPlayers[i] == NULL)
                this->RemovePlayerFromTeams(i);
        }
    } else {
        this->RebuildTeams();
    }
    this->mNumberOfWondersToWin = inState->mGameOptions.mWondersForVictory;
    this->mVictoryEnabled = inState->mGameOptions.mVictory;
    this->SetTimeOfDay(inState->mTimeOfDay);
    gWorld.SetGameSpeed(inState->mGameSpeed);
    gLocalPlayerOut = gWorld.GetCurrentPlayer()->mObserverMode;
    this->SetScenarioManager(inState->mScenarioManager);
    this->SetEnvironmentManager(inState->mEnvironmentManager);
    this->mTeamsLocked = inState->mGameOptions.mLockTeams;
    this->mUnitImprovementsAllowed = inState->mUnitImprovementsAllowed;
    this->mCheatsEnabled = inState->mGameOptions.mCheatCodes;
    this->mCameraControl.ClearUnitB();
    this->mCameraControl.ClearUnitA();
    this->mCameraControl.ResetPath();
    this->mCameraControl.ResetZoom();
    if (theMoved == true) {
        long theWidth = this->mMap->mSize;
        long theHeight = this->mMap->mSize;
        GE3DPoint theCenter(theWidth * 0.5f, theHeight * 0.5f, 0.0f);
        this->mCameraControl.SetLocation(theCenter, true, true);
    } else {
        this->mCameraControl.SetLocation(inState->mMapCenter, false, true);
    }
    this->mCameraControl.SetChanged();
    inState->RepairRestorables();
    gUserInterface->SetLoadProgress(kWorldLoadProgress23);
    gSightUpdatesEnabled = true;
    if (theLoaded) {
        UString theMessage("Game loaded.");
        EEReportLoadFailure(theMessage, false, &inState->mChecksum);
    } else {
        UString theMessage("Game initialized.");
        EEReportLoadFailure(theMessage, false, NULL);
    }
    if (this->mNumPlayers != this->mMap->mU19561C)
        this->mMap->SetPlayerCount(this->mNumPlayers);
    gMiniMap->mViewingPlayer = this->mPlayers[this->mCurrentPlayer];
    if (inState->mRevealMap == true) {
        for (long y = 0; y < this->mMap->mSize; y++) {
            for (long x = 0; x < this->mMap->mSize; x++) {
                EEMapTile* theTile = this->mMap->GetTile(x, y);
                if (theTile == NULL)
                    continue;
                this->mMap->mTerrainMesh.ReferenceTile(x, y);
                this->mMap->mTerrainMesh.DereferenceTile(x, y);
                for (unsigned long p = 1; p < this->mNumPlayers; p++) {
                    this->mPlayers[p]->AddOwnSight(theTile, x, y);
                    this->mPlayers[p]->RemoveOwnSight(theTile);
                }
            }
        }
    }
    gMiniMap->RedrawAll();
    gMiniMap->Redraw();
    gMiniMap->Refresh();
    this->RestartUnits();
    gMiniMap->RedrawAll();
    gMiniMap->Redraw();
    gMiniMap->Refresh();
    gUserInterface->SetLoadProgress(kWorldLoadProgress24);
    gContinentManager.BuildRegions(this->mMap);
    gPathManager.Reset();
    gUserInterface->SetLoadProgress(kWorldLoadProgress25);
    if (this->mEnvironmentManager != NULL)
        this->mEnvironmentManager->SetEnabled(gDisplayWeatherEffects && !gCommunications->GetIsMultiplayerSession());
    if (this->mEnvironmentManager != NULL)
        this->mEnvironmentManager->FnE123D();
    this->SetCalamityHelper(inState->mCalamityHelper);
    std::vector<EECalamity*>* theCalamities = static_cast<EEPCalamityHelper*>(this->mCalamityHelper)->mCalamities;
    if (theCalamities != NULL)
        USingleton<EECalamityManager>::GetInstance()->Restore(inState->mMajorVersion, inState->mMinorVersion, *theCalamities);
    gUserInterface->SetLoadProgress(kWorldLoadProgress26);
    inState->ReadUnlock();
    gMusicManager->SetIntensity(1);
    gMusicManager->Start();
    gAmbientSoundManager.SetEnabled(gAmbientSoundEnabled);
    gAmbientSoundManager.Restart();
    gGraphics->PostReleaseScene();
    gGraphics->PostInitialiseScene();
    gUnitPicker.GetLock()->Enter();
    gUnitPicker.Reset();
    gUnitPicker.GetLock()->Leave();
    gMiniMap->Refresh();
    gPathManager.RequestPendingPaths(this->mMap);
    gUserInterface->SetLoadProgress(kWorldLoadProgress27);
    for (i = 1; i < this->mNumPlayers; i++) {
        EEPlayer* thePlayer = gWorld.mPlayers[i];
        if (thePlayer == NULL)
            continue;
        if (thePlayer->mComputerPlayer != NULL)
            thePlayer->mComputerPlayer->RefreshResourceCenters();
        else
            thePlayer->RefreshTownGroups();
    }
    gPhysics->mGameStarted = true;
    gPhysics->mAutoSaveClock = 0;
    if (inState->mMajorVersion == 0 && inState->mMinorVersion <= 0x98) {
        for (i = 1; i < this->mNumPlayers; i++) {
            theOptionsPlayer = this->mGameOptions.mPlayers[i - 1];
            theOptionsPlayer.mColor = EEColorTable::FindIndex(this->mPlayers[i]->mColor);
            this->mGameOptions.mPlayers[i - 1] = theOptionsPlayer;
        }
    }
    if (gGameOptions.mCampaignName.GetLength() > 0 && gGameOptions.mCampaignChecksum > 0)
        theProgress.RestoreCivilization(UWideString(gDefaultCampaignUser), inState->mGameOptions.mCampaignName, inState->mGameOptions.mScenarioName, inState->mGameOptions.mCampaignChecksum);
    if (gGameOptions.GetCampaignMapName(theCivilizationName))
        this->GetCurrentPlayer()->mCivilization.SetName(theCivilizationName);
    if (inState->mGameOptions.mLoadType == 0 || inState->mGameOptions.mLoadType == 3)
        EEUIECLEFormManager::Clear();
    this->LoadMedia();
    gUserInterface->SetLoadProgress(kWorldLoadProgress28);
    if (!gUIManager->mInScenarioEditor)
        this->mScenarioManager->Prepare();
    this->mScenarioManager->ApplyPendingEffects();
    gUserInterface->SetLoadProgress(kWorldLoadProgress29);
    this->RebuildActiveUnits();
    if (gUIManager->mInScenarioEditor == true && this->mGameScreenActive == true)
        this->SetNumPlayers(inState->mNumPlayersMade);
    if (inState->mIsLoadedGame == true)
        this->NotifyPlayersLoaded(inState->mMajorVersion, inState->mMinorVersion);
    for (i = 0; i < this->mNumPlayers; i++) {
        if (this->mPlayers[i] != NULL) {
            this->mPlayers[i]->RestartTowns();
            this->mPlayers[i]->RestorePatrols();
        }
    }
    this->mLoadingPlayerMedia = true;
    for (i = 0; i < this->mNumPlayers; i++) {
        if (this->mPlayers[i] != NULL)
            this->mPlayers[i]->KillStrandedUnits();
    }
    this->mLoadingPlayerMedia = false;
    EEUpdateLandContinents();
    this->mUserPaused = false;
    this->mLagStatus = 0;
    if (!inLocked)
        gWorld.mLock->WriteUnlock();
    gGameOptions.Fn130272();
}

// FUNCTION: EXE 0x53a312
// Installs the game state's players: places their pending units, applies tech trees, map restrictions and variant hit
// points and loads media; for a loaded game it repairs pointers and replaces flagged computer players
void EEWorld::CreatePlayers(EEGameState* inState)
{
    unsigned long i;
    for (i = 0; i < inState->mPlayers.size(); i++) {
        EEPlayer* thePlayer = inState->mPlayers[i];
        this->SetPlayer(i, thePlayer);
        EETechTree* theTechTree = thePlayer->GetTechTree();
        theTechTree->SetPlayer(thePlayer);
        if (!theTechTree->mIsLoaded)
            theTechTree->ResetEpochRange(inState->mGameOptions.mEpochStart, inState->mGameOptions.mEpochEnd);
        for (unsigned long j = 0; j < thePlayer->GetNumPendingUnits(); j++) {
            RTSUnit* theUnit = thePlayer->GetPendingUnit(j);
            theUnit->UpdateTile(inState->mMap);
            if (!inState->mIsLoadedGame && theUnit->mTileNode != NULL)
                (static_cast<EEComplexUnit*>(theUnit))->MakeAreaEffects();
            this->AddUnitEntry(theUnit, NULL);
        }
        if (inState->mIsLoadedGame)
            thePlayer->ReleasePendingUnits();
        else
            thePlayer->AddPendingUnits(false, true);
        thePlayer->ApplyMapRestrictions();
        if (inState->mIsLoadedGame && thePlayer->GetPlayerID() < inState->mMap->mU19561C)
            inState->mMap->FogSeen(thePlayer);
        theTechTree->ApplySavedState(gLoadingSavedGame, true);
        for (unsigned long k = 0; k < 0x367; k++) {
            EEUnitClassUpgrade* theUpgrade = thePlayer->mUnitClassUpgrades[k];
            if (theUpgrade == NULL)
                continue;
            long theType = theUpgrade->GetUnitClass()->mUnitType;
            EEUpgradeHitPoints(theUpgrade, theType,
                EEGameVariant::GetGameVariant(this->mGameOptions.GetVariant())->GetFactor(theType), thePlayer);
        }
        if (!this->mMediaLoaded && i != 0) {
            thePlayer->mUnitClassUpgrades[kUnitTypeFoundation1x1]->LoadMedia(thePlayer, 0x7f);
            thePlayer->mUnitClassUpgrades[kUnitTypeFoundation2x2]->LoadMedia(thePlayer, 0x7f);
            thePlayer->mUnitClassUpgrades[kUnitTypeFoundation3x3]->LoadMedia(thePlayer, 0x7f);
            thePlayer->mUnitClassUpgrades[kUnitTypeFoundation6x6]->LoadMedia(thePlayer, 0x7f);
            thePlayer->mUnitClassUpgrades[kUnitTypeFoundationAirport]->LoadMedia(thePlayer, 0x7f);
            thePlayer->mUnitClassUpgrades[kUnitTypeCitizen]->LoadMedia(thePlayer, 0x7f);
            thePlayer->mUnitClassUpgrades[kUnitTypeFemaleCitizen]->LoadMedia(thePlayer, 0x7f);
        }
        for (EEUnit* theUnit2 = thePlayer->mFirstUnit; theUnit2 != NULL; theUnit2 = static_cast<EEUnit*>(theUnit2->mNext)) {
            theUnit2->LoadMedia(theUnit2->IsFoundation());
            if (theUnit2->mUnitClass->IsLandBuilding() && theUnit2->mComplexUnit->mIsBuilt == true)
                thePlayer->LoadUnitClassButtons(theUnit2->mUnitClass->mUnitType);
        }
    }
    this->mPlayers[0]->AddPendingUnits(false, false);
    if (inState->mIsLoadedGame) {
        for (i = 0; i < inState->GetNumPlayers(); i++) {
            EEPlayer* thePlayer = inState->mPlayers[i];
            thePlayer->RepairPointers(inState->mMajorVersion, inState->mMinorVersion);
            if (thePlayer->mComputerPlayer != NULL && thePlayer->mComputerPlayer->mReplaceOnLoad == true)
                this->ReplacePlayer(i, inState->mMajorVersion, inState->mMinorVersion, inState->mMap);
        }
    }
    this->FlushQueuedPlacements();
    if (inState->mInScenarioEditor == true)
        this->AddComputerPlayers(inState);
    for (i = 0; i < inState->mLoadedPlayers.size(); i++) {
        inState->mLoadedPlayers[i]->RepairPointers(inState->mMajorVersion, inState->mMinorVersion);
        delete inState->mLoadedPlayers[i];
    }
}
