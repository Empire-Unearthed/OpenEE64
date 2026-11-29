// EEUnitRoles: what kind of unit a unit class is, as named roles (new unit, not in the original game).
//
// A role is a yes / no that a unit class answers by name (EEUnitClass::HasRole). The game's code asks it where the
// original tested a list of unit types that no field of the unit answers. Every role stands in the enum below and,
// with its name, in kUnitRoleNames (Units/EEUnitRoles.cpp).
//
// A unit class gets its roles when it is registered (EEUnitClass::RegisterUnitClass): first by the rule of each
// role (EEUnitRoleRule), which is the test the original code had, written once on the unit's type and category, so
// that the game's own units answer as they did; then as the running mods set them (EEModSetUnitRole), by unit type
// and the role's name: a unit's roles in a mod's data, unit "Granary" { roles = { "food_drop_site", "shore_site" } }
// (Mods/EEModScript.cpp). What the mods set is dropped each time their scripts are run again (EEModClearUnitRoles).
// Roles are class data, made again from the tables at every start: they are never saved and are not in the db files.
//
// tools/unit_roles.py checks with every build that each rule, and each test of the code that asks a role, agrees
// with the original tests over both retail unit tables.
#ifndef EE_UNITROLES_H
#define EE_UNITROLES_H

enum EEUnitRole {
    kUnitRoleFarm,                          // a farm: a field the citizens gather food from (the original: its unit type)
    kUnitRoleAirplane,                      // flies as an airplane: takes off from its base, lands there, circles when it
                                            // waits (the original: its category)
    kUnitRolePriest,                        // a priest: converts by preaching, a unit or a building (the original: its
                                            // category)
    kUnitRolePlayerMissile,                 // a missile the player picks and fires himself (the original: Empire Earth
                                            // has none; Art of Conquest's is its unit type)
    kUnitRoleStoresMissiles,                // a launcher that holds its missiles as cargo: it attacks while it holds
                                            // them and is sent against a target (the original: Empire Earth has none;
                                            // Art of Conquest's is its unit type)
    kUnitRoleUnloadsAnywhere,               // a transport whose cargo unloads at its destination, wherever its player
                                            // sees, with no unload range (the original: Empire Earth has none; Art of
                                            // Conquest's is its unit type)
    kUnitRoleActsAtHealRange,               // aims its shot at its heal range (the original: Empire Earth has none;
                                            // Art of Conquest's is its unit type)
    kUnitRoleShoreSite,                     // the AI builds it at a site on a shore: its builder may stand on the
                                            // shore of another area (the original: its unit type)
    kUnitRoleFoodDropSite,                  // a building its builders drop food at, then tend the next farm (the
                                            // original: its unit type)
    kUnitRoleNotLandFavorite,               // never a computer player's favourite land unit when a scenario names it
                                            // (the original: its category)
    kUnitRoleFliesStraight,                 // a projectile that flies straight at its top speed, without gravity (the
                                            // original: Empire Earth has none; Art of Conquest's is its unit type)
    kUnitRoleNotPushedAside,                // never pushed aside by a unit that wants its place (the original: its
                                            // category)
    kUnitRoleTravelsBetweenPlanets,         // a spaceship that flies between the planets: an air unit to the computer
                                            // player's attack groups, its own sub-group kind in space, no contact with
                                            // other space units (the original: Empire Earth has none; Art of Conquest's
                                            // is its category)
    kUnitRoleSpacedFromOwnKind,             // the computer player keeps its tower sites apart from its own kind, not
                                            // from every tower (the original: Empire Earth has none; Art of
                                            // Conquest's is its unit type)
    kUnitRoleEntersNavyYards,               // boards a navy yard like a transport (the original: Empire Earth has
                                            // none; Art of Conquest's class ctor names its unit type)
    kUnitRoleStartsFullPower,               // made with its power already full (the original: Empire Earth has none;
                                            // Art of Conquest's is its unit type)
    kUnitRoleSinksOnDeath,                  // a building's fall ends when it has sunk into the ground; without the role
                                            // it ends at once (the original: every unit of Empire Earth; Art of Conquest
                                            // names the unit types that do not)
    kUnitRoleRegrows,                       // its forest regrows when it is cut (the original: every unit of Empire
                                            // Earth; Art of Conquest names the unit types that do not, its carbon rocks)
    kUnitRoleTintsTarget,                   // a bomb that makes the target it attacks blink red (the original: Empire
                                            // Earth has none; Art of Conquest's is its unit type)
    kUnitRoleCountsAsAttacker,              // kept in an attack group without an attack value (storms, balloons; the
                                            // original: their unit types)
    kUnitRoleShowsRangeCircle,              // a ring on the ground shows its range while it is selected, once built
                                            // (the original: Empire Earth has none; Art of Conquest's is its unit type)
    kUnitRoleConvertsByAttack,              // a fighter whose attacks may convert its target (the original: Empire
                                            // Earth has none; Art of Conquest names its unit types: IsCrusader)
    kUnitRoleDiesWithoutEffects,            // dies without its death effect and its death sound (the original: Empire
                                            // Earth has none; Art of Conquest's is its unit type)
    kUnitRoleLeavesUnitsInFootprint,        // placed, it leaves the units on its footprint where they stand, as the
                                            // unit set 0x4c does (the original: Empire Earth has none; Art of
                                            // Conquest's is its unit type)
    kUnitRoleSpecialAttackMainGun,          // its special attack is one shot of its last weapon point, aimed within 30
                                            // degrees (the original: Empire Earth has none; Art of Conquest names its
                                            // unit types)
    kUnitRoleOrbitsPlanet,                  // a building of space that belongs to a planet: it is given its planet when
                                            // it is made, as air units are (the original: Empire Earth has none; Art
                                            // of Conquest names its unit types)
    kUnitRoleEnablesSpaceTravel,            // a building whose technology lets the computer player send its groups to
                                            // another planet or into space: without it a computer player says it
                                            // cannot (the original: Empire Earth has none; Art of Conquest's is its
                                            // unit type)
    kUnitRoleHidesIconUntilBuilt,           // its icon effects are not drawn while it is being built (the original:
                                            // Empire Earth has none; Art of Conquest's is its unit type)
    kUnitRoleExploresAnyContinent,          // an explorer that looks for unexplored land on a random continent, as an
                                            // air unit does, not on its own (the original: Empire Earth has none; Art
                                            // of Conquest's is its unit type)
    kUnitRoleChosenInThrees,                // a computer player that picks it for its space units puts it in three
                                            // times (the original: Empire Earth has none; Art of Conquest's is its
                                            // unit type)
    kUnitRoleCount
};

// Every role's name, in the order of EEUnitRole: lower case, words joined by '_' (what a mod names it by)
extern const char* const kUnitRoleNames[kUnitRoleCount];

// A role by its name -> -1 when there is none
long EEUnitRoleFind(const char* inName);
// The original's test of role inRole for a unit of type inUnitType and category inCategory
bool EEUnitRoleRule(long inRole, long inUnitType, long inCategory);
// The roles of a unit of type inUnitType and category inCategory, one bit each (1 << the role): by the rules, then as
// the running mods set them
unsigned long long EEUnitRolesOf(long inUnitType, long inCategory);
// The mods' call: role inName set (inOn) or taken (!inOn) for the unit class of unit type inUnitType, from when its
// class is made -> false when there is no role of that name
bool EEModSetUnitRole(long inUnitType, const char* inName, bool inOn);
// Everything the mods set dropped: the roles are the rules' alone again (before the mods' scripts run, so that a
// script that failed, or a mod no longer running, leaves none behind)
void EEModClearUnitRoles();

#endif
