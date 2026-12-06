// EEModOverride: the marked functions of the game, which a mod's native module may replace with its own (new header,
// not in the original game; the loader is Mods/EEModNative.cpp, the build step tools/override_entry.py).
//
// WHAT CAN BE OVERRIDDEN. Only a function the game's source marks, with the mark on its own line directly above the
// function's definition (below its comment lines):
//
//     // What the function does
//     EE_OVERRIDABLE(simulation)
//     long EEUnitClass::Something(long inArg)
//     {
//
// A free function, a member function, a virtual method (the virtual table holds the marked entry, so a call through
// it is overridden too), a constructor or a destructor; one definition of external linkage (not inline, not static,
// not a template's instance; not of variable arguments). The mark stands in the .cpp the build compiles (a unit of
// its lists): the build looks for marks in the unit's own text only, so a mark in a file the unit includes (a header,
// an .inl, a .cpp included whole) would give the function no slot, and the build stops on one (python -I
// tools/override_entry.py check). A mark in a block an #if leaves out is no mark of that build (the build reads the
// unit's preprocessed text for the marks it keeps). The mark is the only list: nothing else in the game or its tools
// names the functions that may be overridden, and nothing knows a mod. The functions of a build, with their decorated
// names and kinds: python -I tools/override_entry.py names <the build>/exe/lib. Every build's table holds the four
// TEST ONLY probes of Empire Earth/EETestFixture.cpp (EETestFixture.cpp is a unit of every build; nothing calls them
// but its test hook).
//
// THE KINDS. Each mark says what the function is:
//   simulation    a rule of the game (what the tick computes, what is saved);
//   ai            a computer player's decision (it runs in the simulation as the rules do);
//   presentation  what is drawn, played or shown, and the menus: nothing the simulation reads.
// A simulation mod (its mod.ini's Kind) may override functions of every kind; a cosmetic mod only presentation ones:
// a cosmetic mod's module that defines a simulation or ai function is refused, its mod left out with the reason in
// Mods\mods.log. An override of a presentation function must not write anything saved or anything the simulation
// reads (a unit's, a player's or the world's members, the random generators of the game): the game cannot check it,
// and a cosmetic mod that does so goes out of step with the other players, whose games do not run it.
//
// HOW. A module overrides a marked function by DEFINING a function of exactly its name and signature in its own
// source: no registration call, no list. Its build (tools/build.py --native-mod) finds such definitions (the
// decorated names are compared, and the types of the return value and the parameters) and writes the module's table
// of them (EEModOverrides, below). A definition of a name of the game
// that is not marked is the module's own copy, which the game never calls (the module's build warns of it).
//   - A member function or a virtual method: defined as the game's class declares it (the game's header). A member
//     of a class the game declares LLE_API is imported in a module (__declspec(dllimport)), and the compiler refuses
//     a definition of it there: define it in the free function's form shown for a constructor, below, by its
//     decorated name, the object as its first argument.
//   - A constructor: best defined as a function of the constructor's decorated name, its first argument the object
//     (its result the object, as the constructor's, on Windows), so that nothing is constructed twice:
//         extern "C" EEThing* EEThingMade(EEThing* inThis, long inArg) __asm__("??0EEThing@@QEAA@J@Z");
//     a C++ constructor of the module would set the virtual table and construct the members before its body, and
//     again in the game's text it calls.
//   - The game's own text of F stays in the exe as F$base (exported): an override calls it for what the game does,
//     declared by its decorated name with "$base" after it (macOS: with the underscore Mach-O puts before a name):
//         extern "C" long EEThingSomethingBase(EEThing* inThis, long inArg)
//             __asm__(EE_MOD_DECORATED("?Something@EEThing@@QEAAJJ@Z$base", "_ZN7EEThing9SomethingEl$base"));
//     EE_MOD_DECORATED (below) takes the name in both decorations, Microsoft's and Itanium's, and gives the one of the
//     platform the module is built for.
//     A member's own text takes the object as its first argument (on Windows a member that returns a class by value
//     takes the object, then the place of the result: a free function the other way round).
//   - The function UNDERNEATH an override of F is F$next: what F was before this module's override was laid over
//     it, which is the override of a mod earlier in the load order where one has one, else the game's own text. An
//     override that adds to what F does (it runs F, then changes what F gave; or it does a case of its own and
//     leaves the rest to F) calls F$next, so that it works over another mod's override as it does over the game's
//     text; F$base is for an override that wants the game's own text whatever other mods run. F$next is a variable
//     of the module, which its build defines and the game fills in once the module's EEModMain succeeded (NULL until
//     then: an override the module itself calls from its static initialisers or its EEModMain finds F$next NULL):
//     declared as a pointer to a function of F$base's form, by the decorated name with "$next" after it:
//         extern "C" long (*EEThingSomethingNext)(EEThing* inThis, long inArg)
//             __asm__(EE_MOD_DECORATED("?Something@EEThing@@QEAAJJ@Z$next", "_ZN7EEThing9SomethingEl$next"));
//     An override that calls neither replaces F: what the mods before it in the load order made of F does not run.
//   - Inside the module, a call of F or &F is the module's own definition, not the game's slot: the module's direct
//     calls do not see another mod's override of F, and the module's &F is not the game's &F.
//   - Linux and macOS (tools/xbuild.py's native module step): the exe exports F (the jump through the slot), so a
//     module's own references to F could bind to the exe's F and its table would point back at the slot, a call that
//     never ends. On Linux the module is linked -Wl,-Bsymbolic; on macOS its two-level namespace binds a module's
//     references to its own definitions at its link.
// The module's table is checked before its EEModMain runs (the module's static initialisers, and on Windows its
// DllMain, have run at its load). The slots are set as the mods start (EEModLoadNatives), each after its module's
// EEModMain succeeded, in load order.
// SEVERAL MODS, ONE FUNCTION. Overrides of one function lie over one another in load order: the game calls the last
// running mod's, whose F$next is the override of the mod before it, and so on down to the game's own text. Nothing is
// refused for it; Mods\mods.log names the mod each override was laid over. A mod left out (ee/EEModNative.h) or
// whose script fails has its overrides taken out again, and the ones that lay over them are handed what was
// underneath (EEModDropRegistrations). A slot and an F$next are plain variables: they are set and given back only on
// the main thread, as the mods start, and never while a game runs (the graphics thread calls the presentation
// functions through their slots). The module is not tied to a build of the game: its table names the functions,
// and a build that marks them takes it.
// Refused, each leaving the mod out with the reason in Mods\mods.log: a table that counts
// overrides and holds none; a definition the table names that is not a marked function of this build; a function
// the table names twice; an override without its F$next (a module not built as a mod's); a cosmetic mod's function
// that is not presentation.
//
// THE MODS' CHECKSUM. What a mod's module overrides does not count in it: the mod's id and version stand
// for its code (EEModManager::GetModsChecksum). The decorated names differ per platform (Microsoft's on Windows,
// Itanium's elsewhere, where a constructor or destructor is also two or three functions), so counting them kept the
// Windows and macOS builds of one version of a mod from playing together.
//
// WHAT A MARK COSTS. A marked function F is called through its slot: one indirect jump at its entry (a caller in its
// own unit loads the slot and calls through it), and no caller can have F's body inlined into it. With no mod
// running every slot holds the game's own text, so the game computes what it computed; a function without the mark
// compiles exactly as before (python -I tools/override_same.py compares a marked unit's code from the one-step and
// the two-step compile).
#ifndef EE_MODOVERRIDE_H
#define EE_MODOVERRIDE_H

// The mark (above). clang's annotate attribute, which the build step reads from the unit's IR; nothing for another
// compiler. A kind other than the three does not compile. (In the attribute's C++ spelling: glibc's headers make
// __attribute__ nothing where the compiler does not say it is GCC, as under the Microsoft compatibility the POSIX
// builds keep.)
#if defined(__clang__)
#define EE_OVERRIDABLE(inKind) EE_OVERRIDABLE_##inKind
#define EE_OVERRIDABLE_simulation [[clang::annotate("ee.overridable.simulation")]]
#define EE_OVERRIDABLE_ai [[clang::annotate("ee.overridable.ai")]]
#define EE_OVERRIDABLE_presentation [[clang::annotate("ee.overridable.presentation")]]
#else
#define EE_OVERRIDABLE(inKind)
#endif

// A decorated name of the game's in an assembler label (__asm__): inMicrosoft on Windows, inItanium elsewhere (macOS
// with the underscore Mach-O puts before every name), for a module that names a function of the game by its symbol
#if defined(_WIN32)
#define EE_MOD_DECORATED(inMicrosoft, inItanium) inMicrosoft
#elif defined(__APPLE__)
#define EE_MOD_DECORATED(inMicrosoft, inItanium) "_" inItanium
#else
#define EE_MOD_DECORATED(inMicrosoft, inItanium) inItanium
#endif

// The kinds, as the tables hold them
enum EEModOverrideKind {
    kModOverrideSimulation = 0,
    kModOverrideAI = 1,
    kModOverridePresentation = 2
};

// The exe's table of its marked functions (made at the link, tools/override_entry.py table_source): each one's
// decorated name, its kind, its slot (what a call of the function jumps through) and the game's own text of it
extern "C" {
struct EEModOverridable {
    const char* mName;
    long mKind;
    void** mSlot;
    void* mBase;
};
extern const EEModOverridable gEEModOverridables[];
extern const unsigned long gEEModOverridableCount;
}

// A module's table of its overrides (made by its build, tools/override_entry.py module_source; the module exports it
// as EEModOverrides): each marked function's decorated name with the module's definition of it and the module's
// variable for the function underneath (F$next, above), which the game fills in
struct EEModOverride {
    const char* mName;
    void* mFunction;
    void** mNext;
};
struct EEModOverrideTable {
    unsigned long mCount;
    const EEModOverride* mOverrides;
};

// The game's side (Mods/EEModNative.cpp). inModID's overrides taken out of every function they lie in, the
// overrides over them handed what was underneath (EEModDropRegistrations).
#include <string>
void EEModDropOverrides(const std::string& inModID);

#endif
