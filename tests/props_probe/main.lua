-- TEST ONLY: the saved property store's probe (ee/EEModProperties.h, Mods/EEModScript.cpp). This folder copied into
-- Mods\ and turned on: each check is a line "TEST ONLY probe PASS ..." or "... FAIL ..." in Mods\mods.log.
-- Its first run also checks the tech tree's id and prerequisite rules, ee.upgrade_line (Mods/EEModUpgradeLines.cpp) and
-- stats_of / costs_of (EEModTable::CopyStats) in the tables it leaves.
--
-- Two parts:
-- - the checks, at players_created (a new game's, and the one EE_TEST_MOD_EVENT=players_created announces once the
--   scripts have run, outside any game): the rules of the store and of the globals; every value they set is put back
--   to its default before the handler returns. Their last line says how many of the probes failed so far.
-- - the kept values (kept_count of the game, kept_rate and kept_flag of player 1), which stay set so that a save holds
--   them. At players_created: "new game: defaults" (each reads its default), then each is set to a value of that call
--   (the k-th players_created of this process: kept_count 100 + k, kept_rate -(k + 0.25), kept_flag false). At the
--   first player_tick of the process (a new game's and a loaded game's alike: EEModAnnouncePlayerTick is skipped only
--   while a save loads) one line says what they hold: the SET ones of call k, this process's last (a new game), or of
--   a call this process did not run (a loaded game: from the save), or the DEFAULTS, or something UNEXPECTED.
--   A players_created with no player_tick since the one before ran outside a game (EE_TEST_MOD_EVENT's): no world
--   clear runs before a process's first game (EEWorld::Clear runs when a game is left), so the values that call set
--   are put back here, as the game would have for a game of its own. What is kept between calls is in locals of this
--   file (upvalues), not in the store: it is the probe's bookkeeping, not the game's.
-- - the game's flow (ee/EEModEvents.h), one line each the first time it is heard: game_started (a new game's, after
--   its players_created and before its first player_tick), game_loaded (a loaded game's: the kept values are the
--   save's already, before the first player_tick) and game_saving (after a player_tick: a game that runs).

local failures = 0

local function say(passed, text)
    if not passed then
        failures = failures + 1
    end
    ee.log("TEST ONLY probe " .. (passed and "PASS " or "FAIL ") .. text)
end

-- whether f fails (a Lua error), and its message
local function refused(f)
    local ok, why = pcall(f)
    if not ok then
        ee.log("TEST ONLY probe (refused: " .. tostring(why) .. ")")
    end
    return not ok
end

ee.properties.unit { charge = 0, blessed = false }
ee.properties.player { kills = 0 }
ee.properties.game { wave = 1, speed = 1.0 }
-- (the kept values: defaults that are not zero, one of each type)
ee.properties.game { kept_count = 7 }
ee.properties.player { kept_rate = 2.5, kept_flag = true }

-- (the first run)
say(refused(function() ee.properties.game { wave = 2 } end), "a field declared twice is refused")
say(refused(function() ee.properties.game { name = "x" } end), "a default that is no type is refused")
say(refused(function() return ee.properties.game.wave end), "a value is not read while the scripts first run")

-- ---- the tech tree's own rules, and a line of upgrades (ee.upgrade_line), checked in the tables as the first run
-- leaves them (this probe's game has them; nothing in it reads them)

local function isOn(v)
    return v == true or v == 1
end

-- a new tech takes an id of its own; another's is refused; an epoch is no prerequisite
local copy = technology "Probe Copy" { based_on = "AA10 - Stinger Soldier" }
say(copy.id ~= technology "AA10 - Stinger Soldier".id, "a tech made with based_on takes an id of its own ("
    .. tostring(copy.id) .. ")")
say(refused(function() copy.id = technology "AA10 - Stinger Soldier".id end), "an id another tech has is refused")
say(refused(function() copy.prerequisites = { 5 } end), "an epoch in a tech's prerequisites is refused")

-- the refusals, before anything is made
say(refused(function()
    ee.upgrade_line("Inf08 - Musketeer", "Inf08 - Musketeer", { epoch = ee.epochs.renaissance })
end), "upgrade_line: a unit into itself is refused")
say(refused(function()
    ee.upgrade_line("Inf08 - Musketeer", "Inf09 - Grenadier", { epoch = ee.epochs.stone })
end), "upgrade_line: an epoch before the old unit's is refused")
say(refused(function()
    ee.upgrade_line("AA10 - Stinger Soldier", "x13 Missile Trooper", { epoch = ee.epochs.digital })
end), "upgrade_line: no cost and no upgrade into the old unit to take it from is refused")
say(refused(function()
    ee.upgrade_line("AA10 - Stinger Soldier", "x13 Missile Trooper", { epoch = ee.epochs.digital, cost = { gems = 1 } })
end), "upgrade_line: a cost of no resource is refused")

-- Stinger Soldier to Missile Trooper, whose own tech the game hides
local stinger = technology "AA10 - Stinger Soldier"
local up = ee.upgrade_line("AA10 - Stinger Soldier", "x13 Missile Trooper",
    { epoch = ee.epochs.digital, cost = { food = 115, gold = 115 } })
say(up.kind == 7 and up.cost2 == 115 and up.cost5 == 115 and up.cost6 == 0 and up.epoch:name() == "digital"
    and not isOn(up.obsoleted_by_default),
    "upgrade_line: the upgrade is a research of the line's epoch at its cost")
local trooper = technology "x Inf13 - Trooper Missile13"
local needs = trooper.prerequisites
say(not isOn(trooper.obsoleted_by_default) and #needs == 1 and needs[1] == up.id and trooper.hot_key == stinger.hot_key,
    "upgrade_line: the new unit's own tech is shown, needs the upgrade, has the old one's hot key")
say(button("#" .. trooper.button).position == button("#" .. stinger.button).position,
    "upgrade_line: the new unit's tech is in the old one's slot")
say(button("#" .. up.button).position == button("#" .. stinger.button).position + 16,
    "upgrade_line: the upgrade is in the slot above")
local fx = event("#" .. up.researched_event).effects
local kinds = {}
for k = 1, 3 do
    kinds[k] = effect("#" .. fx[k])
end
say(kinds[1].kind == 8 and kinds[1].technology == trooper.id and kinds[2].kind == 9
    and kinds[2].technology == stinger.id and kinds[3].kind == 19
    and kinds[3].unit_class == unit "AA10 - Stinger Soldier".unit_type
    and kinds[3].new_unit_class == unit "x13 Missile Trooper".unit_type,
    "upgrade_line: its event makes the new tech available, the old one obsolete, every old unit a new one")
local barracks = unit "b  Barracks"
local onPanel = 0
for k = 1, barracks.num_attributes do
    if barracks.attributes[k] == up.id or barracks.attributes[k] == trooper.id then
        onPanel = onPanel + 1
    end
end
say(onPanel == 2, "upgrade_line: both on the barracks' panel")
say(string.sub(up.name_id, -8) == "_upgrade", "upgrade_line: the upgrade's name is the string " .. up.name_id)

-- Musketeer's line, the game's (to Grenadier), replaced by a mod's: the later line wins
local gameUpgrade = technology "Grenadier Upgrade"
local into = technology "Musketeer Upgrade"
local line = ee.upgrade_line("Inf08 - Musketeer", "x13 Missile Trooper", { epoch = ee.epochs.imperial })
local lineNeeds = line.prerequisites
say(isOn(gameUpgrade.obsoleted_by_default), "upgrade_line: the game's upgrade out of the old unit is hidden")
say(line.cost2 == into.cost2 and line.cost6 == into.cost6 and line.build_time == into.build_time
    and #lineNeeds == 1 and lineNeeds[1] == into.id,
    "upgrade_line: without a cost, the upgrade into the old unit's cost and time, and it needs it")

-- ---- stats_of / costs_of: a unit takes another's stats, a technology another's costs and time

local me262 = unit "a Strafe Fighter11 ME262"
local p38 = unit "x11 P38"
local p38Look = { p38.graphic, p38.button, p38.scale, p38.unit_type, p38.projectile_type }
unit "x11 P38" { stats_of = "a Strafe Fighter11 ME262" }
say(p38.max_velocity == me262.max_velocity and p38.ammo_type == me262.ammo_type and p38.gun_armor == me262.gun_armor
    and p38.hit_points == me262.hit_points and p38.weapon == me262.weapon and p38.ai_script_name == me262.ai_script_name,
    "stats_of: the unit's stats are the source's")
say(p38.graphic == p38Look[1] and p38.button == p38Look[2] and p38.scale == p38Look[3] and p38.unit_type == p38Look[4]
    and p38.projectile_type == p38Look[5], "stats_of: what it is, how it looks and what it fires stay its own")
local fast = unit "Probe Fast Fighter" { based_on = "x11 P38", stats_of = me262.unit_type, max_velocity = 9.5 }
say(fast.max_velocity == 9.5 and fast.attack == me262.attack and fast.graphic == p38Look[1],
    "stats_of: with based_on, one unit's look and another's stats (by its class number); the block's field wins")
say(refused(function() unit "x11 P38" { stats_of = "No Such Unit" } end), "stats_of: a unit there is not is refused")
say(refused(function() unit "x11 P38" { costs_of = "Inf10 - Machine Gun" } end), "costs_of on a unit is refused")
say(refused(function() technology "x Pillbox" { stats_of = "x11 P38" } end), "stats_of on a technology is refused")
local mg = technology "Inf10 - Machine Gun"
local pillbox = technology "x Pillbox" { costs_of = mg }
say(pillbox.cost2 == mg.cost2 and pillbox.cost4 == mg.cost4 and pillbox.cost6 == mg.cost6
    and pillbox.build_time == mg.build_time and pillbox.unit_class ~= mg.unit_class,
    "costs_of: the technology's costs and time are the source's, what it makes its own")

-- ---- look_of: a trait's looks, by a tag no civilization has (no game of the probe draws them)

say(not refused(function()
    ee.trait("Probe Looks", { tags = { "probe_no_civilization" }, look_of = {
        { "b  House", "x House - Asian", from = ee.epochs.middle },
        { "b  House", "x House - Asian", ages = { ee.epochs.stone, ee.epochs.imperial } },
        { "b  House", "x House - Asian", from = ee.epochs.copper, to = ee.epochs.copper } } })
end), "look_of: a list of looks, from, ages and from = to are declared")
say(not refused(function()
    ee.civilization_tag("probe_no_civilization"):look_of("b  House", "x House - Asian", { to = ee.epochs.dark })
end), "look_of: a tag's own look, to alone")
say(refused(function()
    ee.trait("Probe Look Both", { look_of = { "b  House", "x House - Asian", from = ee.epochs.middle,
        ages = { ee.epochs.nano } } })
end), "look_of: ages with from is refused")
say(refused(function()
    ee.trait("Probe Look Backwards", { look_of = { "b  House", "x House - Asian", from = ee.epochs.nano,
        to = ee.epochs.middle } })
end), "look_of: to before from is refused")
say(refused(function()
    ee.trait("Probe Look Self", { look_of = { "b  House", "b  House" } })
end), "look_of: a unit drawn as itself is refused")
say(refused(function()
    ee.trait("Probe Look Field", { look_of = { "b  House", "x House - Asian", until_age = ee.epochs.nano } })
end), "look_of: a field it has not is refused")
say(not refused(function()
    ee.trait("Probe Graphic Look", { tags = { "probe_no_civilization" }, look_of = {
        { "b  Barracks", graphic "Barracks - 04", from = ee.epochs.bronze, to = ee.epochs.dark } } })
    ee.civilization_tag("probe_no_civilization"):look_of("b  House", graphic "Barracks - 04", { ages = { ee.epochs.nano } })
end), "look_of: a graphic as the look is declared, in a trait and a tag's own")
do
    local g = graphic "Probe Graphic Elsewhere" { based_on = "Barracks - 04" }   -- media_index 36, not its place
    say(refused(function()
        ee.trait("Probe Graphic Look Misplaced", { tags = { "probe_no_civilization" },
            look_of = { "b  Barracks", g, from = ee.epochs.bronze } })
    end), "look_of: a graphic whose media_index is not its place is refused")
    g:remove()
end

-- ---- the kept values

local created = 0           -- how many players_created this process ran
local setBy = nil           -- the call whose values the kept fields were set to, until a player_tick ran
local tickLogged = false    -- the first player_tick's line written

-- The kept values as they stand, and a text of them
local function kept()
    local game, one, two = ee.properties.game, ee.properties.player[1], ee.properties.player[2]
    local values = {
        count = game.kept_count, rate = one.kept_rate, flag = one.kept_flag,
        others = two.kept_rate == 2.5 and two.kept_flag == true,
    }
    values.text = string.format("kept_count %s, player 1 kept_rate %s kept_flag %s, player 2 %s",
        tostring(values.count), tostring(values.rate), tostring(values.flag),
        values.others and "at its defaults" or
            string.format("kept_rate %s kept_flag %s", tostring(two.kept_rate), tostring(two.kept_flag)))
    return values
end

local function areDefaults(v)
    return math.type(v.count) == "integer" and v.count == 7 and v.rate == 2.5 and v.flag == true and v.others
end

-- the call whose SET values these are -> nil when they are no call's
local function setCall(v)
    if math.type(v.count) ~= "integer" or v.count <= 100 then
        return nil
    end
    local k = v.count - 100
    if v.rate == -(k + 0.25) and v.flag == false and v.others then
        return k
    end
    return nil
end

local function putBack()
    ee.properties.game.kept_count = 7
    ee.properties.player[1].kept_rate = 2.5
    ee.properties.player[1].kept_flag = true
end

-- (asked before the checks' handler, so that its last line counts these too)
ee.on("players_created", function()
    created = created + 1
    if setBy ~= nil then
        ee.log(string.format("TEST ONLY probe (players_created call %d ran outside a game, no player_tick since: its "
            .. "kept values put back to the defaults)", setBy))
        putBack()
    end
    local v = kept()
    say(areDefaults(v), string.format("new game: defaults (players_created call %d: %s)", created, v.text))
    ee.properties.game.kept_count = 100 + created
    ee.properties.player[1].kept_rate = -(created + 0.25)
    ee.properties.player[1].kept_flag = false
    setBy = created
    ee.log(string.format("TEST ONLY probe (players_created call %d: kept values set: %s)", created, kept().text))
end)

ee.on("player_tick", function(player)
    setBy = nil
    if tickLogged then
        return
    end
    tickLogged = true
    local v = kept()
    local k = setCall(v)
    if areDefaults(v) then
        say(false, "first tick: kept values are the DEFAULTS (" .. v.text .. ")")
    elseif k ~= nil and k == created then
        say(true, string.format("first tick: kept values are the SET ones of players_created call %d, the last of "
            .. "this process (%s)", k, v.text))
    elseif k ~= nil and k > created then
        say(true, string.format("first tick: kept values are the SET ones of players_created call %d, which this "
            .. "process did not run: from the saved game (%s)", k, v.text))
    elseif k ~= nil then
        say(false, string.format("first tick: kept values are UNEXPECTED: the SET ones of players_created call %d, "
            .. "not of call %d, this process's last (%s)", k, created, v.text))
    else
        say(false, "first tick: kept values are UNEXPECTED: " .. v.text)
    end
end)

-- ---- the game's flow

local flowLogged = {}       -- the events of the flow whose line is written

ee.on("game_started", function()
    if flowLogged.started then
        return
    end
    flowLogged.started = true
    say(setBy ~= nil and setBy == created and not tickLogged, string.format("game_started: heard after "
        .. "players_created call %d and before the first tick (%s)", created, kept().text))
end)

ee.on("game_loaded", function()
    if flowLogged.loaded then
        return
    end
    flowLogged.loaded = true
    local v = kept()
    local k = setCall(v)
    say(k ~= nil and k > created and not tickLogged, string.format("game_loaded: heard before the first tick, the "
        .. "kept values the save's already (%s)", v.text))
end)

ee.on("game_saving", function()
    if flowLogged.saving then
        return
    end
    flowLogged.saving = true
    say(tickLogged, "game_saving: heard before the save, in a game that runs (" .. kept().text .. ")")
end)

-- ---- the checks

ee.on("players_created", function()
    local game = ee.properties.game
    say(game.wave == 1 and math.type(game.wave) == "integer" and game.speed == 1.0, "the game's defaults")
    game.wave = game.wave + 1
    say(game.wave == 2, "the game's value set and read back")
    ee.properties.player[1].kills = 3
    say(ee.properties.player[1].kills == 3 and ee.properties.player[2].kills == 0, "one player's value, another's default")
    local unit = ee.properties.unit[7]
    unit.blessed = true
    unit.charge = -5
    say(ee.properties.unit[7].blessed == true and ee.properties.unit[7].charge == -5, "a unit's values by its id")
    say(refused(function() game.wave = 1.5 end), "a whole number field refuses 1.5")
    say(refused(function() unit.blessed = 1 end), "a true / false field refuses 1")
    say(refused(function() game.speed = "fast" end), "a number field refuses a text")
    say(refused(function() return game.nothing end), "a field the mod did not declare is an error")
    say(refused(function() ee.properties.player { deaths = 0 } end), "a field declared from a handler is refused")
    say(refused(function() probe_global = 1 end), "a new global written from a handler is refused")
    say(refused(function() rawset(_G, "probe_global", 1) end), "rawset of the globals from a handler is refused")
    say(refused(function() setmetatable(_G, nil) end), "the globals' metatable cannot be changed")
    say(getmetatable(_G) == false, "the globals' metatable cannot be read")
    say(type(ee) == "table" and type(ee.log) == "function", "the globals read as the scripts left them")
    say(refused(function() ee = nil end), "an existing global written from a handler is refused")
    game.wave = 1
    ee.properties.player[1].kills = 0
    unit.blessed = false
    unit.charge = 0
    local failed = failures
    say(failed == 0, string.format("%d of the probes failed", failed))
end)
