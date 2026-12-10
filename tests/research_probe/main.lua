-- TEST ONLY: the probe of a player's research and resources (ee/EEModPlayers.h) and of the hook age_gate
-- (ee/EEModEvents.h). This folder copied into Mods\ and turned on: each check is a line "TEST ONLY probe PASS ..." or
-- "... FAIL ..." in Mods\mods.log. It wants a game of player 1, a human's, and player 2, a computer's, started in the
-- first age (the harness's ai-game).
--   game_started: p.computer, p.epoch, p:resource and p:spend, p:research of a technology and of an age, and what
--     they refuse.
--   age_gate: lifts the age for player 1 only (p:available shows it, for player 1 and not for player 2); the 50th
--     player_tick says that it was asked of each player.

local failures = 0

local function say(passed, text)
    if not passed then
        failures = failures + 1
    end
    ee.log("TEST ONLY probe " .. (passed and "PASS " or "FAIL ") .. text)
end

local function refused(f)
    local ok, why = pcall(f)
    if not ok then
        ee.log("TEST ONLY probe (refused as wanted: " .. tostring(why) .. ")")
    end
    return not ok
end

local IRRIGATION = 3052          -- a Copper Age technology with no prerequisites
local MACEMAN = 3011             -- a Copper Age unit's technology
local PHILOSOPHY = 4006          -- a Bronze Age technology with no prerequisites
local JAVELIN = 4002             -- a Bronze Age unit's technology with no prerequisites
local copper = ee.epochs.copper

-- (the probe's bookkeeping, in locals of this file: not the game's)
local advanced = {}
local asked = {}
local first_asked = {}
local ticks = 0

ee.on("epoch_advanced", function(player, epoch)
    advanced[player] = (advanced[player] or 0) + 1
end)

ee.on("age_gate", function(player, technology, gated)
    asked[player] = (asked[player] or 0) + 1
    local p = ee.player(player)
    if first_asked[player] == nil then
        first_asked[player] = technology
        ee.log("TEST ONLY probe age_gate first asked of player " .. player .. ": technology " .. technology
            .. ", gated " .. tostring(gated) .. ", the player's epoch " .. tostring(p.epoch))
    end
    if p.computer then
        return gated
    end
    return false
end)

ee.on("game_started", function()
    local p1, p2 = ee.player(1), ee.player(2)
    say(p1 ~= nil and p2 ~= nil, "players 1 and 2 are there")
    if p1 == nil or p2 == nil then
        return
    end
    say(p1.computer == false and p2.computer == true, "p.computer: player 1 a human's, player 2 a computer's")
    say(p1.epoch == 0 and p2.epoch == 0, "p.epoch: both in the first age (" .. tostring(p1.epoch) .. ", "
        .. tostring(p2.epoch) .. ")")

    local food = p1:resource("food")
    say(type(food) == "number" and food >= 10, "p:resource(\"food\") is the stockpile (" .. tostring(food) .. ")")
    say(p1:spend{ food = 10 } == true and p1:resource("food") == food - 10, "p:spend{ food = 10 } takes 10")
    local gold = p1:resource("gold")
    say(p1:spend{ food = 1, gold = gold + 1 } == false and p1:resource("food") == food - 10
        and p1:resource("gold") == gold, "p:spend of more than the player has is false and takes nothing")
    say(refused(function() p1:spend{ mana = 1 } end), "p:spend of a resource there is not is refused")
    say(refused(function() p1:spend{ food = -5 } end), "p:spend of an amount below 0 is refused")
    say(refused(function() p1:resource("mana") end), "p:resource of a resource there is not is refused")

    say(not p1:researched(IRRIGATION), "Irrigation not researched at the start")
    p1:research(IRRIGATION)
    say(p1:researched(IRRIGATION) and p1.epoch == 0, "p:research(id): Irrigation researched, in the first age")
    p1:research(IRRIGATION)
    say(p1:researched(IRRIGATION), "p:research of a technology researched already is no refusal")
    say(refused(function() p1:research(MACEMAN) end), "p:research of a unit's technology is refused")
    say(not p2:researched(IRRIGATION), "player 2's Irrigation untouched")

    local before = advanced[1] or 0
    p1:research(copper)
    say(p1.epoch == 2 and (advanced[1] or 0) - before == 2, "p:research(ee.epochs.copper): the Copper Age, the Stone Age on the way ("
        .. tostring(p1.epoch) .. ", epoch_advanced " .. tostring((advanced[1] or 0) - before) .. " times)")
    p1:research(1)
    say(p1.epoch == 2, "p:research of an age before the player's is no refusal and changes nothing")
    say(p2.epoch == 0, "player 2 still in the first age")

    -- the age gate: player 1's lifted by the handler above, player 2's (a computer's) left as the game has it
    say(p1:available(IRRIGATION) == false, "p:available: Irrigation, researched, is no more available")
    say(p1:available(PHILOSOPHY) and p1:available(JAVELIN), "age_gate lifted for player 1: Philosophy and the "
        .. "Javelin (the Bronze Age) available in the Copper Age")
    say(not p2:available(PHILOSOPHY) and not p2:available(JAVELIN), "age_gate left for player 2: neither available")
    say(p1.epoch == 2, "the lifted age leaves player 1 in its age")
    p1:research(PHILOSOPHY)
    say(p1:researched(PHILOSOPHY) and p1.epoch == 2, "p:research of a technology of a later age: researched, the "
        .. "age kept")
    ee.log("TEST ONLY probe game_started: " .. failures .. " failed")
end)

ee.on("player_tick", function(player)
    if player ~= 1 then
        return
    end
    ticks = ticks + 1
    if ticks == 50 then
        say((asked[1] or 0) > 0, "age_gate asked of player 1 (" .. tostring(asked[1]) .. " times)")
        say((asked[2] or 0) > 0, "age_gate asked of player 2, the computer's (" .. tostring(asked[2]) .. " times)")
        ee.log("TEST ONLY probe age_gate asked of the players: " .. tostring(asked[1]) .. ", " .. tostring(asked[2]))
        ee.log("TEST ONLY probe all: " .. failures .. " failed")
    end
end)
