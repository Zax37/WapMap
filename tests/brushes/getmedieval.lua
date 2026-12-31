-- Uses all brushes of Get Medieval at random places, and moves, stretches and removes doors and tables. After each step everything on
-- the map has to be finished: walls and floor follow from what is around them, doors hang in walls, tables have both ends.
--
--     lua tests/brushes/getmedieval.lua res/copy [seed] [steps]
local root = assert(arg[1], "path of res/copy expected")
local SEED, STEPS = tonumber(arg[2]) or 1, tonumber(arg[3]) or 400

wmEMPTY, wmFILLED, wmOUTOFBOUND, wmDropDown, wmSlider = -2, -1, -3, 3, 5
local WIDTH, HEIGHT = 40, 32
local EVERYWHERE, ON_EMPTY, ON_TILES = 0, 1, 2 -- where a brush paints
local LONGEST = 28 -- the longest door
local floor, min, max, abs = math.floor, math.min, math.max, math.abs
local map, before, loaded, size, where

-- The same numbers in every version of Lua.
local state
local function random(from, to)
    state = (state * 16807) % 2147483647
    return from + floor(state / 7) % (to - from + 1)
end

function wmGetTile(_, x, y) return map[y] and map[y][x] or wmOUTOFBOUND end
function wmGetTileBefore(_, x, y) return before[y] and before[y][x] or wmOUTOFBOUND end
function wmGetPaintOn() return where end
function wmPlaceTile(_, x, y, tile)
    assert(map[y] and map[y][x], "a tile outside the map")
    assert(tile == wmEMPTY or tile >= 1 and tile <= 134 and tile % 1 == 0, "not a tile: " .. tostring(tile))
    map[y][x] = tile
end
function wmGetLangCode() return "EN" end
function wmAddSetting() return "size" end
function wmGetSettingValue() return size end

function include(name)
    if loaded[name] == nil then
        local path = root .. "/games/getmedieval/brushes/" .. name .. ".lua"
        local file = io.open(path)
        if file then file:close() else path = root .. "/brush/lib/" .. name .. ".lua" end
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
local solid -- a map with nothing but walls
local function clear(tile)
    map = {}
    for y = 0, HEIGHT - 1 do
        map[y] = {}
        for x = 0, WIDTH - 1 do map[y][x] = solid and tile == 43 and solid[y][x] or wmEMPTY end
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

local known = dofile(root .. "/games/getmedieval/brushes/dungeontiles.lua") -- a copy of its own
local function kindAt(x, y)
    local tile = map[y] and map[y][x] or wmEMPTY
    return tile < 1 and "E" or tile <= 70 and "W" or tile <= 73 and "H" or tile <= 76 and "V" or tile <= 128 and "F"
        or tile <= 131 and "T" or "U"
end
local STANDS = { F = true, T = true, U = true }

-- What isn't finished on the map, as text, or nothing.
local function findFault()
    local function side(x, y, door)
        local kind = kindAt(x, y)
        return kind == door and kind or (STANDS[kind] or kind == "E") and "F" or "W"
    end
    local function near(x, y)
        local kind = kindAt(x, y)
        return STANDS[kind] and "F" or kind == "E" and "W" or kind
    end
    -- i goes along a door or a table.
    local function check(kind, x, y)
        local isAcross = kind == "V" or kind == "U"
        local function at(i, j) if isAcross then return kindAt(j, i) end return kindAt(i, j) end
        local i, j = x, y
        if isAcross then i, j = y, x end
        if at(i - 1, j) == kind then return end
        local last = i
        while at(last + 1, j) == kind do last = last + 1 end
        if kind == "T" or kind == "U" then
            if last == i then return "a table with one end" end
            for k = i, last do
                local tile = isAcross and map[k][j] or map[j][k]
                if tile ~= (isAcross and 132 or 129) + (k == i and 0 or k == last and 2 or 1) then return "a table with a wrong end" end
                for p = -1, 1, 2 do
                    local other = at(k, j + p)
                    if other == kind then return "two tables without a gap" end
                    if other == "H" or other == "V" then return "a table in front of a door" end
                end
            end
            return
        end
        if last - i >= LONGEST + 20 then return "a very long door" end
        for k = i, last do
            if at(k, j - 1) ~= "F" or at(k, j + 1) ~= "F" then return "a door without floor on both sides" end
        end
        for _, one in ipairs({ { i - 1, -1 }, { last + 1, 1 } }) do
            local k, way = one[1], one[2]
            if at(k, j) ~= "W" or at(k + way, j) ~= "W" or not STANDS[at(k, j - 1)] or not STANDS[at(k, j + 1)] then
                return "a door that doesn't hang on a thin wall"
            end
        end
    end
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            local kind, tile, fault = kindAt(x, y), map[y][x], nil
            if kind == "W" then
                local top, bottom = side(x, y - 1, "V"), side(x, y + 1, "V")
                local left, right = side(x - 1, y, "H"), side(x + 1, y, "H")
                local function corner(i, j, a, b) return a == "W" and b == "W" and side(i, j) or "." end
                local key = corner(x - 1, y - 1, top, left) .. top .. corner(x + 1, y - 1, top, right) .. left .. right
                    .. corner(x - 1, y + 1, bottom, left) .. bottom .. corner(x + 1, y + 1, bottom, right)
                if known.walls[key] ~= tile then fault = "the wall should be " .. tostring(known.walls[key]) .. " for " .. key end
            elseif kind == "F" then
                local key = ("%s%s%s%d%d"):format(near(x - 1, y), near(x - 1, y + 1), near(x, y + 1), x % 2, y % 2)
                if known.floors[key] ~= tile then fault = "the floor should be " .. tostring(known.floors[key]) .. " for " .. key end
            elseif kind ~= "E" then
                fault = check(kind, x, y)
            end
            if kind ~= "W" and kind ~= "E" then
                for j = y - 1, y + 1 do
                    for i = x - 1, x + 1 do
                        if kindAt(i, j) == "E" then fault = "no wall around" end
                    end
                end
            end
            if fault then return ("%d at %d, %d: %s"):format(tile, x, y, fault) end
        end
    end
end

local function text(x1, y1, x2, y2)
    local rows = {}
    for y = y1 or 0, y2 or HEIGHT - 1 do rows[#rows + 1] = table.concat(map[y], " ", x1 or 0, x2 or WIDTH - 1) end
    return table.concat(rows, "\n")
end

loaded = {}
local brushes, names, eraser = include("level1"), {}, nil
for _, brush in ipairs(brushes) do
    assert(brush.name_PL and brush.icon and brush.layer == "ACTION" and not names[brush.name], brush.name)
    names[brush.name] = brush
    if brush.settings then brush.settings() end
    if brush.eraser then eraser = brush end
end
assert(eraser and eraser.pick and eraser.reshape, "no eraser")

-- One use, or an area. The editor passes floats.
local function use(name, x, y, x2, y2, removing)
    before = copy()
    names[name].placed(nil, x + 0.0, y + 0.0, x2 and x2 + 0.0, y2 and y2 + 0.0, removing or false)
end
-- With the button held, from place to place.
local function drag(name, x1, y1, x2, y2, removing)
    before = copy()
    local steps = max(abs(x2 - x1), abs(y2 - y1))
    for i = 0, steps do
        local x, y = x1 + floor((x2 - x1) * i / max(1, steps) + 0.5), y1 + floor((y2 - y1) * i / max(1, steps) + 0.5)
        names[name].placed(nil, x + 0.0, y + 0.0, nil, nil, removing or false)
    end
end

---- What each brush does ----

size, where, state = 1, EVERYWHERE, SEED * 7919
clear(wmEMPTY)
use("Wall", 0, 0, WIDTH - 1, HEIGHT - 1)
solid = copy()
assert(map[5][5] == 43 and not findFault(), findFault())
for _, background in ipairs({ 43, wmEMPTY }) do
    -- A door goes from one side of a passage to the other and has a piece of a wall at both ends. In a narrow one its sides open.
    for width = 1, LONGEST + 2 do
        clear(background)
        use("Floor", 4, 1, 3 + width, HEIGHT - 2)
        local room = copy()
        use("Door", 4 + floor((width - 1) / 2), 9)
        local isNarrow = width < 3
        local first, last = isNarrow and 4 or 5, isNarrow and 3 + width or 2 + width
        if true then
            for x = first, last do assert(map[9][x] == 71, ("no door in a passage %d wide"):format(width)) end
            assert(map[9][first - 1] == 63 and map[9][last + 1] == 64, "a door without ends")
        end
        assert(not findFault(), findFault())
        -- It goes with all that was made for it.
        for _, button in ipairs({ "Door", "Eraser" }) do
            local old = copy()
            use(button, first, 9, nil, nil, button == "Door")
            assert(isSame(map, room), "something is left of a door")
            map = old
        end
    end
    -- In a thin wall it has one tile, and grows when it's dragged.
    clear(background)
    use("Floor", 3, 3, 12, 8)
    use("Floor", 3, 10, 12, 15)
    local wall = copy()
    use("Door", 7, 9)
    assert(text(5, 9, 9, 9) == "6 63 71 64 6", "no door in a wall: " .. text(5, 9, 9, 9))
    map = copy()
    drag("Door", 7, 9, 10, 9)
    assert(text(5, 9, 12, 9) == "6 63 71 71 71 71 64 6", "a door doesn't grow: " .. text(5, 9, 12, 9))
    use("Door", 3, 9) -- too near to the side
    assert(map[9][4] == 71 or map[9][5] == 71, "no door near the mouse")
    use("Eraser", 3, 9, 12, 9)
    assert(isSame(map, wall), "a wall isn't whole without its doors")
    -- Floor makes a gap of it, a wall makes it shorter.
    drag("Door", 5, 9, 9, 9)
    use("Wall", 7, 9)
    assert(text(4, 9, 10, 9) == "63 71 64 63 71 71 64", "a wall doesn't divide a door: " .. text(4, 9, 10, 9))
    assert(not findFault(), findFault())
    map = wall
    map = copy()
    drag("Door", 5, 9, 9, 9)
    use("Floor", 7, 9)
    for x = 5, 9 do assert(kindAt(x, 9) == "F", "a part of a door is left") end
    assert(not findFault(), findFault())

    -- A table has at least two tiles.
    clear(background)
    use("Floor", 3, 3, 14, 12)
    use("Horizontal table", 5, 5)
    assert(text(5, 5, 6, 5) == "129 131", "no table")
    drag("Horizontal table", 5, 5, 9, 5)
    assert(text(5, 5, 9, 5) == "129 130 130 130 131", "a table doesn't grow")
    use("Vertical table", 14, 12)
    assert(map[11][14] == 132 and map[12][14] == 134, "no table in a corner")
    use("Eraser", 6, 5)
    assert(text(5, 5, 9, 5):find("129 130 131$") and kindAt(5, 5) == "F", "a table with one end is left")
    use("Vertical table", 3, 3, 14, 12)
    assert(not findFault(), findFault())
    size = 10
    use("Eraser", 8, 8)
    size = 1
    assert(kindAt(8, 8) == "F" or kindAt(9, 8) == "F", "the eraser took the floor together with tables")

    -- Everything can be erased.
    use("Floor", 16, 3, 22, 12)
    use("Door", 15, 7)
    use("Eraser", 0, 0, WIDTH - 1, HEIGHT - 1)
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do assert(kindAt(x, y) == (background == 43 and "W" or "E"), "the eraser left something") end
    end
    -- Erasing a room tile by tile leaves nothing behind either.
    use("Floor", 5, 5, 9, 8)
    size = 3
    for y = 5, 9, 2 do drag("Eraser", 4, y, 10, y) end
    size = 1
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do assert(kindAt(x, y) == (background == 43 and "W" or "E"), "walls without a room are left") end
    end
end

-- Only on empty, only on tiles.
clear(wmEMPTY)
use("Floor", 3, 3, 9, 8)
use("Horizontal table", 5, 5)
use("Floor", 11, 3, 16, 8)
use("Door", 10, 5)
local old = copy()
for _, name in ipairs({ "Floor", "Wall" }) do
    map = old
    map, where = copy(), ON_EMPTY
    use(name, 2, 2, 18, 12)
    for y = 3, 7 do
        for x = 4, 15 do assert(map[y][x] == old[y][x], name .. ": a finished room changed") end
    end
    assert(map[11][15] ~= wmEMPTY, name .. ": nothing painted")
    clear(wmEMPTY)
    where = ON_TILES
    use(name, 2, 2, 18, 12)
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do assert(map[y][x] == wmEMPTY, name .. ": painted where it's empty") end
    end
    where = EVERYWHERE
end

---- Anything in any order ----

local function countThings()
    local count = {}
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            local kind = kindAt(x, y)
            count[kind] = (count[kind] or 0) + 1
        end
    end
    return count
end

local used = { moved = 0, picked = 0, doors = 0, tables = 0 }
for run = 1, 4 do
    state = SEED * 7919 + run
    clear(run % 2 == 0 and wmEMPTY or 43)
    for step = 1, floor(STEPS / 4) do
        local label = ("seed %d, run %d, step %d: "):format(SEED, run, step)
        if step % 60 == 0 then clear(run % 2 == 0 and wmEMPTY or 43) end
        local n = random(1, 20)
        local name = step % 60 < 8 and "Floor" or n <= 5 and "Floor" or n <= 7 and "Wall" or n <= 11 and "Door"
            or n <= 13 and "Horizontal table" or n <= 15 and "Vertical table" or n == 16 and "Eraser" or nil
        local x, y = random(0, WIDTH - 1), random(0, HEIGHT - 1)
        size, where = random(1, 5), random(1, 8) == 1 and random(1, 2) or EVERYWHERE
        if name then
            local x2, y2 = min(WIDTH - 1, x + random(0, 9)), min(HEIGHT - 1, y + random(0, 7))
            local removing, how = random(1, 8) == 1, random(1, 3)
            label = ("%s%s from %d, %d to %d, %d, %d, %s%s"):format(label, name, x, y, x2, y2, size,
                how == 1 and "once" or how == 2 and "dragged" or "area", removing and ", removing" or "")
            local ok, message = pcall(function()
                if how == 1 then use(name, x, y, nil, nil, removing)
                elseif how == 2 then drag(name, x, y, x2, y2, removing)
                else use(name, x, y, x2, y2, removing) end
            end)
            assert(ok, label .. ": " .. tostring(message))
        else
            -- Doors and tables: pick one, then move, stretch or remove it.
            local list = {}
            for j = 0, HEIGHT - 1 do
                for i = 0, WIDTH - 1 do
                    local kind = kindAt(i, j)
                    if kind == "H" or kind == "V" or kind == "T" or kind == "U" then list[#list + 1] = { i, j } end
                end
            end
            if #list > 0 then
                local place = list[random(1, #list)]
                x, y = place[1], place[2]
                local x1, y1, x2, y2, sides, moves, own = eraser.pick(nil, x, y)
                assert(x1 and x >= x1 and x <= x2 and y >= y1 and y <= y2, label .. "nothing picked")
                assert(moves == "xy", label .. "can't be moved")
                used.picked = used.picked + 1
                local kind, before_, counted = kindAt(x, y), copy(), countThings()
                if n == 20 then
                    eraser.reshape(nil, x, y)
                    assert(kindAt(x, y) ~= kind, label .. "not removed")
                else
                    local left, top, right, bottom = x1, y1, x2, y2
                    local dx, dy = random(-6, 6), random(-6, 6)
                    if sides ~= "" and random(1, 2) == 1 then
                        if sides == "lr" then
                            if random(1, 2) == 1 then left = min(right, left + dx) else right = max(left, right + dx) end
                        elseif random(1, 2) == 1 then top = min(bottom, top + dy) else bottom = max(top, bottom + dy) end
                    else
                        left, right, top, bottom = left + dx, right + dx, top + dy, bottom + dy
                    end
                    label = ("%s%s at %d, %d - %d, %d to %d, %d - %d, %d"):format(label, own, x1, y1, x2, y2, left, top, right, bottom)
                    local newX1, newY1, newX2, newY2, _, _, newName = eraser.reshape(nil, x, y, left, top, right, bottom)
                    if not newX1 then
                        assert(isSame(map, before_), label .. ": something changed without a result")
                    else
                        used.moved = used.moved + 1
                        assert(newName == own, label .. ": became " .. newName)
                        -- A door can turn to fit into another wall.
                        local new = kindAt(newX1, newY1)
                        assert(new == kind or own == "Door" and (new == "H" or new == "V"), label .. ": it isn't there")
                        for j = newY1, newY2 do
                            for i = newX1, newX2 do assert(kindAt(i, j) == new, label .. ": it isn't there") end
                        end
                        -- Nothing else of the kind comes or goes.
                        local now = countThings()
                        counted[kind] = counted[kind] - (x2 - x1 + y2 - y1 + 1)
                        counted[new] = (counted[new] or 0) + newX2 - newX1 + newY2 - newY1 + 1
                        for _, other in ipairs({ "H", "V", "T", "U" }) do
                            assert((now[other] or 0) == (counted[other] or 0), label .. ": something else changed")
                        end
                    end
                end
            end
        end
        local fault = findFault()
        assert(not fault, label .. ": " .. tostring(fault))
        local count = countThings()
        used.doors, used.tables = used.doors + (count.H or 0) + (count.V or 0), used.tables + (count.T or 0) + (count.U or 0)
        -- The same once more changes nothing, except for doors and tables, which go to the next place.
    end
end
assert(STEPS < 400 or used.moved > 10 and used.doors > 0 and used.tables > 0, "the test doesn't do much")
if os.getenv("VERBOSE") then
    print(("%d picked, %d moved, %d tiles of doors and %d of tables after a step"):format(used.picked, used.moved,
        floor(used.doors / STEPS), floor(used.tables / STEPS)))
end
print("brushes of Get Medieval: ok, " .. _VERSION)
