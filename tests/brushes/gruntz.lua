-- Uses all brushes of Gruntz at random places, and moves, stretches and removes what they have made. After each step everything on
-- the map has to be finished: edges of water, pits and hills fit together, ramps have both ends, giant rocks are whole, and tiles
-- that need an object have one. maps/ has pieces of original maps, a row of tiles in a line.
--
--     lua tests/brushes/gruntz.lua res/copy [area] [seed] [steps] [file with another map]
local root = assert(arg[1], "path of res/copy expected")
local ONLY, SEED, STEPS, MAP = tonumber(arg[2]), tonumber(arg[3]) or 1, tonumber(arg[4]) or 120, arg[5]

wmEMPTY, wmFILLED, wmOUTOFBOUND, wmCheckbox, wmDropDown, wmSlider = -2, -1, -3, 1, 3, 4
wmobjPosX, wmobjPosY, wmobjPoints, wmobjDamage, wmobjHealth, wmobjMinX = 1, 2, 6, 8, 10, 11
local PARAMETERS = { [wmobjPosX] = "x", [wmobjPosY] = "y", [wmobjPoints] = "points", [wmobjDamage] = "damage",
    [wmobjHealth] = "health", [wmobjMinX] = "minX" }
local EVERYWHERE, ON_EMPTY, ON_TILES = 0, 1, 2 -- where a brush paints
local GROUND = 1
local WIDTH, HEIGHT = 30, 24
local floor, min, max, abs = math.floor, math.min, math.max, math.abs
local map, before, objects, loaded, where, option, size, checked, options

-- The same numbers in every version of Lua.
local state = 1
local function random(from, to)
    state = (state * 16807) % 2147483647
    return from + floor(state / 7) % (to - from + 1)
end

function wmGetTile(_, x, y) return map[y] and map[y][x] or wmOUTOFBOUND end
function wmGetTileBefore(_, x, y) return before[y] and before[y][x] or wmOUTOFBOUND end
function wmGetPaintOn() return where end
function wmPlaceTile(_, x, y, tile)
    assert(map[y] and map[y][x], "a tile outside the map")
    assert(tile == wmEMPTY or tile >= 1 and tile <= 329 and tile % 1 == 0, "not a tile: " .. tostring(tile))
    map[y][x] = tile
end
function wmGetLangCode() return "EN" end
function wmAddSetting(kind) return kind end
function wmAddDropDownOption() options = options + 1 end
function wmGetSettingValue(kind) return kind == wmSlider and size or kind == wmCheckbox and (checked and 1 or 0) or option end
function wmGetObjectsInArea(x1, y1, x2, y2)
    local result, count = {}, 0 -- like in the editor: numbered from 0, nothing when there are none
    for _, object in ipairs(objects) do
        if object.x >= x1 and object.x <= x2 and object.y >= y1 and object.y <= y2 then
            result[count] = object
            count = count + 1
        end
    end
    if count > 0 then return result end
end
function wmGetObjectLogic(object) return object.logic end
function wmGetObjectParam(object, parameter) return object[PARAMETERS[parameter]] or 0 end
function wmMoveObject(object, x, y) object.x, object.y = x, y end
function wmDeleteObject(object)
    for i, one in ipairs(objects) do
        if one == object then return table.remove(objects, i) end
    end
    error("no such object")
end
function wmCreateObject(logic, imageSet, x, y, z, i, values)
    local object = {}
    -- an object to copy or { [parameter] = value }
    for name, value in pairs(values or {}) do object[values.logic and name or assert(PARAMETERS[name])] = value end
    object.logic, object.imageSet, object.x, object.y = logic, imageSet, x, y
    objects[#objects + 1] = object
end

function include(name)
    if loaded[name] == nil then
        local path = root .. "/games/gruntz/brushes/" .. name .. ".lua"
        local file = io.open(path)
        if file then file:close() else path = root .. "/brush/lib/" .. name .. ".lua" end
        loaded[name] = dofile(path)
    end
    return loaded[name]
end

local function copy(from)
    local result = {}
    for y, row in pairs(from or map) do
        result[y] = {}
        for x, tile in pairs(row) do result[y][x] = tile end
    end
    return result
end
local function clear(tile)
    map, objects = {}, {}
    for y = 0, HEIGHT - 1 do
        map[y] = {}
        for x = 0, WIDTH - 1 do map[y][x] = tile or GROUND end
    end
    before = copy()
end
local function text(x1, y1, x2, y2)
    local rows = {}
    for y = y1 or 0, y2 or HEIGHT - 1 do rows[#rows + 1] = table.concat(map[y], " ", x1 or 0, x2 or WIDTH - 1) end
    return table.concat(rows, "\n")
end
-- Places that are different now: a list of { x, y, old, new }.
local function changes(old)
    local list = {}
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            if map[y][x] ~= old[y][x] then list[#list + 1] = { x, y, old[y][x], map[y][x] } end
        end
    end
    return list
end

local area, names, eraser, meaning
local function load(number)
    area, loaded, names, meaning, eraser = number, {}, {}, {}, nil
    for _, brush in ipairs(include("level" .. number)) do
        assert(brush.name_PL and brush.icon and brush.layer == "ACTION" and not names[brush.name], brush.name)
        names[brush.name], options = brush, 0
        if brush.settings then brush.settings() end
        brush.options = options
        if brush.eraser then eraser = brush end
    end
    assert(eraser and eraser.pick and eraser.reshape, "no eraser")
    for surface, patterns in pairs(dofile(root .. "/games/gruntz/brushes/corners.lua")[area < 5 and "round" or "straight"]) do
        for pattern, tiles in pairs(patterns) do
            for _, tile in ipairs(tiles) do
                if area ~= 6 or surface ~= "dirt" then meaning[tile] = meaning[tile] or { surface, pattern } end
            end
        end
    end
    for first, pattern in pairs({ [270] = "0011", [273] = "1100", [276] = "0101", [277] = "1010" }) do
        for i = 0, 2 do meaning[first + i * (first < 276 and 1 or 2)] = { "hill", pattern } end
    end
    for tile, pattern in pairs({ [282] = "1100", [283] = "1010", [284] = "0101", [285] = "0011" }) do
        meaning[tile] = { "shore", pattern }
    end
    for surface, tiles in pairs({ water = { 157, 158, 165, 166, 257, 258, 261, 263, 264 },
        pit = { 114, 115, 117, 259, 260, 262, 265, 266 } }) do
        for _, tile in ipairs(tiles) do meaning[tile] = meaning[tile] or { surface, "1111" } end
    end
    -- Some areas have pits without tiles.
    if include("area" .. area .. "tiles").count[wmEMPTY] then meaning[wmEMPTY] = { "pit", "1111" } end
end

-- One use, or an area. The editor passes floats.
local function use(name, x, y, x2, y2, removing)
    before = copy()
    names[name].placed(nil, x + 0.0, y + 0.0, x2 and x2 + 0.0, y2 and y2 + 0.0, removing or false)
end
-- With the button held, from place to place.
local function drag(name, x1, y1, x2, y2, removing)
    before = copy()
    local step = names[name].step or { 1, 1 }
    local steps = max(abs(x2 - x1) / step[1], abs(y2 - y1) / step[2])
    for i = 0, steps do
        local x, y = x1 + floor((x2 - x1) * i / max(1, steps) + 0.5), y1 + floor((y2 - y1) * i / max(1, steps) + 0.5)
        names[name].placed(nil, x + 0.0, y + 0.0, nil, nil, removing or false)
    end
end
local function rectangle(name, x1, y1, x2, y2)
    for y = y1, y2 do
        for x = x1, x2 do use(name, x, y) end
    end
end

local NEEDS = { [201] = "TileTrigger", [202] = "TileTrigger", [203] = "TileTrigger", [204] = "TileTrigger", [258] = "TileTrigger",
    [260] = "TileTrigger", [263] = "TileTrigger", [264] = "TileTrigger", [265] = "TileTrigger", [266] = "TileTrigger",
    [290] = "GiantRock" }

-- What isn't finished, as { [place] = text }.
local function findFaults()
    local faults = {}
    local function corner(x, y, i, surface)
        local tile = map[y][x]
        local found = meaning[tile]
        if found and found[1] == "shore" then
            -- The end of a bridge is a shore of water or of a pit.
            if surface ~= "water" and surface ~= "pit" or found[2]:sub(i, i) == "1" then return end
            return false
        end
        if found and (surface ~= "hill" or found[1] == "hill") then return found[1] == surface and found[2]:sub(i, i) == "1" end
        if tile >= 1 and tile <= 8 and surface ~= "hill" then return false end
    end
    local function isSlope(x, y) return meaning[map[y][x]] and meaning[map[y][x]][1] == "hill" end
    local function add(x, y, fault) faults[y * 65536 + x] = ("%d at %d, %d: %s"):format(map[y][x], x, y, fault) end
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            local tile = map[y][x]
            for _, next in ipairs({ { 1, 0, 2, 1, 4, 3 }, { 0, 1, 3, 1, 4, 2 } }) do
                local i, j = x + next[1], y + next[2]
                if i < WIDTH and j < HEIGHT then
                    for _, surface in ipairs({ "dirt", "water", "pit", "hill" }) do
                        local a, b = corner(x, y, next[3], surface), corner(i, j, next[4], surface)
                        local c, d = corner(x, y, next[5], surface), corner(i, j, next[6], surface)
                        if a ~= nil and b ~= nil and a ~= b or c ~= nil and d ~= nil and c ~= d then add(x, y, surface .. " breaks") end
                        if surface == "hill" and isSlope(x, y) ~= isSlope(i, j) and (a ~= c or b ~= d) then
                            add(x, y, "a slope has an open end")
                        end
                    end
                end
            end
            if tile >= 286 and tile <= 294 then
                local part = tile - 286
                for i = 0, 8 do
                    if wmGetTile(nil, x - part % 3 + i % 3, y - floor(part / 3) + floor(i / 3)) ~= 286 + i then add(x, y, "not a whole rock") end
                end
            elseif tile >= 270 and tile <= 281 then
                local first = tile <= 272 and 270 or tile <= 275 and 273 or tile % 2 == 0 and 276 or 277
                local step = tile <= 275 and 1 or 2
                local part = (tile - first) / step
                local dx, dy = step == 1 and 1 or 0, step == 1 and 0 or 1
                local previous, next = wmGetTile(nil, x - dx, y - dy), wmGetTile(nil, x + dx, y + dy)
                if part > 0 and previous ~= first and previous ~= first + step or part < 2 and next ~= first + step and next ~= first + 2 * step
                    or part == 1 and previous == first and next == first or part == 0 and next == first + 2 * step then
                    add(x, y, "a ramp without an end")
                end
            end
            -- Whatever needs an object has one, and nothing else.
            local count = { TileTrigger = 0, GiantRock = 0 }
            for _, object in pairs(wmGetObjectsInArea(x * 32, y * 32, x * 32 + 31, y * 32 + 31) or {}) do
                count[object.logic] = (count[object.logic] or 0) + 1
            end
            for logic, n in pairs(count) do
                if n ~= (NEEDS[tile] == logic and 1 or 0) then add(x, y, n .. " objects " .. logic) end
            end
        end
    end
    return faults
end
local function assertWhole(label)
    local _, fault = next(findFaults())
    assert(not fault, label .. ": " .. tostring(fault))
end

---- What each brush does ----

local function checkBrushes(label)
    where, option, size, checked = EVERYWHERE, 0, 1, false
    -- In corners of the map, on every background, twice in the same place.
    for name, brush in pairs(names) do
        for _, background in ipairs({ 1, 9, 157, wmEMPTY }) do
            for choice = 0, max(0, brush.options - 1) do
                local first
                option = choice
                for _ = 1, 2 do
                    clear(background)
                    use(name, 0, 0)
                    use(name, 1, 0)
                    use(name, WIDTH - 1, HEIGHT - 1)
                    use(name, 8, 8, 10, 9)
                    assert(not first or first == text(), label .. name .. ": a different result the second time")
                    first = text()
                end
            end
        end
    end
    option = 0

    -- A lake on a hill doesn't change the hill, and a ramp and a bridge fit in.
    clear()
    rectangle("Hill", 4, 4, 18, 14)
    local slope = text(3, 3, 19, 5)
    rectangle("Water", 8, 8, 13, 11)
    assert(slope == text(3, 3, 19, 5), label .. "water changed the hill")
    local whole = copy()
    use("Ramp up a hill", 10, 15)
    assert(text(9, 15, 11, 15) == "273 274 275", label .. "no ramp")
    drag("Ramp up a hill", 10, 15, 13, 15)
    assert(text(9, 15, 13, 15) == "273 274 274 274 275", label .. "a ramp doesn't grow: " .. text(9, 15, 13, 15))
    use("Ramp up a hill", 2, 8) -- beside the slope
    assert(map[7][3] == 276 and map[8][3] == 278 and map[9][3] == 280, label .. "no ramp on the left")
    assertWhole(label .. "ramps")
    use("Eraser", 11, 15)
    use("Ramp up a hill", 3, 8, nil, nil, true)
    for _, change in ipairs(changes(whole)) do assert(change[4] < 257, label .. "a part of a ramp is left") end
    -- A bridge has stones where it reaches a shore, and the shore is as before when the bridge goes.
    drag("Bridge", 10, 8, 10, 11)
    assert(map[7][10] == 285 and map[8][10] == 257 and map[12][10] == 282, label .. "no ends of a bridge")
    use("Bridge", 9, 9)
    assert(map[9][7] ~= 284, label .. "an end beside a bridge")
    assertWhole(label .. "bridges")
    use("Eraser", 9, 9)
    drag("Eraser", 10, 8, 10, 11)
    for _, change in ipairs(changes(whole)) do assert(change[4] < 257, label .. "a part of a bridge is left") end
    checked = true
    use("Moving bridge", 9, 8, 9, 11)
    assert(map[9][9] == 264 and #objects == 4 and objects[1].damage == 2000, label .. "a moving bridge doesn't move")
    objects[1].damage, objects[2].damage, objects[3].damage, objects[4].damage = 700, 700, 700, 700
    checked = false
    -- It can be selected, moved with its objects and made longer or wider.
    local x1, y1, x2, y2, sides = eraser.pick(nil, 9, 10)
    assert(x1 == 9 and y1 == 8 and x2 == 9 and y2 == 11 and sides == "lrtb", label .. "no bridge to select")
    assert(eraser.reshape(nil, 9, 10, 11, 8, 11, 11) and map[7][9] ~= 285 and map[7][11] == 285, label .. "a bridge wasn't moved")
    assert(eraser.reshape(nil, 11, 10, 11, 8, 12, 11) and #objects == 8 and objects[8].damage == 700, label .. "a bridge wasn't widened")
    assert(not eraser.reshape(nil, 11, 10, 20, 8, 21, 11), label .. "a bridge on the ground")
    assertWhole(label .. "selecting")
    use("Eraser", 11, 9, 12, 10)
    assert(#objects <= 4, label .. "objects of a bridge are left")
    clear()

    -- A giant rock comes and goes as a whole, with its object.
    drag("Giant rock", 5, 5, 11, 5)
    assert(text(4, 4, 12, 4) == "286 287 288 286 287 288 286 287 288" and #objects == 3, label .. "no giant rocks")
    for _, name in ipairs({ "Water", "Hill", "Rock", "Eraser" }) do
        use(name, 6, 4)
        assertWhole(label .. name .. " on a giant rock")
        clear()
        drag("Giant rock", 5, 5, 11, 5)
    end
    assert(eraser.reshape(nil, 5, 5, 4, 14, 6, 16) and map[15][5] == 290 and map[5][5] <= 8, label .. "a giant rock wasn't moved")
    use("Rock", 20, 20)
    assert(not eraser.reshape(nil, 5, 15, 19, 19, 21, 21) and map[15][5] == 290, label .. "a giant rock on another one")
    assertWhole(label .. "giant rocks")
    use("Eraser", 0, 0, WIDTH - 1, HEIGHT - 1)
    for _, change in ipairs(changes(before)) do assert(change[4] <= 8, label .. "something is left") end
    assert(#objects == 0, label .. "objects are left")

    -- Ponds, pits and pieces of the second ground can be moved with what is on them.
    for _, name in ipairs({ "Water", "Pit", area ~= 6 and "Second ground" or nil }) do
        clear()
        rectangle(name, 5, 5, 9, 8)
        use(name == "Second ground" and "Rock" or "Bridge", 7, 6)
        local shape = text(4, 4, 10, 9)
        x1, y1, x2, y2 = eraser.pick(nil, 5, 5)
        assert(x1 == 4 and y1 == 4 and x2 == 10 and y2 == 9 or x1 == 5 and y1 == 5, label .. name .. ": nothing to select")
        assert(eraser.reshape(nil, 5, 5, x1 + 12, y1 + 9, x2 + 12, y2 + 9), label .. name .. ": it can't be moved")
        assert(text(16, 13, 22, 18) == shape, label .. name .. ": it changed when it was moved")
        assertWhole(label .. name .. " that was moved")
        rectangle(name, 0, 5, 2, 8)
        assert(not eraser.pick(nil, 1, 6), label .. name .. ": it goes on behind the edge of the map")
    end

    -- Rectangles can be stretched: ramps go along with their side, and bridges reach it. Something in the way stops them.
    clear()
    rectangle("Hill", 6, 6, 14, 12)
    use("Ramp up a hill", 5, 9)
    use("Ramp up a hill", 10, 5)
    rectangle("Water", 9, 9, 11, 10)
    drag("Bridge", 10, 9, 10, 10)
    use("Rock", 2, 9)
    x1, y1, x2, y2, sides = eraser.pick(nil, 5, 6)
    assert(x1 == 5 and y1 == 5 and x2 == 15 and y2 == 13 and sides == "lrtb", label .. "no hill to select")
    assert(eraser.reshape(nil, 5, 6, 2, 5, 15, 13) == 3 and map[9][3] == 278 and map[9][5] <= 8, label .. "a hill wasn't stretched to a rock")
    assert(eraser.reshape(nil, 3, 6, 3, 4, 18, 13) and map[4][10] == 271 and map[9][10] == 257, label .. "a hill lost something")
    assert(eraser.pick(nil, 9, 8) == 8 and eraser.reshape(nil, 9, 8, 8, 6, 12, 11), label .. "a pond wasn't stretched")
    assert(map[6][10] == 285 and map[7][10] == 257 and map[8][10] == 257 and map[11][10] == 282, label .. "a bridge doesn't reach the shore")
    assertWhole(label .. "stretching")
    local pond = text(8, 6, 12, 11)
    assert(eraser.reshape(nil, 3, 6, 5, 8, 20, 17) and text(10, 10, 14, 15) == pond, label .. "a hill moved without its pond")
    assert(map[4][10] <= 8 and map[8][12] == 271 and map[13][5] == 278, label .. "a hill moved without its ramps")
    assertWhole(label .. "a hill that was moved")
    eraser.reshape(nil, 5, 10)
    assert(map[8][12] <= 8 and map[13][5] <= 8 and text(10, 10, 14, 15) == pond, label .. "a hill took more with it")

    -- The eraser takes what is on top first.
    clear()
    rectangle("Second ground", 5, 5, 12, 10)
    use("Rock", 8, 8)
    local rock = map[8][8]
    size = 3
    use("Eraser", 8, 8)
    size = 1
    assert(rock > 8 and map[8][8] >= 9 and map[8][8] <= 16 and map[7][8] >= 9 and map[7][8] <= 16, label .. "the eraser took too much")
    use("Eraser", 8, 8)
    assert(area == 6 or map[8][8] <= 8, label .. "the eraser left the ground")

    -- Only on plain ground, only on something else. All of it can be taken away with the right button.
    for _, name in ipairs({ "Water", "Pit", "Hill", "Second ground" }) do
        for _, paint in ipairs({ drag, use }) do
            clear()
            paint(name, 6, 8, 13, 12)
            local all = text()
            clear()
            where = ON_EMPTY
            paint(name, 6, 8, 13, 12)
            assert(all == text(), label .. name .. ": only on plain ground isn't the same there")
            clear()
            where = ON_TILES
            paint(name, 6, 8, 13, 12)
            assert(#changes(before) == 0, label .. name .. ": painted over plain ground")
            where = EVERYWHERE
            paint(name, 6, 8, 13, 12)
            use(name, 2, 2, 20, 18, true)
            for y = 0, HEIGHT - 1 do
                for x = 0, WIDTH - 1 do assert(map[y][x] >= 1 and map[y][x] <= 8, label .. name .. ": removing left " .. map[y][x]) end
            end
        end
    end
    local own = {
        Water = function(tile) return tile >= 133 and tile <= 189 end,
        ["Second ground"] = function(tile) return tile >= 9 and tile <= 36 end,
    }
    clear()
    drag("Water", 3, 3, 7, 7)
    rectangle("Second ground", 12, 3, 17, 7)
    use("Giant rock", 5, 14)
    drag("Rock", 10, 12, 11, 12)
    drag("Arrow", 13, 12, 14, 12)
    local old, oldObjects = copy(), objects
    where = ON_EMPTY
    for name in pairs(names) do
        for _, paint in ipairs({ drag, use }) do
            if not names[name].eraser and not name:find("ridge$") then
                map, objects = copy(old), { oldObjects[1] }
                paint(name, 1, 1, 21, 18)
                for _, change in ipairs(changes(old)) do
                    assert(change[3] <= 8 or own[name] and own[name](change[3]),
                        ("%s%s: %d at %d, %d was painted over with %d"):format(label, name, change[3], change[1], change[2], change[4]))
                end
            end
        end
    end
    where = EVERYWHERE
    for name, count in pairs({ Rock = 2, ["Giant rock"] = 9, Arrow = 2 }) do
        map, objects = copy(old), { oldObjects[1] }
        use(name, 0, 0, WIDTH - 1, HEIGHT - 1, true)
        assert(#changes(old) == count, label .. name .. ": removed " .. #changes(old) .. " tiles")
    end
end

---- Anything in any order ----

local counts = {} -- [what] = { how many times, how many of them changed something, how far from the mouse }

-- One step at random. Faults that were there before don't count, for pieces of original maps.
local function step(label, isOriginal)
    local faults = isOriginal and findFaults() or {}
    local kinds = { "Ground", "Water", "Pit", "Hill", "Second ground", "Water", "Hill", "Bridge", "Moving bridge", "Crumbling bridge",
        "Ramp up a hill", "Giant rock", "Rock", "Arrow", "Eraser", "Eraser", "select", "select", "select", "select" }
    local name, x, y = kinds[random(1, #kinds)], random(0, WIDTH - 1), random(0, HEIGHT - 1)
    size, option, checked = random(1, 10) == 1 and 10 or random(1, 5), random(0, 8), random(1, 5) == 1
    where = random(1, 10) == 1 and random(1, 2) or EVERYWHERE
    local how, removing = random(1, 4), random(1, 6) == 1
    if name:find("ridge$") or name:find("^Ramp") or name == "select" or removing then
        -- Where it can be, if there's such a place: first what, then which one.
        local lists, found = {}, {}
        for j = 0, HEIGHT - 1 do
            for i = 0, WIDTH - 1 do
                local tile = map[j][i]
                local kind = meaning[tile] and meaning[tile][1]
                local what = tile >= 286 and tile <= 294 and "Giant rock" or tile >= 270 and tile <= 281 and "Ramp up a hill"
                    or tile >= 257 and tile <= 266 and "bridge" or (kind == "water" or kind == "pit" or tile < 1) and "bed"
                    or tile > 76 and tile < 85 and "Rock" or tile > 200 and tile < 210 and "Arrow" or tile >= 9 and tile <= 36 and "dirt"
                what = what or kind == "hill" and "hill"
                local isFit = name == "select" or name:find("^Ramp") and (what == "hill" or what == name)
                    or name:find("ridge$") and what == (removing and "bridge" or "bed") or what == name
                if what and isFit then
                    if not lists[what] then
                        lists[what] = {}
                        found[#found + 1] = what
                    end
                    table.insert(lists[what], { i, j })
                end
            end
        end
        if found[1] then
            local list = lists[found[random(1, #found)]]
            local place = list[random(1, #list)]
            x, y = place[1], place[2]
        end
    end
    label = ("%s%s at %d, %d, size %d%s, where %d"):format(label, name, x, y, size, checked and ", checked" or "", where)
    local old = copy()
    local reachX1, reachY1, reachX2, reachY2 -- where changes are expected
    if name == "select" then
        local x1, y1, x2, y2, sides, _, own = eraser.pick(nil, x, y)
        if not x1 then return end
        assert(x1 and x >= x1 - 1 and x <= x2 + 1 and y >= y1 - 1 and y <= y2 + 1, label .. ": something else was selected")
        local dx, dy = random(-6, 6), random(-6, 6)
        label = ("%s, %s %d, %d - %d, %d by %d, %d, way %d"):format(label, own, x1, y1, x2, y2, dx, dy, how)
        name = (how == 1 and "remove " or how == 2 and sides ~= "" and "stretch " or "move ") .. own
        reachX1, reachY1, reachX2, reachY2 = x1, y1, x2, y2
        if how == 1 then
            eraser.reshape(nil, x, y)
        else
            local left, top, right, bottom = x1 + dx, y1 + dy, x2 + dx, y2 + dy
            if how == 2 and sides ~= "" then
                left, top, right, bottom = x1, y1, x2, y2
                if sides:find("r") and (dx % 2 == 0 or not sides:find("b")) then
                    if dx % 4 < 2 then right = max(left, right + dx) else left = min(right, left + dx) end
                else
                    if dx % 4 < 2 then bottom = max(top, bottom + dy) else top = min(bottom, top + dy) end
                end
            end
            local newX1, newY1, newX2, newY2, _, _, newName = eraser.reshape(nil, x, y, left, top, right, bottom)
            assert(newX1 or #changes(old) == 0, label .. ": something changed without a result")
            assert(not newX1 or newName == own, label .. ": it became something else")
            for _, change in ipairs(changes(old)) do
                local i, j = change[1], change[2]
                assert(i >= x1 - 1 and i <= x2 + 1 and j >= y1 - 1 and j <= y2 + 1
                    or i >= newX1 - 1 and i <= newX2 + 1 and j >= newY1 - 1 and j <= newY2 + 1, label .. ": something else changed")
            end
            reachX1 = newX1 and min(x1, newX1) or x1
            reachY1 = newX1 and min(y1, newY1) or y1
            reachX2 = newX1 and max(x2, newX2) or x2
            reachY2 = newX1 and max(y2, newY2) or y2
        end
    else
        label = label .. (how == 4 and ", area" or how == 3 and ", dragged" or "") .. (removing and ", removing" or "")
        local x2, y2 = min(WIDTH - 1, x + random(0, 7)), min(HEIGHT - 1, y + random(0, 5))
        local shift = how == 4 and 0 or floor((size - 1) / 2)
        reachX1, reachY1, reachX2, reachY2 = x - shift, y - shift, x + size - 1 - shift, y + size - 1 - shift
        if how >= 3 then reachX2, reachY2 = max(x2, reachX2), max(y2, reachY2) end
        if how == 4 then use(name, x, y, x2, y2, removing)
        elseif how == 3 then drag(name, x, y, x2, y2, removing)
        else use(name, x, y, nil, nil, removing) end
        if removing then name = "right button " .. name end
    end
    local all, far = changes(old), 0
    for _, change in ipairs(all) do
        far = max(far, reachX1 - change[1], change[1] - reachX2, reachY1 - change[2], change[2] - reachY2)
    end
    local count = counts[name] or { 0, 0 }
    counts[name] = count
    count[1] = count[1] + 1
    if all[1] then
        count[2] = count[2] + 1
        far = far + 3
        count[far] = (count[far] or 0) + 1
    end
    for place, fault in pairs(findFaults()) do
        assert(faults[place], label .. ": " .. fault)
    end
    return old
end

-- Variants of edges have to fit together: shapes painted at random have few visible seams.
local function checkSeams(label)
    local tiles = include("area" .. area .. "tiles")
    local seams, total = { {}, {} }, 0
    for i, from in ipairs({ tiles.seamsRight, tiles.seamsBelow }) do
        for tile, list in pairs(from) do
            for n = 1, #list, 2 do seams[i][tile .. " " .. list[n]] = list[n + 1] end
        end
    end
    local shapes = { "Water", "Pit", "Hill", area ~= 6 and "Second ground" or nil }
    where, checked = EVERYWHERE, false
    for shape = 1, 20 do
        clear()
        for _ = 1, 40 do
            local name = random(1, 5) == 1 and "Ground" or shapes[shape % #shapes + 1]
            size = random(1, 3)
            use(name, random(3, WIDTH - 4), random(3, HEIGHT - 4))
        end
        for y = 0, HEIGHT - 2 do
            for x = 0, WIDTH - 2 do
                total = total + (seams[1][map[y][x] .. " " .. map[y][x + 1]] or 0) + (seams[2][map[y][x] .. " " .. map[y + 1][x]] or 0)
            end
        end
    end
    -- area 6 has only one variant of some shores
    assert(total / 20 < (area == 6 and 80 or 30), label .. "edges don't fit together, " .. total / 20)
    if os.getenv("VERBOSE") then print(label .. "seams " .. total / 20) end
end

local directory = arg[0]:match("^(.*)[/\\]") or "."
local function readMap(path)
    map, objects, HEIGHT = {}, {}, 0
    for line in io.lines(path) do
        local row, x = {}, 0
        for tile in line:gmatch("%S+") do
            row[x], x = tonumber(tile), x + 1
        end
        map[HEIGHT], WIDTH, HEIGHT = row, x, HEIGHT + 1
    end
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            if NEEDS[map[y][x]] then wmCreateObject(NEEDS[map[y][x]], "", x * 32 + 16, y * 32 + 16) end
        end
    end
end

for number = ONLY or 1, ONLY or 8 do
    load(number)
    local label = ("area %d: "):format(number)
    WIDTH, HEIGHT = 30, 24
    checkBrushes(label)
    state = SEED * 7919 + number
    checkSeams(label)
    for i = 1, MAP and 0 or STEPS do
        if i % 40 == 1 then clear() end
        step(("area %d, seed %d, step %d: "):format(number, SEED, i))
    end
    local path = MAP or directory .. "/maps/gruntz" .. number .. ".txt"
    local file = io.open(path)
    if file then
        file:close()
        for i = 1, floor(STEPS / 2) do
            if i % 10 == 1 then readMap(path) end
            step(("a map of area %d, seed %d, step %d: "):format(number, SEED, i), true)
        end
    end
end

if os.getenv("VERBOSE") then
    local lines = {}
    for name, count in pairs(counts) do
        local text = ("%-32s %5d, changed %5d, how far:"):format(name, count[1], count[2])
        for far = 3, 30 do
            if count[far] then text = ("%s %d:%d"):format(text, far - 3, count[far]) end
        end
        lines[#lines + 1] = text
    end
    table.sort(lines)
    print(table.concat(lines, "\n"))
end
print("brushes of Gruntz: ok, " .. _VERSION)
