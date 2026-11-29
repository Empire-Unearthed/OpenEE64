// EEMessageAoC: the messages only Art of Conquest sends (exchange resources at the market, go fanatic, just-in-time
// manufacturing, pack and unpack), their make functions and their registration (new unit, not in the original game:
// Art of Conquest's texts of these four classes, moved whole out of its EEMessage.cpp so that its mod's native module
// compiles them too, Mod/EEAoCClasses.cpp; ee/EEMessageAoC.h).
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#include <map>
#include <algorithm>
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
#include "lle/FSFileSpec.h"
#include "lle/FSArchive.h"
#include "lle/FSPath.h"
#include "lle/TMPoll.h"
#include "lle/GETerrainMesh.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DRectangle.h"
#include "lle/U2DPolygon.h"
#include "lle/SESMInstanceNode.h"
#include "lle/SESoundManager.h"
#include "lle/Input System.h"
#include "lle/ISKeyboard.h"
#include "lle/ISMouse.h"
#include "lle/UIControl.h"
#include "lle/UIEntityGroup.h"
#include "lle/UIBackground.h"
#include "lle/UIFontTable.h"
#include "lle/UIHotKey.h"
#include "lle/UIIMECandidate.h"
#include "lle/UIForm.h"
#include "lle/UIManager.h"
#include "lle/FSRestorable.h"
#include "lle/FSPersistent.h"
#include "lle/NESynchronousClient.h"
#include "lle/NESynchronousServer.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEMap.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEUnitBehavior.h"
#include "ee/EEUnitPicker.h"
#include "ee/EEMouse.h"
#include "ee/EEMiniMap.h"
#include "ee/EECheatCodes.h"
#include "ee/EmpireEarth.h"
#include "ee/EEUserInterface.h"
#include "ee/EEMessage.h"
#include "ee/EEMessageAoC.h"
#include "ee/EECommunications.h"
#include "ee/EEClient.h"
#include "ee/EEServer.h"
#include "ee/EEAction.h"
#include "ee/EEAAddChatMessage.h"
#include "ee/EEUIEProcessTimerExpired.h"
#include "ee/EEMedia.h"
#include "ee/EESoundObject.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEFormation.h"
#include "ee/EEPhysics.h"
#include "ee/EEScenarioManager.h"
#include "ee/EEUGAttackGround.h"
#include "ee/EEUGPatrol.h"
#include "ee/EEUGGather.h"
#include "ee/EEUGAttackUnit.h"
#include "ee/EEUGHealUnit.h"
#include "ee/EEActiveGroup.h"
#include "ee/EEUGExplore.h"
#include "ee/EEPPatrolGroup.h"
#include "ee/EEAIArea.h"
#include "ee/EETown.h"
#include "ee/EEAirTrafficControl.h"
#include "ee/EEUCBuilding.h"
#include "ee/EEUCGate.h"
#include "ee/EEUCTransport.h"
#include "ee/EECivPowersManager.h"
#include "ee/EEDataPreLoading.h"
#include "ee/EEDatabase.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEGameSound.h"
#include "ee/RTSGraphics.h"
#include "ee/EEGraphics.h"
#include "ee/EEUnitSetManager.h"
#include "ee/EEUnitVectorItem.h"
#include "ee/EEUIFMainGame.h"
#include "ee/EEUIFScenarioEditor.h"
#include "ee/EEUIFMGMainGroup.h"
#include "ee/EEUIManager.h"
#include "lle/USingleton.h"
#include "ee/EEUGCastCalamity.h"
#include "ee/EECalamityManager.h"
#include "ee/EECalamityClass.h"
#include "ee/EEStringIDs.h"
#include "ee/EESaveLoad.h"
#include "ee/EEUGLocation.h"
#include "ee/EEUGLoadGarrison.h"
#include "ee/EEUGLoadTransport.h"
#include "lle/GE3DLine.h"
#include "ee/EEUGBuildRepair.h"
#include "ee/EEDoppelganger.h"
#include "ee/EEUGUnloadTransport.h"

static NEMessage* EEMakeGoFanatic(unsigned char* inMemory)
{
    return new EEMGoFanatic(inMemory);
}

static NEMessage* EEMakeJITManufacturing(unsigned char* inMemory)
{
    return new EEMJITManufacturing(inMemory);
}

static NEMessage* EEMakePackUnpack(unsigned char* inMemory)
{
    return new EEMPackUnpack(inMemory);
}

static NEMessage* EEMakeExchangeResources(unsigned char* inMemory)
{
    return new EEMExchangeResources(inMemory);
}

// Art of Conquest's message kinds registered as its build starts, with the game's own (a static initialiser: the
// registries are ready before any code runs, ee/EEClassRegistry.h); the game's factory, BuildEEMessage, makes Empire
// Earth's. As a mod, its module registers them from its EEModMain (Mod/EEAoCClasses.cpp, which compiles this unit's
// functions and not this: EE_MOD_NATIVE).
#ifndef EE_MOD_NATIVE
static struct EEMessageClasses {
    EEMessageClasses()
    {
        gMessageClasses.RegisterOwn(kMessageGoFanatic, EEMakeGoFanatic);
        gMessageClasses.RegisterOwn(kMessageJITManufacturing, EEMakeJITManufacturing);
        gMessageClasses.RegisterOwn(kMessagePackUnpack, EEMakePackUnpack);
        gMessageClasses.RegisterOwn(kMessageExchangeResources, EEMakeExchangeResources);
    }
} sMessageClasses;
#endif

// FUNCTION: EXE 0x4be294
// Writes the Exchange Resources message (selection id, sell flag, resource, five-times flag) to a new network buffer
void EEMExchangeResources::ExportMessage(unsigned char** outPayloadPointer, unsigned long& outMessageSize)
{
    unsigned long theMessageSize = this->ExportSize();
    *outPayloadPointer = new unsigned char[theMessageSize];
    if (*outPayloadPointer != NULL) {
        unsigned long theLocation = this->ExportHeader(*outPayloadPointer);
        memcpy(*outPayloadPointer + theLocation, &this->mFastSelectionID, sizeof(this->mFastSelectionID));
        theLocation += sizeof(this->mFastSelectionID);
        memcpy(*outPayloadPointer + theLocation, &this->mIsSell, sizeof(this->mIsSell));
        theLocation += sizeof(this->mIsSell);
        memcpy(*outPayloadPointer + theLocation, &this->mResourceType, sizeof(this->mResourceType));
        theLocation += sizeof(this->mResourceType);
        memcpy(*outPayloadPointer + theLocation, &this->mFiveTimes, sizeof(this->mFiveTimes));
        theLocation += sizeof(this->mFiveTimes);
        ESVERIFY_AT(theLocation == theMessageSize, 5689);
        outMessageSize = theMessageSize;
    }
}

unsigned long EEMExchangeResources::ExportSize()
{
    return 11;
}

bool EEMExchangeResources::IsResponse(NEMessage* inMessage)
{
    return false;
}

// FUNCTION: EXE 0x4be334
// Returns the Exchange Resources message's debug label
char* EEMExchangeResources::GetMessageLabel() const
{
    return "Exchange Resources";
}

// FUNCTION: EXE 0x4be33a
// Reads the Exchange Resources message (selection id, sell flag, resource, five-times flag) from a network buffer
void EEMExchangeResources::ImportMessage(unsigned char* inPayloadPointer)
{
    ESVERIFY_AT(inPayloadPointer != NULL, 5712);
    unsigned long theLocation = this->ImportHeader(inPayloadPointer);
    memcpy(&this->mFastSelectionID, inPayloadPointer + theLocation, sizeof(this->mFastSelectionID));
    theLocation += sizeof(this->mFastSelectionID);
    memcpy(&this->mIsSell, inPayloadPointer + theLocation, sizeof(this->mIsSell));
    theLocation += sizeof(this->mIsSell);
    memcpy(&this->mResourceType, inPayloadPointer + theLocation, sizeof(this->mResourceType));
    theLocation += sizeof(this->mResourceType);
    memcpy(&this->mFiveTimes, inPayloadPointer + theLocation, sizeof(this->mFiveTimes));
    theLocation += sizeof(this->mFiveTimes);
}

// 0x23cc42 (cdecl): the exchange rate between a resource and the trade resource for inPlayer (provisional name)
long EEGetTradePrice(EEPlayer* inPlayer, long inResource, unsigned char inBuy);

// FUNCTION: EXE 0x4be3b1
// Trades 100 of a resource for gold or buys 100 with gold at the market price, once or five times (a partial
// trade when short), tracks the traded amount and refreshes the help text for the local player
void EEMExchangeResources::Execute()
{
    EEPlayer* thePlayer = gWorld.GetPlayerBySlot(this->GetOriginatingSlot());
    long theCount = 1;
    if (this->mFiveTimes)
        theCount = 5;
    while (theCount > 0) {
        long theAmount = EEGetTradePrice(thePlayer, this->mResourceType, this->mIsSell);
        long theCost = 100;
        if (this->mIsSell) {
            long theHave = thePlayer->mResourceCaps[this->mResourceType];
            if (theHave < theCost) {
                theAmount = UMFloatToLong(theHave * theAmount * 0.01f);
                theCost = thePlayer->mResourceCaps[this->mResourceType];
            }
            if (theAmount > 0) {
                thePlayer->TakeResource(this->mResourceType, theCost);
                thePlayer->AddResource(kResourceGold, theAmount);
                thePlayer->mResourceTrade[this->mResourceType - 2] -= theCost;
            }
        } else {
            long theHave = thePlayer->mResourceCaps[kResourceGold];
            if (theHave < theAmount) {
                theCost = UMFloatToLong(100.0f / theAmount * theHave);
                theAmount = thePlayer->mResourceCaps[kResourceGold];
                if (theCost <= 0)
                    goto next;
            }
            thePlayer->AddResource(this->mResourceType, theCost);
            thePlayer->TakeResource(kResourceGold, theAmount);
            thePlayer->mResourceTrade[this->mResourceType - 2] += theCost;
        }
next:
        theCount--;
    }
    if (gWorld.mPlayers[gWorld.mCurrentPlayer]->mPlayerID == thePlayer->mPlayerID)
        gUIManager->mMainGameForm->UpdateHelpString();
}

// FUNCTION: EXE 0x4bf306
// Packs the go-fanatic order (header, selection id) into a new send buffer
void EEMGoFanatic::ExportMessage(unsigned char** outPayloadPointer, unsigned long& outMessageSize)
{
    unsigned long theMessageSize = this->ExportSize();
    *outPayloadPointer = new unsigned char[theMessageSize];
    if (*outPayloadPointer != NULL) {
        unsigned long theLocation = this->ExportHeader(*outPayloadPointer);
        memcpy(*outPayloadPointer + theLocation, &this->mFastSelectionID, sizeof(this->mFastSelectionID));
        theLocation += sizeof(this->mFastSelectionID);
        ESVERIFY_AT(theLocation == theMessageSize, 6908);
        outMessageSize = theMessageSize;
    }
}

unsigned long EEMGoFanatic::ExportSize()
{
    return 5;
}

bool EEMGoFanatic::IsResponse(NEMessage* inMessage)
{
    return false;
}

// FUNCTION: EXE 0x4bf371
// Returns the message's debug label "Go Fanatic"
char* EEMGoFanatic::GetMessageLabel() const
{
    return "Go Fanatic";
}

// FUNCTION: EXE 0x4bf377
// Reads the go-fanatic order (header, selection id) from a received payload
void EEMGoFanatic::ImportMessage(unsigned char* inPayloadPointer)
{
    ESVERIFY_AT(inPayloadPointer != NULL, 6922);
    unsigned long theLocation = this->ImportHeader(inPayloadPointer);
    memcpy(&this->mFastSelectionID, inPayloadPointer + theLocation, sizeof(this->mFastSelectionID));
    theLocation += sizeof(this->mFastSelectionID);
}

// FUNCTION: EXE 0x4bf3ba
// Makes every living unit of the sender's selection that is in unit set 0x2f go fanatic
void EEMGoFanatic::Execute()
{
    EESelectedGroup* theGroup = gWorld.GetPlayerBySlot(this->GetOriginatingSlot())->mActiveGroup;
    EEUnitSet* theSet = gUnitSetManager.GetSet(0x2f);
    for (long i = theGroup->GetNumUnits() - 1; i >= 0; i--) {
        EEComplexUnit* theUnit = theGroup->GetUnit(i);
        if (theSet->Contains(theUnit->mUnitClass->mUnitType) && theUnit->mHitPoints > 0)
            theUnit->GoFanatic();
    }
}

// FUNCTION: EXE 0x4c02bb
// Packs the JIT-manufacturing toggle (header, selection id) into a new send buffer
void EEMJITManufacturing::ExportMessage(unsigned char** outPayloadPointer, unsigned long& outMessageSize)
{
    unsigned long theMessageSize = this->ExportSize();
    *outPayloadPointer = new unsigned char[theMessageSize];
    if (*outPayloadPointer != NULL) {
        unsigned long theLocation = this->ExportHeader(*outPayloadPointer);
        memcpy(*outPayloadPointer + theLocation, &this->mFastSelectionID, sizeof(this->mFastSelectionID));
        theLocation += sizeof(this->mFastSelectionID);
        ESVERIFY_AT(theLocation == theMessageSize, 7978);
        outMessageSize = theMessageSize;
    }
}

unsigned long EEMJITManufacturing::ExportSize()
{
    return 5;
}

bool EEMJITManufacturing::IsResponse(NEMessage* inMessage)
{
    return false;
}

// FUNCTION: EXE 0x4c0326
// Returns the message's debug label "JIT Manufacturing"
char* EEMJITManufacturing::GetMessageLabel() const
{
    return "JIT Manufacturing";
}

// FUNCTION: EXE 0x4c032c
// Reads the JIT-manufacturing toggle (header, selection id) from a received payload
void EEMJITManufacturing::ImportMessage(unsigned char* inPayloadPointer)
{
    ESVERIFY_AT(inPayloadPointer != NULL, 7992);
    unsigned long theLocation = this->ImportHeader(inPayloadPointer);
    memcpy(&this->mFastSelectionID, inPayloadPointer + theLocation, sizeof(this->mFastSelectionID));
    theLocation += sizeof(this->mFastSelectionID);
}

// FUNCTION: EXE 0x4c036f
// Toggles just-in-time manufacturing on the sender's living selected units and on the player; refreshes the
// local interface
void EEMJITManufacturing::Execute()
{
    EEPlayer* thePlayer = gWorld.GetPlayerBySlot(this->GetOriginatingSlot());
    EEGroup* theGroup = thePlayer->mActiveGroup;
    unsigned long theCount = theGroup->GetNumUnits();
    for (unsigned long i = 0; i < theCount; i++) {
        EEComplexUnit* theUnit = theGroup->GetUnit(i);
        EEComplexUnit* theComplexUnit = theUnit->GetComplexUnit();
        if (theUnit->mHitPoints > 0 && theComplexUnit) {
            theComplexUnit->ToggleJITManufacturing();
            theComplexUnit->UpdateJITManufacturing();
        }
    }
    thePlayer->mJITManufacturing = !thePlayer->mJITManufacturing;
    if (thePlayer == gWorld.GetCurrentPlayer())
        gUserInterface->UpdateJITManufacturing();
}

// FUNCTION: EXE 0x4c24cb
// Packs the pack/unpack order (header, selection id, pack flag) into a new send buffer
void EEMPackUnpack::ExportMessage(unsigned char** outPayloadPointer, unsigned long& outMessageSize)
{
    unsigned long theMessageSize = this->ExportSize();
    *outPayloadPointer = new unsigned char[theMessageSize];
    if (*outPayloadPointer != NULL) {
        unsigned long theLocation = this->ExportHeader(*outPayloadPointer);
        memcpy(*outPayloadPointer + theLocation, &this->mFastSelectionID, sizeof(this->mFastSelectionID));
        theLocation += sizeof(this->mFastSelectionID);
        memcpy(*outPayloadPointer + theLocation, &this->mPack, sizeof(this->mPack));
        theLocation += sizeof(this->mPack);
        ESVERIFY_AT(theLocation == theMessageSize, 9894);
        outMessageSize = theMessageSize;
    }
}

unsigned long EEMPackUnpack::ExportSize()
{
    return 6;
}

bool EEMPackUnpack::IsResponse(NEMessage* inMessage)
{
    return false;
}

// FUNCTION: EXE 0x4c2547
// Returns the message's debug label "Pack Unpack"
char* EEMPackUnpack::GetMessageLabel() const
{
    return "Pack Unpack";
}

// FUNCTION: EXE 0x4c254d
// Reads the pack/unpack order (header, selection id, pack flag) from a received payload
void EEMPackUnpack::ImportMessage(unsigned char* inPayloadPointer)
{
    ESVERIFY_AT(inPayloadPointer != NULL, 9918);
    unsigned long theLocation = this->ImportHeader(inPayloadPointer);
    memcpy(&this->mFastSelectionID, inPayloadPointer + theLocation, sizeof(this->mFastSelectionID));
    theLocation += sizeof(this->mFastSelectionID);
    memcpy(&this->mPack, inPayloadPointer + theLocation, sizeof(this->mPack));
    theLocation += sizeof(this->mPack);
}

// FUNCTION: EXE 0x4c259d
// Returns whether the unpacked unit class can be placed for the player on every tile of its footprint at x, y
static bool CanUnpack(EEUnitClass* inClass, EEPlayer* inPlayer, long inX, long inY)
{
    EEMap* theMap = gWorld.mMap;
    GE3DPoint theLocation((float)inX, (float)inY, 0.0f);
    long theType = inClass->mUnitType;
    long theSize = inClass->mTileSize;
    bool theResult = true;
    long theStartX;
    long theStartY;
    if (theSize <= 1) {
        theStartX = inX;
        theStartY = inY;
        theSize = 1;
    } else {
        long theHalf = (long)(theSize * 0.5f);
        theStartX = inX - theHalf;
        theStartY = inY - theHalf;
    }
    long theEndX = theStartX + theSize;
    long theEndY = theStartY + theSize;
    for (long x = theStartX; x <= theEndX; x++)
        for (long y = theStartY; y <= theEndY; y++) {
            bool theOK;
            if (theMap->GetTile(x, y))
                theOK = EECanPlace(inPlayer, theType, &theLocation, x, y, 0, 0);
            else
                theOK = false;
            if (x < theEndX && y < theEndY && !theOK)
                theResult = false;
        }
    return theResult;
}

// FUNCTION: EXE 0x4c2683
// Packs or unpacks the sender's living selected units by replacing them with their packed/unpacked class; units
// with no room to unpack stay packed and the local player gets a chat warning
void EEMPackUnpack::Execute()
{
    GETransformation theTransformation;
    UWideString theText;
    EEPlayer* thePlayer = gWorld.GetPlayerBySlot(this->GetOriginatingSlot());
    EESelectedGroup* theGroup = thePlayer->mActiveGroup;
    if (theGroup->GetFirstUnit()) {
        unsigned long theNumUnits = theGroup->GetNumUnits();
        for (unsigned long i = 0; i < theNumUnits; i++) {
            EEComplexUnit* theUnit = theGroup->GetUnit(i);
            if (theUnit->mHitPoints > 0) {
                if (this->mPack && !theUnit->mIsPacked) {
                    EEUnitClass* thePacked = theUnit->mUnitClass->mPackedClass;
                    if (thePacked)
                        EEReplaceUnit(theUnit, thePlayer->GetPlayerID(), thePacked)->SetIsPacked(true);
                } else if (!this->mPack && theUnit->mIsPacked) {
                    EEUnitClass* theUnpacked = theUnit->mUnitClass->mPackedClass;
                    if (theUnpacked) {
                        if (CanUnpack(theUnpacked, thePlayer, theUnit->GetTileX(), theUnit->GetTileY())) {
                            EEComplexUnit* theNew = EEReplaceUnit(theUnit, thePlayer->GetPlayerID(), theUnpacked);
                            EEPlaceUnit(theNew, theNew->mUnitClass, thePlayer, U2DPoint<long>(theUnit->mTileX, theUnit->mTileY),
                                        true);
                            theNew->SetIsPacked(false);
                        } else if (theText.GetLength() == 0)
                            gResource->GetString(IDS_YOU_MAY_NOT_UNPACK_ALL_UNITS, theText);
                    }
                }
            }
        }
    }
    if (theText.GetLength() > 0 && thePlayer == gWorld.GetCurrentPlayer())
        gUserInterface->AddChatLogEntry(theText, 0);
}

// SYNTHETIC: EXE 0x4ba789   ??0EEMExchangeResources@@QAE@PAE@Z
