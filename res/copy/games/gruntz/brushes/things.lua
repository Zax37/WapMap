-- Brushes of Gruntz: the ground from ground.lua, and what stands on it. All of it is finished after each use: bridges end on shores,
-- ramps have both ends, giant rocks are whole, and what the game needs an object for has one.
--
-- include("things") takes the same table as ground.lua.
local selecting = include("selecting")
local terrain = include("terrain") -- numbers of places
local key, split = terrain.key, terrain.split
local floor, min, max, abs = math.floor, math.min, math.max, math.abs

local SIZES = 10
local TILE = 32
local EVERYWHERE, ON_EMPTY, ON_TILES = 0, 1, 2 -- what wmGetPaintOn returns
local REACHES = { 3, 6 } -- how far from the painted tiles corners may change; more only when an edge would stay open
local FAR = 3 -- how far from the mouse a ramp can be, when it doesn't fit under it
local LONGEST = 40 -- ponds and pits that are bigger can't be selected
local WAYS = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }

-- Tiles of bridges over water and over a pit. A bridge that a switch lifts or that comes and goes by itself needs an object on
-- each tile, which also knows how many milliseconds it stays.
local BRIDGES = {
    { over = { water = 257, pit = 259 } },
    { over = { water = 258, pit = 260 }, time = 0 },
    { over = { water = 261, pit = 262 } },
    { over = { water = 263, pit = 265 }, time = 2000 },
    { over = { water = 264, pit = 266 }, time = 2000 },
}
local ARROWS = {
    { "Up", "W górę", 205 }, { "Down", "W dół", 206 }, { "Left", "W lewo", 207 }, { "Right", "W prawo", 208 },
    { "All ways", "W każdą stronę", 209 }, { "Switched, up", "Przełączana, w górę", 201 },
    { "Switched, down", "Przełączana, w dół", 202 }, { "Switched, left", "Przełączana, w lewo", 203 },
    { "Switched, right", "Przełączana, w prawo", 204 },
}
local GIANT = 286 -- the first of nine tiles

local NAMES = {
    giant = { name = "Giant rock", name_PL = "Wielka skała" },
    ramp = { name = "Ramp up a hill", name_PL = "Podjazd na wzgórze" },
    bridge = { name = "Bridge", name_PL = "Most" },
    rock = { name = "Rock", name_PL = "Skała" },
    hole = { name = "Hole", name_PL = "Dziura" },
    spikes = { name = "Spikes", name_PL = "Kolce" },
    arrow = { name = "Arrow", name_PL = "Strzałka" },
    water = { name = "Water", name_PL = "Woda" },
    pit = { name = "Pit", name_PL = "Przepaść" },
    dirt = { name = "Second ground", name_PL = "Drugie podłoże" },
    hill = { name = "Hill", name_PL = "Wzgórze" },
}

local bridgeOf, objectOf, thingOf = {}, {}, {}
for _, bridge in ipairs(BRIDGES) do
    for _, tile in pairs(bridge.over) do
        bridgeOf[tile] = bridge
        if bridge.time then objectOf[tile] = { "TileTrigger", "GAME_WAPWORLDONLY_TRIGGER", bridge.time } end
    end
end
for tile = 201, 204 do objectOf[tile] = { "TileTrigger", "GAME_WAPWORLDONLY_TRIGGER", 0 } end
objectOf[GIANT + 4] = { "GiantRock", "GAME_WAPWORLDONLY_ROCK", 0 }
-- Single tiles that lie on the ground: first those for ground, then those for the second one.
local THINGS = {
    rock = { { 77, 78, 79, 80 }, { 81, 82, 83, 84 } }, hole = { { 196 }, { 198 } }, spikes = { { 191 }, { 192 } },
}
for name, lists in pairs(THINGS) do
    for _, list in ipairs(lists) do
        for _, tile in ipairs(list) do thingOf[tile] = NAMES[name] end
    end
end
for _, arrow in ipairs(ARROWS) do thingOf[arrow[3]] = NAMES.arrow end

return function(area)
    local ground = include("ground")(area)
    local GROUND, DIRT, WATER, PIT = ground.GROUND, ground.DIRT, ground.WATER, ground.PIT
    local RAMPS, BRIDGE_ENDS, plain, rampOf, bridgeEnds = ground.RAMPS, ground.BRIDGE_ENDS, ground.plain, ground.rampOf, ground.bridgeEnds
    local insideTile, onSurface, OFFSETS = ground.insideTile, ground.onSurface, ground.OFFSETS

    ---- Finishing ----

    -- Calls visit(x, y) for changed places and those up to `far` tiles from them.
    local function around(map, far, visit)
        local seen, list = {}, {}
        for k in pairs(map.touched) do list[#list + 1] = k end
        table.sort(list)
        for _, k in ipairs(list) do
            local x, y = split(k)
            for j = max(0, y - far), min(map.height - 1, y + far) do
                for i = max(0, x - far), min(map.width - 1, x + far) do
                    if not seen[key(i, j)] then
                        seen[key(i, j)] = true
                        visit(i, j)
                    end
                end
            end
        end
    end
    local function isChanged(map, x, y) return map.touched[key(x, y)] and map.tile(x, y) ~= map.original(x, y) end
    local function putOne(map, x, y, tile) map.put({ { x, y, tile } }) end

    -- What is left of a giant rock goes.
    local function finishRocks(map)
        around(map, 2, function(x, y)
            local part = map.tile(x, y) - GIANT
            if part < 0 or part > 8 then return end
            for i = 0, 8 do
                if map.tile(x - part % 3 + i % 3, y - floor(part / 3) + floor(i / 3)) ~= GIANT + i then
                    return ground.clear(map, { { x, y } })
                end
            end
        end)
    end

    -- From where to where a ramp goes on along its slope.
    local function rampRun(map, ramp, x, y)
        local from, to = 0, 0
        while rampOf[map.tile(x + (from - 1) * ramp.x, y + (from - 1) * ramp.y)] == ramp do from = from - 1 end
        while rampOf[map.tile(x + (to + 1) * ramp.x, y + (to + 1) * ramp.y)] == ramp do to = to + 1 end
        return from, to
    end
    -- A ramp has at least three tiles: both ends and what is between them. What is shorter becomes a slope again.
    local function finishRamps(map)
        local list = {}
        around(map, 2, function(x, y)
            local ramp = rampOf[map.tile(x, y)]
            if not ramp then return end
            local from, to = rampRun(map, ramp, x, y)
            local isNew = false
            for i = from - 1, to + 1 do isNew = isNew or isChanged(map, x + i * ramp.x, y + i * ramp.y) end
            if not isNew then return end
            if to - from < 2 then
                list[#list + 1] = { x, y }
            else
                putOne(map, x, y, ramp.tiles[from == 0 and 1 or to == 0 and 3 or 2])
            end
        end)
        if list[1] then ground.clear(map, list) end
    end

    -- Where a bridge comes straight to a shore, it ends with stones there. When it goes, the shore is as it was.
    local function finishBridges(map)
        local clear = {}
        local function isBridge(x, y) return bridgeOf[map.tile(x, y)] ~= nil end
        local function count(x, y, dx, dy)
            local n = 0
            while isBridge(x + (n + 1) * dx, y + (n + 1) * dy) do n = n + 1 end
            return n
        end
        around(map, 2, function(x, y)
            local kind, pattern = map.meaning(x, y)
            if not BRIDGE_ENDS[pattern or ""] or kind ~= WATER and kind ~= PIT then return end
            local dx = pattern == "1010" and -1 or pattern == "0101" and 1 or 0
            local dy = pattern == "1100" and -1 or pattern == "0011" and 1 or 0
            local nextX, nextY = x + dx, y + dy
            if bridgeEnds[map.tile(x, y)] then
                if not isBridge(nextX, nextY) and bridgeOf[map.original(nextX, nextY)] then clear[#clear + 1] = { x, y } end
            elseif isBridge(nextX, nextY) and (isChanged(map, x, y) or isChanged(map, nextX, nextY)
                or isChanged(map, nextX + dx, nextY + dy)) then
                local length = count(nextX, nextY, dx, dy) + 1
                local width = count(nextX, nextY, dy, dx) + count(nextX, nextY, -dy, -dx) + 1
                -- One tile is only a bridge when there's a shore on its other side.
                local _, behind = map.meaning(nextX + dx, nextY + dy)
                local isAcross = behind and behind ~= "1111" and BRIDGE_ENDS[behind] and behind ~= pattern
                if length > 1 and length >= width or length == 1 and width == 1 and isAcross then
                    putOne(map, x, y, BRIDGE_ENDS[pattern])
                end
            end
        end)
        if clear[1] then ground.clear(map, clear) end
    end

    local function finish(map)
        map.moved = map.moved or {}
        finishRocks(map)
        finishRamps(map)
        finishBridges(map)
    end

    -- Objects that lie on tiles, only those with a logic when it's given: { object, x, y, column, line }.
    local function objectsIn(x1, y1, x2, y2, logic)
        local list = {}
        local objects = wmGetObjectsInArea and wmGetObjectsInArea(x1 * TILE, y1 * TILE, x2 * TILE + TILE - 1, y2 * TILE + TILE - 1)
        for _, object in pairs(objects or {}) do
            local x, y = wmGetObjectParam(object, wmobjPosX), wmGetObjectParam(object, wmobjPosY)
            local column, line = floor(x / TILE), floor(y / TILE)
            if column >= x1 and column <= x2 and line >= y1 and line <= y2 and (not logic or wmGetObjectLogic(object) == logic) then
                list[#list + 1] = { object, x, y, column, line }
            end
        end
        return list
    end
    local function objectsAt(x, y, logic) return objectsIn(x, y, x, y, logic) end
    -- An object for a new tile of a bridge does the same as the one next to it, for example with the same switch.
    local function findNeighbour(map, x, y, logic)
        for _, way in ipairs(WAYS) do
            local near = map.tile(x + way[1], y + way[2]) == map.tile(x, y) and objectsAt(x + way[1], y + way[2], logic)[1]
            if near then return near[1] end
        end
    end
    -- Some tiles only work with an object on them.
    local function updateObjects(map, places)
        if not wmGetObjectsInArea or not wmCreateObject then return end
        for _, place in ipairs(places) do
            local x, y, old, new = place[1], place[2], objectOf[place[3]], objectOf[place[4]]
            if old and not (new and new[1] == old[1]) then
                for _, one in ipairs(objectsAt(x, y, old[1])) do
                    if not map.moved[one[1]] then wmDeleteObject(one[1]) end
                end
            end
        end
        for _, place in ipairs(places) do
            local x, y, new = place[1], place[2], objectOf[place[4]]
            if new and not objectsAt(x, y, new[1])[1] then
                wmCreateObject(new[1], new[2], x * TILE + TILE / 2, y * TILE + TILE / 2, 0, -1,
                    findNeighbour(map, x, y, new[1]) or { [wmobjDamage] = new[3] })
            end
        end
    end
    -- Puts everything on the real map.
    local function place(map)
        local places = {}
        for k in pairs(map.touched) do
            local x, y = split(k)
            if isChanged(map, x, y) then places[#places + 1] = { x, y, map.original(x, y), map.tile(x, y) } end
        end
        table.sort(places, function(a, b) return key(a[1], a[2]) < key(b[1], b[2]) end)
        map.place()
        updateObjects(map, places)
    end
    -- Tries change(map, reach) with corners farther and farther away, until no edge stays open. Then `isRight` has to agree too.
    -- When that isn't possible, everything stays as it was.
    local function try(plane, change)
        local before = ground.open(plane)
        for _, reach in ipairs(REACHES) do
            for careful = 1, reach == REACHES[#REACHES] and 2 or 1 do
                local map = ground.open(plane)
                if change(map, reach, careful == 2) == false then return false end
                finish(map)
                if ground.isWhole(map, before) then
                    place(map)
                    return true
                end
            end
        end
        return false
    end

    ---- Where to paint ----

    -- "Only where empty" means plain ground here, because the original maps have hardly any empty tiles.
    local function isEmpty(tile) return tile == wmEMPTY or plain[GROUND][tile] or false end
    local function tileBefore(plane, x, y) return (wmGetTileBefore or wmGetTile)(plane, x, y) end

    -- Which tiles may change with the chosen setting. Everything else in the map stays exactly as it is.
    local function allowedTiles(plane)
        local where = wmGetPaintOn and wmGetPaintOn() or EVERYWHERE
        if where == EVERYWHERE then return end
        return function(x, y) return isEmpty(tileBefore(plane, x, y)) == (where == ON_EMPTY) end
    end

    -- The same for corners. Edges take a tile, so on the ground they stop before anything that isn't ground.
    local function allowedCorners(map, surface, level)
        local where = wmGetPaintOn and wmGetPaintOn() or EVERYWHERE
        if where == EVERYWHERE then return end
        return function(x, y)
            if where == ON_TILES then return map.surface(x, y) ~= GROUND end
            for _, offset in ipairs(OFFSETS) do
                local tileX, tileY = x - offset[1], y - offset[2]
                local tile = map.tile(tileX, tileY)
                if tile ~= wmOUTOFBOUND and not isEmpty(tile) then
                    local kind, pattern = map.meaning(tileX, tileY)
                    if not kind or rampOf[tile] or bridgeEnds[tile] then return false end
                    if kind == "hill" and level ~= 1 or kind ~= "hill" and (level == 1 or kind ~= surface) then
                        return false
                    end
                    if pattern == "1111" and not plain[kind][tile] then return false end
                end
            end
            return true
        end
    end

    ---- Brushes ----

    local result = {}
    -- `options` is a list to choose from, or "size", or "narrow" for a size that can also be 0, or "check" for something to switch
    -- on. The choice is a number.
    -- placed(plane, x, y, option, width, height) paints; with a width and height it fills an area from there. removed is the same
    -- for the right button.
    local function brush(names, icon, placed, removed, options, label, label_PL)
        local setting, narrow
        local entry = { name = names.name, name_PL = names.name_PL, icon = icon, layer = "ACTION" }
        if options then
            function entry.settings()
                local polish = wmGetLangCode() == "PL"
                if options == "check" then
                    setting = wmAddSetting(wmCheckbox, polish and label_PL or label)
                elseif type(options) == "string" then
                    setting = wmAddSetting(wmSlider, polish and "Rozmiar" or "Size", 1, SIZES)
                    -- The narrowest shape is a single corner: edges on both sides and nothing between them.
                    if options == "narrow" then narrow = wmAddSetting(wmCheckbox, polish and "Wąsko" or "Narrow") end
                else
                    setting = wmAddSetting(wmDropDown, polish and label_PL or label)
                    for _, option in ipairs(options) do wmAddDropDownOption(setting, polish and option[2] or option[1]) end
                end
            end
        end
        function entry.placed(plane, x, y, x2, y2, removing)
            local option = 1
            x, y, x2, y2 = floor(x), floor(y), x2 and floor(x2), y2 and floor(y2)
            if narrow and wmGetSettingValue(narrow) == 1 then
                option = 0
            elseif setting then
                option = floor(max(0, wmGetSettingValue(setting))) + (type(options) == "string" and options ~= "check" and 0 or 1)
            end
            if not x2 and wmGetTile(plane, x, y) == wmOUTOFBOUND then return end
            local width, height = x2 and x2 - x + 1, y2 and y2 - y + 1
            if not removing then
                placed(plane, x, y, option, width, height)
            elseif removed then
                removed(plane, x, y, option, width, height)
            end
        end
        result[#result + 1] = entry
        return entry
    end

    -- Changes single tiles: `choose(map, x, y, option)` returns the new one, or nothing when it stays.
    local function eachTile(choose)
        return function(plane, x, y, option, width, height)
            try(plane, function(map)
                for j = y, y + (height or 1) - 1 do
                    for i = x, x + (width or 1) - 1 do
                        local tile = map.tile(i, j) ~= wmOUTOFBOUND and choose(map, i, j, option)
                        if tile then putOne(map, i, j, tile) end
                    end
                end
            end)
        end
    end
    -- Takes things away: those for which isOwn(tile, map, x, y) is true.
    local function without(isOwn)
        return function(plane, x, y, _, width, height)
            try(plane, function(map)
                local list = {}
                for j = y, y + (height or 1) - 1 do
                    for i = x, x + (width or 1) - 1 do
                        if isOwn(map.tile(i, j), map, i, j) then list[#list + 1] = { i, j } end
                    end
                end
                ground.clear(map, list)
            end)
        end
    end

    -- Where the size puts an area around the cursor.
    local function areaOf(x, y, size, width, height)
        if width then return x, y, width, height end
        local shift = floor(max(0, size - 1) / 2)
        return x - shift, y - shift, size, size
    end

    -- Takes a surface or a hill away.
    local function level(map, left, top, width, height, surface, isHill, reach)
        map.put(ground.paint(map, left, top, width, height, GROUND, isHill and 0 or nil, {
            reach = reach,
            corner = function(x, y) return map.surface(x, y) == surface and (not isHill or map.heightAt(x, y) ~= 0) end,
            cell = function(x, y)
                local kind, pattern = map.meaning(x, y)
                return not isHill and kind == surface and pattern == "1111"
            end,
        }))
    end
    local function surfaceBrush(names, icon, surface, height)
        local isHill = height == 1
        brush(names, icon, function(plane, x, y, size, w, h)
            try(plane, function(map, reach, careful)
                local left, top, width, tall = areaOf(x, y, size, w, h)
                map.put(ground.paint(map, left, top, width, tall, surface, height, {
                    reach = reach, corner = allowedCorners(map, surface, height), cell = allowedTiles(plane),
                    careful = careful or wmGetPaintOn and wmGetPaintOn() == ON_EMPTY,
                }))
            end)
        end, (surface ~= GROUND or isHill) and function(plane, x, y, size, w, h)
            try(plane, function(map, reach)
                local left, top, width, tall = areaOf(x, y, size, w, h)
                level(map, left, top, width, tall, surface, isHill, reach)
            end)
        end, "narrow")
    end

    surfaceBrush({ name = "Ground", name_PL = "Podłoże" }, 1, GROUND, 0)
    if area.flatDirt then
        local function flat(names, isCheckered)
            local function each(choose)
                return function(plane, x, y, size, width, height)
                    local allowed = allowedTiles(plane)
                    local left, top, w, h = areaOf(x, y, size, width, height)
                    eachTile(function(map, i, j) return choose(onSurface(map, i, j), i, j, allowed) end)(plane, left, top, 1, w, h)
                end
            end
            brush(names, 9, each(function(surface, i, j, allowed)
                return (surface == GROUND or surface == DIRT) and (not isCheckered or (i + j) % 2 == 0)
                    and (not allowed or allowed(i, j)) and 9
            end), each(function(surface, i, j)
                return surface == DIRT and insideTile(GROUND, i, j)
            end), "size")
        end
        flat(NAMES.dirt)
        flat({ name = "Checkered ground", name_PL = "Podłoże w kratkę" }, true)
    else
        surfaceBrush(NAMES.dirt, 9, DIRT)
    end
    surfaceBrush(NAMES.water, 157, WATER)
    surfaceBrush(NAMES.pit, area.corners == "round" and 105 or 101, PIT)
    surfaceBrush(NAMES.hill, 71, GROUND, 1)

    -- Which ramp fits on a straight tile of a slope.
    local function rampFor(map, x, y)
        local kind, pattern = map.meaning(x, y)
        for _, ramp in ipairs(kind == "hill" and RAMPS or {}) do
            if pattern == ramp.edge then return ramp end
        end
    end
    -- Three tiles of a slope, or one more when there's already a ramp next to it.
    local function putRamp(map, x, y)
        local ramp = rampFor(map, x, y)
        if not ramp then return false end
        if rampOf[map.tile(x, y)] then return true end
        local function isFree(i)
            local tileX, tileY = x + i * ramp.x, y + i * ramp.y
            return rampFor(map, tileX, tileY) == ramp and not rampOf[map.tile(tileX, tileY)]
        end
        local function isRamp(i) return rampOf[map.tile(x + i * ramp.x, y + i * ramp.y)] == ramp end
        local first, last = 0, 0
        if not isRamp(-1) and not isRamp(1) then
            first, last = nil, nil
            for _, shift in ipairs({ -1, 0, -2 }) do
                if not first and isFree(shift) and isFree(shift + 1) and isFree(shift + 2) then first, last = shift, shift + 2 end
            end
            if not first then return false end
        end
        for i = first, last do putOne(map, x + i * ramp.x, y + i * ramp.y, ramp.tiles[2]) end
        return true
    end
    -- Whether this move of the mouse has already made a ramp here.
    local function isJustMade(map, x, y)
        for j = y - FAR - 1, y + FAR + 1 do
            for i = x - FAR - 1, x + FAR + 1 do
                if rampOf[map.tile(i, j)] and not rampOf[tileBefore(map.plane, i, j)] then return true end
            end
        end
        return false
    end

    -- Ramps and bridges only fit on a slope or over water, so it doesn't matter for them where to paint.
    brush(NAMES.ramp, 274, function(plane, x, y, _, width, height)
        try(plane, function(map)
            local isDone = false
            for j = y, y + (height or 1) - 1 do
                for i = x, x + (width or 1) - 1 do isDone = putRamp(map, i, j) or isDone end
            end
            if isDone or width or isJustMade(map, x, y) then return end
            for far = 1, FAR * FAR * 2 do
                for j = -FAR, FAR do
                    for i = -FAR, FAR do
                        if i * i + j * j == far and putRamp(map, x + i, y + j) then return end
                    end
                end
            end
        end)
    end, without(function(tile) return rampOf[tile] end)).picture = { width = 3, 273, 274, 275 }

    local function bridgeBrush(names, own, lowered)
        local isOwn = {}
        for _, kind in ipairs({ own, lowered }) do
            for _, tile in pairs(kind.over) do isOwn[tile] = true end
        end
        brush(names, own.over.water, eachTile(function(map, x, y, option)
            local kind, pattern = map.meaning(x, y)
            if kind ~= WATER and kind ~= PIT then return end
            if pattern ~= "1111" then return BRIDGE_ENDS[pattern] end
            return (option == 2 and lowered or own).over[kind]
        end), without(function(tile, map, x, y)
            return isOwn[tile] or bridgeEnds[tile]
        end), lowered and "check", "Lowered at first", "Na początku opuszczony")
    end
    bridgeBrush(NAMES.bridge, BRIDGES[1], BRIDGES[2])
    bridgeBrush({ name = "Crumbling bridge", name_PL = "Kruszący się most" }, BRIDGES[3])
    bridgeBrush({ name = "Moving bridge", name_PL = "Ruchomy most" }, BRIDGES[4], BRIDGES[5])

    -- Things with one tile for ground and one for dirt.
    local function thing(names, lists)
        brush(names, lists[1][1], function(plane, ...)
            local allowed = allowedTiles(plane)
            eachTile(function(map, x, y)
                local surface = onSurface(map, x, y)
                local list = surface == GROUND and lists[1] or surface == DIRT and lists[2]
                if list and (not allowed or allowed(x, y)) then return list[ground.chance(x, y, #list) + 1] end
            end)(plane, ...)
        end, without(function(tile) return thingOf[tile] == names end))
    end
    thing(NAMES.rock, THINGS.rock)

    local function putGiant(map, x, y)
        for i = 0, 8 do putOne(map, x - 1 + i % 3, y - 1 + floor(i / 3), GIANT + i) end
    end
    local giant = brush(NAMES.giant, GIANT + 4, function(plane, x, y, _, width, height)
        local columns, lines = width and max(1, floor(width / 3)) or 1, height and max(1, floor(height / 3)) or 1
        if width then x, y = x + 1, y + 1 end
        for n = 0, columns * lines - 1 do
            local centerX, centerY = x + n % columns * 3, y + floor(n / columns) * 3
            try(plane, function(map, reach)
                local allowed = allowedTiles(plane)
                for i = 0, 8 do
                    local tileX, tileY = centerX - 1 + i % 3, centerY - 1 + floor(i / 3)
                    if map.tile(tileX, tileY) == wmOUTOFBOUND or allowed and not allowed(tileX, tileY) then return false end
                end
                map.put(ground.paint(map, centerX - 1, centerY - 1, 3, 3, GROUND, map.flatHeight(centerX, centerY), { reach = reach }))
                putGiant(map, centerX, centerY)
            end)
        end
    end, without(function(tile) return tile >= GIANT and tile <= GIANT + 8 end))
    giant.step, giant.picture = { 3, 3 }, { width = 3 }
    for i = 0, 8 do giant.picture[i + 1] = GIANT + i end
    thing(NAMES.hole, THINGS.hole)
    thing(NAMES.spikes, THINGS.spikes)
    brush(NAMES.arrow, 205, function(plane, x, y, option, ...)
        local allowed = allowedTiles(plane)
        eachTile(function(map, i, j)
            local surface = onSurface(map, i, j)
            return (surface == GROUND or surface == DIRT) and (not allowed or allowed(i, j)) and ARROWS[option][3]
        end)(plane, x, y, option, ...)
    end, without(function(tile) return thingOf[tile] == NAMES.arrow end), ARROWS, "Direction", "Kierunek")

    ---- The eraser ----

    -- What lies on the ground goes first, then bridges and ramps, then the ground itself.
    local function layerOf(map, x, y, tile)
        if tile == wmOUTOFBOUND or isEmpty(tile) then return 0 end
        if bridgeOf[tile] or bridgeEnds[tile] or rampOf[tile] then return 2 end
        local kind = map.kindOf(tile)
        return (kind and kind ~= DIRT or tile >= 9 and tile <= 36) and 1 or 3
    end
    local eraser = brush({ name = "Eraser", name_PL = "Gumka" }, 1, function(plane, x, y, size, width, height)
        local left, top, w, h = areaOf(x, y, size, width, height)
        try(plane, function(map, reach, careful)
            local front, list = 0, {}
            for pass = 1, width and 0 or 2 do
                for j = top, top + h - 1 do
                    for i = left, left + w - 1 do
                        local layer = layerOf(map, i, j, tileBefore(plane, i, j))
                        if pass == 1 then
                            front = max(front, layer)
                        elseif layer == front and layerOf(map, i, j, map.tile(i, j)) == layer then
                            list[#list + 1] = { i, j }
                        end
                    end
                end
            end
            if front > 1 then return ground.clear(map, list) end
            map.put(ground.paint(map, left, top, w, h, GROUND, 0, { reach = reach, careful = careful }))
        end)
    end, nil, "size")

    ---- Selecting ----

    -- Objects that go with a thing when it's moved.
    local BELONGS = { TileTrigger = true, GiantRock = true, CoveredPowerup = true, CoveredPowerUp = true }

    local function findGiant(map, x, y)
        local part = map.tile(x, y) - GIANT
        if part < 0 or part > 8 then return end
        local left, top = x - part % 3, y - floor(part / 3)
        local places = {}
        for i = 0, 8 do
            places[i + 1] = { left + i % 3, top + floor(i / 3) }
            if map.tile(left + i % 3, top + floor(i / 3)) ~= GIANT + i then return end
        end
        local found = { brush = NAMES.giant, x1 = left, y1 = top, x2 = left + 2, y2 = top + 2, moves = "xy", sides = "", places = places }
        function found.remove() ground.clear(map, places) end
        function found.place(newLeft, newTop)
            found.remove()
            for i = 0, 8 do
                if not plain[GROUND][map.tile(newLeft + i % 3, newTop + floor(i / 3))] then return end
            end
            putGiant(map, newLeft + 1, newTop + 1)
            return newLeft, newTop
        end
        return found
    end

    local function findThing(map, x, y)
        local tile = map.tile(x, y)
        local names = thingOf[tile]
        if not names then return end
        local found = { brush = names, x1 = x, y1 = y, x2 = x, y2 = y, moves = "xy", sides = "", places = { { x, y } } }
        function found.remove() ground.clear(map, found.places) end
        function found.place(newX, newY)
            found.remove()
            local surface = isEmpty(map.tile(newX, newY)) and GROUND or plain[DIRT][map.tile(newX, newY)] and DIRT
            if not surface or map.tile(newX, newY) == wmEMPTY then return end
            -- The same picture, for the ground that is there.
            for _, lists in pairs(THINGS) do
                for n, list in ipairs(lists) do
                    for i, one in ipairs(list) do
                        if one == tile and (n == 1) ~= (surface == GROUND) then
                            putOne(map, newX, newY, lists[3 - n][i])
                            return newX, newY
                        end
                    end
                end
            end
            putOne(map, newX, newY, tile)
            return newX, newY
        end
        return found
    end

    -- Moves sides of what was found to those that are wanted, as far as fits(left, top, right, bottom) allows it.
    local function stretch(found, wanted, shortest, fits)
        local now = { found.x1, found.y1, found.x2, found.y2 }
        for side = 1, 4 do
            local old, opposite = now[side], now[(side + 1) % 4 + 1]
            if wanted[side] ~= old then
                now[side] = side < 3 and min(wanted[side], opposite - shortest + 1) or max(wanted[side], opposite + shortest - 1)
                while now[side] ~= old and not fits(now[1], now[2], now[3], now[4]) do
                    now[side] = now[side] + (now[side] < old and 1 or -1)
                end
            end
        end
        return now[1], now[2], now[3], now[4]
    end

    local function findRamp(map, x, y)
        local ramp = rampOf[map.tile(x, y)]
        if not ramp then return end
        local from, to = rampRun(map, ramp, x, y)
        local places = {}
        for i = from, to do places[#places + 1] = { x + i * ramp.x, y + i * ramp.y } end
        local first, last = places[1], places[#places]
        local found = {
            brush = NAMES.ramp, x1 = first[1], y1 = first[2], x2 = last[1], y2 = last[2], moves = "xy",
            sides = ramp.x == 1 and "lr" or "tb", places = places, adapts = true,
        }
        function found.remove() ground.clear(map, places) end
        function found.place(left, top, right, bottom)
            found.remove()
            local function fits(kind, tileX, tileY, length)
                for i = -1, length do
                    local x, y = tileX + i * kind.x, tileY + i * kind.y
                    if rampOf[map.tile(x, y)] == kind or i >= 0 and i < length and rampFor(map, x, y) ~= kind then return false end
                end
                return true
            end
            local function draw(kind, tileX, tileY, length)
                for i = 0, length - 1 do putOne(map, tileX + i * kind.x, tileY + i * kind.y, kind.tiles[2]) end
                return tileX, tileY, tileX, tileY
            end
            if right - left ~= found.x2 - found.x1 or bottom - top ~= found.y2 - found.y1 then
                left, top, right, bottom = stretch(found, { left, top, right, bottom }, 3, function(x1, y1, x2, y2)
                    return fits(ramp, x1, y1, x2 - x1 + y2 - y1 + 1)
                end)
                return draw(ramp, left, top, right - left + bottom - top + 1)
            end
            -- The nearest slope, also one that goes another way.
            local half = floor(#places / 2)
            local middleX, middleY = left + half * ramp.x, top + half * ramp.y
            for far = 0, FAR * FAR * 2 do
                for j = -FAR, FAR do
                    for i = -FAR, FAR do
                        for n = 0, i * i + j * j == far and #RAMPS or -1 do
                            local kind = n == 0 and ramp or RAMPS[n]
                            local newX, newY = middleX + i - half * kind.x, middleY + j - half * kind.y
                            if fits(kind, newX, newY, #places) then return draw(kind, newX, newY, #places) end
                        end
                    end
                end
            end
        end
        return found
    end

    -- A bridge is everything that hangs together. One that is a rectangle can be stretched.
    local function findBridge(map, x, y)
        if bridgeEnds[map.tile(x, y)] then
            local isFound = false
            for _, way in ipairs(WAYS) do
                if not isFound and bridgeOf[map.tile(x + way[1], y + way[2])] then
                    x, y, isFound = x + way[1], y + way[2], true
                end
            end
        end
        if not bridgeOf[map.tile(x, y)] then return end
        local places, seen, i = { { x, y } }, { [key(x, y)] = true }, 1
        local x1, y1, x2, y2 = x, y, x, y
        while places[i] do
            for _, way in ipairs(WAYS) do
                local nextX, nextY = places[i][1] + way[1], places[i][2] + way[2]
                if not seen[key(nextX, nextY)] and bridgeOf[map.tile(nextX, nextY)] then
                    seen[key(nextX, nextY)] = true
                    places[#places + 1] = { nextX, nextY }
                    x1, y1, x2, y2 = min(x1, nextX), min(y1, nextY), max(x2, nextX), max(y2, nextY)
                end
            end
            i = i + 1
        end
        local isFull = #places == (x2 - x1 + 1) * (y2 - y1 + 1)
        local found = {
            brush = NAMES.bridge, x1 = x1, y1 = y1, x2 = x2, y2 = y2, moves = "xy", sides = isFull and "lrtb" or "", places = places,
        }
        local tiles = {}
        for _, one in ipairs(places) do tiles[key(one[1], one[2])] = map.tile(one[1], one[2]) end
        local function isShore(i, j)
            local kind, pattern = map.meaning(i, j)
            return (kind == WATER or kind == PIT) and pattern ~= "1111"
        end
        -- Whether it goes from shore to shore, across or from the top to the bottom.
        local function isWhole(dx, dy)
            for i = 0, dx == 1 and y2 - y1 or x2 - x1 do
                if not isShore(dx == 1 and x1 - 1 or x1 + i, dx == 1 and y1 + i or y1 - 1)
                    or not isShore(dx == 1 and x2 + 1 or x1 + i, dx == 1 and y1 + i or y2 + 1) then return false end
            end
            return isFull
        end
        local isAcross = isWhole(1, 0)
        found.adapts = isAcross or isWhole(0, 1)
        function found.remove() ground.clear(map, places) end
        function found.place(left, top, right, bottom)
            found.remove()
            local function isOpen(i, j)
                local kind, pattern = map.meaning(i, j)
                return (kind == WATER or kind == PIT) and pattern == "1111" and plain[kind][map.tile(i, j)] and kind
            end
            local list = {}
            -- One line of a bridge from shore to shore: x, y are its first tile, and the new one may begin and end a little farther.
            local function addLine(x, y, oldX, oldY)
                local dx, dy, length = isAcross and 1 or 0, isAcross and 0 or 1, isAcross and x2 - x1 + 1 or y2 - y1 + 1
                local start
                for n = 0, length + 2 * FAR do
                    local i = floor((length - 1) / 2) + (n % 2 == 0 and 1 or -1) * floor((n + 1) / 2)
                    if not start and i > -FAR and i < length + FAR and isOpen(x + i * dx, y + i * dy) then start = i end
                end
                if not start then return false end
                local from, to = start, start
                while to - from < length + FAR and isOpen(x + (from - 1) * dx, y + (from - 1) * dy) do from = from - 1 end
                while to - from < length + FAR and isOpen(x + (to + 1) * dx, y + (to + 1) * dy) do to = to + 1 end
                if not isShore(x + (from - 1) * dx, y + (from - 1) * dy) or not isShore(x + (to + 1) * dx, y + (to + 1) * dy) then
                    return false
                end
                for i = from, to do
                    local old = min(i - from, length - 1)
                    list[#list + 1] = { x + i * dx, y + i * dy, tiles[key(oldX + old * dx, oldY + old * dy)] }
                end
                return true
            end
            if right - left == x2 - x1 and bottom - top == y2 - y1 then
                local isDone = found.adapts
                for i = 0, isAcross and y2 - y1 or x2 - x1 do
                    isDone = isDone and addLine(isAcross and left or left + i, isAcross and top + i or top, isAcross and x1 or x1 + i,
                        isAcross and y1 + i or y1)
                end
                if not isDone then
                    list = {}
                    for _, one in ipairs(places) do
                        list[#list + 1] = { one[1] + left - x1, one[2] + top - y1, tiles[key(one[1], one[2])] }
                    end
                end
            else
                left, top, right, bottom = stretch(found, { left, top, right, bottom }, 1, function(a, b, c, d)
                    for j = b, d do
                        for i = a, c do
                            if not isOpen(i, j) then return false end
                        end
                    end
                    return true
                end)
                for j = top, bottom do
                    for i = left, right do
                        list[#list + 1] = { i, j, tiles[key(max(x1, min(x2, i)), max(y1, min(y2, j)))] }
                    end
                end
            end
            for _, one in ipairs(list) do
                local kind = isOpen(one[1], one[2])
                if not kind then return end
                one[3] = bridgeOf[one[3]].over[kind]
            end
            map.put(list)
            return list[1][1], list[1][2], left, top
        end
        return found
    end

    -- A pond, a pit, a piece of the second ground or a hill, with all that lies on it. A rectangle can be stretched.
    local function findSurface(map, x, y)
        local surface, pattern = map.meaning(x, y)
        if not surface then
            -- something that lies there
            for _, offset in ipairs(OFFSETS) do
                if map.surface(x + offset[1], y + offset[2]) ~= DIRT then return end
            end
            surface, pattern = DIRT, "1111"
        end
        if area.flatDirt and surface == DIRT then return end
        local isHill = surface == "hill"
        local function isInside(i, j)
            if isHill then return map.heightAt(i, j) ~= 0 end
            return map.surface(i, j) == surface
        end
        local first = OFFSETS[pattern:find("1")]
        if not isInside(x + first[1], y + first[2]) then return end
        local corners, i = { { x + first[1], y + first[2] } }, 1
        local seen = { [key(corners[1][1], corners[1][2])] = true }
        local x1, y1, x2, y2 = corners[1][1], corners[1][2], corners[1][1], corners[1][2]
        while corners[i] do
            for _, way in ipairs(WAYS) do
                local nextX, nextY = corners[i][1] + way[1], corners[i][2] + way[2]
                if not seen[key(nextX, nextY)] and isInside(nextX, nextY) then
                    seen[key(nextX, nextY)] = true
                    corners[#corners + 1] = { nextX, nextY }
                    x1, y1, x2, y2 = min(x1, nextX), min(y1, nextY), max(x2, nextX), max(y2, nextY)
                end
            end
            -- What goes on behind the edge of the map isn't whole.
            if x1 < 1 or y1 < 1 or x2 >= map.width or y2 >= map.height or x2 - x1 >= LONGEST or y2 - y1 >= LONGEST then return end
            i = i + 1
        end
        local places, tiles, isMine, isOnlyOwn = {}, {}, {}, true
        for j = y1 - 1, y2 do
            for i = x1 - 1, x2 do
                local isOwn = false
                for _, offset in ipairs(OFFSETS) do isOwn = isOwn or seen[key(i + offset[1], j + offset[2])] end
                if isOwn then
                    places[#places + 1], isMine[key(i, j)] = { i, j }, true
                    tiles[#tiles + 1] = map.tile(i, j)
                end
            end
        end
        -- Other objects may be linked with places, so they can't go along.
        for _, object in ipairs(objectsIn(x1 - 1, y1 - 1, x2, y2)) do
            isOnlyOwn = isOnlyOwn and (BELONGS[wmGetObjectLogic(object[1])] or not isMine[key(object[4], object[5])])
        end
        local found = {
            brush = NAMES[surface], x1 = x1 - 1, y1 = y1 - 1, x2 = x2, y2 = y2, places = places,
            moves = isOnlyOwn and "xy" or "", sides = #corners == (x2 - x1 + 1) * (y2 - y1 + 1) and "lrtb" or "",
        }
        local function takeAway(corner, cell)
            map.put(ground.paint(map, x1 - 1, y1 - 1, x2 - x1 + 2, y2 - y1 + 2, GROUND, isHill and 0 or nil, {
                reach = REACHES[2], corner = corner, cell = cell, keeps = isHill,
            }))
        end
        function found.remove()
            takeAway(function(i, j) return seen[key(i, j)] end, function(i, j) return not isHill and isMine[key(i, j)] end)
        end
        function found.place(left, top, right, bottom)
            if right - left ~= found.x2 - found.x1 or bottom - top ~= found.y2 - found.y1 then
                left, top, right, bottom = stretch(found, { left, top, right, bottom }, 2, function(a, b, c, d)
                    -- Nothing else goes, so its new edge needs plain ground.
                    for j = b, d do
                        for i = a, c do
                            local isEdge = i == a or i == c or j == b or j == d
                            local isOldEdge = i == found.x1 or i == found.x2 or j == found.y1 or j == found.y2
                            local isFree = plain[GROUND][map.tile(i, j)]
                            if isMine[key(i, j)] then
                                if isHill and isEdge and not isOldEdge and not isFree then return false end
                            elseif not isFree and (isEdge or not isHill or map.meaning(i, j) == "hill") then
                                return false
                            end
                        end
                    end
                    return true
                end)
                takeAway(function(i, j) return seen[key(i, j)] and (i <= left or i > right or j <= top or j > bottom) end,
                    function() return false end)
                map.put(ground.paint(map, left + 1, top + 1, right - left - 1, bottom - top - 1, isHill and GROUND or surface,
                    isHill and 1 or nil, { reach = REACHES[2], keeps = isHill, cell = function() return false end }))
                -- Ramps go along with their side, and bridges reach it.
                local shifts = {
                    ["0011"] = { 0, top - found.y1 }, ["1100"] = { 0, bottom - found.y2 },
                    ["0101"] = { left - found.x1, 0 }, ["1010"] = { right - found.x2, 0 },
                }
                for n, one in ipairs(places) do
                    local ramp, shore = rampOf[tiles[n]], bridgeEnds[tiles[n]]
                    local shift = shifts[ramp and ramp.edge or shore or ""] or { 0, 0 }
                    local newX, newY = one[1] + shift[1], one[2] + shift[2]
                    if ramp and rampFor(map, newX, newY) == ramp then
                        putOne(map, newX, newY, ramp.tiles[2])
                    elseif shore then
                        local dx = shift[1] == 0 and 0 or shift[1] > 0 and 1 or -1
                        local dy = shift[2] == 0 and 0 or shift[2] > 0 and 1 or -1
                        local bridge = bridgeOf[map.tile(one[1] - dx, one[2] - dy)]
                        for i = 0, bridge and max(abs(shift[1]), abs(shift[2])) - 1 or -1 do
                            local kind, pattern = map.meaning(one[1] + i * dx, one[2] + i * dy)
                            if pattern == "1111" and bridge.over[kind] then
                                putOne(map, one[1] + i * dx, one[2] + i * dy, bridge.over[kind])
                            end
                        end
                    end
                end
                return left, top, left, top
            end
            local list = {}
            for n, one in ipairs(places) do list[n] = { one[1], one[2], insideTile(GROUND, one[1], one[2]) } end
            if isHill then map.put(list) else found.remove() end
            for n, one in ipairs(places) do
                local i, j = one[1] + left - found.x1, one[2] + top - found.y1
                if not plain[GROUND][map.tile(i, j)] then return end
                list[n] = { i, j, tiles[n] }
            end
            if isHill and map.flatHeight(list[1][1], list[1][2]) == 1 then return end
            map.put(list)
            for _, one in ipairs(list) do
                if map.meaning(one[1], one[2]) == surface then return one[1], one[2], left, top end
            end
        end
        return found
    end

    local function find(map, x, y)
        if map.tile(x, y) == wmOUTOFBOUND then return end
        return findGiant(map, x, y) or findThing(map, x, y) or findRamp(map, x, y) or findBridge(map, x, y) or findSurface(map, x, y)
    end
    local selected = selecting({
        open = function(plane)
            local map = ground.open(plane)
            map.moved = {}
            return map
        end,
        close = function(map, isRight)
            finish(map)
            if not ground.isWhole(map, ground.open(map.plane)) or isRight and not isRight() then return false end
            place(map)
            return true
        end,
        attach = function(found)
            local list, isMine = {}, {}
            for _, one in ipairs(found.places) do isMine[key(one[1], one[2])] = true end
            for _, object in ipairs(wmMoveObject and objectsIn(found.x1, found.y1, found.x2, found.y2) or {}) do
                if isMine[key(object[4], object[5])] and BELONGS[wmGetObjectLogic(object[1])] then list[#list + 1] = object end
            end
            return function(new)
                local isMoved = new and new.x2 - new.x1 == found.x2 - found.x1 and new.y2 - new.y1 == found.y2 - found.y1
                if not isMoved then return end
                for _, object in ipairs(list) do
                    found.map.moved[object[1]] = true
                    wmMoveObject(object[1], object[2] + (new.x1 - found.x1) * TILE, object[3] + (new.y1 - found.y1) * TILE)
                end
            end
        end,
    }, function(map, x, y)
        local found = find(map, x, y)
        if found then found.map = map end
        return found
    end)
    eraser.eraser, eraser.pick, eraser.reshape = true, selected.pick, selected.reshape

    return result
end
