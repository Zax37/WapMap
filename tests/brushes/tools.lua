-- What the editor asks of every brush besides painting under the cursor: filling an area, painting only where it's empty
-- or only where something is, and removing with the right button. Run: lua tests/brushes/tools.lua res/copy
local root = assert(arg[1], "path of res/copy expected")

wmEMPTY, wmFILLED, wmOUTOFBOUND, wmCheckbox, wmDropDown, wmSlider = -2, -1, -3, 1, 3, 4
local EVERYWHERE, ON_EMPTY, ON_TILES = 0, 1, 2
local WIDTH, HEIGHT = 26, 22
local map, before, game, loaded, where, option

function wmGetTile(_, x, y) return map[y] and map[y][x] or wmOUTOFBOUND end
function wmGetTileBefore(_, x, y) return before[y] and before[y][x] or wmOUTOFBOUND end
function wmGetPaintOn() return where end
function wmPlaceTile(_, x, y, tile)
    assert(map[y] and map[y][x], "a tile outside the map")
    map[y][x] = tile
end
function wmGetLangCode() return "EN" end
function wmAddSetting(kind) return kind end
function wmAddDropDownOption() end
function wmGetSettingValue(kind) return kind == wmSlider and option + 1 or option end
function wmGetObjectsInArea() end
function wmCreateObject() end
function wmDeleteObject() end

function include(name)
    if loaded[name] == nil then
        local path = root .. "/games/" .. game .. "/brushes/" .. name .. ".lua"
        local file = io.open(path)
        if not file and name:match("shapes$") then return end
        if file then file:close() else path = root .. "/brush/lib/" .. name .. ".lua" end
        loaded[name] = dofile(path)
    end
    return loaded[name]
end

local function copy()
    local result = {}
    for y, row in pairs(map) do
        result[y] = {}
        for x, tile in pairs(row) do result[y][x] = tile end
    end
    return result
end

local function clear(tile)
    map = {}
    for y = 0, HEIGHT - 1 do
        map[y] = {}
        for x = 0, WIDTH - 1 do map[y][x] = tile end
    end
    before = copy()
end

local function text()
    local rows = {}
    for y = 0, HEIGHT - 1 do rows[y + 1] = table.concat(map[y], " ", 0, WIDTH - 1) end
    return table.concat(rows, "\n")
end

-- One stroke with the button held, and an area from corner to corner. The editor passes floats.
local function drag(brush, x1, y1, x2, y2, removing)
    before = copy()
    local step = brush.step or { 1, 1 }
    for y = y1, y2, step[2] do
        for x = x1, x2, step[1] do brush.placed(nil, x + 0.0, y + 0.0, nil, nil, removing or false) end
    end
end
local function fill(brush, x1, y1, x2, y2, removing)
    before = copy()
    brush.placed(nil, x1 + 0.0, y1 + 0.0, x2 + 0.0, y2 + 0.0, removing or false)
end

local function changes(old)
    local list = {}
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            if map[y][x] ~= old[y][x] then list[#list + 1] = { x, y, old[y][x], map[y][x] } end
        end
    end
    return list
end

-- Levels of Claw only as far as they are still drawn by oldBrushes.lua.
local old = { [2] = true, [4] = true, [6] = true, [8] = true }

local function each(id, levels, check)
    for level = 1, levels do
        game, loaded = id, {}
        local brushes, names = id == "claw" and not old[level] and {} or include("level" .. level), {}
        for _, brush in ipairs(brushes) do
            if brush.settings then brush.settings() end
            names[brush.name] = brush
        end
        for _, brush in ipairs(brushes) do
            option, where = 0, EVERYWHERE
            check(brush, brushes, names, id .. " " .. level .. ", " .. brush.name, level)
        end
    end
end

-- These also paint what belongs to another brush: a wall, ground or a mast. It stays.
local mixed = { ["Wall with a window"] = true, ["Rock with grass"] = true, Swamp = true, ["Mast with a ladder"] = true }

each("claw", 14, function(brush, brushes, names, label, level)
    if brush == names.Remove then return end

    -- An empty map: "only where empty" is the same as everywhere, "only where something is" does nothing.
    for _, paint in ipairs({ drag, fill }) do
        clear(wmEMPTY)
        paint(brush, 6, 8, 13, 12)
        local all = text()
        assert(all:find("[1-9]"), label .. ": nothing painted")
        clear(wmEMPTY)
        where = ON_EMPTY
        paint(brush, 6, 8, 13, 12)
        assert(all == text(), label .. ": only where empty isn't the same on an empty map")
        clear(wmEMPTY)
        where = ON_TILES
        paint(brush, 6, 8, 13, 12)
        assert(#changes(before) == 0, label .. ": painted in the air")
        where = EVERYWHERE

        -- The right button takes all of it away.
        clear(wmEMPTY)
        paint(brush, 6, 8, 13, 12)
        fill(brush, 0, 0, WIDTH - 1, HEIGHT - 1, true)
        for y = 0, HEIGHT - 1 do
            for x = 0, WIDTH - 1 do
                assert(map[y][x] == wmEMPTY or mixed[brush.name], ("%s: removing left %d at %d, %d"):format(label, map[y][x], x, y))
            end
        end
    end

    -- Removing where nothing is does nothing.
    clear(wmEMPTY)
    drag(brush, 5, 5, 9, 9, true)
    assert(#changes(before) == 0, label .. ": removing nothing changed the map")

    -- One click removes the whole of something that was painted with one click.
    if brush.step then
        clear(wmEMPTY)
        brush.placed(nil, 12, 12)
        local cells = {}
        for _, change in ipairs(changes(before)) do cells[#cells + 1] = change end
        local painted = copy()
        for _, cell in ipairs(cells) do
            map = painted
            map = copy()
            brush.placed(nil, cell[1], cell[2], nil, nil, true)
            assert(#changes(before) == 0, ("%s: a click at %d, %d leaves a part"):format(label, cell[1], cell[2]))
        end
    end

    if brush.settings and include("level" .. level .. "shapes") then
        -- An area of rock is the same as rock painted tile by tile.
        clear(wmEMPTY)
        drag(brush, 6, 8, 13, 12)
        local slow = text()
        clear(wmEMPTY)
        fill(brush, 6, 8, 13, 12)
        assert(slow == text(), label .. ": an area looks different than painted by hand")
    end
end)

-- Taking things off a wall leaves the wall.
each("claw", 14, function(brush, brushes, names, label)
    if brush == names.Remove or brush.settings or not brushes[1].settings then return end
    clear(wmEMPTY)
    fill(brushes[1], 5, 5, 18, 16)
    fill(brush, 0, 0, WIDTH - 1, HEIGHT - 1, true)
    assert(#changes(before) == 0, label .. ": removing it changed a wall in " .. #changes(before) .. " places")
end)

-- Things on a wall stay when the wall is painted only where it's empty, and removing them doesn't touch the wall.
each("claw", 14, function(brush, brushes, names, label, level)
    if not (brush.step and brushes[1].settings) then return end
    clear(wmEMPTY)
    brush.placed(nil, 12, 12)
    local thing = copy()
    where = ON_EMPTY
    fill(brushes[1], 3, 3, 20, 18)
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            local tile = thing[y][x]
            -- edges of the wall itself follow it
            if tile ~= wmEMPTY and map[y][x] ~= tile then
                local ground = false
                for _, name in ipairs({ "edge", "fringe" }) do
                    for _, other in ipairs(include("level" .. level .. "tiles").kinds[name] or {}) do
                        ground = ground or other == tile
                    end
                end
                assert(ground, ("%s: %d was painted over with %d"):format(label, tile, map[y][x]))
            end
        end
    end
end)

each("gruntz", 8, function(brush, brushes, names, label, level)
    local terrain = { Water = true, Pit = true, Hill = true, ["Second ground"] = true }
    -- On plain ground everything may be painted, and all of it can be taken away.
    if terrain[brush.name] then
        for _, paint in ipairs({ drag, fill }) do
            clear(1)
            paint(brush, 6, 8, 13, 12)
            local all = text()
            clear(1)
            where = ON_EMPTY
            paint(brush, 6, 8, 13, 12)
            assert(all == text(), label .. ": only on plain ground isn't the same there")
            clear(1)
            where = ON_TILES
            paint(brush, 6, 8, 13, 12)
            assert(#changes(before) == 0, label .. ": painted over plain ground")
            where = EVERYWHERE
            paint(brush, 6, 8, 13, 12)
            fill(brush, 2, 2, 20, 18, true)
            for y = 0, HEIGHT - 1 do
                for x = 0, WIDTH - 1 do
                    assert(map[y][x] >= 1 and map[y][x] <= 8, label .. ": removing left tile " .. map[y][x])
                end
            end
        end
    end
    -- Whatever is there already, stays.
    local own = {
        Water = function(tile) return tile >= 133 and tile <= 189 end,
        ["Second ground"] = function(tile) return tile >= 9 and tile <= 36 end,
    }
    clear(1)
    drag(names.Water, 3, 3, 7, 7)
    if level ~= 6 then drag(names["Second ground"], 12, 3, 17, 7) end
    drag(names["Giant rock"], 5, 14, 5, 14)
    drag(names.Rock, 10, 12, 11, 12)
    drag(names.Arrow, 13, 12, 14, 12)
    local old = copy()
    where = ON_EMPTY
    for _, paint in ipairs({ drag, fill }) do
        map = old
        map = copy()
        paint(brush, 1, 1, 21, 18)
        for _, change in ipairs(changes(old)) do
            assert(change[3] <= 8 or brush.name:find("ridge$") or own[brush.name] and own[brush.name](change[3]),
                ("%s: %d at %d, %d was painted over with %d"):format(label, change[3], change[1], change[2], change[4]))
        end
    end
    -- The right button leaves alone what other brushes made.
    where = EVERYWHERE
    if brush.name == "Rock" or brush.name == "Giant rock" or brush.name == "Arrow" then
        map = old
        map = copy()
        fill(brush, 0, 0, WIDTH - 1, HEIGHT - 1, true)
        local count = { Rock = 2, ["Giant rock"] = 9, Arrow = 2 }
        assert(#changes(old) == count[brush.name], label .. ": removed " .. #changes(old) .. " tiles")
    end
end)

-- Ramps and bridges leave a slope and a shore behind.
for area = 1, 8 do
    game, loaded, where, option = "gruntz", {}, EVERYWHERE, 0
    local names = {}
    for _, brush in ipairs(include("level" .. area)) do
        if brush.settings then brush.settings() end
        names[brush.name] = brush
    end
    clear(1)
    fill(names.Hill, 4, 4, 18, 14)
    fill(names.Water, 8, 8, 13, 11)
    local old = copy()
    names["Ramp up a hill"].placed(nil, 10, 15)
    fill(names.Bridge, 10, 7, 10, 12)
    assert(#changes(old) == 9, "gruntz " .. area .. ": no ramp or bridge")
    names["Ramp up a hill"].placed(nil, 9, 15, nil, nil, true)
    fill(names.Bridge, 0, 0, WIDTH - 1, HEIGHT - 1, true)
    for _, change in ipairs(changes(old)) do
        assert(change[4] < 257, "gruntz " .. area .. ": a part of a ramp or a bridge is left")
    end
end

each("getmedieval", 8, function(brush, brushes, names, label)
    -- A room next to a finished one doesn't touch it.
    clear(wmEMPTY)
    fill(names.Floor, 3, 3, 9, 8)
    drag(names["Horizontal table"], 5, 5, 7, 5)
    drag(names["Door in a vertical wall"], 10, 5, 10, 5)
    local old = copy()
    if brush.name == "Floor" or brush.name == "Wall" then
        where = ON_EMPTY
        fill(brush, 2, 2, 18, 12)
        for y = 3, 8 do
            for x = 4, 9 do assert(map[y][x] == old[y][x], label .. ": the finished room changed") end
        end
        assert(map[5][10] == old[5][10], label .. ": the door changed")
        assert(map[11][15] ~= wmEMPTY, label .. ": nothing painted")
        clear(wmEMPTY)
        where = ON_TILES
        fill(brush, 2, 2, 18, 12)
        assert(#changes(before) == 0, label .. ": painted where it's empty")
    end
    where = EVERYWHERE
    if brush.name == "Horizontal table" or brush.name == "Door in a vertical wall" then
        fill(brush, 0, 0, WIDTH - 1, HEIGHT - 1, true)
        for y = 0, HEIGHT - 1 do
            for x = 0, WIDTH - 1 do
                local tile = map[y][x]
                assert(brush.name == "Horizontal table" and tile < 129 or brush.name ~= "Horizontal table" and (tile < 74 or tile > 76),
                    label .. ": not removed")
            end
        end
    end
end)

print("brush tools: ok, " .. _VERSION)
