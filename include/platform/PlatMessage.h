// Platform layer: messages to the user (see platform/Platform.h). A modal message box with one OK button, for
// fatal errors before or outside the game's own interface (Win32: MessageBoxA with no owner window).
#ifndef PLATFORM_PLATMESSAGE_H
#define PLATFORM_PLATMESSAGE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Flags (the Win32 MB_* values they stand for)
#define PLAT_MESSAGE_ERROR 0x10u            // MB_ICONERROR (= MB_ICONHAND)
#define PLAT_MESSAGE_SYSTEM_MODAL 0x1000u   // MB_SYSTEMMODAL: above every window
#define PLAT_MESSAGE_FOREGROUND 0x10000u    // MB_SETFOREGROUND

// Shows inText under inTitle and waits until the user dismisses it.
void PlatMessageShow(const char* inTitle, const char* inText, uint32_t inFlags);
// Asks inText under inTitle with a Yes and a No button and waits -> nonzero for Yes (Win32: MessageBoxA; POSIX: the
// window layer's box, PlatMessageSetAskHandler; without one the question goes to stderr and the answer is No).
int PlatMessageAsk(const char* inTitle, const char* inText);
typedef int (*PlatMessageAskHandler)(const char* inTitle, const char* inText);
void PlatMessageSetAskHandler(PlatMessageAskHandler inHandler);

// Where the messages go (POSIX): a handler installed by the window layer (e.g. SDL_ShowSimpleMessageBox); without
// one, stderr. Win32 always shows MessageBoxA and ignores the handler. NULL restores the default.
typedef void (*PlatMessageHandler)(const char* inTitle, const char* inText, uint32_t inFlags);
void PlatMessageSetHandler(PlatMessageHandler inHandler);

// A line for a developer: the debugger's output (Win32: OutputDebugStringA), stderr elsewhere. inText as given (the
// caller ends lines).
void PlatDebugOutput(const char* inText);

// The calling function's call stack, innermost first (its own frame left out): up to inMax return addresses into
// outFrames -> how many (0 where a platform has no way to walk its stack).
int PlatStackCapture(void** outFrames, int inMax);

// The system, as the engine asks about it (Utilities.cpp):
// - the user's language as a Windows LANGID (Win32: GetUserDefaultLangID; POSIX: from LC_ALL/LC_MESSAGES/LANG, e.g.
//   "ko_KR.UTF-8" -> 0x412, 0x409 when unset or unknown);
// - the system version in GetVersion's packing (low byte major, next byte minor, bit 31 set for the Windows 9x
//   family; POSIX: 0x0a00000a, an NT 10.0 system);
// - the end of the process's use of system services before exit (Win32: CoUninitialize; POSIX: nothing).
uint16_t PlatSystemLanguageId(void);
// One running copy per user: takes the named lock for the process's lifetime -> nonzero when this is the only copy
// (Win32: a named mutex that did not exist; POSIX: an exclusive flock on a file in the temporary directory)
int PlatSystemSingleInstance(const char* inName);
// Starting this program again (a restart): a new copy is started now, with this one's arguments, and told this
// process's id; it waits for this one to end (PlatSystemWaitForPrevious) before it takes the single-copy lock.
// Win32: CreateProcess of this program; macOS, in an app bundle: Launch Services opens the bundle as a new
// instance (open -n); elsewhere this program file is started. -> nonzero when the new copy was started
int PlatSystemStartAgain(void);
// In a copy PlatSystemStartAgain started: waits for the one that started it to end, inMilliseconds at most;
// returns at once in any other start
void PlatSystemWaitForPrevious(uint32_t inMilliseconds);
uint32_t PlatSystemVersion(void);
// A 32-bit number that identifies this machine and stays the same across runs (the WON library keys its CD key
// store with it). Win32: the serial number of the volume holding the Windows directory (CDKey::GetMachineId's
// GetWindowsDirectory + GetVolumeInformation); Linux: FNV-1a of /etc/machine-id; macOS: FNV-1a of gethostuuid().
// *outOk (may be NULL) -> nonzero when the id was found; the result is 0 when it was not.
uint32_t PlatSystemMachineId(int* outOk);
// A serial number of this machine's hardware as the system reports it, as text into outText (inSize bytes,
// zero-terminated; a character outside one byte is cut to its low byte) -> its length, 0 when there is none.
// Win32: the first instance's SerialNumber of the WMI class (Win32_PhysicalMedia, and Win32_DiskDrive when that one
// is empty; Win32_BIOS; Win32_BaseBoard).
// macOS: DISK the first storage device's serial number, BIOS the machine's own serial number (IOPlatformExpertDevice),
// BOARD nothing (a Mac has no board serial apart from its own).
// Linux: DISK the first disk's serial number as udev has it (no rights needed); BIOS and BOARD the DMI serials
// (/sys/class/dmi/id), which the system shows an administrator only: nothing for an ordinary user.
#define PLAT_HARDWARE_DISK 0
#define PLAT_HARDWARE_BIOS 1
#define PLAT_HARDWARE_BOARD 2
uint32_t PlatSystemHardwareSerial(int inKind, char* outText, uint32_t inSize);
void PlatSystemShutdown(void);

#ifdef __cplusplus
}
#endif

#endif
