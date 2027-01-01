-- Uses all brushes of MicroMan at random places, and moves, stretches and removes what the select button finds. After each step
-- everything on the map has to be finished: walls have edges where they end and nowhere else, ladders lean on something and go through
-- walls from end to end.
--
--     lua tests/brushes/microman.lua res/copy [seed] [steps]
local root = assert(arg[1], "path of res/copy expected")
local SEED, STEPS = tonumber(arg[2]) or 1, tonumber(arg[3]) or 1200

wmEMPTY, wmFILLED, wmOUTOFBOUND, wmDropDown, wmSlider = -2, -1, -3, 3, 5
wmobjPosX, wmobjPosY, wmobjWidth, wmobjHeight, wmobjFaceDir = 1, 2, 21, 22, 24
local EVERYWHERE, ON_EMPTY, ON_TILES = 0, 1, 2 -- where a brush paints
local WIDTH, HEIGHT
local floor, min, max, abs = math.floor, math.min, math.max, math.abs
local map, before, loaded, size, where, stroke, objects = nil, nil, nil, 1, EVERYWHERE, 0, {}

-- The same numbers in every version of Lua.
local state
local function random(from, to)
    state = (state * 16807) % 2147483647
    return from + floor(state / 7) % (to - from + 1)
end

function wmGetTile(_, x, y) return map[y] and map[y][x] or wmOUTOFBOUND end
function wmGetTileBefore(_, x, y) return before[y] and before[y][x] or wmOUTOFBOUND end
function wmGetPaintOn() return where end
function wmGetStroke() return stroke end
function wmPlaceTile(_, x, y, tile)
    assert(map[y] and map[y][x], "a tile outside the map")
    assert(tile >= 1 and tile <= 54 and tile % 1 == 0, "not a tile: " .. tostring(tile))
    map[y][x] = tile
end
function wmGetLangCode() return "EN" end
function wmAddSetting() return "size" end
function wmGetSettingValue() return size end
function wmGetObjectsInArea(x1, y1, x2, y2)
    local result
    for _, object in ipairs(objects) do
        if object.x >= x1 and object.x <= x2 and object.y >= y1 and object.y <= y2 then
            result = result or {}
            result[#result + 1] = object
        end
    end
    return result
end
function wmGetObjectLogic(object) return object.logic end
function wmGetObjectParam(object, what)
    return what == wmobjPosX and object.x or what == wmobjPosY and object.y or what == wmobjWidth and object.width
        or what == wmobjHeight and object.height or object.faceDir or 0
end
function wmMoveObject(object, x, y) object.x, object.y = x, y end

function include(name)
    if loaded[name] == nil then
        local path = root .. "/brush/lib/" .. name .. ".lua"
        local file = io.open(path)
        if file then file:close() else path = root .. "/games/microman/brushes/" .. name .. ".lua" end
        loaded[name] = dofile(path)
    end
    return loaded[name]
end

local function copy()
    local result = {}
    for y, row in pairs(map) do
        result[y] = {}
        for x, tile in pairs(row) do result[y][x] = tile end
    end
    return result
end
local function clear(width, height)
    WIDTH, HEIGHT, map, objects = width, height, {}, {}
    for y = 0, height - 1 do
        map[y] = {}
        for x = 0, width - 1 do map[y][x] = 1 end
    end
    before = copy()
end
local function isSame(a, b)
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            if a[y][x] ~= b[y][x] then return false, x, y end
        end
    end
    return true
end

---- What the pictures of the tiles show ----

-- Both halves of a tile: # a wall, H a ladder, o a small block. Then the sides on which the wall has an edge, and the corners in which it
-- has a bit of one: 1 top left, 2 top right, 3 bottom left, 4 bottom right.
local SHAPES = {}
for line in ([[
    1 .. - -    2 .. - -    3 .. - -    4 .. - -
    5 ## - -    6 ## - -    7 ## - -    8 ## - -    9 ## - -    10 ## - -   11 ## - -   12 ## - -   13 ## - -   14 ## - -
    15 ## l -   16 ## t -   17 ## r -   18 ## b -   19 ## tl -  20 ## tr -  21 ## br -  22 ## bl -  23 ## tb -  24 ## lr -
    25 ## tlr - 26 ## tbr - 27 ## blr - 28 ## tbl - 29 ## tblr - 30 ## tblr -
    31 H. - -   32 .H - -   33 H# t -   34 H# - -   35 H# b -   36 H# tb -  37 #H t -   38 #H - -   39 #H b -   40 #H tb -
    43 ## - 4   44 ## - 3   45 ## - 12  46 ## - 24  47 ## - 34  48 ## - 13  49 ## - 1   50 ## - 2   51 ## t 3   52 ## t 4
    53 o. - -   54 .o - -
]]):gmatch("%d+ %S+ %S+ %S+") do
    local tile, halves, sides, corners = line:match("(%d+) (%S+) (%S+) (%S+)")
    SHAPES[tonumber(tile)] = { halves = halves, sides = sides:gsub("-", ""), corners = corners:gsub("-", "") }
end
local HAS_CORNERS = {} -- by sides and corners: there's a tile for them
for _, shape in pairs(SHAPES) do
    if shape.halves == "##" then HAS_CORNERS[shape.sides .. "/" .. shape.corners] = true end
end

-- One half of a tile, behind the edge of the map the nearest one on it.
local function halfAt(x, y, half)
    if x < 0 then x, half = 0, 1 elseif x >= WIDTH then x, half = WIDTH - 1, 2 end
    local tile = map[max(0, min(HEIGHT - 1, y))][x]
    return assert(SHAPES[tile], "a tile that no brush has: " .. tile).halves:sub(half, half)
end
local function isWall(x, y, half) return halfAt(x, y, half) == "#" end
local function ladderAt(x, y) return (SHAPES[map[y] and map[y][x]] or SHAPES[1]).halves:find("H", 1, true) end

-- What isn't finished in a place, as text, or nothing.
local function findFaultAt(x, y)
    local shape = SHAPES[map[y][x]]
    local own = { shape.halves:sub(1, 1) == "#", shape.halves:sub(2, 2) == "#" }
    if own[1] or own[2] then
        local sides, corners = "", ""
        for _, one in ipairs({ { "t", -1 }, { "b", 1 } }) do
            local open = {}
            for half = 1, 2 do
                if own[half] then open[#open + 1] = not isWall(x, y + one[2], half) end
            end
            if #open == 2 and open[1] ~= open[2] then return "only one half of a side is open" end
            if open[1] then sides = sides .. one[1] end
        end
        local isOpen = {
            sides:find("t") ~= nil, sides:find("b") ~= nil, own[1] and not isWall(x - 1, y, 2), own[2] and not isWall(x + 1, y, 1),
        }
        sides = sides .. (isOpen[3] and "l" or "") .. (isOpen[4] and "r" or "")
        for n, one in ipairs({ { 1, 3, -1, -1 }, { 1, 4, 1, -1 }, { 2, 3, -1, 1 }, { 2, 4, 1, 1 } }) do
            local isInside = own[1] and own[2] and not isOpen[one[1]] and not isOpen[one[2]]
            if isInside and not isWall(x + one[3], y + one[4], one[3] < 0 and 2 or 1) then corners = corners .. n end
        end
        if shape.sides ~= sides then return ("edges on '%s', not on '%s'"):format(shape.sides, sides) end
        for corner in shape.corners:gmatch(".") do
            if not corners:find(corner, 1, true) then return "an edge in the corner " .. corner end
        end
        if shape.corners ~= corners and HAS_CORNERS[sides .. "/" .. corners] then return "no edge in the corners " .. corners end
        if shape.corners == "" and corners ~= "" and (sides == "" or sides == "t" and corners:find("[34]")) then
            return "no edge in any of the corners " .. corners
        end
    end
    local side = ladderAt(x, y)
    if not side then return end
    if own[1] or own[2] then
        for _, way in ipairs({ -1, 1 }) do
            local row = y + way
            if row >= 0 and row < HEIGHT and isWall(x, row, 1) and isWall(x, row, 2) then return "a ladder that ends in a wall" end
        end
    end
    if ladderAt(x, y - 1) == side then return end
    local row, next = y, side == 1 and x - 1 or x + 1
    while ladderAt(x, row) == side do
        if next < 0 or next >= WIDTH or halfAt(next, row, 3 - side):find("[#o]") then return end
        row = row + 1
    end
    return "a ladder in the air"
end
local function findFault()
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            local fault = findFaultAt(x, y)
            if fault then return ("%d at %d, %d: %s"):format(map[y][x], x, y, fault) end
        end
    end
end

local function text(x1, y1, x2, y2)
    local rows = {}
    for y = y1, y2 do rows[#rows + 1] = table.concat(map[y], " ", x1, x2) end
    return table.concat(rows, "\n")
end
-- The same with a letter for each half: # a wall, H a ladder, o a small block.
local function shapes(x1, y1, x2, y2)
    local rows = {}
    for y = y1, y2 do
        local row = {}
        for x = x1, x2 do row[#row + 1] = SHAPES[map[y][x]].halves end
        rows[#rows + 1] = table.concat(row, " ")
    end
    return table.concat(rows, "\n")
end
local function expect(found, wanted, label) assert(found == wanted, ("%s:\n%s\nnot\n%s"):format(label, found, wanted)) end

loaded = {}
local brushes, names, eraser = include("set10"), {}, nil
for _, brush in ipairs(brushes) do
    assert(brush.name_PL and brush.icon and brush.layer == "SET10" and not names[brush.name], brush.name)
    names[brush.name] = brush
    if brush.settings then brush.settings() end
    if brush.eraser then eraser = brush end
end
assert(eraser and eraser.pick and eraser.reshape, "no eraser")

local function begin() before, stroke = copy(), stroke + 1 end
-- One use, or an area. The editor passes floats.
local function use(name, x, y, x2, y2, removing)
    begin()
    names[name].placed(nil, x + 0.0, y + 0.0, x2 and x2 + 0.0, y2 and y2 + 0.0, removing or false)
end
-- With the button held, from place to place.
local function drag(name, x1, y1, x2, y2, removing)
    begin()
    local steps = max(abs(x2 - x1), abs(y2 - y1))
    for i = 0, steps do
        local x, y = x1 + floor((x2 - x1) * i / max(1, steps) + 0.5), y1 + floor((y2 - y1) * i / max(1, steps) + 0.5)
        names[name].placed(nil, x + 0.0, y + 0.0, nil, nil, removing or false)
    end
end
-- Selects what is in a place and moves its sides by so many tiles. Returns what is there then.
local function pick(x, y, level) return { eraser.pick(nil, x, y, level or 0) } end
local function reshape(own, left, top, right, bottom)
    begin()
    return { eraser.reshape(nil, own[9], own[10], own[1] + left, own[2] + top, own[3] + right, own[4] + bottom, own[11]) }
end
local function check(label)
    local fault = findFault()
    assert(not fault, label .. ": " .. tostring(fault))
end

---- What each brush does ----

-- A room with walls all around.
local function makeRoom()
    clear(20, 16)
    size, where = 1, EVERYWHERE
    use("Wall", 0, 0, 19, 0)
    use("Wall", 0, 14, 19, 15)
    use("Wall", 0, 0, 0, 15)
    use("Wall", 19, 0, 19, 15)
end
makeRoom()
check("a room")
expect(text(17, 12, 19, 14), "1 1 15\n1 1 15\n16 16 49", "a corner of a room")
local room = copy()

-- Every shape of a wall has the same tiles, whether it's painted in one piece or tile by tile.
drag("Wall", 4, 5, 9, 5)
expect(text(4, 5, 9, 5), "28 23 23 23 23 26", "a platform")
drag("Wall", 14, 3, 14, 6)
expect(text(14, 3, 14, 6), "25\n24\n24\n27", "a pillar")
use("Wall", 16, 10)
assert(map[10][16] == 29 or map[10][16] == 30, "a single tile")
use("Wall", 4, 8, 9, 10)
check("walls")
use("Wall", 4, 5, 9, 5, true)
use("Wall", 14, 3, 14, 6, true)
use("Eraser", 16, 10)
size = 3
for x = 5, 8 do use("Eraser", x, 9) end
assert(isSame(map, room), "something is left of the walls")

-- A ladder leans on the nearest wall and stands on the floor. Dragged down it ends at the mouse, dragged up it gets higher.
size = 1
use("Ladder", 17, 6)
expect(shapes(18, 5, 18, 14), ".." .. ("\n.H"):rep(8) .. "\n##", "a ladder")
use("Eraser", 18, 9)
expect(shapes(18, 6, 18, 11), ".H\n.H\n.H\n..\n.H\n.H", "a ladder that was cut")
map = copy()
use("Ladder", 18, 6, nil, nil, true)
map = copy()
for y = 7, 13 do use("Ladder", 18, y, nil, nil, true) end
assert(isSame(map, room), "the right button doesn't take a ladder away")
drag("Ladder", 2, 4, 2, 7)
expect(shapes(1, 3, 1, 8), "..\nH.\nH.\nH.\nH.\n..", "a ladder that was dragged down")
drag("Ladder", 1, 12, 1, 9)
expect(shapes(1, 7, 1, 13), "H.\n..\nH.\nH.\nH.\nH.\nH.", "a ladder that was dragged up")
check("ladders")
use("Ladder", 10, 7)
assert(map[7][10] == 1 and map[13][10] == 1, "a ladder without a wall")

-- It goes through a floor when it comes out of it, in whatever order they are painted.
for _, isFirst in ipairs({ true, false }) do
    makeRoom()
    if isFirst then drag("Ladder", 18, 12, 18, 3) end
    drag("Wall", 18, 8, 9, 8)
    use("Wall", 9, 9, 18, 9)
    if not isFirst then drag("Ladder", 18, 12, 18, 3) end
    local free, inside = "\n.. .. .H", "\n## ## #H"
    expect(shapes(16, 2, 18, 10), ".. .. .." .. free:rep(5) .. inside:rep(2) .. free, "a ladder through a floor")
    expect(text(17, 8, 19, 9), "16 37 15\n18 39 15", "a ladder through a floor")
    check("a ladder through a floor")
    drag("Wall", 9, 7, 18, 7) -- one more row on top of it
    expect(shapes(16, 6, 18, 9), ".. .. .H\n## ## #H\n## ## #H\n## ## #H", "a thicker floor")
    use("Wall", 9, 2, 18, 6) -- the ladder can't come out any more
    expect(shapes(16, 2, 18, 10), ("## ## ##\n"):rep(8) .. ".. .. .H", "a closed ladder")
    check("a closed ladder")
end
makeRoom()
use("Wall", 9, 8, 18, 9)
local floorOnly = copy()
drag("Ladder", 18, 4, 18, 8)
expect(shapes(17, 3, 18, 9), ".. ..\n.. .H\n.. .H\n.. .H\n.. .H\n## ##\n## ##", "a ladder inside of a floor")

-- Without anything to lean on a ladder goes.
makeRoom()
use("Wall", 9, 6)
use("Ladder", 8, 6)
expect(shapes(8, 5, 9, 14), ".. ..\n.H ##" .. ("\n.H .."):rep(7) .. "\n## ##", "a ladder at a single tile")
use("Eraser", 9, 6)
assert(isSame(map, room), "a ladder in the air is left")

-- Small blocks.
use("Small block on the left", 5, 5)
use("Small block on the right", 7, 5)
expect(text(5, 5, 7, 5), "53 1 54", "small blocks")
use("Small block on the left", 0, 5)
assert(map[5][0] == room[5][0], "a small block in a wall")
use("Eraser", 3, 3, 9, 9)
assert(isSame(map, room), "small blocks are left")

-- The eraser takes what is in front first.
use("Wall", 9, 6, 11, 8)
use("Ladder", 8, 6)
local old = copy()
size = 5
use("Eraser", 9, 7)
expect(shapes(8, 6, 11, 8), (".. ## ## ##\n"):rep(3):sub(1, -2), "the eraser took a wall together with a ladder")
size = 1
map = old

-- Only on empty, only on tiles.
where = ON_EMPTY
use("Wall", 7, 5, 12, 9)
assert(shapes(8, 6, 8, 6) == ".H" and map[5][10] ~= 1, "a wall over a ladder")
makeRoom()
where = ON_EMPTY
use("Small block on the left", 5, 5)
use("Small block on the right", 5, 5)
assert(map[5][5] == 53, "a small block over another one")
where = ON_TILES
use("Small block on the right", 4, 5, 5, 5)
expect(text(4, 5, 5, 5), "1 54", "a small block only on tiles")
use("Wall", 2, 2, 9, 9)
expect(shapes(4, 5, 6, 5), ".. ## ..", "a wall only on tiles")
where = EVERYWHERE

---- What the select button does ----

local function expectPicked(own, name, x1, y1, x2, y2, label)
    assert(own[1], label .. ": nothing is selected")
    expect(("%s %d %d %d %d"):format(own[7], own[1], own[2], own[3], own[4]), ("%s %d %d %d %d"):format(name, x1, y1, x2, y2), label)
end
makeRoom()
assert(not pick(5, 5)[1], "nothing can be selected where nothing is")
drag("Wall", 4, 6, 8, 6)
use("Ladder", 3, 6)
objects = {
    { logic = "Walker", x = 4 * 32 + 20, y = 6 * 20 - 20, width = 27, height = 38 },
    { logic = "Energy", x = 7 * 32, y = 6 * 20 - 20, width = 17, height = 13 },
    { logic = "ExtendingShooter", x = 6 * 32, y = 6 * 20 + 10, width = 21, height = 32 },
    { logic = "Elevator", x = 6 * 32, y = 6 * 20 - 10, width = 42, height = 5 },
    { logic = "Energy", x = 12 * 32, y = 14 * 20 - 20, width = 17, height = 13 },
}
local function places()
    local result = {}
    for _, object in ipairs(objects) do result[#result + 1] = object.x .. "," .. object.y end
    return table.concat(result, " ")
end
local own = pick(6, 6)
expectPicked(own, "Platform", 4, 6, 8, 6, "a platform")
assert(own[5] == "lrtb" and own[6] == "xy" and not own[8], "a platform: sides and directions")
own = reshape(own, 3, -2, 3, -2)
expectPicked(own, "Platform", 7, 4, 11, 4, "a platform that was moved")
expect(shapes(5, 3, 7, 5), ".. .. ..\n.. .H ##\n.. .H ..", "its ladder")
expect(shapes(6, 13, 6, 14), ".H\n##", "its ladder doesn't stand on the floor")
expect(places(), "244,60 320,60 288,90 192,110 384,260", "objects of a platform")
check("a platform that was moved")
own = reshape(own, 0, 0, 7, 0)
expectPicked(own, "Platform", 7, 4, 18, 4, "a platform that reaches a wall")
assert(own[5] == "lr", "a platform at a wall: sides")
own = reshape(own, 2, 3, -1, 3)
expectPicked(own, "Platform", 9, 7, 17, 7, "a platform that was pulled off")
check("a platform that was pulled off")
own = reshape(own, 0, 0, 0, 2)
expectPicked(own, "Wall", 9, 7, 17, 9, "a thicker platform")
assert(not reshape(own, 9, 0, 9, 0)[1], "a wall that would be joined with another one")
begin()
eraser.reshape(nil, own[9], own[10], nil, nil, nil, nil, own[11])
assert(isSame(map, room), "something is left of a wall")

-- Edges, with the ladders that are there.
makeRoom()
use("Ladder", 1, 5)
use("Wall", 12, 9, 15, 13)
use("Ladder", 11, 9)
own = pick(5, 14)
expectPicked(own, "Wall", 1, 14, 11, 14, "the edge of a floor")
assert(own[8] and own[6] == "y" and own[5] == "", "the edge of a floor: sides and directions")
objects = {
    { logic = "Dog", x = 5 * 32, y = 14 * 20 - 17, width = 50, height = 32 },
    { logic = "Dog", x = 14 * 32, y = 9 * 20 - 17, width = 50, height = 32 },
}
own = reshape(own, 0, -2, 0, -2)
expectPicked(own, "Wall", 1, 12, 11, 12, "a floor that was raised")
expect(places(), "160,223 448,163", "objects on a floor")
expect(shapes(1, 10, 1, 13), "H.\nH.\n##\n##", "a ladder on a raised floor")
check("a raised floor")
own = reshape(own, 0, 3, 0, 3)
expectPicked(own, "Wall", 1, 15, 11, 15, "a floor that was lowered")
expect(shapes(1, 13, 1, 15), "H.\nH.\n##", "a ladder on a lowered floor")
assert(not reshape(own, 0, 1, 0, 1)[1], "a floor without anything below it")
own = pick(13, 9)
expectPicked(own, "Wall", 12, 9, 15, 9, "the top of a wall")
own = reshape(own, 0, -3, 0, -3)
expect(shapes(11, 5, 12, 7), ".. ..\n.H ##\n.H ##", "a ladder doesn't reach the top of a higher wall")
own = pick(12, 8)
expectPicked(own, "Wall", 12, 6, 12, 14, "the side of a wall")
own = reshape(own, -2, 0, -2, 0)
expect(shapes(8, 6, 12, 7), ".. .H ## ## ##\n.. .H ## ## ##", "a ladder on a side that was moved")
check("edges")
-- What is thin and at the edge of something else.
makeRoom()
use("Wall", 10, 5, 18, 7)
own = pick(1, 0)
assert(own[8] and own[2] == 0 and own[6] == "y", "a ceiling")
own = reshape(own, 0, 2, 0, 2)
expect(shapes(3, 1, 4, 3), "## ##\n## ##\n.. ..", "a ceiling that was lowered")
assert(not reshape(own, 0, 9, 0, 9)[1], "a ceiling that goes through a wall")
check("a ceiling")

---- All rooms shown as one map ----

-- Nothing is painted between them, and a wall that reaches the edge of a room goes on there.
clear(48, 16)
for y = 0, 15 do
    for x = 16, 31 do map[y][x] = wmEMPTY end
end
use("Wall", 12, 5, 35, 5)
expect(text(11, 5, 18, 5), "1 28 23 23 23 -2 -2 -2", "a platform at the edge of a room")
expect(text(30, 5, 36, 5), "-2 -2 23 23 23 26 1", "a platform in the next room")
use("Ladder", 14, 6)
drag("Eraser", 10, 5, 36, 5)
for y = 0, 15 do
    for x = 0, 47 do assert(map[y][x] == (x > 15 and x < 32 and wmEMPTY or 1), "all rooms as one map") end
end

---- Anything in any order ----

local used = { changed = 0, picked = 0, moved = 0, ladders = 0, through = 0 }
local NAMES = { "Wall", "Wall", "Wall", "Ladder", "Ladder", "Ladder", "Small block on the left", "Small block on the right", "Eraser" }
for run = 1, 6 do
    state = SEED * 7919 + run
    local width, height = run % 3 == 0 and 16 or 30, run % 3 == 0 and 16 or 24
    for step = 1, floor(STEPS / 6) do
        if step % 50 == 1 then clear(width, height) end
        local x, y = random(0, width - 1), random(0, height - 1)
        size, where = random(1, 3), random(1, 10) == 1 and random(1, 2) or EVERYWHERE
        local label, old = ("seed %d, run %d, step %d: "):format(SEED, run, step), copy()
        if step % 50 > 6 and random(1, 3) == 1 then
            local list = {}
            for j = 0, height - 1 do
                for i = 0, width - 1 do
                    if map[j][i] ~= 1 then list[#list + 1] = { i, j } end
                end
            end
            local place = #list > 0 and list[random(1, #list)] or { x, y }
            own = pick(place[1], place[2], random(0, 3))
            if own[1] then
                used.picked = used.picked + 1
                local sides, dx, dy = own[5], random(-5, 5), random(-5, 5)
                label = ("%s%s at %d, %d (%d, %d - %d, %d) by %d, %d"):format(
                    label, own[7], place[1], place[2], own[1], own[2], own[3], own[4], dx, dy)
                assert(place[1] >= own[1] and place[1] <= own[3] and place[2] >= own[2] and place[2] <= own[4], label .. ": the wrong one")
                local new
                local ok, message = pcall(function()
                    if random(1, 12) == 1 then
                        begin()
                        eraser.reshape(nil, own[9], own[10], nil, nil, nil, nil, own[11])
                    elseif sides == "" or random(1, 2) == 1 then
                        dx, dy = own[6]:find("x") and dx or 0, own[6]:find("y") and dy or 0
                        new = reshape(own, dx, dy, dx, dy)
                    else
                        local n = random(1, #sides)
                        local side = sides:sub(n, n)
                        new = reshape(own, side == "l" and min(dx, own[3] - own[1]) or 0, side == "t" and min(dy, own[4] - own[2]) or 0,
                            side == "r" and max(dx, own[1] - own[3]) or 0, side == "b" and max(dy, own[2] - own[4]) or 0)
                    end
                end)
                assert(ok, label .. ": " .. tostring(message))
                if new and new[1] then
                    if not isSame(map, old) then used.moved = used.moved + 1 end
                    local again = pick(new[9], new[10], new[11])
                    for n = 1, 11 do assert(again[n] == new[n], label .. ": it isn't there") end
                elseif new then
                    assert(isSame(map, old), label .. ": something changed without a result")
                end
            end
        else
            local name = step % 50 <= 6 and "Wall" or NAMES[random(1, #NAMES)]
            local x2, y2 = min(width - 1, x + random(0, 9)), min(height - 1, y + random(0, 6))
            local removing, how = random(1, 10) == 1, random(1, 3)
            label = ("%s%s from %d, %d to %d, %d, size %d, %s%s"):format(label, name, x, y, x2, y2, size,
                how == 1 and "once" or how == 2 and "dragged" or "area", removing and ", removing" or "")
            local ok, message = pcall(function()
                if how == 1 then use(name, x, y, nil, nil, removing)
                elseif how == 2 and random(1, 2) == 1 then drag(name, x2, y2, x, y, removing)
                elseif how == 2 then drag(name, x, y, x2, y2, removing)
                else use(name, x, y, x2, y2, removing) end
            end)
            assert(ok, label .. ": " .. tostring(message))
        end
        if not isSame(map, old) then used.changed = used.changed + 1 end
        check(label)
        for j = 0, height - 1 do
            for i = 0, width - 1 do
                if ladderAt(i, j) then used.ladders = used.ladders + 1 end
                if ladderAt(i, j) and map[j][i] > 32 then used.through = used.through + 1 end
            end
        end
    end
end
assert(STEPS < 1200 or used.moved > 20 and used.ladders > 0 and used.through > 0, "the test doesn't do much")
print(("brushes of MicroMan: ok, %d of %d uses changed something, %d of %d selected things were moved, %s")
    :format(used.changed, STEPS, used.moved, used.picked, _VERSION))
