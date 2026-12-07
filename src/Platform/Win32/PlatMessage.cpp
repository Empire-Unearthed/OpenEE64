// Platform layer, Win32: messages to the user (include/platform/PlatMessage.h): MessageBoxA without an owner, the
// flags passed through (they are the MB_* values).
#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <wbemidl.h>
#include <stdio.h>
#include <wchar.h>
#include <stdlib.h>
#include <string.h>

#include "platform/PlatMessage.h"

static_assert(PLAT_MESSAGE_ERROR == MB_ICONERROR && PLAT_MESSAGE_SYSTEM_MODAL == MB_SYSTEMMODAL
                  && PLAT_MESSAGE_FOREGROUND == MB_SETFOREGROUND,
              "the flags are the MB_* values");

extern "C" uint16_t PlatSystemLanguageId(void)
{
    return GetUserDefaultLangID();
}

extern "C" uint32_t PlatSystemVersion(void)
{
    return GetVersion();
}

// WMI's locator (wbemuuid's CLSID_WbemLocator and IID_IWbemLocator)
static const GUID kWbemLocatorClass = {0x4590f811, 0x1d3a, 0x11d0, {0x89, 0x1f, 0x00, 0xaa, 0x00, 0x4b, 0x2e, 0x24}};
static const GUID kWbemLocatorInterface = {0xdc12a687, 0x737f, 0x11cf, {0x88, 0x4d, 0x00, 0xaa, 0x00, 0x4b, 0x2e, 0x24}};

// The first instance's value of a text property of a WMI class -> its length in outText, 0 when there is none
static uint32_t WmiFirstValue(const wchar_t* inProperty, const wchar_t* inClass, char* outText, uint32_t inSize)
{
    uint32_t theLength = 0;
    outText[0] = 0;
    // (the thread may have COM in the other mode already: it is usable as it is then)
    HRESULT theStart = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (FAILED(theStart) && theStart != RPC_E_CHANGED_MODE)
        return 0;
    HRESULT theSecurity = CoInitializeSecurity(NULL, -1, NULL, NULL, RPC_C_AUTHN_LEVEL_DEFAULT, RPC_C_IMP_LEVEL_IMPERSONATE,
                                               NULL, EOAC_NONE, NULL);
    IWbemLocator* theLocator = NULL;
    if ((SUCCEEDED(theSecurity) || theSecurity == RPC_E_TOO_LATE) &&
        SUCCEEDED(CoCreateInstance(kWbemLocatorClass, NULL, CLSCTX_INPROC_SERVER, kWbemLocatorInterface, (void**)&theLocator))) {
        IWbemServices* theServices = NULL;
        BSTR theSpace = SysAllocString(L"ROOT\\CIMV2");
        if (SUCCEEDED(theLocator->ConnectServer(theSpace, NULL, NULL, NULL, 0, NULL, NULL, &theServices))) {
            CoSetProxyBlanket(theServices, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, NULL, RPC_C_AUTHN_LEVEL_CALL,
                              RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE);
            wchar_t theText[160];
            swprintf(theText, 160, L"SELECT %ls FROM %ls", inProperty, inClass);
            BSTR theLanguage = SysAllocString(L"WQL");
            BSTR theQuery = SysAllocString(theText);
            IEnumWbemClassObject* theList = NULL;
            if (SUCCEEDED(theServices->ExecQuery(theLanguage, theQuery, WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
                                                 NULL, &theList))) {
                IWbemClassObject* theObject = NULL;
                ULONG theCount = 0;
                if (theList->Next(10000, 1, &theObject, &theCount) == S_OK && theCount == 1) {
                    VARIANT theValue;
                    VariantInit(&theValue);
                    if (SUCCEEDED(theObject->Get(inProperty, 0, &theValue, NULL, NULL)) && theValue.vt == VT_BSTR &&
                        theValue.bstrVal != NULL) {
                        for (const wchar_t* c = theValue.bstrVal; *c != 0 && theLength + 1 < inSize; c++)
                            outText[theLength++] = (char)(*c & 0xff);
                        outText[theLength] = 0;
                    }
                    VariantClear(&theValue);
                    theObject->Release();
                }
                theList->Release();
            }
            SysFreeString(theQuery);
            SysFreeString(theLanguage);
            theServices->Release();
        }
        SysFreeString(theSpace);
        theLocator->Release();
    }
    if (SUCCEEDED(theStart))
        CoUninitialize();
    return theLength;
}

extern "C" uint32_t PlatSystemHardwareSerial(int inKind, char* outText, uint32_t inSize)
{
    if (inSize == 0)
        return 0;
    switch (inKind) {
    case PLAT_HARDWARE_DISK: {
        uint32_t theLength = WmiFirstValue(L"SerialNumber", L"Win32_PhysicalMedia", outText, inSize);
        return theLength != 0 ? theLength : WmiFirstValue(L"SerialNumber", L"Win32_DiskDrive", outText, inSize);
    }
    case PLAT_HARDWARE_BIOS:
        return WmiFirstValue(L"SerialNumber", L"Win32_BIOS", outText, inSize);
    case PLAT_HARDWARE_BOARD:
        return WmiFirstValue(L"SerialNumber", L"Win32_BaseBoard", outText, inSize);
    }
    outText[0] = 0;
    return 0;
}

extern "C" uint32_t PlatSystemMachineId(int* outOk)
{
    // CDKey::GetMachineId: the volume of the Windows directory, its serial (0 when GetVolumeInformation fails)
    char thePath[MAX_PATH];
    char theDrive[_MAX_DRIVE];
    char theDirectory[_MAX_DIR];
    char theName[_MAX_FNAME];
    char theExtension[_MAX_EXT];
    if (outOk)
        *outOk = 1;
    GetWindowsDirectoryA(thePath, MAX_PATH);
    _splitpath(thePath, theDrive, theDirectory, theName, theExtension);
    char theRoot[_MAX_DRIVE + 1];
    size_t theLength = strlen(theDrive);
    if (theLength != 0) {
        memcpy(theRoot, theDrive, theLength + 1);
        if (theRoot[theLength - 1] != '\\') {
            theRoot[theLength] = '\\';
            theRoot[theLength + 1] = 0;
        }
        DWORD theSerial = 0;
        GetVolumeInformationA(theRoot, NULL, 0, &theSerial, NULL, NULL, NULL, 0);
        return theSerial;
    }
    if (outOk)
        *outOk = 0;
    return 0;
}

extern "C" void PlatSystemShutdown(void)
{
    CoUninitialize();
}

extern "C" void PlatMessageShow(const char* inTitle, const char* inText, uint32_t inFlags)
{
    MessageBoxA(NULL, inText, inTitle, inFlags);
}

extern "C" int PlatMessageAsk(const char* inTitle, const char* inText)
{
    return MessageBoxA(NULL, inText, inTitle, MB_YESNO | MB_ICONQUESTION | MB_SETFOREGROUND | MB_TASKMODAL) == IDYES;
}

extern "C" void PlatMessageSetAskHandler(PlatMessageAskHandler inHandler)
{
    (void)inHandler;
}

extern "C" void PlatMessageSetHandler(PlatMessageHandler inHandler)
{
    (void)inHandler;
}

extern "C" int PlatStackCapture(void** outFrames, int inMax)
{
    if (outFrames == NULL || inMax <= 0)
        return 0;
    return CaptureStackBackTrace(1, (DWORD)inMax, outFrames, NULL);   // (1: PlatStackCapture's own frame left out)
}

extern "C" void PlatDebugOutput(const char* inText)
{
    OutputDebugStringA(inText);
}

extern "C" int PlatSystemSingleInstance(const char* inName)
{
    HANDLE theMutex = CreateMutexA(NULL, FALSE, inName);   // held for the process's lifetime
    return theMutex != NULL && GetLastError() == 0;
}

// The started copy finds the id of the process that started it here (PlatSystemStartAgain)
static const char kPreviousProcessVariable[] = "PLAT_PREVIOUS_PROCESS";

extern "C" int PlatSystemStartAgain(void)
{
    char theModule[MAX_PATH];
    DWORD theLength = GetModuleFileNameA(NULL, theModule, MAX_PATH);
    if (theLength == 0 || theLength >= MAX_PATH)
        return 0;
    // (the new copy inherits the variable; this one's own environment is as it was afterwards)
    char theNumber[32];
    sprintf(theNumber, "%lu", (unsigned long)GetCurrentProcessId());
    SetEnvironmentVariableA(kPreviousProcessVariable, theNumber);
    const char* theCommand = GetCommandLineA();
    char* theLine = _strdup(theCommand);   // (CreateProcess may write into its command line)
    STARTUPINFOA theStartup;
    PROCESS_INFORMATION theProcess;
    memset(&theStartup, 0, sizeof(theStartup));
    theStartup.cb = sizeof(theStartup);
    BOOL theStarted = theLine != NULL &&
                      CreateProcessA(theModule, theLine, NULL, NULL, FALSE, 0, NULL, NULL, &theStartup, &theProcess);
    free(theLine);
    SetEnvironmentVariableA(kPreviousProcessVariable, NULL);
    if (!theStarted)
        return 0;
    CloseHandle(theProcess.hThread);
    CloseHandle(theProcess.hProcess);
    return 1;
}

extern "C" void PlatSystemWaitForPrevious(uint32_t inMilliseconds)
{
    char theNumber[32];
    DWORD theLength = GetEnvironmentVariableA(kPreviousProcessVariable, theNumber, sizeof(theNumber));
    if (theLength == 0 || theLength >= sizeof(theNumber))
        return;
    SetEnvironmentVariableA(kPreviousProcessVariable, NULL);
    HANDLE theProcess = OpenProcess(SYNCHRONIZE, FALSE, strtoul(theNumber, NULL, 10));
    if (theProcess != NULL) {
        WaitForSingleObject(theProcess, inMilliseconds);
        CloseHandle(theProcess);
    }
}
