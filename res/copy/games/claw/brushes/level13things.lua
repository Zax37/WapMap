-- What stands on the rocks of level 13, and the sea at its end. Letters of these things:
--   B one half of a bush, M the trunk of a palm between them, L leaves above, T leaves with a trunk, P the trunk of a palm,
--   S and s stones on the left and on the right, O the sea, I the sand.

local abs, floor, max, min = math.abs, math.floor, math.max, math.min
local letters = {
    B = { 18, 19, 20, 22, 23, 24, 25, 28, 29, 153, 154, 157, 158, 159, 160, 162, 163 }, M = { 26, 161 },
    L = { 7, 8, 15, 16, 142, 143, 150, 151 }, T = { 9, 10, 13, 145, 146, 147, 148, 149 }, P = { 4, 3, 1, 138, 140, 141 },
    S = { 17, 152 }, s = { 30, 165 }, O = { 254 }, I = { 241, 240, 252, 253 },
}
local wall = {} -- tiles that are in front of the wall in the background
for tile = 138, 165 do wall[tile] = "wwww" end

local ALL = "BMLTPSs"
local function isBush(letter) return letter == "B" or letter == "M" end
-- Is it in front of the wall? Not all of it has to be, because original maps have palms in niches as narrow as their bushes.
local function isOnWall(corner)
    local isAny = false
    for i = 0, 3 do
        local letter = corner(i % 2, floor(i / 2))
        if letter == "." then return false end
        isAny = isAny or letter == "w"
    end
    return isAny
end

-- Which half of a bush is in the row `dy`: "L", "R", or "M".
local function findHalf(near, dy)
    local first, half = 0, "L"
    while isBush(near(first - 1, dy)) do first = first - 1 end
    for x = first, -1 do half = (near(x, dy) == "M" or half == "L") and "R" or "L" end
    return near(0, dy) == "M" and "M" or half, first == 0
end

local function drawLeaves(near, corner, isTrunk)
    if not isBush(near(0, 1)) then return end
    local half, wall = findHalf(near, 1), isOnWall(corner)
    if isTrunk then
        if half == "M" then return wall and 149 or 9 end
        if half == "L" then return wall and { 145, 147, usual = 145 } or 10 end
        return wall and { 146, 148, usual = 146 } or 13
    end
    if half == "R" then return wall and { 143, 151, usual = 143 } or { 8, 16, usual = 8 } end
    return wall and { 142, 150, usual = 142 } or { 7, 15, usual = 7 }
end

local TRUNKS = { -- which ones go with leaves below
    [9] = { 4, 3, usual = 4 }, [10] = { 4, 3, 1, usual = 4 }, [13] = { 4, 1, usual = 4 },
    [145] = { 138, usual = 138 }, [146] = { 138, 140, usual = 138 }, [147] = { 140, usual = 140 }, [148] = { 141, usual = 141 },
    [149] = { 141, usual = 141 },
}

-- Original maps have palms whose trunk above the leaves is made of objects.
local draw = {}
function draw.L(near, tile, corner) return drawLeaves(near, corner, near(0, -1) == "P") end
function draw.T(near, tile, corner) return drawLeaves(near, corner, true) end
-- Is there water or a rock right below? A stone can lie at the end of a rock, and one half of a bush can hang over it.
local function isSolid(letter) return letter ~= "." and letter ~= "w" end
local function isSupported(corner, isFirst, isLast)
    return (isSolid(corner(0, 2)) or isFirst) and (isSolid(corner(1, 2)) or isLast) and not (isFirst and isLast)
end
local function canLie(corner) return isSolid(corner(0, 2)) or isSolid(corner(1, 2)) end
function draw.B(near, tile, corner)
    local half, isFirst = findHalf(near, 0)
    local isLast, wall, palm = not isBush(near(1, 0)), isOnWall(corner), near(0, -1) == "T"
    if not isSupported(corner, isFirst, isLast) then return end
    if half == "L" then
        if isLast then return end
        if isFirst and near(-1, 0) ~= "S" then
            if wall then return palm and 157 or 154 end
            return palm and { 22, 24, usual = 22 } or { 18, 19, usual = 18 }
        end
        if wall then return { 153, 159, 162, usual = 153 } end
        return palm and { 24, 18, usual = 24 } or { 18, 24, usual = 18 }
    end
    if isLast and near(1, 0) ~= "s" then
        if wall then return { 163, 160, usual = 163 } end
        return palm and { 25, 20, usual = 25 } or { 20, 28, 25, usual = 20 }
    end
    return wall and 158 or { 20, 23, 29, usual = 20 }
end
function draw.M(near, tile, corner)
    if not isSupported(corner) then return end
    if not isBush(near(-1, 0)) or not isBush(near(1, 0)) then return 18 end
    return isOnWall(corner) and 161 or 26
end
function draw.P(near, tile)
    local below = near(0, 1)
    if below == "P" then return tile(0, 1) end
    if below ~= "T" and below ~= "L" then return end
    return TRUNKS[tile(0, 1)] or { 4, 3, 1, 138, 140, 141, usual = 4 }
end
function draw.S(near, tile, corner) return near(1, 0) == "B" and canLie(corner) and (isOnWall(corner) and 152 or 17) or nil end
function draw.s(near, tile, corner) return near(-1, 0) == "B" and canLie(corner) and (isOnWall(corner) and 165 or 30) or nil end

-- Is there room for a bush, or for anything else that stands there?
local function isFree(tools, map, at, x, y)
    local corners = tools.cornersOf(at, x, y)
    if corners ~= "...." and corners ~= "wwww" then return false end
    return tools.isEmpty(map, x, y) or ("LTSs"):find(tools.letter(map, x, y), 1, true) ~= nil
end

-- Bushes from x1 to x2 with their lower row in y. They come in pairs, so there may be one more.
local function plant(tools, map, x1, x2, y)
    local at = tools.reader(map)
    local function letter(x, row) return tools.letter(map, x, row) end
    local function fits(x)
        return isBush(letter(x, y)) or isFree(tools, map, at, x, y) and isFree(tools, map, at, x, y - 1)
    end
    while x1 <= x2 and not fits(x1) do x1 = x1 + 1 end
    for x = x1, x2 do if not fits(x) then x2 = x - 1 break end end
    if x1 > x2 then return end
    local first, last, count = x1, x2, 0
    while isBush(letter(first - 1, y)) do first = first - 1 end
    while isBush(letter(last + 1, y)) do last = last + 1 end
    for x = first, last do if letter(x, y) ~= "M" then count = count + 1 end end
    if count % 2 == 1 then
        if fits(last + 1) then
            x2 = last + 1
            while isBush(letter(x2 + 1, y)) do x2 = x2 + 1 end
        elseif fits(first - 1) then
            x1 = first - 1
            while isBush(letter(x1 - 1, y)) do x1 = x1 - 1 end
        end
        first, last = min(first, x1), max(last, x2)
    end
    for x = first, last do
        if not isBush(letter(x, y)) then tools.put(map, x, y, "B") end
        if letter(x, y - 1) ~= "L" and letter(x, y - 1) ~= "T" then tools.put(map, x, y - 1, "L") end
    end
    -- Stones lie on the ground at both ends.
    if isFree(tools, map, at, first - 1, y) and tools.isGround(map, at, first - 1, y + 1) then tools.put(map, first - 1, y, "S") end
    if isFree(tools, map, at, last + 1, y) and tools.isGround(map, at, last + 1, y + 1) then tools.put(map, last + 1, y, "s") end
end

-- Without a palm between them two bushes stand next to each other.
local function finishTrunk(tools, map, x, y)
    if tools.letter(map, x, y) ~= "M" or tools.letter(map, x, y - 1) == "T" and tools.letter(map, x, y - 2) == "P" then return end
    tools.put(map, x, y, "B")
    plant(tools, map, x, x, y)
end

-- The edge of water is unfinished without bushes in front of it, so they are there from the beginning. When they are erased,
-- the water below them goes too, and in a cave that it goes through there's a cave again.
local function finishWater(tools, map, x, row)
    local tile, before = map.get(x, row), tools.letter({ get = map.original }, x, row - 1)
    if tile ~= 34 and tile ~= 35 or isBush(tools.letter(map, x, row - 1)) then return end
    if map.erasing and isBush(before) then
        local at, wanted = tools.reader(map), {}
        -- What is beside the water in row y?
        local function side(column, y, step)
            while at(column, y) == "a" and tools.isAllowed(map.plane, column, y) do column = column + step end
            return at(column, y)
        end
        for column = x, x + 1 do
            local y, isInCave = row + 1, false
            while y <= map.height and at(column, y) == "a" do
                local isCave = side(column, y, -1) == "c" and side(column, y, 1) == "c"
                if isInCave and not isCave then break end -- it's the water at the bottom of the cave
                wanted[tools.key(column, y)] = isCave and "c" or "r"
                y, isInCave = y + 1, isCave
            end
        end
        return tools.change(map, wanted, {}, true)
    end
    local first, last = x, x
    while map.get(first - 1, row) == 34 or map.get(first - 1, row) == 35 do first = first - 1 end
    while map.get(last + 1, row) == 34 or map.get(last + 1, row) == 35 do last = last + 1 end
    plant(tools, map, first, last, row - 1)
end

local function bushes(tools, map, x1, y1, x2, y2, removing)
    if removing then return tools.remove(map, x1, y1, x2, y2, ALL) end
    local from, row
    for x = x1, x2 + 1 do
        local ground = x <= x2 and tools.isAllowed(map.plane, x, y2) and tools.findGround(map, x, y2, ALL) or nil
        if from and ground ~= row then
            plant(tools, map, from, x - 1, row)
            from = nil
        end
        if ground and not from then from, row = x, ground end
    end
    tools.finishLines(map)
end

-- A palm grows out of bushes.
local function palm(tools, map, x1, y1, x2, y2, removing)
    if removing then return tools.remove(map, x1, y1, x2, y2, "P") end
    local function letter(x, y) return tools.letter(map, x, y) end
    local x, y = floor((x1 + x2) / 2), y1
    if not tools.isAllowed(map.plane, x, y) then return end
    local at, ground = tools.reader(map), y2
    while ground < map.height and not isBush(letter(x, ground)) and tools.findGround(map, x, ground, ALL) ~= ground do
        if not isFree(tools, map, at, x, ground) and letter(x, ground) ~= "P" or ground - y2 > 14 then return end
        ground = ground + 1
    end
    y = min(y, ground - 2)
    for row = y, ground - 2 do
        if not isFree(tools, map, at, x, row) and letter(x, row) ~= "P" then return end
    end
    if not isBush(letter(x, ground)) then
        plant(tools, map, x - 1, x, ground)
        plant(tools, map, x + 1, x + 1, ground)
        if not isBush(letter(x, ground)) then return end
    end
    for row = y, ground - 2 do if letter(x, row) ~= "P" then tools.put(map, x, row, "P") end end
    tools.put(map, x, ground - 1, "T")
    tools.finishLines(map)
end

-- The crown of a palm is made of objects.
local function crown(imageSet)
    local isTrunk = { [1] = true, [3] = true, [4] = true, [138] = true, [140] = true, [141] = true }
    return function(get, x, y) return isTrunk[get(x, y)] and not isTrunk[get(x, y - 1)] and imageSet or nil end
end

-- For selecting: bushes that stand next to each other, with the stones at their ends and the palms that grow out of them.
local function findBushes(parts, map, x, y)
    local function letter(i, j) return parts.tools.letter(map, i, j) end
    local own, at = letter(x, y), parts.tools.reader(map)
    if own == "L" or own == "T" then y = y + 1 end
    if own == "S" or own == "s" then x = isBush(letter(x + 1, y)) and own == "S" and x + 1 or x - 1 end
    if not isBush(letter(x, y)) then return end
    local x1, x2 = parts.row(map, x, y, "BM")
    local cells, others, isWet = {}, {}, false
    for i = x1, x2 do
        for row = y, y - 1, -1 do cells[#cells + 1] = { i, row } end
        local row = y - 2
        while letter(i, row) == "P" do
            others[#others + 1] = { i, row }
            row = row - 1
        end
        isWet = isWet or at(i, y + 2) == "a"
    end
    -- Stones, but not those of other bushes.
    if parts.has("Ss", letter(x1 - 1, y)) and not (letter(x1 - 1, y) == "s" and isBush(letter(x1 - 2, y))) then cells[#cells + 1] = { x1 - 1, y } end
    if parts.has("Ss", letter(x2 + 1, y)) and not (letter(x2 + 1, y) == "S" and isBush(letter(x2 + 2, y))) then cells[#cells + 1] = { x2 + 1, y } end
    -- What stands in front of water stays there.
    return cells, others, isWet and { moves = "" } or nil
end

-- The tile of a letter that goes with what is behind, nothing when there's no room for it.
local function findRoom(parts, map, at, x, y, letter)
    if not parts.tools.isEmpty(map, x, y) then return end
    local corners = parts.tools.cornersOf(at, x, y)
    if corners ~= "...." and corners ~= "wwww" then return end
    for _, tile in ipairs(letters[letter]) do if (wall[tile] or "....") == corners then return tile end end
end

local function canStand(parts, map, left, top, found)
    local at, first, last = parts.tools.reader(map), nil, nil
    for _, cell in ipairs(found.cells) do
        if isBush(cell[4]) then first, last = min(first or cell[1], cell[1]), max(last or cell[1], cell[1]) end
    end
    for x = first, last + 1 do
        if x > first and x <= last and not isSolid(at(x + left - found.x1, top + found.y2 - found.y1 + 2)) then return false end
    end
    return true
end

-- Bushes in another size: they come in pairs, stones stay at the ends, and palms where they are. All of the water below stays covered.
local function stretchBushes(parts, map, left, top, right, bottom, found)
    local at, old, x1, x2 = parts.tools.reader(map), {}, nil, nil
    for _, cell in ipairs(found.all) do
        old[parts.tools.key(cell[1], cell[2])] = cell
        if isBush(cell[4]) then x1, x2 = min(x1 or cell[1], cell[1]), max(x2 or cell[1], cell[1]) end
    end
    local first, last = left + x1 - found.x1, right + x2 - found.x2
    for x = x1, x2 do if (x < first or x > last) and (at(x, bottom + 2) == "a" or at(x + 1, bottom + 2) == "a") then return end end
    local cells, count = {}, 0
    for x = first, last do
        local isTrunk = (old[parts.tools.key(x, bottom)] or {})[4] == "M"
        if not isTrunk then count = count + 1 end
        cells[#cells + 1] = { x, bottom, letters[isTrunk and "M" or "B"][1], isTrunk and "M" or "B" }
        local row, above = top, old[parts.tools.key(x, top)]
        repeat
            local letter = above and above[4] or "L"
            if letters[letter] then cells[#cells + 1] = { x, row, letters[letter][1], letter } end -- a rock can be right above them
            row = row - 1
            above = old[parts.tools.key(x, row)]
        until not above
    end
    if count % 2 == 1 or count == 0 then return end
    if first > left then cells[#cells + 1] = { left, bottom, letters.S[1], "S" } end
    if last < right then cells[#cells + 1] = { right, bottom, letters.s[1], "s" } end
    return cells
end

-- A palm: its trunk and the leaves around it.
local function findPalm(parts, map, x, y)
    local _, last = parts.column(map, x, y, "P")
    if parts.tools.letter(map, x, y) == "T" then last = y - 1 end
    if parts.tools.letter(map, x, last) ~= "P" or parts.tools.letter(map, x, last + 1) ~= "T" then return end
    local cells = {}
    for row = parts.column(map, x, last, "P"), last + 1 do cells[#cells + 1] = { x, row } end
    return cells
end
-- It stands in the bushes or on the ground that is the nearest to where it was dragged, and falls when there's none. Its height stays.
local function buildPalm(parts, map, left, top, right, bottom, found)
    local tools, isMoved = parts.tools, bottom - top == found.y2 - found.y1
    local at, ground = tools.reader(map), nil
    for far = isMoved and -3 or 0, isMoved and 14 or 0 do
        local row = bottom + 1 + far
        local isBed = isBush(tools.letter(map, left, row)) or isFree(tools, map, at, left, row) and tools.isGround(map, at, left, row + 1)
        if isBed and (not ground or abs(far) < abs(ground - bottom - 1)) then ground = row end
    end
    if not ground or tools.letter(map, left, ground - 1) == "T" then return end -- there's another palm
    palm(tools, map, left, isMoved and ground - 1 - bottom + top or top, left, ground)
end

-- The sea is a picture that repeats. The sand goes from a rock down into it.
function draw.O() return letters.O[1] end
function draw.I(near)
    local isFirst, isLast = near(-1, 0) ~= "I", near(1, 0) ~= "I"
    if isFirst and isLast or isFirst and near(2, 0) ~= "I" or isLast and near(-2, 0) ~= "I" then return end -- it's too short
    return isFirst and 240 or isLast and 253 or near(2, 0) ~= "I" and 252 or 241
end
local function sea(tools, map, x1, y1, x2, y2, removing)
    if removing then return tools.remove(map, x1, y1, x2, y2, "O") end
    for y = y1, y2 do
        for x = x1, x2 do
            if tools.isAllowed(map.plane, x, y) and map.get(x, y) == wmEMPTY then tools.put(map, x, y, "O") end
        end
    end
    tools.finishLines(map)
end
local function sand(tools, map, x1, y1, x2, y2, removing)
    if removing then return tools.remove(map, x1, y1, x2, y2, "I") end
    local at = tools.reader(map)
    -- The beginning has the edge of a rock in it.
    local function fits(x)
        local corners = tools.cornersOf(at, x, y1)
        return tools.isAllowed(map.plane, x, y1) and (map.get(x, y1) == wmEMPTY or tools.letter(map, x, y1) == "O") and corners == "...."
    end
    for _, row in ipairs(tools.rows(map, x1, x2, y1, "I", 3, fits)) do
        for x = row[1], row[2] do tools.put(map, x, y1, "I") end
    end
    tools.finishLines(map)
end

return {
    things = {
        letters = letters,
        corners = { B = wall, M = wall, L = wall, T = wall, P = wall, S = wall, s = wall },
        draw = draw,
        complete = function(tools, map, x, y)
            for row = y, y + 1 do
                local wasTrunk = tools.letter({ get = map.original }, x, row - 1) == "P"
                if wasTrunk and tools.letter(map, x, row) == "T" and tools.letter(map, x, row - 1) ~= "P" then tools.put(map, x, row, "L") end
            end
            for row = y + 1, y + 2 do finishTrunk(tools, map, x, row) end
            for row = y, y + 1 do finishWater(tools, map, x, row) end
        end,
        structures = {
            {
                brush = "Palm", letters = "PT", cells = findPalm, sides = "t", leaves = { T = "L" }, build = buildPalm, always = true, stands = true,
                loses = "BLSs",
            },
            {
                brush = "Bushes", letters = "BMLTSs", cells = findBushes, sides = "lr", room = findRoom, fits = canStand, shape = stretchBushes,
                shortens = "Ss", stands = true, loses = "Ss",
            },
            { brush = "Sand", letters = "I", along = "x", sides = "lr" },
            { brush = "Sea", letters = "O", edges = true, largest = 200 },
        },
    },
    bushes = bushes, palm = palm, crown = crown, sea = sea, sand = sand,
}
