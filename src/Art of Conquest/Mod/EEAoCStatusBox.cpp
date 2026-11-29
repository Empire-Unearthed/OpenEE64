// EEAoCStatusBox: Art of Conquest's two attribute icons of the status box (new unit, not in the original game). Art
// of Conquest's build has them in its icon cells table and compiles none of this unit. The game's icon table holds 50
// in both games, Empire Earth's text loads the 48 of its cells table, and the module defines the game's marked
// EEUIFMGStatusBox::LoadIcons and UnloadIcons (ee/EEModOverride.h): the game's text, and the icons 48 and 49 with it
// (Art of Conquest's cells: the unit upgrades texture, 160,80 to 239,159, 80 by 80), which its texts of the box's
// Fill and Refresh show.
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
#include "ee/EEModOverride.h"   // EE_MOD_DECORATED

// one loaded icon (0x14 bytes), as EEUIFMGStatusBox.cpp defines it (each unit that touches the icons has it)
struct EEUIFMGIconBitmap {
    GERectangle mRectangle;                 // +0x00 the texture rectangle
    GEBitmap* mBitmap;                      // +0x10
};

// The game's own texts of the two (ee/EEModOverride.h: F$base)
extern "C" void EEAoCLoadIconsBase() __asm__(EE_MOD_DECORATED("?LoadIcons@EEUIFMGStatusBox@@SAXXZ$base", "_ZN16EEUIFMGStatusBox9LoadIconsEv$base"));
extern "C" void EEAoCUnloadIconsBase() __asm__(EE_MOD_DECORATED("?UnloadIcons@EEUIFMGStatusBox@@SAXXZ$base", "_ZN16EEUIFMGStatusBox11UnloadIconsEv$base"));

// Art of Conquest's icons past the game's: its cells 48 and 49 (0x564890 in EE-AOC.exe's table)
static const long kAoCFirstIcon = 48;
static const long kAoCIconEnd = 50;

// Art of Conquest's EEUIFMGStatusBox::LoadIcons (0x66c4fe): the game's icons, then its two of the unit upgrades
// texture, set up as the game's text sets up its cells
void EEUIFMGStatusBox::LoadIcons()
{
    EEAoCLoadIconsBase();
    // (the unit upgrades texture, the one the game's text gave its cells 28..37)
    GETexture* theTexture = EEUIFMGStatusBox::sIconBitmaps[28].mBitmap->GetTexture(gScreenIndex);
    float theWidth = (float)theTexture->GetSurface()->GetWidth();
    float theHeight = (float)theTexture->GetSurface()->GetHeight();
    for (long i = kAoCFirstIcon; i < kAoCIconEnd; i++) {
        GETextureCoordinate theTopLeft;
        GETextureCoordinate theTopRight;
        GETextureCoordinate theBottomLeft;
        GETextureCoordinate theBottomRight;
        GEBitmap* theBitmap = new GEBitmap;
        EEUIFMGStatusBox::sIconBitmaps[i].mBitmap = theBitmap;
        EEUIFMGStatusBox::sIconBitmaps[i].mRectangle = GERectangle(160.0f, 80.0f, 239.0f, 159.0f);
        theTopLeft.mU = 160.0f / theWidth;
        theTopLeft.mV = 80.0f / theHeight;
        theBottomRight.mU = 239.0f / theWidth;
        theBottomRight.mV = 159.0f / theHeight;
        theTopRight.mU = theBottomRight.mU;
        theTopRight.mV = theTopLeft.mV;
        theBottomLeft.mU = theTopLeft.mU;
        theBottomLeft.mV = theBottomRight.mV;
        theBitmap->SetTexture(theTexture, gScreenIndex);
        theBitmap->SetTextureCoordinates(theTopLeft, theTopRight, theBottomRight, theBottomLeft);
        theBitmap->SetXYScale(80.0f / theWidth, 80.0f / theHeight);
    }
}

// Art of Conquest's EEUIFMGStatusBox::UnloadIcons: its two icons released, then the game's
void EEUIFMGStatusBox::UnloadIcons()
{
    for (long i = kAoCFirstIcon; i < kAoCIconEnd; i++) {
        if (EEUIFMGStatusBox::sIconBitmaps[i].mBitmap) {
            EEUIFMGStatusBox::sIconBitmaps[i].mBitmap->Dereference();
            EEUIFMGStatusBox::sIconBitmaps[i].mBitmap = NULL;
        }
    }
    EEAoCUnloadIconsBase();
}
