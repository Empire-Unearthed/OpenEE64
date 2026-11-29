// Lua 5.4.7 for the mods' scripts (new unit, not in the original game).
// UNIT-FLAGS: -EHsc
// src/ThirdParty/lua, its sources unchanged, built here as one C++ unit. As C++ a Lua error is a C++ exception (ldo.c's LUAI_THROW), so it unwinds the game's own
// frames properly where C's longjmp would skip their destructors.
//
// Every game of a multiplayer match has to run a script the same way, so what Lua would take from the machine is
// fixed here:
//   - the string hash seed (lstate.c luai_makeseed: the clock and heap addresses otherwise), so tables with the same
//     history are walked in the same order everywhere;
//   - table.sort's pivot (ltablib.c l_randomizePivot: clock() and time() otherwise);
//   - the text of a pointer (luaconf.h lua_pointer2str: tostring of a table or function): no address;
//   - the decimal point (luaconf.h lua_getlocaledecpoint): '.', whatever the locale.
// Lua's libraries that reach the machine are not built at all: io, os, package (loadlib) and debug. Which of the rest
// a script gets is EEModScript.cpp's.
//
// The other units include the headers as C++ too (lua.h, lauxlib.h, lualib.h; never lua.hpp, which is for a Lua built
// as C).
#if defined(__clang__)
#pragma clang diagnostic ignored "-Weverything"
#endif

#define LUA_CORE
#define LUA_LIB

#define luai_makeseed(L) 0x45456F4Bu
#define l_randomizePivot() 0x9E3779B9u

#include "lprefix.h"

// every standard header Lua's sources use, before any of them: the sources define short macros (llex.c's `next`)
// that a C++ library's headers must not meet
#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "luaconf.h"

#undef lua_pointer2str
#define lua_pointer2str(buff, sz, p) l_sprintf(buff, sz, "%s", "(object)")
#undef lua_getlocaledecpoint
#define lua_getlocaledecpoint() '.'

// the core
#include "lzio.c"
#include "lctype.c"
#include "lopcodes.c"
#include "lmem.c"
#include "lundump.c"
#include "ldump.c"
#include "lstate.c"
#include "lgc.c"
#include "llex.c"
#include "lcode.c"
#include "lparser.c"
#include "ldebug.c"
#include "lfunc.c"
#include "lobject.c"
#include "ltm.c"
#include "lstring.c"
#include "ltable.c"
#include "ldo.c"
#include "lvm.c"
#include "lapi.c"

// the libraries that stay inside the script
#include "lauxlib.c"
#include "lbaselib.c"
#include "lcorolib.c"
#include "lmathlib.c"
#include "lstrlib.c"
#include "ltablib.c"
#include "lutf8lib.c"
