// GX self-test (include/gx/GX.h on wgpu): exercises the renderer's DirectDraw/Direct3D 7 subset without the game and
// checks the results by read-back. Prints one line per check and PASS/FAIL. Not part of the game.
//
//   gx_test.exe [--frames N]      (EE_GX_LOG=1: wgpu's log on stderr)
#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <algorithm>
#include <vector>

#include "gx/GX.h"
#include "platform/PlatFont.h"
#include "platform/PlatWindow.h"
#include "GXInternal.h"   // GXChooseSwapFormat

static int gFailures;

// GX reports a wgpu error through the engine's error system (lle/LowLevelEngineCore.h), which this test leaves out:
// the report goes to stdout
void ESReportMessage(const char* inFormat, ...)
{
    va_list theArgs;
    va_start(theArgs, inFormat);
    vprintf(inFormat, theArgs);
    va_end(theArgs);
}

static void Check(bool inOK, const char* inWhat, unsigned long inGot, unsigned long inWant)
{
    printf("%s %s (got %08lx, want %08lx)\n", inOK ? "ok  " : "FAIL", inWhat, inGot, inWant);
    if (!inOK)
        gFailures++;
}

static bool Near(unsigned long a, unsigned long b, int inTolerance)
{
    for (int i = 0; i < 32; i += 8)
        if (abs((int)((a >> i) & 0xff) - (int)((b >> i) & 0xff)) > inTolerance)
            return false;
    return true;
}

static unsigned long Pixel(GXSurface* inSurface, long x, long y)
{
    GXSURFACEDESC theDesc = {};
    theDesc.dwSize = sizeof(theDesc);
    if (inSurface->Lock(NULL, &theDesc, 0, NULL) != GX_OK)
        return 0xdeadbeef;
    unsigned long theValue = theDesc.ddpfPixelFormat.dwRGBBitCount == 32 ?
        ((unsigned long*)((unsigned char*)theDesc.lpSurface + y * theDesc.lPitch))[x] :
        ((unsigned short*)((unsigned char*)theDesc.lpSurface + y * theDesc.lPitch))[x];
    inSurface->Unlock(NULL);
    return theValue & (theDesc.ddpfPixelFormat.dwRGBBitCount == 32 ? 0x00ffffff : 0xffff);
}

static GXSurface* Create(GXDirectDraw* inDD, unsigned long inCaps, unsigned long w, unsigned long h, unsigned long inBits,
                         bool inAlpha)
{
    GXSURFACEDESC theDesc = {};
    theDesc.dwSize = sizeof(theDesc);
    theDesc.dwFlags = GXSD_CAPS | GXSD_WIDTH | GXSD_HEIGHT | GXSD_PIXELFORMAT;
    theDesc.dwWidth = w;
    theDesc.dwHeight = h;
    theDesc.ddsCaps.dwCaps = inCaps;
    GXPIXELFORMAT& f = theDesc.ddpfPixelFormat;
    f.dwSize = sizeof(f);
    if (inCaps & GXSCAPS_ZBUFFER) {
        f.dwFlags = GXPF_ZBUFFER;
        f.dwRGBBitCount = 32;
    } else if (inBits == 32) {
        f.dwFlags = GXPF_RGB | (inAlpha ? GXPF_ALPHAPIXELS : 0);
        f.dwRGBBitCount = 32;
        f.dwRBitMask = 0xff0000;
        f.dwGBitMask = 0xff00;
        f.dwBBitMask = 0xff;
        f.dwRGBAlphaBitMask = inAlpha ? 0xff000000 : 0;
    } else {
        f.dwFlags = GXPF_RGB;
        f.dwRGBBitCount = 16;
        f.dwRBitMask = 0xf800;
        f.dwGBitMask = 0x07e0;
        f.dwBBitMask = 0x001f;
    }
    GXSurface* theSurface = NULL;
    if (inDD->CreateSurface(&theDesc, &theSurface, NULL) != GX_OK)
        printf("FAIL CreateSurface caps %08lx\n", inCaps);
    return theSurface;
}

struct Vertex {   // the renderer's D3DVERTEX_STD_COLOR
    float x, y, z, nx, ny, nz;
    unsigned long color;
    float tu, tv;
};

// "Hello" in yellow at (4, 4) of the surface, transparent background (the renderer's DX7DrawTextPlat)
static bool DrawHello(const PlatFontTarget& inTarget, long inOriginX, long inOriginY, void* inFont)
{
    PlatFontDraw((const PlatFont*)inFont, "Hello", 5, 4 - inOriginX, 4 - inOriginY, 0xffff00, 0, 0, NULL, &inTarget);
    return true;
}

// ---- 8. the effects (GXEffects.cpp): a box standing on the ground under a slanted sun, seen from above as the game
// sees its world, drawn with each effect off and on. The pictures go to gx_effects_<name>.bmp beside the exe and the
// checks compare their pixels.

static const long kSceneWidth = 320, kSceneHeight = 240;
enum { kGroundVertex = 0, kBoxVertex = 4, kWallVertex = 28, kFireVertex = 32, kBeamVertex = 36, kSceneVertices = 40 };

struct EffectsScene {
    GXSurface* mBack;
    GXSurface* mZ;
    GXDevice* mDevice;
    GXVertexBuffer* mVertices;
    GXMATRIX mView, mProjection;
};

static const GXMATRIX kIdentity = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
static const unsigned short kQuad[6] = {0, 1, 2, 2, 1, 3};

// the camera at inEye looking at inAt, the world's z up (Direct3D's left-handed look-at)
static void LookAt(const float inEye[3], const float inAt[3], GXMATRIX& outView)
{
    float z[3] = {inAt[0] - inEye[0], inAt[1] - inEye[1], inAt[2] - inEye[2]};
    float theLength = sqrtf(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
    for (int i = 0; i < 3; i++)
        z[i] /= theLength;
    float x[3] = {-z[1], z[0], 0.0f};   // up x z
    theLength = sqrtf(x[0] * x[0] + x[1] * x[1]);
    for (int i = 0; i < 3; i++)
        x[i] /= theLength;
    const float y[3] = {z[1] * x[2] - z[2] * x[1], z[2] * x[0] - z[0] * x[2], z[0] * x[1] - z[1] * x[0]};
    const GXMATRIX theView = {x[0], y[0], z[0], 0, x[1], y[1], z[1], 0, x[2], y[2], z[2], 0,
                              -(x[0] * inEye[0] + x[1] * inEye[1] + x[2] * inEye[2]),
                              -(y[0] * inEye[0] + y[1] * inEye[1] + y[2] * inEye[2]),
                              -(z[0] * inEye[0] + z[1] * inEye[1] + z[2] * inEye[2]), 1};
    outView = theView;
}

static void Perspective(float inFieldOfView, float inAspect, float inNear, float inFar, GXMATRIX& outProjection)
{
    float theY = 1.0f / tanf(inFieldOfView * 0.5f), theZ = inFar / (inFar - inNear);
    const GXMATRIX theProjection = {theY / inAspect, 0, 0, 0, 0, theY, 0, 0, 0, 0, theZ, 1, 0, 0, -inNear * theZ, 0};
    outProjection = theProjection;
}

// the index of the pixel a world point is seen at
static long PixelOf(const EffectsScene& s, float x, float y, float z)
{
    const GXMATRIX& V = s.mView;
    const GXMATRIX& P = s.mProjection;
    float theX = x * V._11 + y * V._21 + z * V._31 + V._41, theY = x * V._12 + y * V._22 + z * V._32 + V._42;
    float theZ = x * V._13 + y * V._23 + z * V._33 + V._43;
    long thePixelX = (long)((theX * P._11 / theZ * 0.5f + 0.5f) * kSceneWidth);
    long thePixelY = (long)((0.5f - theY * P._22 / theZ * 0.5f) * kSceneHeight);
    return thePixelY * kSceneWidth + thePixelX;
}

static void MakeScene(GXDirectDraw* inDD, EffectsScene& s)
{
    s.mBack = Create(inDD, GXSCAPS_OFFSCREENPLAIN | GXSCAPS_3DDEVICE, kSceneWidth, kSceneHeight, 32, false);
    s.mZ = Create(inDD, GXSCAPS_ZBUFFER, kSceneWidth, kSceneHeight, 32, false);
    s.mBack->AddAttachedSurface(s.mZ);
    inDD->CreateDevice(GXIID_HALDevice, s.mBack, &s.mDevice);
    GXVERTEXBUFFERDESC theDesc = {sizeof(theDesc), 0, GXFVF_XYZ | GXFVF_NORMAL | GXFVF_DIFFUSE | GXFVF_TEX1,
                                  kSceneVertices};
    inDD->CreateVertexBuffer(&theDesc, &s.mVertices, 0);
    Vertex* v = NULL;
    s.mVertices->Lock(0, (void**)&v, NULL);
    for (int i = 0; i < 4; i++) {
        // the ground: green, z = 0; and a blue wall behind the box (the game's water, drawn after its units)
        float x = (i & 1) ? 8.0f : -8.0f, t = (i & 2) ? 8.0f : -8.0f;
        const Vertex theGround = {x, t, 0.0f, 0, 0, 1, 0xff70a050, 0, 0};
        const Vertex theWall = {x, 1.5f, t + 8.0f, 0, -1, 0, 0xff0000ff, 0, 0};
        // and a fire: an orange square that stands on the ground, away from the box
        const Vertex theFire = {(i & 1) ? -4.0f : -5.0f, -3.0f, (i & 2) ? 1.0f : 0.0f, 0, -1, 0, 0xffff8020, 0, 0};
        v[kGroundVertex + i] = theGround;
        v[kWallVertex + i] = theWall;
        v[kFireVertex + i] = theFire;
        // and a beam: long and thin, just over the ground, from one side of it to the other before the box
        const Vertex theBeam = {(i & 1) ? 7.0f : -7.0f, -4.5f, (i & 2) ? 0.3f : 0.1f, 0, -1, 0, 0xffff8020, 0, 0};
        v[kBeamVertex + i] = theBeam;
    }
    // the box: 1.6 x 1.6 x 3 on the ground, white. Its normals are its faces' tipped towards the corners, so that
    // lighting it per vertex and per pixel differ
    const float theMin[3] = {-0.8f, -0.8f, 0.0f}, theMax[3] = {0.8f, 0.8f, 3.0f};
    for (int f = 0; f < 6; f++) {
        int theAxis = f / 2, a = (theAxis + 1) % 3, b = (theAxis + 2) % 3;
        for (int c = 0; c < 4; c++) {
            float p[3], n[3];
            p[theAxis] = (f & 1) ? theMin[theAxis] : theMax[theAxis];
            p[a] = (c & 1) ? theMax[a] : theMin[a];
            p[b] = (c & 2) ? theMax[b] : theMin[b];
            for (int k = 0; k < 3; k++)
                n[k] = (p[k] == theMax[k] ? 0.7f : -0.7f) + (k != theAxis ? 0.0f : (f & 1) ? -1.0f : 1.0f);
            float theLength = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            const Vertex theVertex = {p[0], p[1], p[2], n[0] / theLength, n[1] / theLength, n[2] / theLength,
                                      0xffffffff, 0, 0};
            v[kBoxVertex + f * 4 + c] = theVertex;
        }
    }
    s.mVertices->Unlock();
    const float theEye[3] = {2.0f, -11.0f, 9.0f}, theAt[3] = {0.0f, 0.0f, 0.8f};
    LookAt(theEye, theAt, s.mView);
    Perspective(0.9f, (float)kSceneWidth / kSceneHeight, 1.0f, 100.0f, s.mProjection);
}

// a new frame: sky, a cleared Z buffer, and the states every draw of the scene has. Blended, as the game draws its
// ground and its models (source alpha over the target)
static void BeginFrame(EffectsScene& s)
{
    GXDevice* d = s.mDevice;
    GXBLTFX theSky = {sizeof(GXBLTFX), 0x0080a0c0};
    s.mBack->Blt(NULL, NULL, NULL, GXBLT_COLORFILL, &theSky);
    GXVIEWPORT theViewport = {0, 0, (unsigned long)kSceneWidth, (unsigned long)kSceneHeight, 0.0f, 1.0f};
    d->SetViewport(&theViewport);
    d->Clear(0, NULL, GXCLEAR_ZBUFFER, 0, 1.0f, 0);
    d->SetRenderState(GXRS_ZWRITEENABLE, TRUE);
    d->SetRenderState(GXRS_ZFUNC, GXCMP_LESSEQUAL);
    d->SetRenderState(GXRS_CULLMODE, GXCULL_NONE);
    d->SetRenderState(GXRS_ALPHABLENDENABLE, TRUE);
    d->SetRenderState(GXRS_SRCBLEND, GXBLEND_SRCALPHA);
    d->SetRenderState(GXRS_DESTBLEND, GXBLEND_INVSRCALPHA);
    d->SetTexture(0, NULL);
    d->SetTextureStageState(0, GXTSS_COLOROP, GXTOP_DISABLE);
}

// 4 vertices of the scene as a quad: in the 3D view, z tested, or in 2D (pixels), with no z (the game's HUD) or
// its z tested
static void DrawQuad(EffectsScene& s, unsigned long inVertex, bool in3D, bool inTestsZ = false, float inAside = 0.0f)
{
    GXDevice* d = s.mDevice;
    GXMATRIX thePixels = kIdentity;
    thePixels._11 = 2.0f / kSceneWidth;
    thePixels._41 = -1.0f;
    thePixels._22 = -2.0f / kSceneHeight;
    thePixels._42 = 1.0f;
    GXMATRIX theIdentity = kIdentity, theWorld = kIdentity;
    theWorld._41 = inAside;   // (the quad this far along x)
    d->SetTransform(GXTS_WORLD, &theWorld);
    d->SetTransform(GXTS_VIEW, in3D ? &s.mView : &theIdentity);
    d->SetTransform(GXTS_PROJECTION, in3D ? &s.mProjection : &thePixels);
    d->SetRenderState(GXRS_ZENABLE, in3D || inTestsZ);
    d->SetRenderState(GXRS_LIGHTING, FALSE);   // its colour is baked
    unsigned short theIndices[6];
    memcpy(theIndices, kQuad, sizeof(theIndices));
    d->DrawIndexedPrimitiveVB(GXPT_TRIANGLELIST, s.mVertices, inVertex, 4, theIndices, 6, 0);
}

// the box, lit by a sun that travels towards -x, +y and down: its shadow falls that way
static void DrawBox(EffectsScene& s)
{
    GXDevice* d = s.mDevice;
    GXLIGHT theSun = {};
    theSun.dltType = GXLIGHT_DIRECTIONAL;
    theSun.dcvDiffuse.r = theSun.dcvDiffuse.g = theSun.dcvDiffuse.b = 0.8f;
    theSun.dvDirection.x = -1.0f;
    theSun.dvDirection.y = 0.6f;
    theSun.dvDirection.z = -1.1f;
    GXMATERIAL theMaterial = {};
    theMaterial.dcvDiffuse.r = theMaterial.dcvDiffuse.g = theMaterial.dcvDiffuse.b = theMaterial.dcvDiffuse.a = 1.0f;
    theMaterial.dcvAmbient.r = theMaterial.dcvAmbient.g = theMaterial.dcvAmbient.b = 1.0f;
    GXMATRIX theIdentity = kIdentity;
    d->SetTransform(GXTS_WORLD, &theIdentity);
    d->SetTransform(GXTS_VIEW, &s.mView);
    d->SetTransform(GXTS_PROJECTION, &s.mProjection);
    d->SetRenderState(GXRS_ZENABLE, TRUE);
    d->SetRenderState(GXRS_LIGHTING, TRUE);
    d->SetRenderState(GXRS_COLORVERTEX, FALSE);
    d->SetRenderState(GXRS_DIFFUSEMATERIALSOURCE, GXMCS_MATERIAL);
    d->SetRenderState(GXRS_AMBIENT, 0xff404040);
    d->SetMaterial(&theMaterial);
    d->SetLight(0, &theSun);
    d->LightEnable(0, TRUE);
    unsigned short theIndices[36];
    for (int i = 0; i < 36; i++)
        theIndices[i] = (unsigned short)(i / 6 * 4 + kQuad[i % 6]);
    d->DrawIndexedPrimitiveVB(GXPT_TRIANGLELIST, s.mVertices, kBoxVertex, 24, theIndices, 36, 0);
}

// the back buffer's pixels (reading them ends the scene), also as gx_effects_<inName>.bmp beside the exe
static void ReadFrame(EffectsScene& s, const char* inName, std::vector<unsigned long>& outPixels)
{
    outPixels.assign(kSceneWidth * kSceneHeight, 0);
    GXSURFACEDESC theDesc = {};
    theDesc.dwSize = sizeof(theDesc);
    if (s.mBack->Lock(NULL, &theDesc, 0, NULL) != GX_OK)
        return;
    for (long y = 0; y < kSceneHeight; y++) {
        const uint32_t* theRow = (const uint32_t*)((const unsigned char*)theDesc.lpSurface + y * theDesc.lPitch);
        for (long x = 0; x < kSceneWidth; x++)
            outPixels[y * kSceneWidth + x] = theRow[x] & 0xffffff;
    }
    s.mBack->Unlock(NULL);
    char thePath[MAX_PATH];
    GetModuleFileNameA(NULL, thePath, MAX_PATH);
    char* theName = strrchr(thePath, '\\');
    theName = theName ? theName + 1 : thePath;
    snprintf(theName, thePath + MAX_PATH - theName, "gx_effects_%s.bmp", inName);
    FILE* theFile = fopen(thePath, "wb");
    if (!theFile)
        return;
    BITMAPFILEHEADER theHeader = {0x4d42, 0, 0, 0, sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER)};
    BITMAPINFOHEADER theInfo = {sizeof(BITMAPINFOHEADER), kSceneWidth, -kSceneHeight, 1, 32};
    theHeader.bfSize = theHeader.bfOffBits + (DWORD)outPixels.size() * 4;
    fwrite(&theHeader, sizeof(theHeader), 1, theFile);
    fwrite(&theInfo, sizeof(theInfo), 1, theFile);
    for (size_t i = 0; i < outPixels.size(); i++) {
        uint32_t thePixel = (uint32_t)outPixels[i];
        fwrite(&thePixel, 4, 1, theFile);
    }
    fclose(theFile);
}

static int Luma(unsigned long inColor)
{
    return (int)(((inColor >> 16) & 0xff) * 3 + ((inColor >> 8) & 0xff) * 6 + (inColor & 0xff)) / 10;
}

static size_t Colors(std::vector<unsigned long> inPixels)
{
    std::sort(inPixels.begin(), inPixels.end());
    return std::unique(inPixels.begin(), inPixels.end()) - inPixels.begin();
}

static void SetEffects(unsigned long inAntiAlias, bool inOcclusion, bool inPixelLighting, bool inShadows)
{
    GXSetEffect(GXEFFECT_ANTIALIAS, inAntiAlias);
    GXSetEffect(GXEFFECT_AMBIENTOCCLUSION, inOcclusion);
    GXSetEffect(GXEFFECT_PIXELLIGHTING, inPixelLighting);
    GXSetEffect(GXEFFECT_SUNSHADOWS, inShadows);
}

static void EffectsTest(GXDirectDraw* inDD)
{
    EffectsScene s = {};
    MakeScene(inDD, s);
    enum { kOff, kSmoothed, kMultisampled, kOccluded, kPixelLit, kShadowed, kAll, kRuns };
    static const struct {
        const char* mName;
        unsigned long mAntiAlias;
        bool mOcclusion, mPixelLighting, mShadows;
    } kRun[kRuns] = {{"off", GXAA_NONE, false, false, false},     {"fxaa", GXAA_FXAA, false, false, false},
                     {"msaa4", GXAA_MSAA4, false, false, false},  {"ao", GXAA_NONE, true, false, false},
                     {"pixel", GXAA_NONE, false, true, false},    {"shadows", GXAA_NONE, false, false, true},
                     {"all", GXAA_MSAA4, true, true, true}};
    std::vector<unsigned long> thePixels[kRuns];
    for (int r = 0; r < kRuns; r++) {
        SetEffects(kRun[r].mAntiAlias, kRun[r].mOcclusion, kRun[r].mPixelLighting, kRun[r].mShadows);
        BeginFrame(s);
        DrawQuad(s, kGroundVertex, true);
        DrawBox(s);
        ReadFrame(s, kRun[r].mName, thePixels[r]);
    }
    // ground in the box's shadow, ground at its foot on the sunlit side, and open ground far from it
    long theShadow = PixelOf(s, -2.8f, 2.0f, 0.0f), theFoot = PixelOf(s, 0.4f, -1.0f, 0.0f);
    long theOpen = PixelOf(s, 4.5f, -3.0f, 0.0f);
    const std::vector<unsigned long>& off = thePixels[kOff];
    Check(off[theShadow] == off[theOpen] && off[theFoot] == off[theOpen], "effects off: the ground is one colour",
          off[theShadow], off[theOpen]);
    Check(Luma(thePixels[kShadowed][theShadow]) < Luma(off[theShadow]) * 3 / 4,
          "sun shadows darken the ground behind the box", thePixels[kShadowed][theShadow], off[theShadow]);
    Check(Luma(thePixels[kOccluded][theFoot]) < Luma(off[theFoot]) - 3,
          "ambient occlusion darkens the ground at the box's foot", thePixels[kOccluded][theFoot], off[theFoot]);
    for (int r = kSmoothed; r <= kMultisampled; r++)
        Check(Colors(thePixels[r]) > Colors(off) + 8, "antialiasing blends the edges (more colours)",
              (unsigned long)Colors(thePixels[r]), (unsigned long)Colors(off));
    Check(thePixels[kPixelLit] != off, "per-pixel lighting changes the lit box", 0, 0);
    for (int r = kSmoothed; r <= kShadowed; r++)
        Check(Near(thePixels[r][theOpen], off[theOpen], 2), "an effect leaves the open ground", thePixels[r][theOpen],
              off[theOpen]);

    // The 3D view broken by a 2D draw, as the game's is by the box around a unit under the pointer, between its
    // units and its water. With antialiasing the view that begins again must have the Z of what was drawn before
    // it: the wall behind the box stays behind it
    SetEffects(GXAA_MSAA4, false, false, false);
    BeginFrame(s);
    DrawBox(s);
    DrawQuad(s, kGroundVertex, false);   // (2D: the ground's vertices are a few pixels in a corner)
    DrawQuad(s, kWallVertex, true);
    std::vector<unsigned long> theBroken;
    ReadFrame(s, "broken", theBroken);
    unsigned long theBox = theBroken[PixelOf(s, 0.0f, -0.8f, 2.8f)];   // near the box's top: the wall is behind it
    Check(theBox != 0x0000ff, "multisampled 3D view broken by a 2D draw: the wall stays behind the box", theBox, 0);

    // A 2D draw that tests z and does not write it, as the game's line from a unit to where it was sent, drawn
    // after the ground and before the units: it is the 3D view's, and the ground drawn before it has its shadows
    SetEffects(GXAA_NONE, false, false, true);
    BeginFrame(s);
    DrawQuad(s, kGroundVertex, true);
    s.mDevice->SetRenderState(GXRS_ZWRITEENABLE, FALSE);
    DrawQuad(s, kGroundVertex, false, true);
    s.mDevice->SetRenderState(GXRS_ZWRITEENABLE, TRUE);
    DrawBox(s);
    std::vector<unsigned long> theOverlaid;
    ReadFrame(s, "overlaid", theOverlaid);
    Check(theOverlaid[theShadow] == thePixels[kShadowed][theShadow],
          "a z-tested 2D draw inside the 3D view: the ground keeps its shadows", theOverlaid[theShadow],
          thePixels[kShadowed][theShadow]);

    // GXEFFECT_SHADE. The world is the ground and the box; what is laid over it is the ground's quad again, drawn
    // in the 3D view without writing z (the game's health bars, beams and water are such draws). Told nothing, the
    // 3D view is darkened when it ends, and what was laid over the shadow is darkened with it. Told that the world
    // is drawn, the world is darkened then: its picture is the same, and what is laid over it afterwards is not
    // darkened, and still lies behind the box. A receiver laid over it takes the shadow when the receivers are
    // shaded. Without and with multisampling
    for (int m = 0; m < 2; m++) {
        std::vector<unsigned long> theUnshadowed, theUntold, theWorld, theLaidOver, theReceiver;
        for (int f = 0; f < 5; f++) {
            SetEffects(m ? GXAA_MSAA4 : GXAA_NONE, false, false, f != 0);
            BeginFrame(s);
            DrawQuad(s, kGroundVertex, true);
            DrawBox(s);
            if (f >= 2)
                GXSetEffect(GXEFFECT_SHADE, GXSHADE_WORLD);
            if (f == 1 || f >= 3) {
                GXSetEffect(GXEFFECT_RECEIVER, f == 4);
                s.mDevice->SetRenderState(GXRS_ZWRITEENABLE, FALSE);
                DrawQuad(s, kGroundVertex, true);
                s.mDevice->SetRenderState(GXRS_ZWRITEENABLE, TRUE);
                GXSetEffect(GXEFFECT_RECEIVER, 0);
                if (f == 4)
                    GXSetEffect(GXEFFECT_SHADE, GXSHADE_RECEIVERS);
            }
            static const char* const kNames[2][5] = {
                {"shade_off", "shade_untold", "shade_world", "shade_laid", "shade_receiver"},
                {"shade_off_ms", "shade_untold_ms", "shade_world_ms", "shade_laid_ms", "shade_receiver_ms"}};
            ReadFrame(s, kNames[m][f], f == 0 ? theUnshadowed : f == 1 ? theUntold : f == 2 ? theWorld :
                                       f == 3 ? theLaidOver : theReceiver);
        }
        long theBoxTop = PixelOf(s, 0.0f, -0.8f, 2.8f);
        Check(Luma(theUntold[theShadow]) < Luma(theUnshadowed[theShadow]) * 3 / 4,
              "shade: told nothing, what is laid over the shadow is darkened with it", theUntold[theShadow],
              theUnshadowed[theShadow]);
        Check(Luma(theWorld[theShadow]) < Luma(theUnshadowed[theShadow]) * 3 / 4,
              "shade: the world told drawn has its shadow", theWorld[theShadow], theUnshadowed[theShadow]);
        Check(Near(theWorld[theShadow], theUntold[theShadow], 2) && Near(theWorld[theOpen], theUntold[theOpen], 2),
              "shade: the world told drawn is darkened as one told nothing", theWorld[theShadow], theUntold[theShadow]);
        Check(Near(theLaidOver[theShadow], theUnshadowed[theShadow], 2),
              "shade: what is laid over the world after it is not darkened", theLaidOver[theShadow],
              theUnshadowed[theShadow]);
        Check(Near(theLaidOver[theBoxTop], theWorld[theBoxTop], 2),
              "shade: what is laid over the world still lies behind the box", theLaidOver[theBoxTop],
              theWorld[theBoxTop]);
        Check(Luma(theReceiver[theShadow]) < Luma(theUnshadowed[theShadow]) * 3 / 4,
              "shade: a receiver laid over the world takes the shadow", theReceiver[theShadow],
              theUnshadowed[theShadow]);
        Check(Near(theReceiver[theOpen], theUnshadowed[theOpen], 2),
              "shade: a receiver in the open is as it was", theReceiver[theOpen], theUnshadowed[theOpen]);
        Check(Near(theReceiver[theBoxTop], theWorld[theBoxTop], 2), "shade: a receiver leaves the box as it was",
              theReceiver[theBoxTop], theWorld[theBoxTop]);
    }

    // What is drawn added to the picture lights the 3D view around it: the ground before the fire gains the
    // fire's colour (more red than blue), the ground far from it gains nothing. Without and with multisampling
    for (int m = 0; m < 2; m++) {
        std::vector<unsigned long> theFrames[2];
        for (int f = 0; f < 2; f++) {
            SetEffects(m ? GXAA_MSAA4 : GXAA_NONE, false, false, false);
            GXSetEffect(GXEFFECT_FIRELIGHT, f);
            BeginFrame(s);
            DrawQuad(s, kGroundVertex, true);
            DrawBox(s);
            s.mDevice->SetRenderState(GXRS_ZWRITEENABLE, FALSE);
            s.mDevice->SetRenderState(GXRS_SRCBLEND, GXBLEND_ONE);
            s.mDevice->SetRenderState(GXRS_DESTBLEND, GXBLEND_ONE);
            DrawQuad(s, kFireVertex, true);
            DrawQuad(s, kBeamVertex, true);
            ReadFrame(s, f ? (m ? "firelight_msaa4" : "firelight") : "fire", theFrames[f]);
        }
        long theNear = PixelOf(s, -4.5f, -4.0f, 0.0f);
        unsigned long theDark = theFrames[0][theNear], theLit = theFrames[1][theNear];
        Check(Luma(theLit) > Luma(theDark) + 10, "fire light: the ground before the fire is brighter", theLit, theDark);
        Check((long)((theLit >> 16) & 0xff) - (long)((theDark >> 16) & 0xff) >
              (long)(theLit & 0xff) - (long)(theDark & 0xff), "fire light: it has the fire's colour", theLit, theDark);
        Check(theFrames[1][theOpen] == theFrames[0][theOpen], "fire light: the ground far from the fire is as it was",
              theFrames[1][theOpen], theFrames[0][theOpen]);
        // the beam is a line of its width: it lights the ground beside it away from its middle, and not the open
        // ground (above), which a light as large as the beam is long would reach
        long theBeside = PixelOf(s, 2.0f, -4.75f, 0.0f);
        Check(Luma(theFrames[1][theBeside]) > Luma(theFrames[0][theBeside]) + 3,
              "fire light: a beam lights the ground along it", theFrames[1][theBeside], theFrames[0][theBeside]);
    }
    // More fires than a pass has lights, in a row: none is left out (the ground before the first and before the
    // last of them is lit), and they light the same from frame to frame
    std::vector<unsigned long> theRow[3];
    for (int f = 0; f < 3; f++) {
        SetEffects(GXAA_NONE, false, false, false);
        GXSetEffect(GXEFFECT_FIRELIGHT, f != 0);
        BeginFrame(s);
        DrawQuad(s, kGroundVertex, true);
        s.mDevice->SetRenderState(GXRS_ZWRITEENABLE, FALSE);
        s.mDevice->SetRenderState(GXRS_SRCBLEND, GXBLEND_ONE);
        s.mDevice->SetRenderState(GXRS_DESTBLEND, GXBLEND_ONE);
        for (int i = 0; i < 48; i++)
            DrawQuad(s, kFireVertex, true, false, i * 0.125f);
        ReadFrame(s, f ? "firerow" : "firerow_off", theRow[f]);
    }
    long theFirst = PixelOf(s, -4.5f, -4.0f, 0.0f), theLast = PixelOf(s, 1.375f, -4.0f, 0.0f);
    Check(Luma(theRow[1][theFirst]) > Luma(theRow[0][theFirst]) + 10, "fire light: many fires, the first lights",
          theRow[1][theFirst], theRow[0][theFirst]);
    Check(Luma(theRow[1][theLast]) > Luma(theRow[0][theLast]) + 10, "fire light: many fires, the last lights",
          theRow[1][theLast], theRow[0][theLast]);
    Check(theRow[2] == theRow[1], "fire light: many fires light the same from frame to frame", 0, 0);
    // What is drawn added while it is no light source lights nothing: the frame is the one without fire light
    // but for the fire itself, which is not before the first fire's ground
    std::vector<unsigned long> theGlow;
    GXSetEffect(GXEFFECT_FIRELIGHT, 1);
    BeginFrame(s);
    DrawQuad(s, kGroundVertex, true);
    s.mDevice->SetRenderState(GXRS_ZWRITEENABLE, FALSE);
    s.mDevice->SetRenderState(GXRS_SRCBLEND, GXBLEND_ONE);
    s.mDevice->SetRenderState(GXRS_DESTBLEND, GXBLEND_ONE);
    GXSetEffect(GXEFFECT_LIGHTSOURCE, 0);
    for (int i = 0; i < 48; i++)
        DrawQuad(s, kFireVertex, true, false, i * 0.125f);
    GXSetEffect(GXEFFECT_LIGHTSOURCE, 1);
    ReadFrame(s, "fireglow", theGlow);
    Check(theGlow == theRow[0], "fire light: what is no light source lights nothing", theGlow[theFirst],
          theRow[0][theFirst]);
    GXSetEffect(GXEFFECT_FIRELIGHT, 0);
    SetEffects(GXAA_NONE, false, false, false);
    s.mVertices->Release();
    s.mDevice->Release();
    s.mZ->Release();
    s.mBack->Release();
}

// ---- 9. the water's reflection (GXEFFECT_WATERREFLECTIONS): a lake over a seabed 1 deep, a red board standing on
// it, a green one sunk under it, and a blue one drawn into the reflection only (GXEFFECT_CASTER 2), as the game
// draws its terrain, its water and its models. Each frame is shown (blitted to the window): the water mirrors from
// the frame after one that drew water
enum { kSeabedVertex = 0, kWaterVertex = 4, kStanderVertex = 8, kSunkenVertex = 12, kMirroredVertex = 16,
       kLakeVertices = 20 };

// a lake frame: the seabed and the water shaded as the ground (GXGROUNDSTATE), the boards lit in between; the world
// told drawn before the water (mShade), a 2D draw between the boards (mBroken), the boards drawn as a model's parts
// (mParts: GXDevice::DrawPart, their vertices inBoards'), the camera under the water's level (mUnder)
struct LakeFrame {
    bool mShade, mBroken, mParts, mUnder;
};

static void DrawLake(EffectsScene& s, GXVertexBuffer* inLake, const Vertex* inBoards, const LakeFrame& inFrame)
{
    GXDevice* d = s.mDevice;
    BeginFrame(s);
    GXMATRIX theView = s.mView;
    if (inFrame.mUnder) {
        const float theEye[3] = {2.0f, -11.0f, -9.0f}, theAt[3] = {0.0f, 0.0f, -0.8f};
        LookAt(theEye, theAt, theView);
    }
    GXMATRIX theIdentity = kIdentity;
    d->SetTransform(GXTS_WORLD, &theIdentity);
    d->SetTransform(GXTS_VIEW, &theView);
    d->SetTransform(GXTS_PROJECTION, &s.mProjection);
    d->SetRenderState(GXRS_ZENABLE, TRUE);
    d->SetRenderState(GXRS_LIGHTING, FALSE);
    GXGROUNDSTATE theGround = {};
    theGround.dwMode = GXGROUND_TERRAIN;
    theGround.dvAmbient[0] = theGround.dvAmbient[1] = theGround.dvAmbient[2] = 1.0f;
    theGround.bAllVisible = TRUE;
    d->SetGroundState(&theGround);
    unsigned short theIndices[6];
    memcpy(theIndices, kQuad, sizeof(theIndices));
    d->DrawIndexedPrimitiveVB(GXPT_TRIANGLELIST, inLake, kSeabedVertex, 4, theIndices, 6, 0);
    theGround.dwMode = GXGROUND_NONE;
    d->SetGroundState(&theGround);
    // the boards: lit by the light before them, each its material's colour
    GXLIGHT theLight = {};
    theLight.dltType = GXLIGHT_DIRECTIONAL;
    theLight.dcvDiffuse.r = theLight.dcvDiffuse.g = theLight.dcvDiffuse.b = 1.0f;
    theLight.dvDirection.y = 1.0f;
    d->SetRenderState(GXRS_LIGHTING, TRUE);
    d->SetRenderState(GXRS_COLORVERTEX, FALSE);
    d->SetRenderState(GXRS_DIFFUSEMATERIALSOURCE, GXMCS_MATERIAL);
    d->SetRenderState(GXRS_AMBIENT, 0xff000000);
    d->SetLight(0, &theLight);
    d->LightEnable(0, TRUE);
    static const struct {
        unsigned long mVertex;
        float mColor[3];
    } kBoards[3] = {{kStanderVertex, {1, 0, 0}}, {kSunkenVertex, {0, 1, 0}}, {kMirroredVertex, {0, 0, 1}}};
    for (int b = 0; b < 3; b++) {
        if (b == 2 && inFrame.mBroken)
            DrawQuad(s, kGroundVertex, false);   // (2D: the 3D view ends and begins again)
        d->SetTransform(GXTS_WORLD, &theIdentity);
        d->SetTransform(GXTS_VIEW, &theView);
        d->SetTransform(GXTS_PROJECTION, &s.mProjection);
        d->SetRenderState(GXRS_ZENABLE, TRUE);
        d->SetRenderState(GXRS_LIGHTING, TRUE);
        GXMATERIAL theMaterial = {};
        theMaterial.dcvDiffuse.r = kBoards[b].mColor[0];
        theMaterial.dcvDiffuse.g = kBoards[b].mColor[1];
        theMaterial.dcvDiffuse.b = kBoards[b].mColor[2];
        theMaterial.dcvDiffuse.a = 1.0f;
        d->SetMaterial(&theMaterial);
        if (b == 2)
            GXSetEffect(GXEFFECT_CASTER, 2);
        if (inFrame.mParts) {
            GXPART thePart = {};
            thePart.dwFormat = GXPART_VERTEX_COLOR;
            thePart.lpVertices = inBoards + kBoards[b].mVertex;
            thePart.dwVertexCount = 4;
            thePart.lpIndices = kQuad;
            thePart.dwIndexCount = 6;
            thePart.matWorld = theIdentity;
            thePart.dcvDiffuse = theMaterial.dcvDiffuse;
            d->DrawPart(&thePart);
        } else
            d->DrawIndexedPrimitiveVB(GXPT_TRIANGLELIST, inLake, kBoards[b].mVertex, 4, theIndices, 6, 0);
        if (b == 2)
            GXSetEffect(GXEFFECT_CASTER, 0);
    }
    if (inFrame.mShade)
        GXSetEffect(GXEFFECT_SHADE, GXSHADE_WORLD);
    // the water, laid over the world: its vertices' height is the seabed's under them
    d->SetRenderState(GXRS_LIGHTING, FALSE);
    d->SetRenderState(GXRS_ZWRITEENABLE, FALSE);
    theGround.dwMode = GXGROUND_WATER;
    d->SetGroundState(&theGround);
    d->DrawIndexedPrimitiveVB(GXPT_TRIANGLELIST, inLake, kWaterVertex, 4, theIndices, 6, 0);
    theGround.dwMode = GXGROUND_NONE;
    d->SetGroundState(&theGround);
    d->SetRenderState(GXRS_ZWRITEENABLE, TRUE);
}

// a lake frame read (gx_effects_<inName>.bmp) and shown
static void ShowLake(EffectsScene& s, GXSurface* inPrimary, const char* inName, std::vector<unsigned long>& outPixels)
{
    ReadFrame(s, inName, outPixels);
    RECT theScreen = {0, 0, kSceneWidth, kSceneHeight};
    inPrimary->Blt(&theScreen, s.mBack, NULL, 0, NULL);
}

static void ReflectionTest(GXDirectDraw* inDD, GXSurface* inPrimary)
{
    EffectsScene s = {};
    MakeScene(inDD, s);
    GXVERTEXBUFFERDESC theDesc = {sizeof(theDesc), 0, GXFVF_XYZ | GXFVF_NORMAL | GXFVF_DIFFUSE | GXFVF_TEX1,
                                  kLakeVertices};
    GXVertexBuffer* theLake = NULL;
    inDD->CreateVertexBuffer(&theDesc, &theLake, 0);
    Vertex* v = NULL;
    theLake->Lock(0, (void**)&v, NULL);
    static Vertex sBoards[kLakeVertices];   // (a model's vertices stay where they are)
    for (int i = 0; i < 4; i++) {
        float x = (i & 1) ? 8.0f : -8.0f, y = (i & 2) ? 8.0f : -8.0f, t = (i & 2) ? 1.0f : 0.0f;
        const Vertex theSeabed = {x, y, -1.0f, 0, 0, 1, 0xff504030, 0, 0};
        const Vertex theWater = {x, y, -1.0f, 0, 0, 1, 0x802050a0, 0, 0};
        // the boards stand across the lake at y 0, facing the camera: 2 wide, 3 tall
        const Vertex theStander = {(i & 1) ? 1.0f : -1.0f, 0.0f, t * 3.0f, 0, -1, 0, 0xffffffff, 0, 0};
        const Vertex theSunken = {(i & 1) ? 5.0f : 3.0f, 0.0f, t - 3.0f, 0, -1, 0, 0xffffffff, 0, 0};
        const Vertex theMirrored = {(i & 1) ? -3.0f : -5.0f, 0.0f, t * 3.0f, 0, -1, 0, 0xffffffff, 0, 0};
        v[kSeabedVertex + i] = theSeabed;
        v[kWaterVertex + i] = theWater;
        v[kStanderVertex + i] = theStander;
        v[kSunkenVertex + i] = theSunken;
        v[kMirroredVertex + i] = theMirrored;
    }
    memcpy(sBoards, v, sizeof(sBoards));
    theLake->Unlock();
    SetEffects(GXAA_NONE, false, false, false);
    std::vector<unsigned long> theOff, theFirst, theOn, theShaded, theBroken, theParts, theUnder, theUnderOff;
    const LakeFrame kPlain = {false, false, false, false}, kShaded = {true, false, false, false};
    const LakeFrame kBroken = {false, true, false, false}, kParts = {false, false, true, false};
    const LakeFrame kUnder = {false, false, false, true};
    GXSetEffect(GXEFFECT_WATERREFLECTIONS, 0);
    DrawLake(s, theLake, sBoards, kPlain);
    ShowLake(s, inPrimary, "water_off", theOff);
    GXSetEffect(GXEFFECT_WATERREFLECTIONS, 1);
    DrawLake(s, theLake, sBoards, kPlain);
    ShowLake(s, inPrimary, "water_first", theFirst);
    DrawLake(s, theLake, sBoards, kPlain);
    ShowLake(s, inPrimary, "water_on", theOn);
    DrawLake(s, theLake, sBoards, kShaded);
    ShowLake(s, inPrimary, "water_shaded", theShaded);
    DrawLake(s, theLake, sBoards, kBroken);
    ShowLake(s, inPrimary, "water_broken", theBroken);
    DrawLake(s, theLake, sBoards, kParts);
    ShowLake(s, inPrimary, "water_parts", theParts);
    DrawLake(s, theLake, sBoards, kUnder);
    ShowLake(s, inPrimary, "water_under", theUnder);
    GXSetEffect(GXEFFECT_WATERREFLECTIONS, 0);
    DrawLake(s, theLake, sBoards, kUnder);
    ShowLake(s, inPrimary, "water_under_off", theUnderOff);
    // and in a multisampled scene with every effect, the water a receiver of the shadows as the game draws it
    std::vector<unsigned long> theSceneOff, theSceneOn;
    SetEffects(GXAA_MSAA4, true, true, true);
    DrawLake(s, theLake, sBoards, kShaded);
    ShowLake(s, inPrimary, "water_scene_off", theSceneOff);
    GXSetEffect(GXEFFECT_WATERREFLECTIONS, 1);
    for (int f = 0; f < 2; f++) {
        DrawLake(s, theLake, sBoards, kShaded);
        ShowLake(s, inPrimary, "water_scene", theSceneOn);
    }
    GXSetEffect(GXEFFECT_WATERREFLECTIONS, 0);
    SetEffects(GXAA_NONE, false, false, false);

    // where each board's mirror image is seen (the water before it), and the air over the sunken one
    long theStander = PixelOf(s, 0.0f, 0.0f, -1.5f), theMirrored = PixelOf(s, -4.0f, 0.0f, -1.5f);
    long theOverSunken = PixelOf(s, 4.0f, 0.0f, 2.5f), theBlueBoard = PixelOf(s, -4.0f, 0.0f, 1.5f);
    Check(theFirst == theOff, "reflection: the first frame with it on is drawn as with it off", 0, 0);
    Check(((theOn[theStander] >> 16) & 0xff) > ((theOff[theStander] >> 16) & 0xff) + 20,
          "reflection: the water mirrors the red board standing on it", theOn[theStander], theOff[theStander]);
    Check(Near(theOn[theOverSunken], theOff[theOverSunken], 2),
          "reflection: what is under the water's level is not mirrored", theOn[theOverSunken], theOff[theOverSunken]);
    Check((theOn[theMirrored] & 0xff) > (theOff[theMirrored] & 0xff) + 20,
          "reflection: a board drawn into it only is mirrored", theOn[theMirrored], theOff[theMirrored]);
    Check(Near(theOn[theBlueBoard], theOff[theBlueBoard], 2), "reflection: a board drawn into it only is not drawn",
          theOn[theBlueBoard], theOff[theBlueBoard]);
    Check(theShaded == theOn, "reflection: drawn when the world is told drawn as at the water's draw", 0, 0);
    Check(Near(theBroken[theStander], theOn[theStander], 2) && Near(theBroken[theMirrored], theOn[theMirrored], 2),
          "reflection: a 3D view broken by a 2D draw mirrors all of it", theBroken[theMirrored], theOn[theMirrored]);
    Check(Near(theParts[theStander], theOn[theStander], 2) && Near(theParts[theMirrored], theOn[theMirrored], 2) &&
          Near(theParts[theBlueBoard], theOn[theBlueBoard], 2),
          "reflection: a model's parts are mirrored as its draws are", theParts[theMirrored], theOn[theMirrored]);
    Check(theUnder == theUnderOff, "reflection: none with the camera under the water's level", 0, 0);
    Check(((theSceneOn[theStander] >> 16) & 0xff) > ((theSceneOff[theStander] >> 16) & 0xff) + 20 &&
          Near(theSceneOn[theBlueBoard], theSceneOff[theBlueBoard], 2),
          "reflection: in a multisampled scene with the effects", theSceneOn[theStander], theSceneOff[theStander]);
    theLake->Release();
    s.mVertices->Release();
    s.mDevice->Release();
    s.mZ->Release();
    s.mBack->Release();
}

// The swap chain's format of those a surface offers: plain, never sRGB while a plain one is there (an sRGB swap chain
// gamma-encodes the game's colours a second time)
static void TestSwapFormat()
{
    struct Case {
        const char* mWhat;
        WGPUTextureFormat mOffered[4];
        size_t mCount;
        WGPUTextureFormat mWant;
    };
    static const Case kCases[] = {
        {"swap format: a desktop's list gives BGRA8", {WGPUTextureFormat_BGRA8UnormSrgb, WGPUTextureFormat_BGRA8Unorm,
          WGPUTextureFormat_RGBA8Unorm}, 3, WGPUTextureFormat_BGRA8Unorm},
        {"swap format: Android's list (sRGB first, no BGRA8) gives RGBA8", {WGPUTextureFormat_RGBA8UnormSrgb,
          WGPUTextureFormat_RGBA8Unorm}, 2, WGPUTextureFormat_RGBA8Unorm},
        {"swap format: another plain format before an sRGB one", {WGPUTextureFormat_BGRA8UnormSrgb,
          WGPUTextureFormat_RGB10A2Unorm}, 2, WGPUTextureFormat_RGB10A2Unorm},
        {"swap format: only sRGB offered gives the first", {WGPUTextureFormat_RGBA8UnormSrgb,
          WGPUTextureFormat_BGRA8UnormSrgb}, 2, WGPUTextureFormat_RGBA8UnormSrgb},
        {"swap format: none offered gives BGRA8", {}, 0, WGPUTextureFormat_BGRA8Unorm},
    };
    for (const Case& c : kCases) {
        WGPUTextureFormat theGot = GXChooseSwapFormat(c.mOffered, c.mCount);
        Check(theGot == c.mWant, c.mWhat, (unsigned long)theGot, (unsigned long)c.mWant);
    }
}

int main(int argc, char** argv)
{
    TestSwapFormat();
    int theFrames = 30;
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "--frames") && i + 1 < argc)
            theFrames = atoi(argv[++i]);
    PlatWindowSetAppName("gxtest", 0);
    if (!PlatWindowSystemStart()) {
        printf("FAIL no window system: %s\n", PlatWindowLastError());
        return 1;
    }
    PlatWindow* theWindow = PlatWindowCreateAt("GX test", 100, 100, 300, 250, 0);
    if (theWindow == NULL) {
        printf("FAIL no window: %s\n", PlatWindowLastError());
        return 1;
    }
    if (!PlatFontRegisterBuiltIn()) {
        printf("FAIL built-in fonts\n");
        return 1;
    }
    PlatFont* theFont = PlatFontCreate("Arial", -16, 0, 0, 0, 1);
    GXDirectDraw* theDD = NULL;
    if (GXDirectDrawCreate(NULL, &theDD) != GX_OK) {
        printf("FAIL no GX device\n");
        return 1;
    }
    theDD->SetCooperativeLevel(theWindow, GXSCL_NORMAL);
    GXSURFACEDESC thePrimaryDesc = {};
    thePrimaryDesc.dwSize = sizeof(thePrimaryDesc);
    thePrimaryDesc.dwFlags = GXSD_CAPS;
    thePrimaryDesc.ddsCaps.dwCaps = GXSCAPS_PRIMARYSURFACE;
    GXSurface* thePrimary = NULL;
    theDD->CreateSurface(&thePrimaryDesc, &thePrimary, NULL);
    GXSurface* theBack = Create(theDD, GXSCAPS_OFFSCREENPLAIN | GXSCAPS_3DDEVICE, 64, 64, 32, false);
    GXSurface* theZ = Create(theDD, GXSCAPS_ZBUFFER, 64, 64, 32, false);
    theBack->AddAttachedSurface(theZ);
    GXSurface* theTexture = Create(theDD, GXSCAPS_TEXTURE, 16, 16, 32, true);
    GXSurface* theSprite = Create(theDD, GXSCAPS_OFFSCREENPLAIN, 8, 8, 16, false);

    // 1. colour fill on the GPU-side back buffer
    GXBLTFX theFX = {sizeof(GXBLTFX), 0x00336699};
    theBack->Blt(NULL, NULL, NULL, GXBLT_COLORFILL, &theFX);
    Check(Pixel(theBack, 10, 10) == 0x336699, "colour fill (GPU)", Pixel(theBack, 10, 10), 0x336699);

    // 2. a CPU-side 565 sprite with a colour key, blitted keyed onto the back buffer (GPU) and onto a CPU surface
    GXSURFACEDESC theDesc = {};
    theDesc.dwSize = sizeof(theDesc);
    theSprite->Lock(NULL, &theDesc, 0, NULL);
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++)
            ((unsigned short*)((unsigned char*)theDesc.lpSurface + y * theDesc.lPitch))[x] = x < 4 ? 0xf800 : 0x001f;
    theSprite->Unlock(NULL);
    GXCOLORKEY theKey = {0x001f, 0x001f};
    theSprite->SetColorKey(GXCKEY_SRCBLT, &theKey);
    RECT theDest = {20, 20, 28, 28};
    theBack->Blt(&theDest, theSprite, NULL, GXBLT_KEYSRC, NULL);
    Check(Pixel(theBack, 21, 21) == 0xff0000, "keyed blit, opaque texel", Pixel(theBack, 21, 21), 0xff0000);
    Check(Pixel(theBack, 26, 21) == 0x336699, "keyed blit, keyed texel", Pixel(theBack, 26, 21), 0x336699);
    // the same sprite stretched to three times its size (the game's mouse pointer at a scale): smoothed, and none of
    // the key's blue in the opaque texels beside the keyed ones, which stay keyed
    RECT theStretched = {34, 34, 58, 58};
    theBack->Blt(&theStretched, theSprite, NULL, GXBLT_KEYSRC, NULL);
    Check(Pixel(theBack, 36, 40) == 0xff0000, "stretched keyed blit, opaque texel", Pixel(theBack, 36, 40), 0xff0000);
    Check(Pixel(theBack, 45, 40) == 0xff0000, "stretched keyed blit, the opaque texel beside the key has none of it",
          Pixel(theBack, 45, 40), 0xff0000);
    Check(Pixel(theBack, 48, 40) == 0x336699, "stretched keyed blit, the keyed texel beside the opaque one",
          Pixel(theBack, 48, 40), 0x336699);
    Check(Pixel(theBack, 55, 40) == 0x336699, "stretched keyed blit, keyed texel", Pixel(theBack, 55, 40), 0x336699);
    theBack->Blt(&theStretched, NULL, NULL, GXBLT_COLORFILL, &theFX);   // as it was, for the checks below
    GXSurface* theCPU = Create(theDD, GXSCAPS_OFFSCREENPLAIN, 16, 16, 16, false);
    GXBLTFX theGreen = {sizeof(GXBLTFX), 0x07e0};
    theCPU->Blt(NULL, NULL, NULL, GXBLT_COLORFILL, &theGreen);
    RECT theDest2 = {0, 0, 8, 8};
    theCPU->Blt(&theDest2, theSprite, NULL, GXBLT_KEYSRC, NULL);
    Check(Pixel(theCPU, 1, 1) == 0xf800 && Pixel(theCPU, 6, 1) == 0x07e0, "keyed blit (CPU)", Pixel(theCPU, 6, 1), 0x07e0);

    // 3. a textured, vertex-coloured quad in 2D mode (identity world/view, pixel projection)
    theTexture->Lock(NULL, &theDesc, 0, NULL);
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++)
            ((unsigned long*)((unsigned char*)theDesc.lpSurface + y * theDesc.lPitch))[x] = 0xff00ff00;
    theTexture->Unlock(NULL);
    GXDevice* theDevice = NULL;
    theDD->CreateDevice(GXIID_HALDevice, theBack, &theDevice);
    GXMATRIX theIdentity = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    GXMATRIX theProjection = theIdentity;
    theProjection._11 = 2.0f / 64;
    theProjection._41 = -1.0f;
    theProjection._22 = -2.0f / 64;
    theProjection._42 = 1.0f;
    theDevice->SetTransform(GXTS_WORLD, &theIdentity);
    theDevice->SetTransform(GXTS_VIEW, &theIdentity);
    theDevice->SetTransform(GXTS_PROJECTION, &theProjection);
    theDevice->SetRenderState(GXRS_LIGHTING, FALSE);
    theDevice->SetRenderState(GXRS_ZENABLE, FALSE);
    theDevice->SetRenderState(GXRS_CULLMODE, GXCULL_NONE);
    theDevice->SetTexture(0, theTexture);
    theDevice->SetTextureStageState(0, GXTSS_COLOROP, GXTOP_MODULATE);
    theDevice->SetTextureStageState(0, GXTSS_COLORARG1, GXTA_TEXTURE);
    theDevice->SetTextureStageState(0, GXTSS_COLORARG2, GXTA_DIFFUSE);
    GXVERTEXBUFFERDESC theVBDesc = {sizeof(theVBDesc), 0, GXFVF_XYZ | GXFVF_NORMAL | GXFVF_DIFFUSE | GXFVF_TEX1, 64};
    GXVertexBuffer* theVB = NULL;
    theDD->CreateVertexBuffer(&theVBDesc, &theVB, 0);
    Vertex* v = NULL;
    theVB->Lock(0, (void**)&v, NULL);
    const float q[4][2] = {{40, 40}, {60, 40}, {40, 60}, {60, 60}};
    for (int i = 0; i < 4; i++) {
        Vertex theVertex = {q[i][0], q[i][1], 0.5f, 0, 0, -1, 0xff8080ff, (float)(i & 1), (float)(i >> 1)};
        v[i] = theVertex;
    }
    theVB->Unlock();
    unsigned short theIndices[6] = {0, 1, 2, 2, 1, 3};
    theDevice->BeginScene();
    theDevice->DrawIndexedPrimitiveVB(GXPT_TRIANGLELIST, theVB, 0, 4, theIndices, 6, 0);
    theDevice->EndScene();
    unsigned long theQuad = Pixel(theBack, 50, 50);
    Check(Near(theQuad, 0x008000, 2), "textured quad (green x vertex colour)", theQuad, 0x008000);
    Check(Pixel(theBack, 39, 50) == 0x336699 && Pixel(theBack, 40, 50) != 0x336699, "quad left edge at x = 40 (pixel centres)",
          Pixel(theBack, 40, 50), 0x008000);

    // 4. lit draw: one directional light from the camera, white material
    theDevice->SetRenderState(GXRS_LIGHTING, TRUE);
    theDevice->SetRenderState(GXRS_COLORVERTEX, FALSE);
    theDevice->SetRenderState(GXRS_DIFFUSEMATERIALSOURCE, GXMCS_MATERIAL);
    theDevice->SetTexture(0, NULL);
    theDevice->SetTextureStageState(0, GXTSS_COLOROP, GXTOP_DISABLE);
    GXMATERIAL theMaterial = {};
    theMaterial.dcvDiffuse.r = 1.0f;
    theMaterial.dcvDiffuse.g = 0.5f;
    theMaterial.dcvDiffuse.a = 1.0f;
    theDevice->SetMaterial(&theMaterial);
    GXLIGHT theLight = {};
    theLight.dltType = GXLIGHT_DIRECTIONAL;
    theLight.dcvDiffuse.r = theLight.dcvDiffuse.g = theLight.dcvDiffuse.b = 1.0f;
    theLight.dvDirection.z = 1.0f;   // travels away from the viewer: lights normals facing -z
    theDevice->SetLight(0, &theLight);
    theDevice->LightEnable(0, TRUE);
    theVB->Lock(0, (void**)&v, NULL);
    for (int i = 0; i < 4; i++) {
        v[i].x -= 30;
        v[i].y -= 30;
    }
    theVB->Unlock();
    theDevice->DrawIndexedPrimitiveVB(GXPT_TRIANGLELIST, theVB, 0, 4, theIndices, 6, 0);
    unsigned long theLit = Pixel(theBack, 20, 20);
    Check(Near(theLit, 0xff8000, 2), "lit quad (material diffuse x light)", theLit, 0xff8000);

    // 5. z: a far quad behind a near one
    theDevice->SetRenderState(GXRS_LIGHTING, FALSE);
    theDevice->SetRenderState(GXRS_ZENABLE, TRUE);
    theDevice->SetRenderState(GXRS_ZWRITEENABLE, TRUE);
    theDevice->SetRenderState(GXRS_ZFUNC, GXCMP_LESSEQUAL);
    GXRECT theAll = {0, 0, 64, 64};
    theDevice->Clear(1, &theAll, GXCLEAR_ZBUFFER, 0, 1.0f, 0);
    theVB->Lock(0, (void**)&v, NULL);
    const float z[2] = {0.2f, 0.8f};
    const unsigned long c[2] = {0xffff0000, 0xff0000ff};
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 4; i++) {
            Vertex theVertex = {q[i][0] - 40 + 2, q[i][1] - 40 + 40, z[k], 0, 0, -1, c[k], 0, 0};
            v[4 + k * 4 + i] = theVertex;
        }
    theVB->Unlock();
    theDevice->DrawIndexedPrimitiveVB(GXPT_TRIANGLELIST, theVB, 4, 4, theIndices, 6, 0);
    theDevice->DrawIndexedPrimitiveVB(GXPT_TRIANGLELIST, theVB, 8, 4, theIndices, 6, 0);
    Check(Pixel(theBack, 10, 50) == 0xff0000, "z test keeps the near quad", Pixel(theBack, 10, 50), 0xff0000);

    // 6. text on the GPU-side back buffer (premultiplied, blended on the GPU) and on a CPU-side 565 surface
    RECT theText = {0, 0, 64, 24};
    theBack->DrawText(theText, DrawHello, theFont);
    bool theYellow = false;
    for (int y = 4; y < 20 && !theYellow; y++)
        for (int x = 4; x < 40 && !theYellow; x++)
            theYellow = Pixel(theBack, x, y) == 0xffff00;
    Check(theYellow, "GPU text has full-coverage yellow pixels", 0, 0);
    GXSurface* theTextSurface = Create(theDD, GXSCAPS_OFFSCREENPLAIN, 64, 24, 16, false);
    if (theTextSurface->DrawText(theText, DrawHello, theFont) == GX_OK) {
        bool theAny = false;
        for (int y = 4; y < 20 && !theAny; y++)
            for (int x = 4; x < 40 && !theAny; x++)
                theAny = Pixel(theTextSurface, x, y) == 0xffe0;
        Check(theAny, "CPU text on a 565 surface", 0, 0);
    } else
        Check(false, "DrawText (CPU)", 0, 0);

    EffectsTest(theDD);   // 8 (before 7: it presents nothing)
    ReflectionTest(theDD, thePrimary);   // 9 (before 7: its frames are not read between presents on a thread)

    // 7. present to the window: draw, read back, present (the harness reads each frame back before it is
    // presented), on a second thread as the game's graphics thread does, while this thread pumps the events
    struct PresentJob {
        GXSurface* mBack;
        GXSurface* mPrimary;
        int mFrames;
        volatile LONG mDone;
        int mFailed;
    } theJob = {theBack, thePrimary, theFrames, 0, 0};
    HANDLE theThread = CreateThread(NULL, 0, [](void* inJob) -> DWORD {
        PresentJob* j = (PresentJob*)inJob;
        for (int f = 0; f < j->mFrames; f++) {
            RECT theScreen = {0, 0, 64, 64};
            GXBLTFX theFrameFill = {sizeof(GXBLTFX), (unsigned long)(0x00101010 * (f % 8))};
            j->mBack->Blt(NULL, NULL, NULL, GXBLT_COLORFILL, &theFrameFill);
            if (Pixel(j->mBack, 1, 1) != theFrameFill.dwFillColor) {
                j->mFailed = 1;
                break;
            }
            j->mPrimary->Blt(&theScreen, j->mBack, NULL, 0, NULL);
        }
        InterlockedExchange(&j->mDone, 1);
        return 0;
    }, &theJob, 0, NULL);
    while (!theJob.mDone) {
        PlatInputEvent theEvent;
        while (PlatWindowPollEvent(&theEvent)) {
        }
        Sleep(1);
    }
    WaitForSingleObject(theThread, INFINITE);
    CloseHandle(theThread);
    Check(!theJob.mFailed, "read-back between presents (graphics thread)", 0, 0);
    printf("presented %d frames (each read back first)\n", theFrames);
    theVB->Release();
    theDevice->Release();
    theTextSurface->Release();
    theCPU->Release();
    theSprite->Release();
    theTexture->Release();
    theZ->Release();
    theBack->Release();
    thePrimary->Release();
    theDD->Release();
    PlatFontDestroy(theFont);
    PlatWindowDestroy(theWindow);
    PlatWindowSystemStop();
    printf("%s (%d failed)\n", gFailures ? "FAIL" : "PASS", gFailures);
    return gFailures ? 1 : 0;
}
