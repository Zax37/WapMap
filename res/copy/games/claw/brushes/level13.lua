-- Brushes of level 13. brush/README.md describes the fields.

local terrain = include("terrain")
local split, max, min = terrain.split, math.max, math.min

-- Letters of the terrain: r is the rock, w the wall in the background, c the inside of a cave, a the water.
local tiles = {
    ["...."] = { -2 },
    ["rrrr"] = {
        { "^a*", 62 }, { "^*a", 62 }, { "/a*<r*", 62 }, { "/*a>r*", 62 }, -- the deadly row under water
        { "^!!", 41 }, { "^!r", 71 }, { "^r!", 82 }, 52,
    },
    ["**rr"] = { 32 },
    ["...r"] = { 31 }, ["..r."] = { 37 }, [".r.r"] = { { "^..", 40 }, 51 }, ["r.r."] = { { "^..", 47 }, 59 },
    [".r.."] = { 105 }, ["rr.."] = { 106 }, ["r..."] = { 118 },
    [".rrr"] = { 61 }, ["r.rr"] = { 70 }, ["rrr."] = { 225 }, ["rr.r"] = { 226 },
    -- the wall in the background
    ["wwww"] = { 125 },
    ["...w"] = { 195 }, ["..ww"] = { 196 }, ["..w."] = { 197 }, [".w.w"] = { 206 }, ["w.w."] = { 207 },
    [".w.."] = { 208 }, ["ww.."] = { 209 }, ["w..."] = { 213 },
    [".www"] = { 202 }, ["w.ww"] = { 203 }, ["www."] = { 211 }, ["ww.w"] = { 210 },
    ["wwwr"] = { 167 }, ["wwrw"] = { 171 }, ["wrwr"] = { { "^ww", 173 }, 180 }, ["rwrw"] = { { "^ww", 175 }, 187 },
    ["wrww"] = { 188 }, ["rrww"] = { 189 }, ["rwww"] = { 191 },
    ["wrrr"] = { 182 }, ["rwrr"] = { 181 }, ["rrrw"] = { 227 }, ["rrwr"] = { 228 },
    -- caves; their walls look different when they go down to the water
    ["cccc"] = { 87 },
    ["cccr"] = { 222 }, ["ccrc"] = { 221 }, ["rcrr"] = { 181 }, ["crrr"] = { 182 }, ["crcr"] = { { "var", 89 }, 68 }, ["rcrc"] = { { "vra", 84 }, 64 },
    ["crcc"] = { 78 }, ["rrcc"] = { 79 }, ["rccc"] = { 75 }, ["rrrc"] = { { "vra", 73 }, 223 }, ["rrcr"] = { { "var", 80 }, 224 },
    -- water under the sky, in front of the wall, in a cave
    ["aaaa"] = { { "^..", 56 }, { "^ww", 56 }, 66 },
    ["..ra"] = { 33 }, ["..aa"] = { 34 }, ["..ar"] = { 36 }, ["wwra"] = { 192 }, ["wwaa"] = { 193 }, ["wwar"] = { 194 },
    ["rara"] = { { "^..", 54 }, { "^ww", 54 }, 65 }, ["arar"] = { { "^..", 57 }, { "^ww", 57 }, 67 },
    ["raca"] = { 63 }, ["arac"] = { 69 }, ["caca"] = { 76 }, ["acac"] = { 77 },
    ["ccaa"] = { 99 }, ["acaa"] = { 98 }, ["caaa"] = { 97 }, ["rcra"] = { { "^cc", 42 }, 94 }, ["crar"] = { 101 },
    ["rarr"] = { 109 }, ["aarr"] = { 110 }, ["arrr"] = { 114 },
}

-- Where the wall ends behind a rock, the rock is drawn as if the wall went on.
for _, corners in ipairs({
    ".wwr", "w.wr", "..wr", ".w.r", "w..r", ".wrw", "w.rw", "wwr.", "..rw", ".wr.", "w.r.", ".rw.", ".r.w", ".rww", "wrw.", "wr.w",
    "wr..", "r.w.", "r..w", "r.ww", "rw..", "rw.w", "rww.", ".rwr", "wr.r", "r.rw", "rwr.", "rr.w", "rrw.",
}) do
    tiles[corners] = tiles[corners:gsub("%.", "w")]
end

-- Shapes of caves and water that have no tiles. They are there only until `complete` below changes them.
local like = {}
for one in ("rca"):gmatch(".") do
    for two in ("rca"):gmatch(".") do
        for three in ("rca"):gmatch(".") do
            for four in ("rca"):gmatch(".") do
                local corners = one .. two .. three .. four
                local dry = corners:gsub("a", "c")
                if not tiles[corners] and dry ~= corners and dry ~= "rccr" and dry ~= "crrc" then like[corners] = dry end
            end
        end
    end
end

-- The rest of the rules. Water fills a cave or a pit from wall to wall, down to its deadly bottom, and a new cave has always some
-- water at the bottom. Rocks stick out of the water. Water under the sky is level with the ground.
local BUSHES = 3 -- how many rows of corners have to be free above water
local STUCK = 8 -- after so many rounds only rocks grow
local function complete(shape, list)
    local at, put, wanted, key, right, bottom = shape.at, shape.put, shape.wanted, shape.key, shape.right, shape.bottom
    local notes = shape.notes -- corners that were water, or have to be
    -- When there's no room for what the rules make, a rock takes the place, so that they always come to an end.
    local isStuck = shape.round > STUCK
    local seen = {}
    local function isInside(letter) return letter == "c" or letter == "a" end

    -- A row of corners around (x, y) for which `test` is true.
    local function findRow(x, y, test)
        local x1, x2 = x, x
        while x1 > 0 and test(x1 - 1, y) do x1 = x1 - 1 end
        while x2 < right and test(x2 + 1, y) do x2 = x2 + 1 end
        return x1, x2
    end

    local function isPuddle(x, y) return at(x, y) == "a" and at(x, y - 1) == "c" and at(x, y + 1) ~= "a" end
    -- A cave that was dug deeper: what was at its old bottom goes to the new one.
    local function drain(x, y)
        if x < 0 or y < 1 or x > right or not isPuddle(x, y) then return end
        local x1, x2 = findRow(x, y, isPuddle)
        for i = x1, x2 do
            put(i, y, "c")
            notes[key(i, y)] = true
        end
    end

    -- Water goes down and sideways.
    local function flow(x, y)
        local stack = { { x, y } }
        while #stack > 0 do
            local place = table.remove(stack)
            for _, side in ipairs({ { 0, 1 }, { -1, 0 }, { 1, 0 } }) do
                local i, row = place[1] + side[1], place[2] + side[2]
                if i >= 0 and i <= right and row <= bottom and at(i, row) == "c" and put(i, row, "a") then
                    stack[#stack + 1] = { i, row }
                end
            end
        end
    end

    -- From water to a rock, down to its bottom.
    local function fill(x, y)
        while y <= bottom and at(x, y) == "a" do
            put(x, y, "r")
            y = y + 1
        end
    end

    local function isSurface(x, y) return at(x, y) == "a" and at(x, y - 1) ~= "a" end
    local function finishSurface(x, y)
        local x1, x2 = findRow(x, y, isSurface)
        local top, isPainted = "r", false
        for i = x1, x2 do
            seen[key(i, y)] = true
            local above = at(i, y - 1)
            if above == "." or above == "w" and top ~= "." or above == "c" and top == "r" then top = above end
            isPainted = isPainted or wanted(i, y) == "a"
        end
        if top == "r" then
            local side = at(x1 - 1, y) == "a" and x1 > 0 and x1 - 1 or at(x2 + 1, y) == "a" and x2 < right and x2 + 1
            for i = x1, x2 do
                if not side and not isStuck then
                    put(i, y, "c")
                elseif side and isPainted and not isStuck then
                    -- Under a bank of higher water: the bank goes away.
                    local row = y - 1
                    while row > 0 and at(side, row) == "a" do
                        put(i, row, "a")
                        row = row - 1
                    end
                    if at(side, row) == "c" then put(i, row, "c") end
                else
                    fill(i, y)
                end
            end
        elseif top == "c" then
            for i = x1, x2 do
                if at(i, y - 1) ~= "r" then
                    flow(i, y)
                elseif isStuck or wanted(i, y - 1) == "r" or at(i, y - 2) ~= "r" then
                    fill(i, y)
                else
                    put(i, y - 1, "c")
                end
            end
        elseif isStuck then
            for i = x1, x2 do fill(i, y) end
        else
            -- Next to a higher wall there's a ledge.
            if x1 > 0 and at(x1 - 1, y - 1) == "r" then
                fill(x1, y)
                x1 = x1 + 1
            end
            if x2 < right and x2 >= x1 and at(x2 + 1, y - 1) == "r" then
                fill(x2, y)
                x2 = x2 - 1
            end
            if x2 < x1 then return end
            for i = x1 - 1, x2 + 1 do
                for row = y - (top == "." and BUSHES or 1), y - 1 do put(i, row, top) end
            end
            for i = x1, x2 do flow(i, y) end
            if x1 == x2 then
                -- Too narrow.
                if x2 + 1 < right and at(x2 + 1, y - 1) == top and at(x2 + 2, y - 1) == top then
                    put(x2 + 1, y, "a")
                elseif x1 > 1 and at(x1 - 1, y - 1) == top and at(x1 - 2, y - 1) == top then
                    put(x1 - 1, y, "a")
                else
                    fill(x1, y)
                end
            end
        end
    end

    local function finishWidth(x, y)
        local x1, x2 = findRow(x, y, function(i, row) return at(i, row) == "a" end)
        if x1 == x2 and x > 0 and x < right and at(x - 1, y) == "r" and at(x + 1, y) == "r" then
            local side = at(x + 2, y) == "r" and 1 or -1
            if isStuck then
                fill(x, y)
            elseif not put(x + side, y, "a") then put(x - side, y, "a") end
        end
    end

    local function isFloor(x, y) return at(x, y) == "r" and isInside(at(x, y - 1)) end
    local function finishFloor(x, y)
        local x1, x2 = findRow(x, y, isFloor)
        local isWet, isDry, isLow, isNew = false, false, false, false
        for i = x1, x2 do
            seen[key(i, y)] = true
            if at(i, y - 1) == "c" then
                isDry = true
                isLow = isLow or at(i, y - 2) == "r"
            else
                isWet = true
            end
            isNew = isNew or wanted(i, y - 1) == "c" or notes[key(i, y - 1)]
        end
        -- Water that stands next to it covers all of it.
        if isDry and (x1 > 0 and at(x1 - 1, y - 1) == "a" or x2 < right and at(x2 + 1, y - 1) == "a") then
            for i = x1, x2 do if at(i, y - 1) == "c" then put(i, y - 1, "a") end end
            return
        end
        -- Without a wall it flows down.
        if isWet and not isDry then
            local isLeft, isRight = x1 > 0 and at(x1 - 1, y - 1) == "c", x2 < right and at(x2 + 1, y - 1) == "c"
            if isLeft then flow(x1, y - 1) end
            if isRight then flow(x2, y - 1) end
            if isLeft or isRight then return end
        end
        if (x1 == 0 or at(x1 - 1, y - 1) == "r") and (x2 == right or at(x2 + 1, y - 1) == "r") then
            -- The bottom of a cave or of a pit.
            if isDry and (isWet or isNew and not isStuck) then
                for i = x1, x2 do
                    if isStuck and at(i, y - 2) == "r" then
                        put(i, y - 1, "r")
                    elseif isLow and not isStuck then
                        put(i, y, "a")
                    elseif at(i, y - 1) == "c" then
                        put(i, y - 1, "a")
                    end
                end
            elseif isWet then
                for i = x1 - 1, x2 + 1 do put(i, y + 1, "r") end
            end
            return
        end
        for _, open in ipairs({ x1 - 1, x2 + 1 }) do
            if open >= 0 and open <= right and at(open, y) == "a" then
                if isWet and shape.material and shape.material ~= "r" and not isStuck then
                    -- Water or a cave was painted over it.
                    for i = x1, x2 do
                        local row = y
                        while row <= bottom and at(i, row) == "r" and at(open, row) == "a" do
                            put(i, row, "a")
                            row = row + 1
                        end
                    end
                elseif isWet or at(open, y - 1) == "c" then
                    -- It grows to stick out of the water.
                    for i = x1, x2 do
                        local row = y - 1
                        while row >= 0 and at(i, row) == "a" do
                            put(i, row, "r")
                            row = row - 1
                        end
                        if at(i, row) == "c" then put(i, row, "r") end
                    end
                end
                return
            end
        end
    end

    if shape.round == 1 and shape.material == "c" then
        for _, k in ipairs(list) do
            local x, y = split(k)
            if wanted(x, y) == "c" then
                drain(x - 1, y)
                drain(x + 1, y)
                drain(x, y - 1)
            end
        end
    end
    for _, k in ipairs(list) do
        local cornerX, cornerY = split(k)
        for y = max(1, cornerY - 1), min(bottom, cornerY + 1) do
            for x = max(0, cornerX - 1), min(right, cornerX + 1) do
                if not seen[key(x, y)] then
                    if isSurface(x, y) then
                        finishSurface(x, y)
                    elseif isFloor(x, y) then
                        finishFloor(x, y)
                    end
                    if at(x, y) == "a" then
                        finishWidth(x, y)
                        if at(x, y + 1) == "c" then flow(x, y) end
                    end
                end
            end
        end
    end
end

-- Bushes: B is one half of a bush, M a trunk of a palm between them, L leaves above, T leaves with a trunk, P the trunk of a palm,
-- S and s stones on the left and on the right.
local ALL = "BMLTPSs"
local function isBush(letter) return letter == "B" or letter == "M" end
local function isOnWall(corner) return corner(0, 0) == "w" and corner(1, 0) == "w" and corner(0, 1) == "w" and corner(1, 1) == "w" end

-- Which half of a bush is in the row `dy`: "L", "R", or "M".
local function findHalf(near, dy)
    local first, half = 0, "L"
    while isBush(near(first - 1, dy)) do first = first - 1 end
    for x = first, -1 do half = (near(x, dy) == "M" or half == "L") and "R" or "L" end
    return near(0, dy) == "M" and "M" or half, first == 0
end

local function drawLeaves(near, tile, corner)
    if not isBush(near(0, 1)) then return end
    local half, wall = findHalf(near, 1), isOnWall(corner)
    if near(0, -1) == "P" then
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

local draw = { L = drawLeaves, T = drawLeaves }
-- Is there water or a rock right below?
local function isSupported(corner)
    local left, right = corner(0, 2), corner(1, 2)
    return left ~= "." and left ~= "w" and right ~= "." and right ~= "w"
end
function draw.B(near, tile, corner)
    if not isSupported(corner) then return end
    local half, isFirst = findHalf(near, 0)
    local isLast, wall, palm = not isBush(near(1, 0)), isOnWall(corner), near(0, -1) == "T"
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
    -- Without a palm it's a bush like any other.
    if near(0, -1) ~= "T" or near(0, -2) ~= "P" or not isBush(near(-1, 0)) or not isBush(near(1, 0)) then return 18 end
    return isOnWall(corner) and 161 or 26
end
function draw.P(near, tile)
    local below = near(0, 1)
    if below == "P" then return tile(0, 1) end
    if below ~= "T" and below ~= "L" then return end
    return TRUNKS[tile(0, 1)] or { 4, 3, 1, 138, 140, 141, usual = 4 }
end
function draw.S(near, tile, corner) return near(1, 0) == "B" and (isOnWall(corner) and 152 or 17) or nil end
function draw.s(near, tile, corner) return near(-1, 0) == "B" and (isOnWall(corner) and 165 or 30) or nil end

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
        first, last = math.min(first, x1), math.max(last, x2)
    end
    for x = first, last do
        if not isBush(letter(x, y)) then tools.put(map, x, y, "B") end
        if letter(x, y - 1) ~= "L" and letter(x, y - 1) ~= "T" then tools.put(map, x, y - 1, "L") end
    end
    -- Stones lie on the ground at both ends.
    if isFree(tools, map, at, first - 1, y) and tools.isGround(map, at, first - 1, y + 1) then tools.put(map, first - 1, y, "S") end
    if isFree(tools, map, at, last + 1, y) and tools.isGround(map, at, last + 1, y + 1) then tools.put(map, last + 1, y, "s") end
end

-- The edge of water is unfinished without bushes in front of it, so they are there from the beginning. When they are erased,
-- the water below them goes too.
local function finishWater(tools, map, x, row)
    local tile, before = map.get(x, row), tools.letter({ get = map.original }, x, row - 1)
    if tile ~= 34 and tile ~= 35 or isBush(tools.letter(map, x, row - 1)) then return end
    if map.erasing and isBush(before) then
        local at, wanted = tools.reader(map), {}
        for column = x, x + 1 do
            local y = row + 1
            while y <= map.height and at(column, y) == "a" do
                wanted[tools.key(column, y)] = "r"
                y = y + 1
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
    local x, y = math.floor((x1 + x2) / 2), y1
    if not tools.isAllowed(map.plane, x, y) then return end
    local at, ground = tools.reader(map), y2
    while ground < map.height and not isBush(letter(x, ground)) and tools.findGround(map, x, ground, ALL) ~= ground do
        if not isFree(tools, map, at, x, ground) and letter(x, ground) ~= "P" or ground - y2 > 14 then return end
        ground = ground + 1
    end
    y = math.min(y, ground - 2)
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

-- Without water there's what is above it.
local function findTop(at, x, y)
    while y > 0 and at(x, y) == "a" do y = y - 1 end
    local above = at(x, y)
    return (above == "." or above == "w") and above or "c"
end

-- The crown of a palm is made of objects.
local function crown(imageSet)
    local isTrunk = { [1] = true, [3] = true, [4] = true, [138] = true, [140] = true, [141] = true }
    return function(get, x, y) return isTrunk[get(x, y)] and not isTrunk[get(x, y - 1)] and imageSet or nil end
end

return include("brushes") {
    terrain = {
        open = "wca",
        costs = { ["+.c"] = 50, ["+.a"] = 50, ["-a."] = 50, ["-c."] = 50, ["-ar"] = 1, ["-cr"] = 1 },
        tiles = tiles,
        like = like,
        also = { ["..aa"] = { 35 }, cccc = { 86 } },
        complete = complete,
    },
    things = {
        letters = {
            B = { 18, 19, 20, 22, 23, 24, 25, 28, 29, 153, 154, 157, 158, 159, 160, 162, 163 }, M = { 26, 161 },
            L = { 7, 8, 15, 16, 142, 143, 150, 151 }, T = { 9, 10, 13, 145, 146, 147, 148, 149 }, P = { 4, 3, 1, 138, 140, 141 },
            S = { 17, 152 }, s = { 30, 165 },
        },
        corners = (function()
            local wall = {}
            for tile = 138, 165 do wall[tile] = "wwww" end
            return { B = wall, M = wall, L = wall, T = wall, P = wall, S = wall, s = wall }
        end)(),
        draw = draw,
        complete = function(tools, map, x, y)
            for row = y, y + 1 do finishWater(tools, map, x, row) end
        end,
    },
    objects = {
        { logic = "GooCoverup", x = 33, y = 96, z = 8000,
            imageSets = { [109] = "LEVEL_WATERCOVERLEFT", [110] = "LEVEL_WATERCOVERMIDDLE", [114] = "LEVEL_WATERCOVERRIGHT" } },
        { logic = "DoNothingNormal", x = -80, y = 50, z = 990, near = 60, imageSets = crown("LEVEL_PALMLEFT") },
        { logic = "DoNothingNormal", x = 142, y = 50, z = 990, near = 60, imageSets = crown("LEVEL_PALMRIGHT") },
    },
    brushes = {
        { name = "Rock with grass", name_PL = "Skała z trawą", icon = 32, fill = "r",
            decorations = { "LEVEL_FIRESTONE", "LEVEL_SMALLBUSH", "LEVEL_TUBE" } },
        { name = "Wall in the background", name_PL = "Ściana w tle", icon = 125, fill = "w" },
        { name = "Cave", name_PL = "Jaskinia", icon = 87, fill = "c", leaves = "r" },
        { name = "Water", name_PL = "Woda", icon = 66, fill = "a", digs = ".w", leaves = findTop },
        { name = "Bushes", name_PL = "Krzaki", icon = 20, place = bushes },
        { name = "Palm", name_PL = "Palma", icon = 3, place = palm },
        { name = "Logs", name_PL = "Kłody", icon = 231, line = { 229, 231, 234, across = true } },
    },
}
