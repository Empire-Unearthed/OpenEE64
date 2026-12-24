// Art of Conquest's functions of Empire Earth/Empire Earth/Empire Earth.cpp (tools/game_switch.py): the start-up with
// its sound message box, the intro movies and the command line's movie flag, the database with the civ powers, the
// install checksum over the sorted files, the space-cliff textures' release and the five campaigns' checksums
#include <windows.h>
#include <vector>

#include "lle/LowLevelEngine.h"
#include "EEDataText.h"   // EEDbFindFile: the db tables' text forms
#include "ee/EEModTables.h"   // DEVIATION (AoC as a mod): EEDbLoadModTables, the running mods' own tables
#include "platform/PlatMessage.h"
#include "platform/PlatWindow.h"
#include "platform/PlatFile.h"
#include <stdio.h>
#include <string.h>
#include "platform/PlatPath.h"
#include <string>
#include "lle/GEColor.h"
#include "lle/GESurface.h"
#include "lle/GETextureCoordinate.h"
#include "lle/GETextureManager.h"
#include "lle/GETexture.h"
#include "lle/GEScreen.h"
#include "lle/GEViewport.h"
#include "lle/GEVertexArray.h"
#include "lle/GERasterizer.h"
#include "lle/GETerrainMesh.h"
#include "lle/FSFile.h"

#include "ee/EmpireEarth.h"
#include "ee/RTSWorld.h"
#include "ee/EEWorld.h"
#include "ee/EEPlayer.h"
#include "ee/EEGameOptions.h"
#include "ee/EEGamePreferences.h"
#include "ee/EEEvent.h"
#include "ee/EEDatabase.h"
#include "ee/EEDatabaseTables.h"
#include "ee/EEAIUnitTargetingTable.h"
#include "ee/EETerrainColorTable.h"
#include "ee/EEPathManager.h"
#include "ee/EEAIContinentManager.h"
#include "ee/EEGameState.h"
#include "ee/EEUnitSetManager.h"
#include "ee/EEAEManager.h"
#include "ee/EEAmbientSoundManager.h"
#include "ee/EECivilizationManager.h"
#include "ee/EEDoppelgangerManager.h"
#include "ee/EECivPowersManager.h"
#include "lle/FSRestorable.h"
#include "lle/TSEvent.h"
#include "lle/TSThread.h"
#include "lle/TSScheduler.h"
#include "lle/UResourceFile.h"
#include "lle/TMTimer.h"
#include "lle/FSPersistent.h"
#include "lle/FSPersistentList.h"
#include "lle/GE3DPoint.h"
#include "ee/EEMap.h"
#include "ee/EETeam.h"
#include "ee/EEScenarioManager.h"
#include "ee/EEEffectManager.h"
#include "ee/EEEnvironmentManager.h"
#include "ee/EEPChecksum.h"
#include "ee/EEPPlayerHelper.h"
#include "ee/EEPWorldHelper.h"
#include "ee/EEPMultiplayerHelper.h"
#include "ee/EEPCalamityHelper.h"
#include "ee/EEPersistentTemplates.h"
#include "lle/GEModelManager.h"
#include "lle/SESoundManager.h"
#include "ee/EEMusicManager.h"
#include "ee/EEGameSound.h"
#include "ee/EEGraphics.h"
#include "ee/EEComputerPlayer.h"
#include "ee/EECPCombatManager.h"
#include <algorithm>
#include "lle/UEncryption.h"
#include "ee/EEStringIDs.h"
#include "lle/FSArchive.h"
#include "lle/FSPath.h"
#include "lle/NEProtocol.h"
#include "lle/NEMessage.h"
#include "ee/EEMessage.h"
#include "GEWindow.h"
#include "lle/GEFont.h"
#include "lle/UIFontTable.h"
#include "ee/EERenderObject.h"
#include "ee/EERenderLists.h"
#include "ee/EEROTerrain.h"
#include "ee/EEROGroundShadows.h"
#include "ee/EEROUnits.h"
#include "ee/EEROWater.h"
#include "ee/EEROEffects.h"
#include "ee/EESaveGameFiles.h"
#include "lle/PIMModule.h"
#include "lle/Input System.h"
#include "ee/EEUserInterface.h"
#include "lle/GERhombus.h"
#include "ee/EEMouse.h"
#include "ee/RTSMousePointer.h"
#include "ee/EEDataPreLoading.h"
#include "ee/EEPhysics.h"
#include "lle/UIControl.h"
#include "lle/UIForm.h"
#include "lle/UIManager.h"
#include "lle/UIAnchor.h"
#include "ee/EEUIManager.h"
#include <list>
#include "lle/GEPhysicalModel.h"
#include "lle/NESynchronousCommunications.h"
#include "ee/EECommunications.h"
#include <typeinfo>
#include "ee/EEUnit.h"
#include "lle/GE3DLine.h"
#include "lle/GELine.h"
#include "lle/GEBitmap.h"
#include "ee/EEUIFMGStatusBox.h"
#include "ee/EEUIMiniMap.h"
#include "ee/EEEffect.h"
#include "ee/EEE2DParticle.h"
#include "ee/EEE3DParticle.h"
#include "lle/TSReadWriteLock.h"
#include "lle/GEMovie.h"
#include "ee/EEModEvents.h"
#include "lle/ISEntity.h"
#include "ee/EEDisplayDevices.h"
#include "ee/EECPILocation.h"
#include "ee/EECPAttackSubGroup.h"
#include "ee/EEMiniMap.h"
#include "ee/EEWonNet.h"
#include "ee/EEUnitPicker.h"
#include "ee/EECameraControl.h"
#include "ee/EEButtonObject.h"
#include "lle/Graphics Engine.h"
#ifdef _WIN32
#include <objbase.h>
#endif
#include "gx/GX.h"
#include "lle/SECD.h"
#include "lle/UMFastMath.h"
#include "ee/EEDbObject.h"
#include "ee/EEStartingResources.h"
#include "ee/EEMedia.h"
#include "lle/USingleton.h"
#include "ee/EEUnitBehavior.h"
#include "ee/EESoundObject.h"
#include "ee/EEMusicObject.h"
#include "ee/EEGraphicObject.h"
#include "ee/EEGraphicEffect.h"
#include "ee/EEAnimal.h"
#include "ee/EEColorTable.h"
#include "ee/EEUCUpgradeTable.h"
#include "ee/EECPBehavior.h"
#include "ee/EEGameVariant.h"
#include "ee/EECalamityManager.h"
#include "ee/EERandomMapClass.h"
#include "ee/EEPhysicsModel.h"
#include "ee/EEArtificialIntelligence.h"
#include "ee/EECheatCodes.h"
#include "lle/User Interface.h"
#include "ee/EEUnitAction.h"
#include "ee/EEModData.h"   // DEVIATION (AoC as a mod): EE_DATA, for the variables a native mod reads
void CreatePlaneModels(); // actual cdecl effect-media reset, defined in EEEffect.cpp
void EEInitGamePools();
void EEDeleteDatabase(bool inShutdown); // Original registered callback 0x143d0c.
long EEFn0FCA98(); // 0x4fca98: a post-load check that returns 0
void EEReleaseInstanceMutex(bool inShutdown); // a shutdown routine; the argument is unused
bool EEInitializeDisplay();
void EEInitializeGraphics();
bool EEInitializeSounds();    // 0x543557; EEInitializePart1 tests its result in AL
void EEInitializeNetwork();
void EEInitializeDatabase(); // 0x5414a3
void EEInitializeGameObjects(); // 0x542363
void EEDeleteSoundManager(bool inShutdown);
extern EE_DATA HINSTANCE gInstance;                 // 0x5319d8 (WinMain's instance, set by 0x540d73)
void EESetThreadFloatingPoint(const char* inThreadName);
extern UString gU530BE0;
extern GEFont* gFontCourier14; // 0x53198c (UIFontTable::FindOrCreateFont)
extern GEFont* gFontTahoma8; // 0x531990 (UIFontTable::FindOrCreateFont)
extern GEFont* gU531994; // 0x531994 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontTahoma18; // 0x5319a8 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontTahoma20; // 0x5319ac (UIFontTable::FindOrCreateFont)
extern GEFont* gFontTahoma24; // 0x5319b0 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontTahoma36; // 0x5319b4 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontTahoma48; // 0x5319b8 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontTahoma72; // 0x5319bc (UIFontTable::FindOrCreateFont)
extern GEFont* gFontArial36; // 0x53194c (UIFontTable::FindOrCreateFont)
extern GEFont* gFontArial48; // 0x531950 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontArial72; // 0x531954 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontArialBold8; // 0x531958 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontArialBold9; // 0x53195c (UIFontTable::FindOrCreateFont)
extern GEFont* gFontArialBold10; // 0x531960 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontArialBold12; // 0x531964 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontArialBold14; // 0x531968 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontArialBold16; // 0x53196c (UIFontTable::FindOrCreateFont)
extern GEFont* gFontCourier8; // 0x531980 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontCourier10; // 0x531984 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontCourier12; // 0x531988 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontTimesNewRoman9; // 0x531970 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontTimesNewRoman10; // 0x531974 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontTimesNewRoman12; // 0x531978 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontTimesNewRoman14; // 0x53197c (UIFontTable::FindOrCreateFont)
extern GEFont* gFontArial8; // 0x531928 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontArial9; // 0x53192c (UIFontTable::FindOrCreateFont)
extern EE_DATA GEFont* gU531930; // 0x531930 (UIFontTable::FindOrCreateFont)
extern EE_DATA GEFont* gU531934; // 0x531934 (UIFontTable::FindOrCreateFont)
extern EE_DATA GEFont* gU531938; // 0x531938 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontArial16; // 0x53193c (UIFontTable::FindOrCreateFont)
extern GEFont* gFontArial20; // 0x531944 (UIFontTable::FindOrCreateFont)
extern GEFont* gFontArial24; // 0x531948 (UIFontTable::FindOrCreateFont)
extern unsigned long sOriginalVideoMode; // 0x52a1a8: the video mode index found at start-up, restored at shutdown
void DeleteEffectBatchBuffers(); // effect-render cleanup, defined in EEEffect.cpp

void EETestFixtureStart();   // EETestFixture.cpp (TEST ONLY)
bool EECreateInstanceMutex();
bool EEInitializePart1();
void EEChangeGameScreen(unsigned long inWidth, unsigned long inHeight, bool inFullScreen);
void EEInitializePart2();
void EEClearGame();
void EEPlayIntroMovies(bool inSkipMovies);
bool EEParseCommandLineFirstPass(const char* inCommandLine, bool& outShowMovies); // 0x52d9e5
bool EEParseCommandLine(const char* inCommandLine); // 0x52d703 (after start-up)
extern FSPath* gCivilizationDataPath; // 0x53190c (provisional name)

// the loading splash screen ("Loading Game Window", thread "StartScreenMainThread"; the class has no virtuals: no
// RTTI; provisional names, mEndThreadEvent from the ctor's assert)
class EEStartScreen {
public:
    EEStartScreen(HINSTANCE inInstance);
    ~EEStartScreen();
    void Start();
    void Stop();
#ifdef _WIN32
    static LRESULT CALLBACK WindowProc(HWND inWindow, UINT inMessage, WPARAM inWParam, LPARAM inLParam);
#endif
    static unsigned long ThreadMain(void* inParameter);
    HINSTANCE mInstance;                    // +0x00
    TSThread* mThread;                      // +0x04
    TSEvent* mEndThreadEvent;               // +0x08
    bool mQuit;                             // +0x0c
};

// Art of Conquest's civilization powers table
// SYNTHETIC: EXE 0x53eea4   (wrapper)
// SYNTHETIC: EXE 0x53eeae   (ctor)
// SYNTHETIC: EXE 0x53eeb8   (registrar)
// SYNTHETIC: EXE 0x53eec4   (dtor)
// chain at 0x53eece (wrapper)
EECivPowersManager gCivPowersManager;

// FUNCTION: EXE 0x53f991
// Reads the five campaign checksums from string resources 0x32..0x34, 0x37, 0x36; a missing string keeps the value
void EELoadNetworkSettings()
{
    UWideString theString;
    char* theEnd;
    if (gResource->GetString(IDS_0x32, theString) == kErrorOK)
        gAOCRomanChecksum = strtoul(theString, &theEnd, 10);
    if (gResource->GetString(IDS_0x33, theString) == kErrorOK)
        gAOCPacificChecksum = strtoul(theString, &theEnd, 10);
    if (gResource->GetString(IDS_0x34, theString) == kErrorOK)
        gAOCAsianChecksum = strtoul(theString, &theEnd, 10);
    if (gResource->GetString(IDS_0x37, theString) == kErrorOK)
        gEEDemoChecksum = strtoul(theString, &theEnd, 10);
    if (gResource->GetString(IDS_0x36, theString) == kErrorOK)
        gEELearningChecksum = strtoul(theString, &theEnd, 10);
}

// FUNCTION: EXE 0x540d73
// Runs the game: single-instance check, start-up, splash and intro, the user interface loop, then shutdown;
// returns 1 when the original Empire Earth install is missing, else 0
// (the previous instance and show command arguments are unused)
int EERun(HINSTANCE inInstance, char* inCommandLine)
{
    long theResult;
    bool theInitialized;
    EEStartScreen theSplashScreen(inInstance);
    bool theShowMovies;
    FSFileSpec theLogFile;
    if (EECreateInstanceMutex()) {
        // the window system (platform/PlatWindow.h): the window class "Empire Earth Expansion" with the game's icon,
        // its events pumped by the UI thread's TSThread::Receive (this thread: EEUserInterface::Run runs on it)
        PlatWindowSetAppName("Empire Earth Expansion", 0x66);
        if (!PlatWindowSystemStart()) {
            PlatMessageShow("Empire Earth", PlatWindowLastError(), PLAT_MESSAGE_ERROR);
            return 1;
        }
        TSThread::SetEventPump(EEPumpWindowEvent, PlatCurrentThreadId());
        PlatWindowSetSizeWatch(EEUserInterface::WindowSizing);   // DEVIATION: the game follows its window's size
#ifdef _WIN32
        PlatWindowSetNativeMessageHook(EENativeMessageHook);
#endif
#ifdef _WIN32
        HRESULT theHResult = CoInitialize(NULL);

        ESVERIFY_AT(theHResult == S_OK || theHResult == S_FALSE, 3600);
#endif
        UMSetFloatingPointPrecision(kFPPrecision53);
        UMFastMath::BuildSqrtTable();
        if (EEParseCommandLineFirstPass(inCommandLine, theShowMovies)) {
            gInstance = inInstance;
            ESInitialize(inInstance);
            // the game's directory is the data root (the executable's directory, or EE_DATA_ROOT), wherever it was
            // started from: its Data, Users and config.ini are found relative to it (the original used the current
            // directory)
            PlatPathEnterDataRoot();
            FSInitialize("");
            theLogFile.SetVolume(gStartupVolume);
            theLogFile.SetDirectory(gStartupDirectory);
            ESBeginRecording(theLogFile);
            gResource = new UResourceFile(inInstance);   // the language resources are linked into the exe

            ESVERIFY_AT(gResource, 3632);
            EEInitializeDefaultSettings();
            theResult = gGamePreferences.Load();

            ESVERIFY_AT(theResult == keseOK, 3637);
            gGameWindowWidth = gGamePreferences.mSettings.mGameWindowWidth;   // DEVIATION: starts as the chosen resolution
            gGameWindowHeight = gGamePreferences.mSettings.mGameWindowHeight;
            EELoadNetworkSettings();
            EEShowSinglePlayerScreen();
            // the original tests the constant 1 here (push 1; pop eax; test eax,eax; je, no-/Og)
            if (1) {
                theSplashScreen.Start();
                theInitialized = EEInitializePart1();
                theSplashScreen.Stop();
                if (theInitialized) {
                    // DEVIATION: none either with config.ini's "Skip Intro Movies" (EEGamePreferences.h)
                    EEPlayIntroMovies(theShowMovies == false || gGamePreferences.mSettings.mSkipIntroMovies != 0);
                    EEInitializePart2();
                    EETestFixtureStart();   // TEST ONLY: nothing unless EE_TEST_UI is set (EETestFixture.cpp)
                    if (EEParseCommandLine(inCommandLine)) {
                        theResult = gUserInterface->Run((void*)&(const UString&)inCommandLine);
                        theInitialized = theResult == kErrorOK;
                        EEClearGame();
                        UShutdown(theInitialized, false);
                        gDataPath->Dereference();
                        gCivilizationDataPath->Dereference();
                    }
                } else {
                    UShutdown(theInitialized, false);
                    gDataPath->Dereference();
                    gCivilizationDataPath->Dereference();
                }
            }
        }
#ifdef _WIN32
        CoUninitialize();
#endif
        PlatWindowSystemStop();
    }
    return 0;
}

// FUNCTION: EXE 0x5412a0
// Starts the engine (input, threads, timers), opens the display and initializes graphics, sound, network, the
// database, game objects and the user interface; returns false (after a message box) when sound fails
bool EEInitializePart1()
{
    long theResult = URegisterShutdown(EEReleaseInstanceMutex);

    ESVERIFY_AT(theResult == keseOK, 796);
    theResult = PIMInitialize();

    ESVERIFY_AT(theResult == keseOK, 800);
    EESetThreadFloatingPoint("EEInitializePart1:PIMInitialize");
    theResult = TSInitialize();

    ESVERIFY_AT(theResult == keseOK, 805);
    EESetThreadFloatingPoint("EEInitializePart1:TSInitialize");
    theResult = TMInitialize();

    ESVERIFY_AT(theResult == keseOK, 810);
    EESetThreadFloatingPoint("EEInitializePart1:TMInitialize");
    bool theInitialized = EEInitializeDisplay();
    if (theInitialized) {
        EEInitializeGraphics();
        EESetThreadFloatingPoint("EEInitializePart1:EEInitializeGraphics");
        theResult = ISInitialize(gInstance, gGameWindow, gResource, 100, 250);

        ESVERIFY_AT(theResult == keseOK, 823);
        EESetThreadFloatingPoint("EEInitializePart1:ISInitialize");
        if (EEInitializeSounds() == false) {
            PlatWindowShow(gGameWindow->GetOSRepresentation(), 0);
            UWideString theMessage;
            UWideString theTitle;
            gResource->GetString(IDS_EMPIRE_EARTH_ART_OF_CONQUEST_REQUIRES_SOUND, theMessage);
            gResource->GetString(IDS_ERROR_CANT_RUN_16EA, theTitle);
            PlatMessageShow(theTitle, theMessage, PLAT_MESSAGE_ERROR | PLAT_MESSAGE_SYSTEM_MODAL | PLAT_MESSAGE_FOREGROUND);
            return false;
        }
        EESetThreadFloatingPoint("EEInitializePart1:InitializeSounds");
        EEInitializeNetwork();
        EESetThreadFloatingPoint("EEInitializePart1:EEInitializeNetwork");
        EEInitializeDatabase();
        EESetThreadFloatingPoint("EEInitializePart1:EEInitializeDatabase");
        EEInitializeGameObjects();
        EESetThreadFloatingPoint("EEInitializePart1:EEInitializeGameObjects");
        gUserInterface = new EEUserInterface;

        if (gUserInterface == NULL) ESVerify(__FILE__, 853, "gUserInterfaceThread != NULL");
    }
    return theInitialized;
}

// FUNCTION: EXE 0x5414a3
// Loads every database table in start-up order, creates the user folders (campaigns, saved games, scenarios,
// users), loads the ambient sounds, sizes the game pools and registers the database shutdown
void EEInitializeDatabase()
{
    FSFileSpec theDirectory;
    UString thePath;
    UWideString theUserDirectory;
    FSFileSpec* theDbFile;
    long theResult;
    theResult = EEDbFindFile(gDataPath, kDbStartingResourcesFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 909, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 910, "theDbFile != NULL");
    theResult = EEStartingResources::Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 912, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbUnitBehaviorFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 917, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 918, "theDbFile != NULL");
    theResult = EEUnitBehavior::Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 920, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbSoundsFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 925, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 926, "theDbFile != NULL");
    theResult = EESoundObject::LoadTable(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 928, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbGraphicsFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 933, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 934, "theDbFile != NULL");
    theResult = EEGraphicObject::LoadTable(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 936, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbGfxEffectsFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 941, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 942, "theDbFile != NULL");
    theResult = EEGraphicEffect::LoadTable(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 944, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbMusicFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 949, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 950, "theDbFile != NULL");
    theResult = EEMusicObject::LoadTable(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 952, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbWorldFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 962, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 963, "theDbFile != NULL");
    theResult = gWorldTable.Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 965, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbFamilyFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 970, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 971, "theDbFile != NULL");
    theResult = EETerrainTypeTable::LoadDamageTables(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 973, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbButtonsFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 978, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 979, "theDbFile != NULL");
    theResult = EEButtonObject::Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 981, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbTechTreeFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 986, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 987, "theDbFile != NULL");
    theResult = gTechTree.Load(*theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 989, "theResult == keseOK");
    delete theDbFile;
    FSFileSpec* theEvents;
    FSFileSpec* theEffects;
    theResult = EEDbFindFile(gDataPath, kDbEventsFile, theEvents);
    if (theResult != kErrorOK) ESVerify(__FILE__, 0x3e2, "theResult == keseOK");
    if (theEvents == NULL) ESVerify(__FILE__, 0x3e3, "theDbEventsFile");
    theResult = EEDbFindFile(gDataPath, kDbEffectsFile, theEffects);
    if (theResult != kErrorOK) ESVerify(__FILE__, 0x3e5, "theResult == keseOK");
    if (theEffects == NULL) ESVerify(__FILE__, 0x3e6, "theDbEffectsFile");
    theResult = EEEvent::LoadEvents(*theEvents, *theEffects);
    if (theResult != kErrorOK) ESVerify(__FILE__, 0x3e8, "theResult == keseOK");
    delete theEvents;
    delete theEffects;
    theResult = EEDbFindFile(gDataPath, kDbAnimalsFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1006, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1007, "theDbFile != NULL");
    theResult = EEAnimal::Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1009, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbColorTableFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1014, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1015, "theDbFile != NULL");
    theResult = EEColorTable::Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1017, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbAIUnitTargetingFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1022, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1023, "theDbFile != NULL");
    theResult = EEAIUnitTargetingTable::Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1025, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbTerrainFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1030, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1031, "theDbFile != NULL");
    theResult = EETerrainTable::Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1033, "theResult == keseOK");
    delete theDbFile;
    theResult = EETerrainColorTable::Load();
    if (theResult != kErrorOK) ESVerify(__FILE__, 0x40e, "theResult == keseOK");
    theResult = EEDbFindFile(gDataPath, kDbTerrainTypeFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1042, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1043, "theDbFile != NULL");
    theResult = EETerrainTypeTable::Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1045, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbCliffTerrainFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1050, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1051, "theDbFile != NULL");
    theResult = EECliffTerrainTable::Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1053, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbCivPowersFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1058, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1059, "theDbFile != NULL");
    theResult = gCivPowersManager.Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1061, "theResult == keseOK");
    delete theDbFile;
    // DEVIATION (AoC as a mod): the running mods' own tables (ee/EEModTables.h), before the civilizations
    EEDbLoadModTables(gDataPath);
    theResult = EEDbFindFile(gDataPath, kDbCivilizationFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1066, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1067, "theDbFile != NULL");
    theResult = gCivilizationManager.Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1069, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbRandomMapFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1074, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1075, "theDbFile != NULL");
    theResult = EERandomMapTable::Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1077, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbWeaponToHitFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1082, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1083, "theDbFile != NULL");
    theResult = EEToHitTable::Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1085, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbCalamityFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1090, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1091, "theDbFile != NULL");
    theResult = EECalamityManager::GetInstance()->LoadCalamityClasses(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1093, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbUnitSetFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1098, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1099, "theDbFile != NULL");
    theResult = gUnitSetManager.Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1101, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbAreaEffectFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1106, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1107, "theDbFile != NULL");
    theResult = gAEManager.Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1109, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbUpgradeFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1114, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1115, "theDbFile != NULL");
    theResult = EEUCUpgradeTable::Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1117, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbCPBehaviorFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1122, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1123, "theDbFile != NULL");
    theResult = EECPBehavior::Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1125, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbGameVariantFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1130, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1131, "theDbFile != NULL");
    theResult = EEGameVariant::Load(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1133, "theResult == keseOK");
    delete theDbFile;
    theResult = EEDbFindFile(gDataPath, kDbPremadeCivsFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1138, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 1139, "theDbFile != NULL");
    theResult = gCivilizationManager.LoadPremadeCivilizations(theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 1141, "theResult == keseOK");
    delete theDbFile;
    theResult = UIInitialize();
    if (theResult != kErrorOK) ESVerify(__FILE__, 0x47a, "theResult == keseOK");
    theDirectory.SetVolume(gStartupVolume);
    theDirectory.SetDirectory(gStartupDirectory + "data\\" + "Campaigns\\");
    if (!theDirectory.IsDirectory()) theDirectory.CreateDirectory();
    theDirectory.SetVolume(gStartupVolume);
    theDirectory.SetDirectory(gStartupDirectory + "data\\" + "Saved Games\\");
    if (!theDirectory.IsDirectory()) theDirectory.CreateDirectory();
    theDirectory.SetDirectory(gStartupDirectory + "data\\" + "Scenarios\\");
    if (!theDirectory.IsDirectory()) theDirectory.CreateDirectory();
    theDirectory.SetDirectory(gStartupDirectory + "Users\\");
    if (!theDirectory.IsDirectory()) theDirectory.CreateDirectory();
    thePath = gStartupDirectory + "Users\\default\\";
    theDirectory.SetDirectory(thePath);
    if (!theDirectory.IsDirectory()) theDirectory.CreateDirectory();
    theResult = gResource->GetString(IDS_CIVILIZATIONS, theUserDirectory);
    if (theResult != kErrorOK) ESVerify(__FILE__, 0x4a8, "theResult == keseOK");
    thePath = thePath + (const char*)theUserDirectory + "\\";
    theDirectory.SetDirectory(thePath);
    if (!theDirectory.IsDirectory()) theDirectory.CreateDirectory();
    theResult = EEDbFindFile(gDataPath, kDbAmbientSoundsFile, theDbFile);
    if (theResult != kErrorOK) ESVerify(__FILE__, 0x4b3, "theResult == keseOK");
    if (theDbFile == NULL) ESVerify(__FILE__, 0x4b4, "theDbFile != NULL");
    gAmbientSoundManager.Load(*theDbFile);
    delete theDbFile;
    if (EESoundObject::Get(kSoundHotKeyAlarm) != NULL)
        EESoundObject::Get(kSoundHotKeyAlarm)->LoadMedia();
    EEGraphicEffect::SortMediaByKind();
    theResult = EEFn0FCA98();
    if (theResult != kErrorOK) ESVerify(__FILE__, 0x4c1, "theResult == keseOK");
    CreatePlaneModels();
    EEInitGamePools();
    theResult = URegisterShutdown(EEDeleteDatabase);
    if (theResult != kErrorOK) ESVerify(__FILE__, 0x4cb, "theResult == keseOK");
}

// FUNCTION: EXE 0x543557
// Starts the sound engine and music conductor from the preferences and creates the sound manager; returns false
// if the sound engine fails, else true
bool EEInitializeSounds()
{
    FSFileSpec theStartupDirectory;
    FSFileSpec theUnusedFile;
    UWideString theMusicDirectory(260);
    theStartupDirectory.SetDirectory(gStartupDirectory);
    if (SEInitialize(theStartupDirectory, gGameWindow, false) != kErrorOK)
        return false;
    long theResult = SEMixer::GetMixer(0, gConductor);
    if (theResult != kErrorOK) ESVerify(__FILE__, 0x770, "theResult == keseOK");
    theResult = SEMixer::UseMixer(gConductor);
    if (theResult != kErrorOK) ESVerify(__FILE__, 0x772, "theResult == keseOK");
    theResult = gConductor->GetConductor().SetChannelGroupCount(8);
    if (theResult != kErrorOK) ESVerify(__FILE__, 0x775, "theResult == keseOK");
    if (gGamePreferences.mSettings.mMusicEnabled) {
        theResult = gConductor->GetConductor().SetConductorState(1);
        if (theResult != kErrorOK && theResult != 2)
            ESVerify(__FILE__, 0x77a, "theResult == keseOK || theResult == keseAlready");
    } else {
        theResult = gConductor->GetConductor().SetConductorState(0);
        if (theResult != kErrorOK) ESVerify(__FILE__, 0x77f, "theResult == keseOK");
    }
    if (gGamePreferences.mSettings.mReverbEnabled) gConductor->GetConductor().SetReverb(1); else gConductor->GetConductor().SetReverb(0);
    gConductor->GetConductor().SetVolume(gGamePreferences.mSettings.mMusicVolume);
    gConductor->GetConductor().SetIntensity(0, false);
    // the music is the game's own Data\Music (the original read the original Empire Earth's)
    sprintf(theMusicDirectory, "%s%s%s", (const char*)gStartupVolume, (const char*)gStartupDirectory, "Data\\Music\\");
    theResult = gConductor->GetConductor().SetMusicFolder(theMusicDirectory);
    if (theResult != kErrorOK) ESVerify(__FILE__, 0x7a4, "theResult == keseOK");
    gSoundManager = new SESoundManager(gDataPath, gConductor, 50, 0);
    if (gSoundManager == NULL) ESVerify(__FILE__, 0x7a8, "gSoundManager");
    float theChannels = (float)gSoundManager->GetMaxChannels() * gGamePreferences.mSettings.GetMaxNumberOfSounds();
    unsigned long theMaximum = UMFloatToLong(theChannels);
    gSoundManager->SetMaxChannels(theMaximum < 8 ? 8 : theMaximum);
    gSoundManager->SetMasterVolume(gGamePreferences.mSettings.mSoundVolume);
    gSoundManager->SetCategoryPriority(0x31, 0);
    gSoundManager->SetCategoryPercentage(0x31, 1.0f);
    SECD::SetNotificationRecipient(gGameWindow);
    gSoundManager->SetLatency(200);
    theResult = URegisterShutdown(EEDeleteSoundManager);
    if (theResult != kErrorOK) ESVerify(__FILE__, 0x7c4, "theResult == keseOK");
    return true;    // the success path returned no value (the caller tested whatever AL held)
}

// FUNCTION: EXE 0x5439b5
// Plays the Sierra, Mad Doc and Empire Earth intro movies unless skipped (Escape, Space or a click skips one),
// then switches to 1024x768
void EEPlayIntroMovies(bool inSkipMovies)
{
    std::vector<UString> theMovies;
    // DEVIATION (movies are MPEG-1): the black between and after the movies covers the whole back buffer (the
    // original's 640x480 was its whole screen; ours is the chosen resolution, so it left the rest of the last frame)
    GESurface* theBackBuffer = gRasterizer->GetSecondarySurface(gGamePreferences.mSettings.GetScreenID());
    GERectangle theRectangle(0.0f, 0.0f, (float)(long)theBackBuffer->GetWidth(), (float)(long)theBackBuffer->GetHeight());
    long thePriority = TSScheduler::GetCurrentThread()->GetPriority();
    TSScheduler::GetCurrentThread()->SetPriority(PLAT_PRIORITY_NORMAL);
    PlatWindowRaise(gGameWindow->GetOSRepresentation());
    gRasterizer->SetWaitForVSync(true, gGamePreferences.mSettings.GetScreenID());
    gISMouse->Resume();
    gISKeyboard->Resume();
    // DEVIATION (movies are MPEG-1): the converted movies the data holds, X.mpg for the original's X.bik (DX7Movie)
    theMovies.push_back("Movies\\Sierra.mpg");
    theMovies.push_back("Movies\\MadDocSoftware.mpg");
    theMovies.push_back("Movies\\Empire Earth.mpg");
    for (std::vector<UString>::iterator it = theMovies.begin(); it != theMovies.end() && inSkipMovies == false; it++) {
        FSFileSpec* theFile;
        if (gDataPath->FindFile(*it, theFile) != kErrorOK)
            continue;
        // DEVIATION (movies are MPEG-1): the whole screen, the movie fitted into it with its shape kept (DX7Movie);
        // the original's 640x480 rectangle was its whole screen
        GEMovie* theMovie = gRasterizer->CreateMovie(*theFile, gGamePreferences.mSettings.GetScreenID());
        if (theMovie != NULL) {
            long theResult;
            do {
                unsigned long theMessage;
                void* theParameter1;
                void* theParameter2;
                gUserInterface->mThread->Receive(theMessage, theParameter1, theParameter2);
                theResult = theMovie->RenderFrame();
                if (theResult == kErrorOK)
                    theResult = gRasterizer->ShowScene(gGamePreferences.mSettings.GetScreenID());
                if (theResult != kErrorOK && theResult != 7)
                    gRasterizer->GetScreen(gGamePreferences.mSettings.GetScreenID())->RestoreAllSurfaces();
                gISMouse->Refresh();
                gISKeyboard->Refresh();
                ISEntity* theEntity;
                gISKeyboard->GetEntity(kKeyEscape, theEntity);
                if (theEntity->JustPressed())
                    theResult = 7;
                gISKeyboard->GetEntity(kKeySpace, theEntity);
                if (theEntity->JustPressed())
                    theResult = 7;
                gISMouse->GetEntity(kMouseLeftButton, theEntity);
                if (theEntity->JustPressed())
                    theResult = 7;
                if (EEModPollInterfaceInput(true))
                    theResult = 7;
                PlatSleep(1);
            } while (theResult != 7);
            gRasterizer->Clear(GEColor(0.0f, 0.0f, 0.0f), theRectangle, gGamePreferences.mSettings.GetScreenID());

            gRasterizer->ShowScene(gGamePreferences.mSettings.GetScreenID());
            theMovie->Stop();
            theMovie->Dereference();
        }
        delete theFile;
    }
    gRasterizer->Clear(GEColor(0.0f, 0.0f, 0.0f), theRectangle, gGamePreferences.mSettings.GetScreenID());

    gRasterizer->ShowScene(gGamePreferences.mSettings.GetScreenID());
    EEChangeGameScreen(gGameWindowWidth, gGameWindowHeight, false);   // DEVIATION: the chosen resolution (was 1024x768)
    gISMouse->Suspend();
    gISKeyboard->Suspend();
    gRasterizer->SetWaitForVSync(gGamePreferences.mSettings.mWaitForVSync, gGamePreferences.mSettings.GetScreenID());
    TSScheduler::GetCurrentThread()->SetPriority(thePriority);
}
