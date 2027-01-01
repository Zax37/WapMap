-- Brushes of level 9. brush/README.md describes the fields.
--
-- Everything here is built of parts that join each other. Their letters:
--   P a thin post, H planks with a thin post, D planks, V planks with a net under them, N a net, R ropes, C a conveyor belt,
--   T and U the left and the right half of a thick post, W boards, K planks on top of boards, L the same with a net, M a net on
--   boards, S the top of a beach, I sand, J the shore, O water, g grass, X rock.

local masts = include("level9masts")
local letters = { -- the first tile of each is only what a brush puts before it's drawn
    P = { 32, 33, 34, 43, 111, 143, 65, 67, 68 }, H = { 38, 37, 39, 42, 47, 60, 61 }, D = { 55, 49, 54, 59 }, V = { 52 },
    N = { 58, 64 }, R = { 66 }, C = { 107, 103, 104, 105, 106, 108, 159 }, T = { 62, 40, 44, 50, 56, 109 },
    U = { 63, 41, 45, 51, 57, 110 }, W = { 10, 13, 14, 81, 82, 160, 162 }, K = { 91, 89, 90, 92 }, L = { 95 },
    M = { 96, 97, 161 }, S = { 148, 146, 144, 145, 149, 154, 155, 156 }, I = { 147 }, J = { 157 }, O = { 158 },
    g = { 152, 151, 153 }, X = { 167, 163, 164, 165, 166, 168 },
}
local kindOf = {} -- [tile] = letter
for letter, tiles in pairs(letters) do
    for _, tile in ipairs(tiles) do kindOf[tile] = letter end
end
local min, max, abs = math.min, math.max, math.abs
local LONGEST = 40 -- how far ropes and nets look for something to hang from
local NEAR = 3 -- how many rows from the cursor a beach goes on, and planks of a net are joined with other ones
local ROOM = 2 -- so many rows are at least between two floors in a wall
local PLANKS, BOARDS = "DHVKL", "WKLM"
local function has(list, letter) return list:find(letter, 1, true) ~= nil end

-- Thick posts may hang right under each other: a lower end and then a top. A new piece between them joins them.
local function isGap(tile, dx, dy) return tile(dx, dy) == 109 and tile(dx, dy + 1) == 40 or tile(dx, dy) == 110 and tile(dx, dy + 1) == 41 end

-- Can planks or a belt lean on the thick post next to it? Not at its top, and not at its lower end.
local function isBody(near, dx, tile)
    local letter = near(dx, 0)
    for dy = -2, 0 do if isGap(tile, dx, dy) then return false end end
    return near(dx, -1) == letter and near(dx, -2) == letter and has("S?" .. letter, near(dx, 1))
end

-- Do planks go on from this side?
local function joins(near, dx, tile)
    local letter = near(dx, 0)
    if has(PLANKS, letter) or letter == "?" then return true end
    if letter == "X" then return dx > 0 and near(dx, -1) == "X" end
    return letter == (dx < 0 and "U" or "T") and isBody(near, dx, tile)
end

local draw = {}

local function planks(letter)
    return function(near, tile)
        local left, right = joins(near, -1, tile) or near(-1, 0) == "C", joins(near, 1, tile) or near(1, 0) == "C"
        local above = near(0, -1) == "P" or letter == "H" and near(0, -1) == "H"
        local below = near(0, 1) == "P" or letter == "H" and has("HS", near(0, 1))
        if has("WM", near(0, 1)) then return 91 end
        if near(0, 1) == "N" then return 52 end
        if above and (below or not left or not right) then return not left and 42 or not right and 47 or 38 end
        if above then return 39 end
        if below then return not left and 37 or not right and 61 or 60 end
        if not left or not right then return left and 59 or 54 end
        return { 55, 49, usual = 55 }
    end
end
draw.D, draw.H, draw.V = planks("D"), planks("H"), planks("V")

function draw.C(near, tile)
    if not has("C?", near(-1, 0)) then return joins(near, -1, tile) and 103 or 105 end
    if not has("C?", near(1, 0)) then return joins(near, 1, tile) and 104 or 108 end
    if near(-1, 0) == "C" and not has("C?", near(-2, 0)) then return 106 end
    return near(0, 1) == "P" and 159 or 107
end

-- Is there nothing over a thin post that holds it?
local function isTop(near, tile, dy)
    local above = near(0, dy - 1)
    if masts.isMast[tile(0, dy - 1)] then return false end
    if above == "C" then return tile(0, dy - 1) ~= 107 and tile(0, dy - 1) ~= 159 end
    return not has("PHDV?" .. BOARDS, above)
end
function draw.P(near, tile, _, x, y)
    if isTop(near, tile, 0) then return 111 end
    if near(0, -1) == "P" and isTop(near, tile, -1) or masts.isMast[tile(0, -1)] then return 143 end
    if not has("PHDVCSX?" .. BOARDS, near(0, 1)) then return 32 end
    local left, right = near(-1, 0) == "R", near(1, 0) == "R"
    if left or right then return left and right and 67 or left and 68 or 65 end
    return { 43, 33, 34, usual = (x * 7 + y * 5) % 23 == 0 and 34 or (x * 7 + y * 5) % 23 == 11 and 33 or 43 }
end

-- Both halves of a thick post go together. In a few places the original map has the left one twice.
local function isTwice(tile, dx) return tile(dx, 0) == 44 and tile(dx + 1, 0) == 44 end
local function half(letter, other, side, tiles)
    return function(near, tile, _, x, y)
        if near(-side, 0) ~= other and not isTwice(tile, 0) then return end
        local function goesOn(dy) return near(0, dy) == "?" or near(0, dy) == letter and not isGap(tile, 0, min(dy, 0)) end
        if not goesOn(-1) then return tiles.top end
        if not goesOn(-2) and near(0, -1) ~= "?" then return tiles.rope end
        if not goesOn(1) and near(0, 1) ~= "S" then return tiles.bottom end
        if has("C" .. PLANKS, near(side, 0)) then return tiles.planks end
        local another = tile(-side, 0)
        if side > 0 and (another == 56 or another == 62) then return another == 56 and tiles.ring or tiles.middle end
        return { tiles.middle, tiles.ring, usual = (y + x * 3) % 6 == 0 and tiles.ring or tiles.middle }
    end
end
local drawLeft = half("T", "U", -1, { top = 40, rope = 44, middle = 62, ring = 56, planks = 50, bottom = 109 })
function draw.T(near, tile, ...) return isTwice(tile, -1) and 45 or drawLeft(near, tile, ...) end
draw.U = half("U", "T", 1, { top = 41, rope = 45, middle = 63, ring = 57, planks = 51, bottom = 110 })

function draw.R(near)
    local left, right = near(-1, 0), near(1, 0)
    if left == "U" and near(-1, -1) ~= "U" or right == "T" and near(1, -1) ~= "T" then return end
    return has("RPU?", left) and has("RPT?", right) and 66 or nil
end
function draw.N(near)
    if not has("NDHV", near(0, -1)) then return end
    return near(0, 1) == "N" and 58 or 64
end

-- Where a place lies in a row of boards: "first", "second", "last" or "middle".
local function place(near, row)
    local function isWall(dx) return has(row .. (dx < 0 and "U?" or "T?"), near(dx, 0)) end
    if not isWall(-1) then return "first" end
    if not isWall(1) then return "last" end
    return has(row, near(-1, 0)) and not isWall(-2) and "second" or "middle"
end
function draw.W(near)
    local where = place(near, BOARDS)
    if where == "first" then return has("?ISCT" .. BOARDS, near(0, 1)) and 10 or 81 end
    if where == "last" then return 14 end
    if where == "second" then return { 82, 162, usual = 82 } end
    return { 13, 160, 162, usual = 13 }
end
function draw.M(near)
    local where = place(near, BOARDS)
    if where == "first" or where == "last" then return draw.W(near) end
    if near(0, -1) == "L" or near(0, -1) == "M" then return near(0, 1) == "M" and 96 or 97 end
    return near(0, 1) == "M" and 161 or draw.W(near)
end
local function top(near)
    if not has("WM", near(0, 1)) then return 55 end
    local where = place(near, "WMKL")
    if near(0, 1) == "M" and (where == "middle" or where == "second") then return 95 end
    return where == "first" and 89 or where == "second" and 90 or where == "last" and 92 or 91
end
draw.K, draw.L = top, top

-- The beach: always sand with water below it.
local function sand(near, _, _, x)
    local above = near(0, -1)
    if has("SI?", above) then return 147 end
    if above == "T" or above == "U" then return above == "T" and 145 or 149 end
    if above == "P" or above == "H" then return 144 end
    if has(BOARDS, above) then return 147 end
    if above == "g" then
        local tile = draw.g(near, -1)
        return tile == 151 and 154 or tile == 153 and 156 or 155
    end
    return x % 2 == 0 and 148 or 146
end
draw.S, draw.I = sand, sand
function draw.J() return 157 end
function draw.O() return 158 end
-- Grass goes on behind a thin post.
function draw.g(near, row)
    local dy = type(row) == "number" and row or 0
    if dy == 0 and not has("SI", near(0, 1)) then return end
    local function goesOn(side)
        local next = near(side, dy)
        return next == "g" or next == "?" or next == "P" and near(2 * side, dy) == "g"
    end
    return not goesOn(-1) and 151 or not goesOn(1) and 153 or 152
end

function draw.X(near)
    local left, above = has("X?", near(-1, 0)), has("X?", near(0, -1))
    if not above then return left and 164 or 163 end
    if not left then return has("C" .. PLANKS, near(-1, 0)) and 168 or 166 end
    return near(-1, -1) ~= "X" and near(-1, -1) ~= "?" and 165 or 167
end

-- Finishing: what is too short grows into empty places, and goes away when there's no room, or when something was erased.
local complete = {}
local function put(map, x, y, letter) map.set(x, y, letters[letter][1]) end
local function empty(map, x, y) map.set(x, y, wmEMPTY) end
-- Goes from a place while letters are the same, returns the last place.
local function follow(tools, map, x, y, dx, dy, set)
    while has(set, tools.letter(map, x + dx, y + dy)) do x, y = x + dx, y + dy end
    return x, y
end

-- Makes a row longer, or does nothing when there's no room.
local function growRow(tools, map, x1, x2, y, letter, shortest)
    local left, right = x1, x2
    while right - left + 1 < shortest do
        if map.erasing then
            return false
        elseif tools.letter(map, right + 1, y) == "." then
            right = right + 1
        elseif tools.letter(map, left - 1, y) == "." then
            left = left - 1
        else
            return false
        end
    end
    for x = left, right do
        if x < x1 or x > x2 then put(map, x, y, letter) end
    end
    return true
end

local function seen(tools, map, x, y)
    return function(dx, dy) return tools.letter(map, x + dx, y + dy) end, function(dx, dy) return map.get(x + dx, y + dy) end
end

function complete.P(tools, map, x, y)
    local _, y1 = follow(tools, map, x, y, 0, -1, "P")
    local _, y2 = follow(tools, map, x, y, 0, 1, "P")
    local near, tile = seen(tools, map, x, y1)
    local isFree = isTop(near, tile, 0)
    local stands = has("HDVCSX?" .. BOARDS, tools.letter(map, x, y2 + 1))
    -- Ropes need a piece of a post with nothing else on it.
    local first, last
    for row = y1, y2 do
        if tools.letter(map, x - 1, row) == "R" or tools.letter(map, x + 1, row) == "R" then first, last = first or row, row end
    end
    local shortest = (isFree and 2 or 0) + (stands and 0 or 1)
    local function grow(dy)
        local row = dy < 0 and y1 - 1 or y2 + 1
        if map.erasing or tools.letter(map, x, row) ~= "." then return false end
        put(map, x, row, "P")
        if dy < 0 then y1 = row else y2 = row end
        return true
    end
    while isFree and first and first < y1 + 2 and grow(-1) do end
    while not stands and last and last == y2 and grow(1) do end
    while y2 - y1 + 1 < shortest do
        if not (not stands and grow(1) or isFree and grow(-1)) then
            for row = y1, y2 do empty(map, x, row) end
            return
        end
    end
    if first and (isFree and first < y1 + 2 or not stands and last == y2) then
        for row = y1, y2 do
            for side = -1, 1, 2 do
                if tools.letter(map, x + side, row) == "R" and (row < y1 + 2 or row == y2) then empty(map, x + side, row) end
            end
        end
    end
end

local function completePlanks(tools, map, x, y)
    local x1, x2 = follow(tools, map, x, y, -1, 0, "DHV"), follow(tools, map, x, y, 1, 0, "DHV")
    local function isJoined(column, side)
        local near, tile = seen(tools, map, column, y)
        return joins(near, side, tile) or near(side, 0) == "C"
    end
    local left, right = isJoined(x1, -1), isJoined(x2, 1)
    local first, last = x1, x2 -- a net hangs only from planks that go on to both sides
    if not left and not right and x1 == x2 then
        if not growRow(tools, map, x1, x2, y, "D", 2) then return empty(map, x1, y) end
        return
    end
    for _, side in ipairs({ not left and -1 or 0, not right and 1 or 0 }) do
        local column = side < 0 and first or last
        if side ~= 0 and tools.letter(map, column, y + 1) == "N" and tools.letter(map, column + side, y) == "." then
            local isCut = map.erasing and (map.isArea or has(PLANKS, kindOf[map.original(column + side, y)] or "-"))
            if not isCut then
                put(map, column + side, y, "D")
            else
                local _, last = follow(tools, map, column, y, 0, 1, "N")
                for row = y + 1, last do empty(map, column, row) end
            end
        end
    end
    -- An end with a post above has one below, too.
    for _, column in ipairs({ not left and x1 or -1, not right and x2 or -1 }) do
        if column >= 0 and tools.letter(map, column, y - 1) == "P" and tools.letter(map, column, y + 1) == "." then
            put(map, column, y + 1, "P")
        end
    end
end
complete.D, complete.H, complete.V = completePlanks, completePlanks, completePlanks

function complete.C(tools, map, x, y)
    local x1, x2 = follow(tools, map, x, y, -1, 0, "C"), follow(tools, map, x, y, 1, 0, "C")
    if x1 > 0 and x2 < map.width - 1 and not growRow(tools, map, x1, x2, y, "C", 3) then
        for column = x1, x2 do empty(map, column, y) end
    end
end

function complete.W(tools, map, x, y)
    local x1, x2 = follow(tools, map, x, y, -1, 0, BOARDS), follow(tools, map, x, y, 1, 0, BOARDS)
    -- Planks lie on the whole width of a wall.
    for column = x1, x2 do
        if has("KL", tools.letter(map, column, y)) then return complete.K(tools, map, column, y) end
    end
    local left, right = has("U?", tools.letter(map, x1 - 1, y)), has("T?", tools.letter(map, x2 + 1, y))
    if not growRow(tools, map, x1, x2, y, "W", 1 + (left and 0 or 1) + (right and 0 or 1)) then
        for column = x1, x2 do empty(map, column, y) end
    end
end
complete.M = complete.W

-- Planks on a wall that have lost a part go whole, and only the wall stays. Returns false when there was nothing to do.
local function stripWall(tools, map, x, y)
    local function before(column) return kindOf[map.original(column, y)] or "-" end
    local x1, x2, isLost = x, x, false
    while has("KL", before(x1 - 1)) do x1 = x1 - 1 end
    while has("KL", before(x2 + 1)) do x2 = x2 + 1 end
    for column = x1 - 1, x2 + 1 do
        local isEnd = column < x1 or column > x2
        if tools.letter(map, column, y) == "." and has(isEnd and "DH" or "KL", before(column)) then
            local under = isEnd and (column < x1 and x1 or x2) or column
            isLost = isLost or has(BOARDS, tools.letter(map, under, y + 1))
        end
    end
    for column = x1, isLost and x2 or x1 - 1 do
        local letter = tools.letter(map, column, y)
        if has("KL", letter) or letter == "." and not map.isArea then put(map, column, y, before(column) == "L" and "M" or "W") end
    end
    return isLost
end

function complete.K(tools, map, x, y)
    if map.erasing and stripWall(tools, map, x, y) then return end
    local x1, x2 = follow(tools, map, x, y, -1, 0, BOARDS), follow(tools, map, x, y, 1, 0, BOARDS)
    for column = x1, x2 do
        if not has("KL", tools.letter(map, column, y)) then put(map, column, y, "K") end
    end
    while has("WM", tools.letter(map, x1 - 1, y + 1)) and has(".DHPg", tools.letter(map, x1 - 1, y)) do
        x1 = x1 - 1
        put(map, x1, y, "K")
    end
    while has("WM", tools.letter(map, x2 + 1, y + 1)) and has(".DHPg", tools.letter(map, x2 + 1, y)) do
        x2 = x2 + 1
        put(map, x2, y, "K")
    end
    -- They stick out on both sides, or lean on something.
    for _, column in ipairs({ x1 - 1, x2 + 1 }) do
        local letter = tools.letter(map, column, y)
        if letter == "." or letter == "g" then put(map, column, y, "D") elseif letter == "P" then put(map, column, y, "H") end
    end
end
complete.L = complete.K

-- The first and the last row of a thick post.
local function findThick(tools, map, x, y)
    local function goesOn(row, dy)
        return tools.letter(map, x, row + dy) == "T" and (tools.letter(map, x + 1, row + dy) == "U" or map.get(x + 1, row + dy) == 44)
            and not isGap(function(dx, j) return map.get(x + dx, j) end, 0, min(row, row + dy))
    end
    local y1, y2 = y, y
    while goesOn(y1, -1) do y1 = y1 - 1 end
    while goesOn(y2, 1) do y2 = y2 + 1 end
    return y1, y2
end

local function completeThick(tools, map, x, y)
    if tools.letter(map, x, y) == "U" then x = x - 1 end
    local function isPost(row) return tools.letter(map, x, row) == "T" and tools.letter(map, x + 1, row) == "U" end
    if not isPost(y) then return end
    local y1, y2 = findThick(tools, map, x, y)
    local stands = tools.letter(map, x, y2 + 1) == "S" and tools.letter(map, x + 1, y2 + 1) == "S"
    local function grow(row)
        if map.erasing or tools.letter(map, x, row) ~= "." or tools.letter(map, x + 1, row) ~= "." then return false end
        put(map, x, row, "T")
        put(map, x + 1, row, "U")
        return true
    end
    while y1 > 0 and y2 - y1 + 1 < (stands and 2 or 3) do
        if not stands and grow(y2 + 1) then
            y2 = y2 + 1
        elseif grow(y1 - 1) then
            y1 = y1 - 1
        else
            for row = y1, y2 do
                empty(map, x, row)
                empty(map, x + 1, row)
            end
            return
        end
    end
end
complete.T, complete.U = completeThick, completeThick

function complete.N(tools, map, x, y)
    if tools.letter(map, x, y - 1) == "N" or tools.letter(map, x, y + 1) ~= "." then return end
    if map.erasing then empty(map, x, y) else put(map, x, y + 1, "N") end
end

function complete.g(tools, map, x, y)
    local function isAlone() return tools.letter(map, x - 1, y) ~= "g" and tools.letter(map, x + 1, y) ~= "g" end
    if not isAlone() then return end
    for _, side in ipairs({ 1, -1 }) do
        if not map.erasing and tools.letter(map, x + side, y) == "." and has("SI", tools.letter(map, x + side, y + 1)) then
            return put(map, x + side, y, "g")
        end
    end
    empty(map, x, y)
end

-- Under the sand there's the shore, and then water.
local WATER = 5
local function completeBeach(tools, map, x, y)
    local _, y2 = follow(tools, map, x, y, 0, 1, "SI")
    local below = tools.letter(map, x, y2 + 1)
    if below == "J" or below == "?" then return end
    for row = y2 + 1, y2 + 2 + WATER do put(map, x, row, row == y2 + 1 and "J" or "O") end
end
complete.S, complete.I = completeBeach, completeBeach
function complete.J(tools, map, x, y)
    if not has("SI", tools.letter(map, x, y - 1)) then empty(map, x, y) end
end
function complete.O(tools, map, x, y)
    if not has("JO", tools.letter(map, x, y - 1)) then empty(map, x, y) end
end

local function finish(tools, map, x, y)
    for row = y - 1, y do masts.finish(tools, map, x, row) end
    for row = y - 1, y + 1 do
        for column = x - 1, x + 1 do
            local own = complete[tools.letter(map, column, row)]
            if own then own(tools, map, column, row) end
        end
    end
end

-- Brushes. Each one tells what to put in a place, by what's there: a letter, or nothing to leave it.
local function clear(tools, map, x1, y1, x2, y2, isTaken)
    local painted = {}
    for y = y1, y2 do
        for x = x1, x2 do
            if isTaken(tools.letter(map, x, y), x, y) then painted[tools.key(x, y)] = true end
        end
    end
    if next(painted) then tools.change(map, {}, painted) end
end

-- Is any of it left in the end? When not, there was no room for it, and nothing changes.
local function isThere(tools, map, list, own)
    for _, one in ipairs(list) do if has(own, tools.letter(map, one[1], one[2])) then return true end end
    return false
end

local function painter(own, choose)
    return function(tools, map, x1, y1, x2, y2, removing, isArea)
        if removing then return tools.remove(map, x1, y1, x2, y2, own) end
        local list, isOld = {}, false
        for y = y1, y2 do
            for x = x1, x2 do
                local letter = tools.letter(map, x, y)
                isOld = isOld or has(own, letter)
                local new = letter ~= "?" and tools.isAllowed(map.plane, x, y) and choose(letter, tools, map, x, y, isArea, y1)
                if new and new ~= letter then list[#list + 1] = { x, y, new, letter } end
            end
        end
        clear(tools, map, x1, y1, x2, y2, function(letter, x, y)
            return letter == "x" and tools.isAllowed(map.plane, x, y) and choose(letter, tools, map, x, y, isArea, y1)
        end)
        if #list == 0 then return isOld end
        for _, one in ipairs(list) do put(map, one[1], one[2], one[3]) end
        tools.finishLines(map)
        return isThere(tools, map, list, own)
    end
end

-- A post goes on from the one that is right next to the cursor, so that it stays straight when the hand shakes.
local function align(tools, map, x, y, letter)
    if map.press then x, y = map.press[1], map.press[2] end
    for _, column in ipairs({ x, x - 1, x + 1 }) do
        for row = y - 1, y + 1 do
            if tools.letter(map, column, row) == letter then return column end
        end
    end
    return x
end

local paintThin = painter("PH", function(letter)
    if has(".RgxN", letter) then return "P" end
    return has("DV", letter) and "H" or nil
end)
local function thinPost(tools, map, x1, y1, x2, y2, removing, isArea)
    if not removing and not isArea then
        x1 = align(tools, map, x1, y1, "P")
        x2 = x1
    end
    return paintThin(tools, map, x1, y1, x2, y2, removing, isArea)
end

local function thickPost(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then return tools.remove(map, x1, y1, x2, y2, "TU") end
    if not isArea then
        x1 = align(tools, map, x1, y1, "T")
        if x1 + 1 >= map.width then x1 = x1 - 1 end
    end
    local list = {}
    for x = x1, max(x1, x2 - 1), 2 do
        local function isTaken(letter, column) return not has(".SIJO?", letter) and letter ~= (column == x and "T" or "U") end
        for y = y1, y2 do
            if has("SIJO?", tools.letter(map, x, y)) or has("SIJO?", tools.letter(map, x + 1, y))
                or not tools.isAllowed(map.plane, x, y) then
                y2 = y - 1
                break
            end
        end
        clear(tools, map, x, y1, x + 1, y2, isTaken)
        for y = y1, y2 do
            put(map, x, y, "T")
            put(map, x + 1, y, "U")
            list[#list + 1] = { x, y }
        end
    end
    tools.finishLines(map)
    return isThere(tools, map, list, "T")
end

local boards = painter(BOARDS, function(letter) return not has("TUSIJO", letter) and "W" or nil end)
local rock = painter("X", function(letter) return not has("SIJO", letter) and "X" or nil end)
local belt = painter("C", function(letter) return has(".DHVPRgNx", letter) and "C" or nil end)
local deck = painter("DHVKL", function(letter, tools, map, x, y, _, y1)
    if has("WM", letter) then
        -- One of several rows lies on a wall, and not right above or below another one.
        if y > y1 and has("WM", tools.letter(map, x, y - 1)) then return end
        for dy = -ROOM, ROOM do
            if has("KL", tools.letter(map, x, y + dy)) then return end
        end
    end
    if has(".RgxC", letter) then return "D" end
    return letter == "P" and "H" or letter == "W" and "K" or letter == "M" and "L" or letter == "N" and "V" or nil
end)

-- Ropes hang between two posts.
local function ropes(tools, map, x1, y1, x2, y2, removing)
    if removing then return tools.remove(map, x1, y1, x2, y2, "R") end
    for y = y1, y2 do
        for x = x1, x2 do
            local left, right = x, x
            while x - left < LONGEST and tools.letter(map, left, y) == "." do left = left - 1 end
            while right - x < LONGEST and tools.letter(map, right, y) == "." do right = right + 1 end
            if right - left > 1 and has("PU", tools.letter(map, left, y)) and has("PT", tools.letter(map, right, y))
                and tools.isAllowed(map.plane, x, y) then
                for column = left + 1, right - 1 do put(map, column, y, "R") end
            end
        end
    end
    tools.finishLines(map)
end

-- The first and the last row of a net next to a place, with the planks that are only there for it.
local function findNet(tools, map, x, y)
    local function isNet(i, j) return has("VNM", tools.letter(map, i, j)) end
    for _, row in ipairs({ y, y + 1, y - 1 }) do
        for _, column in ipairs({ x, x - 1, x + 1, x - 2, x + 2 }) do
            if isNet(column, row) then
                local top, bottom = row, row
                while isNet(column, top) and isNet(column, top - 1) do top = top - 1 end
                while isNet(column, bottom + 1) do bottom = bottom + 1 end
                return column, top, bottom
            end
        end
    end
end

-- A net hangs from the planks above, down to the cursor. On boards it may begin anywhere, and elsewhere it gets planks. The one
-- drawn as a rectangle hangs only from planks right above it. A stroke goes on with a net that is near, and all of it gets planks in
-- the same row, the one from the place where the button went down.
local function net(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then return tools.remove(map, x1, y1, x2, y2, "NM") end
    local reach, planks = isArea and not map.press and 2 or LONGEST, nil
    -- What a net in this column is made of, the row where it begins, and whether it hangs from something there.
    local function begin(x, y)
        local letter = tools.letter(map, x, y)
        if has("DVHKL", letter) then
            y = y + 1
            letter = tools.letter(map, x, y)
        end
        local own = has("WM", letter) and "M" or has(".gN", letter) and "N" or nil
        if not own then return end
        local set, top = own == "M" and "WM" or ".gN", y
        while y - top < reach and has(set, tools.letter(map, x, top - 1)) do top = top - 1 end
        local above = tools.letter(map, x, top - 1)
        local hangs = own == "M" and has("KL", above) or own == "N" and has("DHV", above)
        return own, hangs and top or y, hangs
    end
    if map.press then
        local i, row = map.press[1], map.press[2]
        local column, top, bottom = findNet(tools, map, i, row)
        if not column then
            -- Or with the one above whose planks it hangs from after a click.
            while map.press[2] - row < reach and has(".g", tools.letter(map, i, row - 1)) do row = row - 1 end
            if has("DVN", tools.letter(map, i, row - 1)) then
                column, top = findNet(tools, map, i, row - 1)
                bottom = map.press[2]
            end
        end
        if column and y1 >= top - 1 then
            y1, y2 = top, y2 - y1 < 2 and bottom or max(y2, top)
        elseif column and tools.letter(map, column, top) == "V" then
            -- It goes up. Planks as wide as the net were only there for it.
            local left, right = column, column
            while tools.letter(map, left - 1, top) == "V" do left = left - 1 end
            while tools.letter(map, right + 1, top) == "V" do right = right + 1 end
            local isOwn = true
            for _, side in ipairs({ -1, 1 }) do
                local i = side < 0 and left or right
                isOwn = isOwn and tools.letter(map, i + side, top) == "D" and not has("DHVKLCP", tools.letter(map, i + 2 * side, top))
            end
            if isOwn then
                empty(map, left - 1, top)
                empty(map, right + 1, top)
                for i = left, right do put(map, i, top, "N") end
                x1, x2, y2 = min(x1, left), max(x2, right), max(y2, top)
            end
        end
        local own, top, hangs = begin(max(x1, min(x2, map.press[1])), y1)
        if own == "N" then planks = hangs and top - 1 or top end
        -- It doesn't get planks right above or below other ones that are in its way.
        for far = 1, planks and not hangs and NEAR or 0 do
            for x = x1 - 1, x2 + 1 do
                for side = -1, planks == y1 and 1 or -2, 2 do
                    if has("DHV", tools.letter(map, x, y1 + side * far)) then planks = y1 + side * far end
                end
            end
        end
        if planks and planks > y1 then y1 = planks end
    end
    for x = x1, x2 do
        local own, top, hangs = begin(x, y1)
        if own == "N" and planks and top - (hangs and 1 or 0) ~= planks and (not hangs or abs(top - 1 - planks) > NEAR) then
            local isFree = true
            for y = planks, max(top, planks) do isFree = isFree and has(".gN", tools.letter(map, x, y)) end
            if isFree then top, hangs = planks, false end
        end
        if own and tools.isAllowed(map.plane, x, top) then
            local set = own == "M" and "WM" or ".gN"
            if hangs or own == "M" or not has("DHVKLWMC", tools.letter(map, x, top)) then
                for y = top, max(y2, top + (hangs and 1 or 2)) do
                    -- Right next to a mast it would be the net of a yard.
                    local isBeside = tools.letter(map, x - 1, y) == "x" or tools.letter(map, x + 1, y) == "x"
                    if not has(set, tools.letter(map, x, y)) or isBeside then break end
                    put(map, x, y, own == "N" and y == top and not hangs and "V" or own)
                end
            end
        end
    end
    tools.finishLines(map)
end

local function beach(tools, map, x1, y1, x2, y2, removing)
    if removing then return tools.remove(map, x1, y1, x2, y2, "SIJOg") end
    -- All of it goes on from the beach that is next to it, on the same level and as deep as that one.
    local surface, last
    local from = map.press and max(x1, min(x2, map.press[1])) or x1
    for far = 0, x2 - x1 + 1 do
        for side = -1, 1, 2 do
            local x = from + side * far
            for row = y1 - NEAR, (surface or x < x1 - 1 or x > x2 + 1) and 0 or y1 + NEAR do
                if has("SI", tools.letter(map, x, row)) and not has("SI", tools.letter(map, x, row - 1)) then
                    surface, last = row, row
                    while has("SI", tools.letter(map, x, last + 1)) do last = last + 1 end
                end
            end
        end
    end
    surface = surface or y1
    local depth = max(surface + 1, y2 - 1, last or 0)
    for x = x1, x2 do
        if tools.isAllowed(map.plane, x, surface) and not has("SIJO?", tools.letter(map, x, surface)) then
            clear(tools, map, x, surface, x, depth + 1 + WATER, function(letter) return not has(".SIJO?", letter) end)
            for y = surface, depth do put(map, x, y, y == surface and "S" or "I") end
            for y = depth + 1, depth + 1 + WATER do put(map, x, y, y == depth + 1 and "J" or "O") end
        end
    end
    tools.finishLines(map)
end

-- A part of the beach where it's flat, down to the end of the water. What stands on it goes up and down with it: grass moves, posts and
-- walls change their length.
local STANDS = "PTUWM"
local function findBeach(tools, map, x, y)
    local function letter(i, j) return tools.letter(map, i, j) end
    local function goDown(i, j, set)
        while has(set, letter(i, j + 1)) do j = j + 1 end
        return j
    end
    if not has("SIJO", letter(x, y)) then return end
    local surface = y
    while has("SIJO", letter(x, surface - 1)) do surface = surface - 1 end
    if not has("SI", letter(x, surface)) then return end
    local shore = goDown(x, surface, "SI") + 1
    local last = goDown(x, shore, "O")
    local function isSame(i)
        return has("SI", letter(i, surface)) and not has("SIJO", letter(i, surface - 1)) and goDown(i, surface, "SI") + 1 == shore
            and goDown(i, shore, "O") == last
    end
    local x1, x2, isWhole = x, x, true
    while isSame(x1 - 1) do x1 = x1 - 1 end
    while isSame(x2 + 1) do x2 = x2 + 1 end
    for j = surface, last do isWhole = isWhole and not has("SIJO", letter(x1 - 1, j)) and not has("SIJO", letter(x2 + 1, j)) end
    local found = { x1 = x1, y1 = surface, x2 = x2, y2 = isWhole and last or surface, sides = isWhole and "tb" or "", moves = "y", edge = not isWhole }
    function found.belongs(i, j) return has("g" .. STANDS, tools.letter({ get = map.original }, i, j)) end
    function found.draw(_, top, _, bottom)
        local isMoved = isWhole and bottom - top == last - surface
        local newShore, newLast = isMoved and shore + top - surface or shore, isWhole and bottom or last
        if top < 1 or newShore - top < 2 or newLast <= newShore or newLast >= map.height then return false end
        local columns = {}
        for i = x1, x2 do
            local above, column = letter(i, surface - 1), { [top] = "S", [newShore] = "J" }
            local own = above == "H" and "P" or has(STANDS, above) and above or "."
            for j = top + 1, newLast do column[j] = column[j] or j < newShore and "I" or "O" end
            for j = surface, top - 1 do column[j] = own end
            for j = newLast + 1, last do column[j] = "." end
            for j = top, min(surface, newLast + 1) - 1 do if not has(".g" .. STANDS, letter(i, j)) then return false end end
            for j = last + 1, newLast do if letter(i, j) ~= "." then return false end end
            if above == "g" then
                column[surface - 1] = column[surface - 1] or "."
                if top == surface or top > surface or letter(i, top - 1) == "." then column[top - 1] = "g" end
            end
            columns[i] = column
        end
        for i, column in pairs(columns) do
            for j, new in pairs(column) do
                if new == "." then empty(map, i, j) elseif new ~= letter(i, j) then put(map, i, j, new) end
            end
        end
        tools.finishLines(map)
        return x, top
    end
    return found
end

local function grass(tools, map, x1, y1, x2, y2, removing)
    if removing then return tools.remove(map, x1, y1, x2, y2, "g") end
    for x = x1, x2 do
        for y = y2 - 1, y2 + 8 do
            local letter = tools.letter(map, x, y)
            if has("SI", tools.letter(map, x, y + 1)) and letter == "." and tools.isAllowed(map.plane, x, y) then
                put(map, x, y, "g")
                break
            elseif not has(".", letter) and y >= y2 then
                break
            end
        end
    end
    tools.finishLines(map)
end

-- What can be selected. What leaned on a post goes on in its old place.
local BEHIND = {
    x = { D = "D", H = "D", V = "D", C = "C", R = "R", W = "W", M = "M", K = "W", L = "W" },
    y = { P = "P", H = "P" },
}
local structures = {
    { brush = "Thick post", letters = "TU", sides = "tb", behind = BEHIND, over = "DHVCRWMKLg", loses = "Rg", adapts = true,
        base = function(column) return column == 0 and "T" or "U" end,
        cells = function(parts, map, x, y)
            local letter, list = parts.tools.letter, {}
            if letter(map, x, y) == "U" or map.get(x, y) == 44 and map.get(x - 1, y) == 44 then x = x - 1 end
            if letter(map, x, y) ~= "T" or not has("TU", letter(map, x + 1, y)) then return end
            local y1, y2 = findThick(parts.tools, map, x, y)
            for row = y1, y2 do list[#list + 1], list[#list + 2] = { x, row }, { x + 1, row } end
            return list
        end },
    { brush = "Planks", letters = "DHV", sides = "lr", mix = { P = "H", N = "V", D = "D", H = "H", V = "V" }, leaves = { H = "P" },
        behind = BEHIND, over = "Rg", adapts = true,
        cells = function(parts, map, x, y)
            local x1, x2 = parts.row(map, x, y, "DHV")
            local letter, list, nets = parts.tools.letter, {}, {}
            -- A piece that only sticks out of a wall belongs to it.
            if x1 == x2 and (has("KL", letter(map, x1 - 1, y)) or has("KL", letter(map, x2 + 1, y))) then return end
            for column = x1, x2 do
                list[#list + 1] = { column, y }
                local _, last = parts.column(map, column, y, "N")
                for row = y + 1, last do nets[#nets + 1] = { column, row } end
            end
            return list, nets
        end },
    { brush = "Thin post", letters = "PH", along = "y", sides = "tb", mix = { D = "H", V = "H", H = "H", P = "P" },
        leaves = { H = "D" }, behind = BEHIND, over = "Rg", loses = "Rg", adapts = true },
    { brush = "Boards", letters = "WMKLDHV", middle = true, loses = "Rg", over = "Rg", adapts = true,
        cells = function(parts, map, x, y)
            local letter = parts.tools.letter
            if has("DHV", letter(map, x, y)) then x = has("KL", letter(map, x - 1, y)) and x - 1 or x + 1 end
            local list, nets = parts.joined(map, x, y, "WMKL"), {}
            for i = 1, list and #list or 0 do
                local column, row = list[i][1], list[i][2]
                for side = -1, 1, 2 do
                    if has("KL", letter(map, column, row)) and has("DHV", letter(map, column + side, row))
                        and not has(PLANKS, letter(map, column + 2 * side, row)) then
                        list[#list + 1] = { column + side, row }
                        local _, last = parts.column(map, column + side, row, "N")
                        for j = row + 1, last do nets[#nets + 1] = { column + side, j } end
                    end
                end
            end
            return list, nets
        end },
    { brush = "Conveyor belt", letters = "C", along = "x", sides = "lr", over = "PRg", behind = BEHIND },
    { brush = "Ropes", letters = "R", along = "x", sides = "", moves = "y", behind = BEHIND },
    { brush = "Net to climb", letters = "N", sides = "b", over = "g", fits = function(parts, map, left, top, found)
        return parts.isRow(map, left, left + found.x2 - found.x1, top - 1, "DHV")
    end },
    { brush = "Grass on the beach", letters = "g", along = "x", sides = "lr", near = 3, fits = function(parts, map, left, top, found)
        return parts.isRow(map, left, left + found.x2 - found.x1, top + 1, "SI")
    end },
    { brush = "Beach", letters = "SIJOg", sides = "lr", middle = true },
    { brush = "Rock", letters = "X", edges = true },
}

return include("brushes") {
    things = { letters = letters, draw = draw, complete = finish, columns = "SIJO", walls = "WMKLSIJOX", structures = structures },
    varied = { masts.varied },
    brushes = {
        { name = "Thick post", name_PL = "Gruby pal", icon = 62, drag = "column", place = thickPost },
        { name = "Thin post", name_PL = "Cienki pal", icon = 43, drag = "column", place = thinPost },
        { name = "Planks", name_PL = "Kładka", icon = 55, drag = "row", place = deck },
        { name = "Boards", name_PL = "Ściana z desek", icon = 13, drag = "paint", place = boards, sizes = true },
        { name = "Porthole", name_PL = "Okienko", icon = 162, drag = "move", place = function(tools, map, x1, y1, x2, y2, removing)
            for y = y1, y2 do
                for x = x1, x2 do
                    local tile = map.get(x, y)
                    if removing and (tile == 160 or tile == 162) or not removing and (tile == 13 or tile == 82 or tile == 160) then
                        map.set(x, y, removing and 13 or 162)
                    end
                end
            end
            tools.finishLines(map)
        end },
        { name = "Conveyor belt", name_PL = "Taśmociąg", icon = 107, drag = "row", place = belt },
        { name = "Ropes", name_PL = "Liny", icon = 66, drag = "move", place = ropes, letters = "R" },
        { name = "Net to climb", name_PL = "Siatka do wspinania", icon = 58, place = net, letters = "NVM" },
        { name = "Beach", name_PL = "Plaża", icon = 147, place = beach, letters = "SI", find = findBeach },
        { name = "Grass on the beach", name_PL = "Trawa na plaży", icon = 152, drag = "row", place = grass, letters = "g" },
        { name = "Rock", name_PL = "Skała", icon = 167, drag = "paint", place = rock, sizes = true },
        masts.brush,
        { name = "Yard with sails", name_PL = "Reja z żaglami", icon = 118, place = masts.yard, find = masts.findYard, step = { 1, 5 } },
        { name = "Wreck", name_PL = "Wrak", icon = 72, stamp = {
            { -9, 69, 70, -9 },
            { 71, 72, 73, 74 },
            { 75, 76, 77, 78 },
            { -9, 79, 80, -9 },
        } },
        { name = "Ladder", name_PL = "Drabina", icon = 170, line = { 170, 170, 171 } },
    },
}
