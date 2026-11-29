-- NeoEE: which of its content runs.
--
-- The mod's own Data and Config folders hold what NeoEE has for both games. NeoEE's install for The Art of Conquest
-- has other table changes, its own lobby version and title picture, and lacks some of the map scripts and menu
-- pictures of its Empire Earth install: those two sets are the folders AoC and Classic.

if ee.mods.active("unearthed.aoc") then
    ee.mod.use("AoC")
    ee.include("AoC/tables.lua")
else
    ee.mod.use("Classic")
    ee.include("Classic/tables.lua")
end

-- this player's key for NeoEE's lobby, asked for when a sign-in finds none stored
ee.include("key.lua")
