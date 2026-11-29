// Art of Conquest's functions of Low-Level Engine/User Interface/UIManager.cpp (tools/game_switch.py): Art of
// Conquest's interface manager: music stopped at volume 0 and restarted when raised
#include <windows.h>
#include <mbstring.h>
#include <algorithm>

#include "lle/LowLevelEngine.h"
#include "EEDataText.h"   // EEDbFindFile: the db tables' text forms
#include "lle/GEColor.h"
#include "lle/GESurface.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GETextureManager.h"
#include "lle/GETexture.h"
#include "GEWindow.h"
#include "lle/GEScreen.h"
#include "lle/GEViewport.h"
#include "lle/GEVertexArray.h"
#include "lle/U2DRectangle.h"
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
#include "lle/UIBackgroundTable.h"
#include "lle/UITextureBackground.h"
#include "lle/UIBFull.h"
#include "lle/UIBitmapBackground.h"
#include "lle/UITiledBackground.h"
#include "lle/UILRTiledBackground.h"
#include "lle/UITBTiledBackground.h"
#include "lle/UIStretchedTiledBackground.h"
#include "lle/UIFontTable.h"
#include "lle/UIHotKey.h"
#include "lle/UIIMECandidate.h"
#include "lle/UIForm.h"
#include "lle/UIControlsTable.h"
#include "lle/UIManager.h"
#include "lle/UIAnchor.h"

// FUNCTION: LLE 0x1007b53a
// Sets the music volume; stops the music at 0 and restarts the last track (or the intro) when raised from 0
void UIManager::SetMusicVolume(float inVolume)
{
    if (this->mMusicVolume > 0.0f && inVolume <= 0.0f)
        this->StopMusic();
    else if (this->mMusicVolume <= 0.0f && inVolume > 0.0f) {
        if (this->mMusicFileName == "") {
            UWideString theIntro("sounds\\eeintro.mp3");
            this->StartMusic(theIntro);
        } else {
            UWideString theFileName(this->mMusicFileName);
            this->mMusicFileName = "";
            this->StartMusic(theFileName);
        }
    }
    this->mMusicVolume = inVolume;
    if (this->mMusicInstance)
        this->mSoundManager->SetSoundParameters(this->mMusicInstance, inVolume, 0.0f, 1.0f);
}

// FUNCTION: LLE 0x1007b616
// Loads and starts a music track unless it is the current one (names compared lower-cased)
void UIManager::StartMusic(const UWideString& inFileName)
{
    UWideString theFileName(inFileName);
    if (!this->mSoundManager)
        return;
    PlatMbsLwr((unsigned char*)(const char*)theFileName);
    if (this->mMusicFileName != theFileName) {
        this->mStopMusic = true;
        if (this->mMusicID != -1) {
            this->RemoveAndStopSoundInstance();
            this->mSoundManager->Unload(this->mMusicID);
        }
        this->mMusicID = this->mSoundManager->Load((const char*)inFileName, 0, 1);
        if (this->mMusicID != -1) {
            // Fixed: stored the name as given while the check above compares lower-cased names, so restarting the
            // current track with a mixed-case name reloaded it
            this->mMusicFileName = theFileName;
            this->mStartMusic = true;
            this->mCriticalSection->Enter();
            if (this->mMusicInstance == NULL) {
                this->SetSoundInstance(
                    this->mSoundManager->PlayAndReturnReferencedNode(this->mMusicID, this->mMusicVolume, 0.0f, 1.0f, true, NULL));
                if (this->mMusicInstance)
                    this->mMusicInstance->Dereference();
            }
            this->mCriticalSection->Leave();
        }
    }
}
