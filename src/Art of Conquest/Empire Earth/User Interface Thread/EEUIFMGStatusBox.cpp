// Art of Conquest's functions of Empire Earth/User Interface Thread/EEUIFMGStatusBox.cpp (tools/game_switch.py): the
// main group's status box with its two small status bars (the archers' and garrisons' power bars) and the market
// trade buttons' helpers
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
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMessage.h"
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
#include "ee/EEUIBUpgrade.h"
#include "ee/EEUIFMGAttribute.h"
#include "ee/EEUICPortrait.h"
#include "lle/UIBitmap.h"
#include "lle/UIStatusBar.h"
#include "ee/EEUIFMGStatusBar.h"
#include "ee/EEUIFMGStatusBox.h"
#include "ee/EEStringIDs.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads
long EEGetTradePrice(EEPlayer* inPlayer, long inResource, unsigned char inBuy);  // 0x23cc42 (EEMessage.cpp's)
extern EE_DATA bool& gUsingCarbon;  // Existing EERandomMapClass global; selected-unit resource icon variant
extern EE_DATA unsigned long& gTexturePixelDepth;    // 0x5308b4

// the attribute icon cells of the three unit-improvement textures (provisional names): the cell's texture rectangle
// corners, the bitmap's texture size and whether it is in texture 3 (0x26c4fe)
struct EEUIFMGIconCell {
    // 0x26ad5f (out of line after the init chains: the table's last elements call it)
    EEUIFMGIconCell(long inIndex, const GE2DPoint& inTopLeft, const GE2DPoint& inBottomRight, long inWidth,
                    long inHeight, bool inFlag)
        : mIndex(inIndex), mTopLeft(inTopLeft), mBottomRight(inBottomRight), mWidth(inWidth), mHeight(inHeight),
          mFlag(inFlag) {}

    long mIndex;                            // +0x00 (the index into sIconBitmaps)
    GE2DPoint mTopLeft;                     // +0x04
    GE2DPoint mBottomRight;                 // +0x0c
    long mWidth;                            // +0x14
    long mHeight;                           // +0x18
    bool mFlag;                             // +0x1c
};

// one loaded icon (0x14 bytes) (provisional name)
struct EEUIFMGIconBitmap {
    GERectangle mRectangle;                 // +0x00 the texture rectangle
    GEBitmap* mBitmap;                      // +0x10
};

extern EE_DATA GEColor kStatusColor1;       // 0x5652e0
extern EE_DATA GEColor kStatusColor2;       // 0x5652d0
extern EE_DATA GEColor kStatusColor3;       // 0x5652c0
extern EEUIFMGIconCell sIconCells[];        // 0x564890
extern bool sIconsLoaded;                   // 0x5652ec

// Existing pooled empty byte string, original reference26b6d9; no equal-content alias.
extern EE_DATA char gEmptyString[];

// FUNCTION: EXE 0x66b593
// Fills the status box for a unit: name (gate lock state), civilization, hit point / power / flight / garrison
// bars, the improvable attribute buttons and the background panels; clears it without a unit
void EEUIFMGStatusBox::Fill(EEUnit* inUnit)
{
    UWideString theText(0x100);
    UWideString theSuffix;
    this->mAttributeCount = 0;
    this->mIsResourceShown = false;
    this->mC84->SetDisplayMode(kDisplayModeHidden);
    EEUIBUpgrade* theA = static_cast<EEUIBUpgrade*>(this->mC84);
    if (theA->mNumQueued != 0)
        theA->SetDirty(true);
    theA->mNumQueued = 0;
    this->mC88->SetDisplayMode(kDisplayModeHidden);
    EEUIBUpgrade* theB = static_cast<EEUIBUpgrade*>(this->mC88);
    if (theB->mNumQueued != 0)
        theB->SetDirty(true);
    theB->mNumQueued = 0;
    if (this->mCA8 != NULL) {
        this->mCA8->SetDisplayMode(kDisplayModeHidden);
        EEUIBUpgrade* theC = static_cast<EEUIBUpgrade*>(this->mCA8);
        if (theC->mNumQueued != 0)
            theC->SetDirty(true);
        theC->mNumQueued = 0;
    }
    if (this->mCAC != NULL) {
        this->mCAC->SetDisplayMode(kDisplayModeHidden);
        EEUIBUpgrade* theD = static_cast<EEUIBUpgrade*>(this->mCAC);
        if (theD->mNumQueued != 0)
            theD->SetDirty(true);
        theD->mNumQueued = 0;
    }
    this->mC8C->SetDisplayMode(kDisplayModeHidden);
    this->mC90->SetDisplayMode(kDisplayModeHidden);
    if (this->mC94 != NULL)
        this->mC94->SetDisplayMode(kDisplayModeHidden);
    this->mC98->SetDisplayMode(kDisplayModeHidden);
    for (long i = 0; i < 9; i++) {
        this->mIcons[i]->SetDisplayMode(kDisplayModeHidden);
        this->mLabels[i]->SetDisplayMode(kDisplayModeHidden);
    }
    if (inUnit != NULL) {
        EEUnitClass* theClass = inUnit->GetUnitClass();
        EEUnitClassUpgrade* theStats = inUnit->mStats;
        if (theStats->mName == gEmptyString)
            gResource->GetString(theClass->mNameStringID, theText);
        else
            theText = inUnit->mStats->mName;
        if (inUnit->mUnitClass->mCategory == kUnitCategoryGate) {
            if (inUnit->mComplexUnit->mIsLocked)
                gResource->GetString(IDS_MSG_LOCKED, theSuffix);
            else
                gResource->GetString(IDS_MSG_UNLOCKED, theSuffix);
            theText += theSuffix;
        }
        static_cast<UITextLabel*>(this->mC90)->SetText(theText);
        this->mC90->SetDisplayMode(kDisplayModeShown);
        if (this->mC94 != NULL) {
            theText = inUnit->mPlayer->mCivilization.mName;
            static_cast<UITextLabel*>(this->mC94)->SetText(theText);
            this->mC94->SetDisplayMode(kDisplayModeShown);
        }
        if (theClass->mHitPoints > 0 && theClass->mCategory != kUnitCategoryResource) {
            static_cast<EEUIFMGStatusBar*>(this->mC84)->SetIconBitmap(EEUIFMGStatusBox::sIconBitmaps[24].mBitmap, EEUIFMGStatusBox::sIconBitmaps[24].mRectangle);
            static_cast<EEUIFMGStatusBar*>(this->mC84)->mBar->SetRange(0, theStats->mMaxHitPoints);
            static_cast<EEUIFMGStatusBar*>(this->mC84)->mBar->SetCurrentRangeValue(inUnit->mHitPoints);
            static_cast<EEUIFMGStatusBar*>(this->mC84)->SetDirty(true);
            static_cast<EEUIFMGStatusBar*>(this->mC84)->mAttribute = kImprovementHitPoints;
            static_cast<EEUIFMGStatusBar*>(this->mC84)->SetDisplayMode(kDisplayModeShown);
        }
        if (theClass->mAttack > 0 && theClass->mCategory != kUnitCategoryNavalCitizen) {
            this->mAttributes[0] = this->mAttributeCount;
            EEUIFMGStatusBox::sIconBitmaps[0].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[0].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            EEUIFMGStatusBox::sIconBitmaps[1].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[1].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetNormalBitmap(EEUIFMGStatusBox::sIconBitmaps[0].mBitmap);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetPressedBitmap(EEUIFMGStatusBox::sIconBitmaps[1].mBitmap);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->mAttribute = kImprovementAttack;
            EEUIFMGAttribute* theIcon = static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount]);
            if (theIcon->mNumQueued != 0)
                theIcon->SetDirty(true);
            theIcon->mNumQueued = 0;
            this->mIcons[this->mAttributeCount]->SetDisplayMode(kDisplayModeShown);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->mCostLabel = static_cast<UITextLabel*>(this->mLabels[this->mAttributeCount]);
            this->mAttributeCount++;
        } else {
            this->mAttributes[0] = -1;
        }
        if (theClass->mUpgradesRange == true) {
            this->mAttributes[1] = this->mAttributeCount;
            EEUIFMGStatusBox::sIconBitmaps[2].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[2].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            EEUIFMGStatusBox::sIconBitmaps[3].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[3].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetNormalBitmap(EEUIFMGStatusBox::sIconBitmaps[2].mBitmap);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetPressedBitmap(EEUIFMGStatusBox::sIconBitmaps[3].mBitmap);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->mAttribute = kImprovementRange;
            EEUIFMGAttribute* theIcon = static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount]);
            if (theIcon->mNumQueued != 0)
                theIcon->SetDirty(true);
            theIcon->mNumQueued = 0;
            this->mIcons[this->mAttributeCount]->SetDisplayMode(kDisplayModeShown);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->mCostLabel = static_cast<UITextLabel*>(this->mLabels[this->mAttributeCount]);
            this->mAttributeCount++;
        } else {
            this->mAttributes[1] = -1;
        }
        if (theClass->mMaxVelocity > 0.0f) {
            this->mAttributes[2] = this->mAttributeCount;
            EEUIFMGStatusBox::sIconBitmaps[4].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[4].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            EEUIFMGStatusBox::sIconBitmaps[5].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[5].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetNormalBitmap(EEUIFMGStatusBox::sIconBitmaps[4].mBitmap);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetPressedBitmap(EEUIFMGStatusBox::sIconBitmaps[5].mBitmap);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->mAttribute = kImprovementSpeed;
            EEUIFMGAttribute* theIcon = static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount]);
            if (theIcon->mNumQueued != 0)
                theIcon->SetDirty(true);
            theIcon->mNumQueued = 0;
            this->mIcons[this->mAttributeCount]->SetDisplayMode(kDisplayModeShown);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->mCostLabel = static_cast<UITextLabel*>(this->mLabels[this->mAttributeCount]);
            this->mAttributeCount++;
        } else {
            this->mAttributes[2] = -1;
        }
        if (theClass->mUpgradesAreaEffect) {
            this->mAttributes[3] = this->mAttributeCount;
            EEUIFMGStatusBox::sIconBitmaps[6].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[6].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            EEUIFMGStatusBox::sIconBitmaps[7].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[7].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetNormalBitmap(EEUIFMGStatusBox::sIconBitmaps[6].mBitmap);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetPressedBitmap(EEUIFMGStatusBox::sIconBitmaps[7].mBitmap);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->mAttribute = kImprovementAreaEffect;
            EEUIFMGAttribute* theIcon = static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount]);
            if (theIcon->mNumQueued != 0)
                theIcon->SetDirty(true);
            theIcon->mNumQueued = 0;
            this->mIcons[this->mAttributeCount]->SetDisplayMode(kDisplayModeShown);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->mCostLabel = static_cast<UITextLabel*>(this->mLabels[this->mAttributeCount]);
            this->mAttributeCount++;
        } else {
            this->mAttributes[3] = -1;
        }
        if (theClass->mUpgradesRepair) {
            this->mAttributes[10] = this->mAttributeCount;
            EEUIFMGStatusBox::sIconBitmaps[20].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[20].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            EEUIFMGStatusBox::sIconBitmaps[21].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[21].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetNormalBitmap(EEUIFMGStatusBox::sIconBitmaps[20].mBitmap);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetPressedBitmap(EEUIFMGStatusBox::sIconBitmaps[21].mBitmap);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->mAttribute = kImprovementRepair;
            EEUIFMGAttribute* theIcon = static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount]);
            if (theIcon->mNumQueued != 0)
                theIcon->SetDirty(true);
            theIcon->mNumQueued = 0;
            this->mIcons[this->mAttributeCount]->SetDisplayMode(kDisplayModeShown);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->mCostLabel = static_cast<UITextLabel*>(this->mLabels[this->mAttributeCount]);
            this->mAttributeCount++;
        } else {
            this->mAttributes[10] = -1;
        }
        this->mAttributes[11] = -1;
        this->FillArmorAttributes(inUnit);
        if (theClass->mTransportCapacity > 0 &&
            (gWorld.GetCurrentPlayer() == inUnit->mPlayer ||
             inUnit->mPlayer->mEnemies[gWorld.GetCurrentPlayer()->mPlayerID] == 0)) {
            this->mAttributes[12] = this->mAttributeCount;
            EEUIFMGStatusBox::sIconBitmaps[46].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[46].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            EEUIFMGStatusBox::sIconBitmaps[47].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[47].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetNormalBitmap(EEUIFMGStatusBox::sIconBitmaps[46].mBitmap);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetPressedBitmap(EEUIFMGStatusBox::sIconBitmaps[47].mBitmap);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->mAttribute = kImprovementTransport;
            EEUIFMGAttribute* theIcon = static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount]);
            if (theIcon->mNumQueued != 0)
                theIcon->SetDirty(true);
            theIcon->mNumQueued = 0;
            this->mIcons[this->mAttributeCount]->SetDisplayMode(kDisplayModeShown);
            static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->mCostLabel = static_cast<UITextLabel*>(this->mLabels[this->mAttributeCount]);
            this->mAttributeCount++;
        } else {
            this->mAttributes[12] = -1;
        }
        this->mC8C->SetDisplayMode(kDisplayModeShown);
        static_cast<EEUICPortrait*>(this->mC8C)->SetUnit(inUnit);
        EEComplexUnit* theUnit = inUnit->mComplexUnit;
        if (theUnit != NULL) {
            if (theClass->mFlightTime > 0 && theClass->mCategory != kUnitCategoryAirAnimal) {
                static_cast<EEUIFMGStatusBar*>(this->mC88)->SetIconBitmap(EEUIFMGStatusBox::sIconBitmaps[26].mBitmap, EEUIFMGStatusBox::sIconBitmaps[26].mRectangle);
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mBar->SetStatusBarColor(kStatusColor3);
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mBar->SetRange(0, theStats->mFlightTime / 1000);
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mBar->SetCurrentRangeValue(theUnit->mFlightTime / 1000);
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mAttribute = kImprovementFlightTimeOrPower;
                static_cast<EEUIFMGStatusBar*>(this->mC88)->SetDisplayMode(kDisplayModeShown);
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mEnabled = true;
            } else if (theStats->mPower > 0) {
                EEUIFMGStatusBar* theBar;
                if (this->mCA8 != NULL && this->mCAC != NULL) {
                    if (inUnit->mUnitClass->mUnitType == kUnitTypeArch03SimpleBowmanFlaming || inUnit->mUnitClass->mUnitType == kUnitTypeArch05CompositeBowFlaming ||
                        inUnit->mUnitClass->mUnitType == kUnitTypeArch06LongBowFlaming || inUnit->mUnitClass->mUnitType == kUnitTypeCav07RoyalCuirassierSword)
                        theBar = static_cast<EEUIFMGStatusBar*>(this->mCAC);
                    else if (theClass->mGarrisonCapacity > 0 &&
                             (gWorld.GetCurrentPlayer() == inUnit->mPlayer ||
                              inUnit->mPlayer->mEnemies[gWorld.GetCurrentPlayer()->mPlayerID] == 0))
                        theBar = static_cast<EEUIFMGStatusBar*>(this->mCA8);
                    else
                        theBar = static_cast<EEUIFMGStatusBar*>(this->mC88);
                } else {
                    theBar = static_cast<EEUIFMGStatusBar*>(this->mC88);
                }
                theBar->SetIconBitmap(EEUIFMGStatusBox::sIconBitmaps[42].mBitmap, EEUIFMGStatusBox::sIconBitmaps[42].mRectangle);
                theBar->mBar->SetStatusBarColor(kStatusColor1);
                theBar->mBar->SetRange(0, theStats->mPower);
                theBar->mBar->SetCurrentRangeValue(theUnit->mPower);
                theBar->SetAttribute(kImprovementFlightTimeOrPower);
                theBar->SetDisplayMode(kDisplayModeShown);
                theBar->mEnabled = true;
                theBar->SetStringTableID(IDS_IMPROVEMENT_GARRISON);
            }
            if (theClass->mGarrisonCapacity > 0 &&
                (gWorld.GetCurrentPlayer() == inUnit->mPlayer ||
                 inUnit->mPlayer->mEnemies[gWorld.GetCurrentPlayer()->mPlayerID] == 0)) {
                static_cast<EEUIFMGStatusBar*>(this->mC88)->SetIconBitmap(EEUIFMGStatusBox::sIconBitmaps[44].mBitmap, EEUIFMGStatusBox::sIconBitmaps[44].mRectangle);
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mBar->SetStatusBarColor(kStatusColor2);
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mBar->SetRange(0, theClass->mGarrisonCapacity);
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mBar->SetCurrentRangeValue(theUnit->mGarrisonCount);
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mAttribute = kImprovementTransport;
                static_cast<EEUIFMGStatusBar*>(this->mC88)->SetDisplayMode(kDisplayModeShown);
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mEnabled = false;
                static_cast<EEUIFMGStatusBar*>(this->mC88)->SetStringTableID(IDS_IMPROVEMENT_GARRISON);
            }
        }
        if (static_cast<unsigned long>(this->mAttributeCount) > 9)

            ESVerify(__FILE__, 708, "this->mAttributeCount <= keeuifmgsbMaxAttributes");
        for (unsigned long j = this->mAttributeCount; j < 5; j++) {
            this->mIcons[j]->SetDisplayMode(kDisplayModeHidden);
            this->mLabels[j]->SetDisplayMode(kDisplayModeHidden);
            static_cast<EEUIBUpgrade*>(this->mIcons[j])->mCostLabel = NULL;
        }
        this->Refresh(inUnit);
    }
    if (!gWorld.mInCinematic) {
        UIBackground* theBackground;
        if (inUnit == NULL) {
            theBackground = gUIManager->GetMainGameForm()->GetBackgroundByID(100);
            if (theBackground != NULL)
                theBackground->SetVisibility(false);
            theBackground = gUIManager->GetMainGameForm()->GetBackgroundByID(111);
            if (theBackground != NULL)
                theBackground->SetVisibility(false);
            theBackground = gUIManager->GetMainGameForm()->GetBackgroundByID(112);
            if (theBackground != NULL)
                theBackground->SetVisibility(false);
            theBackground = gUIManager->GetMainGameForm()->GetBackgroundByID(113);
            if (theBackground != NULL)
                theBackground->SetVisibility(false);
            theBackground = gUIManager->GetMainGameForm()->GetBackgroundByID(124);
            if (theBackground != NULL)
                theBackground->SetVisibility(true);
            static_cast<EEUICPortrait*>(this->mC8C)->SetUnit(NULL);
        } else {
            theBackground = gUIManager->GetMainGameForm()->GetBackgroundByID(100);
            if (theBackground != NULL)
                theBackground->SetVisibility(true);
            theBackground = gUIManager->GetMainGameForm()->GetBackgroundByID(111);
            if (theBackground != NULL)
                theBackground->SetVisibility(true);
            theBackground = gUIManager->GetMainGameForm()->GetBackgroundByID(112);
            if (theBackground != NULL)
                theBackground->SetVisibility(true);
            theBackground = gUIManager->GetMainGameForm()->GetBackgroundByID(113);
            if (theBackground != NULL)
                theBackground->SetVisibility(true);
            theBackground = gUIManager->GetMainGameForm()->GetBackgroundByID(124);
            if (theBackground != NULL)
                theBackground->SetVisibility(true);
        }
    }
}

// FUNCTION: EXE 0x66cbe1
// Refreshes the status box texts for the unit: name, civilization, hit points, attributes, cargo, flight time
// or power, garrison, and the resource it carries
void EEUIFMGStatusBox::Refresh(EEUnit* inUnit)
{
    UWideString theText;
    UWideString theSuffix;
    EEUnitClass* theClass = inUnit->GetUnitClass();
    EEUnitClassUpgrade* theStats = inUnit->GetStats();
    if (theStats->mName == "")
        gResource->GetString(theClass->mNameStringID, theText);
    else
        theText = inUnit->GetStats()->mName;
    if (inUnit->GetUnitClass()->mCategory == kUnitCategoryGate) {
        if (inUnit->mComplexUnit->mIsLocked)
            gResource->GetString(IDS_MSG_LOCKED, theSuffix);
        else
            gResource->GetString(IDS_MSG_UNLOCKED, theSuffix);
        theText += theSuffix;
    }
    if (!(static_cast<UITextLabel*>(this->mC90)->GetText(0) == theText))
        static_cast<UITextLabel*>(this->mC90)->SetText(theText);
    if (this->mC94 != NULL) {
        theText = inUnit->GetPlayer()->mCivilization.mName;
        if (!(static_cast<UITextLabel*>(this->mC94)->GetText(0) == theText))
            static_cast<UITextLabel*>(this->mC94)->SetText(theText);
    }
    this->UpdateArmorTexts(inUnit);
    if (theClass->mHitPoints > 0) {
        sprintf(theText, "%ld/%ld", (long)((float)inUnit->GetHitPoints() + 0.5f),
                (long)((float)theStats->mMaxHitPoints + 0.5f));
        if (theText != static_cast<EEUIFMGStatusBar*>(this->mC84)->GetValueText()) {
            static_cast<EEUIFMGStatusBar*>(this->mC84)->mValue->SetText(theText);
            static_cast<EEUIFMGStatusBar*>(this->mC84)->mBar->SetCurrentRangeValue(inUnit->GetHitPoints());
        }
        float theBonus = theStats->mMaxHitPoints - theStats->mUnitClass->mHitPoints;
        sprintf(theText, "+ %ld", theBonus >= 0.0f ? (long)(theBonus + 0.5f) : 0);
        if (theText != static_cast<EEUIFMGStatusBar*>(this->mC84)->GetValue2Text()) {
            static_cast<EEUIFMGStatusBar*>(this->mC84)->mValue2->SetText(theText);
            static_cast<EEUIFMGStatusBar*>(this->mC84)->mBar->SetRange(0, theStats->mMaxHitPoints);
            static_cast<EEUIFMGStatusBar*>(this->mC84)->mBar->SetCurrentRangeValue(inUnit->GetHitPoints());
        }
        static_cast<EEUIBUpgrade*>(this->mC84)->UpdateCost(theText);
    }
    long theIndex;
    if ((theIndex = this->mAttributes[0]) != -1) {
        float theAdjustment = theStats->GetAttack() < (float)theClass->mAttack ? -0.0001f : 0.0001f;
        float theValue = (theStats->mAttack - (float)theStats->mUnitClass->mAttack) + theAdjustment;
        this->GetAttributeText((float)theClass->mAttack, theValue, theText);
        static_cast<EEUIBUpgrade*>(this->mIcons[theIndex])->UpdateCost(theText);
    }
    if ((theIndex = this->mAttributes[1]) != -1) {
        float theAdjustment = theStats->GetRange() < theClass->GetRange() ? -0.0001f : 0.0001f;
        float theValue = (theStats->mRange - theStats->mUnitClass->GetRange()) + theAdjustment;
        this->GetAttributeText(theClass->GetRange(), theValue, theText);
        static_cast<EEUIBUpgrade*>(this->mIcons[theIndex])->UpdateCost(theText);
    }
    if ((theIndex = this->mAttributes[2]) != -1) {
        float theAdjustment = theStats->GetMaxVelocity() < theClass->GetMaxVelocity() ? -0.0001f : 0.0001f;
        float theValue = (theStats->mMaxVelocity - theStats->mUnitClass->GetMaxVelocity()) * 20.0f + theAdjustment;
        this->GetAttributeText(theClass->GetMaxVelocity() * 20.0f + 0.0001f, theValue, theText);
        static_cast<EEUIBUpgrade*>(this->mIcons[theIndex])->UpdateCost(theText);
    }
    if ((theIndex = this->mAttributes[3]) != -1) {
        float theAdjustment = theStats->GetAreaEffect() < theClass->GetAreaEffect() ? -0.0001f : 0.0001f;
        float theValue = (theStats->mAreaEffect - theStats->mUnitClass->GetAreaEffect()) * 10.0f + theAdjustment;
        this->GetAttributeText(theClass->mAreaEffect * 10.0f + 0.0001f, theValue, theText);
        static_cast<EEUIBUpgrade*>(this->mIcons[theIndex])->UpdateCost(theText);
    }
    if ((theIndex = this->mAttributes[10]) != -1) {
        this->GetAttributeText((float)theClass->mRepairRate, (float)(theStats->mRepairRate - theStats->mUnitClass->mRepairRate), theText);
        static_cast<EEUIBUpgrade*>(this->mIcons[theIndex])->UpdateCost(theText);
    }
    static_cast<EEUICPortrait*>(this->mC8C)->Update();
    EEComplexUnit* theUnit = inUnit->mComplexUnit;
    if (theUnit != NULL) {
        if ((theIndex = this->mAttributes[12]) != -1) {
            unsigned long theAmount = theUnit->GetUnitClass()->mTransportCapacity - theUnit->mCargoRoom;
            sprintf(theText, "%ld/%ld", (long)((float)theAmount + 0.5f), (long)((float)theClass->mTransportCapacity + 0.5f));
            static_cast<EEUIBUpgrade*>(this->mIcons[theIndex])->UpdateCost(theText);
        }
        if (theClass->mFlightTime > 0) {
            sprintf(theText, "%ld/%ld", (long)((float)(theUnit->mFlightTime / 1000) + 0.5f),
                    (long)((float)(theStats->mFlightTime / 1000) + 0.5f));
            if (theText != static_cast<EEUIFMGStatusBar*>(this->mC88)->GetValueText()) {
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mValue->SetText(theText);
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mBar->SetCurrentRangeValue(theUnit->mFlightTime / 1000);
            }
            float theBonus = (theStats->mFlightTime - theStats->mUnitClass->mFlightTime) / 1000;
            sprintf(theText, "+ %ld", theBonus >= 0.0f ? (long)(theBonus + 0.5f) : 0);
            if (theText != static_cast<EEUIFMGStatusBar*>(this->mC88)->GetValue2Text()) {
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mValue2->SetText(theText);
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mBar->SetRange(0, theStats->mFlightTime / 1000);
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mBar->SetCurrentRangeValue(theUnit->mFlightTime / 1000);
            }
            static_cast<EEUIBUpgrade*>(this->mC88)->UpdateCost(theText);
        } else if (theStats->mPower > 0) {
            sprintf(theText, "%ld/%ld", (long)((float)theUnit->mPower + 0.5f),
                    (long)((float)theStats->mPower + 0.5f));
            EEUIFMGStatusBar* theBar;
            if (this->mCA8 != NULL && this->mCAC != NULL) {
                unsigned long theType = inUnit->mUnitClass->mUnitType;
                if (theType == kUnitTypeArch03SimpleBowmanFlaming || theType == kUnitTypeArch05CompositeBowFlaming || theType == kUnitTypeArch06LongBowFlaming || theType == kUnitTypeCav07RoyalCuirassierSword)
                    theBar = static_cast<EEUIFMGStatusBar*>(this->mCAC);
                else if (theClass->mGarrisonCapacity > 0)
                    theBar = static_cast<EEUIFMGStatusBar*>(this->mCA8);
                else
                    theBar = static_cast<EEUIFMGStatusBar*>(this->mC88);
            } else {
                theBar = static_cast<EEUIFMGStatusBar*>(this->mC88);
            }
            if (theText != theBar->GetValueText()) {
                theBar->mValue->SetText(theText);
                theBar->mBar->SetCurrentRangeValue(theUnit->mPower);
            }
            float theBonus = theStats->mPower - theStats->mUnitClass->mPower;
            sprintf(theText, "+ %ld", theBonus >= 0.0f ? (long)(theBonus + 0.5f) : 0);
            if (theText != theBar->GetValue2Text()) {
                theBar->mValue2->SetText(theText);
                theBar->mBar->SetRange(0, theStats->mPower);
                theBar->mBar->SetCurrentRangeValue(theUnit->mPower);
            }
            theBar->UpdateCost(theText);
        }
        if (theClass->mGarrisonCapacity > 0) {
            sprintf(theText, "%ld/%ld", (long)((float)theUnit->mGarrisonCount + 0.5f),
                    (long)((float)theUnit->GetUnitClass()->mGarrisonCapacity + 0.5f));
            if (theText != static_cast<EEUIFMGStatusBar*>(this->mC88)->GetValueText()) {
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mValue->SetText(theText);
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mBar->SetCurrentRangeValue(theUnit->mGarrisonCount);
            }
            theText = "";
            if (theText != static_cast<EEUIFMGStatusBar*>(this->mC88)->GetValue2Text()) {
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mValue2->SetText(theText);
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mBar->SetRange(0, theUnit->GetUnitClass()->mGarrisonCapacity);
                static_cast<EEUIFMGStatusBar*>(this->mC88)->mBar->SetCurrentRangeValue(theUnit->mGarrisonCount);
            }
            static_cast<EEUIBUpgrade*>(this->mC88)->UpdateCost(theText);
        }
    }
    if (inUnit->mResourceType != kResourceNone && inUnit->mResourceType != kResourceAny && inUnit->mResourceAmount > 0) {
        if (!this->mIsResourceShown) {
            static_cast<EEUIBUpgrade*>(this->mIcons[this->mAttributeCount])->mAttribute = kImprovementTransport;
            static_cast<EEUIBUpgrade*>(this->mIcons[this->mAttributeCount])->mCostLabel = static_cast<UITextLabel*>(this->mLabels[this->mAttributeCount]);
            this->mIcons[this->mAttributeCount]->SetDisplayMode(kDisplayModeShown);
            this->mLabels[this->mAttributeCount]->SetDisplayMode(kDisplayModeShown);
            this->mIsResourceShown = true;
        }
        switch (inUnit->mResourceType) {
        case kResourceFood: {
            long theBitmap = 34;
            EEUIFMGStatusBox::sIconBitmaps[theBitmap].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[theBitmap].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            if (static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetNormalBitmap() != EEUIFMGStatusBox::sIconBitmaps[theBitmap].mBitmap)
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetNormalBitmap(EEUIFMGStatusBox::sIconBitmaps[theBitmap].mBitmap);
            if (static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetPressedBitmap() != EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mBitmap)
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetPressedBitmap(EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mBitmap);
            break;
        }
        case kResourceWood: {
            long theBitmap = 32;
            if (gUsingCarbon)
                theBitmap = 48;
            EEUIFMGStatusBox::sIconBitmaps[theBitmap].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[theBitmap].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            if (static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetNormalBitmap() != EEUIFMGStatusBox::sIconBitmaps[theBitmap].mBitmap)
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetNormalBitmap(EEUIFMGStatusBox::sIconBitmaps[theBitmap].mBitmap);
            if (static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetPressedBitmap() != EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mBitmap)
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetPressedBitmap(EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mBitmap);
            break;
        }
        case kResourceStone: {
            long theBitmap = 28;
            EEUIFMGStatusBox::sIconBitmaps[theBitmap].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[theBitmap].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            if (static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetNormalBitmap() != EEUIFMGStatusBox::sIconBitmaps[theBitmap].mBitmap)
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetNormalBitmap(EEUIFMGStatusBox::sIconBitmaps[theBitmap].mBitmap);
            if (static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetPressedBitmap() != EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mBitmap)
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetPressedBitmap(EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mBitmap);
            break;
        }
        case kResourceGold: {
            long theBitmap = 30;
            EEUIFMGStatusBox::sIconBitmaps[theBitmap].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[theBitmap].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            if (static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetNormalBitmap() != EEUIFMGStatusBox::sIconBitmaps[theBitmap].mBitmap)
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetNormalBitmap(EEUIFMGStatusBox::sIconBitmaps[theBitmap].mBitmap);
            if (static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetPressedBitmap() != EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mBitmap)
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetPressedBitmap(EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mBitmap);
            break;
        }
        case kResourceIron: {
            long theBitmap = 36;
            EEUIFMGStatusBox::sIconBitmaps[theBitmap].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[theBitmap].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mBitmap->ComputeStretchedCoordsAndScale(
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetIconRectangle(),
                EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mRectangle, this->mIcons[this->mAttributeCount]->GetScreenIndex());
            if (static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetNormalBitmap() != EEUIFMGStatusBox::sIconBitmaps[theBitmap].mBitmap)
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetNormalBitmap(EEUIFMGStatusBox::sIconBitmaps[theBitmap].mBitmap);
            if (static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->GetPressedBitmap() != EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mBitmap)
                static_cast<EEUIFMGAttribute*>(this->mIcons[this->mAttributeCount])->SetPressedBitmap(EEUIFMGStatusBox::sIconBitmaps[theBitmap + 1].mBitmap);
            break;
        }
        }
        if (inUnit->GetUnitClass()->mCategory == kUnitCategoryLandCitizen || inUnit->GetUnitClass()->mCategory == kUnitCategoryNavalCitizen)
            sprintf(theText, "%ld/%ld", (long)((float)inUnit->mResourceAmount + 0.5f), (long)((float)theStats->mCarryAmount + 0.5f));
        else
            sprintf(theText, "%ld", inUnit->mResourceAmount);
        static_cast<EEUIBUpgrade*>(this->mIcons[this->mAttributeCount])->UpdateCost(theText);
    } else if (this->mIsResourceShown) {
        this->mIcons[this->mAttributeCount]->SetDisplayMode(kDisplayModeHidden);
        this->mLabels[this->mAttributeCount]->SetDisplayMode(kDisplayModeHidden);
        this->mIsResourceShown = false;
    }
}

// FUNCTION: EXE 0x66ddb7
// Decodes a market button (0x5dc..0x5e3) into its resource and whether it sells; false for other buttons
bool EEDecodeTradeButton(unsigned long inButton, long& outResource, bool& outSell)
{
    if (inButton < 0x5dc || inButton > 0x5e3)
        return false;
    outSell = inButton > 0x5df;
    switch (inButton - 0x5dc) {
    case 0:
    case 4:
        outResource = 2;
        break;
    case 1:
    case 5:
        outResource = 3;
        break;
    case 2:
    case 6:
        outResource = 4;
        break;
    case 3:
    case 7:
        outResource = 6;
        break;
    }
    return true;
}

// FUNCTION: EXE 0x66de3b
// Tells whether the local player can make a market trade: 100 of the resource to sell, or the gold price to buy
// the cost first, then the current player re-read for the comparison
bool EECanAffordTrade(unsigned long inButton)
{
    long theResource;
    bool theSell;
    EEDecodeTradeButton(inButton, theResource, theSell);
    EEPlayer* thePlayer = gWorld.GetCurrentPlayer();
    bool theResult;
    if (theSell)
        theResult = thePlayer->mResourceCaps[theResource] >= 100;
    else {
        long theCost = EEGetTradePrice(thePlayer, theResource, 0);
        theResult = gWorld.GetCurrentPlayer()->mResourceCaps[kResourceGold] >= theCost;
    }
    return theResult;
}
