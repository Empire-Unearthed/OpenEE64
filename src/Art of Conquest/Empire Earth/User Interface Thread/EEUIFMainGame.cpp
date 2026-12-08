// Art of Conquest's functions of Empire Earth/User Interface Thread/EEUIFMainGame.cpp (tools/game_switch.py): unit
// kinds as flags, the Cp missile base and the teleporter, the flare mode, the trade and space parts of the main game
// form
#include <windows.h>
#include <mbstring.h>
#include <algorithm>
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
#include "lle/GERasterizer.h"
#include "lle/GERhombus.h"
#include "lle/GEBitmap.h"
#include "lle/FSFileSpec.h"
#include "lle/FSArchive.h"
#include "lle/FSPath.h"
#include "lle/TMPoll.h"
#include "lle/TSCriticalSection.h"
#include "lle/TSScheduler.h"
#include "lle/SESample.h"
#include "lle/SESMInstanceNode.h"
#include "lle/SESoundManager.h"
#include "lle/Input System.h"
#include "lle/ISKeyboard.h"
#include "lle/ISMouse.h"
#include "lle/UIControl.h"
#include "lle/UIEvent.h"
#include "lle/UIEntityGroup.h"
#include "lle/UIBackground.h"
#include "lle/UIFontTable.h"
#include "lle/UIHotKey.h"
#include "lle/UIIMECandidate.h"
#include "lle/UIForm.h"
#include "lle/UIManager.h"
#include "lle/UIButton.h"
#include "lle/NEMessage.h"
#include "lle/NESynchronousCommunications.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPlayer.h"
#include "ee/EEUnit.h"
#include "ee/EEMessage.h"
#include "ee/EECommunications.h"
#include "ee/EEUIManager.h"
#include "ee/EEUIFMainGame.h"
#include "ee/EEUIFMGMainGroup.h"
#include "ee/EEAreaUtilities.h"
#include "lle/UResourceFile.h"
#include "lle/GEFont.h"
#include "lle/GEText.h"
#include "lle/UIScrollBar.h"
#include "lle/UITextLabel.h"
#include "lle/UITLScrolling.h"
#include "lle/UIEditBox.h"
#include "lle/UIListBox.h"
#include "lle/UILBString.h"
#include "lle/UIComboBox.h"
#include "lle/UIBitmap.h"
#include "lle/UIBitmapBackground.h"
#include "ee/EmpireEarth.h"
#include "lle/GETerrainMesh.h"
#include "ee/EEMap.h"
#include "ee/EEMedia.h"
#include "ee/EEGraphicObject.h"
#include "ee/EESoundObject.h"
#include "ee/EEGameSound.h"
#include "ee/EEButtonObject.h"
#include "ee/EEGraphics.h"
#include "ee/EEUnitPicker.h"
#include "ee/EEGhostUnit.h"
#include "ee/EETileCoordinate.h"
#include "lle/NESynchronousServer.h"
#include "ee/EEServer.h"
#include "ee/EEUserInterface.h"
#include "ee/EEPhysics.h"
#include "ee/EEMouse.h"
#include "ee/EEAction.h"
#include "ee/EEAScroll.h"
#include "ee/EEAMouseClick.h"
#include "ee/EEALasso.h"
#include "ee/EEABuild.h"
#include "ee/EEACalamity.h"
#include "lle/USingleton.h"
#include "ee/EECalamityManager.h"
#include "ee/EECalamityClass.h"
#include "ee/EELocationCalamityClass.h"
#include "ee/EECCVolcano.h"
#include "ee/EEUIEMainGameEvents.h"
#include "ee/EEUIEWheelZoom.h"
#include "ee/EEUIEGrabScroll.h"
#include "ee/EEUIEHotKeyZoom.h"
#include "ee/EEUIEKeyboardScroll.h"
#include "ee/EEUIECameraEvents.h"
#include "ee/EEUIEHotKeyEvents.h"
#include "ee/EEUICChatLine.h"
#include "ee/EEUIBSavedGroup.h"
#include "ee/EEUICUnitIconBar.h"
#include "ee/EEUIFMGErrorLog.h"
#include "ee/EEUIFMGGChat.h"
#include "ee/EEUIFMGGCivBuilder.h"
#include "ee/EEUIFMGGDiplomacy.h"
#include "ee/EEUIFMGGOptions.h"
#include "ee/EEUIFMGGStatistics.h"
#include "ee/EEUIFMGUnitHack.h"
#include "lle/UIFormManager.h"
#include "ee/EESMMediaStrings.h"
#include "ee/EEUISCIFormManager.h"
#include "ee/EEUIFMGMainGroup.h"
#include "ee/EEStringIDs.h"
#include "ee/EEModEvents.h"     // DEVIATION (mods): the mods' events
extern RTSRenderObject* gU56534C;           // 0x56534c (the render object pushed when the form closes)
extern float& gMasterVolume;                 // 0x530830 (the master volume Open restores)

#include "ee/EESMDialogMessage.h"

// the status buttons' availability tests (EEUIFMGStatusButton.cpp's range) (provisional names)
long EEModeAtomicBomberRally(void* inLocation, void* inForm);
long EEModeParatrooperRally(void* inLocation, void* inForm);
long EEModeBomberRally(void* inLocation, void* inForm);
long EEModeFighterRally(void* inLocation, void* inForm);
long EEModeTimedAtomicBomberRally(void* inLocation, void* inForm);
long EEModeTimedBomberRally(void* inLocation, void* inForm);
long EEModeTimedFighterRally(void* inLocation, void* inForm);
long EEModeTimedRally(void* inLocation, void* inForm);
long EEModeAttackGround(void* inLocation, void* inForm);
long EEModeBuild(void* inLocation, void* inForm);
long EEModeGate(void* inLocation, void* inForm);
long EEModeWall(void* inLocation, void* inForm);
long EEModeFlare(void* inLocation, void* inForm);
long EEModeGarrison(void* inLocation, void* inForm);
long EEModeUnload(void* inLocation, void* inForm);
long EEModeHeal(void* inLocation, void* inForm);
long EEModeConvert(void* inLocation, void* inForm);
long EEModeCalamity(void* inLocation, void* inForm);
long EEModeNormal(void* inLocation, void* inForm);
long EEModeRally(void* inLocation, void* inForm);
long EEModeCamera(void* inLocation, void* inForm);
bool EEModeKeyboardCinematic(void* inForm);
bool EEModeKeyboardNone(void* inForm);  // `return false` (ICF-folded)
bool EEFn27C0B4B(void* inForm);   // another `return false` (the ctor reloads its address: a different
                                             // function, ICF-folded into the same body)
long EEModeMouseNone(void* inLocation, void* inForm);  // `return 0` (ICF-folded)
long EEGetAttackRangeKind(EEUnit* inUnit, unsigned long inCommand, bool inAllowDead);
bool EECanEnterUnit(unsigned long inArg1, unsigned long inArg2);

// FUNCTION: EXE 0x662e73
// Creates the main game form: its panel groups, mouse actions (scroll, zoom, click, lasso, build, calamity),
// the mouse and keyboard tests of every interface mode, the unit hack and the error strings
EEUIFMainGame::EEUIFMainGame(UIManager* inManager, const UIDbDataForms& inData) : UIForm(inManager, inData, true)
{
    unsigned long i;

    ESVERIFY_AT(TSScheduler::CreateCriticalSection(this->mErrorCriticalSection) == keseOK, 633);
    this->mInfoBlinking = false;
    this->mIsButtonBlinking = false;
    this->mIsRelaidOut = false;   // DEVIATION: ours
    this->mDrawToolTipShadow = false;
    this->mIsCursorLocked = false;
    this->mUIState = 0;
    this->mEntityGroup = 0;
    this->mCurrentGroup = 0;
    for (i = 0; i < 6; i++)
        this->CreateGroup(i);
    this->mUnitHack = new EEUIFMGUnitHack(this);
    this->mElapsed = 0;
    this->mPoll = new TMPoll(200, 0, false);
    this->mPoll->Start();
    this->mScroll = new EEAScroll;
    this->mScroll->mEdges = GERectangle(0.0f, 0.0f, (float)gGameWindowWidth - 1.0f, (float)gGameWindowHeight - 1.0f);
    this->mMouseClick = new EEAMouseClick;
    this->mLasso = new EEALasso;
    this->mBuild = new EEABuild;
    this->mCalamity = new EEACalamity;
    this->mMediaID = -1;
    this->mEntityGroupSet = false;
    this->mStringsChanged = false;
    this->mClockMode = 0;
    this->GetEntityGroup(0)->Enable();
    this->SetEntityGroup(1);
    this->GetEntityGroup(9)->Disable();
    this->GetEntityGroup(8)->Disable();
    this->mMouseTests[0] = EEModeNormal;
    this->mMouseTests[9] = EEModeBomberRally;
    this->mMouseTests[8] = EEModeFighterRally;
    this->mMouseTests[10] = EEModeAtomicBomberRally;
    this->mMouseTests[1] = EEModeBuild;
    this->mMouseTests[2] = EEModeRally;
    this->mMouseTests[3] = EEModeUnload;
    this->mMouseTests[7] = EEModeGarrison;
    this->mMouseTests[5] = EEModeCalamity;
    this->mMouseTests[6] = EEModeWall;
    this->mMouseTests[11] = EEModeGate;
    this->mMouseTests[12] = EEModeTimedAtomicBomberRally;
    this->mMouseTests[13] = EEModeTimedBomberRally;
    this->mMouseTests[14] = EEModeTimedFighterRally;
    this->mMouseTests[15] = EEModeTimedRally;
    this->mMouseTests[4] = EEModeCamera;
    this->mMouseTests[16] = EEModeHeal;
    this->mMouseTests[17] = EEModeMouseNone;
    this->mMouseTests[18] = EEModeFlare;
    this->mMouseTests[19] = EEModeAttackGround;
    this->mMouseTests[20] = EEModeParatrooperRally;
    this->mMouseTests[21] = EEModeConvert;
    this->mKeyboardTests[0] = EEModeKeyboardNone;
    this->mKeyboardTests[9] = EEModeKeyboardNone;
    this->mKeyboardTests[8] = EEModeKeyboardNone;
    this->mKeyboardTests[10] = EEModeKeyboardNone;
    this->mKeyboardTests[1] = EEModeKeyboardNone;
    this->mKeyboardTests[2] = EEModeKeyboardNone;
    this->mKeyboardTests[3] = EEModeKeyboardNone;
    this->mKeyboardTests[7] = EEModeKeyboardNone;
    this->mKeyboardTests[5] = EEModeKeyboardNone;
    this->mKeyboardTests[6] = EEModeKeyboardNone;
    this->mKeyboardTests[11] = EEModeKeyboardNone;
    this->mKeyboardTests[12] = EEModeKeyboardNone;
    this->mKeyboardTests[13] = EEModeKeyboardNone;
    this->mKeyboardTests[14] = EEModeKeyboardNone;
    this->mKeyboardTests[15] = EEModeKeyboardNone;
    this->mKeyboardTests[4] = EEFn27C0B4B;
    this->mKeyboardTests[16] = EEModeKeyboardNone;
    this->mKeyboardTests[17] = EEModeKeyboardCinematic;
    this->mKeyboardTests[18] = EEModeKeyboardNone;
    this->mKeyboardTests[19] = EEModeKeyboardNone;
    this->mKeyboardTests[20] = EEModeKeyboardNone;
    this->mKeyboardTests[21] = EEModeKeyboardNone;
    this->mWheelZoom = new EEUIEWheelZoom;
    this->SetMouseWheelMoveEvent(this->mWheelZoom);
    this->mGrabScroll = new EEUIEGrabScroll;
    this->SetMouseMiddleButtonPressedEvent(this->mGrabScroll);
    this->SetMouseMiddleButtonUnpressedEvent(this->mGrabScroll);
    for (i = 0; i < 10; i++) {
        this->AddHotKey(i + 2, kKeyNone, kKeyNone, kKeyNone, new EEUIEHKSelectGroup(i, false), NULL, NULL, new EEUIEHKSelectGroup(i, true),
                  0, false);
        this->AddHotKey(i + 2, kKeyShift, kKeyNone, kKeyNone, new EEUIEHKAddSelectionToGroup(i), NULL, NULL, NULL, 0, false);
        this->AddHotKey(i + 2, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKCreateGroup(i), NULL, NULL, NULL, 0, false);
        this->AddHotKey(i + 2, kKeyAlt, kKeyNone, kKeyNone, new EEUIEHKSelectGroup(i, true), NULL, NULL, NULL, 0, false);
    }
    this->AddHotKey(kKeyS, kKeyAlt, kKeyNone, kKeyNone, new EEUIEMGUnitBehavior(0), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyD, kKeyAlt, kKeyNone, kKeyNone, new EEUIEMGUnitBehavior(1), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyG, kKeyAlt, kKeyNone, kKeyNone, new EEUIEMGUnitBehavior(2), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyA, kKeyAlt, kKeyNone, kKeyNone, new EEUIEMGUnitBehavior(5), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyB, kKeyNone, kKeyNone, kKeyNone, new EEUIESelectClosestAircraft(0), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyA, kKeyNone, kKeyNone, kKeyNone, new EEUIESelectClosestAircraft(1), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyF, kKeyNone, kKeyNone, kKeyNone, new EEUIESelectClosestAircraft(2), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyD, kKeyNone, kKeyNone, kKeyNone, new EEUIESelectClosestAircraft(3), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyS, kKeyNone, kKeyNone, kKeyNone, new EEUIESelectClosestAircraft(4), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyW, kKeyNone, kKeyNone, kKeyNone, new EEUIESelectClosestAircraft(5), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyPrior, kKeyNone, kKeyNone, kKeyNone, new EEUIEMGShowPreviousMessages, NULL, NULL, NULL, 0, true);
    this->AddHotKey(kKeyB, kKeyShift, kKeyNone, kKeyNone, new EEUIESelectClosestAircraft(0), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyA, kKeyShift, kKeyNone, kKeyNone, new EEUIESelectClosestAircraft(1), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyF, kKeyShift, kKeyNone, kKeyNone, new EEUIESelectClosestAircraft(2), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyD, kKeyShift, kKeyNone, kKeyNone, new EEUIESelectClosestAircraft(3), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyS, kKeyShift, kKeyNone, kKeyNone, new EEUIESelectClosestAircraft(4), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyW, kKeyShift, kKeyNone, kKeyNone, new EEUIESelectClosestAircraft(5), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyUp, kKeyNone, kKeyNone, kKeyNone, NULL, new EEUIEKeyboardScroll(0), NULL, NULL, 0, true);
    this->AddHotKey(kKeyDown, kKeyNone, kKeyNone, kKeyNone, NULL, new EEUIEKeyboardScroll(1), NULL, NULL, 0, true);
    this->AddHotKey(kKeyLeft, kKeyNone, kKeyNone, kKeyNone, NULL, new EEUIEKeyboardScroll(2), NULL, NULL, 0, true);
    this->AddHotKey(kKeyRight, kKeyNone, kKeyNone, kKeyNone, NULL, new EEUIEKeyboardScroll(3), NULL, NULL, 0, true);
    this->AddHotKey(kKeyShift, kKeyNone, kKeyNone, kKeyNone, new EEUIEMGEnterShiftMode, NULL, new EEUIEMGExitShiftMode, NULL, 0, true);
    this->AddHotKey(kKeyDelete, kKeyNone, kKeyNone, kKeyNone, new EEUIEMGKillUnits(false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyDelete, kKeyShift, kKeyNone, kKeyNone, new EEUIEMGKillUnits(true), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyAdd, kKeyNone, kKeyNone, kKeyNone, new EEUIEMGChangeGameSpeed(true), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeySubtract, kKeyNone, kKeyNone, kKeyNone, new EEUIEMGChangeGameSpeed(false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyEscape, kKeyNone, kKeyNone, kKeyNone, new EEUIEMGCancelUpdateState, NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyReturn, kKeyNone, kKeyNone, kKeyNone, new EEUIEMGDisplayChat, NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyNumpadEnter, kKeyNone, kKeyNone, kKeyNone, new EEUIEMGDisplayChat, NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyRBracket, kKeyNone, kKeyNone, kKeyNone, NULL, new EEUIEHotKeyZoom(0), NULL, NULL, 0, true);
    this->AddHotKey(kKeyLBracket, kKeyNone, kKeyNone, kKeyNone, NULL, new EEUIEHotKeyZoom(1), NULL, NULL, 0, true);
    this->AddHotKey(kKeyComma, kKeyNone, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(0, false, true, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyComma, kKeyShift, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(0, false, true, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyComma, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(0, false, true, true), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyGrave, kKeyNone, kKeyNone, kKeyNone, new EEUIEDisableMouseMove, new EEUIERotateCamera, new EEUIEEnableMouseMove, NULL, 0, true);
    this->AddHotKey(kKeyPeriod, kKeyNone, kKeyNone, kKeyNone, new EEUIEMGFollowUnit(false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyA, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeArcheryRange, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyB, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeBarracks, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyC, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeSiegeFactory, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyF, kKeyAlt, kKeyNone, kKeyNone, new EEUIEMGFlareMode, NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyF, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeTankFactory, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyG, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeGranary, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyH, kKeyNone, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeTownCenter, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyI, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeMissileBase, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyN, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeSettlement, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyQ, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeAirport, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyR, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeCyberFactory, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyS, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeStable, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyV, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeNavyYard, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyX, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeCyberLaboratory, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyY, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeTemple, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyZ, kKeyControl, kKeyAlt, kKeyNone, new EEUIEMGAttackPlayer(false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyZ, kKeyControl, kKeyShift, kKeyNone, new EEUIEMGAttackPlayer(true), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyTab, kKeyNone, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeCitizen, true, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyTab, kKeyShift, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeCitizen, true, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyTab, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeCitizen, true, false, true), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeySpace, kKeyNone, kKeyNone, kKeyNone, new EEUIEHKPlayerEvent, NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyF1, kKeyNone, kKeyNone, kKeyNone, new EEUIEMGEnterScenarioEditor, NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyF2, kKeyNone, kKeyNone, kKeyNone, new EEUIEMGTogglePerspective, NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyF3, kKeyNone, kKeyNone, kKeyNone, new EEUIEMGPauseGame, NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyBackslash, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeCpMissileBase, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeySlash, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypePriestTower, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyM, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeMarketCP, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyU, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeUniversity, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyZ, kKeyControl, kKeyNone, kKeyNone, new EEUIEHKUnitSelection(kUnitTypeHospital, false, false, false), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyF4, kKeyNone, kKeyNone, kKeyNone, new EEUIEMGInGameLoadAndSave(0), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyF4, kKeyShift, kKeyNone, kKeyNone, new EEUIEMGInGameLoadAndSave(1), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyF4, kKeyControl, kKeyNone, kKeyNone, new EEUIEMGInGameLoadAndSave(2), NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyF5, kKeyNone, kKeyNone, kKeyNone, new EEUIEMGToggleShowHiddenUnits, NULL, NULL, NULL, 0, false);
    this->AddHotKey(kKeyF10, kKeyNone, kKeyNone, kKeyNone, NULL, NULL, new EEUIEMGDisplayOptions, NULL, 0, false);
    this->AddHotKey(kKeyF11, kKeyNone, kKeyNone, kKeyNone, new EEUIEMGToggleGameClock, NULL, NULL, NULL, 0, false);
    this->SetHotKeyMode(0);
    this->mB5F0 = false;
    this->mRefreshGroup = true;
}

// FUNCTION: EXE 0x66588c
// Returns the cursor for a citizen selection over a unit: gather, repair, enter (garrison) or attack
long EEUIFMainGame::GetCommandOnUnit(EEUnit* inUnit, unsigned long inCommand, unsigned long inFlags, bool inAllowDead)
{
    EEPlayer* thePlayer = gWorld.GetCurrentPlayer();
    EEPlayer* theOwner = inUnit->mPlayer;
    long theResult = 0;
    EESelectedGroup* theGroup = thePlayer->mSelectedGroup;
    unsigned long theCount = theGroup->GetNumUnits();
    if (EEUUGetIsUnitClassTargetable(NULL, inUnit->mUnitClass)) {
        EEComplexUnit* theRepairer = theGroup->FindUnitWithFlags(kUnitKindCitizen);
        if (theRepairer->CanGather(inUnit, inUnit->GetTileX(), inUnit->GetTileY(), false, false)) {
            theResult = 4;
            // DEVIATION (mods): asked where Empire Earth's text of this function asks it (ee/EEModEvents.h)
            if (gModHandlers[kModEventCanGather] != NULL && !EEModAskCanGather(thePlayer, inUnit, true))
                theResult = 0xe;
        } else if (theOwner == thePlayer) {
            // DEVIATION: the repair cursor for a land building, as the click repairs one (EEAMouseClick::Execute): the
            // original asked the selection's kind flags, which an armed building (a pillbox) and a fortress do not
            // carry, and named the missile bases, the airport, the teleporter and the towers back in
            if (inUnit->mUnitClass->IsLandBuilding() &&
                (inAllowDead || inUnit->mHitPoints > 0 && inUnit->mHitPoints < inUnit->mStats->mMaxHitPoints)) {
                theResult = 5;
            } else if (EECanEnterUnit(inFlags, inCommand) && inUnit->mTileNode != NULL && inUnit->mComplexUnit->mIsBuilt) {
                theResult = 0xb;
            }
        } else if (thePlayer->mEnemies[theOwner->mPlayerID] != 0 && inUnit->mHitPoints > 0) {
            for (unsigned long i = 0; i < theCount; i++) {
                EEComplexUnit* theUnit = theGroup->GetUnit(i);
                if ((theUnit->mUnitClass->mKindFlags & kUnitKindCitizen) == 0)
                    continue;
                if (theUnit->GetComplexUnit()->CanAttackClass(inUnit->GetUnitClass()))
                    theResult = 1;
                break;
            }
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x665e89
// Returns the cursor for a priest or medic selection over a unit: heal, enter, convert, shielded, or attack
long EEUIFMainGame::GetTransportCommand(EEUnit* inUnit, unsigned long inCommand, unsigned long inFlags, bool inAllowDead)
{
    EEPlayer* thePlayer = gWorld.GetCurrentPlayer();
    EEComplexUnit* theTarget = inUnit->mComplexUnit;
    EEComplexUnit* theFirst = thePlayer->mSelectedGroup->GetFirstUnit();
    long theResult = 0;
    bool theShielded = false;
    bool theCanConvert = false;

    if (EEUUGetIsUnitClassTargetable(NULL, inUnit->mUnitClass)) {
        EEPlayer* theOwner = inUnit->mPlayer;
        bool theAllied = theOwner == thePlayer || thePlayer->mEnemies[theOwner->mPlayerID] == 0;
        if (theAllied) {
            if (EECanHeal(theFirst, theTarget))
                theResult = 0x12;
            if (theOwner == thePlayer && EECanEnterUnit(inFlags, inCommand) && inUnit->mTileNode != NULL &&
                inUnit->mComplexUnit->mIsBuilt)
                theResult = 0xb;
        } else if (theTarget != NULL) {
            unsigned long i = 0;
            while (true) {
                if (!(i < thePlayer->mSelectedGroup->GetNumUnits()))
                    break;
                if (theCanConvert) {
                    theResult = 10;
                    break;
                }
                if (theShielded) {
                    theResult = 0x10;
                    break;
                }
                EEComplexUnit* theUnit = thePlayer->mSelectedGroup->GetUnit(i);
                if (!theUnit->mUnitClass->IsCrusader()) {
                    if (theUnit->mUnitClass->IsPriest() && EECanConvert(theUnit, theTarget, theShielded))
                        theCanConvert = true;
                    else
                        theCanConvert = false;
                }
                i++;
            }
            if (theCanConvert)
                theResult = 10;
            else if (theShielded)
                theResult = 0x10;
            else
                theResult = EEGetAttackRangeKind(inUnit, inCommand, inAllowDead);
        }
    }
    return theResult;
}

// FUNCTION: EXE 0x666384
// Starts placing a building from a unit's tech when it can be produced; otherwise beeps and explains in
// the chat log
void EEUIFMainGame::BuildUnit(unsigned long inUnitID, long inTechnology)
{
    UWideString theError;
    EEPlayer* thePlayer = gWorld.GetCurrentPlayer();
    EETechTreeNode* theNode = thePlayer->mTechnologies->Get(inTechnology);
    RTSUnit* theUnit = thePlayer->GetUnit(inUnitID);

    if (theUnit == NULL || theNode == NULL || static_cast<EEUnit*>(theUnit)->mComplexUnit == NULL)
        return;
    if (thePlayer->CanProduce(inTechnology, static_cast<EEUnit*>(theUnit)->mComplexUnit->mUnitClass->GetUnitType(), 1, true, 3,
                            &theError)) {
        gSoundManager->Play(EESoundObject::Get(kSoundButton1)->GetSampleID(), 1.0f, 0.0f, 1.0f, false, NULL);
        this->mBuild->mTechnology = inTechnology;
        this->SetUIState(1);
        EEGhostUnit::Create(this->GetMouseLocation(), theNode->mData->mUnitClass, thePlayer, 0.0f, false);
    } else {
        gSoundManager->Play(EESoundObject::Get(kSoundButton2)->GetSampleID(), 1.0f, 0.0f, 1.0f, false, NULL);
        gUserInterface->AddChatLogEntry(theError, 0);
    }
}

// FUNCTION: EXE 0x66679a
// Enters flare mode when units are selected
void EEUIFMainGame::StartFlare()
{
    if (!(gWorld.GetCurrentPlayer()->mSelectedGroup->GetNumUnits() > 0))
        return;
    this->SetUIState(0x15);
    gSoundManager->Play(EESoundObject::Get(kSoundButton1)->GetSampleID(), 1.0f, 0.0f, 1.0f, false, NULL);
    this->GetControl(kMainGameCancelUIMode)->SetDisplayMode(kDisplayModeShown);
    if (gUIManager->mMainGameForm != NULL)
        gUIManager->mMainGameForm->mRefreshGroup = true;
}
