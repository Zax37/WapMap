-- Brushes of Get Medieval. All dungeons share the numbers of tiles, and in the original maps a tile follows from what is around it,
-- so here a place is only a wall, floor, a door or a table. Solid wall is where nothing is.
--
-- A door always hangs between two pieces of a thin wall, which has floor on both sides and goes on behind them. A table has at least
-- two tiles, its ends, and leaves the way through a door free. When something changes around them, they get shorter or go.
local tiles = include("dungeontiles")
local open, selecting = include("map"), include("selecting")
local abs, floor, min, max = math.abs, math.floor, math.min, math.max

local WALL, FLOOR, EMPTY = "W", "F", "E"
local IS_DOOR, IS_TABLE = { H = true, V = true }, { T = true, U = true } -- the first of both is the horizontal one
local STANDS = { F = true, T = true, U = true } -- where one can stand, or could without the table
local TILES = { W = 43, F = 125, H = 71, V = 74, T = 129, U = 132 } -- before they get their final look
local SIZES = 10
local ON_EMPTY, ON_TILES = 1, 2 -- what wmGetPaintOn returns, besides 0 for everywhere
local FAR = 3 -- how far from the mouse a door or a table can be, when it doesn't fit under it
local APART = 5 -- one move of the mouse makes no other door so near
local LONGEST = 28 -- the longest door in the original maps

local function kindOf(tile)
    if tile < 1 then return EMPTY end
    if tile <= 70 then return WALL end
    if tile <= 73 then return "H" end
    if tile <= 76 then return "V" end
    if tile <= 128 then return FLOOR end
    return tile < TILES.U and "T" or "U"
end

-- A key has one letter for each neighbour, row by row. A corner matters only between two walls.
local function wallKey(at, x, y)
    local function side(kind, door)
        if kind == door then return kind end
        return (STANDS[kind] or kind == EMPTY) and FLOOR or WALL
    end
    local function corner(kind, a, b)
        return a == WALL and b == WALL and side(kind) or "."
    end
    local top, bottom = side(at(x, y - 1), "V"), side(at(x, y + 1), "V")
    local left, right = side(at(x - 1, y), "H"), side(at(x + 1, y), "H")
    return corner(at(x - 1, y - 1), top, left) .. top .. corner(at(x + 1, y - 1), top, right) .. left .. right
        .. corner(at(x - 1, y + 1), bottom, left) .. bottom .. corner(at(x + 1, y + 1), bottom, right)
end

-- Walls cast shadows on the floor to the right and up. The numbers choose one of four pieces of the floor's pattern.
local function floorKey(at, x, y)
    local function near(kind)
        return STANDS[kind] and FLOOR or kind == EMPTY and WALL or kind
    end
    return near(at(x - 1, y)) .. near(at(x - 1, y + 1)) .. near(at(x, y + 1)) .. string.format("%d%d", x % 2, y % 2)
end

-- What never appears in the original maps gets the tile of the most similar neighbours. Brushes don't make such places.
local function findTile(list, key)
    if not list[key] then
        local best, bestScore
        for other, tile in pairs(list) do
            local score = 0
            for i = 1, #key do
                local a, b = key:sub(i, i), other:sub(i, i)
                if a ~= b then
                    -- a door looks like a wall rather than like floor
                    score = score + ((a == FLOOR or b == FLOOR) and 5 or a:match("%d") and 100 or (a == "." or b == ".") and 1 or 3)
                end
            end
            if not best or score < bestScore or score == bestScore and tile < best then
                best, bestScore = tile, score
            end
        end
        list[key] = best
    end
    return list[key]
end

-- A map as kinds of places, and what this use of a brush has painted.
local function openDungeon(plane)
    local map = open(plane)
    map.painted = {}
    function map.at(x, y) return kindOf(map.get(x, y)) end
    function map.was(x, y) return kindOf(map.original(x, y)) end
    function map.paint(x, y, kind)
        if map.get(x, y) == wmOUTOFBOUND then return end
        map.set(x, y, TILES[kind] or wmEMPTY)
        map.painted[y * 65536 + x] = true
        map.left, map.top = min(map.left or x, x), min(map.top or y, y)
        map.right, map.bottom = max(map.right or x, x), max(map.bottom or y, y)
    end
    -- All places up to `far` tiles from what has been painted.
    function map.around(far, visit)
        if not map.left then return end
        for y = max(0, map.top - far), min(map.height - 1, map.bottom + far) do
            for x = max(0, map.left - far), min(map.width - 1, map.right + far) do visit(x, y) end
        end
    end
    return map
end

-- Doors and tables in both directions work in the same way: i goes along them and j across.
local function turn(map, isVertical)
    local t = { map = map, door = isVertical and "V" or "H", table = isVertical and "U" or "T" }
    if isVertical then
        function t.at(i, j) return map.at(j, i) end
        function t.was(i, j) return map.was(j, i) end
        function t.paint(i, j, kind) map.paint(j, i, kind) end
    else
        t.at, t.was, t.paint = map.at, map.was, map.paint
    end
    -- Where a wall is or can be.
    function t.isSolid(i, j)
        return t.at(i, j) == WALL or map.get(isVertical and j or i, isVertical and i or j) == wmEMPTY
    end
    -- From where to where the same goes on, for everything that is always inside of the map.
    function t.run(i, j)
        local kind, from, to = t.at(i, j), i, i
        while t.at(from - 1, j) == kind do from = from - 1 end
        while t.at(to + 1, j) == kind do to = to + 1 end
        return from, to
    end
    return t
end
local function along(isVertical, x, y)
    if isVertical then return y, x end
    return x, y
end

---- Doors ----

-- A piece of a wall that a door can hang on. `side` is where the wall goes on: -1 or 1.
local function isFrame(t, i, j, side)
    return t.at(i, j) == WALL and t.at(i + side, j) == WALL and STANDS[t.at(i, j - 1)] and STANDS[t.at(i, j + 1)]
end
-- One can go through here.
local function isWay(t, i, j) return t.at(i, j - 1) == FLOOR and t.at(i, j + 1) == FLOOR end

-- A door in a thin wall has one tile and grows when there's one next to it.
local function planInWall(t, i, j)
    if t.at(i, j) ~= WALL or not isWay(t, i, j) then return end
    local from, to = i, i
    for side = -1, 1, 2 do
        local k = i + side
        if t.at(k, j) == WALL and t.at(k + side, j) == t.door and isWay(t, k, j) then k = k + side end
        if t.at(k, j) == t.door then
            local first, last = t.run(k, j)
            from, to = min(from, first), max(to, last)
        end
    end
    if isFrame(t, from - 1, j, -1) and isFrame(t, to + 1, j, 1) then return { from = from, to = to } end
end

-- In a passage it goes from one side to the other, with a piece of a wall at both ends. A gap in a thin wall is filled whole.
local function planInPassage(t, i, j)
    if t.at(i, j) ~= FLOOR then return end
    local left, right = t.run(i, j)
    if right - left >= LONGEST + 2 or t.at(left - 1, j) ~= WALL or t.at(right + 1, j) ~= WALL then return end
    local isThinLeft, isThinRight = isFrame(t, left - 1, j, -1), isFrame(t, right + 1, j, 1)
    local from, to = isThinLeft and left or left + 1, isThinRight and right or right - 1
    local isNarrow = from > to
    if isNarrow then from, to = left, right end
    for k = left, right do
        local fits = k < from or k > to
        if fits then fits = STANDS[t.at(k, j - 1)] and STANDS[t.at(k, j + 1)] else fits = isWay(t, k, j) end
        if not fits then return end
    end
    if not isNarrow then return { from = from, to = to } end
    -- Its sides open a little before the door and behind it.
    local digs = {}
    for _, one in ipairs({ { left - 1, -1, isThinLeft }, { right + 1, 1, isThinRight } }) do
        local k, side = one[1], one[2]
        for p = -1, 1, 2 do
            if not one[3] and t.at(k, j + p) == WALL then
                -- No other room may open because of that, only where the passage ends anyway.
                local isEnd = t.at(k, j + 2 * p) == FLOOR and t.at(k - side, j + 2 * p) == FLOOR
                if not t.isSolid(k + side, j + p) or not isEnd and not t.isSolid(k, j + 2 * p) then return end
                digs[#digs + 1] = { k, j + p }
            elseif not STANDS[t.at(k, j + p)] then
                return
            end
        end
        if not t.isSolid(k + side, j) then return end
    end
    return { from = left, to = right, digs = digs, isNarrow = true }
end

local function putDoor(t, plan, j)
    for _, place in ipairs(plan.digs or {}) do t.paint(place[1], place[2], FLOOR) end
    for _, i in ipairs({ plan.from - 1, plan.to + 1 }) do
        if t.at(i, j) ~= WALL then t.paint(i, j, WALL) end
    end
    for i = plan.from, plan.to do t.paint(i, j, t.door) end
end

-- The best door in this place: the shorter one when it could go in both directions. `longest` are the longest ones that may go
-- through a passage horizontally and vertically.
local function planDoor(map, x, y, longest)
    local best, bestLength
    for n, isVertical in ipairs({ false, true }) do
        local t, i, j = turn(map, isVertical), along(isVertical, x, y)
        local plan = planInWall(t, i, j) or planInPassage(t, i, j)
        if plan and (t.at(i, j) == WALL or plan.to - plan.from < longest[n]) then
            local length = plan.to - plan.from + (plan.isNarrow and 1000 or 0)
            if not best or length < bestLength then
                best, bestLength = plan, length
                plan.t, plan.j = t, j
            end
        end
    end
    return best
end

-- What is at an end of a door: "stub" is a piece of a wall made for it, which sticks out of the side of a passage, "niche" is a side
-- that was opened for it.
local function endOf(t, i, j, side)
    if t.at(i, j) ~= WALL then return "gap" end
    local isNiche = t.at(i + side, j) == WALL
    for p = -1, 1, 2 do
        isNiche = isNiche and t.at(i, j + p) == FLOOR and t.at(i + side, j + p) == WALL and t.at(i, j + 2 * p) == WALL
    end
    if isNiche then return "niche" end
    if t.at(i + side, j) == WALL and (t.at(i + side, j - 1) == WALL or t.at(i + side, j + 1) == WALL) then return "stub" end
    return "wall"
end

-- A door in a passage leaves it open, without the pieces of walls that were made for it. A door in a wall leaves the wall, or a gap
-- when floor `opens` it.
local function removeDoor(t, i, j, opens)
    t.map.isErasing = true
    local from, to = t.run(i, j)
    local ends = { { from - 1, -1 }, { to + 1, 1 } }
    local isPassage = true
    for _, one in ipairs(ends) do
        one.kind = endOf(t, one[1], j, one[2])
        isPassage = isPassage and one.kind ~= "wall"
    end
    for k = from, to do t.paint(k, j, (isPassage or opens) and FLOOR or WALL) end
    for _, one in ipairs(isPassage and ends or {}) do
        if one.kind == "stub" then
            t.paint(one[1], j, FLOOR)
        elseif one.kind == "niche" then
            for p = -1, 1, 2 do
                -- Another door two tiles away may need it too.
                if t.at(one[1] - one[2], j + 2 * p) ~= t.door then t.paint(one[1], j + p, WALL) end
            end
        end
    end
    return isPassage
end

-- Whether a door still fits. What didn't change is right as it is, because a few original maps have something unusual there.
local function isRight(t, from, to, j)
    local function isNew(i, row) return t.at(i, row) ~= t.was(i, row) end
    for i = from, to do
        for p = -1, 1, 2 do
            if t.at(i, j + p) ~= FLOOR and (isNew(i, j) or isNew(i, j + p)) then return false end
        end
    end
    for _, one in ipairs({ { from - 1, -1 }, { to + 1, 1 } }) do
        local i, side = one[1], one[2]
        local isNewEnd = isNew(i, j) or isNew(i - side, j)
        if t.at(i, j) ~= WALL and isNewEnd or t.at(i + side, j) ~= WALL and (isNewEnd or isNew(i + side, j)) then return false end
        for p = -1, 1, 2 do
            if not STANDS[t.at(i, j + p)] and (isNewEnd or isNew(i, j + p)) then return false end
        end
    end
    return true
end

-- The longest part of a door that still fits stays, the rest becomes a wall.
local function shorten(t, from, to, j)
    local function isEnd(i, side)
        local isOwn = i >= from and i <= to
        local isNext = i + side >= from and i + side <= to
        return (isOwn or t.at(i, j) == WALL) and (isNext or t.at(i + side, j) == WALL)
            and STANDS[t.at(i, j - 1)] and STANDS[t.at(i, j + 1)]
    end
    for length = to - from + 1, 1, -1 do
        for first = from, to - length + 1 do
            local last = first + length - 1
            local fits = isEnd(first - 1, -1) and isEnd(last + 1, 1)
            for i = first, last do fits = fits and isWay(t, i, j) end
            if fits then
                for i = from, to do
                    if i < first or i > last then t.paint(i, j, WALL) end
                end
                return
            end
        end
    end
    for i = from, to do t.paint(i, j, WALL) end
end

---- Tables ----

-- Tables stand apart from each other and from doors, only those in different directions can touch.
local function canStand(t, i, j)
    if t.at(i, j) ~= FLOOR then return false end
    if IS_DOOR[t.at(i - 1, j)] or IS_DOOR[t.at(i + 1, j)] or IS_DOOR[t.at(i, j - 1)] or IS_DOOR[t.at(i, j + 1)] then return false end
    for k = i - 1, i + 1 do
        if t.at(k, j - 1) == t.table or t.at(k, j + 1) == t.table then return false end
    end
    return true
end

-- One more tile of a table, or a new one with two.
local function putTable(t, i, j)
    if t.at(i, j) == t.table then return true end
    if not canStand(t, i, j) then return false end
    if t.at(i - 1, j) ~= t.table and t.at(i + 1, j) ~= t.table then
        local other = canStand(t, i + 1, j) and i + 1 or canStand(t, i - 1, j) and i - 1
        if not other then return false end
        t.paint(other, j, t.table)
    end
    t.paint(i, j, t.table)
    return true
end

---- Finishing ----

-- Everything that a change needs around it, until nothing else changes. Floor that was painted `opens` doors.
local function settle(map, opens)
    local AROUND = { { -1, -1 }, { 0, -1 }, { 1, -1 }, { -1, 0 }, { 1, 0 }, { -1, 1 }, { 0, 1 }, { 1, 1 } }
    for _ = 1, 20 do
        local isDone, seen = true, {}
        -- Floor has walls around.
        map.around(1, function(x, y)
            if map.get(x, y) ~= wmEMPTY then return end
            for _, place in ipairs(AROUND) do
                local i, j = x + place[1], y + place[2]
                local kind = map.at(i, j)
                if kind ~= WALL and kind ~= EMPTY and map.painted[j * 65536 + i] then
                    map.paint(x, y, WALL)
                    isDone = false
                    return
                end
            end
        end)
        map.around(2, function(x, y)
            local kind = map.at(x, y)
            if seen[y * 65536 + x] or not IS_DOOR[kind] and not IS_TABLE[kind] then return end
            local isVertical = kind == "V" or kind == "U"
            local t, i, j = turn(map, isVertical), along(isVertical, x, y)
            local from, to = t.run(i, j)
            for k = from, to do
                local seenX, seenY = along(isVertical, k, j)
                seen[seenY * 65536 + seenX] = true
            end
            if IS_TABLE[kind] then
                if from == to and (t.at(i, j) ~= t.was(i, j) or t.was(i - 1, j) == kind or t.was(i + 1, j) == kind) then
                    t.paint(i, j, FLOOR)
                    isDone = false
                end
            elseif not isRight(t, from, to, j) then
                if opens then removeDoor(t, i, j, true) else shorten(t, from, to, j) end
                isDone = false
            end
        end)
        if isDone then return end
    end
end

-- Walls are only needed around floor. On a map with empty places, those that were only there because of what went away go too.
local function dropWalls(map)
    local function isNear(at, x, y)
        for j = y - 1, y + 1 do
            for i = x - 1, x + 1 do
                local kind = at(i, j)
                if kind ~= WALL and kind ~= EMPTY then return true end
            end
        end
        return false
    end
    local list, n = {}, 1
    map.around(2, function(x, y)
        if map.get(x, y) == wmEMPTY then list[#list + 1] = { x, y } end
    end)
    while list[n] do
        for y = list[n][2] - 1, list[n][2] + 1 do
            for x = list[n][1] - 1, list[n][1] + 1 do
                if map.at(x, y) == WALL and not isNear(map.at, x, y) and (map.painted[y * 65536 + x] or isNear(map.was, x, y)) then
                    map.paint(x, y, EMPTY)
                    list[#list + 1] = { x, y }
                end
            end
        end
        n = n + 1
    end
end

-- Chooses tiles. Those whose surroundings stay the same aren't touched, they may have been chosen by hand.
local function dress(map)
    local result = {}
    map.around(1, function(x, y)
        local kind, isNew = map.at(x, y), map.painted[y * 65536 + x]
        local tile
        if kind == WALL then
            local key = wallKey(map.at, x, y)
            if isNew or key ~= wallKey(map.was, x, y) then tile = findTile(tiles.walls, key) end
        elseif kind == FLOOR then
            local key = floorKey(map.at, x, y)
            if isNew or key ~= floorKey(map.was, x, y) then tile = findTile(tiles.floors, key) end
        elseif IS_TABLE[kind] then
            -- The beginning, the middle, the end.
            local dx, dy = kind == "T" and 1 or 0, kind == "U" and 1 or 0
            local isAfter, isBefore = map.at(x - dx, y - dy) == kind, map.at(x + dx, y + dy) == kind
            tile = TILES[kind] + (isAfter and (isBefore and 1 or 2) or 0)
        elseif isNew then
            tile = TILES[kind]
        end
        if tile then result[#result + 1] = { x, y, tile } end
    end)
    for _, one in ipairs(result) do map.set(one[1], one[2], one[3]) end
end

local function close(map, isRight)
    settle(map, map.opens)
    if map.isErasing then dropWalls(map) end
    dress(map)
    if isRight and not isRight() then return false end
    map.place()
    return true
end

---- The eraser ----

-- Tables and doors go first. Floor becomes solid wall when there's nothing on it under the eraser, or when a whole area is erased.
local function erase(map, x1, y1, x2, y2, isArea)
    map.isErasing = true
    local isInFront = false
    for y = y1, y2 do
        for x = x1, x2 do
            local kind = kindOf((wmGetTileBefore or wmGetTile)(map.plane, x, y))
            isInFront = isInFront or not isArea and (IS_DOOR[kind] or IS_TABLE[kind])
        end
    end
    for y = y1, y2 do
        for x = x1, x2 do
            local kind = map.at(x, y)
            if IS_DOOR[kind] then
                removeDoor(turn(map, kind == "V"), along(kind == "V", x, y))
            elseif IS_TABLE[kind] and isInFront then
                map.paint(x, y, FLOOR)
            end
        end
    end
    if isInFront then return end
    for y = y1, y2 do
        for x = x1, x2 do
            if map.get(x, y) ~= wmEMPTY then map.paint(x, y, WALL) end
        end
    end
end

---- Selecting ----

-- Places around the mouse, the nearest ones first.
local NEAR = {}
for y = -FAR, FAR do
    for x = -FAR, FAR do NEAR[#NEAR + 1] = { x, y, x * x + y * y } end
end
table.sort(NEAR, function(a, b)
    if a[3] ~= b[3] then return a[3] < b[3] end
    if a[2] ~= b[2] then return a[2] < b[2] end
    return a[1] < b[1]
end)

local DOOR = { name = "Door", name_PL = "Drzwi" }
local TABLES = {
    T = { name = "Horizontal table", name_PL = "Stół poziomy" }, U = { name = "Vertical table", name_PL = "Stół pionowy" },
}

local function find(map, x, y)
    local kind = map.at(x, y)
    if not IS_DOOR[kind] and not IS_TABLE[kind] then return end
    local isVertical = kind == "V" or kind == "U"
    local t, i, j = turn(map, isVertical), along(isVertical, x, y)
    local from, to = t.run(i, j)
    local found = { brush = TABLES[kind] or DOOR, moves = "xy", sides = isVertical and "tb" or "lr", adapts = true }
    found.x1, found.y1 = along(isVertical, from, j)
    found.x2, found.y2 = along(isVertical, to, j)

    -- Calls fits(from, to) for shorter and shorter ones, from the end that stays, and returns the first that does.
    local function stretch(first, last, shortest, fits)
        local isFromStart = first == from
        first, last = isFromStart and from or min(first, to - shortest + 1), isFromStart and max(last, from + shortest - 1) or to
        while last - first + 1 >= shortest do
            if fits(first, last) then return first, last end
            if isFromStart then last = last - 1 else first = first + 1 end
        end
    end
    if IS_TABLE[kind] then
        function found.remove()
            for k = from, to do t.paint(k, j, FLOOR) end
        end
        function found.place(left, top, right, bottom)
            local first, row = along(isVertical, left, top)
            local last = along(isVertical, right, bottom)
            found.remove()
            local function fits(a, b, line)
                if t.at(a - 1, line) == kind or t.at(b + 1, line) == kind then return false end
                for k = a, b do
                    if not canStand(t, k, line) then return false end
                end
                return true
            end
            local function draw(a, b, line)
                for k = a, b do t.paint(k, line, kind) end
                local newX, newY = along(isVertical, a, line)
                return newX, newY, newX, newY
            end
            if last - first ~= to - from then
                first, last = stretch(first, last, 2, function(a, b) return fits(a, b, row) end)
                if first then return draw(first, last, row) end
                return
            end
            for _, place in ipairs(NEAR) do
                local shift, line = along(isVertical, place[1], place[2])
                if fits(first + shift, last + shift, row + line) then return draw(first + shift, last + shift, row + line) end
            end
        end
        return found
    end

    -- In a passage it goes from side to side, so there's nothing to stretch.
    if endOf(t, from - 1, j, -1) ~= "wall" and endOf(t, to + 1, j, 1) ~= "wall" then found.sides = "" end
    function found.remove() removeDoor(t, i, j) end
    function found.place(left, top, right, bottom)
        local first, row = along(isVertical, left, top)
        local last = along(isVertical, right, bottom)
        found.remove()
        local function fits(way, a, b, line)
            for k = a, b do
                if way.at(k, line) ~= WALL or not isWay(way, k, line) then return false end
            end
            return isFrame(way, a - 1, line, -1) and isFrame(way, b + 1, line, 1)
        end
        local function draw(way, isTall, plan, line)
            putDoor(way, plan, line)
            local newX, newY = along(isTall, plan.from, line)
            return newX, newY, newX, newY
        end
        local length = to - from
        if last - first ~= length then
            first, last = stretch(first, last, 1, function(a, b) return fits(t, a, b, row) end)
            if first then return draw(t, isVertical, { from = first, to = last }, row) end
            return
        end
        -- The nearest wall or passage. The door turns only when it was dragged right onto one that goes the other way, or when there's no
        -- other place for it, and then it keeps its length, more or less.
        local x, y = floor((left + right) / 2), floor((top + bottom) / 2)
        local newX, newY
        local function put(place, isTurned)
            local isTall = isVertical ~= isTurned
            local way, middle, line = turn(map, isTall), along(isTall, x + place[1], y + place[2])
            local start = middle - floor(length / 2)
            local plan = fits(way, start, start + length, line) and { from = start, to = start + length } or planInPassage(way, middle, line)
            local longer = plan and plan.to - plan.from - length
            if not plan or longer > 2 or isTurned and abs(longer) > 1 then return false end
            newX, newY = draw(way, isTall, plan, line)
            return true
        end
        local isDone = put(NEAR[1], false) or put(NEAR[1], true)
        for i = 1, 2 * #NEAR do isDone = isDone or put(NEAR[(i - 1) % #NEAR + 1], i > #NEAR) end
        return newX, newY, newX, newY
    end
    return found
end

---- Brushes ----

-- Whether this move of the mouse has already made something of these kinds here.
local function isJustMade(map, x, y, far, kinds)
    for j = y - far, y + far do
        for i = x - far, x + far do
            if kinds[map.at(i, j)] and wmGetTileBefore and not kinds[kindOf(wmGetTileBefore(map.plane, i, j))] then return true end
        end
    end
    return false
end

local function paintDoor(map, x1, y1, x2, y2, isArea)
    local isDone = false
    for y = y1, y2 do
        for x = x1, x2 do
            local plan = planDoor(map, x, y, { 0, 0 })
            if plan then
                putDoor(plan.t, plan, plan.j)
                isDone = true
            end
        end
    end
    local x, y = floor((x1 + x2) / 2), floor((y1 + y2) / 2)
    if isDone or not isArea and isJustMade(map, x, y, APART, IS_DOOR) or IS_DOOR[map.at(x, y)] then return end
    -- A click on a wall means this wall, elsewhere also the passage. Another place in it can be only a little wider.
    local longest = { LONGEST, LONGEST }
    for _, place in ipairs(NEAR) do
        local plan = map.at(x, y) ~= WALL and planDoor(map, x + place[1], y + place[2], longest)
            or planDoor(map, x + place[1], y + place[2], { 0, 0 })
        if plan then return putDoor(plan.t, plan, plan.j) end
        if place[3] == 0 then
            for n, isVertical in ipairs({ false, true }) do
                local t, i, j = turn(map, isVertical), along(isVertical, x, y)
                local first, last = i, i
                while STANDS[t.at(first - 1, j)] do first = first - 1 end
                while STANDS[t.at(last + 1, j)] do last = last + 1 end
                longest[n] = min(LONGEST, last - first + 3)
            end
        end
    end
end

local function paintTable(map, isVertical, x1, y1, x2, y2, isArea)
    local t = turn(map, isVertical)
    local i1, j1 = along(isVertical, x1, y1)
    local i2, j2 = along(isVertical, x2, y2)
    if isArea then
        for j = j1, j2 do
            for i = i1, i2 do
                -- The second tile has to be in the area too.
                local isIn = i < i2 and canStand(t, i + 1, j) or i1 == i2 or t.at(i - 1, j) == t.table
                if isIn then putTable(t, i, j) end
            end
        end
        return
    end
    if putTable(t, i1, j1) or isJustMade(map, x1, y1, FAR + 1, { [t.table] = true }) then return end
    for _, place in ipairs(NEAR) do
        if putTable(t, along(isVertical, x1 + place[1], y1 + place[2])) then return end
    end
end

-- Walls and floor. `only` is the kind that the right button replaces.
local function paintKind(map, kind, x1, y1, x2, y2, only)
    local where = wmGetPaintOn and wmGetPaintOn() or 0
    for y = y1, y2 do
        for x = x1, x2 do
            local isAllowed = not only or map.at(x, y) == only
            if not only and where ~= 0 then
                local before = kindOf((wmGetTileBefore or wmGetTile)(map.plane, x, y))
                if where == ON_EMPTY then isAllowed = before == EMPTY elseif where == ON_TILES then isAllowed = before ~= EMPTY end
            end
            -- A map has walls all around.
            local isEdge = x == 0 or y == 0 or x == map.width - 1 or y == map.height - 1
            if isAllowed and (kind == WALL or not isEdge) then map.paint(x, y, kind) end
        end
    end
end

local function brush(name, name_PL, icon, options)
    local entry = { name = name, name_PL = name_PL, icon = icon, picture = options.picture, layer = "ACTION" }
    local setting
    if options.sizes then
        function entry.settings()
            setting = wmAddSetting(wmSlider, wmGetLangCode() == "PL" and "Rozmiar" or "Size", 1, SIZES)
        end
    end
    function entry.placed(plane, x, y, x2, y2, removing)
        local isArea = x2 ~= nil
        x, y, x2, y2 = floor(x), floor(y), floor(x2 or x), floor(y2 or y)
        if not isArea and setting then
            local size = floor(wmGetSettingValue(setting))
            x, y = x - floor((size - 1) / 2), y - floor((size - 1) / 2)
            x2, y2 = x + size - 1, y + size - 1
        end
        local map = openDungeon(plane)
        if removing then
            options.remove(map, x, y, x2, y2, isArea)
        else
            options.paint(map, x, y, x2, y2, isArea)
        end
        close(map)
    end
    return entry
end

local function painted(kind)
    return function(map, x1, y1, x2, y2)
        map.opens = kind == FLOOR
        paintKind(map, kind, x1, y1, x2, y2)
    end
end
local function removed(kinds)
    return function(map, x1, y1, x2, y2)
        for y = y1, y2 do
            for x = x1, x2 do
                local kind = map.at(x, y)
                if kinds[kind] and IS_DOOR[kind] then
                    removeDoor(turn(map, kind == "V"), along(kind == "V", x, y))
                elseif kinds[kind] then
                    map.paint(x, y, FLOOR)
                end
            end
        end
    end
end

local eraser = brush("Eraser", "Gumka", 43, {
    sizes = true, paint = erase,
    remove = function(map, x1, y1, x2, y2, isArea) erase(map, x1, y1, x2, y2, isArea) end,
})
local selected = selecting({ open = openDungeon, close = close }, find)
eraser.eraser, eraser.pick, eraser.reshape = true, selected.pick, selected.reshape

return {
    brush("Floor", "Podłoga", 125, {
        sizes = true, paint = painted(FLOOR),
        remove = function(map, x1, y1, x2, y2)
            map.isErasing = true
            paintKind(map, WALL, x1, y1, x2, y2, FLOOR)
        end,
    }),
    brush("Wall", "Ściana", 43, {
        sizes = true, paint = painted(WALL),
        remove = function(map, x1, y1, x2, y2)
            map.opens = true
            paintKind(map, FLOOR, x1, y1, x2, y2, WALL)
        end,
    }),
    brush(DOOR.name, DOOR.name_PL, 71, { picture = { width = 3, 63, 71, 64 }, paint = paintDoor, remove = removed(IS_DOOR) }),
    brush(TABLES.T.name, TABLES.T.name_PL, 130, {
        picture = { width = 3, 129, 130, 131 }, remove = removed({ T = true }),
        paint = function(map, ...) paintTable(map, false, ...) end,
    }),
    brush(TABLES.U.name, TABLES.U.name_PL, 133, {
        picture = { width = 1, 132, 133, 134 }, remove = removed({ U = true }),
        paint = function(map, ...) paintTable(map, true, ...) end,
    }),
    eraser,
}
