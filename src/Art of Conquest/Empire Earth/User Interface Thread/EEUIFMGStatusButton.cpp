// Art of Conquest's functions of Empire Earth/User Interface Thread/EEUIFMGStatusButton.cpp (tools/game_switch.py):
// the status button's market trade, civilization power, flare, pack and paratrooper commands, the teleporter's unload
// test and the convert mode
#include <windows.h>
#include <mbstring.h>
#include <algorithm>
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
#include "lle/UIControlsTable.h"
#include "lle/NEMessage.h"
#include "lle/NESynchronousCommunications.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEScenarioManager.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMessage.h"
#include "ee/EEMessageAoC.h"
#include "ee/EECommunications.h"
#include "lle/UResourceFile.h"
#include "lle/GEFont.h"
#include "lle/GEText.h"
#include "lle/UITextLabel.h"
#include "ee/EmpireEarth.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEGraphics.h"
#include "ee/EEMedia.h"
#include "ee/EESoundObject.h"
#include "ee/EEGameSound.h"
#include "ee/EEAction.h"
#include "ee/EEABuild.h"
#include "ee/EEACalamity.h"
#include "ee/EEUIFMainGame.h"
#include "ee/EEUIFMGMainGroup.h"
#include "ee/EEUIFMGUnitHack.h"
#include "ee/EEUIManager.h"
#include "ee/EEUserInterface.h"
#include "ee/EEUIEMainGameEvents.h"
#include "ee/EEUICSelectUnits.h"
#include "ee/EEUICCommandUnits.h"
#include "ee/EEButtonObject.h"
#include "ee/EEUnitSetManager.h"
#include "lle/USingleton.h"
#include "ee/EECalamityClass.h"
#include "ee/EECalamityManager.h"
#include "ee/EECameraControl.h"
#include "lle/GETerrainMesh.h"
#include "ee/EEMap.h"
#include "ee/EEGhostUnit.h"
#include "ee/EEMouse.h"
#include "ee/EEPhysics.h"
#include "ee/EEUnitPicker.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEUIFMGStatusBox.h"
#include "ee/EEUIFMGStatusButton.h"
#include "ee/EEStringIDs.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads
extern float& gSavedGameSpeed;               // 0x5318b0 (the cinematic's end time) (provisional name)
extern EE_DATA unsigned short gFortressUnloadCost;   // 0x4c8fa4 (= 100, a word: EEUCFortress.cpp defines it)
extern EE_DATA long& gGameResources;                 // 0x53123c (4: a game kind that delays JIT manufacturing) (provisional name)
long EEModeAirport(void* inLocation, void* inForm, long inCommand, long inKind);
long EEGetTradePrice(EEPlayer* inPlayer, long inResource, unsigned char inBuy);  // 0x23cc42 (EEMessage.cpp's)
void EEPreviewPlacement(const GE2DPoint& inLocation);  // 0x204aba (the calamity's ghost at the mouse) (provisional name)

// FUNCTION: EXE 0x66e734
// Snapshots the button for drawing: whether it is available, its icon and the queued count
// The availability of the button: a command button by its own test (mB148), else its technology through the
// player's WriteDetailsHook, or for a calamity with a cost whether a selected unit can pay it (each branch stores
// mAvailable; VC6 merges the stores)
long EEUIFMGStatusButton::CopyData()
{
    UWideString theString;
    bool theFound = false;
    unsigned long theButton;
    EESelectedGroup* theGroup;
    unsigned long theCount;
    unsigned long i;
    EEComplexUnit* theUnit;
    EETechTreeNode* theNode;
    RTSTechTreeNodeData* theData;
    EECalamityClass* theClass;
    GEBitmap* theBitmap;
    this->mShowCount = false;
    if (this->mIsCommand) {
        theButton = this->mButton;
        if (theButton == 0x28) {
            theGroup = gWorld.GetCurrentPlayer()->mSelectedGroup;
            if (theGroup) {
                theCount = theGroup->GetNumUnits();
                for (i = 0; i < theCount; i++) {
                    if (theFound)
                        break;
                    theUnit = theGroup->GetUnit(i);
                    if (theUnit && gUnitSetManager.GetSet(0x2f)->Contains(theUnit->GetUnitClass()->GetUnitType()) &&
                        !theUnit->IsCloaked())
                        theFound = true;
                    else
                        theFound = false;
                }
            }
            this->mAvailable = theFound;
        } else if (theButton == 2) {
            theGroup = gWorld.GetCurrentPlayer()->mSelectedGroup;
            if (theGroup) {
                theCount = theGroup->GetNumUnits();
                for (i = 0; i < theCount; i++) {
                    if (theFound)
                        break;
                    theUnit = theGroup->GetUnit(i);
                    if (theUnit == NULL ||
                        (theUnit->GetUnitClass()->GetUnitType() == kUnitTypeTeleporter && theUnit->GetPower() < gFortressUnloadCost))
                        theFound = false;
                    else
                        theFound = true;
                }
            }
            this->mAvailable = theFound;
        } else if (theButton >= 0x5dc && theButton <= 0x5e3) {
            this->mAvailable = EECanAffordTrade(theButton);
        } else if (theButton == 0x29 || theButton == 0x2a) {
            this->mAvailable = gGameResources == 4 && gPhysics->GetGameClock() < (float)(long)(gWorldTable.GetLongValue(0x5e) * 1000) ? false : true;
        } else {
            this->mAvailable = true;
        }
    } else {
        theNode = gWorld.GetCurrentPlayer()->GetTechTree()->Get(this->mTechnology);
        // DEVIATION: the button's number, below 0 none (was mCount, when not 0; DEVIATIONS.md, "A production button
        // shows its number")
        if (this->mNumber >= 0) {
            sprintf(theString, "%ld", this->mNumber);
            this->mBuildQueue->SetText(theString);
            this->mShowCount = true;
        }
        theData = theNode->mData;
        if (theData->mKind == 5 && theData->GetCalamity()) {
            EECalamityEnum theCalamity = (EECalamityEnum)theData->GetCalamity();
            theClass = USingleton<EECalamityManager>::GetInstance()->GetCalamityClass(theCalamity);
            if (theClass->GetCost()) {
                theGroup = gWorld.GetCurrentPlayer()->mSelectedGroup;
                if (theGroup) {
                    theCount = theGroup->GetNumUnits();
                    for (i = 0; i < theCount; i++) {
                        if (theFound)
                            break;
                        theUnit = theGroup->GetUnit(i);
                        if (theUnit && theUnit->GetPower() >= theClass->GetCost() &&
                            theNode->Contains(theUnit->GetUnitClass()->GetUnitType()))
                            theFound = true;
                        else
                            theFound = false;
                    }
                }
                this->mAvailable = theFound;
            } else {
                this->mAvailable = gWorld.GetCurrentPlayer()->CanProduce(this->mTechnology, this->mUnitType, 1, true, 3, NULL);
            }
        } else {
            this->mAvailable = gWorld.GetCurrentPlayer()->CanProduce(this->mTechnology, this->mUnitType, 1, true, 3, NULL);
        }
    }
    // the icon: none for the two group buttons

    if (this->mButtonObject == NULL || this->mButton == 0x1d || this->mButton == 0x1e) {
        this->mDrawIcon = false;
    } else {
        theBitmap = NULL;
        if (this->mState == kButtonStateNormal)
            theBitmap = this->GetNormalBitmap();
        else if (this->mState == kButtonStateFocused)
            theBitmap = this->GetFocusedBitmap();
        else if (this->mState == kButtonStatePressed)
            theBitmap = this->GetPressedBitmap();
        if (theBitmap == this->GetPressedBitmap())
            this->mButtonObject->SetPressedBitmap(this->mIcon, this->GetRectangle(), this->GetScreenIndex());
        else
            this->mButtonObject->SetFaceBitmap(this->mIcon, this->GetRectangle(), this->GetScreenIndex());
        this->mDrawIcon = true;
    }
    return UIButton::CopyData();
}

// FUNCTION: EXE 0x66ebdf
// Builds the button's help text: market trade prices, command help (with conversion cost for priests) and
// hot key, or a tech's name, cost and description
// NEAR: string-building order and temporaries
bool EEUIFMGStatusButton::GetHelpString(UWideString& outString) const
{
    UWideString theName;
    UWideString theCost;
    UWideString theString;
    EEPlayer* thePlayer = gWorld.GetCurrentPlayer();
    unsigned long theCount = 0;
    if (this->mIsCommand) {
        unsigned long theButton = this->mButton;
        if (theButton >= 0x5dc && theButton <= 0x5e3) {
            long theResource;
            bool theSell;
            EEDecodeTradeButton(theButton, theResource, theSell);
            gResource->GetString(theSell ? IDS_TRADE_SELL : IDS_TRADE_BUY, theName);
            long thePrice = EEGetTradePrice(thePlayer, theResource, theSell);
            gResource->GetString(theResource + IDS_RESOURCE_NAME_BASE, theCost);
            sprintf(outString, "%s %d %s", (const char*)theName, 100, (const char*)theCost);
            gResource->GetString(IDS_TRADE_FOR, theCost);
            outString += UWideString(" ") + theCost;
            gResource->GetString(IDS_RESOURCE_NAME_GOLD, theCost);
            sprintf(theName, " %ld %s", thePrice, (const char*)theCost);
            outString += theName;
        } else {
            gResource->GetString(theButton + IDS_ACTION_BUTTON_HELP_FIRST, outString);
            if (this->mButton == 0x14 || this->mButton == 0x23) {
                if (thePlayer->mSelectedGroup->GetNumUnits() > 0) {
                    EEComplexUnit* theUnit = thePlayer->mSelectedGroup->GetUnit(0);
                    if (theUnit && theUnit->GetUnitClass()->IsPriest()) {
                        outString += ": ";
                        gResource->GetString(IDS_IMPROVEMENT_POWER, theName);
                        outString += theName;
                        outString += ": ";
                        sprintf(theCost, "%ld", EEGetConversionCost(theUnit->mComplexUnit));
                        outString += theCost;
                    }
                }
            }
        }
        EEButtonObject* theObject = EEButtonObject::Get(this->mButton);
        if (theObject && theObject->GetHotKey()) {
            theObject->GetHotKey()->GetHotKeyName(theString);
            outString = outString + " (" + theString + ")";
        }
    } else {
        outString = UWideString("");
        EETechTreeNode* theNode = thePlayer->GetTechTree()->Get(this->mTechnology);
        if (theNode == NULL)
            return true;
        long theClassIndex = theNode->mData->mUnitClass;
        EEUnitClass* theClass;
        if (theClassIndex > 0 && (theClass = gUnitClassTable[theClassIndex]) != NULL) {
            // (no size() here: the original reads the record vector through begin() + type only)
            if (thePlayer->mUnitClassUpgrades[theClass->mUnitType]->mName.GetLength() == 0)
                gResource->GetString(gUnitClassTable[theNode->mData->mUnitClass]->mNameStringID, outString);
            else
                outString = thePlayer->mUnitClassUpgrades[theClass->mUnitType]->mName;
            theCount = theClass->GetPopulationCost();
        } else {
            gResource->GetString(theNode->mData->mNameID, theName);
            sprintf(outString, "%s", (const char*)theName);
        }
        outString += ": ";
        if (theNode->mData->mKind != 5) {
            theNode->GetCostString(theCost, this->mUnitType, 1.0f);
        } else {
            EECalamityEnum theCalamity = (EECalamityEnum)theNode->mData->mCalamity;
            EECalamityClass* theCalamityClass =
                USingleton<EECalamityManager>::GetInstance()->GetCalamityClass(theCalamity);
            if (theCalamityClass->GetCost() == 0) {
                theNode->GetCostString(theCost, this->mUnitType, 1.0f);
            } else {
                gResource->GetString(IDS_IMPROVEMENT_POWER, theName);
                theCost = theName;
                theCost += ": ";
                sprintf(theName, "%ld", theCalamityClass->GetCost());
                theCost += theName;
            }
        }
        outString += theCost;
        if (theCount > 1) {
            gResource->GetString(IDS_POP_COST, theName);
            sprintf(theCost, " %s: %ld", (const char*)theName, theCount);
            outString += theCost;
        }
        if (theNode->mData->mMakesUnit && theNode->mData->mNameID > 0) {
            gResource->GetString(theNode->mData->mNameID, theName);
            outString += " ";
            outString += theName;
        }
        if (theNode->GetHotKey()) {
            theNode->GetHotKey()->GetHotKeyName(theString);
            outString = outString + " (" + theString + ")";
        }
    }
    return true;
}

// FUNCTION: EXE 0x66f2f2
// Runs a command button: unload, stop, disband, self-destruct, the targeting modes (attack, heal, convert,
// garrison, rally ...), patrol, replant, flare, airport commands, explore, market trades and the civ power toggles
// The command buttons (case bodies in the original's source order; VC6 merges the repeated state/refresh tails)
void EEUIFMGStatusButton::Command()
{
    EEUIFMainGame* theForm;
    unsigned long theButton = this->mButton;
    EEComplexUnit* theTransport;
    {
        switch (theButton) {
        case 0:
            gUIManager->Fn26FA6A();
            break;
        case 1:
            gUIManager->Fn26FA55();
            break;
        case 2: {
            EESelectedGroup* theGroup = gWorld.GetCurrentPlayer()->mSelectedGroup;
            bool theFound = false;
            if (theGroup == NULL)
                break;
            unsigned long theCount = theGroup->GetNumUnits();
            for (unsigned long i = 0; i < theCount; i++) {
                if (theFound)
                    break;
                EEComplexUnit* theUnit = theGroup->GetUnit(i);
                if (theUnit == NULL ||
                    (theUnit->GetUnitClass()->mUnitType == kUnitTypeTeleporter && theUnit->mPower < gFortressUnloadCost))
                    theFound = false;
                else
                    theFound = true;
            }
            if (!theFound)
                break;
            theForm = static_cast<EEUIFMainGame*>(this->GetForm());
            if (EEGetFirstSelectedUnit(theTransport) == true && theTransport->GetUnitClass()->mCategory == kUnitCategoryFortress &&
                theTransport->GetUnitClass()->mUnitType != kUnitTypeTeleporter) {
                gCommunications->ProcessLocalUserInput(
                    new EEMUnloadTransport(theTransport->mUnitID, theTransport->GetTileX(), theTransport->GetTileY()), kSlotNone);
                break;
            }
            theForm->mIsCursorLocked = true;
            gMouse->mPointer = 0xc;
            theForm->SetUIState(3);
            theForm->GetControl(kMainGameCancelUIMode)->SetDisplayMode(kDisplayModeShown);
            if (gUIManager->GetMainGameForm())
                gUIManager->GetMainGameForm()->mRefreshGroup = true;
            break;
        }
        case 3:
            gCommunications->ProcessLocalUserInput(new EEMStopActiveGroup, kSlotNone);
            static_cast<EEUIFMainGame*>(this->GetForm())->SetUIState(0);
            break;
        case 0x1f:
            gCommunications->ProcessLocalUserInput(new EEMDisband, kSlotNone);
            static_cast<EEUIFMainGame*>(this->GetForm())->SetUIState(0);
            break;
        case 0x1c:
            gCommunications->ProcessLocalUserInput(new EEMSelfDestruct, kSlotNone);
            static_cast<EEUIFMainGame*>(this->GetForm())->SetUIState(0);
            break;
        case 5:
            theForm = static_cast<EEUIFMainGame*>(this->GetForm());
            theForm->SetUIState(0xc);
            theForm->GetControl(kMainGameCancelUIMode)->SetDisplayMode(kDisplayModeShown);
            if (gUIManager->GetMainGameForm())
                gUIManager->GetMainGameForm()->mRefreshGroup = true;
            break;
        case 6:
            theForm = static_cast<EEUIFMainGame*>(this->GetForm());
            theForm->mIsCursorLocked = true;
            gMouse->mPointer = 0x17;
            theForm->SetUIState(0x13);
            theForm->GetControl(kMainGameCancelUIMode)->SetDisplayMode(kDisplayModeShown);
            if (gUIManager->GetMainGameForm())
                gUIManager->GetMainGameForm()->mRefreshGroup = true;
            break;
        case 7:
            theForm = static_cast<EEUIFMainGame*>(this->GetForm());
            theForm->SetUIState(2);
            theForm->GetControl(kMainGameCancelUIMode)->SetDisplayMode(kDisplayModeShown);
            if (gUIManager->GetMainGameForm())
                gUIManager->GetMainGameForm()->mRefreshGroup = true;
            break;
        case 9:
            theForm = static_cast<EEUIFMainGame*>(this->GetForm());
            theForm->SetUIState(8);
            theForm->GetControl(kMainGameCancelUIMode)->SetDisplayMode(kDisplayModeShown);
            if (gUIManager->GetMainGameForm())
                gUIManager->GetMainGameForm()->mRefreshGroup = true;
            break;
        case 10:
            theForm = static_cast<EEUIFMainGame*>(this->GetForm());
            theForm->SetUIState(9);
            theForm->GetControl(kMainGameCancelUIMode)->SetDisplayMode(kDisplayModeShown);
            if (gUIManager->GetMainGameForm())
                gUIManager->GetMainGameForm()->mRefreshGroup = true;
            break;
        case 0x26:
            theForm = static_cast<EEUIFMainGame*>(this->GetForm());
            theForm->SetUIState(0x14);
            theForm->GetControl(kMainGameCancelUIMode)->SetDisplayMode(kDisplayModeShown);
            if (gUIManager->GetMainGameForm())
                gUIManager->GetMainGameForm()->mRefreshGroup = true;
            break;
        case 0xc:
            theForm = static_cast<EEUIFMainGame*>(this->GetForm());
            theForm->SetUIState(10);
            theForm->GetControl(kMainGameCancelUIMode)->SetDisplayMode(kDisplayModeShown);
            if (gUIManager->GetMainGameForm())
                gUIManager->GetMainGameForm()->mRefreshGroup = true;
            break;
        case 0xd:
            theForm = static_cast<EEUIFMainGame*>(this->GetForm());
            theForm->SetUIState(0xf);
            theForm->GetControl(kMainGameCancelUIMode)->SetDisplayMode(kDisplayModeShown);
            if (gUIManager->GetMainGameForm())
                gUIManager->GetMainGameForm()->mRefreshGroup = true;
            break;
        case 0xe:
            theForm = static_cast<EEUIFMainGame*>(this->GetForm());
            theForm->SetUIState(0xe);
            theForm->GetControl(kMainGameCancelUIMode)->SetDisplayMode(kDisplayModeShown);
            if (gUIManager->GetMainGameForm())
                gUIManager->GetMainGameForm()->mRefreshGroup = true;
            break;
        case 0xf:
            theForm = static_cast<EEUIFMainGame*>(this->GetForm());
            theForm->SetUIState(0xd);
            theForm->GetControl(kMainGameCancelUIMode)->SetDisplayMode(kDisplayModeShown);
            if (gUIManager->GetMainGameForm())
                gUIManager->GetMainGameForm()->mRefreshGroup = true;
            break;
        case 0x1b:
        case 0x22:
            static_cast<EEUIFMainGame*>(this->GetForm())->mIsCursorLocked = true;
            static_cast<EEUIFMainGame*>(this->GetForm())->StartPatrol();
            break;
        case 0x12:
            gCommunications->ProcessLocalUserInput(new EEMPatrol(-1), kSlotNone);
            break;
        case 0x13:
            gCommunications->ProcessLocalUserInput(new EEMReplantFarms(-1), kSlotNone);
            break;
        case 0x14:
        case 0x23:
            static_cast<EEUIFMainGame*>(this->GetForm())->mIsCursorLocked = true;
            static_cast<EEUIFMainGame*>(this->GetForm())->StartFlare();
            break;
        case 0x16:
            gCommunications->ProcessLocalUserInput(new EEMClearAirportCommands, kSlotNone);
            break;
        case 0x17:
            gCommunications->ProcessLocalUserInput(new EEMExplore, kSlotNone);
            break;
        case 0x18:
            theForm = static_cast<EEUIFMainGame*>(this->GetForm());
            theForm->mIsCursorLocked = true;
            gMouse->mPointer = 0x15;
            theForm->SetUIState(7);
            theForm->GetControl(kMainGameCancelUIMode)->SetDisplayMode(kDisplayModeShown);
            if (gUIManager->GetMainGameForm())
                gUIManager->GetMainGameForm()->mRefreshGroup = true;
            break;
        case 0x19:
            gCommunications->ProcessLocalUserInput(new EEMLockUnlock(true), kSlotNone);
            break;
        case 0x1a:
            gCommunications->ProcessLocalUserInput(new EEMLockUnlock(false), kSlotNone);
            break;
        case 0x1d:
            gUIManager->GetMainGameForm()->GetEntityGroup(9)->Enable();
            gUIManager->GetMainGameForm()->GetBackgroundByID(0x97)->SetVisibility(true);
            break;
        case 0x1e:
            gUIManager->GetMainGameForm()->GetEntityGroup(8)->Enable();
            gUIManager->GetMainGameForm()->GetBackgroundByID(0x98)->SetVisibility(true);
            break;
        case 0x24:
            gCommunications->ProcessLocalUserInput(new EEMPackUnpack(true), kSlotNone);
            break;
        case 0x25:
            gCommunications->ProcessLocalUserInput(new EEMPackUnpack(false), kSlotNone);
            break;
        case 0x28:
            gCommunications->ProcessLocalUserInput(new EEMGoFanatic, kSlotNone);
            break;
        case 0x29:
        case 0x2a:
            if (gGameResources == 4 && gPhysics->GetGameClock() < (float)(long)(gWorldTable.GetLongValue(0x5e) * 1000)) {
                UWideString theString;
                gResource->GetString(IDS_JUST_IN_TIME_MANUFACTURING_IS_NOT, theString);
                gUserInterface->AddChatLogEntry(theString, 0);
                break;
            }
            gCommunications->ProcessLocalUserInput(new EEMJITManufacturing, kSlotNone);
            if (gUIManager->GetMainGameForm())
                gUIManager->GetMainGameForm()->mRefreshGroup = true;
            break;
        case 0x5dc:
        case 0x5dd:
        case 0x5de:
        case 0x5df:
        case 0x5e0:
        case 0x5e1:
        case 0x5e2:
        case 0x5e3: {
            long theResource;
            bool theSell;
            if (EECanAffordTrade(theButton) && EEDecodeTradeButton(this->mButton, theResource, theSell))
                gCommunications->ProcessLocalUserInput(
                    new EEMExchangeResources(theSell, theResource, UIControl::ShiftKeyPressed()), kSlotNone);
            break;
        }
        }
    }
    gSoundManager->Play(EESoundObject::Get(kSoundButton1)->GetSampleID(), 1.0f, 0.0f, 1.0f, false, NULL);
}

// FUNCTION: EXE 0x66f94b
// Creates a market trade message
// (EEMExchangeResources' inline ctor)

// FUNCTION: EXE 0x66f986
// Creates a go-fanatic message
// (EEMGoFanatic's inline ctor)

// FUNCTION: EXE 0x66f9aa
// Creates a just-in-time manufacturing message
// (EEMJITManufacturing's inline ctor)

// FUNCTION: EXE 0x66f9fb
// Creates a pack/unpack message
// (EEMPackUnpack's inline ctor)

// FUNCTION: EXE 0x66fe79
// Handles the mouse in paratrooper rally mode (airport command 0x14)
long EEModeParatrooperRally(void* inLocation, void* inForm)
{
    return EEModeAirport(inLocation, inForm, 0x14, 0);
}

// FUNCTION: EXE 0x6709ee
// Handles the mouse in convert mode: shows whether a selected unit can convert the unit under the cursor
// (and is in range), and orders it on a click (Shift keeps the mode)
// NEAR: view rectangle access and the loop shape
long EEModeConvert(void* inLocation, void* inForm)
{
    const GE2DPoint& theLocation = *static_cast<const GE2DPoint*>(inLocation);
    EEUIFMainGame* theForm = static_cast<EEUIFMainGame*>(inForm);
    EEPlayer* thePlayer = gWorld.GetCurrentPlayer();
    const GERectangle& theView = gRasterizer->GetViewport(gScreenIndex).GetViewRectangle();
    bool theInRange = false;
    bool theFound = false;
    ISEntity* theKey;
    EEComplexUnit* theFirst = thePlayer->mSelectedGroup->GetFirstUnit();
    theForm->mIsCursorLocked = true;
    gMouse->mPointer = 10;
    if (theForm->GetIsMouseCaptured())
        return false;
    if (!theView.Contains(theLocation))
        return false;
    if (theFirst != NULL) {
        EEUnit* theTarget = gUnitPicker.PickUnit(theLocation, 0);
        EEComplexUnit* theComplex;
        if (theTarget == NULL || (theComplex = theTarget->GetComplexUnit()) == NULL) {
            if (!UIManager::GetRMouseButton()->JustUnpressed()) {
                gMouse->mPointer = 0x13;
                goto done;
            }
        } else {
            for (unsigned long i = 0;; i++) {
                if (!(i < thePlayer->mSelectedGroup->GetNumUnits()))
                    break;
                if (theFound)
                    break;
                if (theInRange) {
                    gMouse->mPointer = 0x10;
                    goto done;
                }
                theFound = EECanConvert(thePlayer->mSelectedGroup->GetUnit(i), theComplex, theInRange);
            }
            if (!theFound) {
                if (theInRange)
                    gMouse->mPointer = 0x10;
                else
                    gMouse->mPointer = 0x13;
                goto done;
            }
            if (!UIManager::GetLMouseButton()->JustUnpressed() && !UIManager::GetRMouseButton()->JustUnpressed())
                goto done;
            gISKeyboard->GetEntity(kKeyShift, theKey);
            gCommunications->ProcessLocalUserInput(new EEMAttackUnit(theComplex->mUnitID, theKey->GetValue() > 0, true),
                                                   kSlotNone);
            if (theKey->GetValue())
                goto done;
        }
        theForm->SetUIState(0);
        theForm->mIsCursorLocked = false;
done:
        if (theTarget)
            theTarget->Dereference();
    } else {
        theForm->SetUIState(0);
        theForm->mIsCursorLocked = false;
    }
    return false;
}
