// DEVIATION: not in the original. The widescreen layout's rules for the main game form (ee/EEUIAnchorRules.h,
// lle/UIAnchor.h): the HUD's groups that the rule by position would split or misplace, by their ids in
// DB\dbuicontrols.dat and DB\dbuiback.dat (form 11, designed at 1600x1200). The resource bar spans the centre; the
// production grid grows right from the unit panel; the chat lines keep their width. Every element not listed here
// goes by where it lies.
#include <windows.h>

#include "lle/LowLevelEngine.h"
#include "lle/UILayoutUtility.h"
#include "lle/UIAnchor.h"
#include "ee/EEUIAnchorRules.h"

const UIAnchorRule kMainGameControlAnchors[] = {
    {239, 244, kAnchorCenter},     // the resource amounts
    {263, 263, kAnchorCenter},     // the population
    {264, 264, kAnchorCenter},     // the epoch title
    {297, 299, kAnchorCenter},     // the conversion and wonder notices
    {300, 301, kAnchorCenter},     // the temporary object and player lists
    {832, 832, kAnchorCenter},     // the dialog message
    {892, 892, kAnchorCenter},     // the dialog portrait
    {321, 329, kAnchorLeft},       // the action buttons
    {429, 435, kAnchorLeft},       // the chat lines
    {700, 795, kAnchorLeft},       // the train and research buttons
    {829, 831, kAnchorLeft},       // the timed rally buttons
    {891, 891, kAnchorLeft},       // the unit icon bar
    {3004, 3007, kAnchorLeft},     // the behaviour buttons
    {3108, 3115, kAnchorLeft},     // the formation buttons
    {3226, 3226, kAnchorLeft},     // the cancel button
    {kMainGameGroupButtonFirstID, kMainGameGroupButtonLastID, kAnchorRight},   // the control group buttons, one block
    {245, 245, kAnchorStretch},    // the help line
    {266, 268, kAnchorStretch},    // the error log and the unit selection and command layers over the 3D view
};
const unsigned long kMainGameControlAnchorCount = sizeof(kMainGameControlAnchors) / sizeof(kMainGameControlAnchors[0]);

// The other forms' controls that are held at an edge of the window, not centred with their form's composition
// (DB\dbuicontrols.dat). The main menu (form 12): the build line in the window's top left corner, the copyright
// notice at the middle of its bottom
const UIFormAnchorRule kFormControlAnchors[] = {
    {12, 356, 356, kAnchorLeft | kAnchorTop},          // the main menu's build line
    {12, 3356, 3356, kAnchorCenter | kAnchorBottom},   // the main menu's copyright notice
};
const unsigned long kFormControlAnchorCount = sizeof(kFormControlAnchors) / sizeof(kFormControlAnchors[0]);

// The other forms' backgrounds that are a part of their form's composition, not a picture behind it: stretched to the
// window they would move off the controls laid on them, so they are held with the composition, their height fitted
// to the window (DB\dbuiback.dat). The civilization builder (form 7): its frame holds the lists
const UIFormAnchorRule kFormBackgroundAnchors[] = {
    {7, 14, 14, kAnchorCenter},   // the civilization builder's frame
};
const unsigned long kFormBackgroundAnchorCount = sizeof(kFormBackgroundAnchors) / sizeof(kFormBackgroundAnchors[0]);

const UIAnchorRule kMainGameBackgroundAnchors[] = {
    {102, 102, kAnchorCenter},     // the epoch title's panel
    {109, 110, kAnchorCenter},     // the epoch title's bookends
    {117, 123, kAnchorCenter},     // the resource bar and its icons
    {124, 124, kAnchorFill},       // the strip beside the resource bar, to the right edge behind it
    {100, 100, kAnchorLeft},       // the unit panel
    {103, 103, kAnchorLeft},       // the bottom strip's left end
    {111, 113, kAnchorLeft},       // the unit panel's edges
    {151, 152, kAnchorLeft},       // the behaviour and formation buttons' panels
    {101, 101, kAnchorRight},      // the mini map's frame
    {105, 107, kAnchorRight},      // the bottom strip's right end and the control groups' strip
    {114, 116, kAnchorRight},      // the mini map's edges
    {143, 145, kAnchorRight},      // the mini map's frame
    {104, 104, kAnchorStretch},    // the bottom strip's middle
    {108, 108, kAnchorStretch},    // the top bar
};
const unsigned long kMainGameBackgroundAnchorCount =
    sizeof(kMainGameBackgroundAnchors) / sizeof(kMainGameBackgroundAnchors[0]);
