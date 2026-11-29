// Art of Conquest's functions of Empire Earth/Data Pre-Loading Thread/EEGraphicObject.cpp (tools/game_switch.py): the
// graphic objects' attack points
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "lle/FSFileSpec.h"
#include "lle/TSCriticalSection.h"
#include "lle/TSScheduler.h"

#include "ee/EEMedia.h"
#include "EEDatabase.h"
#include "lle/GERenderState.h"


#include "lle/UString.h"
#include "lle/GEColor.h"
#include "lle/GEMaterial.h"
#include "lle/GEModel.h"
#include "lle/GEModelManager.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GESurface.h"
#include "lle/GETextureManager.h"
#include "lle/GETexture.h"
#include "ee/EEPhysics.h"
#include "ee/EmpireEarth.h"
#include "ee/EEGraphicObject.h"
#include "ee/EEWheel.h"
#include "ee/EESoundObject.h"
#include "ee/EEGlobalConstants.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads

extern EE_DATA unsigned long& gTexturePixelDepth;     // 0x5308b4
extern EE_DATA unsigned long& gTextureMipLevelsToDrop; // 0x530894 (provisional name)
extern EE_DATA bool& gTrilinearFilter;

extern EE_DATA const char gTagPointKindNames[0x48][0x40];

inline void EETagPointList::Add(GEModel* inModel, unsigned long inIndex)
{
    this->mPoints.push_back(new EETagPoint(inModel, inIndex));
}

// FUNCTION: EXE 0x4d9a5d
// Creates a tag point referring to tag point inIndex of the model, holding a reference to the model
inline EETagPoint::EETagPoint(GEModel* inModel, unsigned long inIndex)
{
    this->mModel = inModel;
    inModel->Reference();
    this->mIndex = inIndex;
}

// FUNCTION: EXE 0x4d8546
// Returns one of the attack points, picked by the game time, or the default point when there are none
const GE3DPoint& EEGraphicObject::PickPoint()
{
    if (this->mPoints.size() == 0)
        return this->mDefaultPoint;
    long theTime = gPhysics->mGameTime;
    return this->mPoints[theTime % this->mPoints.size()];
}

// FUNCTION: EXE 0x4d8bb2
// Collects a part model's tag points, attack and status bar points and player-colour materials, recursively
// The tag points and colour groups of model part inPart's model inModel (recursive over the sub-models): each tag point
// named for a point kind goes into the kind's list for the root model (not for the sub-models of part 0's model when
// inPart > 0), "weapon_mount" into the part's list, "attack" gives the default point (and the top point at the frame
// mLastFrames[5]), "status bar" the bar offset (otherwise the top of the bounding box raises it); the materials named
// "player color" form the part's colour group
void EEGraphicObject::CollectTagPoints(unsigned long inPart, GEModel* inModel, const GETransformation& inParent)
{
    GETransformation theTransformation;
    GE3DPoint theTop;
    GE3DPoint theBarPoint;
    bool theFound = false;
    unsigned long theSubModelCount = inModel->GetSubModelCount();
    unsigned long theTagPointCount = inModel->GetTagPointCount();
    inParent.Apply(inModel->GetInternalTransform(0), theTransformation);
    GEModel* theRoot = inModel;
    while (theRoot->GetParentModel() != NULL)
        theRoot = theRoot->GetParentModel();
    unsigned long i;
    for (i = 0; i < theTagPointCount; i++) {
        if (theRoot != this->mModels[0] || inPart == 0) {
            for (long theKind = 0; (unsigned long)theKind < 0x48; theKind++) {
                size_t theLength = strlen(gTagPointKindNames[theKind]);
                if (theLength > 0
                    && strncmp(inModel->GetTagPointName(i), gTagPointKindNames[theKind], theLength) == 0) {
                    std::map<const GEModel*, EETagPointList*>* theLists;
                    std::map<long, std::map<const GEModel*, EETagPointList*>*>::iterator theKindFound =
                        this->mTagPointMaps.find(theKind);
                    if (theKindFound == this->mTagPointMaps.end()) {
                        theLists = new std::map<const GEModel*, EETagPointList*>;
                        this->mTagPointMaps.insert(
                            std::map<long, std::map<const GEModel*, EETagPointList*>*>::value_type(theKind, theLists));
                    } else
                        theLists = theKindFound->second;
                    EETagPointList* theList;
                    std::map<const GEModel*, EETagPointList*>::iterator theListFound = theLists->find(theRoot);
                    if (theListFound == theLists->end()) {
                        theList = new EETagPointList;
                        theLists->insert(std::map<const GEModel*, EETagPointList*>::value_type(theRoot, theList));
                    } else
                        theList = theListFound->second;
                    theList->Add(inModel, i);
                }
            }
        }
        if (strncmp(inModel->GetTagPointName(i), "weapon_mount", strlen("weapon_mount")) == 0) {
            if (this->mTagPoints[inPart] == NULL)
                this->mTagPoints[inPart] = new EETagPointList;
            this->mTagPoints[inPart]->Add(inModel, i);
        }
        if (strncmp(inModel->GetTagPointName(i), "attack", strlen("attack")) == 0) {
            theTransformation.Apply(inModel->GetTagPoint(i, 0), this->mDefaultPoint);
            this->mPoints.push_back(this->mDefaultPoint);
            if (this->mLastFrames[5] < inModel->GetFrameCount())
                theTransformation.Apply(inModel->GetTagPoint(i, this->mLastFrames[5]), this->mTopPoint);
        }
        if (strncmp(inModel->GetTagPointName(i), "status bar", strlen("status bar")) == 0) {
            theTransformation.Apply(inModel->GetTagPoint(i, 0), this->mBar);
            theFound = true;
        }
    }
    if (!theFound) {
        theTop.SetZ(inModel->GetBoundingBox(0).GetTopRightBack().GetZ());
        theTransformation.Apply(theTop, theBarPoint);
        this->mBar.SetZ(theBarPoint.GetZ() < this->mBar.GetZ() ? this->mBar.GetZ() : theBarPoint.GetZ());
    }
    bool theHasGroup = false;
    for (long theMaterial = 0; (unsigned long)theMaterial < inModel->GetMaterialCount(); theMaterial++) {
        if (inModel->GetMaterial(theMaterial)->GetName() == "player color") {
            if (!theHasGroup) {
                theHasGroup = true;
                EEColorGroup* theGroup = new EEColorGroup;
                theGroup->mModel = inModel;
                this->mColorGroups[inPart].push_back(theGroup);
            }
            this->mColorGroups[inPart][this->mColorGroups[inPart].size() - 1]->mMaterials.push_back(theMaterial);
        }
    }
    for (i = 0; i < theSubModelCount; i++)
        this->CollectTagPoints(inPart, inModel->GetSubModel(i), theTransformation);
}
