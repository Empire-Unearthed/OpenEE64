// DEVIATION: not in the original. The widescreen layout. The original lays every control and background of the UI
// database out as fractions of the window (kLayoutProportional), across by its width and down by its height, so in a
// window wider than 4:3 its 4:3 design is stretched. Here the height's scale is used across too, and each element is
// held at the window's left edge, at its centre or at its right edge, or spans between both edges: as the tables
// load, the proportional left and right edges of their layouts are rewritten to the kLayoutAnchor types
// (UILayoutUtility.h). The form the game gives rules for (its HUD: EEUIAnchorRules.cpp) is spread over the window's
// width, element by element; every other form keeps its composition, centred. In a window that is 4:3 or narrower
// every edge lies where the original puts it (but for a filled strip's right edge). UIAnchor.cpp. Requires
// lle/UILayoutUtility.h.
// With one screen size the menus are no longer shown at the size they were drawn for only, so what a form sizes in
// pixels takes the form's scale as well (GetScale).
// The UI scale (SetScale): the original fits every form's design to the window's height. A scale in pixels of the
// window to one of the design can be set instead, one for the form with rules and one for every other form. A form's
// design then takes a part of the window (GetShare): every other form's is laid out in the middle of the window
// (GetScreen), and the form with rules keeps its elements at the window's edges, top and bottom as well
// (CalculateRectangle). The tables' layouts are turned into rectangles through CalculateRectangle and
// CalculateFormRectangle. With no scale set every rectangle is the one the layout itself gives.
#ifndef LLE_UIANCHOR_H
#define LLE_UIANCHOR_H

class GE2DPoint;
class GEFont;
class GERectangle;
class UIControl;
class UIForm;
class UILayoutUtility;

// How an element is held across the window
enum UIAnchorType {
    kAnchorLeft = 0,
    kAnchorCenter = 1,
    kAnchorRight = 2,
    kAnchorStretch = 3,   // the left edge held left, the right edge held right
    kAnchorFill = 4,      // the left edge held left, the right edge at the window's right edge
    kAnchorNone = 5,      // a mapped form's control that lies in the window's own pixels (over the 3D view)
    // a mapped form's control only: how it is held up and down the window, added to kAnchorLeft, kAnchorCenter or
    // kAnchorRight (neither: in the middle). They differ when the UI scale leaves room above and below the design
    kAnchorTop = 0x10,
    kAnchorBottom = 0x20,
};

// The anchor of the elements mFirstID .. mLastID of the form with rules
struct UIAnchorRule {
    unsigned long mFirstID;
    unsigned long mLastID;
    unsigned long mAnchor;
};

// The anchor of the controls mFirstID .. mLastID of another form (SetFormControlRules): kAnchorLeft, kAnchorCenter,
// kAnchorRight or kAnchorStretch, with kAnchorTop or kAnchorBottom to hold it at the window's top or bottom. Such a
// control is held at the window's edges, not the design's, where the UI scale leaves margins around the design
// (CalculateControlRectangle). Every control of such a form that no rule names is centred
struct UIFormAnchorRule {
    unsigned long mFormID;
    unsigned long mFirstID;
    unsigned long mLastID;
    unsigned long mAnchor;
};

class LLE_API UIAnchor {
public:
    static void AnchorBackground(UILayoutUtility& ioLayout, float& ioHorizontalCount, unsigned long inFormID,
                                 unsigned long inBackgroundID);
    static void AnchorControl(UILayoutUtility& ioLayout, unsigned long inFormID, unsigned long inControlID);
    static void AnchorForm(UILayoutUtility& ioLayout);
    static void CalculateFormRectangle(const UILayoutUtility& inLayout, const UIForm* inForm, const GERectangle& inScreen,
                                       GERectangle& outRectangle);
    static void CalculateControlRectangle(const UILayoutUtility& inLayout, const UIForm* inForm,
                                          unsigned long inControlID, const GERectangle& inScreen,
                                          GERectangle& outRectangle, bool inExclusive);
    static void CalculateRectangle(const UILayoutUtility& inLayout, const UIForm* inForm, const GERectangle& inScreen,
                                   GERectangle& outRectangle, bool inExclusive);
    static GERectangle GetDesign(const UIForm* inForm);
    static unsigned long GetFormControlAnchor(unsigned long inFormID, unsigned long inControlID);
    static bool GetHasMargins(const UIForm* inForm);
    static bool GetIsScale(float inScale, float inRulesScale)
    {
        return UIAnchor::sScale == inScale && UIAnchor::sRulesScale == inRulesScale;
    }
    static float GetPoint(unsigned long inType, float inOffset, unsigned long inWidth, unsigned long inHeight);
    static float GetScale(const UIForm* inForm);
    static void GetScreen(const UIForm* inForm, GERectangle& ioScreen);
    static float GetShare(const UIForm* inForm);
    static float GetVerticalPoint(float inOffset, unsigned long inWidth, unsigned long inHeight);
    static void SetRules(unsigned long inFormID, unsigned long inDesignedHeight, unsigned long inPixelHeight,
                         const UIAnchorRule* inControlRules, unsigned long inControlRuleCount,
                         const UIAnchorRule* inBackgroundRules, unsigned long inBackgroundRuleCount);
    static void SetFormControlRules(const UIFormAnchorRule* inRules, unsigned long inRuleCount);
    // The other forms' backgrounds that the window's shape must not stretch: a background laid over the whole window
    // by its record is held with its form's composition instead, its height fitted to the window and centred
    // (kAnchorCenter, the only anchor these rules take)
    static void SetFormBackgroundRules(const UIFormAnchorRule* inRules, unsigned long inRuleCount);
    // Whether a background is one of those: a picture cut into tiles (UIBFull) is then drawn in its own rectangle,
    // not over its form's
    static bool GetIsHeldBackground(unsigned long inFormID, unsigned long inBackgroundID);
    static void SetScale(float inScale, float inRulesScale);
    // The mapped form: a form built in code in the pixels of one design size (UIForm::SetMappedDesign; the scenario
    // editor, 800x600). Its controls keep their rectangles in the design's pixels, so what the form computes from
    // them stands, and each control is mapped to the window where it is drawn and where the mouse is tested: the
    // design at the UI scale (fitted to the window's height at 0), held across the window as the control's anchor
    // says (UIControl::SetMapAnchor: kAnchorLeft, kAnchorCenter, kAnchorRight, with kAnchorTop or kAnchorBottom; kAnchorNone lies in window pixels).
    static void BeginMapping(const UIForm* inForm, unsigned long inAnchor);
    static void EndMapping();
    static void GetDrawMapping(float& outScale, float& outX, float& outY);
    static void SetDrawMapping(float inScale, float inX, float inY);
    static void GetMapping(const UIForm* inForm, unsigned long inAnchor, float& outScale, float& outX, float& outY);
    static GEFont* GetScaledFont(GEFont* inFont, float inScale);
    static GE2DPoint MapToDesign(const UIForm* inForm, unsigned long inAnchor, const GE2DPoint& inPoint);
    static GERectangle MapToWindow(const UIForm* inForm, unsigned long inAnchor, const GERectangle& inRectangle);
    // ioControl placed beside inReference on the side inSide (kAnchorLeft, kAnchorRight, kAnchorTop, kAnchorBottom:
    // left of it, right of it, above it, below it), inGap design pixels from that edge and inAlong from its left
    // (above, below) or top (left, right) edge, and given inReference's anchor: each anchor is one translation
    // (CalculateRectangle), so the two stay so in every window. Once: an edge the game moves later is not followed
    static void PlaceBeside(UIControl* ioControl, const UIControl* inReference, unsigned long inSide, float inGap,
                            float inAlong);
private:
    static float Anchor(UILayoutUtility& ioLayout, unsigned long inFormID, unsigned long inID,
                        const UIAnchorRule* inRules, unsigned long inRuleCount, unsigned long inAnchor = kAnchorCenter);
    static float GetRulesShare(unsigned long inWidth, unsigned long inHeight);

    static unsigned long sFormID;
    static unsigned long sDesignedHeight;   // of the form with rules
    static unsigned long sPixelHeight;      // the window height what the form with rules sizes in pixels is made for
    static float sScale;                    // pixels of the window to one of the design; 0: the design fits the window
    static float sRulesScale;               // the same, of the form with rules
    static const UIAnchorRule* sControlRules;
    static unsigned long sControlRuleCount;
    static const UIAnchorRule* sBackgroundRules;
    static unsigned long sBackgroundRuleCount;
    static const UIFormAnchorRule* sFormControlRules;   // of the other forms' controls that are not centred
    static unsigned long sFormControlRuleCount;
    static const UIFormAnchorRule* sFormBackgroundRules;   // of the other forms' backgrounds that are not stretched
    static unsigned long sFormBackgroundRuleCount;
    static float sDrawScale;                // the mapping of what is drawn in 2D now (1, 0, 0: none)
    static float sDrawX;
    static float sDrawY;
};

#endif
