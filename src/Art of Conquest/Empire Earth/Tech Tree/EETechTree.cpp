// Art of Conquest's functions of Empire Earth/Tech Tree/EETechTree.cpp (tools/game_switch.py): a
// saved game holds fourteen epochs before version 0.0xea, and research is reported to the researching unit.
#include <windows.h>
#include <algorithm>

#include "lle/LowLevelEngine.h"
#include "lle/GE2DPoint.h"
#include "lle/GE3DPoint.h"
#include "lle/GEVector.h"
#include "lle/GEColor.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GE3DPlane.h"
#include "lle/GETerrainMesh.h"
#include "lle/GESurface.h"
#include "lle/GETextureManager.h"
#include "lle/GETexture.h"
#include "lle/GEScreen.h"
#include "lle/GEViewport.h"
#include "lle/GEVertexArray.h"
#include "lle/GERasterizer.h"
#include "lle/GERhombus.h"
#include "lle/GEBitmap.h"
#include "lle/UIControl.h"
#include "lle/UIEvent.h"
#include "lle/UIForm.h"
#include "lle/UIManager.h"

#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEAreaUtilities.h"
#include "ee/EEEvent.h"
#include "ee/EEUserInterface.h"
#include "ee/EEUIManager.h"
#include "ee/EEUIFMainGame.h"
#include "ee/EmpireEarth.h"
#include "ee/EEStringIDs.h"


// FUNCTION: EXE 0x5ccbc9
// Reads the saved research, obsolete and editor-obsoleted tech ids, the current/start/end epochs and each epoch's
// state (14 epochs before version 0.0xea); marks every epoch up to the current one researched
long EETechTree::Load(unsigned long inMajorVersion, unsigned long inMinorVersion, FSFile& inFile)
{
    long theNumEpochs = 0;
    long theNumTechIDs = 0;
    long theTechID;
    long theEpoch;
    bool theIsResearched;
    bool theIsObsolete;
    bool theScenEditorObsoleted;
    this->mObsoleteIDs.clear();
    this->mResearchedIDs.clear();
    this->mScenEditorObsoletedIDs.clear();
    this->mSavedSOLs.clear();
    long theResult = inFile.Read(theNumEpochs);
    if (theResult == kErrorOK) {
        theResult = inFile.Read(this->mEpochsBeforeWonders);
        if (theResult == kErrorOK) {
            this->mIsLoaded = true;
            // DEVIATION: the saved game's epochs (the original: it had to have no more than the game)
            this->ReadSavedEpochs(inFile, theNumEpochs, inMinorVersion);
            theResult = inFile.Read(theNumTechIDs);
            if (theResult == kErrorOK) {
                for (long i = 0; i < theNumTechIDs; i++) {
                    if (inFile.Read(theTechID) != kErrorOK || inFile.Read(theIsResearched) != kErrorOK
                        || inFile.Read(theIsObsolete) != kErrorOK)
                        continue;
                    if (theTechID >= 0 && theTechID < EETechTree::GetSavedEpochCount())   // DEVIATION: an epoch is saved by its stable id
                        theTechID = EETechTree::GetSavedEpochNumber(theTechID);
                    if (theIsResearched)
                        this->AddResearchedID(theTechID);
                    if (theIsObsolete)
                        this->AddObsoleteID(theTechID);
                    if (inFile.Read(theScenEditorObsoleted) == kErrorOK && theScenEditorObsoleted == true)
                        this->AddScenEditorObsoletedID(theTechID);
                }
                theResult = inFile.Read(this->mCurrentEpoch);
                if (theResult == kErrorOK) {
                    theResult = inFile.Read(this->mStartEpoch);
                    if (theResult == kErrorOK)
                        theResult = inFile.Read(this->mEndEpoch);
                }
                long theEpochs = theNumEpochs;
                if (inMajorVersion == 0 && inMinorVersion < 0xea)
                    theEpochs = 14;
                // DEVIATION: the three epochs and the epochs' own states are saved by stable id
                this->mCurrentEpoch = EETechTree::GetSavedEpochNumber(this->mCurrentEpoch);
                this->mStartEpoch = EETechTree::GetSavedEpochNumber(this->mStartEpoch);
                this->mEndEpoch = EETechTree::GetSavedEpochNumber(this->mEndEpoch);
                for (theEpoch = 0; theEpoch < theEpochs; theEpoch++)
                    this->mEpochs[EETechTree::GetSavedEpochNumber(theEpoch)].Load(inMajorVersion, inMinorVersion, inFile);
                for (theEpoch = this->mCurrentEpoch; theEpoch >= 0; theEpoch--)
                    this->mResearchedIDs.insert(this->mResearchedIDs.begin(), theEpoch);
            }
        }
    }
    return theResult;
}
