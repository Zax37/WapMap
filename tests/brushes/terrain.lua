-- Runs the brushes of Gruntz and Get Medieval without the editor: lua tests/brushes/terrain.lua res/copy
-- maps/ has pieces of original maps of Gruntz, a row of tiles in a line.
local root = assert(arg[1], "path of res/copy expected")

wmEMPTY, wmFILLED, wmOUTOFBOUND, wmCheckbox, wmDropDown, wmSlider = -2, -1, -3, 1, 3, 4
local WIDTH, HEIGHT = 26, 20
local map, game, loaded, options, chosen

function wmGetTile(_, x, y) return map[y] and map[y][x] or wmOUTOFBOUND end
function wmPlaceTile(_, x, y, tile)
    assert(map[y] and map[y][x], "a tile outside the map")
    assert(tile == wmEMPTY or tile >= 1 and tile <= 329 and tile % 1 == 0, "unknown tile " .. tile)
    map[y][x] = tile
end
function wmGetLangCode() return "EN" end
-- `chosen` is an option from 0, or a size from 1 to 5 less one; 5 stands for the narrow shape and 6 for the largest size.
function wmAddSetting(kind)
    options = kind == wmDropDown and 0 or 7
    return kind
end
function wmAddDropDownOption() options = options + 1 end
function wmGetSettingValue(kind)
    if kind == wmCheckbox then return chosen == 5 and 1 or 0 end
    return kind == wmSlider and (chosen < 5 and chosen + 1 or 10) or chosen
end

function include(name)
    if loaded[name] == nil then
        local path = root .. "/games/" .. game .. "/brushes/" .. name .. ".lua"
        local file = io.open(path)
        if file then file:close() else path = root .. "/brush/lib/" .. name .. ".lua" end
        loaded[name] = dofile(path)
    end
    return loaded[name]
end

local function clear(tile)
    map = {}
    for y = 0, HEIGHT - 1 do
        map[y] = {}
        for x = 0, WIDTH - 1 do map[y][x] = tile end
    end
end

local function rectangle(brush, x1, y1, x2, y2)
    for y = y1, y2 do
        -- the editor passes floats
        for x = x1, x2 do brush.placed(nil, x + 0.0, y + 0.0) end
    end
end

local function text(x1, y1, x2, y2)
    local rows = {}
    for y = y1 or 0, y2 or HEIGHT - 1 do rows[#rows + 1] = table.concat(map[y], " ", x1 or 0, x2 or WIDTH - 1) end
    return table.concat(rows, "\n")
end

-- Every brush of a level with each option, in corners of the map, on every background, and twice in the same place.
local function load(id, level, backgrounds)
    game, loaded = id, {}
    local names = {}
    for _, brush in ipairs(include("level" .. level)) do
        local where = id .. " " .. level .. ", " .. brush.name
        assert(brush.name_PL and brush.icon and brush.layer == "ACTION" and not names[brush.name], where)
        names[brush.name], options = brush, 1
        if brush.settings then brush.settings() end
        for option = 0, options - 1 do
            chosen = option
            for _, background in ipairs(backgrounds) do
                local first
                for _ = 1, 2 do
                    clear(background)
                    local ok, message = pcall(function()
                        rectangle(brush, 0, 0, 1, 0)
                        rectangle(brush, WIDTH - 1, HEIGHT - 1, WIDTH - 1, HEIGHT - 1)
                        rectangle(brush, 8, 8, 10, 9)
                    end)
                    assert(ok, where .. ": " .. tostring(message))
                    assert(not first or first == text(), where .. ": a different result the second time")
                    first = text()
                end
            end
        end
    end
    chosen = 0
    return names
end

-- Gruntz: neighbours have to agree about the corners they share.
local function checkCorners(set, where)
    local meaning = {}
    for surface, patterns in pairs(set) do
        for pattern, tiles in pairs(patterns) do
            for _, tile in ipairs(tiles) do meaning[tile] = meaning[tile] or { surface, pattern } end
        end
    end
    local function corner(x, y, i, surface)
        local found = meaning[map[y][x]]
        -- a shore doesn't say how high it is
        if found and (surface ~= "hill" or found[1] == "hill") then
            return found[1] == surface and found[2]:sub(i, i) == "1"
        end
    end
    local openSlope = false
    -- Beside a flat tile both corners of a slope are low, or both are high.
    local function flat(x, y)
        local found = map[y] and map[y][x] and meaning[map[y][x]]
        return map[y] and map[y][x] and not (found and found[1] == "hill")
            and not (map[y][x] >= 270 and map[y][x] <= 281) -- a ramp is a slope
    end
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            local found = meaning[map[y][x]]
            if found and found[1] == "hill" then
                for _, side in ipairs({ { -1, 0, 1, 3 }, { 1, 0, 2, 4 }, { 0, -1, 1, 2 }, { 0, 1, 3, 4 } }) do
                    if flat(x + side[1], y + side[2])
                        and found[2]:sub(side[3], side[3]) ~= found[2]:sub(side[4], side[4]) then openSlope = true end
                end
            end
        end
    end
    for y = 0, HEIGHT - 2 do
        for x = 0, WIDTH - 2 do
            for _, surface in ipairs({ "dirt", "water", "pit", "hill" }) do
                for _, shared in ipairs({ { 1, 0, 2, 1 }, { 1, 0, 4, 3 }, { 0, 1, 3, 1 }, { 0, 1, 4, 2 } }) do
                    local a = corner(x, y, shared[3], surface)
                    local b = corner(x + shared[1], y + shared[2], shared[4], surface)
                    assert(a == nil or b == nil or a == b,
                        ("%s: %s breaks at %d, %d (%d)"):format(where, surface, x, y, map[y][x]))
                end
            end
        end
    end
    return openSlope
end

-- Strokes in random places. One of them changes a few tiles around it, however crowded the map is.
local function checkReach(brushes, where, strokes, random, keep)
    for _ = 1, strokes do
        for _, name in ipairs({ "Ground", "Second ground", "Water", "Pit", "Hill", "Giant rock" }) do
            local before = {}
            for y, row in pairs(map) do
                before[y] = {}
                for x, tile in pairs(row) do before[y][x] = tile end
            end
            local x, y = random(WIDTH), random(HEIGHT)
            chosen = 0
            brushes[name].placed(nil, x, y)
            local count = 0
            for j = 0, HEIGHT - 1 do
                for i = 0, WIDTH - 1 do
                    if map[j][i] ~= before[j][i] then
                        count = count + 1
                        assert(math.abs(i - x) <= 7 and math.abs(j - y) <= 7,
                            ("%s: %s at %d, %d changes %d, %d"):format(where, name, x, y, i, j))
                    end
                end
            end
            assert(count <= 60, ("%s: %s at %d, %d changes %d tiles"):format(where, name, x, y, count))
            if not keep then map = before end
        end
    end
end

local openSlopes = 0
for area = 1, 8 do
    local where = "gruntz " .. area
    local brushes = load("gruntz", area, { 1, 9, 157, wmEMPTY })
    local set = {}
    for surface, patterns in pairs(include("corners")[area < 5 and "round" or "straight"]) do
        if area ~= 6 or surface ~= "dirt" then set[surface] = patterns end
    end

    -- Terrain in any order, next to and over each other.
    local seed = area
    local function random(n)
        seed = (seed * 1103 + 12345) % 65521
        return seed % n
    end
    clear(1)
    local kinds = { "Ground", "Water", "Pit", "Hill", area ~= 6 and "Second ground" or nil }
    for i = 1, 150 do
        if i % 10 == 0 then clear(1) end
        chosen = random(6)
        brushes[kinds[random(#kinds) + 1]].placed(nil, random(WIDTH), random(HEIGHT))
        if checkCorners(set, where) then openSlopes = openSlopes + 1 end
    end
    chosen = 4
    for y = 1, HEIGHT - 1, 3 do rectangle(brushes.Ground, 0, y, WIDTH - 1, y) end
    for _, row in pairs(map) do
        for _, tile in pairs(row) do assert(tile >= 1 and tile <= 8, where .. ": ground left tile " .. tile) end
    end
    clear(1)
    checkReach(brushes, where, 40, random, true)
    clear(1)
    chosen = 0

    -- A lake on a hill doesn't change the hill, and a ramp and a bridge fit in.
    rectangle(brushes.Hill, 4, 4, 18, 14)
    local slope = text(3, 3, 19, 5)
    rectangle(brushes.Water, 8, 8, 13, 11)
    assert(slope == text(3, 3, 19, 5), where .. ": water changed the hill")
    brushes["Ramp up a hill"].placed(nil, 10, 15)
    assert(text(9, 15, 11, 15) == "273 274 275", where .. ": no ramp")
    brushes["Ramp up a hill"].placed(nil, 3, 8)
    assert(map[7][3] == 276 and map[8][3] == 278 and map[9][3] == 280, where .. ": no ramp on the left")
    rectangle(brushes.Bridge, 10, 7, 10, 12)
    assert(map[7][10] == 285 and map[8][10] == 257 and map[12][10] == 282, where .. ": no bridge")
    assert(not checkCorners(set, where), where .. ": a slope with an open end")
    -- A ramp goes as a whole.
    rectangle(brushes.Ground, 9, 14, 9, 16)
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do assert(map[y][x] < 273 or map[y][x] > 275, where .. ": a part of a ramp") end
    end
    brushes.Pit.placed(nil, 23, 3)
    brushes.Bridge.placed(nil, 23, 3)
    assert(map[3][23] == 259, where .. ": no bridge over a pit")
    brushes["Giant rock"].placed(nil, 22, 17)
    assert(text(21, 16, 23, 18) == "286 287 288\n289 290 291\n292 293 294", where .. ": no giant rock")
end

-- It happens where a slope is squeezed between other things, but only there.
assert(openSlopes <= 12, openSlopes .. " of 1200 strokes leave a slope with an open end")

-- Variants of edges have to fit together: shapes painted at random have few visible seams.
for area = 1, 8 do
    local brushes = load("gruntz", area, {})
    local tiles, seed = include("area" .. area .. "tiles"), area
    local function random(n)
        seed = (seed * 1103 + 12345) % 65521
        return seed % n
    end
    local seams = { {}, {} }
    for i, from in ipairs({ tiles.seamsRight, tiles.seamsBelow }) do
        for tile, list in pairs(from) do
            for n = 1, #list, 2 do seams[i][tile .. " " .. list[n]] = list[n + 1] end
        end
    end
    local names, total = { "Water", "Pit", "Hill", area ~= 6 and "Second ground" or nil }, 0
    for shape = 1, 20 do
        clear(1)
        for _ = 1, 40 do
            local name = random(5) == 0 and "Ground" or names[shape % #names + 1]
            chosen = random(3)
            brushes[name].placed(nil, 3 + random(WIDTH - 6), 3 + random(HEIGHT - 6))
        end
        for y = 0, HEIGHT - 2 do
            for x = 0, WIDTH - 2 do
                total = total + (seams[1][map[y][x] .. " " .. map[y][x + 1]] or 0)
                    + (seams[2][map[y][x] .. " " .. map[y + 1][x]] or 0)
            end
        end
    end
    -- area 6 has only one variant of some shores
    assert(total / 20 < (area == 6 and 60 or 30), "gruntz " .. area .. ": edges don't fit together, " .. total / 20)
    if os.getenv("VERBOSE") then print("gruntz " .. area .. ": seams " .. total / 20) end
end
chosen = 0

local directory = arg[0]:match("^(.*)[/\\]") or "."
for _, area in ipairs({ 1, 4, 8 }) do
    game, loaded = "gruntz", {}
    local brushes, seed = {}, area
    for _, brush in ipairs(include("level" .. area)) do
        if brush.settings then brush.settings() end
        brushes[brush.name] = brush
    end
    map, HEIGHT = {}, 0
    for line in io.lines(directory .. "/maps/gruntz" .. area .. ".txt") do
        local row, x = {}, 0
        for tile in line:gmatch("%S+") do
            row[x], x = tonumber(tile), x + 1
        end
        map[HEIGHT], WIDTH, HEIGHT = row, x, HEIGHT + 1
    end
    checkReach(brushes, "original map of area " .. area, 150, function(n)
        seed = (seed * 1103 + 12345) % 65521
        return seed % n
    end)
end
WIDTH, HEIGHT = 26, 20

for dungeon = 1, 8 do
    local where = "getmedieval " .. dungeon
    local brushes = load("getmedieval", dungeon, { 43, 125, wmEMPTY })
    clear(wmEMPTY)
    rectangle(brushes.Floor, 3, 3, 9, 8)
    assert(text(2, 2, 10, 2) == "10 6 6 6 6 6 6 6 9",
        where .. ": the wall above a room on an empty map")
    clear(43)
    rectangle(brushes.Floor, 3, 3, 9, 8)
    rectangle(brushes.Floor, 11, 3, 16, 8)
    assert(text(2, 2, 10, 2):find("^%d+ 46 46 46 46 46 46 46 %d+$"), where .. ": the wall above a room")
    rectangle(brushes["Door in a vertical wall"], 10, 5, 10, 6)
    assert(map[5][10] == 74 and map[6][10] == 74, where .. ": no door")
    assert(map[4][10] == 67 and map[7][10] == 68, where .. ": walls don't match the door")
    rectangle(brushes["Horizontal table"], 5, 5, 7, 5)
    assert(text(5, 5, 7, 5) == "129 130 131", where .. ": no table")
    rectangle(brushes["Vertical table"], 13, 4, 13, 6)
    assert(map[4][13] == 132 and map[5][13] == 133 and map[6][13] == 134, where .. ": no vertical table")
    rectangle(brushes.Wall, 2, 2, 17, 9)
    for y = 3, 8 do
        for x = 3, 16 do assert(map[y][x] == 43, where .. ": something left in the wall") end
    end
end

print("terrain brushes: ok, " .. _VERSION)
