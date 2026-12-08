// Art of Conquest's functions of Empire Earth/Actions/EEAMouseClick.cpp (tools/game_switch.py): the mouse click's
// space transports and air bases
#include <windows.h>
#include <mbstring.h>
#include <algorithm>
#include <string>
#include <list>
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
#include "lle/NEMessage.h"
#include "lle/NESynchronousCommunications.h"
#include "lle/GELine.h"
#include "lle/UITextLabel.h"
#include "lle/UIListBox.h"
#include "lle/GEFont.h"
#include "lle/GEText.h"
#include "lle/UILBString.h"
#include "lle/UIFormManager.h"
#include "lle/UResourceFile.h"
#include "lle/UIEditBox.h"
#include "lle/UICheckBox.h"
#include "lle/UIRadioButton.h"
#include "lle/NESynchronousServer.h"
#include "lle/NESynchronousClient.h"
#include "ee/EmpireEarth.h"
#include "ee/EECommunications.h"
#include "lle/GE3DPoint.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEUnitPicker.h"
#include "ee/EEMouse.h"
#include "ee/EEMessage.h"
#include "ee/EEUserInterface.h"
#include "ee/EEAction.h"
#include "lle/GETerrainMesh.h"
#include "ee/EEMap.h"
#include "ee/EEDoppelganger.h"
#include "lle/U2DSparseArray.h"
#include "lle/U2DPolygon.h"
#include "ee/EEAIArea.h"
#include "ee/EEHerd.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEUnitUtilities.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EEEffectManager.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEAMouseClick.h"
#include "ee/EEModEvents.h"     // DEVIATION (mods): the mods' events

// FUNCTION: EXE 0x403350
// Builds the order for a right click at a world point for the selected group (move, attack, gather, load, repair ...)
void EEAMouseClick::Execute(float inX, float inY, bool inMove, unsigned long inModifiers,
                             bool inIsRotating, float inFacing, bool inForceMove)
{
    EEEffectHandle theHandle;
    std::vector<EETileCoordinate> theUnused;
    std::vector<EEUnit*> theFarmers;
    GE3DPoint theLocation(0.0f, 0.0f, 0.0f);
    GE2DPoint thePoint(0.0f, 0.0f);
    EECPASGFlags theFlags;
    EEPlayer* thePlayer = ::gWorld.GetCurrentPlayer();
    EEGroup* theGroup = thePlayer->mSelectedGroup;
    EEComplexUnit* theSelected = NULL;
    EETile* theTile = NULL;
    unsigned long theGroupFlags = theGroup->mKindFlags;
    EEMessage* theMessage = NULL;
    EEUnit* theTarget = NULL;
    unsigned long theCount = theGroup->GetNumUnits();
    bool theShift = (inModifiers & kModifierShift) != 0;
    bool theControl = (inModifiers & kModifierControl) != 0;
    bool theFlag = (theGroupFlags & kUnitKindCitizen) != 0;
    thePoint = gMouse->mPosition;
    bool theAllow = false;
    bool theCitizens = true;
    bool theMoveTo = false;
    long theTileX, theTileY;
    if (theCount > 0) {
        if (!inForceMove) {
            if (theGroup->CountUnitsOfKind(2) == theCount && (theGroup->mKindFlags & kUnitKindBuilding) != 0) {
                for (unsigned long i = 0; i < theGroup->GetNumUnits() && theCitizens; i++) {
                    EEComplexUnit* theUnit = theGroup->GetUnit(i);
                    long theType = theUnit != NULL ? theUnit->GetUnitClass()->GetUnitType() : 0;
                    theCitizens = theType == kUnitTypeSettlement || theType == kUnitTypeCapitol || theType == kUnitTypeTownCenter;
                }
                theTarget = gUnitPicker.PickUnit(thePoint, theFlag || theCitizens);
                if (theTarget != NULL &&
                    (theTarget->GetPlayer()->GetPlayerID() != 0 || theTarget->GetComplexUnit() == NULL || !EEHerd::IsAnimalOnMap(theTarget->GetComplexUnit())) &&
                    !EEIsSeenBy(theTarget, thePlayer, true)) {
                    if (EEIsFootprintVisibleTo(theTarget, thePlayer) && (theTile = static_cast<EETile*>(theTarget->GetRTSTile())) != 0) {
                        EEDoppelganger* theLast = NULL;
                        bool theFound = false;
                        unsigned long theNum = theTile->GetNumDoppelgangers();
                        for (unsigned long j = 0; j < theNum; j++) {
                            if (theTile->GetDoppelganger(j)->mPlayer != thePlayer)
                                continue;
                            theLast = theTile->GetDoppelganger(j);
                            if (theLast->mUnit == theTarget) {
                                theFound = true;
                                break;
                            }
                        }
                        if (!theFound) {
                            if (theLast != NULL) {
                                theTarget->Dereference();
                                theTarget = theLast->mUnit;
                                if (theTarget != NULL)
                                    theTarget->Reference();
                            } else {
                                theTarget->Dereference();
                                theTarget = NULL;
                            }
                        }
                    } else {
                        theTarget->Dereference();
                        theTarget = NULL;
                    }
                }
                if (theGroup->GetUnitTypeCount(0x24) > 0)
                    theAllow = true;
                if (EEPointUnitOrTileXY(thePoint, theTile, theTileX, theTileY, theAllow) &&
                    EEGetFirstSelectedUnit(theSelected) && theSelected->GetUnitClass()->GetCanSetRallyPoint()) {
                    EEUnit* theRallyUnit = theSelected->GetComplexUnit();
                    long theTargetID = theTarget != NULL ? theTarget->GetUnitID() : -1;
                    gCommunications->ProcessLocalUserInput(
                        new EEMSetRallyGoal(theRallyUnit->GetUnitID(), GE2DPoint(inX, inY), theTargetID, theShift), kSlotNone);
                }
            } else {
                bool theCanDrop = theGroup->GetUnit(0) != NULL &&
                    (theGroup->GetUnit(0)->GetUnitClass()->GetIsTower() || theGroup->GetUnit(0)->GetUnitClass()->GetUnitType() == kUnitTypeCpMissileBase);
                theTarget = gUnitPicker.PickUnit(thePoint, theFlag);
                if (theTarget != NULL &&
                    (theTarget->GetPlayer()->GetPlayerID() != 0 || theTarget->GetComplexUnit() == NULL || !EEHerd::IsAnimalOnMap(theTarget->GetComplexUnit())) &&
                    !EEIsSeenBy(theTarget, thePlayer, true)) {
                    if (EEIsFootprintVisibleTo(theTarget, thePlayer) && (theTile = static_cast<EETile*>(theTarget->GetRTSTile())) != 0) {
                        EEDoppelganger* theLast = NULL;
                        bool theFound = false;
                        unsigned long theNum = theTile->GetNumDoppelgangers();
                        for (unsigned long j = 0; j < theNum; j++) {
                            if (theTile->GetDoppelganger(j)->mPlayer != thePlayer)
                                continue;
                            theLast = theTile->GetDoppelganger(j);
                            if (theLast->mUnit == theTarget) {
                                theFound = true;
                                break;
                            }
                        }
                        if (!theFound) {
                            if (theLast != NULL) {
                                theTarget->Dereference();
                                theTarget = theLast->mUnit;
                                if (theTarget != NULL)
                                    theTarget->Reference();
                            } else {
                                theTarget->Dereference();
                                theTarget = NULL;
                            }
                        }
                    } else {
                        theTarget->Dereference();
                        theTarget = NULL;
                    }
                }
                if (theTarget == NULL && theFlag == true && inMove &&
                    EEPointUnitOrTileXY(thePoint, theTile, theTileX, theTileY, false) && theTile != NULL && theTile->IsVisibleTo(thePlayer)) {
                    for (RTSTileUnitNode* theNode = theTile->mUnits; theNode != NULL; theNode = theNode->mNext) {
                        if (!theNode->mUnit->GetUnitClass()->GetIsTree())
                            continue;
                        theTarget = theNode->mUnit;
                        theTarget->Reference();
                        break;
                    }
                }
                if (theTarget != NULL && theTarget->GetUnitClass()->GetIsTree() && !theFlag) {
                    theFlags = theGroup->GetFlags();
                    if (theFlags.mFlags[kAITileForest] == true) {
                        theTarget->Dereference();
                        theTarget = NULL;
                    }
                }
                if (theTarget != NULL &&
                    !(theTarget->GetTileNode() != NULL && theTarget->GetComplexUnit()->GetIsDisabled() && !theTarget->GetComplexUnit()->IsProtected())) {
                    if (EEUUGetIsUnitClassTargetable(NULL, theTarget->GetUnitClass())) {
                        EEPlayer* theOwner = theTarget->GetPlayer();
                        EEUnitClass* theClass = theTarget->GetUnitClass();
                        EEComplexUnit* theWorker = theGroup->FindUnitWithFlags(kUnitKindCitizen);
                        EEComplexUnit* theOtherWorker = theGroup->FindUnitWithFlags(kUnitKindNavalCitizen);
                        if ((theWorker != NULL && theWorker->CanGather(theTarget, theTarget->GetTileX(), theTarget->GetTileY(), false, false)) ||
                            (theOtherWorker != NULL && theOtherWorker->CanGather(theTarget, theTarget->GetTileX(), theTarget->GetTileY(), false, false))) {
                            // DEVIATION (mods): asked where Empire Earth's text of this function asks it (ee/EEModEvents.h)
                            if (gModHandlers[kModEventCanGather] != NULL && !EEModAskCanGather(thePlayer, theTarget, true))
                                theMessage = new EEMPathTo(inX, inY, inFacing, !theControl, inIsRotating, theShift, false);
                            else if (theOwner != thePlayer)
                                theMessage = new EEMGatherResource(theTarget->GetUnitID(), theShift);
                            else if (theFlag && theClass->IsLandBuilding() && theTarget->GetHitPoints() < theTarget->GetStats()->GetMaxHitPoints())
                                theMessage = new EEMRepairUnit(theTarget->GetUnitID(), theShift);
                            else if (theClass->IsLandBuilding()) {
                                if (theGroup->GetNumUnits() > 1 && theTarget->GetUnitClass()->GetUnitType() == kUnitTypeFarm)
                                    EEGetFarmDropSites(theTarget->GetComplexUnit(), theFarmers);
                                if (theFarmers.size() == 1)
                                {
                                    EEUnit* theFarmer = theFarmers[0];
                                    theMessage = new EEMSmartFarmers(theFarmer->GetUnitID(), theShift);
                                }
                                else
                                    theMessage = new EEMGatherResource(theTarget->GetUnitID(), theShift);
                            }
                        } else if (theOwner != thePlayer && thePlayer->GetEnemy(theOwner->GetPlayerID()) != 0) {
                            if (theTarget->GetResourceType() != kResourceNone && theTarget->GetPlayer()->GetPlayerID() == 0 && theTarget->GetResourceAmount() > 0 &&
                                (!theCanDrop || theTarget->GetUnitClass()->GetAnimalID() == 1000)) {
                                if (!theFlag && theTarget->GetUnitClass()->GetAnimalID() == 1000) {
                                    if (EEGetFirstSelectedUnit(theSelected)) {
                                        EEUnitClass* theSelectedClass = theSelected->GetUnitClass();
                                        if (theSelectedClass->GetUnitType() == kUnitTypeAirport ||
                                            ((theSelectedClass->IsAirBase() && !theSelectedClass->IsLandBuilding()) &&   // DEVIATION (AoC as a mod): a carrier, an air base that is not a land building (the original named the units or categories)
                                             theTarget->GetUnitClass()->GetFamily() != kUnitFamilyFish))
                                            theMessage = new EEMSetRallyGoal(theSelected->GetUnitID(), GE2DPoint(inX, inY), theTarget->GetUnitID(), theShift);
                                        else
                                            theMessage = new EEMPathTo(inX, inY, inFacing, !theControl, inIsRotating, theShift, false);
                                    }
                                } else
                                    theMessage = new EEMGatherResource(theTarget->GetUnitID(), theShift);
                            } else if (theTarget->GetHitPoints() > 0)
                                theMessage = new EEMAttackUnit(theTarget->GetUnitID(), theShift, false);
                            else
                                theMessage = new EEMPathTo(inX, inY, inFacing, !theControl, inIsRotating, theShift, false);
                        } else if (EEGetFirstSelectedUnit(theSelected) && theSelected != NULL && theSelected->GetUnitClass()->GetIsMedic() &&
                                   theTarget->GetHitPoints() > 0 && theSelected->GetTileNode() != NULL && theTarget->GetTileNode() != NULL &&
                                   EECanHeal(theSelected->GetComplexUnit(), theTarget->GetComplexUnit())) {
                            theMessage = new EEMHealUnit(theTarget->GetUnitID());
                        } else if (theOwner == thePlayer) {
                            if (theFlag && theClass->IsLandBuilding() && theTarget->GetHitPoints() < theTarget->GetStats()->mMaxHitPoints)
                                theMessage = new EEMRepairUnit(theTarget->GetUnitID(), theShift);
                            else if (theClass->IsDropSite() ||
                                     ((theClass->GetUnitType() == kUnitTypeDock || theClass->GetUnitType() == kUnitTypeNavyYard) && theGroup->CountUnitsOfKind(3) < theCount)) {
                                if (theClass->GetUnitType() != kUnitTypeGranaryImproved && theClass->GetUnitType() != kUnitTypeGranary)
                                    theMessage = new EEMDropoffResource(theTarget->GetUnitID());
                                else
                                    theMessage = new EEMSmartFarmers(theTarget->GetUnitID(), theShift);
                            } else {
                                unsigned long theLoad = 0;
                                if ((theGroupFlags & kUnitKindHelicopterTransport) == kUnitKindHelicopterTransport)
                                    theLoad = 0x80;
                                else if ((theGroupFlags & kUnitKindLandTransport) == kUnitKindLandTransport)
                                    theLoad = 0x100;
                                else if ((theGroupFlags & kUnitKindNavalTransport) == kUnitKindNavalTransport)
                                    theLoad = 0x200;
                                else if ((theGroupFlags & kUnitKindSpaceTransport) == kUnitKindSpaceTransport)
                                    theLoad = 0x10000;
                                else if ((theGroupFlags & kUnitKindFortress) == kUnitKindFortress)
                                    theLoad = 0x4000;
                                if (theLoad != 0)
                                    theMessage = this->CreateLoadTransportMessage(theGroup, theLoad, theTarget->GetUnitID());
                                else if (theClass->IsTransport() && theTarget->GetTileNode() != NULL && theTarget->GetComplexUnit()->GetIsBuilt())
                                    theMessage = new EEMLoadTransport(theTarget->GetUnitID(), -1, 0);
                                else if (theClass->GetUnitType() == kUnitTypePathPoint)
                                    theMoveTo = true;
                                else if (theClass->IsAirBase())
                                    theMessage = new EEMReturnToBase(theTarget->GetUnitID(), theShift);
                                else if (theGroup->Contains(theTarget->GetComplexUnit()) && inMove)
                                    theMoveTo = true;
                                else {
                                    float x, y;
                                    if (theTarget->GetComplexUnit() != NULL) {
                                        x = theTarget->GetComplexUnit()->GetPhysicalModel().GetLocation().GetX();
                                        y = theTarget->GetComplexUnit()->GetPhysicalModel().GetLocation().GetY();
                                    } else {
                                        x = theTarget->GetTileX() + 0.5f;
                                        y = theTarget->GetTileY() + 0.5f;
                                    }
                                    if (!::gWorld.GetMap()->GetTerrainMesh().GetIsValidTile((unsigned long)(long)x, (unsigned long)(long)y)) {
                                        x = theTarget->GetTileX() + 0.5f;
                                        y = theTarget->GetTileY() + 0.5f;
                                    }
                                    theMessage = new EEMPathTo(x, y, inFacing, !theControl, inIsRotating, theShift, false);
                                }
                            }
                        } else {
                            float x, y;
                            if (theTarget->GetComplexUnit() != NULL) {
                                x = theTarget->GetComplexUnit()->GetPhysicalModel().GetLocation().GetX();
                                y = theTarget->GetComplexUnit()->GetPhysicalModel().GetLocation().GetY();
                            } else {
                                x = theTarget->GetTileX() + 0.5f;
                                y = theTarget->GetTileY() + 0.5f;
                            }
                            theMessage = new EEMPathTo(x, y, inFacing, !theControl, inIsRotating, theShift, false);
                        }
                    }
                } else if (inMove)
                    theMoveTo = true;
            }
            if (theMoveTo)
                theMessage = new EEMPathTo(inX, inY, inFacing, !theControl, inIsRotating, theShift, false);
        } else if (inMove)
            theMessage = new EEMPathTo(inX, inY, inFacing, !theControl, inIsRotating, theShift, inForceMove);
        EEGraphicEffect* theGraphicEffect;
        if (theTarget != NULL && (theTarget->GetHitPoints() > 0 ||
            (theTarget->GetResourceAmount() != 0 && theTarget->GetUnitClass()->GetCategory() != kUnitCategoryLandCitizen && theTarget->GetUnitClass()->GetCategory() != kUnitCategoryNavalCitizen)))
            theGraphicEffect = EEGraphicEffect::Get(kGraphicEffectCommandConfirmationMouseClickUnit);
        else
            theGraphicEffect = EEGraphicEffect::Get(kGraphicEffectCommandConfirmationMouseClickNoUnit);
        theLocation.SetX(inX);
        theLocation.SetY(inY);
        if (::gWorld.GetMap()->GetTerrainMesh().GetIsValidTile((unsigned long)(long)inX, (unsigned long)(long)inY))
            theLocation.SetZ(::gWorld.GetMap()->GetTerrainMesh().GetMeshZ(inX, inY));
        else
            theLocation.SetZ(0.0f);
        if (theLocation.GetZ() < 0.0f)
            theLocation.SetZ(0.0f);
        gEffectManager->CreateEffect(theTarget, theLocation, theGraphicEffect, &theHandle, 0);
        EEEffect* theEffect = gEffectManager->GetEffect(theHandle);
        theEffect->SetIsLocalOnly(true);
        theEffect->SetPlayer(thePlayer->GetPlayerID());
        theEffect->SetIsSaved(false);
        if (theTarget != NULL)
            theTarget->Dereference();
        if (theMessage != NULL) {
            this->SetMessage(theMessage);
            gUserInterface->PostAction(this);
        }
    }
}
