// The WONAPI GUI's images on the platform layer (WONLobbyPlatform.h): native images in software surfaces, 1-bit
// masks, icons, cursors, DisplayContext::CreateImage and the raw images' platform conversions. Replaces the GDI
// backend's MSNativeImage.cpp, MSRawImage.cpp and DisplayContext.cpp; GDI's results are kept (a mask draws as
// SRCAND then SRCPAINT, a new bitmap is black, the alpha byte of a device bitmap reads back as 0).
#include <windows.h>
#include <string>
#include <string.h>
#include <list>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <math.h>
#include "lle/LowLevelEngine.h"
#include "ee/EEWonNet.h"
#include "ee/wonapi/WONLobbyResource.h"
#include "ee/wonapi/WONLobbyGUI.h"
#include "ee/wonapi/WONLobbyPlatform.h"

namespace WONAPI {

// ---- the scale (WONLobbyPlatform.h)

static float sGUIScale = 1.0f;
static std::map<const SurfaceBase*, float> sSurfaceScales;   // the images' surfaces whose scale is not 1

float PlatGUIGetScale() { return sGUIScale; }

void PlatGUISetScale(float inScale) { sGUIScale = inScale > 0.0f ? inScale : 1.0f; }

float PlatSurfaceGetScale(const SurfaceBase* inSurface)
{
    std::map<const SurfaceBase*, float>::const_iterator theFound = sSurfaceScales.find(inSurface);
    return theFound != sSurfaceScales.end() ? theFound->second : 1.0f;
}

void PlatSurfaceSetScale(const SurfaceBase* inSurface, float inScale)
{
    if (inScale == 0.0f || inScale == 1.0f)
        sSurfaceScales.erase(inSurface);
    else
        sSurfaceScales[inSurface] = inScale;
}

static float sPointerScale = 1.0f;

float PlatGUIGetPointerScale() { return sPointerScale; }

void PlatGUISetPointerScale(float inScale) { sPointerScale = inScale > 0.0f ? inScale : 1.0f; }

// ---- masks and icons

PlatNativeMask::PlatNativeMask(DisplayContext* inContext, int inWidth, int inHeight, int inBytesPerRow,
                               const unsigned char* inBits)
    : NativeMask(inContext), mWidth(inWidth), mHeight(inHeight), mBytesPerRow(inBytesPerRow)
{
    this->mBits.assign(inBits, inBits + (size_t)inBytesPerRow * (inHeight > 0 ? inHeight : 0));
}

PlatNativeMask::~PlatNativeMask() {}

PlatNativeIcon::~PlatNativeIcon() {}

// ---- native images

static SmartPtr<SurfaceBase> NewSurface(int inWidth, int inHeight)
{
    SmartPtr<SurfaceBase> theSurface = SurfaceBase::GetNewSurface(SurfaceFormat_32);
    if (inWidth < 0)
        inWidth = 0;
    if (inHeight < 0)
        inHeight = 0;
    theSurface->Create(inWidth, inHeight);
    if (theSurface->GetPixelsBase() != NULL)
        memset(theSurface->GetPixelsBase(), 0, (size_t)theSurface->GetBytesPerRow() * inHeight);
    return theSurface;
}

// A new image of the given size, black (CreateCompatibleBitmap), with its own display context on its surface
// The surface is the image's size at its scale: at the least a pixel a side of an image that has a size
PlatNativeImage::PlatNativeImage(DisplayContext* inContext, int inWidth, int inHeight, float inScale)
    : NativeImage(inContext)
{
    this->mScale = inScale > 0.0f ? inScale : PlatGUIGetScale();
    int theWidth = PlatGUIScaled(inWidth, this->mScale), theHeight = PlatGUIScaled(inHeight, this->mScale);
    if (inWidth > 0 && theWidth < 1)
        theWidth = 1;
    if (inHeight > 0 && theHeight < 1)
        theHeight = 1;
    this->mSurface = NewSurface(theWidth, theHeight);
    PlatSurfaceSetScale(this->mSurface.get(), this->mScale);
    this->mWidth = (unsigned short)inWidth;
    this->mHeight = (unsigned short)inHeight;
    this->mDisplayContext = new DisplayContext(this->mSurface.get());
}

PlatNativeImage::~PlatNativeImage()
{
    delete this->mGraphics;
    this->mGraphics = NULL;
    PlatSurfaceSetScale(this->mSurface.get(), 0.0f);
}

uint32_t* PlatNativeImage::GetPixels() { return (uint32_t*)this->mSurface->GetPixelsBase(); }
int PlatNativeImage::GetPitchPixels() { return this->mSurface->GetPixelsPerRow(); }

Graphics* PlatNativeImage::PlatformGetGraphics() { return new PlatGraphics; }

// Copies part of the image into the context's surface, within its clip (BitBlt SRCCOPY); with a transparency mask
// the destination is first ANDed with the mask (set bits: white, kept) and then ORed with the image (SRCAND,
// SRCPAINT): a masked pixel keeps the destination when the image is black there, as the raw images make it.
// The rectangle is in the image's pixels and x, y in the lobby's: each is taken to its surface's device pixels
// (PlatGUIScaled). Where the two device rectangles have one size the pixels are copied as they are (an image
// drawn into onto another, a picture at scale 1). Where they differ the source is resampled over the destination,
// smoothly, from inside its own rectangle only (a piece of a sheet takes nothing of its neighbours), and a masked
// pixel is left out of the smoothing: the destination is kept where the pixels that are not masked have less than
// half the weight
void PlatNativeImage::Draw(DisplayContext* inContext, int x, int y, int left, int top, int width, int height)
{
    if (inContext == NULL || inContext->mSurface == NULL)
        return;
    SurfaceBase* theDest = inContext->mSurface;
    SurfaceBase* theSource = this->mSurface.get();
    float theSourceScale = this->mScale, theDestScale = PlatSurfaceGetScale(theDest);
    // the source rectangle inside the image (GDI reads nothing outside a bitmap)
    if (left < 0) { x -= left; width += left; left = 0; }
    if (top < 0) { y -= top; height += top; top = 0; }
    if (left + width > this->mWidth)
        width = this->mWidth - left;
    if (top + height > this->mHeight)
        height = this->mHeight - top;
    if (width <= 0 || height <= 0)
        return;
    // the two rectangles in device pixels
    int theFromX1 = PlatGUIScaled(left, theSourceScale), theFromX2 = PlatGUIScaled(left + width, theSourceScale);
    int theFromY1 = PlatGUIScaled(top, theSourceScale), theFromY2 = PlatGUIScaled(top + height, theSourceScale);
    theFromX2 = (std::min)(theFromX2, theSource->GetWidth());
    theFromY2 = (std::min)(theFromY2, theSource->GetHeight());
    int theToX1 = PlatGUIScaled(x, theDestScale), theToX2 = PlatGUIScaled(x + width, theDestScale);
    int theToY1 = PlatGUIScaled(y, theDestScale), theToY2 = PlatGUIScaled(y + height, theDestScale);
    int theFromWidth = theFromX2 - theFromX1, theFromHeight = theFromY2 - theFromY1;
    int theToWidth = theToX2 - theToX1, theToHeight = theToY2 - theToY1;
    if (theSourceScale == theDestScale) {   // one scale: no resampling, whatever the two roundings say
        theToWidth = theFromWidth;
        theToHeight = theFromHeight;
        theToX2 = theToX1 + theToWidth;
        theToY2 = theToY1 + theToHeight;
    }
    if (theFromWidth <= 0 || theFromHeight <= 0 || theToWidth <= 0 || theToHeight <= 0)
        return;
    // the destination clip
    int theClipX1, theClipY1, theClipX2, theClipY2;
    theDest->GetClipRect(theClipX1, theClipY1, theClipX2, theClipY2);
    int theX1 = (std::max)(theToX1, theClipX1), theY1 = (std::max)(theToY1, theClipY1);
    int theX2 = (std::min)(theToX2 - 1, theClipX2), theY2 = (std::min)(theToY2 - 1, theClipY2);
    if (theX2 < theX1 || theY2 < theY1)
        return;
    const uint32_t* theSourcePixels = (const uint32_t*)theSource->GetPixelsBase();
    int theSourcePitch = theSource->GetPixelsPerRow();
    uint32_t* theDestPixels = (uint32_t*)theDest->GetPixelsBase();
    int theDestPitch = theDest->GetPixelsPerRow();
    if (theSourcePixels == NULL || theDestPixels == NULL)
        return;
    PlatNativeMask* theMask = static_cast<PlatNativeMask*>(this->mTransparentMask.get());
    // the alphas (mAlpha), when the image has them: they say what the mask would
    const unsigned char* theAlpha = NULL;
    int theAlphaPitch = theSource->GetWidth();
    if (this->mAlpha.size() == (size_t)theAlphaPitch * theSource->GetHeight() && !this->mAlpha.empty()) {
        theAlpha = this->mAlpha.data();
        theMask = NULL;
    }
    // a device pixel of the source in the mask's (the image's) pixels
    double theMaskStep = 1.0 / theSourceScale;
    if (theFromWidth == theToWidth && theFromHeight == theToHeight) {
        for (int j = theY1; j <= theY2; j++) {
            int theFromY = theFromY1 + (j - theToY1);
            const uint32_t* theFrom = theSourcePixels + (size_t)theFromY * theSourcePitch + theFromX1 + (theX1 - theToX1);
            uint32_t* theTo = theDestPixels + (size_t)j * theDestPitch + theX1;
            int theCount = theX2 - theX1 + 1;
            if (theAlpha != NULL) {
                const unsigned char* theA = theAlpha + (size_t)theFromY * theAlphaPitch + theFromX1 + (theX1 - theToX1);
                for (int k = 0; k < theCount; k++) {
                    unsigned int a = theA[k];
                    if (a == 255)
                        theTo[k] = theFrom[k] & 0x00FFFFFF;
                    else if (a != 0) {
                        uint32_t s = theFrom[k], d = theTo[k];
                        uint32_t theRed = (((s >> 16) & 0xff) * a + ((d >> 16) & 0xff) * (255 - a) + 127) / 255;
                        uint32_t theGreen = (((s >> 8) & 0xff) * a + ((d >> 8) & 0xff) * (255 - a) + 127) / 255;
                        uint32_t theBlue = ((s & 0xff) * a + (d & 0xff) * (255 - a) + 127) / 255;
                        theTo[k] = (theRed << 16) | (theGreen << 8) | theBlue;
                    }
                }
                continue;
            }
            int theMaskY = theSourceScale == 1.0f ? theFromY : (int)((theFromY + 0.5) * theMaskStep);
            if (theMask == NULL || theMaskY >= theMask->mHeight) {
                memcpy(theTo, theFrom, (size_t)theCount * 4);
                continue;
            }
            for (int k = 0; k < theCount; k++) {
                int theFromX = theFromX1 + (theX1 - theToX1) + k;
                int theMaskX = theSourceScale == 1.0f ? theFromX : (int)((theFromX + 0.5) * theMaskStep);
                bool theTransparent = theMaskX < theMask->mWidth && theMask->IsTransparent(theMaskX, theMaskY);
                theTo[k] = (theTransparent ? theTo[k] : 0) | theFrom[k];
            }
        }
        return;
    }
    double theStepX = (double)theFromWidth / theToWidth, theStepY = (double)theFromHeight / theToHeight;
    for (int j = theY1; j <= theY2; j++) {
        double theV = theFromY1 + (j - theToY1 + 0.5) * theStepY - 0.5;
        int theV0 = (int)floor(theV);
        double theFY = theV - theV0;
        int theRows[2] = {(std::min)((std::max)(theV0, theFromY1), theFromY2 - 1),
                          (std::min)((std::max)(theV0 + 1, theFromY1), theFromY2 - 1)};
        uint32_t* theTo = theDestPixels + (size_t)j * theDestPitch;
        for (int k = theX1; k <= theX2; k++) {
            double theU = theFromX1 + (k - theToX1 + 0.5) * theStepX - 0.5;
            int theU0 = (int)floor(theU);
            double theFX = theU - theU0;
            int theColumns[2] = {(std::min)((std::max)(theU0, theFromX1), theFromX2 - 1),
                                 (std::min)((std::max)(theU0 + 1, theFromX1), theFromX2 - 1)};
            double theRed = 0.0, theGreen = 0.0, theBlue = 0.0, theWeight = 0.0;
            for (int n = 0; n < 4; n++) {
                int theFromX = theColumns[n & 1], theFromY = theRows[n >> 1];
                double theShare = ((n & 1) ? theFX : 1.0 - theFX) * ((n >> 1) ? theFY : 1.0 - theFY);
                if (theMask != NULL) {
                    int theMaskX = (int)((theFromX + 0.5) * theMaskStep), theMaskY = (int)((theFromY + 0.5) * theMaskStep);
                    if (theMaskX < theMask->mWidth && theMaskY < theMask->mHeight &&
                        theMask->IsTransparent(theMaskX, theMaskY))
                        continue;
                }
                if (theAlpha != NULL)
                    theShare *= theAlpha[(size_t)theFromY * theAlphaPitch + theFromX] / 255.0;
                uint32_t thePixel = theSourcePixels[(size_t)theFromY * theSourcePitch + theFromX];
                theRed += ((thePixel >> 16) & 0xff) * theShare;
                theGreen += ((thePixel >> 8) & 0xff) * theShare;
                theBlue += (thePixel & 0xff) * theShare;
                theWeight += theShare;
            }
            // theWeight: how much of the pixel the image covers. The image's colour there goes over the
            // destination by that much, so an enlarged edge is soft, of a masked image too
            if (theWeight < 1.0 / 512.0)
                continue;
            theRed /= theWeight;
            theGreen /= theWeight;
            theBlue /= theWeight;
            if (theWeight < 1.0) {
                uint32_t d = theTo[k];
                theRed = theRed * theWeight + ((d >> 16) & 0xff) * (1.0 - theWeight);
                theGreen = theGreen * theWeight + ((d >> 8) & 0xff) * (1.0 - theWeight);
                theBlue = theBlue * theWeight + (d & 0xff) * (1.0 - theWeight);
            }
            theTo[k] = ((uint32_t)(theRed + 0.5) << 16) | ((uint32_t)(theGreen + 0.5) << 8) | (uint32_t)(theBlue + 0.5);
        }
    }
}

// A 32-bit raw copy (GetDIBits: the alpha byte reads 0); with a mask the raw image is transparent and its opaque
// pixels get alpha 0xff
SmartPtr<RawImage32> PlatNativeImage::GetRaw()
{
    int theWidth = this->GetWidth(), theHeight = this->GetHeight();
    SmartPtr<RawImage32> theImage = new RawImage32(theWidth, theHeight);
    const uint32_t* thePixels = this->GetPixels();
    int thePitch = this->GetPitchPixels();
    PlatNativeMask* theMask = static_cast<PlatNativeMask*>(this->mTransparentMask.get());
    if (theMask != NULL)
        theImage->mDoTransparency = true;
    // an image at a scale gives the device pixel at the middle of each of its own
    int theDeviceWidth = this->mSurface->GetWidth(), theDeviceHeight = this->mSurface->GetHeight();
    for (int y = 0; y < theHeight; y++) {
        DWORD* theRow = theImage->mImageData + (size_t)y * theWidth;
        int theY = this->mScale == 1.0f ? y : (std::min)((int)((y + 0.5) * this->mScale), theDeviceHeight - 1);
        for (int x = 0; x < theWidth; x++) {
            int theX = this->mScale == 1.0f ? x : (std::min)((int)((x + 0.5) * this->mScale), theDeviceWidth - 1);
            DWORD thePixel = thePixels[(size_t)theY * thePitch + theX] & 0x00FFFFFF;
            if (this->mAlpha.size() == (size_t)theDeviceWidth * theDeviceHeight && !this->mAlpha.empty()) {
                thePixel |= (DWORD)this->mAlpha[(size_t)theY * theDeviceWidth + theX] << 24;
                theImage->mDoTransparency = true;
            } else if (theMask != NULL &&
                       !(x < theMask->mWidth && y < theMask->mHeight && theMask->IsTransparent(x, y)))
                thePixel |= 0xff000000;
            theRow[x] = thePixel;
        }
    }
    return theImage;
}

// A copy of the pixels sharing the transparency mask
SmartPtr<Image> PlatNativeImage::Duplicate()
{
    SmartPtr<PlatNativeImage> theCopy = new PlatNativeImage(this->mDisplayContext.get(), this->mWidth, this->mHeight,
                                                            this->mScale);
    if (theCopy->mSurface->GetPixelsBase() != NULL && this->mSurface->GetPixelsBase() != NULL)
        memcpy(theCopy->mSurface->GetPixelsBase(), this->mSurface->GetPixelsBase(),
               (size_t)this->mSurface->GetBytesPerRow() * this->mSurface->GetHeight());
    theCopy->mTransparentMask = this->mTransparentMask;
    theCopy->mAlpha = this->mAlpha;
    return theCopy.get();
}

// An icon of the image and its mask (the lobby surface has no window icons to show it in)
SmartPtr<NativeIcon> PlatNativeImage::GetIcon()
{
    return new PlatNativeIcon(this->mDisplayContext.get(), this);
}

// A cursor from the image and its mask; as the original, the hot spot is (0, 0) whatever is asked for
SmartPtr<Cursor> PlatNativeImage::GetCursor(int, int)
{
    SmartPtr<RawImage32> theRaw = this->GetRaw();
    int theCount = this->GetWidth() * this->GetHeight();
    std::vector<uint32_t> thePixels(theRaw->mImageData, theRaw->mImageData + theCount);
    if (!theRaw->mDoTransparency)
        for (int i = 0; i < theCount; i++)
            thePixels[i] |= 0xff000000;
    return new PlatCursor(thePixels.data(), this->GetWidth(), this->GetHeight(), 0, 0);
}

bool PlatGUIImageAtScale(Image* inImage)
{
    PlatNativeImage* theImage = dynamic_cast<PlatNativeImage*>(inImage);
    return theImage != NULL && theImage->mScale == PlatGUIGetScale();
}

SmartPtr<NativeImage> PlatGUIStretchImage(NativeImage* inImage, int inWidth, int inHeight)
{
    PlatNativeImage* theSource = dynamic_cast<PlatNativeImage*>(inImage);
    if (theSource == NULL || theSource->GetPixels() == NULL || inWidth <= 0 || inHeight <= 0)
        return NULL;
    SmartPtr<PlatNativeImage> theImage = new PlatNativeImage(theSource->mDisplayContext.get(), inWidth, inHeight);
    int theFromWidth = theSource->mSurface->GetWidth(), theFromHeight = theSource->mSurface->GetHeight();
    int theToWidth = theImage->mSurface->GetWidth(), theToHeight = theImage->mSurface->GetHeight();
    const uint32_t* theFrom = theSource->GetPixels();
    uint32_t* theTo = theImage->GetPixels();
    int theFromPitch = theSource->GetPitchPixels(), theToPitch = theImage->GetPitchPixels();
    if (theTo == NULL || theFromWidth <= 0 || theFromHeight <= 0)
        return NULL;
    double theStepX = (double)theFromWidth / theToWidth, theStepY = (double)theFromHeight / theToHeight;
    for (int j = 0; j < theToHeight; j++) {
        double theV = (j + 0.5) * theStepY - 0.5;
        int theV0 = (int)floor(theV);
        int theFY = (int)((theV - theV0) * 256.0);
        const uint32_t* theRow0 = theFrom + (size_t)(std::min)((std::max)(theV0, 0), theFromHeight - 1) * theFromPitch;
        const uint32_t* theRow1 = theFrom + (size_t)(std::min)((std::max)(theV0 + 1, 0), theFromHeight - 1) * theFromPitch;
        uint32_t* theOut = theTo + (size_t)j * theToPitch;
        for (int i = 0; i < theToWidth; i++) {
            double theU = (i + 0.5) * theStepX - 0.5;
            int theU0 = (int)floor(theU);
            int theFX = (int)((theU - theU0) * 256.0);
            int theX0 = (std::min)((std::max)(theU0, 0), theFromWidth - 1);
            int theX1 = (std::min)((std::max)(theU0 + 1, 0), theFromWidth - 1);
            uint32_t thePixel = 0;
            for (int theShift = 0; theShift < 24; theShift += 8) {
                int theTop = (int)((theRow0[theX0] >> theShift) & 0xff) * (256 - theFX) + (int)((theRow0[theX1] >> theShift) & 0xff) * theFX;
                int theBottom = (int)((theRow1[theX0] >> theShift) & 0xff) * (256 - theFX) + (int)((theRow1[theX1] >> theShift) & 0xff) * theFX;
                thePixel |= (uint32_t)((theTop * (256 - theFY) + theBottom * theFY + 32768) >> 16) << theShift;
            }
            theOut[i] = thePixel;
        }
    }
    return theImage.get();
}

// Creates a blank (black) image of the given size for this display context
SmartPtr<NativeImage> DisplayContext::CreateImage(int width, int height)
{
    return new PlatNativeImage(this, width, height);
}

// ---- raw image conversions (the platform parts of RawImage32/8/1)

// A native image of the 32-bit pixels (CreateDIBitmap: the alpha byte is not kept)
SmartPtr<NativeImage> RawImage32::CreateNativeImage(DisplayContext* context)
{
    SmartPtr<PlatNativeImage> theImage = new PlatNativeImage(context, this->GetWidth(), this->GetHeight(), 1.0f);
    uint32_t* thePixels = theImage->GetPixels();
    int thePitch = theImage->GetPitchPixels();
    for (int y = 0; y < this->mHeight; y++)
        for (int x = 0; x < this->mWidth; x++)
            thePixels[(size_t)y * thePitch + x] = this->mImageData[(size_t)y * this->mWidth + x] & 0x00FFFFFF;
    // alphas between none and all: the image keeps them (PlatNativeImage::mAlpha)
    if (this->mDoTransparency && theImage->mSurface->GetWidth() == this->mWidth) {
        bool thePartial = false;
        size_t theCount = (size_t)this->mWidth * this->mHeight;
        for (size_t i = 0; i < theCount && !thePartial; i++) {
            DWORD theA = this->mImageData[i] >> 24;
            thePartial = theA != 0 && theA != 255;
        }
        if (thePartial) {
            theImage->mAlpha.resize(theCount);
            for (size_t i = 0; i < theCount; i++)
                theImage->mAlpha[i] = (unsigned char)(this->mImageData[i] >> 24);
        }
    }
    return theImage.get();
}

// ---- the game's art in the skin's sheets (WONLobbyPlatform.h)

struct SkinTexture {
    std::vector<uint32_t> mPixels;
    int mWidth, mHeight;
};
static std::map<std::string, SkinTexture> sSkinTextures;

void PlatGUISetSkinTexture(const char* inName, const uint32_t* inPixels, int inWidth, int inHeight)
{
    if (inName == NULL || inPixels == NULL || inWidth <= 0 || inHeight <= 0)
        return;
    SkinTexture& theTexture = sSkinTextures[inName];
    theTexture.mPixels.assign(inPixels, inPixels + (size_t)inWidth * inHeight);
    theTexture.mWidth = inWidth;
    theTexture.mHeight = inHeight;
}

static const SkinTexture* FindSkinTexture(const char* inName, int inWidth, int inHeight)
{
    std::map<std::string, SkinTexture>::const_iterator theFound = sSkinTextures.find(inName);
    if (theFound == sSkinTextures.end() || theFound->second.mWidth < inWidth || theFound->second.mHeight < inHeight)
        return NULL;
    return &theFound->second;
}

// The sheets of 20x20 cells: for each cell the cell of the game's "uicontrols" texture it shows, as its column
// and row there ("--": the lobby's own stays). A control's cells are normal, pressed, disabled, over; the game has
// a control up and down, so disabled is down and over is up, as the lobby's sheets have them
struct SkinCells {
    const char* mSheet;
    int mCount;
    const char* mCells;
};
static const SkinCells kSkinCells[] = {
    {"radio.png", 8, "01 11 11 01 40 50 50 40"},
    {"checkbox.png", 8, "20 30 30 20 00 10 10 00"},
    {"closebutton.png", 4, "03 13 13 03"},
    {"combobutton.png", 4, "51 41 41 51"},
    // the arrows left, right, up, down; the thumb's twelve; the gutters' eight and the corner
    {"scrollbar.png", 37, "32 22 22 32 02 12 12 02 21 31 31 21 51 41 41 51 42 42 42 42 42 42 42 42 42 42 42 42 "
                          "-- -- -- -- -- -- -- -- --"},
};
// The 210x210 frames: the game's frame texture, the columns its bar is at on the left and the right and the rows
// on the top and the bottom. The texture's bar is its columns 57 to 63, and its corner piece its first 29 columns
// and 40 rows, mirrored into the four corners
struct SkinFrame {
    const char* mSheet;
    const char* mTexture;
    int mLeft, mRight, mTop, mBottom;
};
static const SkinFrame kSkinFrames[] = {
    {"silverdialog.png", "eegenericback", 1, 201, 0, 202},
    {"dialog2.png", "eegenericback", 1, 201, 0, 202},
    {"golddialog.png", "eegenericback_gold", 0, 203, 0, 203},
};
static const int kSkinCell = 20, kSkinFrameSize = 210, kSkinBarColumn = 57, kSkinBarWidth = 7, kSkinBarLength = 64;
static const int kSkinCornerWidth = 29, kSkinCornerHeight = 40;

// The file's name in lower case when it is in a folder named skin, else nothing
static std::string SkinSheetName(const char* inPath)
{
    std::string thePath = inPath != NULL ? inPath : "";
    for (size_t i = 0; i < thePath.size(); i++) {
        if (thePath[i] == '\\')
            thePath[i] = '/';
        else if (thePath[i] >= 'A' && thePath[i] <= 'Z')
            thePath[i] = (char)(thePath[i] - 'A' + 'a');
    }
    size_t theSlash = thePath.rfind('/');
    if (theSlash == std::string::npos)
        return "";
    std::string theFolder = thePath.substr(0, theSlash);
    size_t theBefore = theFolder.rfind('/');
    if (theFolder.substr(theBefore == std::string::npos ? 0 : theBefore + 1) != "skin")
        return "";
    return thePath.substr(theSlash + 1);
}

static const SkinCells* FindSkinCells(const std::string& inSheet)
{
    for (size_t i = 0; i < sizeof(kSkinCells) / sizeof(kSkinCells[0]); i++)
        if (inSheet == kSkinCells[i].mSheet)
            return &kSkinCells[i];
    return NULL;
}

static const SkinFrame* FindSkinFrame(const std::string& inSheet)
{
    for (size_t i = 0; i < sizeof(kSkinFrames) / sizeof(kSkinFrames[0]); i++)
        if (inSheet == kSkinFrames[i].mSheet)
            return &kSkinFrames[i];
    return NULL;
}

bool PlatGUISkinWants(const char* inPath)
{
    std::string theSheet = SkinSheetName(inPath);
    if (theSheet.empty())
        return false;
    if (FindSkinCells(theSheet) != NULL)
        return FindSkinTexture("uicontrols", 6 * kSkinCell, 4 * kSkinCell) != NULL;
    if (const SkinFrame* theFrame = FindSkinFrame(theSheet))
        return FindSkinTexture(theFrame->mTexture, 64, 64) != NULL;
    return false;
}

// A pixel of the game's over one of the sheet's, which keeps its own alpha
static DWORD SkinOver(DWORD inSheet, uint32_t inArt)
{
    unsigned int a = inArt >> 24;
    if (a == 0)
        return inSheet;
    DWORD theOut = inSheet & 0xff000000;
    for (int theShift = 0; theShift < 24; theShift += 8) {
        unsigned int s = (inArt >> theShift) & 0xff, d = (inSheet >> theShift) & 0xff;
        theOut |= (DWORD)((s * a + d * (255 - a) + 127) / 255) << theShift;
    }
    return theOut;
}

SmartPtr<RawImage> PlatGUISkinPatch(const char* inPath, RawImage* inImage)
{
    if (inImage == NULL || !PlatGUISkinWants(inPath))
        return inImage;
    std::string theSheet = SkinSheetName(inPath);
    int theWidth = inImage->GetWidth(), theHeight = inImage->GetHeight();
    // the sheet as 32-bit pixels: 0xff over a pixel that is there, 0 for one that is not
    SmartPtr<RawImage32> theImage = new RawImage32(theWidth, theHeight);
    bool theTransparent = false;
    if (RawImage32* the32 = dynamic_cast<RawImage32*>(inImage)) {
        for (int i = 0; i < theWidth * theHeight; i++) {
            DWORD thePixel = the32->mImageData[i];
            if (!the32->mDoTransparency)
                thePixel |= 0xff000000;
            else if ((thePixel & 0xff000000) == 0) {
                thePixel = 0;
                theTransparent = true;
            } else if ((thePixel & 0xff000000) != 0xff000000)
                theTransparent = true;
            theImage->mImageData[i] = thePixel;
        }
    } else if (RawImage8* the8 = dynamic_cast<RawImage8*>(inImage)) {
        int theNumColors = the8->mPalette.get() != NULL ? the8->mPalette->GetNumColors() : 0;
        for (int y = 0; y < theHeight; y++) {
            const unsigned char* theRow = the8->mImageData + (size_t)y * the8->mBytesPerRow;
            for (int x = 0; x < theWidth; x++) {
                int theIndex = theRow[x];
                DWORD thePixel = 0;
                if (theIndex < theNumColors && theIndex != the8->mTransparentColor)
                    thePixel = 0xff000000 | (the8->mPalette->mColors[theIndex] & 0x00FFFFFF);
                else
                    theTransparent = true;
                theImage->mImageData[(size_t)y * theWidth + x] = thePixel;
            }
        }
    } else
        return inImage;
    if (const SkinCells* theCells = FindSkinCells(theSheet)) {
        const SkinTexture* theArt = FindSkinTexture("uicontrols", 6 * kSkinCell, 4 * kSkinCell);
        if (theHeight != kSkinCell || theWidth < theCells->mCount * kSkinCell)
            return inImage;   // not the sheet the cells are known of
        for (int i = 0; i < theCells->mCount; i++) {
            const char* theCell = theCells->mCells + i * 3;
            if (theCell[0] < '0' || theCell[0] > '5' || theCell[1] < '0' || theCell[1] > '3')
                continue;
            int theFromX = (theCell[0] - '0') * kSkinCell, theFromY = (theCell[1] - '0') * kSkinCell;
            for (int y = 0; y < kSkinCell; y++)
                for (int x = 0; x < kSkinCell; x++) {
                    uint32_t thePixel = theArt->mPixels[(size_t)(theFromY + y) * theArt->mWidth + theFromX + x];
                    if ((thePixel >> 24) == 0)
                        thePixel = 0;
                    if ((thePixel >> 24) != 255)
                        theTransparent = true;
                    theImage->mImageData[(size_t)y * theWidth + i * kSkinCell + x] = thePixel;
                }
        }
    } else if (const SkinFrame* theFrame = FindSkinFrame(theSheet)) {
        const SkinTexture* theArt = FindSkinTexture(theFrame->mTexture, 64, 64);
        if (theWidth != kSkinFrameSize || theHeight != kSkinFrameSize)
            return inImage;
        #define SKIN_ART(x, y) theArt->mPixels[(size_t)(y) * theArt->mWidth + (x)]
        #define SKIN_SHEET(x, y) theImage->mImageData[(size_t)(y) * theWidth + (x)]
        // the bars down the sides and along the top and the bottom, then the corners over their ends
        for (int i = 0; i < kSkinFrameSize; i++)
            for (int k = 0; k < kSkinBarWidth; k++) {
                uint32_t thePixel = SKIN_ART(kSkinBarColumn + k, i % kSkinBarLength);
                SKIN_SHEET(theFrame->mLeft + k, i) = SkinOver(SKIN_SHEET(theFrame->mLeft + k, i), thePixel);
                SKIN_SHEET(theFrame->mRight + k, i) = SkinOver(SKIN_SHEET(theFrame->mRight + k, i), thePixel);
            }
        for (int i = 0; i < kSkinFrameSize; i++)
            for (int k = 0; k < kSkinBarWidth; k++) {
                uint32_t thePixel = SKIN_ART(kSkinBarColumn + k, i % kSkinBarLength);
                SKIN_SHEET(i, theFrame->mTop + k) = SkinOver(SKIN_SHEET(i, theFrame->mTop + k), thePixel);
                SKIN_SHEET(i, theFrame->mBottom + k) = SkinOver(SKIN_SHEET(i, theFrame->mBottom + k), thePixel);
            }
        for (int y = 0; y < kSkinCornerHeight; y++)
            for (int x = 0; x < kSkinCornerWidth; x++) {
                uint32_t thePixel = SKIN_ART(x, y);
                int theRight = kSkinFrameSize - 1 - x, theBottom = kSkinFrameSize - 1 - y;
                SKIN_SHEET(x, y) = SkinOver(SKIN_SHEET(x, y), thePixel);
                SKIN_SHEET(theRight, y) = SkinOver(SKIN_SHEET(theRight, y), thePixel);
                SKIN_SHEET(x, theBottom) = SkinOver(SKIN_SHEET(x, theBottom), thePixel);
                SKIN_SHEET(theRight, theBottom) = SkinOver(SKIN_SHEET(theRight, theBottom), thePixel);
            }
        #undef SKIN_ART
        #undef SKIN_SHEET
    }
    theImage->mDoTransparency = theTransparent;
    return theImage.get();
}

// Sets the row stride to the width rounded up to a multiple of 4 bytes
void RawImage8::CalcBytesPerRow()
{
    this->mBytesPerRow = this->mWidth;
    if (this->mBytesPerRow % 4 != 0)
        this->mBytesPerRow += 4 - this->mBytesPerRow % 4;
}

// A native image of the 8-bit pixels through the palette; the transparent index, if any, is black
SmartPtr<NativeImage> RawImage8::CreateNativeImage(DisplayContext* context)
{
    SmartPtr<PlatNativeImage> theImage = new PlatNativeImage(context, this->mWidth, this->mHeight, 1.0f);
    uint32_t* thePixels = theImage->GetPixels();
    int thePitch = theImage->GetPitchPixels();
    int theNumColors = this->mPalette.get() != NULL ? this->mPalette->GetNumColors() : 0;
    for (int y = 0; y < this->mHeight; y++) {
        const unsigned char* theRow = this->mImageData + (size_t)y * this->mBytesPerRow;
        for (int x = 0; x < this->mWidth; x++) {
            int theIndex = theRow[x];
            uint32_t theColor = 0;
            if (theIndex < theNumColors && theIndex != this->mTransparentColor)
                theColor = this->mPalette->mColors[theIndex] & 0x00FFFFFF;
            thePixels[(size_t)y * thePitch + x] = theColor;
        }
    }
    return theImage.get();
}

// Sets the row stride to the unpadded row size rounded up to a multiple of 4 bytes
void RawImage1::CalcBytesPerRow()
{
    this->mBytesPerRow = this->mBytesPerRowMinusPad;
    if (this->mBytesPerRow % 4 != 0)
        this->mBytesPerRow += 4 - this->mBytesPerRow % 4;
}

// A native mask of the 1-bit pixels
SmartPtr<NativeMask> RawImage1::GetMask(DisplayContext* context)
{
    return new PlatNativeMask(context, this->mWidth, this->mHeight, this->mBytesPerRow, this->mImageData);
}

// A native image showing the mask: set bits white, clear bits black (a monochrome bitmap)
SmartPtr<NativeImage> RawImage1::GetNative(DisplayContext* context)
{
    SmartPtr<PlatNativeMask> theMask = static_cast<PlatNativeMask*>(this->GetMask(context).get());
    SmartPtr<PlatNativeImage> theImage = new PlatNativeImage(context, this->mWidth, this->mHeight, 1.0f);
    uint32_t* thePixels = theImage->GetPixels();
    int thePitch = theImage->GetPitchPixels();
    for (int y = 0; y < this->mHeight; y++)
        for (int x = 0; x < this->mWidth; x++)
            thePixels[(size_t)y * thePitch + x] = theMask->IsTransparent(x, y) ? 0x00FFFFFF : 0;
    return theImage.get();
}

// ---- cursors

static PlatCursor* gAppliedCursor = NULL;   // the cursor last made the pointer's shape

PlatCursor::PlatCursor(PlatSystemCursor inSystem)
    : mIsSystem(true), mSystem(inSystem), mWidth(0), mHeight(0), mHotX(0), mHotY(0), mHandle(NULL), mFailed(false),
      mHandleScale(1.0f) {}

PlatCursor::PlatCursor(const uint32_t* inPixels, int inWidth, int inHeight, int inHotX, int inHotY)
    : mIsSystem(false), mSystem(PLAT_CURSOR_ARROW), mPixels(inPixels, inPixels + inWidth * inHeight), mWidth(inWidth),
      mHeight(inHeight), mHotX(inHotX), mHotY(inHotY), mHandle(NULL), mFailed(false), mHandleScale(1.0f) {}

PlatCursor::~PlatCursor()
{
    if (gAppliedCursor == this) {
        PlatCursorSet(NULL);
        gAppliedCursor = NULL;
    }
    if (this->mHandle != NULL)
        PlatCursorDestroy(this->mHandle);
}

// A cursor of pixels is made at the pointer's scale (PlatGUIGetPointerScale: the game's Cursor Scale), smoothly
// (PlatCursorCreateScaled), and made again when the scale has changed; the system's cursors have the system's size
void PlatCursor::Apply()
{
    float theScale = PlatGUIGetPointerScale();
    if (!this->mIsSystem && !this->mFailed && (this->mHandle == NULL || this->mHandleScale != theScale)) {
        void* theOld = this->mHandle;
        this->mHandle = PlatCursorCreateScaled(this->mPixels.data(), this->mWidth, this->mHeight, this->mHotX,
                                               this->mHotY, theScale);
        this->mHandleScale = theScale;
        if (this->mHandle == NULL) {
            this->mHandle = theOld;
            this->mFailed = theOld == NULL;
            theOld = NULL;
        }
        if (this->mHandle != NULL)
            PlatCursorSet(this->mHandle);
        if (theOld != NULL)
            PlatCursorDestroy(theOld);
    }
    if (this->mHandle != NULL)
        PlatCursorSet(this->mHandle);
    else
        PlatCursorSetSystem(this->mIsSystem ? this->mSystem : PLAT_CURSOR_HAND);
    gAppliedCursor = this;
}

void PlatCursor::SetPixels(const uint32_t* inPixels, int inWidth, int inHeight, int inHotX, int inHotY)
{
    // (the handle of the old picture goes; one that is the pointer's shape is taken off it first)
    if (gAppliedCursor == this) {
        PlatCursorSet(NULL);
        gAppliedCursor = NULL;
    }
    if (this->mHandle != NULL)
        PlatCursorDestroy(this->mHandle);
    this->mHandle = NULL;
    this->mIsSystem = false;
    this->mFailed = false;
    this->mPixels.assign(inPixels, inPixels + (size_t)inWidth * inHeight);
    this->mWidth = inWidth;
    this->mHeight = inHeight;
    this->mHotX = inHotX;
    this->mHotY = inHotY;
}

void PlatCursor::Reapply()
{
    if (gAppliedCursor != NULL)
        gAppliedCursor->Apply();
}

} // namespace WONAPI
