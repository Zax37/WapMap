-- Brushes of level 14. brush/README.md describes the fields.

local DEATH = 9 -- the lowest row of a lake of lava

-- Falling lava: S is where it comes out of a rock, W the rest of it.
local draw = {}
function draw.S(near)
    if near(0, 1) ~= "W" then return end
    return near(-1, 0) ~= "S" and 48 or near(1, 0) ~= "S" and 50 or 49
end
function draw.W(near, tile, corner)
    local above, below = near(0, -1), near(0, 1)
    if above ~= "S" and above ~= "W" or below ~= "W" and tile(0, 1) ~= 45 then return end
    local left, right = near(-1, 0) ~= "W", near(1, 0) ~= "W"
    if left and right then return end
    if not left and not right then return 41 end
    -- It can come out of the lower edge of a rock or from a row above it.
    if above == "S" and corner(left and 0 or 1, 0) ~= "." then return left and 51 or tile(1, 0) == 10 and 54 or 52 end
    if below ~= "W" then return left and 44 or 46 end
    return left and 40 or 42
end

-- Where lava falls into a lake, original maps also have the inside of the lake on its surface. It can't be there without the lava
-- above.
local function finish(tools, map, x, y)
    local at = tools.reader(map)
    for column = x - 1, x + 1 do
        for row = y, y + 1 do
            if map.get(column, row) == 45 and (at(column, row) == "." or at(column + 1, row) == ".")
                and tools.letter(map, column, row - 1) ~= "W" then
                tools.plain(map, column, row)
            end
        end
    end
end

-- Original maps also have the inside of a lake where lava falls on its surface or the other way round, and lava that comes out of the
-- lower edge of a rock. Brushes put lava on the surface, and when it `moves` they take it from one row higher.
local function prepare(tools, map, x1, y1, x2, y2, moves)
    local list, seen, at = {}, {}, tools.reader(map)
    local function add(x, y)
        local letter = tools.letter(map, x, y)
        if seen[tools.key(x, y)] or letter ~= "W" and letter ~= "S" then return end
        seen[tools.key(x, y)] = true
        list[#list + 1] = { x, y, letter }
    end
    for y = y1, y2 do
        for x = x1, x2 do add(x, y) end
    end
    local function isEdge(x, y) return tools.letter(map, x, y) == "#" and tools.cornersOf(at, x, y):find("^[r.][r.]%.%.$") ~= nil end
    local lowest = {} -- rows of the edge of a rock where lava comes out
    for _, place in ipairs(list) do -- it grows on the way
        local x, y = place[1], place[2]
        for far = -1, 1, 2 do
            add(x + far, y)
            add(x, y + far)
        end
        if moves and place[3] == "S" and (isEdge(x - 1, y) or isEdge(x + 1, y)) then lowest[y] = true end
    end
    for _, place in ipairs(list) do
        local x, y = place[1], place[2]
        if place[3] == "S" and lowest[y] and tools.cornersOf(at, x, y - 1) == "rrrr" and tools.isEmpty(map, x, y - 1) then
            tools.put(map, x, y - 1, "S")
            map.set(x, y, 51)
        elseif place[3] == "W" and map.get(x, y + 1) == DEATH then
            map.set(x, y, 45)
        elseif map.get(x, y + 1) == 45 and map.get(x, y + 2) ~= DEATH then
            tools.put(map, x, y + 1, "W")
        end
    end
end

-- Lava falls from a rock into a lake. When one of them isn't there, it's made. Next to other lava it makes that one wider. When it
-- can't get both, nothing changes.
local REACH = 30
local function pour(tools, map, x1, y1, x2, y2)
    local function letter(x, y) return tools.letter(map, x, y) end
    local function isRow(corners, y)
        local at = tools.reader(map)
        for x = x1, x2 do
            if not tools.cornersOf(at, x, y):find(corners) then return false end
        end
        return true
    end
    for y = y1, y2 do
        for x = x1, x2 do
            if letter(x, y) ~= "." or not tools.isAllowed(map.plane, x, y) then return end
        end
    end
    local source, lake -- the rows where it comes out of the rock and where it ends
    local top, bottom, wanted = y1, y2, {}
    if letter(x1 - 1, y1) == "W" or letter(x2 + 1, y1) == "W" then
        local from, to = x1, x2
        for _, x in ipairs({ x1 - 1, x2 + 1 }) do
            if letter(x, y1) == "W" then
                while letter(x1 - 1, y1) == "W" do x1 = x1 - 1 end
                while letter(x2 + 1, y1) == "W" do x2 = x2 + 1 end
                prepare(tools, map, x, y1, x, y1, true)
                local first, last = y1 - 1, y1
                while letter(x, first) == "W" do first = first - 1 end
                while letter(x, last + 1) == "W" do last = last + 1 end
                if source and (source ~= first or lake ~= last) then return false end -- two that don't go together
                source, lake = first, last
            end
        end
        -- Only the wall of the lake can be where it gets wider.
        top, bottom = source + 2, lake - 1
        for y = top, lake do
            for x = from, to do
                local corners = tools.cornersOf(tools.reader(map), x, y)
                if not tools.isEmpty(map, x, y) or y < bottom and corners ~= "...." then return false end
            end
        end
        tools.remove(map, x1, y1, x2, y1, "SW")
        tools.finishLines(map)
    elseif x1 == x2 then
        x2 = x2 + 1
    end
    while not source and top > y1 - REACH and top > 0 and isRow("^%.%.%.%.$", top - 1) do top = top - 1 end
    if not isRow("^rr%.%.$", top - 1) or not isRow("^rrrr$", top - 2) then
        if not source and (y1 - top < 3 or isRow("^%.%.%.%.$", top - 1)) then top = y1 end
        for x = x1 - 1, x2 + 2 do
            wanted[tools.key(x, top)] = "."
            wanted[tools.key(x, top - 1)] = "r"
            wanted[tools.key(x, top - 2)] = "r"
        end
        tools.change(map, wanted, {})
    end
    while not source and bottom < y2 + REACH and isRow("^%.%.%.%.$", bottom + 1) do bottom = bottom + 1 end
    if not source and not isRow("^%.%.[lr][lr]$", bottom + 1) then bottom = y2 end
    if not isRow("^%.%.ll$", bottom + 1) then
        local painted
        wanted, painted = {}, {}
        tools.markPit(map, wanted, painted, "l", x1, x2, bottom + 1)
        tools.change(map, wanted, painted)
        if not isRow("^%.%.ll$", bottom + 1) then bottom = bottom + 1 end
    end
    if not isRow("^rr%.%.$", top - 1) or not isRow("^%.%.ll$", bottom + 1) or source and source ~= top - 2 then return false end
    for x = x1, x2 do if map.get(x, top - 2) == DEATH then return false end end -- what kills under another lake
    for x = x1, x2 do
        for y = top - 1, bottom + 1 do tools.put(map, x, y, "W") end
        tools.put(map, x, top - 2, "S")
    end
    tools.finishLines(map)
    for x = x1, x2 do
        for y = top - 1, bottom + 1 do
            if letter(x, y) ~= "W" then return false end
        end
        if letter(x, top - 2) ~= "S" then return false end
    end
end

local function fall(tools, map, x1, y1, x2, y2, removing)
    if removing then return tools.remove(map, x1, y1, x2, y2, "SW") end
    local first -- of the places without lava beside each other
    for x = x1, x2 + 1 do
        local isFree = x <= x2 and tools.letter(map, x, y1) ~= "W"
        if first and not isFree and pour(tools, map, first, y1, x - 1, y2) == false then return false end
        first = isFree and (first or x) or nil
    end
end

-- For selecting: it goes from one place under a rock and above a lake to another.
local function findFall(parts, map, x, y) return (parts.joined(map, x, y, "SW", nil, 200)) end
local function fallAgain(parts, map, left, _, right, _, found)
    local tools, y = parts.tools, math.floor((found.y1 + found.y2) / 2)
    tools.finishLines(map) -- the lake without it
    local at, top, bottom = tools.reader(map), y, y
    local function isRow(corners, row)
        for x = left, right do
            if tools.cornersOf(at, x, row) ~= corners or not tools.isEmpty(map, x, row) then return false end
        end
        return true
    end
    if right == left or not isRow("....", y) then return end
    while isRow("....", top - 1) do top = top - 1 end
    while isRow("....", bottom + 1) do bottom = bottom + 1 end
    if isRow("rr..", top - 1) and isRow("rrrr", top - 2) and isRow("..ll", bottom + 1) then fall(tools, map, left, y, right, y) end
end

return include("brushes") {
    terrain = {
        floors = { l = { walls = true, depth = 3, firm = 2 } }, -- a lake of lava
        tiles = {
            ["...r"] = { 1 }, ["..rr"] = { 2 }, ["..r."] = { 3 },
            [".r.r"] = { 4 }, ["r.r."] = { 8 },
            [".r.."] = { 14 }, ["rr.."] = { 38 }, ["r..."] = { 18 },
            [".rrr"] = { 26 }, ["r.rr"] = { 24 }, ["rrr."] = { 63 }, ["rr.r"] = { 64 },
            ["rrrr"] = {
                { "^rl", DEATH }, { "^ll", DEATH }, { "^lr", DEATH },
                { "^..<.*", 5 }, { "^..>.*", 7 }, { "^..", 6 }, { "^r.", 5 }, { "^.r", 7 }, 10,
            },
            ["r.rl"] = { 61 }, ["..ll"] = { 43, 47 }, [".rlr"] = { 60 },
            ["rlrr"] = { 45 }, ["llrr"] = { 45 }, ["lrrr"] = { 45 },
        },
        also = {
            ["..rr"] = { 57 }, [".r.r"] = { 66 }, ["r.r."] = { 62 }, ["rr.."] = { 55, 39 }, ["rrrr"] = { { "^!!", 36, 37 }, { "^r!", 35 } },
        },
    },
    things = {
        letters = { S = { 49, 48, 50 }, W = { 41, 40, 42, 51, 52, 54, 44, 46 } },
        corners = { S = "rrrr rr..", W = { [51] = "rr..", [52] = "rr..", [54] = "rr.r", [44] = "..ll", [46] = "..ll", [41] = "????" } },
        draw = draw, complete = finish, prepare = prepare,
        structures = { { brush = "Falling lava", letters = "SW", cells = findFall, sides = "lr", moves = "x", build = fallAgain, always = true, adapts = true } },
    },
    -- The surface of a lake of lava.
    objects = {
        { logic = "GooCoverup", x = 0, y = 149, z = 0, imageSets = { [61] = "LEVEL_COVERLEFT" } },
        { logic = "GooCoverup", x = 32, y = 149, z = 0, imageSets = function(get, x, y)
            local tile = get(x, y)
            local isUnderFall = (tile == 41 or tile == 45) and get(x - 1, y) == 44
            return (tile == 43 or tile == 44 or tile == 46 or tile == 47 or isUnderFall) and "LEVEL_COVERMIDDLE" or nil
        end },
        { logic = "GooCoverup", x = 64, y = 149, z = 0, imageSets = { [60] = "LEVEL_COVERIGHT" } }, -- that's its name
    },
    brushes = {
        { name = "Rock", name_PL = "Skała", icon = 10, fill = "r", decorations = { "LEVEL_COLUMN", "LEVEL_GROUNDTORCH" } },
        { name = "Lava", name_PL = "Lawa", icon = 43, pit = "l" },
        { name = "Falling lava", name_PL = "Spadająca lawa", icon = 41, place = fall },
        { name = "Ladder", name_PL = "Drabina", icon = 58, line = { 65, 58, 59 } },
        { name = "Face in a ceiling", name_PL = "Twarz w suficie", icon = 55, stamp = { { 55 } }, exact = true },
        { name = "Grate in a floor", name_PL = "Krata w podłodze", icon = 57, stamp = { { 57 } }, exact = true },
        { name = "Ring on the right", name_PL = "Obręcz po prawej", icon = 62, stamp = { { 62 } }, exact = true },
        { name = "Ring on the left", name_PL = "Obręcz po lewej", icon = 66, stamp = { { 66 } }, exact = true },
    },
}
