-- Brushes of level 6. brush/README.md describes the fields.

local max, min, floor, abs = math.max, math.min, math.floor, math.abs
local REACH = 12 -- how far away a street, the floor of a sewer or the other end of a pipe is looked for
local NEARBY = { 0, -1, 1, -2, 2, -3, 3 } -- where else a house or a pipe is looked for
local WALLS = "rotwb" -- letters of a wall and of what is on top of one
local GRATING = 123
local function has(list, letter) return list:find(letter, 1, true) ~= nil end

-- Letters of the terrain: r is the wall, k the sewer behind it, p a pipe that joins two sewers. What lies on top of a wall in
-- a sewer: o is the round floor, t toxic waste, w toxic waste with round edges. A street is a row of k on top of a wall with the
-- sky above it, because the pavement also covers sewers that have no ceiling.
local tiles = {
    ["...."] = { -2 }, ["...k"] = { -2 },
    ["...r"] = { 102 }, [".k.r"] = { 102 }, [".r.r"] = { 109 }, [".r.."] = { 109 },
    ["..rr"] = { 111 }, [".krr"] = { 111 }, ["k.rr"] = { 111 }, ["kkrr"] = { 111 },
    ["..r."] = { 108 }, ["k.r."] = { 108 }, ["..rk"] = { 108 },
    [".rrr"] = { 115 }, [".rr."] = { 115 }, [".rrk"] = { 115 }, ["krrr"] = { 115 }, ["krrk"] = { 115 }, ["krr."] = { 115 },
    -- the pavement
    ["..kk"] = { { "<..", 89 }, { "<.r", 89 }, { ">..", 99 }, { ">r*", 99 }, 101 }, ["..k."] = { 100 },
    [".rkr"] = { 203 }, [".rkk"] = { 203 },
    -- sewers
    ["kkkk"] = { { "<*r_ww", 138 }, { "_ww", 163 }, { "^r*", 121, 118 }, 128, 126, 128 },
    ["krkr"] = { { "^r*", 200 }, 114 }, ["krkk"] = { 116 },
    ["kkkr"] = { 106 }, ["kkrk"] = { 105 }, ["kkrp"] = { 105 },
    ["kkoo"] = { 137 }, ["kkok"] = { 137 }, ["kkop"] = { 137 }, ["kkko"] = { 140 }, ["kror"] = { 141 }, ["kro."] = { 141 }, ["krok"] = { 141 },
    ["kktt"] = { { "<r*", 197 }, 198 }, ["krtr"] = { 199 }, ["kkww"] = { { "<r*", 148 }, 149 }, ["krwr"] = { 150 },
    -- pipes
    ["kkpp"] = { { "<*r", 138 }, 163 }, ["kkpo"] = { 140 },
    ["pppp"] = { { "<r*", 142 }, 147 }, ["ppkk"] = { { "<r*", 142 }, 147 },
    ["prpr"] = { 144 }, ["prkk"] = { 144 }, ["prkr"] = { 144 },
}
for upper, list in pairs({ rr = "rr r. .r .. kk kr rk", ["r."] = "rr r. .r .. kk kr rk .k", rk = "rr kk kr rk rp", rp = "rp rk kk" }) do
    for lower in list:gmatch("%S+") do tiles[upper .. lower] = { 110 } end
end
-- What kills lies under toxic waste.
for upper in ("tt tr ww wr"):gmatch("%S+") do
    for lower in ("rr r. .r .. kk kr rk"):gmatch("%S+") do tiles[upper .. lower] = { 145 } end
end

-- Shapes that have no tiles. They are there only until `complete` below changes them.
local like = { ["..kr"] = "..kk", [".krk"] = "..kk", ["k.kr"] = "..kk" }
local function add(corners)
    if #corners < 4 then
        for letter in ("rkp"):gmatch(".") do add(corners .. letter) end
    elseif has(corners, "p") and not tiles[corners] then
        like[corners] = "kkkk"
    end
end
add("")

-- A pipe is three tiles wide, stands in a wall and joins a sewer above with one below. Returns its first and last tile.
local function findPipe(shape, x, y)
    local at, x1, y1, x2, y2 = shape.at, x, y, x, y
    while x1 > 0 and at(x1 - 1, y) == "p" do x1 = x1 - 1 end
    while x2 < shape.right and at(x2 + 1, y) == "p" do x2 = x2 + 1 end
    while y1 > 0 and at(x, y1 - 1) == "p" do y1 = y1 - 1 end
    while y2 < shape.bottom and at(x, y2 + 1) == "p" do y2 = y2 + 1 end
    if x2 - x1 ~= 2 or x1 == 0 or x2 == shape.right or y1 == 0 or y2 == shape.bottom then return end
    for row = y1, y2 do
        if at(x1 - 1, row) ~= "r" or at(x2 + 1, row) ~= "r" then return end
        for column = x1, x2 do if at(column, row) ~= "p" then return end end
    end
    for column = x1, x2 do if at(column, y1 - 1) ~= "k" or at(column, y2 + 1) ~= "k" then return end end
    return x1, y1, x2, y2
end

-- What can't be a pipe any more is a part of the sewer. A pipe that was erased gets filled.
local function openPipe(shape, x, y)
    local list = { { x, y } }
    for _, place in ipairs(list) do -- it grows on the way
        if shape.at(place[1], place[2]) == "p" and shape.put(place[1], place[2], shape.erasing and "r" or "k") then
            for i = -1, 1, 2 do
                list[#list + 1] = { place[1] + i, place[2] }
                list[#list + 1] = { place[1], place[2] + i }
            end
        end
    end
end

-- Has nothing changed there? Then it stays as it is, because original maps have some shapes that these rules wouldn't make.
local function isAsBefore(shape, x1, y1, x2, y2)
    for y = max(0, y1), min(shape.bottom, y2) do
        for x = max(0, x1), min(shape.right, x2) do
            if shape.now(x, y) ~= shape.before(x, y) then return false end
        end
    end
    return true
end

-- The floor of a sewer from one wall or drop to the next one. A round floor needs walls. Behind a pipe or a round pool it has to
-- be round, in front of them it can also be flat.
local function finishFloor(shape, x, y, seen)
    local at, now, put, right = shape.at, shape.now, shape.put, shape.right
    if y < 0 or y >= shape.bottom or x < 0 or x > right or at(x, y) ~= "k" then return end
    local first, last = x, x
    while first > 0 and at(first - 1, y) == "k" do first = first - 1 end
    if seen[shape.key(first, y)] then return end
    seen[shape.key(first, y)] = true
    while last < right and at(last + 1, y) == "k" do last = last + 1 end
    if isAsBefore(shape, first - 1, y - 1, last + 1, y + 2) then return end
    local function isPool(i) return at(i, y + 1) == "k" and has("tw", now(i, y + 2)) end
    local function kind(i)
        local below = at(i, y + 1)
        return below == "r" and "floor" or below == "p" and "pipe" or isPool(i) and "pool" or "drop"
    end
    local function finish(x1, x2)
        local gaps, asked, isRound, isStreet = {}, nil, false, false
        for i = x1, x2 do
            local own, letter = kind(i), now(i, y + 1)
            if y > 0 and at(i, y - 1) == "." then isStreet = true end
            if own == "floor" then
                local isWanted = shape.wanted(i, y + 1) == "o" or shape.notes[shape.key(i, y + 1)] == "o"
                if isWanted then letter = "o" end
                if letter == "b" or isWanted then asked = letter end
                isRound = isRound or letter == "o"
            else
                local gap = gaps[#gaps]
                if not gap or gap[2] < i - 1 or gap.kind ~= own then
                    gap = { i, i, kind = own }
                    gaps[#gaps + 1] = gap
                end
                gap[2] = i
                isRound = isRound or own == "pool" and now(i, y + 2) == "w"
            end
        end
        if asked then isRound = asked == "o" end
        for _, gap in ipairs(gaps) do
            if gap.kind == "pipe" then isRound = true end
            if gap.kind == "pool" and (at(gap[1] - 1, y + 1) ~= "r" or at(gap[2] + 1, y + 1) ~= "r") then isRound = false end
        end
        local from = x1
        if isStreet or x2 < last or last < right and at(last + 1, y) ~= "r" or gaps[1] and gaps[#gaps][2] == x2 then
            isRound = false
        elseif x1 > first or first > 0 and at(first - 1, y) ~= "r" then
            isRound = isRound and gaps[1] ~= nil and gaps[1][1] > x1
            from = isRound and gaps[1][1] or x1
        end
        for i = x1, x2 do
            if kind(i) == "floor" then
                local letter = isRound and i >= from and "o" or "r"
                if now(i, y + 1) ~= letter and (letter == "o" or has("ob", now(i, y + 1))) then put(i, y + 1, letter) end
            end
        end
        for _, gap in ipairs(gaps) do
            if gap.kind == "pipe" then
                for i = gap[1], gap[2] do
                    if at(i, y + 1) == "p" and not (isRound and findPipe(shape, i, y + 1)) then openPipe(shape, i, y + 1) end
                end
            else
                for i = gap[1], gap[2] do put(i, y + 2, isRound and "w" or "t") end
            end
        end
    end
    local i = first
    while i <= last do
        local from = i
        while i <= last and kind(i) ~= "drop" do i = i + 1 end
        if i > from then finish(from, i - 1) end
        i = i + 1
    end
end

-- Toxic waste is at least two tiles wide. Without the open space above it its edges aren't round.
local function finishPool(shape, x, y)
    local now, at, put = shape.now, shape.at, shape.put
    if x < 0 or y < 2 or x > shape.right or y > shape.bottom or not has("tw", now(x, y)) then return end
    local x1, x2 = x, x
    while x1 > 0 and has("tw", now(x1 - 1, y)) do x1 = x1 - 1 end
    while x2 < shape.right and has("tw", now(x2 + 1, y)) do x2 = x2 + 1 end
    if isAsBefore(shape, x1 - 1, y - 2, x2 + 1, y + 1) then return end
    -- There's always a sewer right above it.
    local isCut = false
    for i = x1, x2 do
        if at(i, y - 1) ~= "k" then
            put(i, y, "r")
            isCut = true
        end
    end
    if isCut then return end
    local isOpen = false
    for i = x1, x2 do isOpen = isOpen or at(i, y - 2) == "k" end
    for i = x1, x2 do
        if x1 == x2 then put(i, y, "r") elseif not isOpen or now(i, y) ~= now(x1, y) then put(i, y, "t") end
    end
end

-- A street ends on the ground, not over a sewer, and one tile before a wall of the same height. There's room for both of its ends.
local function finishStreet(shape, x, y, seen)
    local at, now, put, right = shape.at, shape.now, shape.put, shape.right
    local function isStreet(i) return at(i, y) == "k" and at(i, y - 1) == "." end
    if y < 1 or y >= shape.bottom or x < 0 or x > right or not isStreet(x) then return end
    local x1, x2 = x, x
    while x1 > 0 and isStreet(x1 - 1) do x1 = x1 - 1 end
    if seen[shape.key(x1, y - 1)] then return end
    seen[shape.key(x1, y - 1)] = true
    while x2 < right and isStreet(x2 + 1) do x2 = x2 + 1 end
    if isAsBefore(shape, x1 - 2, y - 1, x2 + 2, y + 2) then return end
    local function isAir(i) return i >= 0 and i <= right and at(i, y - 1) == "." end
    local function isLevel(i) return isAir(i) and at(i, y) == "r" end
    local function isHollow(i) return at(i, y + 1) == "k" or has("tw", now(i, y + 1)) end
    local function canGrow(i, side)
        return isAir(i) and at(i, y) == "." and at(i, y + 1) == "r" and not isLevel(i + side) and shape.can(i, y, "k")
    end
    local openLeft, openRight = isAir(x1 - 1), isAir(x2 + 1)
    -- A wall that hangs next to it goes down to it.
    for _, side in ipairs({ x1 - 1, x2 + 1 }) do
        if side >= 0 and side <= right and at(side, y - 1) == "r" and at(side, y) == "." then put(side, y, "r") end
    end
    -- When something stands on an end of the street, the wall next to it gets higher.
    for i = x1, x2, max(1, x2 - x1) do
        local side = i == x1 and x1 - 1 or x2 + 1
        if isLevel(side) and not shape.can(i, y, ".") and shape.put(side, y - 1, "r") then return end
    end
    local first, last = isLevel(x1 - 1) and x1 + 1 or x1, isLevel(x2 + 1) and x2 - 1 or x2
    if openLeft and isHollow(first) and canGrow(first - 1, -1) then first = first - 1 end
    if openRight and isHollow(last) and canGrow(last + 1, 1) then last = last + 1 end
    local shortest = openLeft and 3 or openRight and 2 or 1
    if not shape.erasing then
        while openRight and last - first + 1 < shortest and canGrow(last + 1, 1) do last = last + 1 end
        while openLeft and last - first + 1 < shortest and canGrow(first - 1, -1) do first = first - 1 end
    end
    local isShort, isCovered, i = last - first + 1 < shortest, false, x1
    while i <= x2 do
        local from = i
        while i <= x2 and isHollow(i) do i = i + 1 end
        -- A sewer that would be left without the pavement gets a ceiling.
        if i > from and (isShort or openLeft and from <= first or openRight and i > last) then
            for column = from, i - 1 do put(column, y, "r") end
            isCovered = true
        end
        i = i + 1
    end
    if isCovered then return end
    for column = min(first, x1), max(last, x2) do
        put(column, y, not isShort and column >= first and column <= last and "k" or ".")
    end
end

-- What is only one corner wide or high grows to where it's wider next to it, otherwise to the right or down, so that what was
-- clicked is open. Returns 1 or -1.
local function findWay(shape, letter, x, y, isAcross)
    for d = 1, -1, -2 do
        for side = -1, 1, 2 do
            if shape.at(isAcross and x + d or x + side, isAcross and y + side or y + d) == letter then return d end
        end
    end
    return 1
end

-- Original maps have some places that are one tile wide or high, and they stay: such a one between walls in this direction.
local function wasNarrow(shape, x, y, dx, dy)
    local before = shape.before
    return before(x, y) == shape.at(x, y) and has(WALLS, before(x - dx, y - dy)) and has(WALLS, before(x + dx, y + dy))
end

-- A sewer is at least two tiles wide and high. When it's being dug it grows, and what is left of another one gets filled.
local function finishSewer(shape, x, y)
    local at, put, notes = shape.at, shape.put, shape.notes
    if x < 1 or y < 1 or x >= shape.right or y >= shape.bottom or at(x, y) ~= "k" or at(x, y - 1) == "." then return end
    local isDug = shape.wanted(x, y) == "k" or notes[shape.key(x, y)] == "k"
    -- Together with a wall behind.
    local function grow(dx, dy)
        if not isDug or not shape.can(x + dx, y + dy, "k") then return false end
        if at(x + 2 * dx, y + 2 * dy) == "." and not put(x + 2 * dx, y + 2 * dy, "r") then return false end
        if not put(x + dx, y + dy, "k") then return false end
        notes[shape.key(x + dx, y + dy)] = "k"
        -- Its floor stays round.
        local floor = shape.key(x, y + 1)
        if dy == 1 and (shape.wanted(x, y + 1) == "o" or notes[floor] == "o") then notes[shape.key(x, y + 2)] = "o" end
        if dx ~= 0 and (shape.wanted(x, y + 1) == "o" or notes[floor] == "o") then notes[shape.key(x + dx, y + 1)] = "o" end
        return true
    end
    if at(x, y - 1) == "r" and at(x, y + 1) == "r" then
        if wasNarrow(shape, x, y, 0, 1) then return end
        local d = at(x, y + 2) == "r" and findWay(shape, "k", x, y) or -1
        if d == -1 and at(x, y - 2) == "r" and grow(0, -1) or grow(0, 1) or grow(0, -1) then return end
        put(x, y, "r")
    elseif at(x - 1, y) == "r" and at(x + 1, y) == "r" then
        if wasNarrow(shape, x, y, 1, 0) then return end
        local d = findWay(shape, "k", x, y, true)
        if grow(d, 0) or grow(-d, 0) then return end
        put(x, y, "r")
    end
end

-- The same goes for a hole in a wall, because only its far side would be seen. The eraser makes it wider, a gap that was left
-- by a brush gets filled.
local function finishHole(shape, x, y)
    local at, put = shape.at, shape.put
    if x < 1 or y < 1 or x >= shape.right or y >= shape.bottom or at(x, y) ~= "." then return end
    local function grow(dx, dy) return shape.erasing and put(x + dx, y + dy, ".") end
    if at(x, y - 1) == "r" and at(x, y + 1) == "r" then
        if wasNarrow(shape, x, y, 0, 1) then return end
        local d = findWay(shape, ".", x, y)
        if not grow(0, d) and not grow(0, -d) then put(x, y, "r") end
    elseif at(x - 1, y) == "r" and at(x + 1, y) == "r" then
        if wasNarrow(shape, x, y, 1, 0) then return end
        local d = findWay(shape, ".", x, y, true)
        if not grow(d, 0) and not grow(-d, 0) then put(x, y, "r") end
    end
end

local function complete(shape, list)
    local at, seen = shape.at, {}
    for _, k in ipairs(list) do
        local x, y = shape.split(k)
        for row = y - 1, y + 1 do
            for column = x - 1, x + 1 do
                -- The eraser can't take the pavement off a sewer.
                if shape.erasing and row >= 1 and column >= 0 and column <= shape.right and shape.before(column, row) == "k"
                    and at(column, row) == "." and at(column, row + 1) == "k" and shape.before(column, row - 1) == "." then
                    shape.put(column, row, "k")
                end
                -- And it doesn't make new streets, neither over a sewer nor in one.
                if shape.erasing and row >= 1 and at(column, row) == "k" and at(column, row - 1) == "."
                    and not (shape.before(column, row) == "k" and shape.before(column, row - 1) == ".") then
                    -- A ladder that starts there leaves only the place above.
                    if not shape.put(column, row, "r") then shape.put(column, row - 1, "r") end
                end
                -- A sewer without the open sky above has a wall on its side.
                if at(column, row) == "k" and at(column, row - 1) ~= "." and at(column, row + 1) == "k" and row >= 1 then
                    if at(column - 1, row) == "." or at(column + 1, row) == "." then shape.put(column, row, "r") end
                end
                finishSewer(shape, column, row)
                finishHole(shape, column, row)
                if at(column, row) == "p" and not findPipe(shape, column, row) then openPipe(shape, column, row) end
                finishStreet(shape, column, row, seen)
            end
        end
        for column = x - 1, x + 1 do
            for row = y - 2, y + 1 do finishFloor(shape, column, row, seen) end
            for row = y, y + 2 do finishPool(shape, column, row) end
        end
    end
end

-- What it costs to change a corner: sewers don't spread, and the sky doesn't eat them. A street without the ground goes.
local costs = {
    [".k"] = 1000, ["rk"] = 1000, [".p"] = 1000, ["kp"] = 1000, ["rp"] = 1000, ["-k."] = 20, ["-p."] = 20, ["-kr"] = 1.5, ["-pr"] = 1.5,
}
local function cost(from, to, x, y, now, erasing)
    if from == "k" and to == "." and now(x, y - 1) == "." and now(x, y + 1) == "." then return 0.5 end
    -- The eraser doesn't open sewers next to it.
    if erasing and from == "r" and to == "." and now(x, y + 1) == "k" then return 5 end
end

-- Things. F is the fence and G the pavement under it, m and l the ladder in a pipe, h a house.
local letters = {
    F = { 22 }, G = { 27 }, l = { 143 }, m = { 139 },
    h = {
        1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 15, 23, 24, 28, 29, 32, 33, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49,
        50, 51, 52, 53, 54, 55, 56, 57, 58, 60, 61, 62, 64, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84,
        85, 86, 87, 88, 91, 92, 94, 95, 98, 160, 161, 162, 169, 170, 171, 172, 173, 174, 175, 176, 177, 178, 179, 180, 181, 182, 183,
        184, 185, 186, 187, 188, 195, 196,
    },
}
-- Tiles of houses that stand on the pavement.
local bottoms = { 7, 8, 9, 14, 28, 29, 64, 66, 67, 68, 91, 94, 95, 98, 160, 161, 162, 171, 172 }
local onPavement = {}
for _, tile in ipairs(bottoms) do onPavement[tile] = "..kk" end

-- Where the rest of a house has to be: on the left, on the right, above and below.
local needs = {
    lru = bottoms, rud = { 23, 24, 37, 43, 74, 79, 84 }, rd = { 32, 69 }, ru = { 28, 29, 64, 91 }, lrd = { 33 }, ld = { 36, 41, 195 },
    lu = { 47, 196, 68, 98, 171, 172 }, lud = { 52, 57, 62, 78, 83, 88, 169, 170 },
}
local needsOf = {}
for _, sides in ipairs({ "lru", "rud", "rd", "ru", "lrd", "ld", "lu", "lud" }) do
    for _, tile in ipairs(needs[sides]) do needsOf[tile] = sides end
end
local SIDES = { l = { -1, 0 }, r = { 1, 0 }, u = { 0, -1 }, d = { 0, 1 } }

local RED_WALLS = { [23] = true, [28] = true, [69] = true, [74] = true, [79] = true, [84] = true, [91] = true }

-- Tiles of houses that show the fence behind, with the fence and without it.
local byFence = {
    { 24, 37, -1, 29, 64 }, { 23, 74, -1, 28, 91 }, { 169, 57, 1, 171, 68 }, { 170, 88, 1, 172, 98 },
}

local draw = {}
local function isPavement(corner)
    return corner(0, 0) == "." and corner(1, 0) == "." and corner(0, 1) == "k" and corner(1, 1) == "k"
end
function draw.F(near) return near(0, 1) == "G" and 22 or nil end
function draw.G(near, _, corner)
    local isMiddle = isPavement(corner) and (corner(-1, 0) == "r" or corner(-1, 1) == "k") and corner(2, 0) == "." and corner(2, 1) == "k"
    return isMiddle and near(0, -1) == "F" and 27 or nil
end
function draw.l(near, _, corner)
    local isMiddle = corner(-1, 0) == "p" and corner(0, 0) == "p" and corner(1, 0) == "p"
    return isMiddle and has("lm", near(0, -1)) and 143 or nil
end
function draw.m(near, _, corner)
    local isMouth = corner(0, 0) == "k" and corner(-1, 1) == "p" and corner(0, 1) == "p" and corner(1, 1) == "p"
    return isMouth and near(0, 1) == "l" and 139 or nil
end
function draw.h(near, tile, corner)
    local own, below = tile(0, 0), tile(0, 1)
    if onPavement[own] and not isPavement(corner) then return end
    for _, one in ipairs(byFence) do
        if (own == one[1] or own == one[2]) and (below == one[4] or below == one[5]) then
            return near(one[3], 0) == "F" and one[1] or one[2]
        elseif own == one[4] or own == one[5] then
            return near(one[3], 0) == "G" and one[4] or one[5]
        end
    end
    return own
end

-- A house of any size. It's a table of rows with tiles by columns; the last column has only the edges of roofs.
local STYLES = {
    white = {
        roof = 32, side = 37, beam = 43, join = 186, post = 55, wall = 49, last = 57, upperPost = 44, upper = 42, corbel = 45,
        upperLast = 46, lowerPost = 60, lower = 61, lowerLast = 62, lowerJoin = 188, bottom = { 64, 66, 67, 68 },
        door = { 1, 2, 7, 8 }, tall = { 10, 15 }, shutters = { 56, 51, 53 }, isRight = true,
    },
    red = {
        roof = 69, side = 74, beam = 84, join = 185, post = 70, wall = 72, last = 88, upperPost = 75, upper = 76, corbel = 77,
        upperLast = 73, lowerPost = 85, lower = 86, lowerLast = 78, lowerJoin = 187, bottom = { 91, 94, 95, 98 },
        door = { 4, 5, 160, 162 }, tall = { 87, 92 }, shutters = { 71, 81, 82 }, isRight = false,
    },
}
local function build(style, width, height)
    local rows = {}
    for row = 0, height - 1 do rows[row] = {} end
    -- One storey, from column x1 to x2 and from row y1 to y2. `last` is the last column of the storey below.
    local function storey(x1, x2, y1, y2, last)
        local count = x2 - x1 - 2 -- of tiles between posts
        local isGround, isLow = last == nil, y2 - y1 < 5
        local door = floor(count / 2)
        for i = 0, x2 - x1 do
            local place = i <= 1 and i + 1 or i == x2 - x1 and 4 or 3 -- the side, the post, the wall, the last post
            local inner = i - 1
            local function wall(row)
                if place < 4 and place ~= 3 then return place == 1 and style.side or style.post end
                if place == 4 then return style.last end
                local fromBottom = y2 - 1 - row
                if isGround and fromBottom < 2 then
                    if fromBottom == 0 and (inner == door or inner == door + 1) then return style.door[inner - door + 1] end
                    local isWindow = inner < door and (door - inner) % 2 == 0 or inner > door + 1 and (inner - door - 1) % 2 == 0
                    if not isWindow then return style.wall end
                    return isLow and fromBottom == 0 and 15 or not isLow and style.tall[2 - fromBottom] or style.wall
                end
                if fromBottom % 2 == (isGround and 1 or 0) then return style.wall end
                local part = (inner - 1) % 3
                return inner - part + 2 <= count and style.shutters[part + 1] or style.wall
            end
            for row = y1, y2 do
                local new
                if row == y1 then
                    new = place == 1 and style.roof or place == 4 and 36 or 33
                elseif row == y1 + 1 then
                    new = place == 1 and style.side or 36 + place
                elseif row == y2 then
                    if isGround then
                        local isDoor = place == 3 and (inner == door or inner == door + 1)
                        new = isDoor and style.door[inner - door + 3] or style.bottom[place]
                    elseif place == 1 then
                        new = x1 == 0 and style.beam or style.join
                    else
                        new = place == 2 and style.lowerPost or place == 3 and style.lower or x2 == last and style.lowerLast or style.lowerJoin
                    end
                elseif row == y1 + 2 then
                    local isWindow = not isGround and y2 - y1 == 3 and inner % 2 == 1
                    new = place == 1 and style.side or place == 2 and style.upperPost or place == 4 and style.upperLast
                        or isWindow and 15 or inner % 2 == 0 and style.corbel or style.upper
                else
                    new = wall(row)
                end
                rows[row][x1 + i] = new
            end
        end
        rows[y1 + 1][x2 + 1], rows[y1 + 2][x2 + 1] = 41, 47
    end
    if height < 8 then
        storey(0, width - 1, 0, height - 1)
    else
        local half, less = floor(height / 2) - 1, width >= 9 and 3 or 0
        storey(0, width - 1, half, height - 1)
        storey(style.isRight and less or 0, width - 1 - (style.isRight and 0 or less), 0, half, width - 1)
    end
    return rows
end

-- Reads letters of corners. Every floor of a sewer is a wall here.
local function read(tools, map)
    local at = tools.reader(map)
    return function(x, y)
        local letter = at(x, y)
        return has("ob", letter) and "r" or letter
    end
end

-- Finishing. A house without any of its parts goes away.
local function completeHouse(tools, map, x, y)
    local list, seen, isWhole = { { x, y } }, { [tools.key(x, y)] = true }, true
    for _, place in ipairs(list) do -- it grows on the way
        for side in (needsOf[map.get(place[1], place[2])] or "lrud"):gmatch(".") do
            local column, row = place[1] + SIDES[side][1], place[2] + SIDES[side][2]
            local k = tools.key(column, row)
            if tools.letter(map, column, row) ~= "h" then
                isWhole = isWhole and tools.letter(map, column, row) == "?"
            elseif not seen[k] then
                seen[k] = true
                list[#list + 1] = { column, row }
            end
        end
    end
    if isWhole then return end
    for _, place in ipairs(list) do tools.plain(map, place[1], place[2]) end
end

-- A ladder in a pipe goes from its upper end to the sewer below.
local function completeLadder(tools, map, x, y)
    local at, line = read(tools, map), tools.lineOf[165].line
    local top, bottom = y, y
    while at(x, top - 1) == "p" and top > 0 do top = top - 1 end
    while at(x, bottom + 1) == "p" and bottom < map.height - 1 do bottom = bottom + 1 end
    local function isPart(row, letter) return tools.letter(map, x, row) == letter end
    local isWhole = isPart(top - 1, "m")
    for row = top, bottom do isWhole = isWhole and isPart(row, "l") end
    local after = tools.lineOf[map.get(x, bottom + 1)]
    isWhole = isWhole and after and after.line == line
    local above = tools.lineOf[map.get(x, top - 2)]
    if isWhole and not above then return end
    local canStand = tools.cornersOf(at, x, bottom + 1) == "kkkk" and tools.cornersOf(at, x, top - 1) == "kkpp"
        and at(x - 1, top) == "p" and at(x + 1, top) == "p"
    if not isWhole and (map.erasing or not canStand) then
        for row = top - 1, bottom do if isPart(row, "l") or isPart(row, "m") then tools.plain(map, x, row) end end
        return
    end
    map.set(x, top - 1, 139)
    for row = top, bottom do map.set(x, row, 143) end
    if not after then map.set(x, bottom + 1, 166) end
    -- It begins there, so another one can't end right above it.
    local row = top - 2
    while tools.lineOf[map.get(x, row)] do
        tools.plain(map, x, row)
        row = row - 1
    end
end

local function finish(tools, map, x, y)
    local at = tools.reader(map)
    for row = y - 1, y + 1 do
        for column = x - 1, x + 1 do
            local letter = tools.letter(map, column, row)
            -- What kills is the wall right below toxic waste, so there's no grating in it, nor in the row below.
            if map.get(column, row) == GRATING then
                local corners = at(column, row) .. at(column + 1, row) .. at(column, row - 1) .. at(column + 1, row - 1)
                if corners:find("[tw]") then tools.plain(map, column, row) end
            end
            if letter == "h" then completeHouse(tools, map, column, row) end
            if letter == "l" then completeLadder(tools, map, column, row) end
            if letter == "m" then
                if tools.letter(map, column, row + 1) == "l" then
                    completeLadder(tools, map, column, row + 1)
                else
                    tools.plain(map, column, row)
                end
            end
        end
    end
end

-- Brushes.
local function isInside(map, x, y) return x >= 0 and y >= 0 and x < map.width and y < map.height end

-- The first row that isn't the sky, below a place or not far above it.
local function findGround(map, at, x, y)
    if at(x, y) ~= "." then
        for row = y, max(1, y - 2), -1 do if at(x, row - 1) == "." then return row end end
        return
    end
    for row = y, min(map.height - 1, y + REACH) do if at(x, row) ~= "." then return row end end
end

-- Is there a street in this row, or the ground for one?
local function isLevel(map, at, x, row)
    local letter = row > 0 and row < map.height - 1 and at(x, row - 1) == "." and at(x, row)
    return letter == "k" or letter == "." and at(x, row + 1) == "r"
end

-- The row of a street in these columns or next to them, or of one that would lie on the ground there, when it isn't far from this
-- row. The one that is the nearest to where the button went down.
local function findLevel(map, at, x1, x2, y)
    local from = map.press and max(x1, min(x2, map.press[1])) or x1
    for far = 0, x2 - x1 + 1 do
        for side = -1, 1, 2 do
            local x = from + side * far
            if x >= max(0, x1 - 1) and x <= min(map.width - 1, x2 + 1) then
                for _, d in ipairs(NEARBY) do if isLevel(map, at, x, y + d) then return y + d end end
            end
        end
    end
end

-- The pavement of a sewer in the open air that is next to this place.
local function findStreet(at, x, y)
    for _, row in ipairs({ y, y - 1, y + 1, y - 2 }) do
        for i = x - 1, x + 1 do
            if at(i, row) == "k" and at(i, row - 1) == "." and at(i, row + 1) == "k" then return row end
        end
    end
end

-- Digs a sewer. When it's open to the sky it gets a pavement, and where there's only the sky it gets its own walls. Then it returns
-- the row of the pavement.
local function dig(tools, map, at, wanted, x1, y1, x2, y2, isSky)
    local top, isOpen = y1, {}
    for x = x1, x2 do
        local row = y1
        if at(x, y1) == "." or y1 > 0 and at(x, y1 - 1) == "." then
            isOpen[x] = true
            while row <= y2 and at(x, row) == "." do row = row + 1 end
            if row <= y2 then top = max(top, row) else isSky = true end
        end
    end
    -- Right below toxic waste is what kills, so a sewer begins one row lower there.
    local function isWaste(x, y) return isInside(map, x, y) and has("tw", at(x, y)) end
    local function want(x, y, letter)
        if letter == "k" and (isWaste(x, y - 1) or isWaste(x - 1, y - 1)) then return end
        if isInside(map, x, y) and tools.isAllowed(map.plane, x, y) then wanted[tools.key(x, y)] = letter end
    end
    if isSky then
        x2, y2 = max(x2, x1 + 1), max(y2, y1 + 1) -- some of it has to be seen under the pavement
        for y = y1, y2 + 1 do
            for x = x1 - 1, x2 + 1 do
                -- The first row is the pavement, but there's no room for it above the first row of the map.
                local isWall = x < x1 or x > x2 or y > y2
                -- Under the new walls there's no pavement over the old ones.
                local isOver = isWall and y > y1 and y <= y2 and at(x, y) == "k" and at(x, y - 1) == "." and at(x, y + 1) == "r"
                if not isWall or at(x, y) == "." or isOver then want(x, y, isWall and (y > y1 or y1 == 0) and "r" or "k") end
            end
        end
        -- What was dug next to it a moment ago becomes one with it.
        for side = -1, 1, 2 do
            local x = side < 0 and x1 - 1 or x2 + 1
            for y = y1 + 1, y2 do
                if at(x, y1) == "k" and at(x, y) == "r" and at(x + side, y) == "k" then want(x, y, "k") end
            end
        end
        return y1
    end
    -- As wide as the sewer that gets deeper.
    local over = at(x1, top) == "r" and top - 1 or top
    if x1 == x2 and at(x1, over) == "k" then
        if at(x1 + 1, over) == "k" then x2 = x1 + 1 elseif at(x1 - 1, over) == "k" then x1 = x1 - 1 end
    end
    local isDone = true
    for x = x1, x2 do
        for y = top, y2 do isDone = isDone and at(x, y) == "k" end
    end
    if isDone then return end
    for x = x1 - 1, x2 + 1 do
        -- The pavement covers walls, too.
        local own, isUnder = max(x1, min(x2, x)), false
        local isStreet = at(own, top) == "k" and at(own, top - 1) == "." and at(x, top - 1) == "."
        for y = top, y2 + 1 do
            local isWall = x < x1 or x > x2 or y > y2
            if isWall == (at(x, y) == ".") or isUnder and not isWall then want(x, y, isWall and not (isStreet and y == top) and "r" or "k") end
            isUnder = isUnder or at(x, y) ~= "." -- it may go out of the ground at its lower edge
        end
    end
    for x = x1, x2 do
        -- A street above.
        if isOpen[x] and at(x, top) == "r" and at(x, top - 1) == "." and top > 1 then
            for i = x - 1, x + 1 do
                if i >= 0 and i < map.width and at(i, top) == "r" and at(i, top - 1) == "." then want(i, top - 1, "k") end
            end
        end
    end
end

local function sewer(letter)
    return function(tools, map, x1, y1, x2, y2, removing)
        local at, wanted, street = read(tools, map), {}, nil
        if removing then
            for y = y1, y2 do
                for x = x1, x2 do
                    if isInside(map, x, y) and has("kp", at(x, y)) then
                        local isStreet = y > 0 and at(x, y - 1) == "." and at(x, y + 1) == "r"
                        wanted[tools.key(x, y)] = isStreet and "." or "r"
                    end
                end
            end
        else
            -- It goes on with one that is near, up too. One that was dragged out of the ground into the sky, or from there down,
            -- stands in the open air with all of its rows.
            local press = map.press
            local row = press and findStreet(at, press[1], press[2])
            local ground = press and not row and findGround(map, at, press[1], press[2])
            if row and x1 == x2 then
                local function isIn(i) return at(i, row + 1) == "k" end
                local d = isIn(x1) and 0 or isIn(x1 + 1) and 1 or -1
                x1, x2 = x1 + d, x2 + d
                if isIn(x1 + 1) then x2 = x1 + 1 elseif isIn(x1 - 1) then x1 = x1 - 1 end
            end
            -- In the air it's level with the street next to its wall.
            if press and not row and not ground and at(press[1], press[2]) == "." then
                row = findLevel(map, at, x1 - 2, x2 + 2, press[2])
            end
            local isTaller = row and y1 < row - 1 or ground and y1 < ground - 2
                or press and not row and not ground and at(press[1], press[2]) == "." -- high above the ground
            if row and isTaller then y2 = max(y2, row + 1) elseif row then y1, y2 = row, max(y2, row) end
            street = dig(tools, map, at, wanted, x1, y1, x2, y2, isTaller)
            for x = x1, x2 do
                local k = tools.key(x, y2 + 1)
                if wanted[tools.key(x, y2)] == "k" and y2 + 1 < map.height and (wanted[k] == "r" or not wanted[k] and at(x, y2 + 1) == "r") then
                    wanted[k] = letter
                end
            end
        end
        local open = {} -- what stays open
        for y = removing and y2 or y1 - 2, y2 + 2 do
            for x = x1 - 2, x2 + 2 do
                local k = tools.key(x, y)
                if not removing and at(x, y) == "k" and wanted[k] ~= "r" then open[#open + 1] = { x, y } end
            end
        end
        tools.change(map, wanted, {}, false, true)
        tools.finishLines(map)
        at = read(tools, map)
        for _, place in ipairs(open) do if at(place[1], place[2]) == "r" then return false end end
        -- In the open air it's there with its pavement and walls, or not at all.
        for k, letter in pairs(street and wanted or {}) do
            local x, y = tools.split(k)
            local new = at(x, y)
            if (letter == "k") ~= (new == "k") and (y > street or new == "r") then return false end
        end
    end
end

local function isSewer(tools, map, x, y) return has("kp", read(tools, map)(x, y)) end

-- Toxic waste next to a place or to the floor below it, with no wall between them. Returns its column and row.
local function findWaste(map, at, x, y)
    local row = y
    while row < min(map.height - 1, y + REACH) and has(".k", at(x, row)) do row = row + 1 end
    for _, j in ipairs({ row, row + 1, row - 1 }) do
        for side = -1, 1, 2 do
            for i = x, x + 2 * side, side do
                if at(i, j - 2) == "r" then break end
                if has("tw", at(i, j)) then return i, j end
            end
        end
    end
end

-- A pool in the floor of a sewer. In the ground or in a wall it gets a sewer of its own.
local function toxic(tools, map, x1, y1, x2, y2, removing)
    local at, wanted = read(tools, map), {}
    if removing then
        for y = y1, y2 + 1 do
            for x = x1, x2 do
                if has("tw", at(x, y)) then
                    local from, to = x, x
                    while from > 0 and has("tw", at(from - 1, y)) do from = from - 1 end
                    while to < map.width - 1 and has("tw", at(to + 1, y)) do to = to + 1 end
                    for i = from, to do wanted[tools.key(i, y)] = "r" end
                end
            end
        end
        tools.change(map, wanted, {})
        return tools.finishLines(map)
    end
    local x, y = map.press and max(x1, min(x2, map.press[1])) or floor((x1 + x2) / 2), min(y2, map.height - 3)
    local near, waste
    if map.press then near, waste = findWaste(map, at, map.press[1], map.press[2]) end
    if x2 - x1 < 2 and not near then x1, x2 = x - 1, x + 1 end
    x1, x2 = max(1, x1), min(map.width - 2, x2)
    for row = y, y + 2 do if not near and has("tw", at(x, row)) then return true end end -- it's already here
    local function want(column, row, letter)
        if isInside(map, column, row) and tools.isAllowed(map.plane, column, row) then wanted[tools.key(column, row)] = letter end
    end
    local pool -- the row right above toxic waste
    local ground = at(x, y) == "." and findGround(map, at, x, y)
    if ground and at(x, ground) == "k" then y = ground end
    if near then
        -- It goes on with the pool next to it, in a sewer up to the walls.
        pool = waste - 1
        local function isSewer(i) return at(i, pool - 1) == "k" and at(i, pool - 2) ~= "." end
        local first, last = min(x1, near), max(x2, near)
        if isSewer(near) then
            first, last = near, near
            while first > x1 and isSewer(first - 1) do first = first - 1 end
            while last < x2 and isSewer(last + 1) do last = last + 1 end
        end
        local isThere = true
        for i = first, last do isThere = isThere and has("tw", at(i, waste)) end
        if isThere then return true end
        x1, x2 = first, last
    elseif at(x, y) == "k" then
        while y < map.height - 1 and at(x, y + 1) == "k" do y = y + 1 end
        if at(x, y + 1) ~= "r" then return end
        local first, last = x, x
        local function isFloor(i) return at(i, y) == "k" and (at(i, y + 1) == "r" or has("tw", at(i, y + 1))) end
        while first > 0 and isFloor(first - 1) do first = first - 1 end
        while last < map.width - 1 and isFloor(last + 1) do last = last + 1 end
        local isAll = x1 <= first and x2 >= last and at(first - 1, y) == "r" and at(last + 1, y) == "r" and at(x, y - 1) == "k"
        x1, x2 = max(x1, first), min(x2, last)
        pool = isAll and y or y + 1
        -- A pool next to it on the same level becomes one with it.
        for i = x1 - 1, x2 + 1 do if has("tw", at(i, y + 1)) then pool = y end end
    else
        pool = ground or y
        -- Right under the surface there's no room for a sewer over it, so it starts at the street.
        if not ground and pool > 2 and at(x, pool - 1) == "r" and at(x, pool - 2) == "." then pool = pool - 1 end
        -- In the air it's level with the street next to it.
        if not ground and at(x, y) == "." then pool = (findLevel(map, at, x1 - 1, x2 + 1, y - 1) or y - 1) + 1 end
        local function isPool(i) return at(i, pool) == "k" and has("tw", at(i, pool + 1)) end
        -- Next to a sewer there would be no wall for it, so it goes a bit further.
        local function hasWalls(from, to)
            for row = pool, pool + 2 do
                for i = from, to do if not has(".r", at(i, row)) and not isPool(i) then return false end end
            end
            return from >= 0 and to < map.width
        end
        if not ground then
            local best
            for _, step in ipairs(NEARBY) do best = best or hasWalls(x1 - 1 + step, x2 + 1 + step) and step end
            if not best then return false end
            x1, x2 = x1 + best, x2 + best
            -- It becomes one with a pool behind a thin wall.
            if isPool(x1 - 2) then x1 = x1 - 1 end
            if isPool(x2 + 2) then x2 = x2 + 1 end
        end
    end
    if pool + 2 > map.height - 1 or pool < 2 or x2 - x1 < 1 then return end
    for i = x1 - 1, x2 + 1 do
        -- Under the open sky there's also a street over it.
        local above = at(i, pool - 1)
        if above == "." or above == "r" and i >= x1 and i <= x2 then want(i, pool - 1, "k") end
    end
    for i = x1, x2 do
        want(i, pool, "k")
        want(i, pool + 1, "t")
        if at(i, pool + 2) == "." then want(i, pool + 2, "r") end
    end
    for _, i in ipairs({ x1 - 1, x2 + 1 }) do
        for row = pool, pool + 2 do if at(i, row) == "." then want(i, row, "r") end end
    end
    tools.change(map, wanted, {}, false, true)
    tools.finishLines(map)
    -- Without the waste it would be only a hollow.
    at = read(tools, map)
    for i = x1, x2 do if not has("tw", at(i, pool + 1)) then return false end end
end

-- For selecting: a pool with the hollow that it lies in. When there's a sewer or a street over the hollow it can be moved there.
local function findPool(tools, map, x, y)
    local at = read(tools, map)
    local row = has("tw", at(x, y + 1)) and y + 1 or has("tw", at(x, y)) and y
    if not row then return end
    local x1, x2, depth = x, x, 0
    while has("tw", at(x1 - 1, row)) do x1 = x1 - 1 end
    while has("tw", at(x2 + 1, row)) do x2 = x2 + 1 end
    local function isRow(j, letter, from, to)
        for i = from, to do if at(i, j) ~= letter then return false end end
        return true
    end
    while at(x1 - 1, row - depth - 1) == "r" and at(x2 + 1, row - depth - 1) == "r" and isRow(row - depth - 1, "k", x1, x2) do
        depth = depth + 1
    end
    local top = row - depth - 1 -- what is over the hollow
    local isOpen = depth > 0 and isRow(top, "k", x1, x2)
    local found = { x1 = x1, y1 = row - 1, x2 = x2, y2 = row, sides = "lr", moves = isOpen and "x" or "" }
    local function change(wanted)
        tools.change(map, wanted, {}, map.erasing, true)
        tools.finishLines(map)
    end
    function found.remove()
        local wanted = {}
        for i = x1, x2 do
            for j = isOpen and top + 1 or row, row do wanted[tools.key(i, j)] = "r" end
        end
        change(wanted)
    end
    function found.draw(left, _, right)
        if right <= left or left < 1 or right >= map.width - 1 then return false end
        local wanted = {}
        for i = min(left, x1), max(right, x2) do
            local isNew, isOld = i >= left and i <= right, i >= x1 and i <= x2
            if isNew and not isOld and (isOpen and at(i, top) ~= "k" or not isRow(row, "r", i, i)) then return false end
            for j = top + 1, row + 1 do
                local k = tools.key(i, j)
                if j == row + 1 or isOld and not isNew then
                    if isNew and at(i, j) == "." or j <= row then wanted[k] = "r" end
                elseif isNew and not isOld then
                    if j < row and at(i, j) ~= "r" then return false end
                    wanted[k] = j < row and "k" or at(x1, row)
                end
            end
        end
        for _, i in ipairs({ left - 1, right + 1 }) do
            for j = top + 1, row do if at(i, j) == "." then wanted[tools.key(i, j)] = "r" end end
        end
        change(wanted)
    end
    return found
end

-- A pipe from the floor of a sewer or from the street down to the next sewer. Without a sewer at one of its ends it gets one.
local function pipe(tools, map, x1, y1, x2, y2, removing, isArea)
    local at, wanted = read(tools, map), {}
    if removing then
        for y = y1, y2 do
            for x = x1, x2 do
                if at(x, y) == "p" then
                    local top, bottom, left, right = y, y, x, x
                    while top > 0 and at(x, top - 1) == "p" do top = top - 1 end
                    while bottom < map.height - 1 and at(x, bottom + 1) == "p" do bottom = bottom + 1 end
                    while left > 0 and at(left - 1, y) == "p" do left = left - 1 end
                    while right < map.width - 1 and at(right + 1, y) == "p" do right = right + 1 end
                    for row = top, bottom do for i = left, right do wanted[tools.key(i, row)] = "r" end end
                end
            end
        end
        tools.change(map, wanted, {})
        return tools.finishLines(map)
    end
    local x = max(4, min(map.width - 6, floor((x1 + x2) / 2)))
    local y, length = y1, max(isArea and 1 or 4, y2 - y1)
    local function want(column, row, letter) wanted[tools.key(column, row)] = letter end
    local function isRow(row, letter, from, to)
        for i = from, to do if at(i, row) ~= letter then return false end end
        return true
    end
    local function isGround(row, from, to)
        for i = from, to do if at(i, row) ~= "r" and wanted[tools.key(i, row)] ~= "r" then return false end end
        return true
    end
    for row = y - 1, y + 1 do for i = x - 2, x + 2 do if at(i, row) == "p" then return end end end -- it's already here
    -- Where it begins.
    if at(x, y) == "." then
        local ground = findGround(map, at, x, y)
        if not ground then return end
        y = ground
    end
    while at(x, y) == "k" and y < map.height - 1 do y = y + 1 end
    if at(x, y) ~= "r" then return end
    local top = y
    while top > 1 and y - top < REACH and isRow(top - 1, "r", x - 2, x + 2) do top = top - 1 end
    local mouth = top - 1 -- the row of the floor
    if not isRow(mouth, "k", x - 1, x + 2) then
        -- From the street: the pavement stays over the upper end and reaches the ground on both sides, or a wall. Where there's no
        -- room for it, there may be some a bit further, or higher, over a hollow that gets filled.
        local function fits(middle, row)
            for side = -1, 1, 2 do
                for n = 0, 4 do
                    local i = middle + n * side
                    local own, above = at(i, row), at(i, row - 1)
                    if own == "r" and above == "r" and n > 1 then break end -- a wall
                    if above ~= "." or own ~= "." and own ~= "k" then return false end
                    local below = row + 1
                    while n < 4 and below <= mouth and at(i, below) == "." and has(".#", tools.letter(map, i, below - 1)) do below = below + 1 end
                    if n < 4 and at(i, below) ~= "r" then return false end
                end
            end
            return true
        end
        local isStreet = false
        for row = mouth, max(2, mouth - 2), -1 do
            for _, step in ipairs({ 0, -1, 1, -2, 2 }) do
                if not isStreet and fits(x + step, row) then x, mouth, isStreet = x + step, row, true end
            end
        end
        if isStreet then
            for side = -1, 1, 2 do
                for i = x, x + 3 * side, side do
                    if at(i, mouth) == "r" then break end
                    want(i, mouth, "k")
                    local below = mouth + 1
                    while at(i, below) == "." do
                        want(i, below, "r")
                        below = below + 1
                    end
                end
            end
            top = mouth + 1
            mouth = top
        elseif y - top >= REACH or mouth < 1 then
            mouth = max(3, isArea and y1 or y - 2)
            for row = mouth - 2, mouth do for i = x - 3, x + 3 do want(i, row, "k") end end
        else
            mouth = top
        end
    end
    -- Does the floor reach a wall? If not, the pipe gets a floor of its own, one row lower.
    local function isSuitable()
        if mouth == top or wanted[tools.key(x, mouth)] then return true end
        local i = x + 2
        while i < map.width - 1 and at(i, mouth) == "k" do
            if at(i, mouth - 1) == "." or at(i, mouth + 1) == "k" and not has("tw", at(i, mouth + 2)) then return false end
            i = i + 1
        end
        for column = x - 2, x + 2 do if at(column, mouth - 1) == "." then return false end end
        return at(i, mouth) == "r" and at(x + 2, mouth + 1) == "r" and at(x - 2, mouth + 1) == "r"
    end
    if not isSuitable() then mouth = mouth + 1 end
    if mouth >= top then
        if not isGround(mouth, x - 3, x + 3) then return end
        for i = x - 2, x + 2 do want(i, mouth, "k") end
    end
    -- Where it ends.
    local last = mouth + 1
    if not isGround(last, x - 2, x + 2) then return end
    while last < map.height - 1 and last - mouth <= REACH and isGround(last + 1, x - 2, x + 2) do last = last + 1 end
    if last - mouth > REACH or last >= map.height - 1 or at(x, last + 1) ~= "k" and not isRow(last + 1, "k", x, x) then
        -- There's no sewer below, or something else is in the way.
        last = min(last, mouth + length, map.height - 6)
        if last <= mouth then return end
        for row = last + 1, last + 3 do
            if not isRow(row, "r", x - 4, x + 4) then return end
            for i = x - 3, x + 3 do want(i, row, "k") end
        end
        for i = x - 3, x + 3 do want(i, last + 4, "o") end
    end
    for i = x - 1, x + 1 do
        for row = mouth + 1, last do want(i, row, "p") end
        want(i, last + 1, "k")
        want(i, mouth, "k")
    end
    want(x + 2, mouth, "k")
    want(x + 2, mouth + 1, "o")
    for k in pairs(wanted) do if not tools.isAllowed(map.plane, tools.split(k)) then return end end
    tools.change(map, wanted, {}, false, true)
    tools.finishLines(map)
    return x - 1, mouth + 1
end

local ladder, findLadder -- see below

-- A pipe with the ladder that is in it.
local function findWholePipe(tools, map, x, y)
    local at = read(tools, map)
    if at(x, y) ~= "p" then return end
    local x1, y1, x2, y2 = x, y, x, y
    while at(x1 - 1, y) == "p" do x1 = x1 - 1 end
    while at(x2 + 1, y) == "p" do x2 = x2 + 1 end
    while at(x, y1 - 1) == "p" do y1 = y1 - 1 end
    while at(x, y2 + 1) == "p" do y2 = y2 + 1 end
    local found = { x1 = x1, y1 = y1, x2 = x2, y2 = y2, moves = "x", adapts = true }
    local inside = findLadder(tools, map, x1 + 1, y1)
    function found.belongs(i, j) return inside ~= nil and i == inside.x1 and j >= inside.y1 and j <= inside.y2 end
    function found.remove()
        local wanted = {}
        for i = x1, x2 do
            for j = y1, y2 do wanted[tools.key(i, j)] = "r" end
        end
        -- Its upper end may be in a hollow of its own.
        local left, right, isHollow = x1, x2, true
        while at(left - 1, y1 - 1) == "k" and x1 - left < 3 do left = left - 1 end
        while at(right + 1, y1 - 1) == "k" and right - x2 < 3 do right = right + 1 end
        for i = left - 1, right + 1 do
            local isInside = i >= left and i <= right
            isHollow = isHollow and at(i, y1 - 1) == (isInside and "k" or "r") and at(i, y1 - 2) == "k"
        end
        if isHollow then for i = left, right do wanted[tools.key(i, y1 - 1)] = "r" end end
        tools.change(map, wanted, {}, map.erasing, true)
        tools.finishLines(map)
    end
    function found.draw(left)
        found.remove()
        local column, row = pipe(tools, map, left, y1, left + 2, y2, false, true)
        if not column then return false end
        if inside then ladder(tools, map, column + 1, row, column + 1, row) end
        return column, row
    end
    return found
end

-- A street lies on the ground. In the air it gets a wall below and goes on with what is next to it. Returns its rows by columns.
local function layStreet(tools, map, x1, x2, y, wanted)
    local at, rows = read(tools, map), {}
    x1, x2 = max(0, x1), min(map.width - 1, x2)
    local function onGround(x)
        local row = findGround(map, at, x, y)
        return row and at(x, row) == "r" and row - 1 or row
    end
    local from = map.press and max(x1, min(x2, map.press[1])) or x1
    local level = max(1, min(map.height - 2, onGround(from) or findLevel(map, at, x1, x2, y) or y))
    for side = -1, 1, 2 do
        local row = level
        for x = side < 0 and from or from + 1, side < 0 and x1 or x2, side do
            local own = onGround(x)
            if own then
                row = abs(own - level) <= 3 and own or level
            elseif at(x, y) == "." then
                own = row
                if not isLevel(map, at, x, row) then
                    -- Under a ceiling there has to be some room.
                    for above = max(row, y), max(0, row - 3), -1 do
                        if at(x, above) ~= "." then
                            own = min(map.height - 2, above + 4)
                            break
                        end
                    end
                end
                row = own
                if at(x, row + 1) == "." then wanted[tools.key(x, row)], wanted[tools.key(x, row + 1)] = "k", "r" end
            end
            rows[x] = own
        end
    end
    -- Is the ground around a place long enough for a street with both its ends? Steps often aren't. See `finishStreet`.
    local function hasLength(x, row)
        local function isAir(i) return i >= 0 and i < map.width and at(i, row - 2) == "." end
        local function goesOn(i) return isAir(i) and at(i, row - 1) ~= "r" and (at(i, row) == "r" or wanted[tools.key(i, row)] == "r") end
        local from, to = x, x
        while x - from < 4 and goesOn(from - 1) do from = from - 1 end
        while to - x < 4 and goesOn(to + 1) do to = to + 1 end
        local openLeft, openRight = isAir(from - 1), isAir(to + 1)
        if openLeft and at(from - 1, row - 1) == "r" then from = from + 1 end
        if openRight and at(to + 1, row - 1) == "r" then to = to - 1 end
        return to - from + 1 >= (openLeft and 3 or openRight and 2 or 1)
    end
    for x, row in pairs(rows) do
        if at(x, row) == "." and at(x, row + 1) == "r" and row > 0 and at(x, row - 1) == "." and hasLength(x, row + 1) then
            wanted[tools.key(x, row)] = "k"
        end
    end
    for k in pairs(wanted) do if not tools.isAllowed(map.plane, tools.split(k)) then wanted[k] = nil end end
    return rows
end

local function pavement(tools, map, x1, y1, x2, y2, removing)
    local at, wanted = read(tools, map), {}
    if removing then
        for x = x1, x2 do
            for y = y1, y2 + 1 do
                if at(x, y) == "k" and y > 0 and at(x, y - 1) == "." and at(x, y + 1) == "r" then wanted[tools.key(x, y)] = "." end
            end
        end
        tools.change(map, wanted, {}, true)
    else
        local row = layStreet(tools, map, x1, x2, y1, wanted)[x2]
        -- In the air it also goes on with a street behind a gap that would be too narrow, and it's long enough for both its ends.
        local function isStreet(x) return (wanted[tools.key(x, row)] or at(x, row)) == "k" and at(x, row - 1) == "." end
        local function extend(x)
            for y = row - 1, row + 1 do if x < 0 or x >= map.width or at(x, y) ~= "." then return false end end
            if not tools.isAllowed(map.plane, x, row) then return false end
            wanted[tools.key(x, row)], wanted[tools.key(x, row + 1)] = "k", "r"
            return true
        end
        if row and row > 0 and wanted[tools.key(x2, row + 1)] == "r" then
            local from, to = x1, x2
            for side = -1, 1, 2 do
                local x = side < 0 and from or to
                if isStreet(x) and not isStreet(x + side) and isStreet(x + 2 * side) then extend(x + side) end
            end
            while isStreet(from - 1) do from = from - 1 end
            while isStreet(to + 1) or to - from < 2 and extend(to + 1) do to = to + 1 end
            while to - from < 2 and extend(from - 1) do from = from - 1 end
        end
        tools.change(map, wanted, {}, false, true)
    end
    tools.finishLines(map)
end

-- A part of a street where nothing stands.
local function findPavement(tools, map, x, y)
    local at = read(tools, map)
    local function isStreet(i)
        return i >= 0 and i < map.width and (tools.letter(map, i, y) == "#" or tools.footOf[map.get(i, y)] ~= nil)
            and at(i, y) == "." and at(i + 1, y) == "."
            and (at(i, y + 1) == "k" or at(i + 1, y + 1) == "k")
    end
    if not isStreet(x) then return end
    local x1, x2 = x, x
    while isStreet(x1 - 1) do x1 = x1 - 1 end
    while isStreet(x2 + 1) do x2 = x2 + 1 end
    -- Over a sewer it has to stay, together with its ends on the ground, and also where it ends at a house.
    local function isHollow(i) return at(i, y + 1) == "k" and at(i, y + 2) ~= "r" end
    local canGo = false
    for i = x1 + 1, x2 do canGo = canGo or at(i, y + 1) == "k" and not isHollow(i - 1) and not isHollow(i) and not isHollow(i + 1) end
    if not canGo then return end
    local found = { x1 = x1, y1 = y, x2 = x2, y2 = y, sides = "lr" }
    function found.draw(left, _, right)
        if right < left then return false end
        if left > x1 then pavement(tools, map, x1, y, left - 1, y, true) end
        if right < x2 then pavement(tools, map, right + 1, y, x2, y, true) end
        if left < x1 then pavement(tools, map, left, y, x1 - 1, y) end
        if right > x2 then pavement(tools, map, x2 + 1, y, right, y) end
    end
    return found
end

-- Is there a street, or at least its two ends?
local function isPavement(tools, map, x, y)
    local at = read(tools, map)
    return at(x, y) == "." and at(x + 1, y) == "." and (at(x, y + 1) ~= "." or at(x + 1, y + 1) ~= ".")
end

local function fence(tools, map, x1, y1, x2, y2, removing)
    if removing then return tools.remove(map, x1, y1, x2, y2, "FG") end
    -- It doesn't reach the ends of a street.
    local wanted, before = {}, read(tools, map)
    local function groundAt(x) return x >= 0 and x < map.width and findGround(map, before, x, y1) end
    -- Next to the end of a street the ground is one row lower, and the street can go on there. One that hangs in the air gets longer.
    local function goesOn(x, inner)
        local a, b = { x, groundAt(x) }, { inner, groundAt(inner) }
        if a[2] == b[2] then return true elseif not b[2] then return false end
        if not a[2] then return before(inner, b[2]) == "k" and before(inner, b[2] + 2) == "." end
        for _, at in ipairs({ a, b }) do
            if before(at[1], at[2]) == "k" and before(at[1], at[2] + 1) == "r" then at[2] = at[2] + 1 end
        end
        return a[2] == b[2]
    end
    local first, last = goesOn(x1 - 1, x1) and x1 - 1 or x1, x2
    while last < x2 + 2 and goesOn(last + 1, last) do last = last + 1 end
    local rows = layStreet(tools, map, first, last, y1, wanted)
    if next(wanted) then tools.change(map, wanted, {}, false, true) end
    tools.finishLines(map)
    local at, isAny = read(tools, map), next(wanted) == nil
    for x = x1, x2 do
        local ground = rows[x]
        if ground and ground > 2 and at(x, ground) == "k" and map.get(x, ground - 1) == 101 and map.get(x, ground - 2) == wmEMPTY
            and tools.cornersOf(at, x, ground - 2) == "...." and tools.isAllowed(map.plane, x, ground - 1) then
            map.set(x, ground - 1, 27)
            map.set(x, ground - 2, 22)
            isAny = true
        end
    end
    tools.finishLines(map)
    return isAny -- a new street without it isn't what was asked for
end

-- Room for a house with the edge of its roof and with a piece of the street on both sides. `bottom` is its last row. Returns corners
-- that have to change, its tiles by keys, and how much of the street and of the ground isn't there yet. Nothing when something is
-- in the way.
local function findRoom(tools, map, at, left, width, height, bottom, isMoved)
    local wanted, painted, streets, walls = {}, {}, 0, 0
    if left < 0 or left + width + 1 >= map.width or bottom < height or bottom + 2 >= map.height then return end
    for x = left, left + width do
        for y = bottom - height + 1, bottom do
            if at(x, y) ~= "." or at(x + 1, y) ~= "." or not has(".FG#", tools.letter(map, x, y)) then return end
            if not isMoved and not tools.isAllowed(map.plane, x, y) then return end
            if x < left + width then painted[tools.key(x, y)] = true end
        end
    end
    for x = max(0, left - 1), left + width + 1 do
        local isWall = at(x, bottom) == "r"
        if isWall and x >= left and (x <= left + width or not isMoved) then return end
        if not isWall then
            local below = at(x, bottom + 1)
            if below == "r" or at(x, bottom) ~= "." then return end
            if below ~= "k" then streets = streets + 1 end
            wanted[tools.key(x, bottom + 1)] = "k"
            -- The ground comes up to it.
            local row = bottom + 2
            while row < map.height and row < bottom + REACH and at(x, row) == "." do row = row + 1 end
            local last = row < map.height and at(x, row) ~= "." and row - 1 or bottom + 2
            for y = bottom + 2, last do
                if not has(".#", tools.letter(map, x, y - 1)) then return end -- a ladder stands in the way
                if at(x, y) == "." then walls = walls + 1 end
                wanted[tools.key(x, y)] = "r"
            end
        end
    end
    return wanted, painted, streets, walls
end

-- A house stands on a street, and it brings one when there's none.
local function house(style)
    return function(tools, map, x1, y1, x2, y2, removing, isArea)
        if removing then return tools.remove(map, x1, y1, x2, y2, "h") end
        local at = read(tools, map)
        local middle = isArea and floor((x1 + x2) / 2) or x2
        if not isArea and tools.letter(map, x2, tools.fall(map, x2, y2)) == "h" then return end -- it's already here
        local ground = findGround(map, at, middle, y2) -- the row under the pavement, or the wall that a street is laid on
        local bottom = ground and (at(middle, ground) == "k" and ground - 1 or ground - 2) or min(y2, map.height - 4)
        local width, height = 8, 6
        if isArea and x2 - x1 >= 6 then width = x2 - x1 else x1 = middle - 4 end
        if isArea and y2 - y1 >= 4 then height = max(5, bottom - y1 + 1) end
        local isThere = true -- is all of it in another house that it would fall on?
        for y = bottom - height + 1, bottom do
            for x = x1, x1 + width - 1 do isThere = isThere and tools.letter(map, x, y) == "h" end
        end
        if isThere then return true end
        for _, step in ipairs(NEARBY) do
            local wanted, painted = findRoom(tools, map, at, x1 + step, width, height, bottom)
            if wanted then
                tools.change(map, wanted, painted)
                for row, list in pairs(build(style, width, height)) do
                    for column, tile in pairs(list) do map.set(x1 + step + column, bottom - height + 1 + row, tile) end
                end
                return tools.finishLines(map)
            end
        end
    end
end

-- Selecting. A house is everything that is joined with a place; when two stand side by side, the second one begins with its left wall.
local function isLeftWall(tile) return needsOf[tile] ~= nil and not has(needsOf[tile], "l") end
local ORDER = { "l", "r", "u", "d" }
local function wholeHouse(parts, map, x, y)
    local tools = parts.tools
    local list, seen, stamp = { { x, y } }, { [tools.key(x, y)] = true }, {}
    local x1, y1, x2, y2, isRed = x, y, x, y, false
    for i, place in ipairs(list) do -- it grows on the way
        local tile = map.get(place[1], place[2])
        isRed = isRed or RED_WALLS[tile] == true
        x1, y1, x2, y2 = min(x1, place[1]), min(y1, place[2]), max(x2, place[1]), max(y2, place[2])
        stamp[i] = { place[1], place[2], tile, own = true }
        for _, side in ipairs(ORDER) do
            local column, row = place[1] + SIDES[side][1], place[2] + SIDES[side][2]
            local isOther = side == "l" and isLeftWall(tile) or side == "r" and isLeftWall(map.get(column, row))
            if not isOther and not seen[tools.key(column, row)] and tools.letter(map, column, row) == "h" then
                seen[tools.key(column, row)] = true
                list[#list + 1] = { column, row }
            end
        end
    end
    stamp.width, stamp.height = x2 - x1 + 1, y2 - y1 + 1
    for _, cell in ipairs(stamp) do cell[1], cell[2] = cell[1] - x1, cell[2] - y1 end
    return list, nil, { brush = isRed and "Red house" or "White house", sides = tools.varied.sides(stamp) }
end

-- Puts it on the nearest street, or lays one.
local function moveHouse(parts, map, left, top, right, bottom, found)
    local tools, at = parts.tools, read(parts.tools, map)
    local x1, y1, x2, y2 = found.x1, found.y1, found.x2, found.y2
    local isMoved = right - left == x2 - x1 and bottom - top == y2 - y1
    local picture = { width = x2 - x1 + 1, height = y2 - y1 + 1 }
    for i, cell in ipairs(found.cells) do picture[i] = { cell[1] - x1, cell[2] - y1, cell[3], own = true } end
    if not isMoved then
        local new = tools.varied.resize(picture, right - left + 1, bottom - top + 1, left ~= x1, true)
        if not new or new.width == picture.width and new.height == picture.height then return end
        left, top, picture = left ~= x1 and x2 - new.width + 1 or x1, y2 - new.height + 1, new
    end
    local best, bestX, bestY, bestWanted, bestPainted
    for _, dy in ipairs(isMoved and NEARBY or { 0 }) do
        for _, dx in ipairs(isMoved and NEARBY or { 0 }) do
            local cost, x, y = abs(dx) + abs(dy), left + dx, top + dy
            if not best or cost < best then
                local wanted, painted, streets, walls = findRoom(tools, map, at, x, picture.width - 1, picture.height, y + picture.height - 1, true)
                if wanted then
                    if isMoved then cost = cost + (streets > 0 and 4 or 0) + (walls > 0 and 4 or 0) end
                    if not best or cost < best then best, bestX, bestY, bestWanted, bestPainted = cost, x, y, wanted, painted end
                end
            end
        end
    end
    if not best then return end
    tools.change(map, bestWanted, bestPainted)
    for _, cell in ipairs(picture) do map.set(bestX + cell[1], bestY + cell[2], cell[3]) end
    tools.finishLines(map)
end

local structures = {
    { brush = "White house", letters = "h", cells = wholeHouse, build = moveHouse, always = true, behind = { x = { F = "F", G = "G" } } },
    { brush = "Fence", letters = "FG", sides = "lr", pieces = true, base = function(_, row) return row == 0 and "F" or "G" end },
}

-- Houses that can be stretched, see brush/lib/varied.lua.
local houses = {
    hidden = true, alike = {}, examples = { -- walls without anything on them
        { { 33, 33, 33 }, { 39, 39, 39 }, { 42, 42, 42 }, { 49, 49, 49 }, { 67, 67, 67 } },
        { { 33, 33, 33 }, { 39, 39, 39 }, { 76, 76, 76 }, { 72, 72, 72 }, { 95, 95, 95 } },
    },
}
for _, one in ipairs(byFence) do houses.alike[one[1]], houses.alike[one[4]] = one[2], one[5] end
for _, style in ipairs({ STYLES.white, STYLES.red }) do
    for _, size in ipairs({ { 6, 5 }, { 7, 6 }, { 9, 9 }, { 12, 13 } }) do
        local rows, example = build(style, size[1], size[2]), {}
        for row = 0, #rows do
            example[row + 1] = {}
            for column = 0, size[1] do example[row + 1][column + 1] = rows[row][column] or -9 end
        end
        houses.examples[#houses.examples + 1] = example
    end
end

-- In a pipe the ladder takes all of it, in its middle.
function ladder(tools, map, x1, y1, x2, y2, removing)
    local line, at = tools.lineOf[165].line, read(tools, map)
    if removing then
        local painted = {}
        for y = y1, y2 do
            for x = x1, x2 do
                local own = tools.lineOf[map.get(x, y)]
                if own and own.line == line or has("lm", tools.letter(map, x, y)) then painted[tools.key(x, y)] = true end
            end
        end
        map.erasing = true
        tools.change(map, {}, painted)
        return tools.finishLines(map)
    end
    for x = x1, x2 do
        local column, from, last, isInside = x, y1, y2, at(x, y1) == "p"
        -- In a hollow right above a pipe it's the one in the pipe, too.
        for y = y1, y1 + 2 do
            if at(x, y) == "k" and at(x, y1) == "k" and at(x, y + 1) == "p" then last, isInside = max(last, y + 1), true end
        end
        for y = y1, last do
            if at(x, y) == "p" then
                local left, top, bottom = x, y, y
                while left > 0 and at(left - 1, y) == "p" do left = left - 1 end
                while top > 0 and at(x, top - 1) == "p" do top = top - 1 end
                while bottom < map.height - 1 and at(x, bottom + 1) == "p" do bottom = bottom + 1 end
                -- It begins at the upper end of the pipe, so another one doesn't go on into it from above.
                if not isInside and map.press and map.press[2] == y1 then return false end
                column = left + 1
                if tools.isAllowed(map.plane, x, y) then
                    map.set(left + 1, top - 1, 139)
                    for row = top, bottom do map.set(left + 1, row, 143) end
                end
                from = max(from, bottom + 1)
            end
        end
        tools.finishLines(map)
        if from <= y2 then
            local pipe -- the row above one
            for y = y2 + 1, from, -1 do
                if at(column, y + 1) == "p" or at(column + 1, y + 1) == "p" then pipe = y end
            end
            tools.paintLine(map, line, column, from, column, y2)
            tools.finishLines(map)
            if pipe and tools.lineOf[map.get(column, pipe)] then return false end -- it would cut the pipe
        end
    end
end

-- A ladder in a pipe, from its upper end down to the last tile below the pipe. It can't be anywhere else in the pipe.
function findLadder(tools, map, x, y)
    if not has("lm", tools.letter(map, x, y)) then return end
    local line, y1, y2 = tools.lineOf[165].line, y, y
    local function isPart(row)
        local own = tools.lineOf[map.get(x, row)]
        return has("lm", tools.letter(map, x, row)) or own and own.line == line
    end
    while tools.letter(map, x, y1) == "l" do y1 = y1 - 1 end
    while isPart(y2 + 1) do y2 = y2 + 1 end
    return { x1 = x, y1 = y1, x2 = x, y2 = y2 }
end

-- A single thing on a wall.
local function findOnWall(tile)
    return function(_, map, x, y) return map.get(x, y) == tile and { x1 = x, y1 = y, x2 = x, y2 = y, moves = "xy" } or nil end
end
local function onWall(tile, wall, other)
    return function(tools, map, x1, y1, x2, y2, removing)
        local at, plain = read(tools, map), tools.model().plain
        for y = y1, y2 do
            for x = x1, x2 do
                local corners = tools.cornersOf(at, x, y)
                if removing and map.get(x, y) == tile then
                    tools.plain(map, x, y)
                elseif not removing and (corners == wall or corners == other) and plain[map.get(x, y)] and tools.isAllowed(map.plane, x, y) then
                    map.set(x, y, tile)
                end
            end
        end
        tools.finishLines(map)
    end
end

return include("brushes") {
    terrain = {
        single = true, open = "kp", inside = "kp", tiles = tiles, like = like, complete = complete, costs = costs, cost = cost, keepsGaps = true, cover = "k",
        floors = { o = { own = true }, b = { own = true }, w = { own = true }, t = { walls = true, firm = 1 } },
        also = {
            kkkk = { 119, 120, 122, GRATING, 127 }, rrrr = { GRATING }, kkrk = { 103 }, kkkr = { 104 }, krkr = { 117, 125 },
            krkk = { 201 }, kkoo = { 129, 131, 133, 134, 135, 136 }, kkok = { 129, 131, 133, 134, 135, 136 }, kror = { 132 },
        },
    },
    things = {
        letters = letters, draw = draw, complete = finish, yields = "FGlm", structures = structures,
        corners = { G = "..kk", l = "pp??", m = "kkpp", h = onPavement },
    },
    varied = { houses },
    objects = {
        { logic = "GooCoverup", x = 16, y = 96, z = 8000, imageSets = { [148] = "LEVEL_GOOCOVERLEFT" } },
        { logic = "GooCoverup", x = 32, y = 96, z = 8000, imageSets = { [149] = "LEVEL_GOOCOVERCENTER" } },
        { logic = "GooCoverup", x = 64, y = 96, z = 8000, imageSets = { [150] = "LEVEL_GOOCOVERRIGHT" } },
        { logic = "GooCoverup", x = 16, y = 64, z = 8000, imageSets = { [197] = "LEVEL_SEWERCOVERUP1" } },
        { logic = "GooCoverup", x = 32, y = 64, z = 8000, imageSets = { [198] = "LEVEL_SEWERCOVERUP2" } },
        { logic = "GooCoverup", x = 48, y = 64, z = 8000, imageSets = { [199] = "LEVEL_SEWERCOVERUP3" } },
    },
    brushes = {
        { name = "Bricks", name_PL = "Cegły", icon = 110, fill = "r" },
        { name = "Sewer", name_PL = "Kanał", icon = 128, place = sewer("b"), own = isSewer, sizes = true },
        { name = "Sewer with a round floor", name_PL = "Kanał z okrągłym dnem", icon = 137, place = sewer("o"), own = isSewer, sizes = true },
        { name = "Pipe down", name_PL = "Rura w dół", icon = 147, drag = "column", place = pipe, find = findWholePipe },
        { name = "Toxic waste", name_PL = "Toksyczne ścieki", icon = 149, drag = "row", place = toxic, find = findPool },
        { name = "Pavement", name_PL = "Chodnik", icon = 101, drag = "row", place = pavement, find = findPavement,
            own = isPavement },
        { name = "Fence", name_PL = "Płot", icon = 22, drag = "row", place = fence },
        { name = "White house", name_PL = "Biały dom", icon = 51, least = { 7, 5 }, place = house(STYLES.white) },
        { name = "Red house", name_PL = "Czerwony dom", icon = 81, least = { 7, 5 }, place = house(STYLES.red), own = "h" },
        { name = "Ladder", name_PL = "Drabina", icon = 18, place = ladder, find = findLadder,
            line = { 16, 18, 20, on = { k = { 164, 165, 166 } }, foot = { [101] = 25 }, pure = true, from = "l" } },
        { name = "Grating", name_PL = "Krata", icon = GRATING, drag = "paint", place = onWall(GRATING, "rrrr", "kkkk"),
            find = findOnWall(GRATING) },
        { name = "Valve", name_PL = "Zawór", icon = 122, drag = "move", place = onWall(122, "kkkk"), find = findOnWall(122) },
    },
}
