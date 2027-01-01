-- Brushes of level 11. brush/README.md describes the fields.

-- A waterfall: T is where it begins, in the wall under a ceiling, F the water, G where it falls on a floor and C where it falls
-- on crystals.
local LONGEST = 60
local NEAR = 3 -- how far below the place where it was moved a waterfall can begin
local draw = {}
local function pick(near, letter, first, middle, last)
    return near(-1, 0) ~= letter and first or near(1, 0) ~= letter and last or middle
end
function draw.T(near)
    if near(0, 1) ~= "F" or near(-1, 0) ~= "T" and near(1, 0) ~= "T" then return end
    return pick(near, "T", 102, 103, 104)
end
function draw.F() return 105 end
function draw.G(near) return near(0, -1) == "F" and pick(near, "G", 108, 109, 110) or nil end
function draw.C(near, tile)
    local below = tile(0, 1)
    return near(0, -1) == "F" and below >= 117 and below <= 119 and 152 or nil
end

local function isOpen(letter) return letter == "." or letter == "w" end
-- Water covers crystals and cracks in the wall.
local function isEmpty(tools, map, x, y) return tools.isEmpty(map, x, y) or tools.isInWall(map, x, y) end

-- Where water that falls from a place ends: the row and the letter of its end, or nil when there's something in the way.
local function findEnd(tools, map, at, x, y)
    for row = y, y + LONGEST do
        local corners = tools.cornersOf(at, x, row)
        if not isEmpty(tools, map, x, row) or not isOpen(corners:sub(1, 1)) or not isOpen(corners:sub(2, 2)) then return end
        if corners:sub(3, 4) == "rr" then return row, "G" end
        if not isOpen(corners:sub(3, 3)) or not isOpen(corners:sub(4, 4)) then return end
        if at(x, row + 2) == "s" and at(x + 1, row + 2) == "s" then return row, "C" end
    end
end

-- The water gets longer when a floor under it is gone, and shorter when there's a new one.
local function flow(tools, map, x, y)
    for row = y, y + 1 do
        if tools.letter(map, x, row) == "F" and not ("TF"):find(tools.letter(map, x, row - 1), 1, true) then
            tools.removeWhole(map, x, row, true)
        end
    end
    for row = y - 1, y do
        if tools.letter(map, x, row) == "F" and not ("FGC"):find(tools.letter(map, x, row + 1), 1, true) then
            local last, letter = findEnd(tools, map, tools.reader(map), x, row + 1)
            if not last then return tools.removeWhole(map, x, row, true) end
            for i = row + 1, last - 1 do map.set(x, i, 105) end
            map.set(x, last, letter == "G" and 109 or 152)
        end
    end
end

-- With `isMoved` it begins exactly where it was put, or right below a ceiling that is there.
local function waterfall(tools, map, x1, y1, x2, y2, removing, isMoved)
    if removing then
        for y = y1, y2 do
            for x = x1, x2 do tools.removeWhole(map, x, y) end
        end
        return tools.finishLines(map)
    end
    if x2 - x1 < 2 then x1, x2 = math.floor((x1 + x2) / 2) - 1, math.floor((x1 + x2) / 2) + 1 end
    local at = tools.reader(map)
    local function isFree(x, y)
        local corners = tools.cornersOf(at, x, y)
        if not isEmpty(tools, map, x, y) then return false end
        for i = 1, 4 do if not isOpen(corners:sub(i, i)) then return false end end
        return true
    end
    -- It begins under the lowest ceiling, or where it was painted if there's none.
    local top
    for x = x1, x2 do
        local y = y1
        while isMoved and y < y1 + NEAR and not isFree(x, y) do y = y + 1 end
        if not isFree(x, y) or not isMoved and not tools.isAllowed(map.plane, x, y) then return end
        while not isMoved and y1 - y < LONGEST and isFree(x, y - 1) do y = y - 1 end
        local hasCeiling = isMoved or at(x, y - 1) == "r" and at(x + 1, y - 1) == "r"
        top = math.max(top or 0, hasCeiling and y or 0)
    end
    if top == 0 then top = y1 end
    local ends, wanted, painted = {}, {}, {}
    for x = x1, x2 do
        local last, letter = findEnd(tools, map, at, x, top + 1)
        if not last or last < top + 2 then return end
        ends[x] = { last, letter }
        for y = top, last do painted[tools.key(x, y)] = true end
        -- There's some wall between two of them.
        for column = x - 1, x + 1, 2 do
            for y = top, last do if ("TFGC"):find(tools.letter(map, column, y), 1, true) then return end end
        end
    end
    for x = x1, x2 + 1 do
        wanted[tools.key(x, top)], wanted[tools.key(x, top + 1)] = "w", "w"
    end
    tools.change(map, wanted, painted)
    for x = x1, x2 do
        map.set(x, top, 103)
        for y = top + 1, ends[x][1] - 1 do map.set(x, y, 105) end
        map.set(x, ends[x][1], ends[x][2] == "G" and 109 or 152)
    end
    tools.finishLines(map)
    return top
end

-- All of a waterfall, for selecting. It always falls down to the nearest floor.
local function findWaterfall(tools, map, x, y)
    local function has(column, row, letters) return letters:find(tools.letter(map, column, row), 1, true) ~= nil end
    if not has(x, y, "TFGC") then return end
    local x1, y1, x2, y2 = x, y, x, y
    while has(x1 - 1, y, "TFGC") do x1 = x1 - 1 end
    while has(x2 + 1, y, "TFGC") do x2 = x2 + 1 end
    while has(x, y1 - 1, "TF") do y1 = y1 - 1 end
    for column = x1, x2 do
        while has(column, y2 + 1, "FGC") do y2 = y2 + 1 end
    end
    -- One that comes right out of a rock can only be removed.
    local isWhole = has(x1, y1, "T")
    local found = {
        x1 = x1, y1 = y1, x2 = x2, y2 = y2, sides = isWhole and "lrt" or "", moves = isWhole and "xy" or "",
        adapts = true, stays = true,
    }
    function found.has(column, row) return has(column, row, "TFGC") end
    -- A piece of the wall that is there only for the beginning of the water goes along.
    function found.remove()
        waterfall(tools, map, x1, y1, x2, y2, true)
        local at, wanted = tools.reader(map), {}
        for column = x1 - 1, x2 + 2 do
            for row = y1 - 1, y1 + 2 do
                local isOwn = column >= x1 and column <= x2 + 1 and (row == y1 or row == y1 + 1)
                if (at(column, row) == "w") ~= isOwn then return end
                if isOwn then wanted[tools.key(column, row)] = "." end
            end
        end
        tools.change(map, wanted, {})
        tools.finishLines(map)
    end
    function found.draw(left, top, right)
        found.remove()
        top = right - left >= 2 and waterfall(tools, map, left, top, right, top, false, true)
        if not top then return false end
        return math.floor((left + right) / 2), top
    end
    return found
end

-- A stroke that begins next to a waterfall makes that one wider or higher. Otherwise it begins under a ceiling like after a click, as
-- long as the mouse stays in its row.
local function paintWaterfall(tools, map, x1, y1, x2, y2, removing, isArea)
    local press = not removing and map.press
    for _, row in ipairs(press and { 0, 1, -1 } or {}) do
        for _, side in ipairs({ 0, -1, 1, -2, 2 }) do
            local found = findWaterfall(tools, map, press[1] + side, press[2] + row)
            if found and found.sides ~= "" then
                local top = y1 < found.y1 - 1 and y1 or found.y1
                return found.draw(math.min(x1, found.x1), top, math.max(x2, found.x2))
            end
        end
    end
    if press and y2 - y1 < 2 then y1, isArea = press[2], false end
    return waterfall(tools, map, x1, y1, x2, y2, removing, isArea)
end

-- Objects: what moves in a waterfall and the water over crystals.
local function isWater(tile) return tile >= 102 and tile <= 105 end
local function atSide(image, dx, isEnd)
    return function(get, x, y)
        if get(x, y) ~= 105 or get(x + dx, y) == 105 or (get(x, y + 1) == 152) ~= isEnd then return end
        return image
    end
end
local fall, water, cover = "BehindAniCandy", "AniCycle", "LEVEL_WATERCOVER"
local objects = {
    { logic = fall, x = 16, y = 52, z = 500, imageSets = { [102] = "LEVEL_FALLTOPLEFT" } },
    { logic = fall, x = 0, y = 52, z = 500, imageSets = { [103] = "LEVEL_FALLTOP", [104] = "LEVEL_FALLTOP" } },
    { logic = fall, x = 48, y = 52, z = 500, imageSets = { [104] = "LEVEL_FALLTOPRIGHT" } },
    { logic = fall, x = 16, y = 40, z = 500, imageSets = atSide("LEVEL_FALLLEFT", -1, false) },
    { logic = fall, x = 48, y = 40, z = 500, imageSets = atSide("LEVEL_FALLRIGHT2", 1, false) },
    { logic = fall, x = 16, y = 13, z = 490, imageSets = atSide("LEVEL_FALLLEFT", -1, true) },
    { logic = fall, x = 48, y = 13, z = 490, imageSets = atSide("LEVEL_FALLRIGHT2", 1, true) },
    { logic = fall, x = 32, y = 32, z = 500, imageSets = function(get, x, y)
        return get(x, y) == 105 and get(x - 1, y) == 105 and get(x + 1, y) == 105 and (x * 7 + y * 3) % 5 == 0
            and "LEVEL_FALLCURRENT2" or nil
    end },
    { logic = fall, x = 40, y = -36, z = 1000, near = 16, imageSets = {
        [108] = "LEVEL_FALLBUBBLES", [110] = "LEVEL_FALLBUBBLES",
    } },
    { logic = fall, x = 40, y = -36, z = 1000, near = 16, imageSets = function(get, x, y)
        return get(x, y) == 152 and (get(x - 1, y) ~= 152 or get(x + 1, y) ~= 152) and "LEVEL_FALLBUBBLES" or nil
    end },
    { logic = water, x = 30, y = -32, z = 1000, near = 14, imageSets = {
        [111] = "LEVEL_WATERTOPLEFT", [114] = "LEVEL_WATERTOPLEFT", [113] = "LEVEL_WATERTOPRIGHT", [116] = "LEVEL_WATERTOPRIGHT",
        [112] = "LEVEL_WATERTOPMIDDLE", [115] = "LEVEL_WATERTOPMIDDLE", [152] = "LEVEL_WATERTOPMIDDLE",
    } },
    { logic = water, x = -4, y = 4, z = 5000, near = 14, imageSets = {
        [117] = cover .. 3, [118] = cover .. 2, [119] = cover .. 2,
    } },
    { logic = water, x = 60, y = 4, z = 5000, near = 14, imageSets = { [119] = cover .. 1 } },
}

-- Planks that break, between rocks or in the air.
local planks = include("planks") {
    gap = 39, from = {}, to = {}, x = 32, y = 88, z = 0, icon = 120,
    left = { ["..r."] = { { -1, 0, 120 }, { -1, 1, 124 } }, ["r.r."] = {} },
    right = { ["...r"] = { { 1, 0, 123 }, { 1, 1, 127 } }, [".r.r"] = {} },
    examples = { { { 120, 39, 39, 123 }, { 124, -9, -9, 127 } }, { { 39, 39 } } },
}
objects[#objects + 1] = planks.objects

return include("brushes") {
    terrain = {
        open = "w", -- the wall in the background
        floors = { s = { walls = true, tall = true } }, -- crystals
        least = { thin = true },
        tiles = {
            ["...."] = { { "_ss", 115 }, -2 },
            ["rrrr"] = {
                { "<!!^!!", 10 }, { ">!!^!!", 16 }, { "<!!_!!", 23 }, { ">!!_!!", 25 }, { "<!!|r*", 23 }, { ">!!|*r", 25 },
                { "<!!", 19 }, { ">!!", 20 }, { "<!r", 27 }, { ">!r", 31 }, { "<r!", 15 }, { ">r!", 11 }, 33,
            },
            ["...r"] = { 1 }, [".w.r"] = { 1 }, ["***r"] = { 40 },
            ["..r."] = { 8 }, ["w.r."] = { 8 }, ["**r*"] = { 47 },
            ["..rr"] = { { "<!!", 2 }, { ">!!", 7 }, 3, 4, 5, 6 },
            ["**rr"] = { { "<!!", 41 }, { ">!!", 46 }, 42, 43, 44, 45 },
            [".r.r"] = { { "_sr", 116 }, { "_!!", 32 }, { "^!!", 9 }, { "_rr", 22 }, 18 },
            ["*r*r"] = { { "_sr", 113 }, { "_!!", 72 }, { "^!!", 48 }, { "_rr", 61 }, 57 },
            ["r.r."] = { { "_rs", 114 }, { "_!!", 34 }, { "^!!", 17 }, { "_rr", 24 }, 21 },
            ["r*r*"] = { { "_rs", 111 }, { "_!!", 74 }, { "^!!", 56 }, { "_rr", 63 }, 60 },
            [".r.."] = { 35 }, ["*r**"] = { 75 },
            ["rr.."] = { { "<!!", 36 }, { ">!!", 37 }, 13 },
            ["rr**"] = { { "<!!", 76 }, { ">!!", 77 }, 52 },
            ["r..."] = { 38 }, ["r***"] = { 78 },
            [".rrr"] = { 26 }, ["wrrr"] = { 65 }, ["r.rr"] = { 29 }, ["rwrr"] = { 68 },
            ["rrr."] = { 12 }, ["rrrw"] = { 51 }, ["rr.r"] = { 14 }, ["rrwr"] = { 53 },
            -- the wall against the air
            ["wwww"] = { { "_ss", 112 }, 86 },
            ["...w"] = { 80 }, ["..ww"] = { { "<rr", 136 }, { ">rr", 135 }, 81 }, ["..w."] = { 84 },
            [".w.w"] = { { "_ss", 112 }, { "_*r", 139 }, 85 }, ["w.w."] = { { "_ss", 112 }, { "_r*", 140 }, 87 },
            [".w.."] = { 88 }, ["ww.."] = { { "<*r", 142 }, { ">*r", 141 }, 92 }, ["w..."] = { 91 },
            [".www"] = { 82 }, ["w.ww"] = { 83 },
            ["ww.w"] = { { "_*r", 141 }, { "<rr", 137 }, 89 }, ["www."] = { { "_r*", 142 }, { ">rr", 138 }, 90 },
            -- crystals at the bottom of a pit
            ["r*rs"] = { 117 }, ["**ss"] = { 118 }, ["*rsr"] = { 119 },
        },
        also = {
            rrrr = {
                143, 144, 145, 146, 147, { "<!!", 62 }, { ">!!", 64 }, { "<!!_!!", 49 }, { ">!!_!!", 59 },
                { "<r!", 54 }, { ">r!", 50 }, { "<!r", 66 }, { ">!r", 67, 70 },
            },
            wwww = { { "_rr", 79 }, 148 }, ["wwrr"] = { 69 },
            -- a corner that takes two rows
            ["..r."] = { { "_r!", 120 } }, ["...r"] = { { "_!r", 123 } }, ["r.r."] = { { "^!!", 124 } }, [".r.r"] = { { "^!!", 127 } },
            ["wrwr"] = { 126 },
        },
    },
    things = {
        letters = { T = { 103, 102, 104 }, F = { 105 }, G = { 109, 108, 110 }, C = { 152 } },
        corners = { T = "wwww", F = "????", G = "??rr", C = "????" },
        draw = draw, whole = "TFGC", complete = flow,
    },
    objects = objects,
    brushes = {
        { name = "Rock", name_PL = "Skała", icon = 33, fill = "r",
            decorations = { "LEVEL_CRYSTALIGHT", "LEVEL_WATERPUDDLE" } },
        { name = "Wall in the background", name_PL = "Ściana w tle", icon = 86, fill = "w" },
        { name = "Sharp crystals", name_PL = "Ostre kryształy", icon = 118, pit = "s" },
        { name = "Large crystal", name_PL = "Duży kryształ", icon = 143, stamp = { { 143, 144 }, { 145, 146 } } },
        { name = "Crystal in a rock", name_PL = "Kryształ w skale", icon = 147, stamp = { { 147 } }, exact = true },
        { name = "Crystal in the wall", name_PL = "Kryształ w ścianie", icon = 148, stamp = { { 148 } }, exact = true },
        { name = "Vein of crystals", name_PL = "Żyła kryształów", icon = 150,
            line = { across = true, on = { w = { 149, 150, 151 } } } },
        { name = "Crack in the wall", name_PL = "Pęknięcie w ścianie", icon = 100,
            line = { across = true, on = { w = { 99, 100, 101 } } } },
        { name = "Waterfall", name_PL = "Wodospad", icon = 103, place = paintWaterfall, find = findWaterfall },
        { name = "Stone pillar", name_PL = "Kamienny słup", icon = 128, line = { 128, 129, 130, foot = {
            [2] = 131, [3] = 131, [4] = 131, [5] = 131, [6] = 131, [7] = 131,
            [41] = 131, [42] = 131, [43] = 131, [44] = 131, [45] = 131, [46] = 131,
        } } },
        planks.brush,
        { name = "Ladder", name_PL = "Drabina", icon = 95, line = { 93, 95, 97, on = { w = { 94, 96, 98 } } } },
    },
    varied = { planks.varied },
}
