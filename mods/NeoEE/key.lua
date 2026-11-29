-- NeoEE: this player's key for NeoEE's lobby.
--
-- NeoEE's servers give every machine a key of their own, which the lobby's login sends in place of the game's CD
-- key. NeoEE's installer asks for it (its authtools.dll); here the mod does, the first time the player signs in with
-- no key stored: one request to NeoEE's key server, with what identifies this machine to it, exactly as the
-- installer sends it. Each game has its own key (Empire Earth's is refused in The Art of Conquest's lobby). The
-- request asks for both, as the installer does when both games are installed (the games it names: 1 Empire Earth,
-- 2 The Art of Conquest, 3 both), and the answer holds both, Empire Earth's in its first half: the server gives a
-- machine its Art of Conquest key again only that way (asked for alone a second time, it answers status 1), while
-- the same machine gets the same keys again. Both are kept in the mod's own file (Mods\NeoEE.ini, [Lobby] CDKey1
-- and CDKey2), and when the mod starts the running game's is put in [Lobby] CDKey, the one the sign-in sends.
-- Nothing is asked again while the running game's key is there.

local SERVER, PORT = "neoee.net", 10003
local MASK = { 0x0D, 0x0E, 0x0A, 0x0D, 0x0B, 0x0E, 0x0E, 0x0F }

-- Serial numbers that say nothing about the machine (what a maker left in the field): lower case, the whole text
local EMPTY = {
    disk = { "none2", "to be filled by o.e.m.", "system manufacturer", "system serial number", "none", "n/a", "storage0",
             "invalid", "nb-1234567890", "not applicable", "volume1", "*", "default string", "reserved", "oem" },
    board = { "none2", "to be filled by o.e.m.", "system manufacturer", "system serial number", "none",
              "type2 - board serial number", "base board serial number", "n/a", "mb-1234567890", "bsn12345678901234567",
              "not applicable", "*", "default string", "oem_serial", "invalid", "reserved", "nb-1234567890",
              "123490en400015", "bss-0123456789", "oem" },
    bios = { "none2", "to be filled by o.e.m.", "system manufacturer", "system serial number", "none", "n/a",
             "sys-1234567890", "nb-1234567890", "not applicable", "system", "*", "default string", "reserved",
             "oem_serial", "invalid", "oem" },
}
local RUNS = { "12345", "23456", "34567", "45678", "56789" }

-- A serial number as the system gave it -> as it is sent: its first line without the blanks around it, or "" when
-- it says nothing
local function clean(kind, raw)
    local text = (raw or ""):match("^%s*([^\n]*)") or ""
    text = text:gsub("%s+$", "")
    local lower = text:lower()
    local n = #text
    if kind == "board" then
        for _, run in ipairs(RUNS) do
            if lower:find(run, 1, true) then return "" end
        end
    end
    if n <= 3 then return "" end
    local counts, most = {}, 0
    for i = 1, n do
        local c = lower:byte(i)
        counts[c] = (counts[c] or 0) + 1
        if counts[c] > most then most = counts[c] end
    end
    if most >= (2 * n) // 3 then return "" end               -- one character is most of it
    if lower == string.rep(lower:sub(1, 1), n) then return "" end
    if lower:match("^%d+$") then                              -- digits counting up: 0123456789, 3456
        local counting = true
        for i = 2, n do
            if lower:byte(i) ~= lower:byte(i - 1) + 1 then counting = false break end
        end
        if counting then return "" end
    end
    for _, empty in ipairs(EMPTY[kind]) do
        if lower == empty then return "" end
    end
    return text
end

-- The three serial numbers when they tell machines apart, else one made-up id for all three, kept in the mod's file
local function identity()
    local serials, why = ee.machine.serials()
    if not serials then return nil, why end
    local disk, bios, board = clean("disk", serials.disk), clean("bios", serials.bios), clean("board", serials.board)
    local weak = (disk == "" and bios == "" and board == "")
        or (board == disk and disk == bios)
        or (disk == board and bios == "")
        or (bios == board and disk == "")
        or (disk == bios and board == "")
    if weak then
        local id = ee.store.get("Lobby", "MachineID")
        if not id then
            id = ee.machine.new_id()
            ee.store.set("Lobby", "MachineID", id)
        end
        disk, bios, board = id, id, id
    end
    return { disk = disk, bios = bios, board = board }
end

-- which game runs: 1 Empire Earth, 2 The Art of Conquest (its key is the one the sign-in sends)
local GAME = ee.mods.active("unearthed.aoc") and "2" or "1"
-- the games the request names: both (the installer's bits, 1 | 2)
local BOTH = "3"

-- the running game's key where the sign-in reads it ("": none yet, so lobby_key_needed asks for one)
ee.store.set("Lobby", "CDKey", ee.store.get("Lobby", "CDKey" .. GAME) or "")

local function request_key()
    local id, why = identity()
    if not id then return nil, why end
    local text = BOTH .. "bios\n" .. id.bios .. "\nbase\n" .. id.board .. "\nhd\n" .. id.disk
    local bytes = {}
    for i = 1, #text do
        bytes[i] = string.char(text:byte(i) ~ MASK[((i - 1) & 7) + 1])
    end
    local body = table.concat(bytes)
    local connection
    connection, why = ee.net.connect(SERVER, PORT)
    if not connection then return nil, why end
    local sent
    sent, why = connection:send(string.pack("<I4", 9 + #body) .. "\x05\x0C\x00\x0A\x00" .. body)
    local head, rest
    if sent then head, why = connection:receive(4) end
    if head then
        local length = string.unpack("<I4", head)
        if length < 11 or length > 1024 then
            why = "an answer of " .. length .. " bytes"
        else
            rest, why = connection:receive(length - 4)
        end
    end
    connection:close()
    if not rest then return nil, why end
    local status = string.unpack("<I2", rest, 6)
    if status ~= 0 then return nil, "the server's status " .. status end
    -- (both keys, one after the other, of the same length: the installer cuts the answer in half)
    local keys = rest:sub(8)
    if #keys == 0 or #keys % 2 ~= 0 then return nil, "an answer of " .. #keys .. " key bytes, not two keys" end
    return { ["1"] = keys:sub(1, #keys // 2), ["2"] = keys:sub(#keys // 2 + 1) }
end

local function hex(key)
    return (key:gsub(".", function(c) return string.format("%02x", c:byte()) end))
end

ee.on("lobby_key_needed", function()
    local keys, why = request_key()
    if not keys then
        ee.log("no keys from " .. SERVER .. ": " .. tostring(why))
        return
    end
    ee.store.set("Lobby", "CDKey1", hex(keys["1"]))
    ee.store.set("Lobby", "CDKey2", hex(keys["2"]))
    ee.store.set("Lobby", "CDKey", hex(keys[GAME]))
    ee.log("both keys from " .. SERVER .. " are stored (" .. #keys["1"] .. " bytes each)")
end)
