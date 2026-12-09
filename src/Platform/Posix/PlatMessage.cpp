// Platform layer, POSIX: messages to the user (include/platform/PlatMessage.h): the installed handler (the window
// layer's message box), else stderr.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/file.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <spawn.h>
#include <stdint.h>
#include <sys/wait.h>
#if defined(__APPLE__)
#include <execinfo.h>
#include <crt_externs.h>
#include <mach-o/dyld.h>
#include <uuid/uuid.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#else
#include <dirent.h>
#include <unwind.h>
#endif

#include <algorithm>
#include <atomic>
#include <initializer_list>
#include <string>
#include <vector>

#include "platform/PlatMessage.h"

namespace {
std::atomic<PlatMessageHandler> sHandler(nullptr);
std::atomic<PlatMessageAskHandler> sAskHandler(nullptr);
}

extern "C" uint16_t PlatSystemLanguageId(void)
{
    const char* theLocale = NULL;
    for (const char* theName : {"LC_ALL", "LC_MESSAGES", "LANG"}) {
        theLocale = getenv(theName);
        if (theLocale && *theLocale)
            break;
    }
    if (!theLocale || strlen(theLocale) < 2)
        return 0x409;
    static const struct { const char* mPrefix; uint16_t mId; } kLanguages[] = {
        {"zh_TW", 0x404}, {"zh_HK", 0xc04}, {"zh", 0x804}, {"de", 0x407}, {"en_GB", 0x809}, {"en", 0x409},
        {"es", 0xc0a}, {"fr", 0x40c}, {"it", 0x410}, {"ja", 0x411}, {"ko", 0x412}, {"nl", 0x413}, {"pl", 0x415},
        {"pt_BR", 0x416}, {"pt", 0x816}, {"ru", 0x419}, {"sv", 0x41d}, {"cs", 0x405}, {"hu", 0x40e}};
    for (const auto& theLanguage : kLanguages)
        if (strncmp(theLocale, theLanguage.mPrefix, strlen(theLanguage.mPrefix)) == 0)
            return theLanguage.mId;
    return 0x409;
}

extern "C" uint32_t PlatSystemVersion(void)
{
    return 0x0a00000au;
}

extern "C" void PlatSystemShutdown(void)
{
}

namespace {
uint32_t Fnv1a(const unsigned char* inBytes, size_t inLength)
{
    uint32_t theHash = 2166136261u;
    for (size_t i = 0; i < inLength; i++) {
        theHash ^= inBytes[i];
        theHash *= 16777619u;
    }
    return theHash;
}
}   // namespace

namespace {
// inText into outText as PlatSystemHardwareSerial gives it -> its length
uint32_t CopySerial(const std::string& inText, char* outText, uint32_t inSize)
{
    uint32_t theLength = (uint32_t)std::min<size_t>(inText.size(), inSize - 1);
    memcpy(outText, inText.data(), theLength);
    outText[theLength] = 0;
    return theLength;
}

#if defined(__APPLE__)
std::string TextOf(CFTypeRef inValue)
{
    std::string theText;
    if (inValue != NULL && CFGetTypeID(inValue) == CFStringGetTypeID()) {
        char theBuffer[256];
        if (CFStringGetCString((CFStringRef)inValue, theBuffer, sizeof(theBuffer), kCFStringEncodingUTF8))
            theText = theBuffer;
    }
    return theText;
}

// The machine's own serial number (About This Mac's)
std::string MacMachineSerial()
{
    std::string theText;
    io_service_t theExpert = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("IOPlatformExpertDevice"));
    if (theExpert != IO_OBJECT_NULL) {
        CFTypeRef theValue = IORegistryEntryCreateCFProperty(theExpert, CFSTR("IOPlatformSerialNumber"), kCFAllocatorDefault, 0);
        theText = TextOf(theValue);
        if (theValue != NULL)
            CFRelease(theValue);
        IOObjectRelease(theExpert);
    }
    return theText;
}

// The first storage device's serial number (its "Device Characteristics")
std::string MacDiskSerial()
{
    std::string theText;
    io_iterator_t theDevices = IO_OBJECT_NULL;
    if (IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching("IOBlockStorageDevice"), &theDevices) != KERN_SUCCESS)
        return theText;
    for (io_service_t theDevice = IOIteratorNext(theDevices); theDevice != IO_OBJECT_NULL; theDevice = IOIteratorNext(theDevices)) {
        if (theText.empty()) {
            CFTypeRef theTraits = IORegistryEntryCreateCFProperty(theDevice, CFSTR("Device Characteristics"), kCFAllocatorDefault, 0);
            if (theTraits != NULL && CFGetTypeID(theTraits) == CFDictionaryGetTypeID())
                theText = TextOf(CFDictionaryGetValue((CFDictionaryRef)theTraits, CFSTR("Serial Number")));
            if (theTraits != NULL)
                CFRelease(theTraits);
        }
        IOObjectRelease(theDevice);
    }
    IOObjectRelease(theDevices);
    return theText;
}
#else
// A small text file's first line -> empty when it cannot be read (a file only an administrator may read)
std::string FirstLine(const std::string& inPath)
{
    std::string theText;
    FILE* theFile = fopen(inPath.c_str(), "rb");
    if (theFile == NULL)
        return theText;
    char theBuffer[256];
    size_t theLength = fread(theBuffer, 1, sizeof(theBuffer), theFile);
    fclose(theFile);
    theText.assign(theBuffer, theLength);
    size_t theEnd = theText.find_first_of("\r\n");
    if (theEnd != std::string::npos)
        theText.resize(theEnd);
    return theText;
}

// The first disk's serial number: the disks of /sys/block in name order (no loop, memory or mapped devices), the
// serial udev read from the device (ID_SERIAL_SHORT of /run/udev/data/b<major>:<minor>), else the device's own
// sysfs serial (NVMe)
std::string LinuxDiskSerial()
{
    std::vector<std::string> theDisks;
    DIR* theDirectory = opendir("/sys/block");
    if (theDirectory == NULL)
        return std::string();
    while (struct dirent* theEntry = readdir(theDirectory)) {
        std::string theName = theEntry->d_name;
        if (theName[0] == '.')
            continue;
        bool theSkip = false;
        for (const char* thePrefix : {"loop", "ram", "zram", "dm-", "md", "sr", "fd", "nbd"})
            theSkip = theSkip || theName.compare(0, strlen(thePrefix), thePrefix) == 0;
        if (!theSkip)
            theDisks.push_back(theName);
    }
    closedir(theDirectory);
    std::sort(theDisks.begin(), theDisks.end());
    for (size_t i = 0; i < theDisks.size(); i++) {
        std::string theNumber = FirstLine("/sys/block/" + theDisks[i] + "/dev");
        if (!theNumber.empty()) {
            FILE* theFile = fopen(("/run/udev/data/b" + theNumber).c_str(), "rb");
            if (theFile != NULL) {
                char theLine[512];
                std::string theSerial;
                while (theSerial.empty() && fgets(theLine, sizeof(theLine), theFile) != NULL) {
                    static const char kKey[] = "E:ID_SERIAL_SHORT=";
                    if (strncmp(theLine, kKey, sizeof(kKey) - 1) == 0) {
                        theSerial = theLine + sizeof(kKey) - 1;
                        size_t theEnd = theSerial.find_first_of("\r\n");
                        if (theEnd != std::string::npos)
                            theSerial.resize(theEnd);
                    }
                }
                fclose(theFile);
                if (!theSerial.empty())
                    return theSerial;
            }
        }
        std::string theOwn = FirstLine("/sys/block/" + theDisks[i] + "/device/serial");
        if (!theOwn.empty())
            return theOwn;
    }
    return std::string();
}
#endif
}   // namespace

extern "C" uint32_t PlatSystemHardwareSerial(int inKind, char* outText, uint32_t inSize)
{
    if (inSize == 0)
        return 0;
    outText[0] = 0;
#if defined(__APPLE__)
    switch (inKind) {
    case PLAT_HARDWARE_DISK:
        return CopySerial(MacDiskSerial(), outText, inSize);
    case PLAT_HARDWARE_BIOS:
        return CopySerial(MacMachineSerial(), outText, inSize);
    }
    return 0;
#else
    switch (inKind) {
    case PLAT_HARDWARE_DISK:
        return CopySerial(LinuxDiskSerial(), outText, inSize);
    case PLAT_HARDWARE_BIOS:
        return CopySerial(FirstLine("/sys/class/dmi/id/product_serial"), outText, inSize);
    case PLAT_HARDWARE_BOARD:
        return CopySerial(FirstLine("/sys/class/dmi/id/board_serial"), outText, inSize);
    }
    return 0;
#endif
}

extern "C" uint32_t PlatSystemMachineId(int* outOk)
{
    if (outOk)
        *outOk = 0;
#if defined(__APPLE__)
    uuid_t theUUID;
    struct timespec theWait = {1, 0};
    if (gethostuuid(theUUID, &theWait) != 0)
        return 0;
    if (outOk)
        *outOk = 1;
    return Fnv1a(theUUID, sizeof(theUUID));
#else
    // systemd's id, else D-Bus's older copy of it
    for (const char* thePath : {"/etc/machine-id", "/var/lib/dbus/machine-id"}) {
        FILE* theFile = fopen(thePath, "rb");
        if (!theFile)
            continue;
        unsigned char theText[128];
        size_t theLength = fread(theText, 1, sizeof(theText), theFile);
        fclose(theFile);
        while (theLength > 0 && (theText[theLength - 1] == '\n' || theText[theLength - 1] == '\r'
                                 || theText[theLength - 1] == ' '))
            theLength--;
        if (theLength == 0)
            continue;
        if (outOk)
            *outOk = 1;
        return Fnv1a(theText, theLength);
    }
    return 0;
#endif
}

extern "C" void PlatMessageShow(const char* inTitle, const char* inText, uint32_t inFlags)
{
    PlatMessageHandler theHandler = sHandler.load();
    if (theHandler) {
        theHandler(inTitle ? inTitle : "", inText ? inText : "", inFlags);
        return;
    }
    fprintf(stderr, "%s%s: %s\n", (inFlags & PLAT_MESSAGE_ERROR) ? "error: " : "", inTitle ? inTitle : "",
            inText ? inText : "");
    fflush(stderr);
}

extern "C" int PlatMessageAsk(const char* inTitle, const char* inText)
{
    PlatMessageAskHandler theHandler = sAskHandler.load();
    if (theHandler)
        return theHandler(inTitle ? inTitle : "", inText ? inText : "");
    fprintf(stderr, "%s: %s\n(nobody to ask: answered No)\n", inTitle ? inTitle : "", inText ? inText : "");
    fflush(stderr);
    return 0;
}

extern "C" void PlatMessageSetAskHandler(PlatMessageAskHandler inHandler)
{
    sAskHandler.store(inHandler);
}

extern "C" void PlatMessageSetHandler(PlatMessageHandler inHandler)
{
    sHandler.store(inHandler);
}

// The stack is walked with the unwinder every POSIX system has (libgcc_s, libunwind, the NDK's), not backtrace():
// bionic has that only from API 33. macOS's unwinder stops short of main in some frames, so macOS walks the frame
// pointers its ABI always keeps, with backtrace(). Nothing here allocates: it runs while the game aborts, perhaps
// inside malloc.
#if defined(__APPLE__)

extern "C" int PlatStackCapture(void** outFrames, int inMax)
{
    if (outFrames == NULL || inMax <= 0)
        return 0;
    void* theAll[129];
    int theWanted = std::min(inMax, 128) + 1;   // (the first frame is PlatStackCapture's own)
    int theCount = backtrace(theAll, theWanted);
    int theKept = 0;
    for (int i = 1; i < theCount; i++)
        outFrames[theKept++] = theAll[i];
    return theKept;
}

#else

namespace {

struct StackWalk {
    void** mFrames;
    int mCount;
    int mMax;
    int mSkip;
};

_Unwind_Reason_Code StackFrame(struct _Unwind_Context* inContext, void* inWalk)
{
    StackWalk* theWalk = static_cast<StackWalk*>(inWalk);
    uintptr_t theAddress = _Unwind_GetIP(inContext);
    if (theAddress == 0)
        return _URC_END_OF_STACK;
    if (theWalk->mSkip > 0)
        theWalk->mSkip--;
    else
        theWalk->mFrames[theWalk->mCount++] = reinterpret_cast<void*>(theAddress);
    return theWalk->mCount < theWalk->mMax ? _URC_NO_REASON : _URC_END_OF_STACK;
}

}   // namespace

extern "C" int PlatStackCapture(void** outFrames, int inMax)
{
    if (outFrames == NULL || inMax <= 0)
        return 0;
    StackWalk theWalk = {outFrames, 0, inMax, 1};   // (the first frame is PlatStackCapture's own)
    _Unwind_Backtrace(StackFrame, &theWalk);
    return theWalk.mCount;
}

#endif

extern "C" void PlatDebugOutput(const char* inText)
{
    fputs(inText ? inText : "", stderr);
}

extern char** environ;

// The started copy finds the id of the process that started it here (PlatSystemStartAgain)
static const char kPreviousProcessVariable[] = "PLAT_PREVIOUS_PROCESS";

// This program's file (its real path, links resolved) -> false when it cannot be told
static bool ProgramPath(std::string& outPath)
{
    char thePath[PATH_MAX + 1];
#if defined(__APPLE__)
    uint32_t theSize = sizeof(thePath);
    if (_NSGetExecutablePath(thePath, &theSize) != 0)
        return false;
#else
    ssize_t theLength = readlink("/proc/self/exe", thePath, sizeof(thePath) - 1);
    if (theLength <= 0)
        return false;
    thePath[theLength] = 0;
#endif
    char theReal[PATH_MAX + 1];
    outPath = realpath(thePath, theReal) ? theReal : thePath;
    return true;
}

// This process's arguments after the program's name
static std::vector<std::string> ProgramArguments()
{
    std::vector<std::string> theArguments;
#if defined(__APPLE__)
    for (int i = 1; i < *_NSGetArgc(); i++)
        theArguments.push_back((*_NSGetArgv())[i]);
#else
    FILE* theFile = fopen("/proc/self/cmdline", "rb");
    if (theFile != NULL) {
        std::string theText;
        char theChunk[4096];
        size_t theRead;
        while ((theRead = fread(theChunk, 1, sizeof(theChunk), theFile)) > 0)
            theText.append(theChunk, theRead);
        fclose(theFile);
        for (size_t theStart = theText.find('\0'); theStart != std::string::npos && theStart + 1 < theText.size();) {
            size_t theEnd = theText.find('\0', theStart + 1);
            theArguments.push_back(theText.substr(theStart + 1, theEnd - theStart - 1));
            theStart = theEnd;
        }
    }
#endif
    return theArguments;
}

extern "C" int PlatSystemStartAgain(void)
{
    std::string theProgram;
    if (!ProgramPath(theProgram))
        return 0;
    std::string theVariable = std::string(kPreviousProcessVariable) + "=" + std::to_string((long)getpid());
    // the command: this program, or on macOS for an app the bundle opened by Launch Services as a new instance, as
    // the Finder opens it (the variable passed through open's --env)
    std::vector<std::string> theCommand = {theProgram};
    bool isOpened = false;
#if defined(__APPLE__)
    size_t theBundle = theProgram.rfind(".app/Contents/MacOS/");
    if (theBundle != std::string::npos) {
        theCommand = {"/usr/bin/open", "-n", "--env", theVariable, theProgram.substr(0, theBundle + 4), "--args"};
        isOpened = true;
    }
#endif
    std::vector<std::string> theArguments = ProgramArguments();
    theCommand.insert(theCommand.end(), theArguments.begin(), theArguments.end());
    // the environment: this one's, and the variable for a program started itself
    std::vector<std::string> theEnvironment;
    for (char** theEntry = environ; *theEntry != NULL; theEntry++)
        theEnvironment.push_back(*theEntry);
    if (!isOpened)
        theEnvironment.push_back(theVariable);
    std::vector<char*> theArgv, theEnvp;
    for (std::string& s : theCommand)
        theArgv.push_back(&s[0]);
    theArgv.push_back(NULL);
    for (std::string& s : theEnvironment)
        theEnvp.push_back(&s[0]);
    theEnvp.push_back(NULL);
    pid_t theChild;
#ifdef __ANDROID__
    (void)theChild;   // an app cannot start a second copy of itself
    return 0;
#else
    if (posix_spawn(&theChild, theArgv[0], NULL, NULL, theArgv.data(), theEnvp.data()) != 0)
        return 0;
#endif
    if (!isOpened)
        return 1;
    // (open returns once Launch Services has started the app: its status says whether it did)
    int theStatus = 0;
    return waitpid(theChild, &theStatus, 0) == theChild && WIFEXITED(theStatus) && WEXITSTATUS(theStatus) == 0;
}

extern "C" void PlatSystemWaitForPrevious(uint32_t inMilliseconds)
{
    const char* theNumber = getenv(kPreviousProcessVariable);
    if (theNumber == NULL || !*theNumber)
        return;
    pid_t thePrevious = (pid_t)strtol(theNumber, NULL, 10);
    unsetenv(kPreviousProcessVariable);
    // (the process is not this one's child: it is asked after until it is gone)
    const uint32_t theStep = 50;
    for (uint32_t theWaited = 0; theWaited < inMilliseconds; theWaited += theStep) {
        if (thePrevious <= 0 || (kill(thePrevious, 0) != 0 && errno != EPERM))
            return;
        usleep(theStep * 1000);
    }
}

extern "C" int PlatSystemSingleInstance(const char* inName)
{
    // an exclusive lock on <tmp>/<name>-<uid>.lock, kept open for the process's lifetime
    const char* theDirectory = getenv("TMPDIR");
    if (!theDirectory || !*theDirectory)
        theDirectory = "/tmp";
    char thePath[1024];
    snprintf(thePath, sizeof(thePath), "%s/%s-%u.lock", theDirectory, inName, static_cast<unsigned>(getuid()));
    int theFile = open(thePath, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (theFile < 0)
        return 1;   // no lock possible: let the game run
    if (flock(theFile, LOCK_EX | LOCK_NB) != 0) {
        close(theFile);
        return 0;
    }
    return 1;
}
