// EEModCamera: the camera's shape the mods declare (new unit, not in the original game; ee/EEModCamera.h).
#include <windows.h>
#include <float.h>

#include <string>
#include <vector>

#include "lle/LowLevelEngine.h"

#include "platform/PlatString.h"

#include "ee/EEModCamera.h"
#include "ee/EEModManager.h"

#include "EEModDatabase.h"

// A shape a mod declared
struct EEModDeclaredShape {
    std::string mModID;
    EEModCameraShape mShape;
    bool mIsScript;                         // a script's (ee.camera_shape), else its native module's
};

// The mods' shapes in load order, a mod's in the order it declared them
static std::vector<EEModDeclaredShape> sShapes;
// What they make, field by field (EEModGetCameraShape)
static EEModCameraShape sCameraShape;

// The shape made again from the declarations: each field given overrides the ones before it
static void EEModMakeCameraShape()
{
    EEModCameraShape theShape = {0.0f, 0.0f, 0.0f};
    for (size_t i = 0; i < sShapes.size(); i++) {
        const EEModCameraShape& theDeclared = sShapes[i].mShape;
        if (theDeclared.mFieldOfView != 0.0f)
            theShape.mFieldOfView = theDeclared.mFieldOfView;
        if (theDeclared.mViewDistance != 0.0f)
            theShape.mViewDistance = theDeclared.mViewDistance;
        if (theDeclared.mFogStart != 0.0f)
            theShape.mFogStart = theDeclared.mFogStart;
    }
    sCameraShape = theShape;
}

bool EEModDeclareCameraShape(const std::string& inModID, const EEModCameraShape& inShape, bool inIsScript,
                             std::string& outWhy)
{
    // (0 leaves a field to the game)
    if (inShape.mFieldOfView != 0.0f && !(inShape.mFieldOfView > 0.0f && inShape.mFieldOfView < 180.0f))
        outWhy = "field_of_view is above 0 and below 180 degrees";
    else if (inShape.mViewDistance != 0.0f && !(inShape.mViewDistance > 0.0f && inShape.mViewDistance <= FLT_MAX))
        outWhy = "view_distance is above 0";
    else if (inShape.mFogStart != 0.0f && !(inShape.mFogStart > 0.0f && inShape.mFogStart < 1.0f))
        outWhy = "fog_start is above 0 and below 1 (a fraction of the rear clipping distance)";
    if (!outWhy.empty())
        return false;
    EEModDeclaredShape theDeclared;
    theDeclared.mModID = inModID;
    theDeclared.mShape = inShape;
    theDeclared.mIsScript = inIsScript;
    // (after every shape of a mod before it or of its own: the load order, then the order the mod declared them in)
    const unsigned long thePlace = EEModLoadPlace(inModID);
    size_t theAt = 0;
    while (theAt < sShapes.size() && EEModLoadPlace(sShapes[theAt].mModID) <= thePlace)
        theAt++;
    sShapes.insert(sShapes.begin() + theAt, theDeclared);
    EEModMakeCameraShape();
    return true;
}

const EEModCameraShape& EEModGetCameraShape()
{
    return sCameraShape;
}

// Every shape of inModID (every mod's when it is NULL) dropped, a script's only when inScriptsOnly
static void EEModDropShapes(const std::string* inModID, bool inScriptsOnly)
{
    for (size_t i = sShapes.size(); i-- > 0;) {
        if ((inModID == NULL || PlatStrICmp(sShapes[i].mModID.c_str(), inModID->c_str()) == 0) &&
            (!inScriptsOnly || sShapes[i].mIsScript))
            sShapes.erase(sShapes.begin() + i);
    }
    EEModMakeCameraShape();
}

void EEModDropCameraShapes(const std::string& inModID)
{
    EEModDropShapes(&inModID, false);
}

void EEModDropScriptCameraShapes()
{
    EEModDropShapes(NULL, true);
}
