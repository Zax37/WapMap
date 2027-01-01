-- Turns the description of a level into brushes of the editor. See brush/README.md.

local terrain = include("terrain")
local open = include("map")
local variedOf = include("varied")

local KEEP = -9 -- a place in a stamp that leaves what's on the map
local SIZES = 10
local REACH = 12 -- how far down things look for the ground
local SNAP = 3 -- how far from a click a picture looks for a place where it fits exactly
local LONGEST = 40 -- how far from a click a column looks for the floor and the ceiling
local ABOVE = 8 -- so many rows above water there can't be any other water in the air
local HEADROOM = 3 -- how much of a rock is dug out above spikes that are painted in it
local SHALLOW = 4 -- so many rows below the surface of water the eraser still takes all of it
local FAR = 2 -- how much more the eraser takes when it can't take only what is under the cursor
local AS_BEFORE = 4 -- how far around a thing everything has to stay the same for it to stay as it is, although it didn't fit there
local ASIDE = 3 -- how far from the cursor painted ground may be in the end
local NEARBY = 8 -- how far from the cursor `prepare` of `things` looks
local MANY = 120 -- how many places of a stroke are filled anew after each move of the mouse
local TRIES = 24 -- in how many places of a long line something is tried, until it's possible
local EVERYWHERE, ON_EMPTY = 0, 1 -- what wmGetPaintOn returns, 2 is for only on tiles
local AIR = "."
local floor, min, max, abs = math.floor, math.min, math.max, math.abs
local key, split = terrain.key, terrain.split
local AROUND = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } }

local function toList(value)
    return type(value) == "table" and value or { value }
end

local function toSet(list)
    local result = {}
    for _, value in ipairs(list) do result[value] = true end
    return result
end

-- Objects that belong to tiles, such as the surface of tar over a pit or the crown of a palm. `objects` is a list of
-- { logic =, x =, y =, z =, imageSets = }, where x and y are counted from the corner of the tile, and `imageSets` is a table by
-- tiles or a function that gets `get`, x, y. Only places where the image set has changed are touched. `near` tells how far from
-- the place such an object may be on maps that weren't made with brushes.
--
-- When an object also depends on what is next to its tile, `params(get, x, y)` returns its parameters, { [wmobjWidth] = 3 }, and
-- `wide` tells how many tiles to the right this can be. `usual` are parameters of new objects only. An object whose tiles are moved
-- or stretched keeps all other parameters that it had.
local EXACT = 8 -- pixels, when `near` is missing
local function findImageSet(one, get, x, y)
    if type(one.imageSets) == "function" then return one.imageSets(get, x, y) end
    return one.imageSets[get(x, y)]
end
local function updateObjects(objects, map, x1, y1, x2, y2)
    for _, one in ipairs(objects) do
        local near, gone, new = one.near or EXACT, {}, {}
        local function find(get, x, y) return findImageSet(one, get, x, y) end
        local function hasAll(object, params)
            for id, value in pairs(params or {}) do
                if wmGetObjectParam(object, id) ~= value then return false end
            end
            return true
        end
        for y = y1 - 1, y2 + 1 do
            for x = x1 - 1 - (one.wide or 0), x2 + 1 do
                local before, after = find(map.before, x, y), find(map.get, x, y)
                local params = after and one.params and one.params(map.get, x, y)
                local isOther = before ~= after
                for id, value in pairs(params and before and one.params(map.before, x, y) or {}) do isOther = isOther or params[id] ~= value end
                if isOther then
                    local objectX, objectY = x * 64 + one.x, y * 64 + one.y
                    local present
                    local found = wmGetObjectsInArea(objectX - near, objectY - near, objectX + near, objectY + near)
                    for _, object in pairs(found or {}) do
                        local imageSet = wmGetObjectImageSet(object) -- original maps have some of them with other logics
                        if imageSet == after and not present and hasAll(object, params) then
                            present = true
                        elseif imageSet == before or imageSet == after then
                            if one.params then
                                local old = {}
                                for id = wmobjScore, wmobjMoveResY do old[id] = wmGetObjectParam(object, id) end
                                gone[#gone + 1] = old
                            end
                            wmDeleteObject(object)
                        end
                    end
                    if after and not present then new[#new + 1] = { after, objectX, objectY, params } end
                end
            end
        end
        for i, object in ipairs(new) do
            local params
            if one.params then
                params = gone[i] or gone[#gone] or one.usual or {}
                for id, value in pairs(object[4]) do params[id] = value end
            end
            wmCreateObject(one.logic, object[1], object[2], object[3], one.z, -1, params)
        end
    end
end

return function(level)
    local model
    local single -- the level draws a wall by whole tiles, see terrain.lua
    local lineOf = {} -- [tile] = { line =, letter = what's behind }
    local footOf = {} -- [tile] = line that stands on it
    local stampsWith = {} -- [tile] = { { stamp =, x =, y = }, ... }
    local windows = {} -- [tile] = stamp, for single things on a wall
    local things = level.things -- what follows rules of its own: trees, bridges
    local thingOf = {} -- [tile] = letter
    local varied -- pictures of many sizes, see varied.lua
    local hasGrounds, needsFloor = false, false -- do some pictures stand on the ground, or on something that lies on it, such as grass?
    local result, tools = {}, {}

    -- Lines: ladders, posts, planks. Each has a beginning, a middle and an end, and maybe others for a different background.
    local function readLine(line)
        line.variants = {}
        local function add(letter, tiles)
            local variant = {
                first = toList(tiles.first or tiles[1]), middle = toList(tiles.middle or tiles[2]),
                last = toList(tiles.last or tiles[3]), corners = tiles.corners,
            }
            variant.isMiddle = toSet(variant.middle)
            line.variants[letter] = variant
            for _, part in pairs({ variant.first, variant.middle, variant.last, toList(tiles.also or {}) }) do
                for _, tile in ipairs(part) do lineOf[tile] = { line = line, letter = letter } end
            end
        end
        if line[1] or line.first then add(AIR, line) end
        for letter, tiles in pairs(line.on or {}) do
            add(letter, tiles)
            line.edge = line.edge or #letter == 4
        end
        for tile, foot in pairs(line.foot or {}) do footOf[foot] = { line = line, plain = tile } end
        line.dx, line.dy = line.across and 1 or 0, line.across and 0 or 1
    end

    -- A stamp as a list of { x, y, tile }.
    local function readStamp(rows)
        local stamp = { width = #rows[1], height = #rows }
        for j, row in ipairs(rows) do
            for i, tile in ipairs(row) do
                if tile ~= KEEP then stamp[#stamp + 1] = { i - 1, j - 1, tile } end
            end
        end
        return stamp
    end

    local function learn()
        if model then return end
        local ground = level.terrain or { tiles = {} }
        local also = {}
        for corners, tiles in pairs(ground.also or {}) do also[corners] = { (table.unpack or unpack)(tiles) } end
        for _, brush in ipairs(level.brushes) do
            if brush.line then
                readLine(brush.line)
                brush.line.brush = brush
            end
        end
        local function addAlso(corners, tile)
            also[corners] = also[corners] or {}
            table.insert(also[corners], tile)
        end
        for tile, own in pairs(lineOf) do
            local corners = own.line.variants[own.letter].corners
            addAlso(corners or #own.letter == 4 and own.letter or own.letter:rep(4), tile)
        end
        -- A foot of a line has the same corners as the piece of floor that it replaces.
        for corners, list in pairs(next(footOf) and ground.tiles or {}) do
            for _, entry in ipairs(list) do
                for i, tile in ipairs(toList(entry)) do
                    for foot, own in pairs(footOf) do
                        if own.line.foot[tile] == foot and (type(entry) ~= "table" or i > 1) then addAlso(corners, foot) end
                    end
                end
            end
        end
        if things then
            for letter, tiles in pairs(things.letters) do
                local known = things.corners and things.corners[letter] or "...."
                for _, tile in ipairs(tiles) do
                    thingOf[tile] = letter
                    -- More than one shape is in one text, with spaces.
                    for corners in (type(known) == "string" and known or known[tile] or "...."):gmatch("%S+") do addAlso(corners, tile) end
                end
            end
        end
        local function first(entry) return type(entry) == "table" and entry[2] or entry end
        for corners in pairs(also) do table.sort(also[corners], function(a, b) return first(a) < first(b) end) end
        model = terrain.learn(setmetatable({ also = also }, { __index = ground }))
        single = model.single
        local function addStamp(stamp)
            local count = 0
            for _, cell in ipairs(stamp) do
                if not model.plain[cell[3]] and cell[3] ~= wmEMPTY then
                    cell.own = true
                    count = count + 1
                end
            end
            stamp.count = count
            -- A single thing on a wall, like a window, only needs the wall.
            if #stamp == 1 and model.corners[stamp[1][3]] then
                windows[stamp[1][3]] = stamp
                return
            end
            for _, cell in ipairs(stamp) do
                if cell.own then
                    stampsWith[cell[3]] = stampsWith[cell[3]] or {}
                    table.insert(stampsWith[cell[3]], { stamp = stamp, x = cell[1], y = cell[2] })
                end
            end
        end
        for _, brush in ipairs(level.brushes) do
            for _, stamp in ipairs(brush.pictures or {}) do
                stamp.brush = brush
                addStamp(stamp)
            end
            if brush.ground then hasGrounds, needsFloor = true, needsFloor or model.floors[brush.ground] ~= nil end
        end
        needsFloor = needsFloor or things ~= nil and things.needs ~= nil
        for _, stamp in ipairs(level.pictures or {}) do addStamp(stamp) end
        if level.varied then
            varied = variedOf(level.varied, {
                stamps = function(name)
                    for _, brush in ipairs(level.brushes) do if brush.name == name then return brush.pictures or {}, brush end end
                end,
                read = function(rows)
                    local stamp = readStamp(rows)
                    for _, cell in ipairs(stamp) do cell.own = not model.plain[cell[3]] and cell[3] ~= wmEMPTY end
                    return stamp
                end,
                isOther = function(tile)
                    return thingOf[tile] ~= nil or lineOf[tile] ~= nil or footOf[tile] ~= nil
                        or (model.corners[tile] or "...."):find("[^.?]") ~= nil
                end,
            })
            tools.varied = varied
        end
    end

    -- The picture that a tile is a part of: all of its places that are still there, the picture and its upper left corner. With `only`
    -- it has to be one of those of this brush.
    local function findStamp(map, x, y, only)
        local best, most
        for _, place in ipairs(stampsWith[map.get(x, y)] or {}) do
            local stamp = place.stamp
            if not only or stamp.brush == only then
                local left, top, count = x - place.x, y - place.y, 0
                for _, cell in ipairs(stamp) do
                    if cell.own and map.get(left + cell[1], top + cell[2]) == cell[3] then count = count + 1 end
                end
                if count * 2 >= stamp.count and (not most or count > most) then best, most = { stamp, left, top }, count end
            end
        end
        -- One of another size than those of the brushes.
        if varied and varied.has(map.get(x, y)) then
            local cells, stamp, left, top = varied.find(map, x, y)
            if cells and (not only or stamp.brush == only) and (not best or most < best[1].count or #cells > most) then
                return cells, stamp, left, top
            end
            -- When it's only next to a picture that looks similar, it isn't a part of it.
            if best and most < best[1].count then return end
        end
        if not best then return end
        local cells = {}
        for _, cell in ipairs(best[1]) do
            local cellX, cellY = best[2] + cell[1], best[3] + cell[2]
            if cell.own and map.get(cellX, cellY) == cell[3] then cells[#cells + 1] = key(cellX, cellY) end
        end
        return cells, best[1], best[2], best[3]
    end

    -- Where a picture of this brush begins that has a tile in a place, or nothing.
    local function findOwn(map, x, y, brush)
        local window = windows[map.get(x, y)]
        if window and window.brush == brush then return x, y end
        local _, there, left, top = findStamp(map, x, y)
        if there and there.brush == brush then return left, top end
    end

    -- Can a tile be a part of a picture?
    local function isPictured(tile) return stampsWith[tile] ~= nil or varied ~= nil and varied.has(tile) end

    -- Does a tile of a thing or a line belong to a picture here, such as the fence next to a house?
    local function isInPicture(map, x, y) return isPictured(map.get(x, y)) and findStamp(map, x, y) ~= nil end

    -- How many rows of a picture are in the ground.
    local function sinkOf(brush, stamp)
        local sink = stamp.varied and 0 or brush.sink
        for _, cell in ipairs(stamp) do
            if cell[2] == stamp.height - 1 and (model.corners[cell[3]] or "...."):sub(3) ~= ".." then sink = brush.sink end
        end
        return sink or 0
    end

    -- Does a picture have the ground that its brush asks for? Rock has to be under half of it, and grass under all of it.
    local function isOnGround(at, brush, stamp, left, top)
        local ground, row, count, all = brush.ground, top + stamp.height + 1 - sinkOf(brush, stamp), 0, 0
        for _, cell in ipairs(stamp) do
            for i = left + cell[1], cell.own and cell[2] == stamp.height - 1 and left + cell[1] + 1 or -1 do
                local letter = at(i, row)
                all = all + 1
                if letter == ground or ground == model.main and model.base[letter] == ground then count = count + 1 end
            end
        end
        return count == all or ground == model.main and count * 2 >= all
    end

    -- Would a picture stand right in spikes? Only one that brings a whole row of its own stones can.
    local function isInSpikes(at, brush, stamp, left, top)
        if not stamp.lowest then
            local stones = 0
            for _, cell in ipairs(stamp) do
                local corners = cell[2] == stamp.height - 1 and cell[3] ~= wmEMPTY and model.corners[cell[3]]
                if corners and corners:sub(3) ~= ".." then stones = stones + 1 end
            end
            stamp.lowest = model.floors[brush.ground] and 2 or brush.ground and stones < stamp.width and 1 or 0
        end
        local bottom = top + stamp.height - (brush.sink or 0)
        for x = left, left + stamp.width do
            for y = bottom + 1, bottom + stamp.lowest do
                local kind = model.floors[at(x, y)]
                if kind and kind.walls and model.open[at(x, y - 1)] then return true end
            end
        end
        return false
    end

    -- Is there ground on which a picture can stand? Grass can still grow there.
    local function canStand(map, brush, stamp, left, top)
        local at = terrain.reader(model, map.get)
        if isInSpikes(at, brush, stamp, left, top) then return false end
        if not model.floors[brush.ground] then return isOnGround(at, brush, stamp, left, top) end
        return terrain.canCover(model, at, left, left + stamp.width, top + stamp.height + 1 - sinkOf(brush, stamp))
    end

    -- Can grass be under a tile in this row, now or after it's painted there?
    local function canCover(map, x, y)
        return terrain.canCover(model, terrain.reader(model, map.get), x, x + 1, y + 1)
    end

    -- What has to lie on the ground in a corner, because something stands on it that isn't painted over: grass under a hill.
    local function findNeeded(map, x, y, painted)
        for column = x - 1, x do
            local needed = things and things.needs and things.needs[thingOf[map.get(column, y - 2)]]
            if needed and not painted[key(column, y - 2)] then return needed end
            for row = y - 2, y - 1 do
                if isPictured(map.get(column, row)) then
                    local cells, stamp, _, top = findStamp(map, column, row)
                    local brush = stamp and stamp.brush
                    if brush and brush.ground and model.floors[brush.ground] and not painted[cells[1]]
                        and top + stamp.height + 1 - sinkOf(brush, stamp) == y then
                        return brush.ground
                    end
                end
            end
        end
    end

    local change, letterAt

    -- Is it only another tile for a shape of the terrain, alone or in a picture of such tiles?
    local function isVariant(map, x, y)
        local tile = map.get(x, y)
        if not model.corners[tile] or thingOf[tile] or lineOf[tile] then return false end
        for _, k in ipairs(findStamp(map, x, y) or {}) do
            if not model.corners[map.get(split(k))] then return false end
        end
        return true
    end

    -- Is it only another look of a wall, like a hole or a crystal in it? Such tiles come and go with the wall.
    local function isInWall(map, x, y)
        local tile = map.get(x, y)
        local own = lineOf[tile]
        if own then return #own.letter == 1 and own.letter ~= AIR and not own.line.variants[AIR] end
        local corners = letterAt(map, x, y) == "x" and model.corners[tile] or AIR
        local letter = corners:sub(1, 1)
        return letter ~= AIR and letter ~= "?" and corners == letter:rep(4)
    end

    -- Tiles that belong to something else than the terrain. A single tile that's only another look of it, such as a grate in a floor,
    -- goes when the shape changes.
    local function isBlocked(map)
        return function(x, y)
            local tile = map.get(x, y)
            if tile == wmEMPTY or tile == wmOUTOFBOUND or model.plain[tile] then return false end
            local letter = thingOf[tile]
            if letter and things.yields and things.yields:find(letter, 1, true) then return false end
            if lineOf[tile] or letter or not isVariant(map, x, y) then return true end
            return stampsWith[tile] ~= nil and #(findStamp(map, x, y) or {}) > 1
        end
    end

    -- Can a corner change without touching anything else than `painted` places?
    local function isFree(k, painted, blocked)
        local x, y = split(k)
        for i = 1, 4 do
            local tileX, tileY = x - AROUND[i][1], y - AROUND[i][2]
            if not painted[key(tileX, tileY)] and blocked(tileX, tileY) then return false end
        end
        return true
    end

    -- The tile of the terrain that belongs in a place. When there's none, what is around it changes too.
    local function plain(map, x, y)
        local choice, corners = terrain.choose(model, terrain.reader(model, map.get), x, y)
        if not choice or model.isUnfinished(corners) then
            change(map, {}, { [key(x, y)] = true }, map.erasing)
        else
            map.set(x, y, choice.tiles[terrain.chance(x, y, #choice.tiles)])
        end
    end

    -- What stands in a place: a letter of a thing, "." for nothing, "?" outside of the map, "#" for the terrain, "|" for a line,
    -- "x" for the rest.
    function letterAt(map, x, y)
        local tile = map.get(x, y)
        if tile == wmEMPTY then return AIR end
        if tile == wmOUTOFBOUND then return "?" end
        if thingOf[tile] then return isInPicture(map, x, y) and "x" or thingOf[tile] end
        return lineOf[tile] and "|" or model.plain[tile] and "#" or "x"
    end

    -- Is there still the same as before in all places around this one, apart from the look of single tiles? Then something that didn't
    -- fit there before stays like that. Otherwise the raw edge of an old map would change as far as it goes.
    local function kindAt(tile) return thingOf[tile] or lineOf[tile] and lineOf[tile].line or model.plain[tile] or tile end
    local function isAsBefore(map, x, y)
        for j = max(0, y - AS_BEFORE), min(map.height - 1, y + AS_BEFORE) do
            for i = max(0, x - AS_BEFORE), min(map.width - 1, x + AS_BEFORE) do
                local now, was = map.get(i, j), map.original(i, j)
                if now ~= was and kindAt(now) ~= kindAt(was) then return false end
            end
        end
        return true
    end

    -- Draws a thing by what's around it. A thing that can't be there without something else goes away.
    local function finishThing(map, x, y)
        local letter = thingOf[map.get(x, y)]
        if not letter or isInPicture(map, x, y) then return end
        local function near(dx, dy) return letterAt(map, x + dx, y + dy) end
        local at
        local function corner(dx, dy)
            at = at or terrain.reader(model, map.get)
            return at(x + dx, y + dy)
        end
        local new = things.draw[letter](near, function(dx, dy) return map.get(x + dx, y + dy) end, corner, x, y)
        if not new then return plain(map, x, y) end
        local tile = map.get(x, y)
        if type(new) == "table" then
            -- What is there stays if it's one of them. `new.usual` is the one to use otherwise.
            for _, one in ipairs(new) do if one == tile then return end end
            new = new.usual or new[terrain.chance(x, y, #new)]
        end
        if new ~= tile and thingOf[new] == letter and tile == map.original(x, y) and isAsBefore(map, x, y) then return end
        map.set(x, y, new)
    end

    -- A picture that has lost its ground goes away, such as a hill without grass. One that never had any stays.
    local function finishPicture(map, x, y)
        if not hasGrounds or not isPictured(map.get(x, y)) then return end
        local cells, stamp, left, top = findStamp(map, x, y)
        local brush = stamp and stamp.brush
        if not brush or not brush.ground then return end
        if isOnGround(terrain.reader(model, map.get), brush, stamp, left, top) then
            if brush.settle then brush.settle(tools, map, stamp, left, top) end
            return
        end
        local isNew = false
        for _, k in ipairs(cells) do isNew = isNew or map.get(split(k)) ~= map.original(split(k)) end
        if not isNew and not isOnGround(terrain.reader(model, map.original), brush, stamp, left, top) then return end
        for _, k in ipairs(cells) do plain(map, split(k)) end
    end

    -- Is there a floor right under this place, without spikes?
    local function isOnFloor(map, x, y)
        local at = terrain.reader(model, map.get)
        local count = 0
        for i = x, x + 1 do
            local kind = model.floors[at(i, y + 2)]
            if not model.open[at(i, y + 1)] or kind and kind.walls then return false end
            if model.base[at(i, y + 2)] == model.main then count = count + 1 elseif not model.open[at(i, y + 2)] then return false end
        end
        return count > 0 -- it reaches the end of a rock
    end

    -- Which variant of a line fits in a place: a letter of the background, four letters for a place on an edge, or nil.
    local function findVariant(line, at, x, y)
        local letter = terrain.cornersOf(at, x, y)
        if line.variants[letter] then return letter end
        if line.pure then
            letter = letter == letter:sub(1, 1):rep(4) and letter:sub(1, 1)
            return line.variants[letter] and letter or nil
        end
        letter = nil
        for i = 1, 4 do
            local corner = at(x + AROUND[i][1], y + AROUND[i][2])
            if not model.open[corner] then return end
            if line.variants[corner] and (not letter or corner == AIR) then letter = corner end
            if not line.variants[corner] and line.variants[AIR] then letter = AIR end
        end
        return letter
    end

    -- A column that goes through this place: its first and last row, from the ceiling to the floor. Nothing if there's no floor.
    -- Without a ceiling it begins in this place.
    local function findSpan(map, line, x, y)
        local at = terrain.reader(model, map.get)
        local function isRoom(row)
            local tile = map.get(x, row)
            local own = lineOf[tile]
            return (tile == wmEMPTY or model.plain[tile] or own and own.line == line) and findVariant(line, at, x, row) ~= nil
        end
        local function isFloor(tile) return line.foot[tile] or footOf[tile] and footOf[tile].line == line end
        if isFloor(map.get(x, y)) then y = y - 1 end
        if not isRoom(y) then return end
        local top, bottom = y, y
        while bottom - y < LONGEST and isRoom(bottom + 1) do bottom = bottom + 1 end
        if not isFloor(map.get(x, bottom + 1)) then return end
        while y - top < LONGEST and isRoom(top - 1) do top = top - 1 end
        if isRoom(top - 1) or map.get(x, top - 1) == wmOUTOFBOUND then top = y end
        return top, bottom
    end

    -- A column that had to go while the wall painted under it was too narrow for it stands on that wall again.
    local function putColumnsBack(map, x1, y1, x2, y2)
        if not wmGetTileBefore then return end
        for y = y1 - 2, y2 do
            for x = x1 - 1, x2 + 1 do
                local own = map.get(x, y) == wmEMPTY and lineOf[wmGetTileBefore(map.plane, x, y)]
                if own and own.line.spans and own.line.foot[map.get(x, y + 1)] then
                    map.set(x, y, own.line.variants[own.letter].middle[1])
                end
            end
        end
    end

    -- Gives lines that touch changed places their ends. `grow` lets a line that's too short take more place, otherwise it goes.
    local function finishLines(map, grow)
        if not next(lineOf) and not things and not hasGrounds then return end
        local done
        -- Can a line take this place? The background changes to that of the rest of the line.
        local function takePlace(line, x, y, letter)
            local tile = map.get(x, y)
            if tile ~= wmEMPTY and not model.plain[tile] or line.ground and not isOnFloor(map, x, y) then return false end
            local at = terrain.reader(model, map.get)
            local wanted = {}
            if #letter == 4 then return terrain.cornersOf(at, x, y) == letter end
            for i = 1, 4 do
                local cornerX, cornerY = x + AROUND[i][1], y + AROUND[i][2]
                local corner = at(cornerX, cornerY)
                if not model.open[corner] then return false end
                if corner ~= letter then wanted[key(cornerX, cornerY)] = letter end
            end
            if next(wanted) then change(map, wanted, { [key(x, y)] = true }) end
            return true
        end
        local function finish(x, y)
            local k = key(x, y)
            if done[k] then return end
            local tile = map.get(x, y)
            local foot = footOf[tile]
            if foot then
                if isInPicture(map, x, y) then return end
                local above = lineOf[map.get(x, y - 1)]
                if not (above and above.line == foot.line) then
                    done[k] = true
                    plain(map, x, y)
                end
                return
            end
            local own = lineOf[tile]
            if not own or isInPicture(map, x, y) then return end
            local line = own.line
            local dx, dy = line.dx, line.dy
            local function isSame(i, j)
                local other = lineOf[map.get(i, j)]
                return other and other.line == line and not isInPicture(map, i, j)
            end
            local x1, y1, x2, y2 = x, y, x, y
            while isSame(x1 - dx, y1 - dy) do x1, y1 = x1 - dx, y1 - dy end
            while isSame(x2 + dx, y2 + dy) do x2, y2 = x2 + dx, y2 + dy end
            if line.spans then
                local top, bottom = findSpan(map, line, x1, y1)
                for row = top or y1, bottom or y2 do
                    if not top then
                        plain(map, x, row)
                    elseif not isSame(x, row) then
                        map.set(x, row, line.variants[findVariant(line, terrain.reader(model, map.get), x, row)].middle[1])
                    end
                end
                if not top then return end
                y1, y2 = top, bottom
            end
            local length = x2 - x1 + y2 - y1 + 1
            if line.ground then
                local gone = false
                for i = x1, x2 do
                    if not isOnFloor(map, i, y) then
                        plain(map, i, y)
                        gone = true
                    end
                end
                if gone then return end -- parts that are left get their ends later
            end
            local letters = {}
            for i = 0, length - 1 do letters[i] = lineOf[map.get(x1 + i * dx, y1 + i * dy)].letter end
            local first, last, below, stands, shortest
            local function findEnds()
                first, last = line.variants[letters[0]].first, line.variants[letters[length - 1]].last
                shortest = #first + #last
                -- A ladder that hangs from something begins with its middle, and so do boards that begin at a wall.
                local above = thingOf[map.get(x1 - dx, y1 - dy)]
                local isJoined = line.from and above and line.from:find(above, 1, true)
                if line.byWall then
                    local at = terrain.reader(model, map.get)
                    isJoined = at(x1 - 1, y1) == model.main and at(x1 - 1, y1 + 1) == model.main
                end
                -- Some things take the place of an end.
                local before, after = above, thingOf[map.get(x2 + dx, y2 + dy)]
                if line.joins and before and line.joins:find(before, 1, true) then isJoined = true end
                if line.joins and after and line.joins:find(after, 1, true) then last, shortest = {}, shortest - #last end
                if isJoined then first, shortest = {}, shortest - #first end
                below = map.get(x2 + dx, y2 + dy)
                stands = line.foot and (line.foot[below] or footOf[below] and footOf[below].line == line)
                if stands then shortest = shortest - #last end
                shortest = max(1, line.shortest or 1, shortest)
            end
            findEnds()
            if grow then
                while length < shortest and takePlace(line, x2 + dx, y2 + dy, letters[length - 1]) do
                    x2, y2, length = x2 + dx, y2 + dy, length + 1
                    letters[length - 1] = letters[length - 2]
                end
                while length < shortest and takePlace(line, x1 - dx, y1 - dy, letters[0]) do
                    x1, y1, length = x1 - dx, y1 - dy, length + 1
                    for i = length - 1, 1, -1 do letters[i] = letters[i - 1] end
                end
                findEnds()
            end
            for i = 0, length - 1 do done[key(x1 + i * dx, y1 + i * dy)] = true end
            if length < shortest then
                for i = 0, length - 1 do
                    local cellX, cellY = x1 + i * dx, y1 + i * dy
                    if lineOf[map.get(cellX, cellY)] then plain(map, cellX, cellY) end
                end
                if footOf[below] then plain(map, x2 + dx, y2 + dy) end
                return
            end
            for i = 0, length - 1 do
                local cellX, cellY = x1 + i * dx, y1 + i * dy
                local variant = line.variants[letters[i]]
                local fromEnd = stands and length or length - 1 - i
                local tile, new = map.get(cellX, cellY), nil
                if i < #variant.first and i < #first then
                    new = variant.first[i + 1]
                elseif fromEnd < #variant.last then
                    new = variant.last[#variant.last - fromEnd]
                elseif variant.isMiddle[tile] then
                    new = tile
                else
                    new = variant.middle[terrain.chance(cellX, cellY, #variant.middle)]
                end
                -- An end that wasn't finished stays like that when the change is far from it.
                if new ~= tile and not (tile == map.original(cellX, cellY) and isAsBefore(map, cellX, cellY)) then
                    map.set(cellX, cellY, new)
                end
            end
            if stands and line.foot[below] then map.set(x2 + dx, y2 + dy, line.foot[below]) end
        end
        for _ = 1, 200 do
            local list = map.changes()
            if #list == 0 then break end
            done = {}
            local drawn = {}
            for _, k in ipairs(list) do
                local x, y = split(k)
                finish(x, y)
                finish(x, y - 1)
                finish(x, y + 1)
                finish(x - 1, y)
                finish(x + 1, y)
                finishPicture(map, x, y)
                finishPicture(map, x, y - 1)
                for row = y - 2, things and y + 2 or y - 3 do
                    for column = x - 2, x + 2 do
                        local own = key(column, row)
                        if not drawn[own] then
                            drawn[own] = true
                            finishThing(map, column, row)
                        end
                    end
                end
            end
            -- What the terrain can't be without, such as bushes over water.
            if things and things.complete then
                for _, k in ipairs(list) do things.complete(tools, map, split(k)) end
            end
        end
        -- Something that stood in the way, such as a house without one of its walls, may be gone by now.
        local held, wanted, blocked = map.held, {}, isBlocked(map)
        map.held = {}
        local at = next(held) and terrain.reader(model, map.get)
        for k, letter in pairs(held) do
            if isFree(k, {}, blocked) and at(split(k)) ~= letter then wanted[k] = letter end
        end
        if next(wanted) and not map.isLast then
            map.isLast = true
            change(map, wanted, {}, map.erasing, true)
            finishLines(map)
            map.isLast = nil
        end
    end

    -- Marks all of a thing that can't be without any of its parts, such as a waterfall, or only one column of it. The wall behind
    -- it closes. Letters of such things are in `things.whole` and `things.columns`.
    local function markWhole(map, x, y, wanted, painted, isColumn)
        local own = thingOf[map.get(x, y)]
        if not own then return end
        local set = things.whole and things.whole:find(own, 1, true) and things.whole or things.columns or ""
        isColumn = isColumn or set == things.columns
        local function isPart(x, y)
            local letter = thingOf[map.get(x, y)]
            return letter and set:find(letter, 1, true) ~= nil
        end
        if not isPart(x, y) then return end
        local list, seen, at = { key(x, y) }, { [key(x, y)] = true }, terrain.reader(model, map.get)
        for _, k in ipairs(list) do -- it grows on the way
            local cellX, cellY = split(k)
            painted[k] = true
            for i = 1, isColumn and 2 or 4 do
                local otherX, otherY = cellX + (i == 3 and 1 or i == 4 and -1 or 0), cellY + (i == 1 and 1 or i == 2 and -1 or 0)
                if not seen[key(otherX, otherY)] and isPart(otherX, otherY) then
                    seen[key(otherX, otherY)] = true
                    list[#list + 1] = key(otherX, otherY)
                end
            end
        end
        for _, k in ipairs(list) do
            local cellX, cellY = split(k)
            local left, right = cellX, cellX + 1
            while isPart(left - 1, cellY) do left = left - 1 end
            while isPart(right, cellY) do right = right + 1 end
            for row = cellY, cellY + 1 do
                local letter = at(left, row)
                for column = cellX, cellX + 1 do
                    local corner = key(column, row)
                    if model.open[letter] and at(right, row) == letter and wanted[corner] == nil and at(column, row) ~= letter
                        and model.open[at(column, row)] then
                        wanted[corner] = letter
                    end
                end
            end
        end
    end

    -- Changes corners `wanted` and draws tiles `painted` anew, together with everything around that depends on them. Pictures and
    -- lines in painted places go away; a line stays if there's a variant of it for the new background and `keepLines` is set. What
    -- can't be there in part, such as a column of sand, goes away whole when something is erased or put in its place (`isWhole`).
    function change(map, wanted, painted, erasing, keepLines, isWhole)
        local list, ofPicture = {}, {}
        for k in pairs(painted) do list[#list + 1] = k end
        table.sort(list)
        for _, k in ipairs(list) do
            local x, y = split(k)
            local cells, stamp = findStamp(map, x, y)
            local cut = cells and stamp.brush and stamp.brush.cut
            if cells and not (cut and cut(tools, map, x, y)) then
                for _, other in ipairs(cells) do painted[other], ofPicture[other] = true, true end
            end
            if (erasing or isWhole) and things and (things.whole or things.columns) then markWhole(map, x, y, wanted, painted) end
            -- Half of a column can't stand.
            local own = lineOf[map.get(x, y)]
            if erasing and own and own.line.spans then
                for side = -1, 1, 2 do
                    local row = y
                    while lineOf[map.get(x, row)] and lineOf[map.get(x, row)].line == own.line do
                        painted[key(x, row)] = true
                        row = row + side
                    end
                end
            end
        end
        local isTaken = isBlocked(map)
        -- What is painted across a line, such as a ladder, cuts it: the line ends next to that place and goes on behind it.
        local function isCut(x, y)
            local tile = map.get(x, y)
            local own, letter = lineOf[tile], thingOf[tile]
            local isThing = letter and things.lines and things.lines:find(letter, 1, true)
            if erasing or not own and not isThing then return false end
            local dx, dy = own and own.line.dx or 0, own and own.line.dy or 1
            for side = -1, 1, 2 do
                local i, j = x + side * dx, y + side * dy
                local other = painted[key(i, j)] and map.get(i, j)
                if other and (own and lineOf[other] and lineOf[other].line == own.line or isThing and thingOf[other] == letter) then
                    return true
                end
            end
            return false
        end
        local isTaken = isBlocked(map)
        local function blocked(x, y) return isTaken(x, y) and not isCut(x, y) end
        map.chain, map.first = map.chain or {}, map.first or terrain.reader(model, map.original)
        local changes, now, refused = terrain.edit(model, map.get, wanted, painted, blocked, erasing, needsFloor and function(x, y)
            return findNeeded(map, x, y, painted)
        end, map.chain, map.first, map.keepsGaps)
        for k, letter in pairs(refused) do map.held[k] = letter end
        local kept = {}
        if keepLines then
            for k in pairs(painted) do
                local x, y = split(k)
                local own = not ofPicture[k] and (keepLines == true or keepLines(k)) and lineOf[map.get(x, y)]
                if own then
                    local corners = terrain.cornersOf(now, x, y)
                    local variant = own.line.variants[corners:sub(1, 1)]
                    if variant and corners == corners:sub(1, 1):rep(4) then kept[k] = variant end
                end
            end
        end
        for _, one in ipairs(changes) do
            local k = key(one[1], one[2])
            if kept[k] then
                map.set(one[1], one[2], kept[k].middle[1])
            else
                map.set(one[1], one[2], one[3])
            end
        end
        return now
    end

    -- Looks once more at what has changed and draws anew everything around that doesn't fit together. What didn't fit before and
    -- has nothing to do with the change stays. Returns true when all of it fits in the end.
    local function settle(map)
        local before, repairs = terrain.reader(model, map.original), 0
        for round = 1, 100 do -- one tile can change the next one, and so on along a whole wall
            local at, seen, broken, again = terrain.reader(model, map.get), {}, {}, false
            local list = {}
            for k in pairs(map.touched) do list[#list + 1] = k end
            table.sort(list)
            for _, k in ipairs(list) do
                local cellX, cellY = split(k)
                for y = max(0, cellY - 2), min(map.height - 1, cellY + 2) do
                    for x = max(0, cellX - 2), min(map.width - 1, cellX + 2) do
                        local own = key(x, y)
                        if not seen[own] then
                            seen[own] = true
                            local tile = map.get(x, y)
                            if tile == wmEMPTY or model.plain[tile] then
                                local choice, corners = terrain.choose(model, at, x, y)
                                local isUnfinished = not choice or model.isUnfinished(corners)
                                local wasUnfinished = false
                                if isUnfinished and tile == map.original(x, y) then
                                    local old, others = terrain.choose(model, before, x, y)
                                    wasUnfinished = not old or model.isUnfinished(others)
                                end
                                if wasUnfinished then
                                    -- It was like that.
                                elseif isUnfinished then
                                    -- A picture that stands in the way goes when there's nothing else to do.
                                    local far = repairs >= 3 and 1 or 0
                                    for j = y - far, y + far do
                                        for i = x - far, x + far do broken[key(i, j)] = true end
                                    end
                                elseif not choice.set[tile]
                                    and (tile ~= map.original(x, y) or terrain.choose(model, before, x, y) ~= choice) then
                                    map.set(x, y, choice.tiles[terrain.chance(x, y, #choice.tiles)])
                                    again = true
                                end
                            end
                        end
                    end
                end
            end
            if not again and not next(broken) then return true end
            if next(broken) then
                repairs = repairs + 1
                if repairs == 7 then return false end
                change(map, {}, broken)
            end
            finishLines(map)
        end
        return false
    end

    -- May a brush paint on this tile?
    local function isAllowed(plane, x, y)
        local where = wmGetPaintOn and wmGetPaintOn() or EVERYWHERE
        if where == EVERYWHERE then return true end
        local tile = wmGetTileBefore(plane, x, y)
        if tile == wmOUTOFBOUND then return true end
        -- Edges count as empty, because they follow the shape.
        local empty = tile == wmEMPTY or model.plain[tile] and model.plain[tile]:find(AIR, 1, true) ~= nil
        return (where == ON_EMPTY) == empty
    end

    local function isAllowedAll(plane, stamp, left, top)
        for _, cell in ipairs(stamp) do
            if not isAllowed(plane, left + cell[1], top + cell[2]) then return false end
        end
        return true
    end

    -- Corners that have to be of the material when a rectangle is filled, or when tiles from x1, y1 to x2, y2 are to be inside.
    local function markFill(map, wanted, painted, letter, x1, y1, x2, y2, exact)
        if exact and not single then
            -- The edges lie inside of the rectangle, so it can't be narrower than two tiles.
            if x2 == x1 then x2 = x1 + 1 end
            if y2 == y1 then y2 = y1 + 1 end
            for y = y1, y2 do
                for x = x1, x2 do
                    if isAllowed(map.plane, x, y) then painted[key(x, y)] = true end
                end
            end
            for y = y1 + 1, y2 do
                for x = x1 + 1, x2 do
                    if painted[key(x, y)] and painted[key(x - 1, y)] and painted[key(x, y - 1)] and painted[key(x - 1, y - 1)] then
                        wanted[key(x, y)] = letter
                    end
                end
            end
            return
        end
        for y = y1, y2 do
            for x = x1, x2 do
                if map.get(x, y) ~= wmOUTOFBOUND and isAllowed(map.plane, x, y) then
                    painted[key(x, y)] = true
                    for i = 1, single and 1 or 4 do wanted[key(x + AROUND[i][1], y + AROUND[i][2])] = letter end
                end
            end
        end
    end

    -- An area of something such as water that begins next to another one goes on with it: on the same level, without a bank between
    -- them, and a narrow one stays as wide as it is. When it goes up, all of the surface does. Otherwise it goes down to the row
    -- `deep`, where it ends after a click, if the other one is so deep. Returns the changed rectangle and whether it goes up, or
    -- nothing when there isn't any near.
    local function goOn(map, letter, press, x1, y1, x2, y2, deep)
        local at = terrain.reader(model, map.get)
        local function isSame(x, y) return at(x, y) == letter end
        local rows = { press[2], press[2] + 1, press[2] - 1, press[2] + 2 }
        for j = press[2] + 3, press[2] + 5 do
            if not model.open[at(press[1], j - 1)] then break end
            rows[#rows + 1] = j -- there's no room for a new one so near above it
        end
        local columns = { press[1], press[1] + 1, press[1] - 1, press[1] + 2 }
        for i = press[1] + 3, x2 + 1 do columns[#columns + 1] = i end -- one that is in its way
        for i = press[1] - 2, x1, -1 do columns[#columns + 1] = i end
        for _, j in ipairs(rows) do
            for _, i in ipairs(columns) do
                if isSame(i, j) then
                    local top, bottom, left, right = j, j, i, i
                    while top > 0 and isSame(i, top - 1) do top = top - 1 end
                    while bottom < model.bottom and isSame(i, bottom + 1) do bottom = bottom + 1 end
                    local goesUp = y1 < min(top - 2, press[2]) -- its surface is one row below the upper edge of the rectangle
                    local row = goesUp and top or j
                    while left > 0 and isSame(left - 1, row) do left = left - 1 end
                    while right < model.right and isSame(right + 1, row) do right = right + 1 end
                    if not goesUp then
                        if y1 <= top + 1 then y1, deep = top - 1, max(deep, top + 1) end
                        y2 = max(y2, min(bottom, deep))
                        if min(x1, i - 1) < left - 1 or x2 > right then y1 = top - 1 end -- what is beside it has the same surface
                    end
                    y1, y2 = min(y1, bottom - 1), max(y2, goesUp and bottom or top - 1) -- without the first row
                    goesUp = goesUp and right - left < MANY
                    if x1 == x2 and (goesUp or right - left < 3) then return left - 1, y1, right, y2, goesUp end
                    if goesUp then return min(x1, left - 1), y1, max(x2, right), y2, goesUp end
                    return min(x1, i - 1), y1, max(x2, i - 1), y2, false
                end
            end
        end
    end

    -- What is dug in the ground starts at its level. `open` are letters of what is above the ground. What was dragged up from
    -- there, or down from above, stands over the ground with all of its rows.
    local function markDug(map, wanted, open)
        local at, columns, hasGround = terrain.reader(model, map.get), {}, false
        for k in pairs(wanted) do
            local x, y = split(k)
            local column = columns[x] or { top = y, bottom = y }
            column.top, column.bottom = min(column.top, y), max(column.bottom, y)
            columns[x] = column
        end
        for x, column in pairs(columns) do
            for y = column.top, column.bottom + 1 do
                if model.base[at(x, y)] == model.main then column.ground = column.ground or y end
            end
            -- There's no room for a pool in the air right above another one.
            local y = column.bottom
            while not column.ground and y < column.bottom + ABOVE and model.open[at(x, y)] do
                y = y + 1
                if at(x, y) == wanted[key(x, column.top)] then column.ground = y end
            end
            hasGround = hasGround or column.ground and open:find(at(x, column.top), 1, true)
        end
        local press = map.press and (columns[map.press[1]] or columns[map.press[1] + 1])
        if not hasGround or press and press.ground and press.ground - press.top > (map.goesUp and 1 or 3) then return end
        for x, column in pairs(columns) do
            local letter = wanted[key(x, column.top)]
            for y = column.top, column.ground and column.ground - 1 or column.bottom do
                if open:find(at(x, y), 1, true) then wanted[key(x, y)] = nil end
            end
            if column.ground and column.ground > column.bottom then wanted[key(x, column.ground)] = letter end
        end
    end

    -- Reads corners from before the stroke.
    local function readBefore(map)
        local before = wmGetTileBefore or wmGetTile
        return terrain.reader(model, function(x, y) return before(map.plane, x, y) end)
    end

    -- Is it the inside of a rock, such as a cave, that can't be right next to the air?
    local function isInside(letter) return model.inside:find(letter, 1, true) ~= nil end

    -- Letters from `whole` of the terrain, such as a river: it goes in whole columns, from its surface to its bottom, and gets banks of
    -- rock at both sides. `was` reads what was there before the stroke, so that the eraser goes through the banks that it has just made.
    -- Water that's a part of the background goes like that only under the sky, and when its surface is near. Returns true when a
    -- column goes because of this corner.
    local function markColumn(map, at, was, wanted, painted, column, row)
        local letter = was(column, row)
        if not model.whole:find(letter, 1, true) then return false end
        local top, bottom = row, row
        while top > 0 and was(column, top - 1) == letter do top = top - 1 end
        local above = top > 0 and was(column, top - 1) or AIR
        if model.open[letter] and (row - top >= SHALLOW or not model.open[above] or isInside(above)) then return false end
        while bottom < model.bottom and was(column, bottom + 1) == letter do bottom = bottom + 1 end
        -- A bank made during this stroke may stick out of the water.
        local first = top - 1
        while first > 0 and at(column, first) == model.main and was(column, first) ~= model.main do
            wanted[key(column, first)] = was(column, first)
            first = first - 1
        end
        for j = top, bottom do
            wanted[key(column, j)] = model.open[above] and above or AIR
            for i = column - 1, column + 1, 2 do
                if at(i, j) == letter and wanted[key(i, j)] == nil then wanted[key(i, j)] = model.main end
            end
        end
        for j = top - 1, bottom do
            for i = column - 2, column + 1 do
                if lineOf[map.get(i, j)] then painted[key(i, j)] = true end
            end
        end
        return true
    end

    -- The same for both columns of a tile. A background is left for `uncover`, unless `isOpen` is set.
    local function markColumns(map, at, was, wanted, painted, x, y, isOpen)
        if model.whole == "" then return false end
        local isFound = false
        for column = x, x + 1 do
            for row = y, y + 1 do
                if (isOpen or not model.open[was(column, row)]) and markColumn(map, at, was, wanted, painted, column, row) then
                    isFound = true
                    break
                end
            end
        end
        return isFound
    end

    -- What can't be there in part goes whole: spikes that reach from wall to wall. They leave the floor under them. Returns true when
    -- the tile was a part of it.
    local function markWithAll(map, at, wanted, painted, x, y)
        local tile = map.get(x, y)
        if tile == wmEMPTY or tile == wmOUTOFBOUND or thingOf[tile] or not next(model.floors) then return false end
        local function isInside(i, j) return i >= 0 and j >= 0 and i <= model.right and j <= model.bottom end
        local isTip = model.plain[tile] == "...." -- of spikes in the next row
        for row = y - 2, y + 2 do
            for column = x, x + 1 do
                local letter = at(column, row)
                local kind = model.floors[letter]
                -- A lake is as deep as its `depth`.
                if kind and kind.walls and (row < y + 2 or kind.tall or isTip) and row + (kind.depth or 1) > y then
                    for side = -1, 1, 2 do
                        local i = column
                        while isInside(i, row) and at(i, row) == letter do
                            wanted[key(i, row)] = model.main
                            -- What can't be without it goes too, such as lava that falls into a lake.
                            for cellX = i - 1, i do
                                local other = map.get(cellX, row - 1)
                                local lower = thingOf[other] and model.corners[other]
                                if lower and lower:sub(i - cellX + 3, i - cellX + 3) == letter then painted[key(cellX, row - 1)] = true end
                            end
                            i = i + side
                        end
                    end
                    return true
                end
            end
        end
        return false
    end

    -- Makes tiles empty. Corners that this changes are also added to `gone`.
    local function markEmpty(map, wanted, painted, x1, y1, x2, y2, gone)
        local at, was = terrain.reader(model, map.get), readBefore(map)
        local function empty(x, y)
            wanted[key(x, y)] = AIR
            if gone then gone[key(x, y)] = true end
        end
        for y = y1, y2 do
            for x = x1, x2 do
                markWithAll(map, at, wanted, painted, x, y)
                markColumns(map, at, was, wanted, painted, x, y, not gone)
            end
        end
        for y = y1, y2 do
            for x = x1, x2 do
                if map.get(x, y) ~= wmOUTOFBOUND then
                    painted[key(x, y)] = true
                    local letter = at(x, y)
                    if not single then
                        for i = 1, 4 do empty(x + AROUND[i][1], y + AROUND[i][2]) end
                    elseif not model.open[letter] or letter ~= AIR and not gone then
                        empty(x, y)
                    else
                        -- The side or the top of a wall goes together with the wall.
                        local isPart = false
                        for i = 2, 4 do
                            local cornerX, cornerY = x + AROUND[i][1], y + AROUND[i][2]
                            if model.at[i][map.get(x, y)] and not model.open[at(cornerX, cornerY)] then
                                empty(cornerX, cornerY)
                                isPart = true
                            end
                        end
                        if letter ~= AIR and not isPart then empty(x, y) end
                    end
                end
            end
        end
    end

    -- What the eraser leaves in place of a background: the same as the right button of its brush. The inside of a rock is filled, and
    -- so is water that's in it.
    local function isWater(letter) return letter ~= nil and model.flatBottom:find(letter, 1, true) ~= nil end
    local function findLeft(at, letter, x, y)
        if isWater(letter) or isInside(letter) then return model.main end
        local left
        for _, brush in ipairs(level.brushes) do if brush.fill == letter then left = brush.leaves end end
        if type(left) == "function" then left = left(at, x, y) end
        return left or AIR
    end

    -- A rock that goes shows what is behind it. That's what is around: the inside of a cave or a wall in the background goes on there,
    -- water comes from the side, and in other places there's nothing. The background itself goes only when there's nothing in front of
    -- it. `gone` are corners that go; with `isFront` something else than a rock stands there, too. `mode` tells what the same stroke has
    -- done before: it has shown a background, which then stays ("behind"), or it began with removing one, and left nothing ("empty"),
    -- a rock ("fill") or a gap in the water ("water"). Returns what it's doing now, and true when nothing can go because of water that
    -- is right above.
    local STRAIGHT = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
    local function uncover(map, wanted, painted, gone, mode, isFront)
        if not model.hasBehind then return end
        local at, was, main, base = terrain.reader(model, map.get), readBefore(map), model.main, model.base
        local isRock, isBack, isMade, letters, list, water = {}, {}, {}, {}, {}, 0
        for k in pairs(gone) do
            local letter = at(split(k))
            if base[letter] == main then
                isRock[k] = true
                list[#list + 1] = k
            elseif model.open[letter] and letter ~= AIR then
                isBack[k] = letter
                if isWater(letter) then water = water + 1 end
            end
        end
        local rocks = #list
        if mode ~= "fill" and mode ~= "water" then
            local function add(k)
                isRock[k] = true
                list[#list + 1] = k
            end
            -- A rock between the eraser and a cave that would be too thin goes too.
            for i = 1, rocks do
                local x, y = split(list[i])
                for _, side in ipairs(STRAIGHT) do
                    local thin = key(x + side[1], y + side[2])
                    if not gone[thin] and not isRock[thin] and base[at(split(thin))] == main and isInside(at(x + 2 * side[1], y + 2 * side[2])) then
                        add(thin)
                    end
                end
            end
            rocks = #list
            -- What this stroke has emptied inside of a rock may turn out to be in front of something, too.
            local i = 1
            while list[i] do
                local x, y = split(list[i])
                for _, side in ipairs(STRAIGHT) do
                    local other = key(x + side[1], y + side[2])
                    if not isRock[other] and at(split(other)) == AIR and base[was(split(other))] == main then
                        isMade[other] = true
                        add(other)
                    end
                end
                i = i + 1
            end
        end
        table.sort(list)
        -- Water comes from the side, and there has to be a bank between it and the air.
        local x, row
        for _, k in ipairs(list) do
            local first, y = split(k)
            if y ~= row or first > x then
                local last = first
                while isRock[key(last + 1, y)] do last = last + 1 end
                x, row = last, y
                local left, right = at(first - 1, y), at(last + 1, y)
                if isWater(left) or isWater(right) then
                    if left == AIR then first = first + 1 elseif right == AIR then last = last - 1 end
                    -- Under the sky it doesn't go under a rock.
                    local side = isWater(left) and first - 1 or last + 1
                    local top = y
                    while top > 0 and isWater(at(side, top - 1)) do top = top - 1 end
                    local isUnderSky = top > 0 and not isInside(at(side, top - 1))
                    local from, to, step = first, last, 1
                    if side > last then from, to, step = last, first, -1 end
                    for i = from, to, step do
                        if isUnderSky and not isRock[key(i, top - 1)] and not model.open[at(i, top - 1)] then break end
                        letters[key(i, y)] = isWater(left) and left or right
                    end
                end
            end
        end
        -- The rest spreads over the rock from all sides.
        local rest = {}
        for _, k in ipairs(list) do if not letters[k] then rest[#rest + 1] = k end end
        while #rest > 0 do
            local others, found = {}, {}
            for _, k in ipairs(rest) do
                local x, y = split(k)
                local new
                for _, side in ipairs(STRAIGHT) do
                    local other = key(x + side[1], y + side[2])
                    local letter = letters[other] or not isRock[other] and at(split(other))
                    if letter and model.open[letter] and not isWater(letter) and (not new or letter == AIR) then new = letter end
                end
                if new then found[k] = new else others[#others + 1] = k end
            end
            if not next(found) then break end
            for k, letter in pairs(found) do letters[k] = letter end
            rest = others
        end
        -- The bottom of water is flat, so nothing goes from under it.
        local isHeld, canGo, isShown, isShy = false, false, false, false
        for _, k in ipairs(rest) do
            local x, y = split(k)
            for row = y - 2, y - 1 do isHeld = isHeld or isWater(letters[key(x, row)] or at(x, row)) or isWater(was(x, row)) end
        end
        for _, k in ipairs(isHeld and rest or {}) do wanted[k], isRock[k] = nil, nil end
        for k in pairs(isRock) do
            canGo = canGo or not isMade[k]
            isShown, isShy = isShown or letters[k] ~= nil and letters[k] ~= AIR, isShy or letters[k] ~= nil and isInside(letters[k])
        end
        if mode ~= "behind" and (mode or not canGo and not isFront or water * 2 > rocks + water) then
            local isAny = next(isBack) ~= nil
            for k in pairs(gone) do
                if markColumn(map, at, was, wanted, painted, split(k)) then
                    mode = mode or "water"
                elseif isBack[k] then
                    wanted[k] = findLeft(at, isBack[k], split(k))
                    mode = mode or wanted[k] == main and "fill" or "empty"
                end
            end
            for k in pairs(mode ~= "empty" and isRock or {}) do
                if wanted[k] == AIR and not model.whole:find(was(split(k)), 1, true) then wanted[k] = nil end
            end
            return mode, isHeld and not isAny
        end
        for k in pairs(isBack) do wanted[k] = nil end
        if isShy then
            local near = {} -- too near to the air
            for k in pairs(isRock) do
                local x, y = split(k)
                for j = y - 2, y + 2 do
                    for i = x - 2, x + 2 do if at(i, j) == AIR and base[was(i, j)] ~= main then near[k] = true end end
                end
            end
            if next(near) and mode ~= "behind" then return end
            for k in pairs(near) do wanted[k], isRock[k] = nil, nil end
        end
        if not isShown and mode ~= "behind" then return isFront and "behind" or nil, isHeld and not isFront end
        for k in pairs(isRock) do
            if not isMade[k] or letters[k] ~= AIR then wanted[k] = letters[k] or AIR end
        end
        return "behind", isHeld and not isFront
    end

    -- The eraser first takes what stands in front, a ladder in a cave, a window in a wall or spikes on a floor. What is behind goes
    -- only when the eraser is used there again, or when a whole area is erased.
    local function markErased(map, wanted, painted, x1, y1, x2, y2, gone)
        local at, was, isBehind, isDigging = terrain.reader(model, map.get), readBefore(map), {}, false
        local before = wmGetTileBefore or wmGetTile
        -- A window goes with its wall when other parts of the wall go too, now or a moment ago.
        for y = y1 - 1, y2 + 1 do
            for x = x1 - 1, x2 + 1 do
                local tile = before(map.plane, x, y)
                local isHere = x >= x1 and x <= x2 and y >= y1 and y <= y2
                if model.plain[tile] and (isHere or map.get(x, y) ~= tile) then
                    for i = 1, 4 do isDigging = isDigging or not model.open[model.plain[tile]:sub(i, i)] end
                end
            end
        end
        local isFront, isWhole, isUnder = false, false, {}
        for y = y1, y2 do
            for x = x1, x2 do
                local k = key(x, y)
                local isColumn, isRow = markColumns(map, at, was, wanted, painted, x, y), markWithAll(map, at, wanted, painted, x, y)
                -- The rock under spikes stays until the button is pressed again.
                isUnder[k] = isRow or markWithAll(map, was, {}, {}, x, y) or isUnder[key(x, y - 1)]
                isBehind[k], isWhole = isColumn or isUnder[k], isWhole or isRow
            end
        end
        for y = y1, y2 do
            for x = x1, x2 do
                local tile = before(map.plane, x, y)
                local isPlain = tile == wmEMPTY or tile == wmOUTOFBOUND or model.plain[tile] or footOf[tile]
                    or isDigging and isVariant(map, x, y)
                local corners = not isPlain and model.corners[tile]
                if isBehind[key(x, y)] then
                    painted[key(x, y)] = true
                elseif not corners or not corners:find("[^.?]") then
                    markEmpty(map, wanted, painted, x, y, x, y, gone)
                elseif not model.plain[map.get(x, y)] then
                    painted[key(x, y)] = true
                    for letter in corners:gmatch(".") do isFront = isFront or model.open[letter] and letter ~= AIR end
                end
            end
        end
        return isFront, isWhole
    end

    -- A rectangle is the whole pit, so the main material inside of it opens, but not the ground of another pit above it.
    local function markOpen(map, wanted, painted, x1, y1, x2, y2)
        local at = terrain.reader(model, map.get)
        local function isGround(x, y)
            for row = y - model.firm, y1 - 1 do
                for column = x - 2, x + 1 do
                    local kind = model.floors[at(column, row)]
                    if kind and y - row <= (kind.firm or 0) and (column >= x - 1 or kind.behind) then return true end
                end
            end
            return false
        end
        for x = x1, x2 + 1 do
            local back = AIR
            for y = y1, y2 do
                local letter = at(x, y)
                if model.open[letter] then
                    back = letter
                elseif model.base[letter] == model.main and isAllowed(map.plane, min(x, x2), y) and not isGround(x, y) then
                    wanted[key(x, y)] = back
                    painted[key(min(x, x2), y)] = true
                end
            end
        end
    end

    -- The bottom of a pit next to a place, or nothing. Its walls, its spikes and the ground right below them belong to it.
    local function findPit(map, letter, x, y)
        local at = terrain.reader(model, map.get)
        for _, line in ipairs({ y + 1, y + 2, y, y + 3, model.floors[letter].tall and y + 4 or nil }) do
            for i = x - 1, x + 2 do
                if at(i, line) == letter and model.open[at(i, line - 1)] then return line - 1 end
            end
        end
    end

    -- Spikes and other things at the bottom of a pit. On a floor between two walls they cover all of it, elsewhere they make a pit.
    local function markPit(map, wanted, painted, letter, x1, x2, y)
        local at, main, base, open = terrain.reader(model, map.get), model.main, model.base, model.open
        local kind = model.floors[letter]
        local function now(x, y) return wanted[key(x, y)] or at(x, y) end
        local function isFloor(x, y) return base[now(x, y)] == main and open[now(x, y - 1)] end
        local blocked = isBlocked(map)
        -- Does something stand on tiles of a floor that can't stand in spikes?
        local function isBuiltOn(from, to)
            for i = from, to do
                for j = y - 1, y do
                    local tile = map.get(i, j)
                    local line = lineOf[tile] and lineOf[tile].line or footOf[tile] and footOf[tile].line
                    if line and (line.spans or line.across) then return true end
                    if not line and blocked(i, j) then
                        local _, stamp = findStamp(map, i, j)
                        if not (stamp and stamp.brush and stamp.brush.settle) then return true end
                    end
                end
            end
            return false
        end
        for x = x1, x2 do
            local tile = map.get(x, y)
            local row = y
            -- Is there a pit next to this place, with its bottom in `line`?
            local function goesOn(line)
                for i = x - 1, x + 2 do
                    if now(i, line) == letter and open[now(i, line - 1)] then return true end
                end
                return false
            end
            local isOpen = isFloor(x, y + 1) and isFloor(x + 1, y + 1)
            local isDone = isOpen and now(x, y + 1) == letter and now(x + 1, y + 1) == letter
                or open[now(x, y + 1)] and open[now(x + 1, y + 1)] and now(x, y + 2) == letter and now(x + 1, y + 2) == letter
            local isTaken = blocked(x, y)
            if tile ~= wmOUTOFBOUND and not isDone and not isTaken and isAllowed(map.plane, x, y) then
                local isAbove = open[now(x, y)] and open[now(x + 1, y)]
                if goesOn(y + 1) then
                    row = y
                elseif isAbove and goesOn(y + 2) then
                    row = y + 1
                elseif isAbove and kind.tall and goesOn(y + 3) then
                    row = y + 2
                elseif isOpen then
                    local left, right = x, x + 1
                    while left > 0 and isFloor(left - 1, y + 1) do left = left - 1 end
                    while right < map.width and isFloor(right + 1, y + 1) do right = right + 1 end
                    if (left == 0 or base[now(left - 1, y + 1)] == main)
                        and (right == map.width or base[now(right + 1, y + 1)] == main) and not isBuiltOn(left - 1, right) then
                        for i = left, right do wanted[key(i, y + 1)] = letter end
                        isDone = true
                    else
                        row = y + (kind.tall and 2 or 1)
                    end
                end
                if row > y and isBuiltOn(x - 1, x + 1) then isDone = true end -- a pit would take its ground
                if not isDone then
                    painted[key(x, row)] = true
                    local back = AIR
                    for i = x, x + 1 do
                        for line = row, row - 2, -1 do
                            if back == AIR and open[now(i, line)] then back = now(i, line) end
                        end
                    end
                    for i = x, x + 1 do
                        for line = row - HEADROOM + 1, row do
                            if not open[now(i, line)] then wanted[key(i, line)] = back end
                        end
                        wanted[key(i, row + 1)] = letter
                    end
                    for i = x - 1, x + 2 do
                        for depth = 1, kind.depth or 1 do
                            if now(i, row + 1 + depth) == AIR then wanted[key(i, row + 1 + depth)] = main end
                        end
                    end
                    for side = -1, 1, 2 do
                        local wall = side < 0 and x - 1 or x + 2
                        if now(wall, row + 1) == letter and open[now(wall, row)] then
                            wall = nil -- the pit goes on
                        elseif now(wall + side, row + 1) == letter and open[now(wall + side, row)]
                            and open[now(wall, row - (kind.tall and 2 or 1))] then
                            -- Only a thin and low wall between two pits.
                            for line = row - (kind.tall and 1 or 0), row do wanted[key(wall, line)] = back end
                            wanted[key(wall, row + 1)] = letter
                        else
                            for line = row - (kind.tall and 1 or 0), row + 1 do wanted[key(wall, line)] = main end
                        end
                    end
                end
            end
        end
    end

    local function lineFits(map, at, line, x, y)
        return findVariant(line, at, x, y) ~= nil and (not line.ground or isOnFloor(map, x, y))
    end

    -- Paints a line on tiles x1, y1 to x2, y2 where there's nothing but its background. Returns a function that tells if any of it is
    -- still there: when something else had to take its place, nothing should change.
    local function paintLine(map, line, x1, y1, x2, y2)
        local at = terrain.reader(model, map.get)
        local wanted, painted, cells = {}, {}, {}
        for y = y1, y2 do
            for x = x1, x2 do
                local tile = map.get(x, y)
                local cellY = y
                -- What stands on the ground, stands on it also when the ground was clicked.
                if line.foot and (line.foot[tile] or footOf[tile]) and y1 == y2 then
                    cellY = y - 1
                    tile = map.get(x, cellY)
                end
                -- What lies on the floor gets there also when the floor was clicked, or a place above it.
                if line.ground and y == y2 then
                    for row = y1 == y2 and y - 1 or y, y1 == y2 and y + REACH or y do
                        if isOnFloor(map, x, row) then
                            cellY = row
                            tile = map.get(x, row)
                            break
                        elseif not model.open[at(x, row + 1)] or not model.open[at(x + 1, row + 1)] then
                            break
                        end
                    end
                end
                -- What belongs to an edge, like the surface of a river, gets there also when it was painted nearby.
                if line.edge and y1 == y2 then
                    for _, step in ipairs({ 0, 1, -1, 2, -2 }) do
                        if line.variants[terrain.cornersOf(at, x, y + step)] then
                            cellY = y + step
                            tile = map.get(x, cellY)
                            break
                        end
                    end
                end
                if line.spans then
                    local top, bottom = findSpan(map, line, x, y)
                    if top and y == y1 and isAllowed(map.plane, x, y) then
                        for row = top, bottom do
                            if not lineOf[map.get(x, row)] then
                                painted[key(x, row)] = true
                                cells[#cells + 1] = { x, row, findVariant(line, at, x, row) }
                            end
                        end
                    end
                    tile = wmOUTOFBOUND -- all of it is done
                end
                local own, letter = lineOf[tile], thingOf[tile]
                local fits = tile ~= wmOUTOFBOUND and not stampsWith[tile] and not (own and own.line == line)
                    and not footOf[tile] and isAllowed(map.plane, x, cellY) and (not line.ground or isOnFloor(map, x, cellY))
                    and (not letter or things.yields and things.yields:find(letter, 1, true))
                if line.avoids and line.avoids:find(letterAt(map, x, cellY), 1, true) then fits = false end
                letter = findVariant(line, at, x, cellY)
                fits = fits and letter
                if fits and #letter == 4 then
                    painted[key(x, cellY)] = true
                    cells[#cells + 1] = { x, cellY, letter }
                elseif fits then
                    local k = key(x, cellY)
                    painted[k] = true
                    cells[#cells + 1] = { x, cellY, letter }
                    for i = 1, 4 do
                        local cornerX, cornerY = x + AROUND[i][1], cellY + AROUND[i][2]
                        if at(cornerX, cornerY) ~= letter then wanted[key(cornerX, cornerY)] = letter end
                    end
                end
            end
        end
        local function isThere()
            for _, cell in ipairs(cells) do
                local own = lineOf[map.get(cell[1], cell[2])]
                if own and own.line == line then return true end
            end
            return false
        end
        if #cells == 0 then return isThere end
        change(map, wanted, painted)
        for _, cell in ipairs(cells) do
            local variant = line.variants[cell[3]]
            map.set(cell[1], cell[2], variant.middle[terrain.chance(cell[1], cell[2], #variant.middle)])
        end
        finishLines(map, true)
        return isThere
    end

    -- Is it a tile to stand on, with nothing above?
    local function isGround(map, at, x, y)
        return map.get(x, y) ~= wmOUTOFBOUND and model.open[at(x, y)] and model.open[at(x + 1, y)]
            and model.base[at(x, y + 1)] == model.main and model.base[at(x + 1, y + 1)] == model.main
    end

    -- The first row from here down where there's anything, when it's near, or not further than `far`.
    local function fall(map, x, y, far)
        for row = y, y + (far or REACH) do if map.get(x, row) ~= wmEMPTY then return row end end
        return y
    end

    -- What was put in the air falls to the ground when it's near: returns the last row above it. It goes through things with one
    -- of the letters.
    local function findGround(map, x, y, letters)
        local at = terrain.reader(model, map.get)
        local behind = at(x, y + 1) -- the air, or a wall in the background
        for row = y, y + REACH do
            if isGround(map, at, x, row + 1) then return row end
            local below = map.get(x, row + 1)
            local isThing = letters and thingOf[below] and letters:find(thingOf[below], 1, true)
            if below ~= wmEMPTY and not isThing and not stampsWith[below] and not (behind ~= AIR and model.plain[below])
                or at(x, row + 2) ~= behind or at(x + 1, row + 2) ~= behind then
                return
            end
        end
    end

    -- Puts a picture on the map. Where its tiles have corners of the terrain, the terrain follows. `ground` is the material that
    -- has to be below.
    local function placeStamp(map, stamp, left, top, ground, sink)
        left, top = max(0, min(map.width - stamp.width, left)), max(0, min(map.height - stamp.height, top))
        if stamp.width > map.width or stamp.height > map.height then return end
        local wanted, painted = {}, {}
        if ground then
            local surface, at, depth = top + stamp.height + 1 - (sink or 0), terrain.reader(model, map.get), 0
            for x = left, left + stamp.width do
                wanted[key(x, surface)] = ground
                wanted[key(x, surface - 1)] = AIR
                for row = 1, 2 do
                    local kind = model.floors[at(x, surface + row)]
                    if kind and kind.walls and model.open[at(x, surface + row - 1)] then depth = max(depth, row) end
                end
            end
            -- Right above spikes it's an island, not a rock in the air.
            for x = left, left + stamp.width do
                for row = 1, depth do wanted[key(x, surface + row)] = model.main end
            end
        end
        for _, cell in ipairs(stamp) do
            local x, y = left + cell[1], top + cell[2]
            if map.get(x, y) ~= wmOUTOFBOUND then
                painted[key(x, y)] = true
                local corners = cell[3] ~= wmEMPTY and model.corners[cell[3]] or "...."
                for i = 1, 4 do
                    local letter, k = corners:sub(i, i), key(x + AROUND[i][1], y + AROUND[i][2])
                    if letter ~= "?" and (not wanted[k] or wanted[k] == AIR) then wanted[k] = letter end
                end
            end
        end
        change(map, wanted, painted, false, false, true)
        for _, cell in ipairs(stamp) do map.set(left + cell[1], top + cell[2], cell[3]) end
        finishLines(map)
    end

    -- Is there nothing but the terrain in this place?
    local function isEmpty(map, x, y)
        local tile = map.get(x, y)
        return tile == wmEMPTY or tile ~= wmOUTOFBOUND and model.plain[tile] ~= nil
    end

    -- Is there room for a picture, and does the terrain already have the shape that it needs? Tips of spikes need room too, unless it's
    -- a picture that can stand in them.
    local function checkPlace(map, at, stamp, left, top)
        local exact, fits = true, true
        local isOver = stamp.brush and stamp.brush.ground
        for _, cell in ipairs(stamp) do
            local x, y = left + cell[1], top + cell[2]
            if not isEmpty(map, x, y) or cell.own and not isOver and model.tips[map.get(x, y)] then return false, false end
            local corners = cell[3] ~= wmEMPTY and model.corners[cell[3]] or "...."
            for i = 1, 4 do
                local letter, own = corners:sub(i, i), at(x + AROUND[i][1], y + AROUND[i][2])
                -- What belongs to a floor can't be where grass, spikes or a lake lie on it.
                if i > 2 and model.floors[own] and letter == model.main and corners:sub(1, 2) == ".." then exact = false end
                if letter ~= "?" and model.base[letter] ~= model.base[own] then
                    exact = false
                    if cell.own and model.open[letter] and not model.open[own] then fits = false end
                end
            end
        end
        return fits, fits and exact
    end

    -- The nearest place where a picture fits without any change to the terrain, and isRight(left, top) is true if it's there. What
    -- is only moved stays in its columns. When one of `brush` is already in such a place, returns only its distance, as the third value.
    local function findPlace(map, stamp, left, top, inColumns, isRight, brush)
        local at = terrain.reader(model, map.get)
        local bestX, bestY, least, leastOwn, isFirst
        local wide = inColumns and 0 or SNAP
        local function isOwn(x, y)
            local thereX, thereY = findOwn(map, x + stamp[1][1], y + stamp[1][2], brush)
            return thereX == x and thereY == y
        end
        for dy = -SNAP, SNAP do
            for dx = -wide, wide do
                local far = math.abs(dx) + math.abs(dy) + (dx ~= 0 and 0.5 or 0)
                if not least or far < least then
                    local _, exact = checkPlace(map, at, stamp, left + dx, top + dy)
                    if exact and (not isRight or isRight(left + dx, top + dy)) then bestX, bestY, least = left + dx, top + dy, far end
                end
                if brush and (not leastOwn or far < leastOwn) and isOwn(left + dx, top + dy) then
                    leastOwn, isFirst = far, not least or far < least
                end
            end
        end
        if leastOwn and (not least or leastOwn < least or leastOwn == least and isFirst) then return nil, nil, leastOwn end
        return bestX, bestY
    end

    -- The nearest place where a new picture doesn't dig into a rock and has room for its ground above spikes. It only takes the place of
    -- another thing when one was clicked (`isOver`).
    local function findRoom(map, brush, stamp, left, top, isOver)
        local at, walls = terrain.reader(model, map.get), things and things.walls or ""
        local function countTaken(newLeft, newTop)
            local taken = 0
            for _, cell in ipairs(stamp) do
                local x, y = newLeft + cell[1], newTop + cell[2]
                if not isEmpty(map, x, y) then taken = 1 end
                if walls:find(letterAt(map, x, y), 1, true) then return end
                local corners = cell.own and (cell[3] ~= wmEMPTY and model.corners[cell[3]] or "....") or ""
                for i = 1, #corners do
                    if model.open[corners:sub(i, i)] and not model.open[at(x + AROUND[i][1], y + AROUND[i][2])] then return end
                end
                if not brush.ground and model.tips[map.get(x, y)] then return end
            end
            return not isInSpikes(at, brush, stamp, newLeft, newTop) and taken or nil
        end
        local bestX, bestY, least
        for dy = -SNAP, SNAP do
            for dx = -SNAP, SNAP do
                local far = math.abs(dx) + math.abs(dy) + (dx ~= 0 and 0.5 or 0)
                local x, y = left + dx, top + dy
                if (not least or far < least) and x >= 0 and y >= 0 and x + stamp.width <= map.width and y + stamp.height <= map.height then
                    local taken = countTaken(x, y)
                    if taken and (taken == 0 or isOver) then bestX, bestY, least = x, y, far end
                end
            end
        end
        return bestX, bestY
    end

    tools.key, tools.split, tools.AIR, tools.AROUND = key, split, AIR, AROUND
    tools.isEmpty, tools.checkPlace, tools.findPlace, tools.windows = isEmpty, checkPlace, findPlace, windows
    tools.change, tools.finishLines, tools.findStamp, tools.isAllowed = change, finishLines, findStamp, isAllowed
    tools.findGround, tools.isGround, tools.fall = findGround, isGround, fall
    tools.markFill, tools.markEmpty, tools.placeStamp, tools.paintLine = markFill, markEmpty, placeStamp, paintLine
    tools.markPit, tools.plain, tools.canStand, tools.canCover = markPit, plain, canStand, canCover
    tools.lineOf, tools.footOf, tools.lineFits, tools.brushes, tools.things = lineOf, footOf, lineFits, level.brushes, things
    tools.objects = level.objects
    -- Does an object from this place belong to a tile, as `objects` tell?
    function tools.isOfTile(map, imageSet, objectX, objectY)
        for _, one in ipairs(level.objects or {}) do
            local near = one.near or EXACT
            local x, y = floor((objectX - one.x + near) / 64), floor((objectY - one.y + near) / 64)
            local isThere = objectX - one.x - x * 64 <= near and objectY - one.y - y * 64 <= near
            if isThere and findImageSet(one, map.get, x, y) == imageSet then return true end
        end
        return false
    end
    function tools.isPlain(tile) return tile == wmEMPTY or tile == wmOUTOFBOUND or model.plain[tile] ~= nil end
    function tools.open(plane)
        learn()
        local map = open(plane)
        terrain.setSize(model, map.width, map.height)
        return map
    end
    tools.model = function() return model end
    tools.reader = function(map) return terrain.reader(model, map.get) end
    -- The fewest tiles that a line has, with both its ends.
    function tools.shortest(line)
        local least
        for _, variant in pairs(line.variants) do least = min(least or 99, #variant.first + #variant.last) end
        return max(1, line.shortest or 1, least)
    end
    -- Puts all changes on the real map, if there's a tile for every place and `isRight` returns true. Otherwise the map stays as
    -- it was, because half of a change would be worse than none. With `asIs` nothing is checked.
    function tools.close(map, isRight, asIs)
        if not asIs and not settle(map) or isRight and not isRight() then return false end
        local left, top, right, bottom = map.place()
        if left and level.objects then updateObjects(level.objects, map, left, top, right, bottom) end
        return true
    end
    tools.cornersOf, tools.chance, tools.letter = terrain.cornersOf, terrain.chance, letterAt
    tools.isVariant, tools.isInWall, tools.isAsBefore = isVariant, isInWall, isAsBefore
    -- Empties tiles for something new, with edges of what was cut around.
    function tools.clear(map, wanted, painted)
        if not next(painted) then return end
        local at = terrain.reader(model, map.get)
        for k in pairs(painted) do
            local x, y = split(k)
            for i = 1, 4 do
                local cornerX, cornerY = x + AROUND[i][1], y + AROUND[i][2]
                if at(cornerX, cornerY) ~= AIR then wanted[key(cornerX, cornerY)] = AIR end
            end
        end
        change(map, wanted, painted)
    end
    -- Where to paint a row of things: parts of x1 to x2 that fit, longer if needed. `letters` are what they join with.
    function tools.rows(map, x1, x2, y, letters, shortest, fits)
        local list = {}
        local function isSame(x)
            local letter = tools.letter(map, x, y)
            return letter ~= AIR and letter ~= "#" and letters:find(letter, 1, true) ~= nil
        end
        local x = x1
        while x <= x2 do
            if fits(x) and not isSame(x) then
                local from, to = x, x
                while to < x2 and fits(to + 1) and not isSame(to + 1) do to = to + 1 end
                x = to + 1
                local left, right = from, to
                while isSame(left - 1) do left = left - 1 end
                while isSame(right + 1) do right = right + 1 end
                while right - left + 1 < shortest and right == to and fits(to + 1) do
                    right, to = right + 1, to + 1
                    while isSame(right + 1) do right = right + 1 end
                end
                while right - left + 1 < shortest and left == from and fits(from - 1) do
                    left, from = left - 1, from - 1
                    while isSame(left - 1) do left = left - 1 end
                end
                if right - left + 1 >= shortest then list[#list + 1] = { from, to } end
            else
                x = x + 1
            end
        end
        return list
    end
    -- Removes all of a thing whose letters are in `things.whole`, or only what is above and below.
    function tools.removeWhole(map, x, y, isColumn)
        local wanted, painted = {}, {}
        markWhole(map, x, y, wanted, painted, isColumn)
        if next(painted) then change(map, wanted, painted) end
    end
    -- The tile is one of those that go with what is behind.
    function tools.put(map, x, y, letter)
        local list, corners = things.letters[letter], terrain.cornersOf(terrain.reader(model, map.get), x, y)
        local new = list[1]
        for _, tile in ipairs(list) do
            if model.corners[tile] == corners then
                new = tile
                break
            end
        end
        map.set(x, y, new)
    end
    -- Removes things with one of the letters, and whatever can't be there without them.
    function tools.remove(map, x1, y1, x2, y2, letters)
        local painted = {}
        for y = y1, y2 do
            for x = x1, x2 do
                local letter = thingOf[map.get(x, y)]
                if letter and letters:find(letter, 1, true) then painted[key(x, y)] = true end
            end
        end
        change(map, {}, painted, true)
        finishLines(map)
    end

    -- Lets the level draw things around in another way before a change. Where nothing changes, they stay as they are.
    local function prepare(map, x1, y1, x2, y2)
        if not things or not things.prepare then return end
        things.prepare(tools, map, x1 - NEARBY, y1 - NEARBY, x2 + NEARBY, y2 + NEARBY)
        finishLines(map)
        map.accept()
    end

    -- When what is left would have no tiles, nothing can change in a place alone. Then more of what is around goes with it, but not
    -- if a house would fall because of that.
    local stroke -- { plane, x, y, mode }: a tile that the last use of the eraser has changed, and what `uncover` was doing then
    local function erase(plane, x1, y1, x2, y2, isArea)
        local isBegun = stroke and wmGetTileBefore and stroke[1] == plane
            and wmGetTileBefore(plane, stroke[2], stroke[3]) ~= wmGetTile(plane, stroke[2], stroke[3])
        local mode = isBegun and stroke[4] or nil
        local list = {} -- what this use of the eraser hasn't changed yet
        for y = y1, y2 do
            for x = x1, x2 do
                local tile = wmGetTile(plane, x, y)
                if tile ~= wmEMPTY and tile ~= wmOUTOFBOUND and (wmGetTileBefore or wmGetTile)(plane, x, y) == tile then
                    list[#list + 1] = { x, y }
                end
            end
        end
        local first, isBehind = terrain.reader(model, function(x, y) return wmGetTile(plane, x, y) end), false
        local function lettersOf(at, x, y) return single and at(x, y) or terrain.cornersOf(at, x, y) end
        -- In a sea without a bottom nothing can be finished, and sometimes in one without banks. Only what was clicked goes there.
        local bare, sea, isBottomless = terrain.bare(model, first), {}, #list > 0
        for _, place in ipairs(list) do
            local found = {}
            for i = 1, 4 do
                local x, y = place[1] + AROUND[i][1], place[2] + AROUND[i][2]
                if first(x, y) ~= AIR and model.whole:find(first(x, y), 1, true) then found[bare(x, y)] = true end
            end
            if found.under or found.beside then sea[#sea + 1] = place end
            isBottomless = isBottomless and found.under
        end
        local function drain()
            local map = tools.open(plane)
            for _, place in ipairs(sea) do map.set(place[1], place[2], wmEMPTY) end
            return tools.close(map, nil, true)
        end
        if isBottomless then return drain() end
        for try = 0, #list > 0 and 2 * FAR + 1 or 0 do
            -- When what is behind a rock can't be there, the second round only makes a hole.
            local far, isHole = try % (FAR + 1), try > FAR
            if isHole and (isArea or mode or not isBehind) then break end
            local map, wanted, painted = tools.open(plane), {}, {}
            map.erasing, map.isArea = true, isArea
            prepare(map, x1 - far, y1 - far, x2 + far, y2 + far)
            local gone, now, isHeld, isFront, isWhole = {}, nil, false, false, false
            if isArea then
                markEmpty(map, wanted, painted, x1, y1, x2, y2)
            elseif far > 0 then
                markEmpty(map, wanted, painted, x1 - far, y1 - far, x2 + far, y2 + far, gone)
            else
                isFront, isWhole = markErased(map, wanted, painted, x1, y1, x2, y2, gone)
            end
            if not isArea and not isHole then now, isHeld = uncover(map, wanted, painted, gone, mode, isFront) end
            isBehind = isBehind or now == "behind"
            -- A sea goes as a whole, so a stroke that began with something else leaves it.
            for k in pairs(isBegun and next(model.flat) and wanted or {}) do
                if model.flat[first(split(k))] then wanted[k] = nil end
            end
            change(map, wanted, painted, true)
            finishLines(map)
            local isDone = tools.close(map, function()
                local count, isAny = 0, #list == 0 or isWhole
                for k in pairs((far > 0 or isHole) and map.touched or {}) do
                    local x, y = split(k)
                    if map.get(x, y) ~= map.original(x, y) then count = count + 1 end
                end
                -- A tile may stay when it's only now what it looks like, such as the wall of a cave in the middle of a rock.
                local at, old = terrain.reader(model, map.get), terrain.reader(model, map.original)
                for _, place in ipairs(list) do
                    local x, y = place[1], place[2]
                    isAny = isAny or map.get(x, y) ~= map.original(x, y) or lettersOf(at, x, y) ~= lettersOf(old, x, y)
                end
                local more = isHole and 4 or 2 * far + 4
                return isAny and count <= (x2 - x1 + more) * (y2 - y1 + more)
            end)
            if isDone then
                for k in pairs(wmGetTileBefore and map.touched or {}) do
                    local x, y = split(k)
                    if map.get(x, y) ~= wmGetTileBefore(plane, x, y) then stroke = { plane, x, y, now or mode } end
                end
            end
            if isDone or isHeld then return end
        end
        if #sea > 0 then drain() end
    end

    local brushes = {}
    for _, brush in ipairs(level.brushes) do brushes[#brushes + 1] = brush end
    brushes[#brushes + 1] = { name = "Eraser", name_PL = "Gumka", icon = level.brushes[1].icon, erase = true }

    -- What is being drawn while the button is down: { number, plane, brush = whose stroke it is, x, y = where the button went down,
    -- mouseX, mouseY = where the mouse is now, tiles = { [key] = what was there before }, isLine = all places come at once,
    -- isBegun = is any of it there, way = { { x, y } }: where the mouse was since the last change, places = { { x1, y1, x2, y2,
    -- x = where the mouse was, y } }: what has to be filled, new = the same for what wasn't tried yet, part = { places, tiles }: what
    -- was filled when not all of it was possible }.
    local drawn
    for _, brush in ipairs(brushes) do
        local entry = {
            name = brush.name, name_PL = brush.name_PL, icon = brush.icon, layer = level.layer or "ACTION", eraser = brush.erase,
        }
        local isStamp, size = brush.stamp ~= nil, nil
        local stamps, step = {}, brush.step
        if isStamp then
            local list = type(brush.stamp[1][1]) == "table" and brush.stamp or { brush.stamp }
            for i, rows in ipairs(list) do stamps[i] = readStamp(rows) end
            brush.pictures = stamps
            step = { stamps[1].width, stamps[1].height }
        end
        -- What a stroke does, see brush/README.md.
        local drag = brush.drag or (brush.fill or brush.erase) and "paint" or (step or brush.line and brush.line.spans) and "move"
            or brush.line and (brush.line.across and "row" or "column") or "area"
        entry.drag = drag
        if drag == "paint" then entry.step = step end
        step = step or { 1, 1 }

        if brush.sizes or brush.fill or brush.erase then
            function entry.settings()
                size = wmAddSetting(wmSlider, wmGetLangCode() == "PL" and "Rozmiar" or "Size", 1, SIZES)
            end
        end

        -- Is there a new thing with one of these letters?
        local function isDrawn(map, letters)
            for k in pairs(map.touched) do
                local letter = thingOf[map.get(split(k))]
                if letter and letters:find(letter, 1, true) and thingOf[map.original(split(k))] ~= letter then return true end
            end
            return false
        end

        -- Is any of the ground there in the end? It may have gone a little aside. When not, there's no room for it, and nothing changes.
        local function isFilled(map, fill, x, y, x2, y2)
            local at, before, base = terrain.reader(model, map.get), terrain.reader(model, map.original), model.base
            for j = y - ASIDE, y2 + 1 + ASIDE do
                for i = x - ASIDE, x2 + 1 + ASIDE do
                    local isInside = i >= x and i <= x2 + 1 and j >= y and j <= y2 + 1
                    if base[at(i, j)] == base[fill] and (isInside or base[before(i, j)] ~= base[fill]) then return true end
                end
            end
            return false
        end

        -- What it makes: letters, or a function that knows it. Other brushes have a line, pictures, a material or `find`.
        local own = brush.own
        for _, kind in ipairs(things and things.structures or {}) do
            if not own and kind.brush == brush.name then own = kind.letters end
        end
        own = own or brush.letters

        -- Was it there before the stroke, in nearly all columns from x to x2? Then the map goes back to that, and nothing has to change.
        local function isHere(plane, stroke, x, y, x2, y2, isClick, isKnown)
            local map, base, isFirst = tools.open(plane), model.base, next(stroke.tiles) == nil
            map.rewind(stroke.tiles)
            local top, bottom = y - 1, y2 + 1
            for k in pairs(isClick and {} or stroke.tiles) do -- what the stroke has built so far may have fallen, too
                local _, row = split(k)
                top, bottom = min(top, row), max(bottom, row)
            end
            local at = terrain.reader(model, map.get)
            local function isOwn(i, j)
                local line, letter = lineOf[map.get(i, j)], letterAt(map, i, j)
                if type(own) == "string" then return own:find(letter, 1, true) ~= nil elseif own then return own(tools, map, i, j) end
                return brush.line and line and line.line == brush.line or isStamp and findOwn(map, i, j, brush) ~= nil
                    or brush.fill and (base[at(i, j)] == base[brush.fill] or base[at(i + 1, j)] == base[brush.fill])
                    or brush.find and brush.find(tools, map, i, j) ~= nil
            end
            -- What goes to the nearest place where it fits is there, too, when one is beside the mouse.
            local count, aside = 0, brush.place and drag == "move" and 3 or 0
            for i = x, x2 do
                local isAny = isKnown or brush.pit and findPit(map, brush.pit, i, y2) ~= nil
                for column = i - aside, i + aside do
                    local first, last = top, bottom
                    if isFirst or isClick then -- it may have fallen to the ground, or into it
                        first, last = min(top, y - 2), max(bottom, fall(map, column, y2, brush.falls) + 3)
                    end
                    for j = first, last do isAny = isAny or isOwn(column, j) end
                end
                if isAny then count = count + 1 end
            end
            if count * 4 < (x2 - x + 1) * 3 then return false end
            if not (isFirst or isClick or isKnown) then
                -- The stroke has built something, so it only goes back to an old thing that covers all of it.
                if count < x2 - x + 1 then return false end
                for j = y, drag == "column" and y2 or y - 1 do
                    local isAny = false
                    for i = x, x2 do isAny = isAny or isOwn(i, j) end
                    if not isAny then return false end
                end
            end
            if not isFirst then
                tools.close(map, nil, true)
                stroke.tiles = {}
            end
            return true
        end

        -- With x2 and y2 fills an area, otherwise paints under the cursor. In a `stroke` it goes back to what was there before that one.
        -- What was there before is added to the list `tiles`, if there's one. Returns true when it was possible.
        local function use(plane, x, y, x2, y2, removing, stroke, tiles)
            local map = tools.open(plane)
            if stroke then
                map.rewind(stroke.tiles)
                map.press = { stroke.x, stroke.y } -- what it goes on with is next to where the button went down
                if x2 then x, y, x2, y2 = max(0, x), max(0, y), min(x2, map.width - 1), min(y2, map.height - 1) end
            end
            map.erasing = brush.erase or removing -- so that what's left doesn't grow back
            local isArea = x2 ~= nil
            map.isArea = isArea
            if not isArea then
                local n = size and wmGetSettingValue(size) or 1
                x, y = x - floor((n - 1) / 2), y - floor((n - 1) / 2)
                x2, y2 = x + n - 1, y + n - 1
            end
            local wanted, painted, isRight, isThere, area = {}, {}, nil, false, { x, y, x2, y2, isClick = not isArea }
            if brush.erase then return erase(plane, x, y, x2, y2, isArea) end
            prepare(map, x, y, x2, y2)
            if brush.place then
                -- What is drawn in a row or a column goes on with what is near, like after a click.
                local isLong = stroke ~= nil and (drag == "row" or drag == "column")
                local isWhole = brush.place(tools, map, x, y, x2, y2, removing, isArea and not isLong)
                if isWhole == false then return stroke ~= nil and isHere(plane, stroke, x, y, x2, y2, not isArea) end
                isThere = isWhole == true
                if brush.letters and not removing then function isRight() return isDrawn(map, brush.letters) end end
            elseif isStamp and removing then
                for j = y, y2 do
                    for i = x, x2 do
                        for _, k in ipairs(findStamp(map, i, j, brush) or {}) do painted[k] = true end
                        if #stamps[1] == 1 and map.get(i, j) == stamps[1][1][3] then painted[key(i, j)] = true end
                    end
                end
                change(map, wanted, painted, true)
                finishLines(map)
            elseif isStamp then
                local width, height, isExact = stamps[1].width, stamps[1].height, false
                local function findStand(stamp, left, top)
                    local function stands(i, j) return canStand(map, brush, stamp, i, j) end
                    return findPlace(map, stamp, left, top, false, brush.ground and stands, not isArea and brush)
                end
                local columns, lines = 1, 1
                if isArea then
                    -- Single tiles fill the area, bigger pictures stand in a row wherever they fit.
                    columns, lines = max(1, floor((x2 - x + 1) / width)), max(1, floor((y2 - y + 1) / height))
                    local isRow, count = width > 1 or height > 1, 0
                    local row = brush.hangs and y or y2 - height + 1
                    for column = 1, isRow and columns or 0 do
                        local left = x + (column - 1) * width
                        local stamp = stamps[terrain.chance(left, row, #stamps)]
                        local exactX, exactY = findStand(stamp, left, row)
                        if exactX and exactX >= x and exactX + width - 1 <= x2 and isAllowedAll(plane, stamp, exactX, exactY) then
                            placeStamp(map, stamp, exactX, exactY, model.floors[brush.ground] and brush.ground, brush.sink)
                            count = count + 1
                        end
                    end
                    if count > 0 then
                        lines = 0
                    elseif isRow then
                        -- Otherwise it's like a click in the middle.
                        x, y = x + floor((columns * width - 1) / 2), brush.hangs and y or y2
                        x2, y2, isArea = x, y, false
                    end
                end
                if not isArea and findOwn(map, x2, y2, brush) then
                    lines, isThere = 0, true
                elseif not isArea and lines > 0 then
                    columns, lines = 1, 1
                    -- The middle of the bottom row is under the cursor, because most of them stand on something.
                    x = x - floor((width - 1) / 2)
                    if not brush.hangs then
                        local at = terrain.reader(model, map.get)
                        local cursor = x2
                        if at(cursor, y) == AIR and at(cursor + 1, y) == AIR and at(cursor, y + 1) ~= AIR
                            and at(cursor + 1, y + 1) ~= AIR and not brush.inside then
                            y = y - 1
                        end
                        if brush.ground then
                            local row = findGround(map, cursor, y)
                            isThere = not row and findOwn(map, cursor, fall(map, cursor, y), brush) ~= nil -- it would fall on one
                            y = (row or y) + (brush.sink or 0)
                        end
                        y = y - height + 1
                    end
                    local stamp = stamps[terrain.chance(x, y, #stamps)]
                    local exactX, exactY, isOld = findStand(stamp, x, y)
                    isThere = isThere or isOld ~= nil
                    if isThere then
                        lines = 0
                    elseif exactX then
                        x, y, isExact = exactX, exactY, true
                    elseif brush.exact then
                        lines = 0
                    else
                        x, y = findRoom(map, brush, stamp, x, y, letterAt(map, x2, y2) ~= AIR and letterAt(map, x2, y2) ~= "#")
                        if not x then lines = 0 end
                        -- From there it falls, too, for example when a ceiling was clicked.
                        local row = x and brush.ground and findGround(map, x + floor((width - 1) / 2), y + height - 1)
                        if row then exactX, exactY = findStand(stamp, x, row + (brush.sink or 0) - height + 1) end
                        if exactX then x, y, isExact = exactX, exactY, true end
                    end
                end
                -- A picture that something else has covered in the end wasn't painted, and then nothing changes.
                local placed = {}
                function isRight()
                    for _, place in ipairs(placed) do
                        local count = 0
                        for _, cell in ipairs(place[1]) do
                            if cell.own and map.get(place[2] + cell[1], place[3] + cell[2]) == cell[3] then count = count + 1 end
                        end
                        if count * 2 >= place[1].count then return true end
                    end
                    return isArea or #placed == 0
                end
                for line = 0, lines - 1 do
                    for column = 0, columns - 1 do
                        local left, top = x + column * width, y + line * height
                        local stamp = stamps[terrain.chance(left, top, #stamps)]
                        local fits = isAllowedAll(plane, stamp, left, top)
                        if brush.exact and not isExact then
                            fits = fits and select(2, checkPlace(map, terrain.reader(model, map.get), stamp, left, top))
                        end
                        for _, cell in ipairs(brush.avoids and stamp or {}) do
                            fits = fits and not brush.avoids:find(letterAt(map, left + cell[1], top + cell[2]), 1, true)
                        end
                        if fits then
                            local isCovered = isExact and not model.floors[brush.ground]
                            placeStamp(map, stamp, left, top, line == lines - 1 and not isCovered and brush.ground, brush.sink)
                            placed[#placed + 1] = { stamp, left, top }
                            -- Without its ground it doesn't stay, and then nothing changes.
                            if brush.ground then
                                local isThere = false
                                for _, cell in ipairs(stamp) do
                                    isThere = isThere or cell.own and findStamp(map, left + cell[1], top + cell[2], brush) ~= nil
                                end
                                if not isThere then return end
                            end
                        end
                    end
                end
            elseif brush.line and removing then
                for j = y, y2 do
                    for i = x, x2 do
                        local own = lineOf[map.get(i, j)]
                        if own and own.line == brush.line then painted[key(i, j)] = true end
                    end
                end
                map.erasing = true
                change(map, wanted, painted, true)
                finishLines(map)
            elseif brush.line then
                isRight = paintLine(map, brush.line, x, y, x2, y2)
            elseif brush.pit and removing then
                local at, main = terrain.reader(model, map.get), model.main
                for j = y, y2 + 1 do
                    for i = x, x2 + 1 do
                        if at(i, j) == brush.pit then
                            local from, to = i, i
                            while from > 0 and at(from - 1, j) == brush.pit do from = from - 1 end
                            while to < model.right and at(to + 1, j) == brush.pit do to = to + 1 end
                            for column = from, to do wanted[key(column, j)] = main end
                        end
                    end
                end
                change(map, wanted, painted)
                finishLines(map)
            elseif brush.pit then
                if isArea and y2 > y and not stroke then y2 = y2 - 1 end
                -- It goes on with a pit that is near or in its way, also when the mouse isn't quite in its row.
                local press = map.press or { x, y }
                local row = (stroke or not isArea) and findPit(map, brush.pit, press[1], press[2])
                for i = x, isArea and not row and x2 or x - 1 do row = row or findPit(map, brush.pit, i, y2) end
                if row and y2 <= row + 1 then
                    y, y2 = min(y, row), row
                elseif row then
                    -- It gets deeper, so its walls go on.
                    for _, column in ipairs({ x - 1, x2 + 2 }) do
                        for line = row + 1, y2 do
                            if terrain.reader(model, map.get)(column, line) == AIR then wanted[key(column, line)] = model.main end
                        end
                    end
                end
                if isArea then markOpen(map, wanted, painted, x, y, x2, y2) end
                markPit(map, wanted, painted, brush.pit, x, x2, y2)
                change(map, wanted, painted, false, true)
                finishLines(map)
                local at, isMade = terrain.reader(model, map.get), false
                for i = x, x2 + 1 do
                    for j = y, y2 + 3 do isMade = isMade or at(i, j) == brush.pit end
                end
                if not isMade then return end -- something is in the way
            elseif removing then
                local at, was, base = terrain.reader(model, map.get), readBefore(map), model.base
                local isWhole, gone = model.whole:find(brush.fill, 1, true), {}
                for j = y, y2 do
                    for i = x, x2 do
                        local isDone = isWhole and markColumns(map, at, was, wanted, painted, i, j, true)
                        if isDone then painted[key(i, j)] = true end
                        for n = 1, isDone and 0 or single and 1 or 4 do
                            local cornerX, cornerY = i + AROUND[n][1], j + AROUND[n][2]
                            if base[at(cornerX, cornerY)] == base[brush.fill] then
                                local left = brush.leaves
                                wanted[key(cornerX, cornerY)] = type(left) == "function" and left(at, cornerX, cornerY)
                                    or left or AIR
                                gone[key(cornerX, cornerY)] = not left or nil
                            end
                        end
                    end
                end
                if not isArea then uncover(map, wanted, painted, gone) end
                change(map, wanted, painted, not brush.leaves)
                finishLines(map)
            else
                local isShape, isExact, goesUp = stroke and drag == "paint", isArea, false
                if stroke and not isShape then
                    -- Its edges stay where they were after the click, and the others are under the mouse.
                    local more = size and wmGetSettingValue(size) - 1 or 0
                    local left, top = map.press[1] - floor(more / 2) - 1, map.press[2] - floor(more / 2) - 1
                    local right, bottom = left + more + 2, top + more + 2
                    local x1, y1, toX, toY, isHigher = goOn(map, brush.fill, map.press, x, y, x2, y2, bottom)
                    if x1 then
                        x, y, x2, y2, isExact, goesUp = x1, y1, toX, toY, true, isHigher
                    elseif isArea then
                        map.goesUp = y < top
                        x, y, x2, y2 = min(x, left), min(y, top), max(x2, right), max(y2, bottom)
                    end
                end
                for _, place in ipairs(isShape and stroke.places or { { x, y, x2, y2 } }) do
                    markFill(map, wanted, painted, brush.fill, place[1], place[2], place[3], place[4], isExact and not isShape)
                end
                if brush.digs and not goesUp then markDug(map, wanted, brush.digs) end
                if brush.limit then
                    -- Where it can't be, everything stays as it is.
                    local at = terrain.reader(model, map.get)
                    local function isOut(k) return not brush.limit(at, split(k)) end
                    for k in pairs(painted) do
                        local cellX, cellY = split(k)
                        for i = 1, single and 1 or 4 do
                            if isOut(key(cellX + AROUND[i][1], cellY + AROUND[i][2])) then painted[k] = nil end
                        end
                    end
                    for k in pairs(wanted) do if isOut(k) then wanted[k] = nil end end
                end
                change(map, wanted, painted, false, true)
                putColumnsBack(map, x, y, x2, y2)
                finishLines(map)
                function isRight()
                    for _, place in ipairs(isShape and stroke.places or { { x, y, x2, y2 } }) do
                        if not isFilled(map, brush.fill, place[1], place[2], place[3], place[4]) then return false end
                    end
                    -- An area that it has no room for doesn't make smaller what it goes on with.
                    local at, before, base = terrain.reader(model, map.get), terrain.reader(model, map.original), model.base
                    local isOld = base[brush.fill]
                    local isStroke, count = stroke and not isShape, 0
                    local function isGone(i, j) return base[before(i, j)] == isOld and base[at(i, j)] ~= isOld end
                    for j = y, isStroke and y2 + 1 or y - 1 do
                        for i = x, x2 + 1 do if isGone(i, j) then return false end end
                    end
                    -- A pool doesn't take away another one below it, either.
                    for k in pairs(model.whole:find(brush.fill, 1, true) and map.touched or {}) do
                        local i, j = split(k)
                        for n = 1, 4 do if isGone(i + AROUND[n][1], j + AROUND[n][2]) then return false end end
                    end
                    -- A stroke is there in nearly all of its columns, or it stays as it was before the last move of the mouse.
                    for i = x + 1, isStroke and isArea and x2 or x do
                        local isAny = false
                        for j = y - ASIDE, y2 + 1 + ASIDE do isAny = isAny or base[at(i, j)] == isOld end
                        if isAny then count = count + 1 end
                    end
                    return not (isStroke and isArea) or count * 4 >= (x2 - x) * 3
                end
            end
            if not stroke then
                local isDone = tools.close(map, isRight)
                if isDone and tiles then map.remember(tiles) end
                return isDone
            end
            -- When there's no room for it, it stays as it was before the last move of the mouse.
            local isPainted = drag == "paint"
            local isChanged = isPainted and next(stroke.tiles) == nil
            for k in pairs(map.touched) do isChanged = isChanged or map.get(split(k)) ~= map.original(split(k)) end
            if not isChanged or not tools.close(map, isRight) then
                return not isPainted and isHere(plane, stroke, area[1], area[2], area[3], area[4], area.isClick, isThere)
            end
            map.remember(stroke.tiles)
            if tiles then map.remember(tiles) end
            return true
        end

        -- Everything that a stroke fills is filled at once, as if nothing of it were there yet. Otherwise what had to be added to the
        -- first places, because rock can't be so thin, would stay there. Places where that isn't possible are tried again with the next
        -- ones, until then the others are filled without them. The result is the same when the mouse is so fast that several places come
        -- at once.
        local function fill(plane, new)
            local function join(list, places, from, to)
                local all = {}
                for _, place in ipairs(list) do all[#all + 1] = place end
                for i = from, to do all[#all + 1] = places[i] end
                return all
            end
            local function try(places, tiles)
                local left, top, right, bottom
                for _, place in ipairs(places) do
                    left, top = min(left or place[1], place[1]), min(top or place[2], place[2])
                    right, bottom = max(right or place[3], place[3]), max(bottom or place[4], place[4])
                end
                return use(plane, left, top, right, bottom, false, { x = drawn.x, y = drawn.y, tiles = tiles, places = places }, drawn.tiles)
            end
            local from = 1
            while from <= #new do
                local to = min(#new, from + MANY - #drawn.places)
                local all = join(drawn.places, new, from, to)
                if try(all, drawn.tiles) then
                    drawn.places, drawn.part = all, nil
                else
                    for i = from, to do
                        local part = drawn.part or { places = drawn.places, tiles = drawn.tiles }
                        drawn.places = join(drawn.places, new, i, i)
                        if i < to and try(drawn.places, drawn.tiles) then
                            drawn.part = nil
                        else
                            local places = join(part.places, new, i, i)
                            if drawn.part and try(places, part.tiles) then
                                part.places = places
                            elseif use(plane, new[i].x, new[i].y, nil, nil, false, nil, drawn.tiles) then
                                -- It can be there, but not as one thing with the rest, which belongs to the map from now on.
                                part = { places = {}, tiles = {} }
                            end
                            drawn.part = part
                        end
                    end
                end
                if #drawn.places > MANY then
                    -- The beginning of a long stroke belongs to the map from now on, because all of it would take too long.
                    drawn.places = join({}, drawn.places, #drawn.places - MANY / 4, #drawn.places)
                    drawn.tiles, drawn.part = {}, nil
                end
                from = to + 1
            end
        end

        function entry.placed(plane, x, y, x2, y2, removing)
            local isFill = drag == "paint" and brush.fill ~= nil
            if x2 or removing or drag == "paint" and not isFill or not wmGetStroke then
                return use(plane, x, y, x2, y2, removing)
            end
            local number, left = wmGetStroke(), wmGetUsesLeft()
            if drawn and (abs(x - drawn.mouseX) > 1 or abs(y - drawn.mouseY) > 1) then
                -- Over the edge of a plane that repeats another thing begins.
                local map = tools.open(plane)
                if abs(x - drawn.mouseX) * 2 > map.width or abs(y - drawn.mouseY) * 2 > map.height then drawn = nil end
            end
            if not drawn or drawn.number ~= number or drawn.plane ~= plane or drawn.brush ~= brush then
                drawn = {
                    number = number, plane = plane, brush = brush, isLine = left > 0, x = x, y = y, tiles = {}, way = {}, places = {}, new = {},
                }
            end
            drawn.mouseX, drawn.mouseY = x, y
            local more = size and wmGetSettingValue(size) - 1 or 0
            if isFill then
                local x1, y1, isAny = x - floor(more / 2), y - floor(more / 2), false
                for j = y1, y1 + more do
                    for i = x1, x1 + more do isAny = isAny or isAllowed(plane, i, j) end
                end
                for _, places in ipairs({ drawn.places, drawn.new }) do
                    for _, place in ipairs(places) do isAny = isAny and (place.x ~= x or place.y ~= y) end
                end
                if isAny then drawn.new[#drawn.new + 1] = { x1, y1, x1 + more, y1 + more, x = x, y = y } end
                if left > 0 or #drawn.new == 0 then return end
                local new = drawn.new
                drawn.new = {}
                return fill(plane, new)
            end
            if drag == "move" and drawn.isLine then
                -- Side by side along the line.
                if drawn.last and abs(x - drawn.last[1]) < step[1] and abs(y - drawn.last[2]) < step[2] then return end
                drawn.last = { x, y }
                return use(plane, x, y)
            end
            local way = drawn.way
            way[#way + 1] = { x, y }
            if left > 0 then return end
            drawn.way = {}
            local least = brush.least or { 1, 1 }
            -- Draws from where the button went down to this place. Returns true when it was possible.
            local function draw(placeX, placeY)
                local x1, y1 = drawn.x, drawn.y
                local toX, toY = drag == "column" and x1 or placeX, drag == "row" and y1 or placeY
                local width, height = abs(toX - x1) + 1, abs(toY - y1) + 1
                if drag == "move" or width * height == 1 or width < least[1] and height < least[2] then
                    return use(plane, toX, toY, nil, nil, false, drawn)
                end
                x1, y1 = min(toX, x1) - floor(more / 2), min(toY, y1) - floor(more / 2)
                return use(plane, x1, y1, x1 + width - 1 + more, y1 + height - 1 + more, false, drawn)
            end
            -- A long line isn't tried in all places, or its preview would be slow where nothing is possible.
            local from, stride = 1, drawn.isLine and max(1, floor(#way / TRIES)) or 1
            while not drawn.isBegun and from <= #way do
                local place = way[from]
                drawn.isBegun = draw(place[1], place[2])
                if not drawn.isBegun and (place[1] ~= drawn.x or place[2] ~= drawn.y) then
                    -- It wasn't possible anywhere yet, so it begins under the mouse.
                    drawn.x, drawn.y = place[1], place[2]
                    if drag ~= "move" then drawn.isBegun = draw(place[1], place[2]) end
                end
                from = from + stride
            end
            -- The last place is enough. When nothing can be there, it's the last one where it can.
            local lastX, lastY
            for i = #way, from, -stride do
                local toX, toY = drag ~= "column" and way[i][1], drag ~= "row" and way[i][2]
                if (toX ~= lastX or toY ~= lastY) and draw(way[i][1], way[i][2]) then return end
                lastX, lastY = toX, toY
            end
        end
        if brush.erase then
            local structures = include("structures")(tools)
            entry.pick, entry.reshape = structures.pick, structures.reshape
        end
        result[#result + 1] = entry
    end
    return result
end
