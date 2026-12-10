// DEVIATION: not in the original. The widescreen layout (lle/UIAnchor.h): the database layouts' proportional left
// and right edges rewritten as the tables load (UIControlsTable's constructor, UIBackgroundTable::Create).
#include <windows.h>
#include <map>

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
#include "lle/U2DRectangle.h"
#include "lle/GERasterizer.h"
#include "lle/GEBitmap.h"
#include "lle/GERhombus.h"
#include "lle/GEFont.h"
#include "lle/UResourceFile.h"
#include "lle/TMPoll.h"
#include "lle/TSCriticalSection.h"
#include "lle/UILayoutUtility.h"
#include "lle/UIEntity.h"
#include "lle/UIEntityGroup.h"
#include "lle/UIControl.h"
#include "lle/UIFormManager.h"
#include "lle/UIForm.h"
#include "lle/UIManager.h"
#include "lle/UIAnchor.h"
#include "lle/UIFontTable.h"

unsigned long UIAnchor::sFormID = 0;
const UIAnchorRule* UIAnchor::sControlRules = NULL;
unsigned long UIAnchor::sControlRuleCount = 0;
const UIAnchorRule* UIAnchor::sBackgroundRules = NULL;
unsigned long UIAnchor::sBackgroundRuleCount = 0;
const UIFormAnchorRule* UIAnchor::sFormControlRules = NULL;
unsigned long UIAnchor::sFormControlRuleCount = 0;
const UIFormAnchorRule* UIAnchor::sFormBackgroundRules = NULL;
unsigned long UIAnchor::sFormBackgroundRuleCount = 0;
unsigned long UIAnchor::sDesignedHeight = 0;
unsigned long UIAnchor::sPixelHeight = 0;
float UIAnchor::sScale = 0.0f;
float UIAnchor::sRulesScale = 0.0f;
float UIAnchor::sDrawScale = 1.0f;
float UIAnchor::sDrawX = 0.0f;
float UIAnchor::sDrawY = 0.0f;

// Gives the rules of the one form that is spread over the window's width, the height it was designed for and the
// window height what it sizes in pixels is made for (GetScale); the rules are kept, not copied
void UIAnchor::SetRules(unsigned long inFormID, unsigned long inDesignedHeight, unsigned long inPixelHeight,
                        const UIAnchorRule* inControlRules, unsigned long inControlRuleCount,
                        const UIAnchorRule* inBackgroundRules, unsigned long inBackgroundRuleCount)
{
    UIAnchor::sFormID = inFormID;
    UIAnchor::sDesignedHeight = inDesignedHeight;
    UIAnchor::sPixelHeight = inPixelHeight;
    UIAnchor::sControlRules = inControlRules;
    UIAnchor::sControlRuleCount = inControlRuleCount;
    UIAnchor::sBackgroundRules = inBackgroundRules;
    UIAnchor::sBackgroundRuleCount = inBackgroundRuleCount;
}

// Gives the controls of the other forms that are not centred with their form's composition (a text in a corner of
// a menu); the rules are kept, not copied
void UIAnchor::SetFormControlRules(const UIFormAnchorRule* inRules, unsigned long inRuleCount)
{
    UIAnchor::sFormControlRules = inRules;
    UIAnchor::sFormControlRuleCount = inRuleCount;
}

// Gives the other forms' backgrounds that are held with their form's composition, not stretched over the window;
// the rules are kept, not copied
void UIAnchor::SetFormBackgroundRules(const UIFormAnchorRule* inRules, unsigned long inRuleCount)
{
    UIAnchor::sFormBackgroundRules = inRules;
    UIAnchor::sFormBackgroundRuleCount = inRuleCount;
}

// Returns whether a background is held with its form's composition by a rule (SetFormBackgroundRules)
bool UIAnchor::GetIsHeldBackground(unsigned long inFormID, unsigned long inBackgroundID)
{
    for (unsigned long i = 0; i < UIAnchor::sFormBackgroundRuleCount; i++) {
        const UIFormAnchorRule& theRule = UIAnchor::sFormBackgroundRules[i];
        if (inFormID == theRule.mFormID && inBackgroundID >= theRule.mFirstID && inBackgroundID <= theRule.mLastID)
            return true;
    }
    return false;
}

// Anchors a control's layout
void UIAnchor::AnchorControl(UILayoutUtility& ioLayout, unsigned long inFormID, unsigned long inControlID)
{
    unsigned long theAnchor = kAnchorCenter;
    for (unsigned long i = 0; i < UIAnchor::sFormControlRuleCount; i++) {
        const UIFormAnchorRule& theRule = UIAnchor::sFormControlRules[i];
        if (inFormID == theRule.mFormID && inControlID >= theRule.mFirstID && inControlID <= theRule.mLastID) {
            theAnchor = theRule.mAnchor & 0xf;
            break;
        }
    }
    UIAnchor::Anchor(ioLayout, inFormID, inControlID, UIAnchor::sControlRules, UIAnchor::sControlRuleCount, theAnchor);
}

// Returns the anchor a rule gives a control of another form (SetFormControlRules), kAnchorNone when none does
unsigned long UIAnchor::GetFormControlAnchor(unsigned long inFormID, unsigned long inControlID)
{
    for (unsigned long i = 0; i < UIAnchor::sFormControlRuleCount; i++) {
        const UIFormAnchorRule& theRule = UIAnchor::sFormControlRules[i];
        if (inFormID == theRule.mFormID && inControlID >= theRule.mFirstID && inControlID <= theRule.mLastID)
            return theRule.mAnchor;
    }
    return kAnchorNone;
}

// Lays a control of a form out in the window (inScreen) as CalculateRectangle does. A control a rule holds at an
// edge (SetFormControlRules) keeps its size at the UI scale, but where the UI scale leaves the design in the middle
// of the window it moves from the design's edge to the window's: across by its anchor, up and down by kAnchorTop or
// kAnchorBottom
void UIAnchor::CalculateControlRectangle(const UILayoutUtility& inLayout, const UIForm* inForm,
                                         unsigned long inControlID, const GERectangle& inScreen,
                                         GERectangle& outRectangle, bool inExclusive)
{
    UIAnchor::CalculateRectangle(inLayout, inForm, inScreen, outRectangle, inExclusive);
    unsigned long theAnchor = UIAnchor::GetFormControlAnchor(inForm->GetFormID(), inControlID);
    if (theAnchor == kAnchorNone || inForm->GetFormID() == UIAnchor::sFormID)
        return;
    GERectangle theDesign = inScreen;
    UIAnchor::GetScreen(inForm, theDesign);
    float theX = 0.0f;
    float theY = 0.0f;
    if ((theAnchor & 0xf) == kAnchorLeft)
        theX = inScreen.GetLeft() - theDesign.GetLeft();
    else if ((theAnchor & 0xf) == kAnchorRight)
        theX = inScreen.GetRight() - theDesign.GetRight();
    if (theAnchor & kAnchorTop)
        theY = inScreen.GetTop() - theDesign.GetTop();
    else if (theAnchor & kAnchorBottom)
        theY = inScreen.GetBottom() - theDesign.GetBottom();
    outRectangle.SetLeft(outRectangle.GetLeft() + theX);
    outRectangle.SetRight(outRectangle.GetRight() + theX);
    outRectangle.SetTop(outRectangle.GetTop() + theY);
    outRectangle.SetBottom(outRectangle.GetBottom() + theY);
}

// Anchors a background's layout. A filled strip is made of more tiles, of the width they had
void UIAnchor::AnchorBackground(UILayoutUtility& ioLayout, float& ioHorizontalCount, unsigned long inFormID,
                                unsigned long inBackgroundID)
{
    // a background its rule keeps from stretching: laid over the window by its record (its edges at the window's
    // edges), it is laid over the design instead, which the anchor below centres
    for (unsigned long i = 0; i < UIAnchor::sFormBackgroundRuleCount && inFormID != UIAnchor::sFormID; i++) {
        const UIFormAnchorRule& theRule = UIAnchor::sFormBackgroundRules[i];
        if (inFormID != theRule.mFormID || inBackgroundID < theRule.mFirstID || inBackgroundID > theRule.mLastID)
            continue;
        if (ioLayout.GetLeftOffsetType() == kLayoutFromStart && ioLayout.GetLeftOffset() == 0.0f
            && ioLayout.GetRightOffsetType() == kLayoutFromEnd && ioLayout.GetRightOffset() == 0.0f
            && ioLayout.GetTopOffsetType() == kLayoutFromStart && ioLayout.GetTopOffset() == 0.0f
            && ioLayout.GetBottomOffsetType() == kLayoutFromEnd && ioLayout.GetBottomOffset() == 0.0f) {
            ioLayout.SetLeft(kLayoutProportional, 0.0f);
            ioLayout.SetRight(kLayoutProportional, 1.0f);
            ioLayout.SetTop(kLayoutProportional, 0.0f);
            ioLayout.SetBottom(kLayoutProportional, 1.0f);
        }
        break;
    }
    ioHorizontalCount *= UIAnchor::Anchor(ioLayout, inFormID, inBackgroundID, UIAnchor::sBackgroundRules,
                                          UIAnchor::sBackgroundRuleCount);
}

// Anchors a form's own layout: a form that is a part of the window (a pop-up) is centred, as its elements are; a
// form that covers the window still covers it
void UIAnchor::AnchorForm(UILayoutUtility& ioLayout)
{
    if (ioLayout.GetLeftOffsetType() == kLayoutProportional && ioLayout.GetRightOffsetType() == kLayoutProportional
        && (ioLayout.GetLeftOffset() > 0.0f || ioLayout.GetRightOffset() < 1.0f)) {
        ioLayout.SetLeft(kLayoutAnchorCenter, ioLayout.GetLeftOffset());
        ioLayout.SetRight(kLayoutAnchorCenter, ioLayout.GetRightOffset());
    }
}

// Returns where a fraction of the 4:3 design lies across a window of this size, held as inType says
// (kLayoutAnchorLeft, kLayoutAnchorCenter, kLayoutAnchorRight): for what the game places in code beside the HUD.
// In a window that is 4:3 or narrower it is the fraction of the window's width
float UIAnchor::GetPoint(unsigned long inType, float inOffset, unsigned long inWidth, unsigned long inHeight)
{
    float theWidth = (float)inWidth;
    float theDesign = (float)inHeight * UIAnchor::GetRulesShare(inWidth, inHeight) * 4.0f / 3.0f;
    float theAnchor = inType == kLayoutAnchorLeft ? 0.0f : inType == kLayoutAnchorCenter ? 0.5f : 1.0f;
    if (theDesign >= theWidth)
        return theWidth * inOffset;
    return theWidth * theAnchor + theDesign * (inOffset - theAnchor);
}

// Returns where a fraction of the design lies down a window of this size: for what the game places in code beside
// the HUD. The upper half of the design is held at the window's top and the lower half at its bottom
float UIAnchor::GetVerticalPoint(float inOffset, unsigned long inWidth, unsigned long inHeight)
{
    float theDesign = (float)inHeight * UIAnchor::GetRulesShare(inWidth, inHeight);
    if (inOffset > 0.5f)
        return (float)inHeight - theDesign * (1.0f - inOffset);
    return theDesign * inOffset;
}

// Sets the UI scale, in pixels of the window to one of the design: of every form but the one with rules, and of the
// form with rules (the HUD). 0 fits the design to the window's height, which is the only scale the original has
void UIAnchor::SetScale(float inScale, float inRulesScale)
{
    UIAnchor::sScale = inScale;
    UIAnchor::sRulesScale = inRulesScale;
}

// Returns the part of a window of this size that the design of the form with rules takes at its scale: 1 when it
// fits the window. Its elements are held at the window's edges, so the design may be larger than the window: until
// its width is the window's, or the upper and the lower third of its height (where the HUD's elements lie) meet
float UIAnchor::GetRulesShare(unsigned long inWidth, unsigned long inHeight)
{
    if (UIAnchor::sRulesScale == 0.0f || UIAnchor::sDesignedHeight == 0)
        return 1.0f;
    float theShare = UIAnchor::sRulesScale * (float)UIAnchor::sDesignedHeight / (float)inHeight;
    float theMost = (float)inWidth * 0.75f / (float)inHeight;
    if (theMost > 4.0f / 3.0f)
        theMost = 4.0f / 3.0f;
    if (theMost < 1.0f)
        theMost = 1.0f;
    return theShare < theMost ? theShare : theMost;
}

// Returns the part of the window a form's design takes at the UI scale: 1 when it fits the window (no scale set, a
// scale the window is too small for, or a form made in code, which has no designed size)
float UIAnchor::GetShare(const UIForm* inForm)
{
    if (!inForm)
        return 1.0f;
    UIManager* theManager = inForm->GetManager();
    GEWindow* theWindow = theManager->GetRasterizer()->GetWindow(theManager->GetScreen());
    if (inForm->GetFormID() == UIAnchor::sFormID)
        return UIAnchor::GetRulesShare(theWindow->GetWidth(), theWindow->GetHeight());
    if (UIAnchor::sScale == 0.0f || inForm->GetDesignedHeight() == 0)
        return 1.0f;
    float theShare = UIAnchor::sScale * (float)inForm->GetDesignedHeight() / (float)theWindow->GetHeight();
    return theShare < 1.0f ? theShare : 1.0f;
}

// Makes the window's rectangle the part of it a form's design is laid out in at the UI scale: the middle of the
// window, or for the form with rules its upper part (full width; CalculateRectangle takes the lower part as well)
void UIAnchor::GetScreen(const UIForm* inForm, GERectangle& ioScreen)
{
    float theShare = UIAnchor::GetShare(inForm);
    if (theShare == 1.0f)
        return;
    if (inForm->GetFormID() == UIAnchor::sFormID) {
        ioScreen.SetBottom(ioScreen.GetTop() + (float)UMFloor(ioScreen.GetHeight() * theShare + 0.5f));
        return;
    }
    float theX = (float)UMFloor(ioScreen.GetWidth() * (1.0f - theShare) * 0.5f + 0.5f);
    float theY = (float)UMFloor(ioScreen.GetHeight() * (1.0f - theShare) * 0.5f + 0.5f);
    ioScreen.SetLeft(ioScreen.GetLeft() + theX);
    ioScreen.SetRight(ioScreen.GetRight() - theX);
    ioScreen.SetTop(ioScreen.GetTop() + theY);
    ioScreen.SetBottom(ioScreen.GetBottom() - theY);
}

// Returns the part of the window that holds a centred form's 4:3 design at the UI scale: for what the game lays out
// in code on such a form
GERectangle UIAnchor::GetDesign(const UIForm* inForm)
{
    UIManager* theManager = inForm->GetManager();
    GEWindow* theWindow = theManager->GetRasterizer()->GetWindow(theManager->GetScreen());
    GERectangle theScreen(0.0f, 0.0f, (float)theWindow->GetWidth(), (float)theWindow->GetHeight());
    UIAnchor::GetScreen(inForm, theScreen);
    float theDesign = theScreen.GetHeight() * 4.0f / 3.0f;
    if (theDesign < theScreen.GetWidth()) {
        float theMiddle = (theScreen.GetLeft() + theScreen.GetRight()) * 0.5f;
        theScreen.SetLeft(theMiddle - theDesign * 0.5f);
        theScreen.SetRight(theMiddle + theDesign * 0.5f);
    }
    return theScreen;
}

// Returns whether a form's design is laid out in the middle of the window and does not fill it
bool UIAnchor::GetHasMargins(const UIForm* inForm)
{
    return inForm->GetFormID() != UIAnchor::sFormID && UIAnchor::GetShare(inForm) < 1.0f;
}

// Lays an element of a form out in the window (inScreen), where the UI scale puts the form's design. In the form
// with rules each edge above the design's middle is held at the window's top and each edge below it at the window's
// bottom, so a layer over the whole view still covers it
void UIAnchor::CalculateRectangle(const UILayoutUtility& inLayout, const UIForm* inForm, const GERectangle& inScreen,
                                  GERectangle& outRectangle, bool inExclusive)
{
    GERectangle theScreen = inScreen;
    UIAnchor::GetScreen(inForm, theScreen);
    inLayout.CalculateRectangle(theScreen, outRectangle, inExclusive);
    if (inForm->GetFormID() != UIAnchor::sFormID || theScreen.GetBottom() == inScreen.GetBottom())
        return;
    GERectangle theLower;
    theScreen.SetTop(theScreen.GetTop() + inScreen.GetBottom() - theScreen.GetBottom());
    theScreen.SetBottom(inScreen.GetBottom());
    inLayout.CalculateRectangle(theScreen, theLower, inExclusive);
    bool theTopIsLow = inLayout.GetTopOffsetType() == kLayoutFromEnd
                       || (inLayout.GetTopOffsetType() == kLayoutProportional && inLayout.GetTopOffset() > 0.5f);
    bool theBottomIsLow = inLayout.GetBottomOffsetType() == kLayoutFromEnd
                          || (inLayout.GetBottomOffsetType() == kLayoutProportional && inLayout.GetBottomOffset() > 0.5f)
                          || (inLayout.GetBottomOffsetType() == kLayoutFromStartEdge && theTopIsLow);
    if (theTopIsLow)
        outRectangle.SetTop(theLower.GetTop());
    if (theBottomIsLow)
        outRectangle.SetBottom(theLower.GetBottom());
}

// Lays a form itself out in the window. A form that covers the window still covers it (the picture behind a menu
// and the layers of the HUD fill the window at any scale); a form that is a part of the window (a pop-up) lies where
// the UI scale puts its design
void UIAnchor::CalculateFormRectangle(const UILayoutUtility& inLayout, const UIForm* inForm, const GERectangle& inScreen,
                                      GERectangle& outRectangle)
{
    inLayout.CalculateRectangle(inScreen, outRectangle, false);
    if (!outRectangle.Contains(inScreen))
        UIAnchor::CalculateRectangle(inLayout, inForm, inScreen, outRectangle, false);
}

// Returns the scale of what a form sizes in pixels (a font its record does not scale, scroll bars, check boxes, a
// combo box's row, a button's end caps): the height of the form's part of the window over the height the form was
// designed for, the scale a font its record does scale takes (UIControlsTable::SetupFont). The form with rules (the
// HUD) is shown by the original at every size of window with those parts at one size, so they have a window height
// of their own they are made for (SetRules), which stands in for the designed height. 1 for a form made in code,
// which has no designed size
float UIAnchor::GetScale(const UIForm* inForm)
{
    if (!inForm || inForm->GetDesignedHeight() == 0)
        return 1.0f;
    unsigned long theHeight = inForm->GetDesignedHeight();
    if (inForm->GetFormID() == UIAnchor::sFormID && UIAnchor::sPixelHeight != 0)
        theHeight = UIAnchor::sPixelHeight;
    UIManager* theManager = inForm->GetManager();
    return (float)theManager->GetRasterizer()->GetWindow(theManager->GetScreen())->GetHeight()
           * UIAnchor::GetShare(inForm) / (float)theHeight;
}

// Rewrites a layout's proportional left and right edges to the anchored types. An element of the form with rules
// takes its rule's anchor, or goes by where it lies: nearly the full width spans, the rest is held on the side of the
// third its middle is in. An element of any other form is centred. Returns how many times wider the element's part
// of the design became (1, except for kAnchorFill)
float UIAnchor::Anchor(UILayoutUtility& ioLayout, unsigned long inFormID, unsigned long inID,
                       const UIAnchorRule* inRules, unsigned long inRuleCount, unsigned long inAnchor)
{
    bool theLeftProportional = ioLayout.GetLeftOffsetType() == kLayoutProportional;
    bool theRightProportional = ioLayout.GetRightOffsetType() == kLayoutProportional;
    float theLeft = ioLayout.GetLeftOffset();
    float theRight = ioLayout.GetRightOffset();
    unsigned long theAnchor = inAnchor;   // of another form's element: centred, but for SetFormControlRules
    if (!theLeftProportional && !theRightProportional)
        return 1.0f;
    if (inFormID == UIAnchor::sFormID) {
        float theMiddle = (theLeft + theRight) * 0.5f;
        if (theRight - theLeft >= 0.9f)
            theAnchor = kAnchorStretch;
        else if (theMiddle < 1.0f / 3.0f)
            theAnchor = kAnchorLeft;
        else if (theMiddle > 2.0f / 3.0f)
            theAnchor = kAnchorRight;
        for (unsigned long i = 0; i < inRuleCount; i++) {
            if (inID >= inRules[i].mFirstID && inID <= inRules[i].mLastID) {
                theAnchor = inRules[i].mAnchor;
                break;
            }
        }
    }
    if (theAnchor == kAnchorFill) {
        if (!theLeftProportional || !theRightProportional || theRight <= theLeft)
            return 1.0f;
        ioLayout.SetLeft(kLayoutAnchorLeft, theLeft);
        ioLayout.SetRight(kLayoutAnchorRight, 1.0f);
        return (1.0f - theLeft) / (theRight - theLeft);
    }
    if (theLeftProportional) {
        if (theAnchor == kAnchorCenter)
            ioLayout.SetLeft(kLayoutAnchorCenter, theLeft);
        else if (theAnchor == kAnchorRight)
            ioLayout.SetLeft(kLayoutAnchorRight, theLeft);
        else
            ioLayout.SetLeft(kLayoutAnchorLeft, theLeft);
    }
    if (theRightProportional) {
        if (theAnchor == kAnchorCenter)
            ioLayout.SetRight(kLayoutAnchorCenter, theRight);
        else if (theAnchor == kAnchorLeft)
            ioLayout.SetRight(kLayoutAnchorLeft, theRight);
        else
            ioLayout.SetRight(kLayoutAnchorRight, theRight);
    }
    return 1.0f;
}

// Returns the mapping of a mapped form's control to the window: the scale of the design's pixels and where the
// design's top left corner lies. The design is shown at the UI scale, or fitted to the window's height when none is
// set or the window is too small for it (and to the window's width in a window narrower than the design), centred
// down the window and held across it by the anchor
void UIAnchor::GetMapping(const UIForm* inForm, unsigned long inAnchor, float& outScale, float& outX, float& outY)
{
    outScale = 1.0f;
    outX = 0.0f;
    outY = 0.0f;
    if (!inForm || !inForm->GetIsMapped() || inAnchor == kAnchorNone)
        return;
    UIManager* theManager = inForm->GetManager();
    GEWindow* theWindow = theManager->GetRasterizer()->GetWindow(theManager->GetScreen());
    float theWidth = (float)theWindow->GetWidth();
    float theHeight = (float)theWindow->GetHeight();
    float theDesignWidth = (float)inForm->GetMappedWidth();
    float theDesignHeight = (float)inForm->GetMappedHeight();
    float theScale = UIAnchor::sScale;
    if (theScale == 0.0f || theScale * theDesignHeight > theHeight)
        theScale = theHeight / theDesignHeight;
    if (theScale * theDesignWidth > theWidth)
        theScale = theWidth / theDesignWidth;
    outScale = theScale;
    if (inAnchor & kAnchorBottom)
        outY = (float)UMFloor(theHeight - theDesignHeight * theScale + 0.5f);
    else if (!(inAnchor & kAnchorTop))
        outY = (float)UMFloor((theHeight - theDesignHeight * theScale) * 0.5f + 0.5f);
    if ((inAnchor & 0xf) == kAnchorRight)
        outX = (float)UMFloor(theWidth - theDesignWidth * theScale + 0.5f);
    else if ((inAnchor & 0xf) != kAnchorLeft)
        outX = (float)UMFloor((theWidth - theDesignWidth * theScale) * 0.5f + 0.5f);
}

// Returns where a point of the window lies in the design of a mapped form's control
GE2DPoint UIAnchor::MapToDesign(const UIForm* inForm, unsigned long inAnchor, const GE2DPoint& inPoint)
{
    float theScale, theX, theY;
    UIAnchor::GetMapping(inForm, inAnchor, theScale, theX, theY);
    return GE2DPoint((inPoint.GetX() - theX) / theScale, (inPoint.GetY() - theY) / theScale);
}

// Returns where a rectangle of the design of a mapped form's control lies in the window
GERectangle UIAnchor::MapToWindow(const UIForm* inForm, unsigned long inAnchor, const GERectangle& inRectangle)
{
    float theScale, theX, theY;
    UIAnchor::GetMapping(inForm, inAnchor, theScale, theX, theY);
    return GERectangle(inRectangle.GetLeft() * theScale + theX, inRectangle.GetTop() * theScale + theY,
                       inRectangle.GetRight() * theScale + theX, inRectangle.GetBottom() * theScale + theY);
}

// Places a control beside another (UIAnchor.h): its own width and height kept, its rectangle's corner set by the
// reference's edge, and the reference's anchor given it
void UIAnchor::PlaceBeside(UIControl* ioControl, const UIControl* inReference, unsigned long inSide, float inGap,
                           float inAlong)
{
    const GERectangle& theReference = inReference->GetRectangle();
    const GERectangle& theOwn = ioControl->GetRectangle();
    float theLeft, theTop;
    if (inSide == kAnchorLeft || inSide == kAnchorRight) {
        theLeft = inSide == kAnchorLeft ? theReference.GetLeft() - inGap - theOwn.GetWidth()
                                        : theReference.GetRight() + inGap;
        theTop = theReference.GetTop() + inAlong;
    } else {
        theLeft = theReference.GetLeft() + inAlong;
        theTop = inSide == kAnchorTop ? theReference.GetTop() - inGap - theOwn.GetHeight()
                                      : theReference.GetBottom() + inGap;
    }
    ioControl->SetLocation(GE2DPoint(theLeft, theTop));
    ioControl->SetMapAnchor(inReference->GetMapAnchor());
}

// Maps what is drawn in 2D from now on as a mapped form's control with this anchor is (the rasterizer's 2D mode
// takes the mapping: GetDrawMapping), until EndMapping
void UIAnchor::BeginMapping(const UIForm* inForm, unsigned long inAnchor)
{
    UIAnchor::GetMapping(inForm, inAnchor, UIAnchor::sDrawScale, UIAnchor::sDrawX, UIAnchor::sDrawY);
}

void UIAnchor::EndMapping()
{
    UIAnchor::sDrawScale = 1.0f;
    UIAnchor::sDrawX = 0.0f;
    UIAnchor::sDrawY = 0.0f;
}

// Sets the mapping of what is drawn in 2D from now on: for a control that draws a part of itself another way than
// its anchor maps it (a border in the window's own pixels, lines in a viewport of its own)
void UIAnchor::SetDrawMapping(float inScale, float inX, float inY)
{
    UIAnchor::sDrawScale = inScale;
    UIAnchor::sDrawX = inX;
    UIAnchor::sDrawY = inY;
}

// Returns the mapping of what is drawn in 2D now
void UIAnchor::GetDrawMapping(float& outScale, float& outX, float& outY)
{
    outScale = UIAnchor::sDrawScale;
    outX = UIAnchor::sDrawX;
    outY = UIAnchor::sDrawY;
}

// Returns the font a mapped form's text is drawn with at a scale: the same face at the scaled size (kept; the
// font table holds the reference)
GEFont* UIAnchor::GetScaledFont(GEFont* inFont, float inScale)
{
    static std::map<std::pair<GEFont*, unsigned long>, GEFont*> sFonts;
    unsigned long theSize = (unsigned long)UMFloor((float)inFont->GetFontSize() * inScale + 0.5f);
    if (theSize == inFont->GetFontSize() || theSize == 0)
        return inFont;
    std::pair<GEFont*, unsigned long> theKey(inFont, theSize);
    std::map<std::pair<GEFont*, unsigned long>, GEFont*>::iterator theFound = sFonts.find(theKey);
    if (theFound != sFonts.end())
        return theFound->second;
    GEFont* theFont = UIFontTable::FindOrCreateFont(inFont->GetFontName(), inFont->GetFontStyle(),
                                                    inFont->GetFontQuality(), theSize);
    sFonts[theKey] = theFont;
    return theFont;
}
