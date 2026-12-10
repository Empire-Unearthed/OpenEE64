// The rasterizer's effects from config.ini's [Graphics] section (ee/EEGraphicsEffects.h).
#include <windows.h>

#include "lle/LowLevelEngine.h"
#include "lle/UConfig.h"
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
#include "ee/EEGraphicsEffects.h"

extern GERasterizer* gRasterizer;

static const char kGraphicsSection[] = "Graphics";
// DEVIATION (macOS): FXAA, not MSAA 4x, by default. On a Mac's GPU, MSAA 4x with the ambient occlusion and the sun
// shadows costs the most of a frame at a Retina display's size (the effects' passes read the multisampled depth and
// normal), so the game ran at half a 60 Hz display's rate or below; with FXAA every effect holds the full rate. A
// player who chooses MSAA 4x keeps it
// DEVIATION (Android): the effects below are off by default. On a Mali-G76 (Redmi Note 8 Pro) turning them on lost
// the GPU device as a game's first frames were drawn; a player can still turn each on in config.ini. The water's
// reflection is on everywhere: the frame's terrain and models drawn again into a picture of half the view's size each
// way, only while water is in view
#ifdef __APPLE__
static const long kDefaultAntiAliasing = kGEAntiAliasFXAA;
static const long kDefaultEffect = 1;
#elif defined(__ANDROID__)
static const long kDefaultAntiAliasing = 0;
static const long kDefaultEffect = 0;
#else
static const long kDefaultAntiAliasing = kGEAntiAliasMSAA4;
static const long kDefaultEffect = 1;
#endif
static const struct {
    const char* mName;
    unsigned long mEffect;
    long mDefault;                          // the value when config.ini has none: the effect at its best
} kSwitches[] = {
    {"Anti Aliasing", kGECapAntiAliasing, kDefaultAntiAliasing},
    {"Ambient Occlusion", kGECapAmbientOcclusion, kDefaultEffect},
    {"Pixel Lighting", kGECapPixelLighting, kDefaultEffect},
    {"Fire Light", kGECapFireLight, kDefaultEffect},
    {"Texture Filtering", kGECapTextureFiltering, 1},
    {"Water Reflections", kGECapWaterReflections, 1},
};
static bool sReflectsWater = false;   // (EEReflectsWater)

void EEApplyGraphicsEffects(unsigned long inScreen)
{
    UConfig theConfig;
    sReflectsWater = false;
    for (size_t i = 0; i < sizeof(kSwitches) / sizeof(kSwitches[0]); i++) {
        long theValue = 0;
        if (theConfig.GetValue(kGraphicsSection, kSwitches[i].mName, theValue) != kErrorOK) {
            theValue = kSwitches[i].mDefault;   // missing: the default, written so that the file lists it
            theConfig.SetValue(kGraphicsSection, kSwitches[i].mName, theValue);
        }
        if (gRasterizer->GetCaps(kSwitches[i].mEffect, inScreen) == 0)
            continue;
        gRasterizer->SetEffect(kSwitches[i].mEffect, theValue > 0 ? theValue : 0, inScreen);
        if (kSwitches[i].mEffect == kGECapWaterReflections)
            sReflectsWater = theValue > 0;
    }
}

bool EEReflectsWater()
{
    return sReflectsWater;
}
