-- Brushes of level 4. brush/README.md describes the fields.
--
-- Everything here is built of whole tiles that join each other. Their letters:
--   G the surface of the ground, S of a swamp, B thick ground under it, D the deadly place under a swamp, h what hangs under them,
--   V vines, T a trunk, k a trunk with leaves, l other leaves, b a bridge, p a stand on a bridge that holds a platform,
--   c a cave under thick ground.

local letters = { -- the first tile of each is only what a brush puts before it's drawn
    G = { 104, 101, 133, 134, 137, 138, 185, 600, 601 }, S = { 229, 228, 230 }, B = { 227, 108, 111 }, D = { 175 },
    h = { 141, 107, 112, 123, 128, 129, 132, 139, 143, 144, 149, 152 }, V = { 182, 181, 183, 508 }, T = { 184 },
    k = { 206, 199, 203, 210, 215, 219, 223 },
    l = { 205, 197, 198, 200, 201, 202, 204, 207, 208, 209, 211, 212, 213, 214, 216, 217, 218, 220, 221, 222, 224, 225 },
    b = { 159, 155, 156, 160 }, p = { 150, 151, 153, 154, 157, 158, 161, 162, 163, 164 },
    c = { 114, 113, 115, 116, 117, 118, 119, 120, 121, 122, 124, 125, 126, 127 },
}
local SURFACE, BODY = "GS", "BD"
local BANK = 3 -- tiles of the ground on each side of a swamp
local SHORTEST = 3 -- tiles of vines
local min, max, floor = math.min, math.max, math.floor
local grid = include("grid")(letters)
local has, kindOf, partOf, isWhole = grid.has, grid.kindOf, grid.partOf, grid.isWhole

-- `trunk` is the column of leaves that a trunk goes through.
local LEAVES = grid.picture({ { 205, 206, 207, 208 }, { 209, 210, 211, 212 }, trunk = 2 })
local MIRRORED = grid.picture({ { 197, 198, 199, 200 }, { 201, 202, 203, 204 }, trunk = 3 })
local MANY = grid.picture({ { 213, 214, 215, 216, -9 }, { 217, 218, 219, 220, 221 }, { -9, 222, 223, 224, 225 }, trunk = 3 })
local CAVE = grid.picture({ { 113, 114, 115, 116 }, { 118, 119, 120, 121 }, { 124, 125, 126, 127 } })
local STAND = grid.picture({ { 150, 151 }, { 153, 154 }, { 157, 158 } })
local ROOTS = { grid.picture({ { 161 }, { 163 } }), grid.picture({ { 162 }, { 164 } }) } -- a trunk can be in the place of one

local draw = {}

-- Ends of the ground have a stick with leaves (133, 138), which needs its own tile next to it, or they are plain (101, 600).
function draw.G(near, tile)
    if has("Tk", near(0, -1)) then return 185 end
    local function goesOn(dx) return has("GS?", near(dx, 0)) end
    for side = -1, 1, 2 do
        if not goesOn(side) then
            local plain, own = side < 0 and 101 or 600, side < 0 and 133 or 138
            local isShort = not (goesOn(-side) and goesOn(-2 * side) and goesOn(-3 * side))
            return isShort and plain or { plain, own, usual = has(BODY, near(-side, 1)) and plain or own }
        end
    end
    if tile(-1, 0) == 133 then return 601 end
    if tile(1, 0) == 138 then return 137 end
    return { 104, 134, usual = 104 }
end

function draw.S(near)
    return not has("S?", near(-1, 0)) and 228 or not has("S?", near(1, 0)) and 230 or 229
end

-- Thick ground is separate from the part with a cave.
function draw.B(near, tile)
    if near(0, -1) ~= "G" then return end
    if not has("BD?", near(-1, 0)) or tile(0, 1) == 113 or tile(-1, 1) == 116 then return 108 end
    if not has("BD?", near(1, 0)) or tile(0, 1) == 116 or tile(1, 1) == 113 then return 111 end
    return 227
end
function draw.D(near) return has(SURFACE, near(0, -1)) and 175 or nil end

local UNDER = { [108] = 123, [111] = 128, [117] = 123, [122] = 128, [124] = 129, [127] = 132 }
function draw.h(near, tile)
    local above, over = near(0, -1), tile(0, -1)
    if UNDER[over] then return UNDER[over] end
    if above == "B" or above == "D" or over == 125 or over == 126 then return { 141, 143, usual = 141 } end
    if above ~= "G" then return end
    for side = -1, 1, 2 do
        if not has("GS?", near(side, -1)) then
            local next = near(-side, 0)
            if next == "p" then return side < 0 and 149 or 152 end
            if side < 0 then return { 107, 139, usual = has(BODY, next) and 107 or 139 } end
            return { 112, 144, usual = has(BODY, next) and 112 or 144 }
        end
    end
    return { 141, 143, usual = 141 }
end

function draw.V(near)
    local above, below = near(0, -1), near(0, 1)
    if has(SURFACE .. BODY, above) then return 508 end
    if above ~= "V" then return 181 end
    return has("V?", below) and 182 or 183
end

function draw.T() return 184 end
function draw.k(_, tile) return isWhole(tile) and tile(0, 0) or 184 end
function draw.l(_, tile) return isWhole(tile) and tile(0, 0) or nil end

function draw.b(near, tile)
    if not has("bp?", near(-1, 0)) then return 155 end
    if not has("bp?", near(1, 0)) then return 160 end
    return tile(1, 0) == 157 and { 159, 156, usual = 159 } or 159
end
function draw.p(near, tile)
    local now = tile(0, 0)
    local picture, column, row = partOf[now][1], partOf[now][2], partOf[now][3]
    if isWhole(tile) then
        if picture == STAND and near(0, -row) == "G" then return now end
        if picture ~= STAND and tile(0, -row) == (now % 2 == 1 and 157 or 158) then return now end
    end
    return picture == STAND and row == 3 and column and 159 or nil
end
function draw.c(near, tile)
    local now = tile(0, 0)
    if now == 117 then return tile(1, 0) == 118 and now or nil end
    if now == 122 then return tile(-1, 0) == 121 and now or nil end
    return isWhole(tile) and near(0, -partOf[now][3]) == "B" and now or nil
end

-- Can the ground go on in this place? `rows` tells how many rows under the surface it needs.
local function fits(m, x, y, rows)
    if not has(".VTx|GS", m.at(x, y)) or has(SURFACE .. BODY .. "cp", m.at(x, y - 1)) then return false end
    if has(SURFACE, m.at(x, y)) then return true end
    for row = y + 1, y + rows do
        if not has(".hVTBDx|?", m.at(x, row)) then return false end
    end
    return m.tools.isAllowed(m.map.plane, x, y)
end

local complete = {}

-- A whole platform at once: its ends, the thick part, swamps and what hangs under them.
local function platform(m, x, y)
    local map = m.map
    local x1, x2 = m.row(x, y, SURFACE)
    local isErasing, isCut = map.erasing, false
    local isNear = m.changedColumns(y - 1, y + 5, 2 * BANK) -- the rest of a long one stays as it is
    for column = x1, x2 do
        local isBelow = has(SURFACE .. BODY .. "cp", m.at(column, y - 1)) -- under another platform
        local isBroken = m.isLost(column, y + 1) and kindOf[map.original(column, y + 1)] ~= "V"
        if isBelow or isBroken then
            m.put(column, y, isBelow and m.at(column, y - 1) ~= "p" and "h" or ".")
            isCut = true
        end
    end
    if isCut then return end
    local leftEnd, rightEnd = m.at(x1 - 1, y) ~= "?" and x1 or -1, m.at(x2 + 1, y) ~= "?" and x2 or -1
    if x2 - x1 < (leftEnd >= 0 and 1 or 0) + (rightEnd >= 0 and 1 or 0) then
        for _, column in ipairs({ x2 + 1, x1 - 1 }) do
            if not isErasing and fits(m, column, y, 1) then return m.put(column, y, "G") end
        end
        for column = x1, x2 do m.put(column, y, ".") end
        return
    end

    -- A trunk doesn't stand on the end. A new platform ends next to a trunk that was there before.
    for _, side in ipairs({ -1, 1 }) do
        local column = side < 0 and leftEnd or rightEnd
        if column >= 0 and isNear[column] and has("Tk", m.at(column, y - 1)) then
            if not isErasing and fits(m, column + side, y, 1) then return m.put(column + side, y, "G") end
            if not isErasing and has("Tk", kindOf[map.original(column, y)] or "-") then
                for row = y, y + 2 do
                    if has("Tk", kindOf[map.original(column, row)] or "-") then map.set(column, row, map.original(column, row)) end
                end
                return
            end
            m.fill(column, (m.column(column, y - 1, "Tk")), y - 1, ".")
        end
    end

    -- A swamp lies on thick ground that begins two tiles before it.
    local isThin, isSwamp, isThick = {}, {}, {}
    for column = x1, x2 do
        local side = map.get(column, y + 3) -- a side of a cave needs some room
        isThin[column] = column == leftEnd or column == rightEnd or side == 117 or side == 122
            or m.isLost(column, y + 2) and has(BODY, m.at(column, y + 1)) and kindOf[map.original(column, y + 2)] ~= "V"
    end
    for column = x1, x2 do
        isSwamp[column] = m.at(column, y) == "S" and not has("Tk", m.at(column, y - 1))
        for near = column - BANK + 1, column + BANK - 1 do
            if isThin[near] or near < x1 and leftEnd >= 0 or near > x2 and rightEnd >= 0 then isSwamp[column] = false end
        end
    end
    for column = x1, x2 do
        if isSwamp[column] and not isSwamp[column - 1] and not isSwamp[column + 1]
            and m.at(column - 1, y) ~= "?" and m.at(column + 1, y) ~= "?" then
            isSwamp[column] = false
        end
    end
    for column = x1, x2 do
        isThick[column] = not isThin[column] and has(BODY, m.at(column, y + 1))
        for near = column - BANK + 1, column + BANK - 1 do isThick[column] = isThick[column] or isSwamp[near] or false end
    end
    -- Thick ground is at least three tiles wide, also next to a cave.
    local function isCave(column) return has("c", m.at(column, y + 2)) and isThick[column] end
    local a = x1
    while a <= x2 do
        local b = a
        if isThick[a] and not isCave(a) then
            while b < x2 and isThick[b + 1] and not isCave(b + 1) do b = b + 1 end
            if b - a < 2 and m.at(a - 1, y) ~= "?" and m.at(b + 1, y) ~= "?" then
                local function canGrow(column)
                    return not isErasing and column > x1 and column < x2 and not isThin[column] and not isThick[column]
                        and has(".hVT", m.at(column, y + 2)) and has(".hVT", m.at(column, y + 1))
                end
                for _ = b - a, 1 do
                    if canGrow(b + 1) then b = b + 1 elseif canGrow(a - 1) then a = a - 1 end
                end
                for column = a, b do isThick[column] = b - a >= 2 end
            end
        end
        a = b + 1
    end

    for column = x1, x2 do
        if isNear[column] then m.put(column, y, isSwamp[column] and "S" or "G") end
        if isNear[column] and y + 1 < map.height then
            local isDeadly = isSwamp[column] or isSwamp[column - 1] or isSwamp[column + 1]
            local isEnd, below = column == leftEnd or column == rightEnd, m.at(column, y + 1)
            if isThick[column] then
                m.put(column, y + 1, isDeadly and "D" or "B")
                local under = m.at(column, y + 2)
                if under ~= "V" and under ~= "?" and not (under == "c" and not isDeadly) then m.put(column, y + 2, "h") end
            elseif isEnd or below ~= "V" and below ~= "p" then
                m.put(column, y + 1, "h")
            end
        end
    end
end
complete.G, complete.S = platform, platform

local function underPlatform(m, x, y)
    if has(SURFACE, m.at(x, y - 1)) then platform(m, x, y - 1) else m.put(x, y, ".") end
end
complete.B, complete.D = underPlatform, underPlatform

function complete.h(m, x, y)
    local above = m.at(x, y - 1)
    if above == "S" then platform(m, x, y - 1) elseif not has("GBDc", above) then m.put(x, y, ".") end
end

-- A trunk stands on the ground or goes out of the map. When what was under it goes away, it falls.
function complete.T(m, x, y)
    local y1, y2 = m.column(x, y, "Tk")
    local below = m.at(x, y2 + 1)
    if has("G?", below) then return end
    if below == "S" then return platform(m, x, y2 + 1) end
    local before = m.map.original(x, y2 + 1)
    if kindOf[m.map.original(x, y2)] == m.at(x, y2) and (kindOf[before] or before == wmEMPTY and ".") == below then return end
    local row = y2 + 1
    while not m.map.erasing and has(".x", m.at(x, row)) do row = row + 1 end
    if not m.map.erasing and has("G?", m.at(x, row)) then return m.fill(x, y2 + 1, row - 1, "T") end
    m.fill(x, y1, y2, ".")
end
complete.k = complete.T

function complete.V(m, x, y)
    local y1, y2 = m.column(x, y, "V")
    if y2 - y1 + 1 >= SHORTEST then return end
    local isNew, isHanging = false, has("GBD", m.at(x, y1 - 1))
    for row = y1 - 1, y2 + 1 do isNew = isNew or (kindOf[m.map.original(x, row)] == "V") ~= (row >= y1 and row <= y2) end
    if not isNew then return end
    if not m.map.erasing and has(".x", m.at(x, y2 + 1)) then return m.put(x, y2 + 1, "V") end
    if not m.map.erasing and has(".x", m.at(x, y1 - 1)) then return m.put(x, y1 - 1, "V") end
    m.fill(x, y1, y2, ".")
    if isHanging then m.put(x, y1, "h") end
end

function complete.b(m, x, y)
    local x1, x2 = m.row(x, y, "bp")
    if x2 - x1 >= 2 then return end
    for _, column in ipairs({ x2 + 1, x1 - 1 }) do
        if not m.map.erasing and has(".x", m.at(column, y)) then return m.put(column, y, "b") end
    end
    for column = x1, x2 do if m.at(column, y) == "b" then m.put(column, y, ".") end end
end

-- A stand goes through a bridge that reaches to both sides of it.
function complete.p(m, x, y)
    local tile = m.map.get(x, y)
    local side = tile == 157 and -1 or tile == 158 and 1
    if not side or has("b?", m.at(x + side, y)) then return end
    if not m.map.erasing and has(".x", m.at(x + side, y)) then return m.put(x + side, y, "b") end
    m.put(x, y - 1, ".") -- without one part the rest goes away, too
end

-- Something hangs also under a cave.
function complete.c(m, x, y)
    local tile = m.map.get(x, y)
    if tile ~= 117 and tile ~= 122 and tile < 124 or m.at(x, y + 1) == "h" or m.at(x, y + 1) == "?" then return end
    if not m.isLost(x, y + 1) and has(".xV", m.at(x, y + 1)) then return m.put(x, y + 1, "h") end
    m.put(x, y, ".")
end

-- The row where something that was begun goes on: the surface of the ground that the cursor is on, or next to it.
local function findSurface(m, x1, x2, y)
    local press = m.map.press
    for x = press and press[1] or x1, press and press[1] or x2 do
        local row = y
        while row > y - 2 and has(BODY .. "hV", m.at(x, row)) do row = row - 1 end
        if has(SURFACE, m.at(x, row)) then return row end
    end
    return y + (m.findNear(x1, x2, y, SURFACE, 1) or 0)
end

-- The surface that a rectangle is drawn over.
local function findSurfaceIn(m, x1, x2, y1, y2)
    for y = y1, y2 do
        for x = x1, x2 do if has(SURFACE, m.at(x, y)) then return y end end
    end
    return y1
end

-- Puts the ground in columns x1..x2 where there's room for it; returns false if there isn't everywhere, and the places.
local function putGround(m, x1, x2, y, rows)
    local list, isAll = {}, true
    for x = x1, x2 do
        if fits(m, x, y, rows) then list[#list + 1] = { x, y } elseif m.at(x, y) ~= "?" then isAll = false end
    end
    m.clear(list)
    for _, place in ipairs(list) do
        if not has(SURFACE, m.at(place[1], y)) then m.put(place[1], y, "G") end
    end
    return isAll, list
end

local function ground(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then return tools.remove(map, x1, y1, x2, y2, SURFACE) end
    local m = grid.open(tools, map)
    local _, list = putGround(m, x1, x2, isArea and y1 or findSurface(m, x1, x2, y1), 1)
    tools.finishLines(map)
    return grid.isAny(m, list, SURFACE)
end

local function thickGround(tools, map, x1, y1, x2, y2, removing, isArea)
    local m = grid.open(tools, map)
    local y = isArea and findSurfaceIn(m, x1, x2, y1, y2) or findSurface(m, x1, x2, y1)
    if removing then
        for row = isArea and y1 or y + 1, isArea and y2 or y + 1 do
            for x = x1, x2 do if m.at(x, row) == "B" then m.put(x, row, "h") end end
        end
        return tools.finishLines(map)
    end
    -- It goes on with thick ground that is near, also when that one is a row higher or lower. Otherwise it's at least five tiles wide
    -- together with its ends.
    local isNear, columns = false, { x1, x1 - 1, x1 - 2, x1 - 3, x2, x2 + 1, x2 + 2, x2 + 3 }
    for x = x1 + 1, x2 - 1 do columns[#columns + 1] = x end -- one that is in its way
    for _, row in ipairs({ y, y - 1, y + 1 }) do
        for _, x in ipairs(isNear and {} or columns) do
            if m.at(x, row + 1) == "B" and m.at(x, row) == "G" then
                local left, right = m.row(x, row + 1, "B")
                isNear, x1, x2, y = true, min(x1, left - 1), max(x2, right + 1), row
            end
        end
    end
    local function isFree(x) return fits(m, x, y, 2) end
    if map.press then
        -- A stroke ends in front of what it can't go over.
        local first, last = map.press[1], map.press[1]
        while first > x1 and isFree(first - 1) do first = first - 1 end
        while last < x2 and isFree(last + 1) do last = last + 1 end
        x1, x2 = max(x1, first), min(x2, last)
    end
    while not isNear and x2 - x1 < 4 do
        local isLeft, isRight = isFree(x1 - 1), isFree(x2 + 1)
        if isRight or not isLeft then x2 = x2 + 1 end
        if x2 - x1 < 4 and (isLeft or not isRight) then x1 = x1 - 1 end
    end
    x1, x2 = x1 + 1, x2 - 1
    putGround(m, x1 - 1, x2 + 1, y, 2)
    local list = {}
    for x = x1, x2 do
        list[#list + 1] = { x, y + 1 }
        if m.at(x, y) == "G" and has(".hVT", m.at(x, y + 1)) and has(".hVT", m.at(x, y + 2)) then m.put(x, y + 1, "B") end
    end
    tools.finishLines(map)
    return grid.isAny(m, list, BODY)
end

-- Only its ends are thin.
local function isThick(tools, map, x, y)
    local function at(dx, dy) return tools.letter(map, x + dx, y + dy) end
    return at(0, 0) == "B" or at(0, 0) == "G" and (at(-1, 1) == "B" or at(1, 1) == "B")
end

local function swamp(tools, map, x1, y1, x2, y2, removing, isArea)
    local m = grid.open(tools, map)
    if removing then
        for y = y1, y2 do
            for x = x1, x2 do if m.at(x, y) == "S" then m.put(x, y, "G") end end
        end
        return tools.finishLines(map)
    end
    local y = isArea and findSurfaceIn(m, x1, x2, y1, y2) or findSurface(m, x1, x2, y1)
    if isArea and x2 - x1 >= 2 * BANK + 1 then x1, x2 = x1 + BANK, x2 - BANK end
    if x1 == x2 and m.at(x1 - 1, y) ~= "S" and m.at(x1 + 1, y) ~= "S" then
        if x2 + 1 < map.width then x2 = x2 + 1 else x1 = x1 - 1 end
    end
    -- All of it with its banks has to fit, here or a bit further. It's at least two tiles wide.
    local function findPlaces(first, last)
        local list, isWide = {}, false
        for x = first, last do
            local isFree = has(".VT|x" .. SURFACE, m.at(x, y)) and not has("Tk", m.at(x, y - 1))
            for near = x - BANK, x + BANK do
                isFree = isFree and (m.at(near, y) == "?" or fits(m, near, y, math.abs(near - x) < BANK and 2 or 1))
            end
            if isFree then
                isWide = isWide or list[#list] == x - 1 or m.at(x - 1, y) == "S" or m.at(x + 1, y) == "S"
                list[#list + 1] = x
            end
        end
        return isWide and list or nil
    end
    local list = findPlaces(x1, x2)
    for step = 1, isArea and 0 or BANK + 1 do
        list = list or findPlaces(x1 - step, x2 - step) or findPlaces(x1 + step, x2 + step)
    end
    if not list then return false end
    for _, x in ipairs(list) do putGround(m, x - BANK, x + BANK, y, 2) end
    for _, x in ipairs(list) do if m.at(x, y) == "G" then m.put(x, y, "S") end end
    tools.finishLines(map)
    local isThere = false
    for _, x in ipairs(list) do isThere = isThere or m.at(x, y) == "S" end
    return isThere
end

-- A trunk goes down to the ground. When there's none nearby, it gets a small piece of it.
local REACH = 12
local function putTrunk(m, x, y1, y2)
    local row = y1
    while row - y2 < REACH and has(".x", m.at(x, row)) do row = row + 1 end
    if m.at(x, row) == "G" then
        for near = x - 1, x + 1 do
            if not has("GS?", m.at(near, row)) and not fits(m, near, row, 1) then return false end
        end
        putGround(m, x - 1, x + 1, row, 1)
    elseif not has("Tk?", m.at(x, row)) then
        if row - y2 < REACH then return false end -- something is in the way
        -- Right below the mouse, or as low as after a click.
        row = max(y2, y1 + 2) + 1
        while not (fits(m, x - 1, row, 1) and fits(m, x, row, 1) and fits(m, x + 1, row, 1)) do
            if row >= y2 + 3 then return false end
            row = row + 1
        end
        putGround(m, x - 1, x + 1, row, 1)
    end
    local list = {}
    for i = y1, row - 1 do list[#list + 1] = { x, i } end
    m.clear(list)
    m.fill(x, y1, row - 1, "T")
    return true
end

local function tree(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then return tools.remove(map, x1, y1, x2, y2, "T") end
    local m, x = grid.open(tools, map), floor((x1 + x2) / 2)
    if has(".x", m.at(x, y1)) and tools.isAllowed(map.plane, x, y1) then putTrunk(m, x, y1, y2) end
    tools.finishLines(map)
    return has("Tk", m.at(x, y1))
end

-- Puts leaves on a trunk, with their lowest row in this place. The trunk goes on above and below them.
local function putLeaves(m, picture, x, y)
    local rows, places = #picture, {}
    for j, row in ipairs(picture) do
        for i, tile in ipairs(row) do
            local cellX, cellY = x + i - picture.trunk, y - rows + j
            if tile ~= -9 then
                if not has(i == picture.trunk and "T" or ".x", m.at(cellX, cellY)) or not m.tools.isAllowed(m.map.plane, cellX, cellY) then
                    return false
                end
                places[#places + 1] = { cellX, cellY, tile }
            end
        end
    end
    if m.at(x, y + 1) ~= "T" or not has("T.x?", m.at(x, y - rows)) then return false end
    m.clear(places)
    for _, place in ipairs(places) do m.map.set(place[1], place[2], place[3]) end
    if has(".x", m.at(x, y - rows)) then m.put(x, y - rows, "T") end
    return true
end

local function leaves(pictures)
    local rows = #pictures[1]
    return function(tools, map, x1, y1, x2, y2, removing, isArea)
        if removing then return tools.remove(map, x1, y1, x2, y2, "kl") end
        local m = grid.open(tools, map)
        local function put(x, y)
            for _, picture in ipairs(pictures) do
                if putLeaves(m, picture, x, y) then return true end
            end
        end
        if isArea then
            -- On each trunk in the area, one above another.
            local isAny = false
            for x = x1, x2 do
                local y = y1 + rows
                while y < y2 do
                    if m.at(x, y) == "T" and put(x, y) then
                        isAny, y = true, y + rows + 3
                    else
                        y = y + 1
                    end
                end
            end
            if isAny then return tools.finishLines(map) end
            x1, y1 = floor((x1 + x2) / 2), min(y1 + rows, y2)
        end
        for _, dx in ipairs({ 0, -1, 1, -2, 2 }) do
            if has("Tk", m.at(x1 + dx, y1)) then
                for _, dy in ipairs({ 0, -1, 1 }) do
                    if put(x1 + dx, y1 + dy) then return tools.finishLines(map) end
                end
                return
            end
        end
        -- There's no trunk here yet. Right above the ground the leaves have to be a bit higher.
        if not has(".x", m.at(x1, y1)) then return end
        for y = y1, y1 - 2, -1 do
            for _, picture in ipairs(pictures) do
                local isFree = has(".x", m.at(x1, y + 1)) and has(".x", m.at(x1, y - rows))
                for j, row in ipairs(picture) do
                    for i, tile in ipairs(row) do
                        local cellX, cellY = x1 + i - picture.trunk, y - rows + j
                        isFree = isFree and (tile == -9 or has(".x", m.at(cellX, cellY)) and tools.isAllowed(map.plane, cellX, cellY))
                    end
                end
                if isFree then
                    if not putTrunk(m, x1, y - rows, y + 1) or not putLeaves(m, picture, x1, y) then return false end
                    return tools.finishLines(map)
                end
            end
        end
    end
end

-- Vines hang from the ground, or begin with a ledge of their own.
local function vines(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then return tools.remove(map, x1, y1, x2, y2, "V") end
    local m, all = grid.open(tools, map), {}
    for x = x1, x2 do
        local first, last = y1, y2
        while first < last and has(SURFACE .. BODY, m.at(x, first)) do first = first + 1 end
        if m.at(x, first) == "." and m.at(x, first - 1) == "h" then first = first - 1 end
        local function isHook(row) -- a place under the ground, but not under its end
            local above = m.at(x, row - 1)
            return m.at(x, row) == "h" and (has(BODY, above) or above == "G" and has("GS?", m.at(x - 1, row - 1)) and has("GS?", m.at(x + 1, row - 1)))
        end
        local list = {}
        for row = first, last do
            if (has(".x", m.at(x, row)) or isHook(row)) and tools.isAllowed(map.plane, x, row) then list[#list + 1] = { x, row } end
        end
        m.clear(list)
        for _, place in ipairs(list) do
            m.put(x, place[2], "V")
            all[#all + 1] = place
        end
        -- They are at least three tiles long.
        if #list > 0 then
            local top, bottom = m.column(x, list[1][2], "V")
            while bottom - top + 1 < SHORTEST and has(".x", m.at(x, bottom + 1)) do
                bottom = bottom + 1
                m.put(x, bottom, "V")
            end
        end
    end
    tools.finishLines(map)
    return grid.isAny(m, all, "V")
end

local function bridge(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then return tools.remove(map, x1, y1, x2, y2, "b") end
    local m, list = grid.open(tools, map), {}
    local y = isArea and y1 or y1 + (m.findNear(x1, x2, y1, "b", 1) or 0)
    for x = x1, x2 do
        if has(".x", m.at(x, y)) and tools.isAllowed(map.plane, x, y) then list[#list + 1] = { x, y } end
    end
    m.clear(list)
    for _, place in ipairs(list) do m.put(place[1], y, "b") end
    tools.finishLines(map)
    return grid.isAny(m, list, "b")
end

-- A small platform on a stand. Under the cursor is its surface, or the bridge that it stands on. With something
-- in the way below it goes up, as long as the cursor stays by it.
local function stand(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then return tools.remove(map, x1, y1, x2, y2, "p") end
    local m = grid.open(tools, map)
    local x = isArea and floor((x1 + x2) / 2) or x1

    local function findPlaces(y)
        local places = {}
        for column = x - 1, x + 2 do
            for row = y, y + 5 do
                local isPart = row == y or column == x or column == x + 1
                local isFree = has(row == y + 3 and ".xb" or ".x", m.at(column, row)) and tools.isAllowed(map.plane, column, row)
                if (isPart or row == y + 1) and not isFree then return nil end
                if isPart then places[#places + 1] = { column, row } end
            end
            if not has(".xb?", m.at(column, y + 3)) or has(SURFACE .. BODY .. "cp", m.at(column, y - 1)) then return nil end
        end
        if has(SURFACE, m.at(x, y + 6)) or has(SURFACE, m.at(x + 1, y + 6)) then return nil end
        return not (has(SURFACE, m.at(x - 2, y)) or has(SURFACE, m.at(x + 3, y))) and places or nil
    end

    local first, last = y1, y1 - 6
    for row = y1, y1 + 4 do
        if has("b", m.at(x, row)) and has("b", m.at(x + 1, row)) then
            first, last = row - 3, row - 3
            break
        end
    end
    local y, places = first, findPlaces(first)
    while not places and y > last do
        y = y - 1
        places = findPlaces(y)
    end
    if not places then return end
    m.clear(places)
    for column = x - 1, x + 2 do m.put(column, y, "G") end
    for j, row in ipairs(STAND) do
        for i, tile in ipairs(row) do map.set(x + i - 1, y + j, tile) end
    end
    for i, picture in ipairs(ROOTS) do
        for j, row in ipairs(picture) do map.set(x + i - 1, y + 3 + j, row[1]) end
    end
    for _, column in ipairs({ x - 2, x - 1, x + 2, x + 3 }) do
        if has(".x", m.at(column, y + 3)) then m.put(column, y + 3, "b") end
    end
    tools.finishLines(map)
end

-- A cave hangs under the ground: it gets some when there's none by the cursor.
local function cave(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then return tools.remove(map, x1, y1, x2, y2, "c") end
    local m = grid.open(tools, map)
    local x, y = isArea and floor((x1 + x2) / 2) or x1, isArea and y1 or y1 - 3
    for _, dy in ipairs({ 0, -1, -2, -3, -4, -5, 1, 2, 3 }) do
        if has(SURFACE, m.at(x, y1 + dy)) then
            y = y1 + dy
            break
        end
    end
    y = max(y, 0)
    local function isFree(left)
        for column = left - 1, left + 4 do
            local isSide = column < left or column > left + 3
            if not fits(m, column, y, 1) or m.at(column, y) == "S" then return false end
            for row = y + 1, y + 5 do
                local letters = row <= y + 2 and ".hVBx" or ".xV"
                if not (isSide and (row == y + 2 or row == y + 5)) and not has(letters, m.at(column, row)) then return false end
                if not tools.isAllowed(map.plane, column, row) then return false end
            end
            for near = column - 2, column + 2 do if m.at(near, y) == "S" then return false end end
        end
        return true
    end
    for _, dx in ipairs({ -1, -2, 0, -3, 1, -4, 2 }) do
        local left = x + dx
        if isFree(left) then
            local places = {}
            for column = left - 1, left + 4 do
                for row = y, y + 5 do places[#places + 1] = { column, row } end
            end
            m.clear(places)
            putGround(m, left - 1, left + 4, y, 1)
            for column = left, left + 3 do m.put(column, y + 1, "B") end
            for j, row in ipairs(CAVE) do
                for i, tile in ipairs(row) do map.set(left + i - 1, y + 1 + j, tile) end
            end
            map.set(left - 1, y + 3, 117)
            map.set(left + 4, y + 3, 122)
            for _, column in ipairs({ left - 1, left + 4 }) do
                if m.at(column, y + 1) == "B" then m.put(column, y + 1, "h") end
            end
            return tools.finishLines(map)
        end
    end
end

-- Small platforms don't touch each other.
local SMALL = 300
local function smallPlatform(tools, map, x1, y1, x2, y2, removing, isArea)
    local m = grid.open(tools, map)
    if removing then
        for y = y1, y2 do
            for x = x1, x2 do if map.get(x, y) == SMALL then m.put(x, y, ".") end end
        end
        return tools.finishLines(map)
    end
    for y = isArea and y2 or y1, y1, -3 do
        for x = x1, x2, 3 do
            local isFree = m.at(x, y) == "." and tools.isAllowed(map.plane, x, y)
            for i = x - 1, x + 1 do
                for j = y - 1, y + 1 do isFree = isFree and map.get(i, j) ~= SMALL end
            end
            if isFree then map.set(x, y, SMALL) end
        end
    end
    tools.finishLines(map)
end

-- What covers a swamp in front of Claw. It also hides the ends of the deadly place under the ground next to it.
local function cover(get, x, y)
    local tile = get(x, y)
    if tile == 228 then return "LEVEL_GOOLEFT" elseif tile == 229 then return "LEVEL_GOOMIDDLE" elseif tile == 230 then return "LEVEL_GOORIGHT" end
    if kindOf[tile] == "G" and get(x, y + 1) == 175 then return tile == 185 and "LEVEL_TREETRUNKCOVER" or "LEVEL_GOOCOVERUP" end
end

-- What can be selected.
local function addAll(list, more)
    for _, cell in ipairs(more or {}) do list[#list + 1] = cell end
end

-- A trunk with all leaves on it.
local function wholeTree(parts, map, x, y)
    local m, own, others = grid.open(parts.tools, map), {}, {}
    local y1, y2 = m.column(x, y, "Tk")
    for row = y1, y2 do
        own[#own + 1] = { x, row }
        if m.at(x, row) == "k" then addAll(others, grid.placesOf(map.get, x, row)) end
    end
    return own, others
end

-- Leaves move along a trunk, or to another one.
local function fitsTrunk(parts, map, left, top, found)
    local m, picture = grid.open(parts.tools, map), partOf[found.cells[1][3]][1]
    local trunk, x1 = left + picture.trunk - 1, found.x1
    for _, cell in ipairs(found.cells) do
        local x, y = cell[1] - x1 + left, cell[2] - found.y1 + top
        if m.at(x, y) == "T" ~= (x == trunk) then return false end
    end
    return m.at(trunk, top + #picture) == "T" and has("T?", m.at(trunk, top - 1))
end

-- The ground with everything on it and under it.
local function wholePlatform(parts, map, x, y)
    local m, own, others = grid.open(parts.tools, map), {}, {}
    while has(BODY .. "h", m.at(x, y)) do y = y - 1 end
    if not has(SURFACE, m.at(x, y)) then return end
    local x1, x2 = m.row(x, y, SURFACE)
    for column = x1, x2 do
        own[#own + 1] = { column, y }
        local row = y + 1
        while has(BODY .. "h", m.at(column, row)) do
            others[#others + 1] = { column, row }
            row = row + 1
        end
        if m.at(column, row) == "V" then
            for line = row, select(2, m.column(column, row, "V")) do others[#others + 1] = { column, line } end
        elseif m.at(column, row) == "c" then
            for _, cell in ipairs((parts.joined(map, column, row, "c"))) do
                others[#others + 1] = cell
                if m.at(cell[1], cell[2] + 1) == "h" then others[#others + 1] = { cell[1], cell[2] + 1 } end
            end
        end
        if has("Tk", m.at(column, y - 1)) then
            local trunk, leaves = wholeTree(parts, map, column, y - 1)
            addAll(others, trunk)
            addAll(others, leaves)
        end
    end
    return own, others
end

-- The first row of the trunk in this place if the platform stood right on it. Leaves don't count.
local function findHolder(parts, map, found, x, y)
    while parts.tools.letter(map, x, y) == "T" and not found.has(x, y) do y = y - 1 end
    return found.has(x, y) and y + 1 or nil
end
-- Trees that stand under a platform get shorter when it comes down on them, but it doesn't cut one in the middle, unless it stood on
-- that one, and trees on it don't grow into others.
local function sparesTrees(parts, map, found, cells, dx, dy)
    local first, last, isCut = {}, {}, {}
    local function isTree(x, y) return has("Tk", parts.tools.letter(map, x, y)) and not found.has(x, y) end
    for _, cell in ipairs(cells) do
        local x, y = cell[1] + dx, cell[2] + dy
        if not has("Tkl", kindOf[cell[3]]) then
            first[x], last[x], isCut[x] = min(first[x] or y, y), max(last[x] or y, y), isCut[x] or isTree(x, y)
        elseif isTree(x, y) and not findHolder(parts, map, found, x, y) then
            return false
        end
    end
    for x, isAny in pairs(isCut) do
        local above, below = first[x] - 1, last[x] + 1
        local isThrough = isTree(x, above) and not findHolder(parts, map, found, x, above)
        if isAny and (isThrough or parts.tools.letter(map, x, below) ~= "T") then return false end
    end
    return true
end
-- What is left of such a tree over the platform goes away, but not what came along with the platform.
local function shortenTrees(parts, map, found, dx, dy)
    local isNew, surface = {}, {}
    for _, cell in ipairs(found.all) do
        local x, y = cell[1] + dx, cell[2] + dy
        isNew[parts.tools.key(x, y)] = true
        if not has("Tkl", cell[4]) then surface[x] = min(surface[x] or y, y) end
    end
    for x, y in pairs(surface) do
        local row, rest = y - 1, {}
        while has("Tk", parts.tools.letter(map, x, row)) and not found.has(x, row) do
            if not isNew[parts.tools.key(x, row)] then rest[#rest + 1] = row end
            row = row - 1
        end
        if found.has(x, row) then for _, one in ipairs(rest) do found.clear(x, one) end end
    end
end

-- An end moves with what hangs under it, and what is next to it is repeated. A trunk or a cave can't lose the ground.
local function platformShape(parts, map, left, top, right, bottom, found)
    local x1, x2, y, columns, list = found.x1, found.x2, found.y1, {}, {}
    if right - left < 2 or x2 - x1 < 2 then return end
    for _, cell in ipairs(found.all) do
        local x, letter = cell[1], cell[4]
        if has("Tkl", letter) then
            if has("Tk", letter) and (x <= left or x >= right) then return end
            list[#list + 1] = { x, cell[2], cell[3] }
        else
            if letter == "c" and (x < left or x > right) then return end
            columns[x] = columns[x] or {}
            columns[x][#columns[x] + 1] = cell
        end
    end
    for x = left, right do
        local from = x == left and x1 or x == right and x2 or max(x1 + 1, min(x2 - 1, x))
        for _, cell in ipairs(columns[from] or {}) do
            local letter, tile = cell[4], cell[3]
            if letter == "V" and from ~= x then letter, tile = "h", letters.h[1] end
            if from == x or has(SURFACE .. BODY, letter) or letter == "h" and cell[2] <= y + 2 then
                list[#list + 1] = { x, cell[2], tile }
            end
        end
    end
    return sparesTrees(parts, map, found, list, 0, 0) and list or nil
end

-- The small platform on a stand, with its bridge.
local function wholeStand(parts, map, x, y)
    local m, others = grid.open(parts.tools, map), {}
    local list = parts.joined(map, x, y, "Ghp", nil, 8)
    local isStand = false
    for _, cell in ipairs(list or {}) do
        if m.at(cell[1], cell[2]) == "p" then
            isStand = true
            if has("bp", m.at(cell[1] - 1, cell[2])) and has("bp", m.at(cell[1] + 1, cell[2])) then
                local x1, x2 = m.row(cell[1], cell[2], "bp")
                for column = x1, x2 do
                    if m.at(column, cell[2]) == "b" then others[#others + 1] = { column, cell[2] } end
                end
            end
        end
    end
    if isStand then return list, others end
end

local function wholeBridge(parts, map, x, y)
    local m, list = grid.open(parts.tools, map), {}
    local x1, x2 = m.row(x, y, "b")
    for column = x1, x2 do list[#list + 1] = { column, y } end
    local left, right = m.at(x1 - 1, y) == "p", m.at(x2 + 1, y) == "p"
    return list, nil, (left or right) and { sides = (left and "" or "l") .. (right and "" or "r"), moves = "" } or nil
end

local function wholeCave(parts, map, x, y)
    local list, under = parts.joined(map, x, y, "c"), {}
    for _, cell in ipairs(list) do
        if parts.tools.letter(map, cell[1], cell[2] + 1) == "h" then under[#under + 1] = { cell[1], cell[2] + 1 } end
    end
    return list, under
end

local structures = {
    { brush = "Leaves", letters = "kl", sides = "", over = "T", leaves = { k = "T" }, fits = fitsTrunk, cells = function(_, map, x, y)
        return (grid.placesOf(map.get, x, y))
    end },
    { brush = "Tree", letters = "T", sides = "t", adapts = true, cuts = "Tkl", shortens = "T", cells = wholeTree,
        fits = function(parts, map, left, top, found)
            local row = top + 1
            while row <= top + found.y2 - found.y1 and has(".x", parts.tools.letter(map, left, row)) do row = row + 1 end
            return has("G.?", parts.tools.letter(map, left, row))
        end },
    { brush = "Platform on a bridge", letters = "Ghp", sides = "", cells = wholeStand },
    { brush = "Hollow tree", letters = "c", sides = "", always = true, cells = wholeCave,
        build = function(parts, map, left, top) cave(parts.tools, map, left + 2, top + 1, left + 2, top + 1) end },
    { brush = "Vines", letters = "V", along = "y", sides = "b", over = "h", adapts = true, leaves = function(map, x, y)
        return has(SURFACE .. BODY, kindOf[map.get(x, y - 1)] or "-") and "h" or nil
    end, fits = function(parts, map, left, top, found)
        local m = grid.open(parts.tools, map)
        for y = top + 1, top + found.y2 - found.y1 do if m.at(left, y) == "h" then return false end end
        if m.at(left, top) ~= "h" then return true end
        local above = m.at(left, top - 1)
        return has(BODY, above) or above == "G" and has("GS?", m.at(left - 1, top - 1)) and has("GS?", m.at(left + 1, top - 1))
    end },
    { brush = "Bridge", letters = "b", sides = "lr", cells = wholeBridge },
    { brush = "Small platform", letters = "x", sides = "", cells = function(_, map, x, y)
        return map.get(x, y) == SMALL and { { x, y } } or nil
    end, fits = function(_, map, left, top)
        for y = top - 1, top + 1 do
            for x = left - 1, left + 1 do if map.get(x, y) == SMALL then return false end end
        end
        return true
    end },
    { brush = "Swamp", letters = "S", along = "x", sides = "lr", moves = "x", over = "G", leaves = { S = "G" }, adapts = true },
    { brush = "Ground", letters = "GBDh", sides = "lr", cuts = "Tkl", lowers = "T", over = "T", reach = 2, loses = "Vh", adapts = true,
        cells = wholePlatform, shape = platformShape, after = shortenTrees, fits = function(parts, map, left, top, found)
            return sparesTrees(parts, map, found, found.all, left - found.x1, top - found.y1)
        end },
}

return include("brushes") {
    things = { letters = letters, draw = draw, complete = grid.finish(complete), structures = structures },
    objects = { { logic = "GooCoverup", x = 32, y = 83, z = 8000, imageSets = cover } },
    brushes = {
        { name = "Ground", name_PL = "Ziemia", icon = 104, drag = "row", place = ground,
            decorations = { "LEVEL_BUSH", "LEVEL_FRONTWEEDS", "LEVEL_SMALLPLANT", "LEVEL_BIGPLANT", "LEVEL_TORCH", "LEVEL_SINGLEGOO",
                "LEVEL_TRIPLEGOO" } },
        { name = "Thick ground", name_PL = "Gruba ziemia", icon = 227, drag = "row", place = thickGround, own = isThick },
        { name = "Swamp", name_PL = "Bagno", icon = 229, drag = "row", place = swamp },
        { name = "Tree", name_PL = "Drzewo", icon = 184, drag = "column", place = tree },
        { name = "Leaves", name_PL = "Liście", icon = 206, place = leaves({ LEAVES, MIRRORED }), step = { 4, 3 } },
        { name = "Many leaves", name_PL = "Dużo liści", icon = 219, place = leaves({ MANY }), step = { 5, 4 }, own = "kl" },
        { name = "Vines", name_PL = "Pnącza", icon = 182, drag = "column", place = vines },
        { name = "Bridge", name_PL = "Kładka", icon = 159, drag = "row", place = bridge },
        { name = "Platform on a bridge", name_PL = "Podium", icon = 150, place = stand, step = { 5, 6 } },
        { name = "Small platform", name_PL = "Mała platforma", icon = SMALL, place = smallPlatform, step = { 3, 3 } },
        { name = "Hollow tree", name_PL = "Dziupla", icon = 119, place = cave, step = { 6, 6 } },
    },
}
