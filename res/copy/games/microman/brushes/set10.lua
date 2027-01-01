-- Brushes of MicroMan. In its rooms the tile of a wall follows from what is around it, so here a place is only a letter, see below.
--
-- Ladders and small blocks are half a tile wide. A ladder leans on a wall beside it. Where it goes through a floor, the other half of
-- its tile is still a wall. It always comes out at both ends then, as in the original rooms.
local open, selecting, terrain = include("map"), include("selecting"), include("terrain")
local floor, min, max, abs, huge = math.floor, math.min, math.max, math.abs, math.huge
local key, split, chance = terrain.key, terrain.split, terrain.chance

local NOTHING, WALL = ".", "#"
local LEFT, RIGHT = "[", "]" -- small blocks in the left and in the right half of a tile
local OUTSIDE = "-" -- between the rooms, when all of them are shown as one map
local ALONE = { l = "l", L = "l", r = "r", R = "r" } -- a ladder in the left or right half, with nothing in the other one
local IN_WALL = { l = "L", L = "L", r = "R", R = "R" } -- the same with a wall there
local SIDE = { l = -1, L = -1, r = 1, R = 1 } -- where the wall is that a ladder leans on
local HALVES = { [WALL] = { true, true }, L = { false, true }, R = { true, false } } -- which halves are a wall
local TILES = { [NOTHING] = 1, [WALL] = 10, [LEFT] = 53, [RIGHT] = 54, l = 31, r = 32, L = 34, R = 38 } -- before they get their final look
local HIDDEN = 2 -- looks like nothing, but is solid

-- By the sides on which there's no wall: top, bottom, left, right. Some stand for more than one tile.
local WALLS = {
    [""] = { 10, 9, 11, 8, 12, 10, 9, 7, 11, 6, 8, 14, 10, 12, 9, 13, 11, 8, 7, 5 },
    t = 16, b = 18, l = 15, r = 17, tl = 19, tr = 20, br = 21, bl = 22, tb = 23, lr = 24, tlr = 25, tbr = 26, blr = 27, tbl = 28,
    tblr = { 29, 30 },
}
-- By the corners without a wall, where there is one on both sides of them: 1 top left, 2 top right, 4 bottom left, 8 bottom right.
local CORNERS = {
    [""] = { [1] = 49, [2] = 50, [3] = 45, [4] = 44, [5] = 48, [8] = 43, [10] = 46, [12] = 47 },
    t = { [4] = 51, [8] = 52 },
}
local LADDERS = {
    l = 31, r = 32, L = { [""] = 34, t = 33, b = 35, tb = 36 }, R = { [""] = 38, t = 37, b = 39, tb = 40 },
}

local ROOM = 16 -- tiles in a row and in a column of a room
local SIZES = 10
local ON_EMPTY, ON_TILES = 1, 2 -- what wmGetPaintOn returns, besides 0 for everywhere
local FAR = 3 -- how far from the mouse a ladder looks for a wall
local BIGGEST = 150 -- tiles of an island that can be selected as a whole
local ROUNDS = 50 -- of finishing, more than anything needs

local KINDS = { [31] = "l", [32] = "r", [53] = LEFT, [54] = RIGHT }
for tile = 5, 52 do KINDS[tile] = KINDS[tile] or tile >= 33 and (tile <= 36 and "L" or tile <= 40 and "R") or WALL end

---- A map as letters ----

local function openRooms(plane)
    local map = open(plane)
    map.cleared = {} -- where even what looks like nothing has been erased
    local isRoom, hasRooms = {}, map.width > ROOM or map.height > ROOM
    -- Nothing that is painted between the rooms would be saved.
    local function isOutside(x, y)
        if not hasRooms then return false end
        local left, top = x - x % ROOM, y - y % ROOM
        local k = key(left, top)
        if isRoom[k] == nil then
            isRoom[k] = false
            for j = top, min(top + ROOM, map.height) - 1 do
                for i = left, min(left + ROOM, map.width) - 1 do isRoom[k] = isRoom[k] or wmGetTile(plane, i, j) ~= wmEMPTY end
            end
        end
        return not isRoom[k]
    end
    -- Behind the edge of a room the same goes on, as in the next room. The second result tells behind which one, -1 for the left one.
    local function read(get)
        return function(x, y)
            local edge = x < 0 and -1 or x >= map.width and 1 or nil
            x, y = max(0, min(map.width - 1, x)), max(0, min(map.height - 1, y))
            return isOutside(x, y) and OUTSIDE or KINDS[get(x, y)] or NOTHING, edge
        end
    end
    function map.first(x, y) return (wmGetTileBefore or wmGetTile)(plane, x, y) end -- what was there before the button went down
    map.at, map.was, map.began = read(map.get), read(map.original), read(map.first)
    function map.isIn(x, y) return x >= 0 and y >= 0 and x < map.width and y < map.height and not isOutside(x, y) end
    function map.paint(x, y, kind)
        if map.isIn(x, y) and map.at(x, y) ~= kind then map.set(x, y, TILES[kind]) end
    end
    -- Visits all places so far from what has changed, row by row.
    function map.around(far, visit)
        local list, seen = {}, {}
        for k in pairs(map.touched) do
            local x, y = split(k)
            for j = max(0, y - far), min(map.height - 1, y + far) do
                for i = max(0, x - far), min(map.width - 1, x + far) do
                    local other = key(i, j)
                    if not seen[other] then
                        seen[other] = true
                        list[#list + 1] = other
                    end
                end
            end
        end
        table.sort(list)
        for _, k in ipairs(list) do visit(split(k)) end
    end
    return map
end

-- Is there no wall in a half of a tile, 1 for the left one and 2 for the right one?
local function isOpen(at, x, y, half)
    local kind, edge = at(x, y)
    return kind ~= OUTSIDE and not (HALVES[kind] and HALVES[kind][edge and (edge < 0 and 1 or 2) or half])
end

-- What a place has to look like: its letter, and the sides and the corners without a wall.
local function look(at, x, y)
    local kind = at(x, y)
    if not HALVES[kind] then return kind, "", 0 end
    if kind ~= WALL then
        local half = HALVES[kind][1] and 1 or 2
        return kind, (isOpen(at, x, y - 1, half) and "t" or "") .. (isOpen(at, x, y + 1, half) and "b" or ""), 0
    end
    local above, below = { isOpen(at, x, y - 1, 1), isOpen(at, x, y - 1, 2) }, { isOpen(at, x, y + 1, 1), isOpen(at, x, y + 1, 2) }
    local isLeft, isRight = isOpen(at, x - 1, y, 2), isOpen(at, x + 1, y, 1)
    local sides = (above[1] and above[2] and "t" or "") .. (below[1] and below[2] and "b" or "")
    sides = sides .. (isLeft and "l" or "") .. (isRight and "r" or "")
    local corners = 0
    if not above[1] and not isLeft and isOpen(at, x - 1, y - 1, 2) then corners = corners + 1 end
    if not above[2] and not isRight and isOpen(at, x + 1, y - 1, 1) then corners = corners + 2 end
    if not below[1] and not isLeft and isOpen(at, x - 1, y + 1, 2) then corners = corners + 4 end
    if not below[2] and not isRight and isOpen(at, x + 1, y + 1, 1) then corners = corners + 8 end
    return kind, sides, corners
end

-- The tile with as many of the corners as possible. The original rooms leave out those without a tile as well.
local function cornerTile(list, corners)
    local best, most
    for have = 1, 15 do
        local count, rest, other = 0, corners, have
        for _ = 1, 4 do
            if other % 2 == 1 then count = rest % 2 == 1 and count + 1 or -huge end
            rest, other = floor(rest / 2), floor(other / 2)
        end
        if list and list[have] and count > (most or 0) then best, most = list[have], count end
    end
    return best
end

-- Walls inside have many tiles that fit together in any order. The same one is never next to itself.
local function choose(map, list, x, y)
    local first = chance(x, y, #list)
    for n = 0, #list - 1 do
        local tile = list[(first + n - 1) % #list + 1]
        if map.get(x - 1, y) ~= tile and map.get(x, y - 1) ~= tile then return tile end
    end
    return list[first]
end

local function tileFor(map, x, y)
    local kind, sides, corners = look(map.at, x, y)
    if kind ~= WALL then
        local tiles = LADDERS[kind] or TILES[kind]
        return type(tiles) == "table" and tiles[sides] or tiles
    end
    local tiles = corners > 0 and cornerTile(CORNERS[sides], corners) or WALLS[sides]
    return type(tiles) == "table" and choose(map, tiles, x, y) or tiles
end

---- Finishing ----

-- The rows of a ladder.
local function runOf(map, at, x, y)
    local letter, from, to = ALONE[at(x, y)], y, y
    while map.isIn(x, from - 1) and ALONE[at(x, from - 1)] == letter do from = from - 1 end
    while map.isIn(x, to + 1) and ALONE[at(x, to + 1)] == letter do to = to + 1 end
    return from, to
end

-- Is there something beside a place that a ladder can lean on? Nobody knows what is behind the edge of a room.
local function leans(map, at, letter, x, y)
    local side = SIDE[letter]
    if not map.isIn(x + side, y) then return true end
    return not isOpen(at, x + side, y, side > 0 and 1 or 2) or at(x + side, y) == (side > 0 and LEFT or RIGHT)
end

local function isLeaning(map, at, letter, x, from, to)
    for y = from, to do
        if leans(map, at, letter, x, y) then return true end
    end
    return false
end

-- Ladders need something to lean on, and those in a wall have to come out of it. What the original rooms have stays as long as nothing
-- changes around it.
local function settle(map)
    for _ = 1, ROUNDS do
        local isDone, seen = true, {}
        local function change(x, y, kind)
            map.paint(x, y, kind)
            isDone = false
        end
        -- A ladder that has lost everything beside it goes, and so does a part of one that was cut off.
        map.around(1, function(x, y)
            local letter = ALONE[map.at(x, y)]
            if not letter or seen[key(x, y)] then return end
            local from, to = runOf(map, map.at, x, y)
            local isNew = ALONE[map.was(x, from - 1)] == letter or ALONE[map.was(x, to + 1)] == letter
            for j = from, to do
                seen[key(x, j)] = true
                isNew = isNew or ALONE[map.was(x, j)] ~= letter
            end
            if isLeaning(map, map.at, letter, x, from, to) or not isNew and not isLeaning(map, map.was, letter, x, from, to) then return end
            for j = from, to do change(x, j, HALVES[map.at(x, j)] and WALL or NOTHING) end
        end)
        map.around(1, function(x, y)
            local kind = map.at(x, y)
            if not ALONE[kind] or not HALVES[kind] then return end
            local isNew = false
            for j = y - 1, y + 1 do
                for i = x - 1, x + 1 do isNew = isNew or map.at(i, j) ~= map.was(i, j) end
            end
            if not isNew then return end
            if isOpen(map.at, x - SIDE[kind], y, SIDE[kind] > 0 and 2 or 1) then
                change(x, y, ALONE[kind])
            elseif map.at(x, y - 1) == WALL or map.at(x, y + 1) == WALL then
                change(x, y, WALL)
            end
        end)
        if isDone then return end
    end
end

-- Chooses tiles. Those whose surroundings stay the same aren't touched, they may have been chosen by hand.
local function dress(map)
    map.around(1, function(x, y)
        local kind, sides, corners = look(map.at, x, y)
        local function isLike(at)
            local otherKind, otherSides, otherCorners = look(at, x, y)
            return kind == otherKind and sides == otherSides and corners == otherCorners
        end
        if kind == OUTSIDE or kind == NOTHING and map.cleared[key(x, y)] then return end
        if isLike(map.began) then return map.set(x, y, map.first(x, y)) end
        if isLike(map.was) then return map.set(x, y, map.original(x, y)) end
        map.set(x, y, tileFor(map, x, y))
    end)
end

local function close(map, isRight)
    settle(map)
    dress(map)
    if isRight and not isRight() then return false end
    map.place()
    return true
end

---- Ladders ----

-- Something can be drawn there without taking anything away.
local function isFree(map, x, y)
    return map.isIn(x, y) and map.at(x, y) == NOTHING and map.get(x, y) ~= HIDDEN
end

-- The last row of a ladder that goes down to the floor.
local function findFloor(map, letter, x, y)
    while isFree(map, x, y + 1) or map.isIn(x, y + 1) and ALONE[map.at(x, y + 1)] == letter do y = y + 1 end
    return y
end

-- Ladders go through walls, but not through other ladders and small blocks. Returns false when something is in the way.
local function drawLadder(map, letter, x, from, to)
    for y = from, to do
        local kind = map.at(x, y)
        if kind == WALL then
            map.paint(x, y, IN_WALL[letter])
        elseif ALONE[kind] ~= letter then
            if not isFree(map, x, y) then return false end
            map.paint(x, y, letter)
        end
    end
    return from <= to
end

local function removeLadder(map, x, from, to)
    for y = from, to do map.paint(x, y, HALVES[map.at(x, y)] and WALL or NOTHING) end
end

-- The best place for a ladder in an area of tiles: its column, its row and its letter.
local function findLean(map, x1, y1, x2, y2, measure)
    local best, least
    for y = max(0, y1), min(map.height - 1, y2) do
        for x = max(0, x1), min(map.width - 1, x2) do
            for n, letter in ipairs({ "r", "l" }) do
                local kind, fits = map.at(x, y), false
                if ALONE[kind] then fits = ALONE[kind] == letter
                elseif kind == WALL then fits = ALONE[map.at(x, y - 1)] == letter or ALONE[map.at(x, y + 1)] == letter -- it goes on there
                else fits = isFree(map, x, y) and map.isIn(x + SIDE[letter], y) and leans(map, map.at, letter, x, y) end
                local far = fits and measure(x, y) + n / 4
                if fits and (not best or far < least) then best, least = { x = x, y = y, letter = letter }, far end
            end
        end
    end
    return best
end

-- While the button is down, a ladder is drawn anew after each move of the mouse from what was there before.
local stroke = {}
local function beginUse(map)
    local number = wmGetStroke and wmGetStroke()
    if not number or stroke.number ~= number or stroke.plane ~= map.plane then
        stroke = { number = number, plane = map.plane, changed = {}, waiting = {} }
    end
    return stroke
end

local function paintLadder(map, x, y)
    local use = beginUse(map)
    for k, tile in pairs(use.changed) do
        local i, j = split(k)
        map.set(i, j, tile)
    end
    if not use.start then
        use.start = findLean(map, x - FAR, y - FAR, x + FAR, y + FAR, function(i, j) return 2 * abs(i - x) + 3 * abs(j - y) end)
        if not use.start then return end
        use.start.mouse = y
    end
    -- It stands on the floor, or ends at the mouse when that went down.
    local column, row, letter, mouse = use.start.x, use.start.y, use.start.letter, use.start.mouse
    local top, bottom = y < mouse and min(row, y) or row, y > mouse and max(row, y) or findFloor(map, letter, column, row)
    while top < row and not leans(map, map.at, letter, column, top) do top = top + 1 end
    for j = row, top, -1 do
        if not drawLadder(map, letter, column, j, j) then break end
    end
    for j = row, min(bottom, map.height - 1) do
        if not drawLadder(map, letter, column, j, j) then break end
    end
    settle(map)
    use.changed = {}
    for k in pairs(map.touched) do use.changed[k] = map.first(split(k)) end
end

---- Objects ----

local function set(names)
    local result = {}
    for name in names:gmatch("%S+") do result[name] = true end
    return result
end
-- These are in the air on their own.
local FLYING = set [[
    Elevator WaitingElevator ShyElevator FadeBlock BubbleShip Magnet SpinShooter SpinRocket CircleShooter ShipBoss
    MirrorAcross MirrorOver MirrorBoth Start
]]
local WIDTH, HEIGHT = 32, 20 -- of a tile, in pixels
local OVER = 30 -- how far over a floor things lie that belong to it

-- The tile that an object holds on to and the side of it, in which "t" is the top.
local function findHolder(map, object)
    local logic = wmGetObjectLogic(object)
    if FLYING[logic] then return end
    local x, y = wmGetObjectParam(object, wmobjPosX), wmGetObjectParam(object, wmobjPosY)
    local width, height = wmGetObjectParam(object, wmobjWidth), wmGetObjectParam(object, wmobjHeight)
    local function solidAt(i, j)
        local column, row = floor(i / WIDTH), floor(j / HEIGHT)
        local kind, half = map.at(column, row), i % WIDTH < WIDTH / 2 and 1 or 2
        if not map.isIn(column, row) then return end
        if HALVES[kind] and HALVES[kind][half] or kind == (half == 1 and LEFT or RIGHT) then return { column, row } end
    end
    if logic == "WallShooter" then
        local side = wmGetObjectParam(object, wmobjFaceDir) == 4 and 1 or -1
        return solidAt(x + side * (floor(width / 2) + 3), y), side > 0 and "l" or "r"
    end
    if logic == "ExtendingShooter" then return solidAt(x, y) or solidAt(x, y - floor(height / 2) - 3), "b" end
    for far = -6, OVER, 4 do
        for _, across in ipairs({ 0, -floor(width / 3), floor(width / 3) }) do
            local tile = solidAt(x + across, y + floor(height / 2) + far)
            if tile then return tile, "t" end
        end
    end
end

-- Objects that go along with something. When only one of its sides is dragged, those on this side do.
local function attach(found, map)
    local list = {}
    if not wmGetObjectsInArea or not wmMoveObject or not found.has then return function() end end
    local x1, y1, x2, y2 = (found.x1 - 2) * WIDTH, (found.y1 - 4) * HEIGHT, (found.x2 + 3) * WIDTH - 1, (found.y2 + 3) * HEIGHT - 1
    for _, object in pairs(wmGetObjectsInArea(x1, y1, x2, y2) or {}) do
        local tile, side = findHolder(map, object)
        if tile and found.has(tile[1], tile[2], side) then
            local x, y = wmGetObjectParam(object, wmobjPosX), wmGetObjectParam(object, wmobjPosY)
            list[#list + 1] = { object = object, side = side, x = x, y = y }
        end
    end
    return function(new)
        if not new then return end
        local dx, dy = { l = new.x1 - found.x1, r = new.x2 - found.x2 }, { t = new.y1 - found.y1, b = new.y2 - found.y2 }
        local isMoved = not found.edge and dx.l == dx.r and dy.t == dy.b
        for _, one in ipairs(list) do
            local right, down = dx[one.side] or isMoved and dx.l or 0, dy[one.side] or isMoved and dy.t or 0
            if right ~= 0 or down ~= 0 then wmMoveObject(one.object, one.x + right * WIDTH, one.y + down * HEIGHT) end
        end
    end
end

---- Selecting ----

local WALLS_NAME = { name = "Wall", name_PL = "Ściana" }
local PLATFORM, PILLAR = { name = "Platform", name_PL = "Platforma" }, { name = "Pillar", name_PL = "Słup" }
local LADDER, BLOCK = { name = "Ladder", name_PL = "Drabina" }, { name = "Small block", name_PL = "Mały klocek" }

-- A wall in a place. A ladder there stays when it can go on through the wall.
local function putWall(map, x, y)
    local kind = map.at(x, y)
    if not HALVES[kind] then map.paint(x, y, IN_WALL[kind] or WALL) end
end
local function removeWall(map, x, y)
    local kind = map.at(x, y)
    if HALVES[kind] then map.paint(x, y, ALONE[kind] or NOTHING) end
end

-- Ladders that lean only on places for which has(x, y) is true, next to one of `cells`.
local function findLadders(map, cells, has)
    local list, seen = {}, {}
    for _, cell in ipairs(cells) do
        for side = -1, 1, 2 do
            local x, y = cell[1] - side, cell[2]
            local letter = ALONE[map.at(x, y)]
            if map.isIn(x, y) and letter and SIDE[letter] == side and not seen[key(x, y)] and leans(map, map.at, letter, x, y) then
                local from, to = runOf(map, map.at, x, y)
                local isOwn = true
                for j = from, to do
                    seen[key(x, j)] = true
                    isOwn = isOwn and (has(x + side, j) or not leans(map, map.at, letter, x, j))
                end
                local below = map.at(x, to + 1)
                if isOwn then
                    list[#list + 1] = {
                        x = x, from = from, to = to, letter = letter, side = side,
                        stands = map.isIn(x, to + 1) and below ~= NOTHING and not ALONE[below],
                    }
                end
            end
        end
    end
    return list
end
-- Draws such a ladder in another place. One that stood on the floor does so again.
local function moveLadder(map, ladder, x, from, to)
    if ladder.stands then to = findFloor(map, ladder.letter, x, from) end
    return map.at(x, from) == NOTHING and drawLadder(map, ladder.letter, x, from, to) and isLeaning(map, map.at, ladder.letter, x, from, to)
end

local function findLadder(map, x, y)
    local letter = ALONE[map.at(x, y)]
    if not letter then return end
    local from, to = runOf(map, map.at, x, y)
    local below = map.at(x, to + 1)
    local stands = map.isIn(x, to + 1) and below ~= NOTHING and not ALONE[below]
    local found = { brush = LADDER, x1 = x, y1 = from, x2 = x, y2 = to, sides = "tb", moves = "xy", adapts = true }
    function found.remove() removeLadder(map, x, from, to) end
    function found.place(left, top, _, bottom)
        found.remove()
        if left == x and bottom - top ~= to - from then
            if drawLadder(map, letter, x, top, bottom) then return x, top end
            return
        end
        -- The nearest place at a wall, on any side of it.
        local place = findLean(map, left - FAR, top - FAR, left + FAR, top + FAR, function(i, j)
            return map.at(i, j) == NOTHING and 2 * abs(i - left) + 3 * abs(j - top) or huge
        end)
        if not place or map.at(place.x, place.y) ~= NOTHING then return end
        local last = stands and findFloor(map, place.letter, place.x, place.y) or place.y + to - from
        if last >= map.height or not drawLadder(map, place.letter, place.x, place.y, last) then return end
        return place.x, place.y, place.x, place.y
    end
    return found
end

local function findBlock(map, x, y)
    local kind = map.at(x, y)
    if kind ~= LEFT and kind ~= RIGHT then return end
    local ladders = findLadders(map, { { x, y } }, function(i, j) return i == x and j == y end)
    local found = { brush = BLOCK, x1 = x, y1 = y, x2 = x, y2 = y, sides = "", moves = "xy" }
    function found.has(i, j) return i == x and j == y end
    function found.remove() map.paint(x, y, NOTHING) end
    function found.place(left, top)
        found.remove()
        for _, one in ipairs(ladders) do removeLadder(map, one.x, one.from, one.to) end
        if not isFree(map, left, top) then return end
        map.paint(left, top, kind)
        for _, one in ipairs(ladders) do
            if not moveLadder(map, one, one.x + left - x, one.from + top - y, one.to + top - y) then return end
        end
        return left, top
    end
    return found
end

-- Anything that is made of walls and can be taken from its place: `cells` are its tiles.
local function makeWhole(map, brush, cells, sides)
    local isMine, found = {}, { brush = brush, family = WALLS_NAME, sides = sides, moves = "xy" }
    for _, cell in ipairs(cells) do
        local x, y = cell[1], cell[2]
        isMine[key(x, y)] = true
        found.x1, found.y1 = min(found.x1 or x, x), min(found.y1 or y, y)
        found.x2, found.y2 = max(found.x2 or x, x), max(found.y2 or y, y)
    end
    function found.has(x, y) return isMine[key(x, y)] == true end
    local ladders = findLadders(map, cells, found.has)
    function found.remove()
        for _, cell in ipairs(cells) do removeWall(map, cell[1], cell[2]) end
    end
    function found.place(left, top, right, bottom)
        local dx, dy = left - found.x1, top - found.y1
        local isMoved = right - found.x2 == dx and bottom - found.y2 == dy
        for _, one in ipairs(ladders) do removeLadder(map, one.x, one.from, one.to) end
        found.remove()
        local new = {}
        if isMoved then
            for _, cell in ipairs(cells) do new[#new + 1] = { cell[1] + dx, cell[2] + dy } end
        else
            for y = top, bottom do
                for x = left, right do new[#new + 1] = { x, y } end
            end
        end
        for _, cell in ipairs(new) do
            if not isFree(map, cell[1], cell[2]) and not (map.isIn(cell[1], cell[2]) and ALONE[map.at(cell[1], cell[2])]) then return end
        end
        for _, cell in ipairs(new) do putWall(map, cell[1], cell[2]) end
        for _, one in ipairs(ladders) do
            local x = one.x + (one.side > 0 and left - found.x1 or right - found.x2)
            local from = isMoved and one.from + dy or one.from == found.y1 and top or one.from
            if not moveLadder(map, one, x, from, isMoved and one.to + dy or one.to) then return end
        end
        return new[1][1], new[1][2], left, top
    end
    return found
end

-- All walls that are joined with the one in this place, when they don't reach the edge of the map.
local function findIsland(map, x, y)
    local cells, seen, n = { { x, y } }, { [key(x, y)] = true }, 1
    while cells[n] do
        local i, j = cells[n][1], cells[n][2]
        local halves = HALVES[map.at(i, j)]
        for _, way in ipairs({ { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }) do
            local a, b = i + way[1], j + way[2]
            local other = HALVES[map.at(a, b)]
            local isJoined
            if way[2] == 0 then isJoined = other and halves[way[1] < 0 and 1 or 2] and other[way[1] < 0 and 2 or 1]
            else isJoined = other and (halves[1] and other[1] or halves[2] and other[2]) end
            if map.at(a, b) == OUTSIDE or isJoined and not map.isIn(a, b) then return end
            if isJoined and not seen[key(a, b)] then
                seen[key(a, b)] = true
                cells[#cells + 1] = { a, b }
            end
        end
        if #cells > BIGGEST then return end
        n = n + 1
    end
    table.sort(cells, function(a, b) return key(a[1], a[2]) < key(b[1], b[2]) end)
    local left, top, right, bottom = huge, huge, -huge, -huge
    for _, cell in ipairs(cells) do
        left, top, right, bottom = min(left, cell[1]), min(top, cell[2]), max(right, cell[1]), max(bottom, cell[2])
    end
    local isWhole = #cells == (right - left + 1) * (bottom - top + 1)
    local brush = WALLS_NAME
    if isWhole then brush = top == bottom and PLATFORM or left == right and PILLAR or brush end
    return makeWhole(map, brush, cells, isWhole and "lrtb" or "")
end

-- A wall that is one tile thick here, as far as it stays so. Its ends may be joined with other walls.
local function findThin(map, x, y, isTall)
    local function isThin(i, j)
        local halves = HALVES[map.at(i, j)]
        if not halves or not map.isIn(i, j) then return false end
        if isTall then return halves[1] and halves[2] and isOpen(map.at, i - 1, j, 2) and isOpen(map.at, i + 1, j, 1) end
        for half = 1, 2 do
            if halves[half] and not (isOpen(map.at, i, j - 1, half) and isOpen(map.at, i, j + 1, half)) then return false end
        end
        return true
    end
    if not isThin(x, y) then return end
    local dx, dy = isTall and 0 or 1, isTall and 1 or 0
    local i, j, cells = x, y, {}
    while isThin(i - dx, j - dy) do i, j = i - dx, j - dy end
    while isThin(i, j) do
        cells[#cells + 1] = { i, j }
        i, j = i + dx, j + dy
    end
    return makeWhole(map, isTall and PILLAR or PLATFORM, cells, isTall and "tb" or "lr")
end

-- A straight edge of a wall, on its top, bottom, left or right side.
local function findEdge(map, x, y, dx, dy)
    local function isEdge(i, j)
        local halves = HALVES[map.at(i, j)]
        if not halves or not map.isIn(i, j) then return false end
        if dx ~= 0 then return halves[dx < 0 and 1 or 2] and isOpen(map.at, i + dx, j, dx < 0 and 2 or 1) end
        for half = 1, 2 do
            if halves[half] and not isOpen(map.at, i, j + dy, half) then return false end
        end
        return true
    end
    if not isEdge(x, y) then return end
    local alongX, alongY = dx == 0 and 1 or 0, dy == 0 and 1 or 0
    local i, j, cells, isMine = x, y, {}, {}
    while isEdge(i - alongX, j - alongY) do i, j = i - alongX, j - alongY end
    while isEdge(i, j) do
        cells[#cells + 1] = { i, j, map.at(i, j) }
        isMine[key(i, j)] = true
        i, j = i + alongX, j + alongY
    end
    local first, last, own = cells[1], cells[#cells], dx < 0 and "l" or dx > 0 and "r" or dy < 0 and "t" or "b"
    local found = {
        brush = WALLS_NAME, family = own, edge = true, sides = "", moves = dx == 0 and "y" or "x",
        x1 = first[1], y1 = first[2], x2 = last[1], y2 = last[2],
    }
    function found.has(a, b, side) return side == own and isMine[key(a, b)] == true end

    -- Ladders that lean on a side go along with it. Those next to a top or standing on it get longer or shorter.
    local ladders, level, standing = dx ~= 0 and findLadders(map, cells, function(a, b) return isMine[key(a, b)] end) or {}, {}, {}
    local function addRun(list, a, b)
        local from, to = runOf(map, map.at, a, b)
        list[#list + 1] = { x = a, from = from, to = to, letter = ALONE[map.at(a, b)] }
    end
    for _, one in ipairs(dy < 0 and { { first[1] - 1, "r" }, { last[1] + 1, "l" } } or {}) do
        local a, letter = one[1], one[2]
        if map.isIn(a, y) and ALONE[map.at(a, y)] == letter and ALONE[map.at(a, y - 1)] ~= letter then addRun(level, a, y) end
    end
    for _, cell in ipairs(dy < 0 and cells or {}) do
        local kind = map.at(cell[1], y - 1)
        if cell[3] == WALL and ALONE[kind] and map.isIn(cell[1], y - 1) then addRun(standing, cell[1], y - 1) end
    end

    function found.place(left, top)
        local far = dx * (left - found.x1) + dy * (top - found.y1)
        for _, one in ipairs(ladders) do removeLadder(map, one.x, one.from, one.to) end
        -- Everything in front of it has to be free, and something has to be left behind it.
        for _, cell in ipairs(cells) do
            for n = far < 0 and far or 1, far do
                local a, b = cell[1] + n * dx, cell[2] + n * dy
                local kind = map.at(a, b)
                if not map.isIn(a, b) or far < 0 and not HALVES[kind] then return end
                if far > 0 and not isFree(map, a, b) and not (dx == 0 and ALONE[kind] and not HALVES[kind]) then return end
            end
        end
        for _, cell in ipairs(cells) do
            for n = far < 0 and far + 1 or 1, far < 0 and 0 or far do
                local a, b = cell[1] + n * dx, cell[2] + n * dy
                if far > 0 and cell[3] ~= WALL then
                    map.paint(a, b, cell[3])
                elseif far > 0 then
                    putWall(map, a, b)
                elseif cell[3] ~= WALL and dy < 0 and not ALONE[map.was(cell[1], cell[2] - 1)] then
                    map.paint(a, b, NOTHING) -- the ladder ends at the top here
                else
                    removeWall(map, a, b)
                end
            end
        end
        local row = found.y1 + dy * far
        for _, one in ipairs(level) do
            if far < 0 then
                if row > one.to then return end
                removeLadder(map, one.x, one.from, row - 1)
            elseif not drawLadder(map, one.letter, one.x, row, one.from) then
                return
            end
        end
        for _, one in ipairs(standing) do
            if far < 0 and not drawLadder(map, one.letter, one.x, one.to, row - 1) or one.from >= row then return end
        end
        for _, one in ipairs(ladders) do
            if not moveLadder(map, one, one.x + dx * far, one.from, one.to) then return end
        end
        local middle = cells[floor((#cells + 1) / 2)]
        return middle[1] + dx * far, middle[2] + dy * far
    end
    return found
end

-- What is in a place, one thing after another: what stands in front, all of a wall, a thin part of it, its edges.
local function find(map, x, y, level)
    if not map.isIn(x, y) then return end
    local list = {}
    local function add(found) if found then list[#list + 1] = found end end
    add(findLadder(map, x, y) or findBlock(map, x, y))
    if HALVES[map.at(x, y)] then
        local island = findIsland(map, x, y)
        add(island)
        if not island or island.sides == "" then
            add(findThin(map, x, y, false))
            add(findThin(map, x, y, true))
            for _, way in ipairs({ { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } }) do add(findEdge(map, x, y, way[1], way[2])) end
        end
    end
    if #list == 0 then return end
    level = (level or 0) % #list
    list[level + 1].level = level
    return list[level + 1]
end

---- Brushes ----

-- Does the setting of the brushes allow to paint there? Ladders don't ask, they belong next to walls.
local function isAllowed(map, x, y)
    local where, before = wmGetPaintOn and wmGetPaintOn() or 0, map.began(x, y)
    return map.isIn(x, y) and not (where == ON_EMPTY and before ~= NOTHING or where == ON_TILES and before == NOTHING)
end

-- The right button takes away only what the chosen brush paints.
local function paintWall(map, x1, y1, x2, y2)
    local waiting = beginUse(map).waiting
    for y = y1, y2 do
        for x = x1, x2 do
            if isAllowed(map, x, y) then
                if ALONE[map.at(x, y)] then waiting[key(x, y)] = true end
                putWall(map, x, y)
            end
        end
    end
    -- A ladder goes on through a wall only where there's a wall on its other side as well, and the mouse may come there later.
    for k in pairs(waiting) do putWall(map, split(k)) end
end

local function paintBlock(kind)
    return function(map, x1, y1, x2, y2)
        for y = y1, y2 do
            for x = x1, x2 do
                local isBlock = map.at(x, y) == LEFT or map.at(x, y) == RIGHT
                if (isBlock or isFree(map, x, y)) and isAllowed(map, x, y) then map.paint(x, y, kind) end
            end
        end
    end
end

-- Takes away everything of some kinds in an area.
local function clear(kinds, take)
    return function(map, x1, y1, x2, y2)
        for y = y1, y2 do
            for x = x1, x2 do
                if kinds[map.at(x, y)] then take(map, x, y) end
            end
        end
    end
end
local clearLadder = clear(ALONE, function(map, x, y) map.paint(x, y, HALVES[map.at(x, y)] and WALL or NOTHING) end)
local clearBlock = clear({ [LEFT] = true, [RIGHT] = true }, function(map, x, y) map.paint(x, y, NOTHING) end)

-- Ladders and small blocks go first. A wall goes when there are none of them under the eraser, or when a whole area is erased.
local function erase(map, x1, y1, x2, y2, isArea)
    local isInFront = false
    for y = y1, y2 do
        for x = x1, x2 do
            local kind = map.began(x, y)
            isInFront = isInFront or not isArea and map.isIn(x, y) and kind ~= NOTHING and kind ~= WALL
        end
    end
    if isInFront then
        clearLadder(map, x1, y1, x2, y2)
        clearBlock(map, x1, y1, x2, y2)
        return
    end
    for y = y1, y2 do
        for x = x1, x2 do
            if map.isIn(x, y) and map.get(x, y) ~= wmEMPTY then
                map.set(x, y, TILES[NOTHING])
                map.cleared[key(x, y)] = true
            end
        end
    end
end

local function brush(name, name_PL, picture, options)
    local entry = { name = name, name_PL = name_PL, icon = picture[1], picture = picture, layer = "SET10" }
    local setting
    if options.sizes then
        function entry.settings() setting = wmAddSetting(wmSlider, wmGetLangCode() == "PL" and "Rozmiar" or "Size", 1, SIZES) end
    end
    function entry.placed(plane, x, y, x2, y2, removing)
        local isArea = x2 ~= nil
        x, y, x2, y2 = floor(x), floor(y), floor(x2 or x), floor(y2 or y)
        if not isArea and setting then
            local size = floor(wmGetSettingValue(setting))
            x, y = x - floor((size - 1) / 2), y - floor((size - 1) / 2)
            x2, y2 = x + size - 1, y + size - 1
        end
        local map = openRooms(plane)
        local paint = removing and options.remove or options.paint
        paint(map, x, y, x2, y2, isArea)
        close(map)
    end
    return entry
end

-- In an area a ladder goes along the longest wall, from the top of the area to its bottom.
local function paintLadders(map, x1, y1, x2, y2, isArea)
    if not isArea then return paintLadder(map, x1, y1) end
    local place = findLean(map, x1, y1, x2, y2, function(x, y)
        local count = 0
        for j = y1, y2 do
            for _, letter in ipairs({ "r", "l" }) do
                if map.isIn(x + SIDE[letter], j) and leans(map, map.at, letter, x, j) then count = count + 1 end
            end
        end
        return -count
    end)
    if place then drawLadder(map, place.letter, place.x, max(0, y1), min(map.height - 1, y2)) end
end

local eraser = brush("Eraser", "Gumka", { 10 }, { sizes = true, paint = erase, remove = erase })
local selected = selecting({ open = openRooms, close = close, attach = attach }, find)
eraser.eraser, eraser.pick, eraser.reshape = true, selected.pick, selected.reshape

return {
    brush("Wall", "Ściana", { width = 3, 19, 16, 20, 15, 10, 17, 22, 18, 21 }, {
        sizes = true, paint = paintWall, remove = clear(HALVES, removeWall),
    }),
    brush("Ladder", "Drabina", { width = 2, 32, 15, 32, 15, 32, 15 }, { paint = paintLadders, remove = clearLadder }),
    brush("Small block on the left", "Mały klocek z lewej", { width = 1, 53 }, { paint = paintBlock(LEFT), remove = clearBlock }),
    brush("Small block on the right", "Mały klocek z prawej", { width = 1, 54 }, { paint = paintBlock(RIGHT), remove = clearBlock }),
    eraser,
}
