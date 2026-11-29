// DEVIATION: not in the original. The widescreen layout's rules for the main game form (lle/UIAnchor.h): how each
// control and background of the HUD is held across a window wider than 4:3. EEUIAnchorRules.cpp; given to the engine
// by EEUIManager's constructor before the UI database loads. Requires lle/UIAnchor.h.
#ifndef EE_EEUIANCHORRULES_H
#define EE_EEUIANCHORRULES_H

const unsigned long kMainGameDesignedHeight = 1200;   // of the main game form (DB\dbuiforms.dat)
// The window height the HUD's unscaled fonts and pixel sizes are made for: half the design, 800x600. There the fonts
// the HUD's records do scale come out at their table sizes (Tahoma 14 in the chat lines' 34 of 1200, Tahoma 12 in the
// clock's 31, Tahoma 10 in the resource amounts' 28), so the unscaled ones beside them are in proportion
const unsigned long kMainGamePixelHeight = 600;

// The control group buttons of the HUD (DB\dbuicontrols.dat): one block at the window's right, which the unit icon
// bar reaches (EEUICUnitIconBar::ExtendToGroupButtons)
const unsigned long kMainGameGroupButtonFirstID = 881;
const unsigned long kMainGameGroupButtonLastID = 890;

extern const UIAnchorRule kMainGameControlAnchors[];
extern const unsigned long kMainGameControlAnchorCount;
extern const UIAnchorRule kMainGameBackgroundAnchors[];
extern const unsigned long kMainGameBackgroundAnchorCount;
// The other forms' controls that are not centred with their form's composition
extern const UIFormAnchorRule kFormControlAnchors[];
extern const unsigned long kFormControlAnchorCount;
// The other forms' backgrounds that are held with their form's composition, not stretched over the window
extern const UIFormAnchorRule kFormBackgroundAnchors[];
extern const unsigned long kFormBackgroundAnchorCount;

#endif
