// Art of Conquest's functions of Low-Level Engine/Error System/Error System.cpp (tools/game_switch.py): the debugger
// break before an abort
#include <windows.h>
#include "platform/PlatMessage.h"
#include <stdio.h>
#include <stdarg.h>

#include "lle/LowLevelEngineCore.h"
#include "lle/UWideString.h"
#include "lle/UString.h"
#include "lle/FSFile.h"
#include "lle/FSBasicFile.h"
#include "lle/FSFileSpec.h"
#include "lle/TSScheduler.h"

// FUNCTION: LLE 0x10001a8f
// Breaks into the debugger, then aborts the process (retail build)
// int3; jmp [__imp__abort] (provisional name)
void ESShowVerification(const char* inText)
{
    __debugbreak();
    abort();
}
