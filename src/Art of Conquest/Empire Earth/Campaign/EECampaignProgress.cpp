// Art of Conquest's functions of Empire Earth/Campaign/EECampaignProgress.cpp (tools/game_switch.py): the built-in
// campaigns' civilization check
#include <windows.h>
#include <mbstring.h>
#include <stdlib.h>
#include <set>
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
#include "lle/FSMemoryFile.h"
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
#include "lle/UIEditBox.h"
#include "lle/UIListBox.h"
#include "lle/GEFont.h"
#include "lle/GEText.h"
#include "lle/UILBString.h"
#include "lle/UIComboBox.h"
#include "lle/UIFileComboBox.h"
#include "lle/UIFormManager.h"
#include "lle/UResourceFile.h"

#include "ee/EmpireEarth.h"
#include "ee/EEUserInterface.h"
#include "ee/EEUIManager.h"
#include "ee/EECampaignFormManager.h"
#include "ee/EECampaignProgress.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPlayer.h"
#include "ee/EECBEditableCivilization.h"
#include "ee/EECivilization.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads
extern EE_DATA char gEmptyString[];
long EEApplyCivilizationFile(UString& inName, EEPlayer* inPlayer);

extern EE_DATA UString gU5656B8; // original UString("Civilizations")
extern EE_DATA UString gU5656C8; // original UString(".civ")
extern EE_DATA UString gU530B88; // existing Empire Earth.cpp archive extension object

// FUNCTION: EXE 0x68f56d
// Before a scenario of a user campaign, loads the player's progress and gives the current player the civilization
// saved after the previous scenario, plus the civ points then available; returns the first error
long EECampaignProgress::RestoreCivilization(const UWideString& inUser, const UWideString& inCampaign,
                                  const UWideString& inScenario, unsigned long inChecksum)
{
    std::vector<UWideString> theCompleted;
    FSFileSpec theDirectory;
    UWideString theKey;
    UWideString theChecksum;
    UWideString thePreviousScenario;
    UString theDestination;
    FSPath* thePath = new FSPath;
    bool theExtracted = false;
    long theResult;
    unsigned long theAvailable;
    FSFileSpec* theFile;
    FSArchive* theArchive;
    FSMemoryFile* theCivilization;
    FSFileSpec* theTemporary;
    std::vector<UWideString>::iterator theFound;

    if (EECampaignFormManager::GetBuiltInCampaign(inCampaign) != 0) {
        thePath->Dereference();
        return kErrorOK;
    }
    theResult = this->Load(inUser, inCampaign, inChecksum, false);
    if (theResult == kErrorOK) {
        sprintf(theChecksum, "%ld", inChecksum);
        theDirectory.SetVolume(gStartupVolume);
        theDirectory.SetDirectory(gStartupDirectory + "Users\\" + (const char*)inUser + "\\");
        thePath->AddDirectory(theDirectory, true);
        theResult = thePath->FindFile(UString((const char*)(inCampaign + theChecksum + (const char*)gU530B88)),
                                     theFile);
        if (theResult == kErrorOK) {
            theArchive = new FSArchive(*theFile);
            theResult = theArchive->Open();
            if (theResult == kErrorOK) {
                theAvailable = 0;
                thePreviousScenario = gEmptyString;
                this->GetCompletedScenarios(theCompleted);
                theFound = std::find(theCompleted.begin(), theCompleted.end(), inScenario);
                if (theFound == theCompleted.end())
                    theCompleted.push_back(inScenario);
                for (unsigned long i = 0; i < theCompleted.size(); i++) {
                    if (i > 0) {
                        thePreviousScenario = theCompleted[i - 1];
                        theAvailable = this->mCivPointsAvailable[i - 1];
                    }
                    if (PlatMbsICmp(reinterpret_cast<const unsigned char*>((const char*)theCompleted[i]),
                                  reinterpret_cast<const unsigned char*>((const char*)inScenario)) == 0)
                        break;
                }
                if (thePreviousScenario.GetLength() > 0) {
                    this->MakeKey(theKey, inCampaign, thePreviousScenario, inChecksum);
                    theResult = theArchive->FindFile(gU5656B8 + "\\" + (const char*)theKey + gU5656C8,
                                                    theCivilization);
                    if (theResult == kErrorOK) {
                        theDestination = gStartupVolume + gStartupDirectory + "Users\\" + (const char*)inUser
                                         + "\\" + gU5656B8 + "\\" + (const char*)theKey + gU5656C8;
                        theResult = theCivilization->Copy(theDestination, false, true);
                        if (theResult == kErrorOK) {
                            theExtracted = true;
                            UString theName((const char*)theKey);   // named: the loader takes a non-const reference
                            theResult = EEApplyCivilizationFile(theName, gWorld.GetCurrentPlayer());
                            if (theResult == kErrorOK && theAvailable > 0)
                                gWorld.GetCurrentPlayer()->mCivilization.AddPoints(theAvailable);
                        }
                    }
                }
            }
            theArchive->Close();
            delete theArchive;
            delete theFile;
        } else {
            theResult = kErrorOK;
        }
        if (theExtracted) {
            if (thePath->FindFile(gU5656B8 + "\\" + (const char*)theKey + gU5656C8, theTemporary) == kErrorOK) {
                theTemporary->Delete();
                delete theTemporary;
            }
        }
    }
    // The search path is released on every path (it was released only when a civilization was extracted).
    thePath->Dereference();
    return theResult;
}
