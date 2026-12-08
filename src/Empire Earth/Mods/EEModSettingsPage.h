// EEModSettingsPage: the Mods page of the Game Settings screen (new unit, not in the original game).
//
// The page is there when the Mods folder holds at least one mod, running or not: a fourth tab beside Video, Audio and
// Interface.
//   - On the left, the mods in load order, a list in a frame: the chosen one is shown on the right; a mod that is
//     switched off is written in red. Beside the list, an arrow up and an arrow down, which move the chosen mod up
//     and down the order, and a check box, which switches it on and off.
//   - On the right, the chosen mod: its name, version and kind, its description, and its own settings (its
//     config.ini, ee/EEModManager.h), a row each: a slider with its number, a check box, a list to choose from, or a
//     heading. More settings than the page has rows are reached with the scroll bar at their right. A setting's
//     Help is its tool tip, shown where the screen shows every tool tip; a setting without one has none.
//   - A heading holds the rows after it up to the next heading of its depth or less (its Level): a click on it folds
//     them shut or open, its arrow (the scroll bars' own, at the row's height) pointing right when shut and down when
//     open, further right the deeper the heading. The rows that are left close up and the scroll bar follows them; the
//     heading stays where it was clicked. A group starts as its config.ini says (Open), and the page remembers the
//     player's folds of each mod until the game ends.
// OK writes the list (config.ini's [Mods]) and the settings (Mods\<folder>.ini). Mods apply when the game starts, so while the page
// would run other mods than this start runs, or the same in another order or with other settings, OK reads Restart,
// and pressing it closes the game and starts it again; put back as it was, it reads OK again. Cancel forgets the
// changes; Reset Defaults, on this page, puts the chosen mod's settings back to their defaults.
//
// The page's controls are rows of the UI controls table like every other control of the screen: they are added to
// the table in memory (EEModSettingsAddControls), as copies of the screen's own controls, once the mods' scripts have
// run and before the game reads it, so the game's own code makes them and they look and resize as the rest does.
// They take places of the form that no control of its has then (a mod's script may add its own to the screen): the
// places of the layout below where those are all free, as on Empire Earth's own screen, else the same layout moved
// above every control the form has; the form's control count is raised to hold them.
#ifndef EE_MODSETTINGSPAGE_H
#define EE_MODSETTINGSPAGE_H

class EEModDatabase;
class UIForm;

enum {
    kModPageOptions = 12,       // how many settings the right side shows at a time (the scroll bar for the rest)
};

// The page's layout: its places among the Game Settings form's controls where those are free, as they are among Empire
// Earth's own (else each but the tab's moved by one number, above every control the form has: EEModSettingsPage.cpp,
// EEModPagePlace)
enum {
    kModPageTab = 4,            // (the place after the three tabs, always: a tab unchecks its neighbours)
    kModPageTitle = 20,
    kModPageModName = 30,       // the chosen mod: its name, version and kind
    kModPageModInfo = 44,       // ... its description, or why it is not running
    kModPageHelp = 45,          // a note under the settings (the mod has none; they cannot be changed now)
    kModPageList = 110,         // the mods in load order
    kModPageUp,                 // the chosen mod up / down the order
    kModPageDown,
    kModPageEnabled,            // the chosen mod on / off
    kModPageScroll,             // the chosen mod's settings: the scroll bar
    // a setting's row: its parts, of which the row shows the ones its kind needs
    kModPageFirstOption = 150,
    kModPageDeepest = 3,        // the deepest a heading may be (Level)
    kModPagePartLabel = 0,
    kModPagePartSlider,
    kModPagePartNumber,
    kModPagePartCheck,
    kModPagePartCombo,
    kModPagePartHeading,
    // a heading's fold arrows, one for each depth (Level 1..3), each further right: the row shows its heading's one
    kModPagePartFold,
    kModPagePartFoldLast = kModPagePartFold + kModPageDeepest - 1,
    kModPageParts,
    kModPageControlCount = kModPageFirstOption + kModPageOptions * kModPageParts,
    kModPageGroup = 4,          // the page's entity group (Video 1, Audio 2, Interface 3; the form's group count where
                                // a mod's script gave it more groups)
};

// Adds the page's controls to the UI tables (dbuicontrols, dbuiforms), once the mods' scripts have run -> false with a
// line in Mods\mods.log when the tables are not as expected (the screen is then as the scripts left it)
bool EEModSettingsAddControls(EEModDatabase& inDatabase);

// The Game Settings screen's hooks (no-ops when the screen has no Mods page)
void EEModSettingsOpen(UIForm* inForm);      // the form opened: fills the page, hidden until its tab is pressed
void EEModSettingsHide(UIForm* inForm);      // another tab was pressed
void EEModSettingsSetInGame(bool inInGame);  // the screen was opened from a game in play: OK never reads Restart
// Another page of the screen has a choice that takes a new start of the game (the Video page's card): OK reads
// Restart for it as for the mods. The screen's own OK does the restart; forgotten when the screen opens again
void EEModSettingsSetOtherRestart(bool inNeeded);
bool EEModSettingsApply();                   // OK: writes the load order and the settings -> whether to start again
void EEModSettingsCancel();                  // Cancel: the list and the settings as the files have them
bool EEModSettingsReset(UIForm* inForm);     // Reset Defaults -> true when the Mods page took it (it is the one shown)
// Closes the game and starts it again: the window goes at once, the new copy waits for this one to be gone
void EEModRestartGame();

#endif
