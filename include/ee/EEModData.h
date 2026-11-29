// EE_DATA: the mark on the declaration of a variable of the game that a native mod reads or writes (new unit, not in
// the original game; ee/EEModNative.h). It is nothing in the game's own units. In a mod's module on Windows
// (EE_MOD_NATIVE) it is __declspec(dllimport): a variable of the program is reached through the module's import
// table, and without the mark the module would reach the import's code thunk in place of the variable. ELF and
// Mach-O bind a module's variables to the program's with no mark. A declaration's EE_DATA carries no comment of its
// own: it changes nothing in the exe, and DEVIATIONS.md's one entry ("Art of Conquest as a mod") covers every one.
#ifndef EE_MODDATA_H
#define EE_MODDATA_H

#if defined(EE_MOD_NATIVE) && defined(_WIN32)
#define EE_DATA __declspec(dllimport)
#else
#define EE_DATA
#endif

#endif
