// The WONAPI GUI's fonts on platform/PlatFont.h (WONLobbyPlatform.h), in place of the GDI backend's MSFont.cpp: the
// same font request (the point size at a fixed 96 dpi as a character height, bold, italic), text drawn with its
// cell's top-left at x, y in the graphics' colour on a transparent background (TextOut, TA_TOP | TA_LEFT,
// TRANSPARENT), and MSFont's own underline. Text is converted to the game's code page (platform/PlatString.h; other characters show as '?').
// The font is made at its size times the lobby's scale (WONLobbyPlatform.h: the scale) and drawn in device pixels;
// what it tells the lobby (the cell's height, a string's width) is in the lobby's pixels, rounded up, so the text
// has the room it takes. A surface of another scale (a picture drawn into) gets the font made at that scale.
#include <windows.h>
#include <string>
#include <list>
#include <vector>
#include <map>
#include <set>
#include <math.h>
#include "lle/LowLevelEngine.h"
#include "ee/EEWonNet.h"
#include "ee/wonapi/WONLobbyResource.h"
#include "ee/wonapi/WONLobbyGUI.h"
#include "ee/wonapi/WONLobbyPlatform.h"
#include "platform/PlatFont.h"
#include "platform/PlatString.h"

namespace WONAPI {

// port: the lobby's text is smoothed. GDI drew it at DEFAULT_QUALITY, small sizes without smoothing but hinted
// onto the pixel grid; PlatFont has no hinting, and its unsmoothed text is ragged
static const int kPlatGUIFontAntialiased = 1;

std::string PlatGUIToText(const wchar_t* inText, unsigned short inLength)
{
    std::string theText;
    if (inText == NULL || inLength == 0)
        return theText;
    theText.resize(2 * (size_t)inLength);   // (a double-byte code page's characters take two)
    uint32_t theCount = PlatWideToText(inText, inLength, &theText[0], (uint32_t)theText.size());
    theText.resize(theCount);
    return theText;
}

// MulDiv: a * b / c rounded half away from zero
static int MulDivRound(int a, int b, int c)
{
    long long theProduct = (long long)a * b;
    long long theHalf = c / 2;
    return (int)((theProduct >= 0 ? theProduct + theHalf : theProduct - theHalf) / c);
}

static PlatFont* MakeFont(const FontDescriptor& inDescriptor, float inScale)
{
    int theHeight = MulDivRound(inDescriptor.mSize, 96, 72);
    if (inScale != 1.0f) {
        theHeight = (int)floor(theHeight * (double)inScale + 0.5);
        if (theHeight < 1)
            theHeight = 1;
    }
    int theStyle = inDescriptor.mStyle;
    return PlatFontCreate(inDescriptor.mFace.c_str(), -theHeight, (theStyle & FontStyle_Bold) ? 1 : 0,
                          (theStyle & FontStyle_Italic) ? 1 : 0, 0, kPlatGUIFontAntialiased);
}

// Device pixels as the lobby's, rounded up
static int FromDevice(int inValue, float inScale)
{
    return inScale == 1.0f ? inValue : (int)ceil(inValue / (double)inScale - 0.001);
}

PlatGUIFont::PlatGUIFont(DisplayContext* inContext, const FontDescriptor& inDescriptor)
    : Font(inContext, inDescriptor), mFont(NULL), mScale(1.0f), mOtherFont(NULL), mOtherScale(0.0f)
{
    this->Make();
}

void PlatGUIFont::Make()
{
    if (this->mFont != NULL)
        PlatFontDestroy(this->mFont);
    this->mScale = PlatGUIGetScale();
    this->mFont = MakeFont(this->mDescriptor, this->mScale);
    PlatFontMetrics theMetrics = PlatFontMetrics();
    if (this->mFont != NULL)
        PlatFontGetMetrics(this->mFont, &theMetrics);
    this->mHeight = FromDevice(theMetrics.mHeight, this->mScale);
    this->mDescent = FromDevice(theMetrics.mDescent, this->mScale);
    this->mAscent = this->mHeight - this->mDescent;
}

void PlatGUIFont::Sync()
{
    if (this->mScale != PlatGUIGetScale())
        this->Make();
}

const PlatFont* PlatGUIFont::GetFontAt(float inScale)
{
    this->Sync();
    if (inScale == this->mScale)
        return this->mFont;
    if (this->mOtherFont == NULL || this->mOtherScale != inScale) {
        if (this->mOtherFont != NULL)
            PlatFontDestroy(this->mOtherFont);
        this->mOtherFont = MakeFont(this->mDescriptor, inScale);
        this->mOtherScale = inScale;
    }
    return this->mOtherFont;
}

PlatGUIFont::~PlatGUIFont()
{
    if (this->mFont != NULL)
        PlatFontDestroy(this->mFont);
    if (this->mOtherFont != NULL)
        PlatFontDestroy(this->mOtherFont);
}

// Selecting the font into a DC: nothing to do, each string names its font
void PlatGUIFont::PrepareContext(DisplayContext*) {}

// Draws part of a string with its cell's top-left at x, y in the context graphics' colour, within the surface's
// clip; an underlined font draws its underline as MSFont did (a line just above the descent)
void PlatGUIFont::DrawString(DisplayContext* inContext, const GUIString& inText, unsigned short inOffset,
                             unsigned short inLength, int x, int y)
{
    if (inContext == NULL)
        return;
    SurfaceBase* theSurface = inContext->mSurface;
    Graphics* theGraphics = inContext->mGraphics;
    float theScale = theSurface != NULL ? PlatSurfaceGetScale(theSurface) : 1.0f;
    const PlatFont* theFont = theSurface != NULL ? this->GetFontAt(theScale) : NULL;
    if (theSurface != NULL && theSurface->GetPixelsBase() != NULL && theFont != NULL && inLength != 0) {
        std::string theBytes = PlatGUIToText(inText.mData->mText + inOffset, inLength);
        PlatFontTarget theTarget;
        theTarget.mPixels = theSurface->GetPixelsBase();
        theTarget.mPitch = theSurface->GetBytesPerRow();
        theTarget.mWidth = theSurface->GetWidth();
        theTarget.mHeight = theSurface->GetHeight();
        theTarget.mFlags = 0;
        PlatFontRect theClip;
        theClip.mLeft = theSurface->GetClipX1();
        theClip.mTop = theSurface->GetClipY1();
        theClip.mRight = theSurface->GetClipX2() + 1;
        theClip.mBottom = theSurface->GetClipY2() + 1;
        if (theClip.mRight > theClip.mLeft && theClip.mBottom > theClip.mTop) {
            uint32_t theColor = theGraphics != NULL ? (theGraphics->mColor & 0x00FFFFFF) : 0;
            PlatFontDraw(theFont, theBytes.data(), (uint32_t)theBytes.size(), PlatGUIScaled(x, theScale),
                         PlatGUIScaled(y, theScale), theColor, 0, 0, &theClip, &theTarget);
        }
    }
    if (!(this->mDescriptor.mStyle & FontStyle_Underline))
        return;
    if (theGraphics == NULL)
        return;
    int theDescent = this->GetDescent();
    int theMod;
    if (theDescent < 3)
        theMod = 0;
    else if (theDescent == 3)
        theMod = 1;
    else
        theMod = theDescent >> 1;
    int theY = y + this->GetHeight() - theMod - 1;
    theGraphics->DrawLineHook(x, theY, x + this->GetStringWidth(inText, inOffset, inLength), theY);
}

// The pixel width of part of a string (0 when empty)
int PlatGUIFont::GetStringWidth(const GUIString& inText, unsigned short inOffset, unsigned short inLength)
{
    this->Sync();
    if (inLength == 0 || this->mFont == NULL)
        return 0;
    std::string theBytes = PlatGUIToText(inText.mData->mText + inOffset, inLength);
    return FromDevice(PlatFontMeasure(this->mFont, theBytes.data(), (uint32_t)theBytes.size()), this->mScale);
}

// The pixel width of one character
int PlatGUIFont::GetCharacterWidth(int inChar)
{
    this->Sync();
    if (this->mFont == NULL)
        return 0;
    wchar_t theWide = (wchar_t)inChar;
    std::string theByte = PlatGUIToText(&theWide, 1);
    return FromDevice(PlatFontMeasure(this->mFont, theByte.data(), (uint32_t)theByte.size()), this->mScale);
}

int PlatGUIFont::GetHeight() { this->Sync(); return this->mHeight; }
int PlatGUIFont::GetAscent() { this->Sync(); return this->mAscent; }
int PlatGUIFont::GetDescent() { this->Sync(); return this->mDescent; }

} // namespace WONAPI
