-- A plane of a map with changes that aren't placed yet. All brushes of a level use it, because a use of a brush that can't be
-- finished has to leave the map as it was. Something can be hidden there, see lib/ropes.lua: `hidden` has isPart(tile), which tells
-- whether a tile belongs to it, look(map, x, y), which hides what such a tile in a place is a part of, settle(map), which shows
-- everything again, and isInWay(map, x, y) and allow(map, x, y), see below.

local terrain = include("terrain")
local min, max, floor = math.min, math.max, math.floor
local key, split = terrain.key, terrain.split

-- How many tiles a plane has in a direction.
local function measure(plane, dx, dy)
    local inside, outside = 0, 1
    while wmGetTile(plane, outside * dx, outside * dy) ~= wmOUTOFBOUND do inside, outside = outside, outside * 2 end
    while outside - inside > 1 do
        local middle = floor((inside + outside) / 2)
        if wmGetTile(plane, middle * dx, middle * dy) ~= wmOUTOFBOUND then inside = middle else outside = middle end
    end
    return inside + 1
end

return function(plane, hidden)
    local map = { width = measure(plane, 1, 0), height = measure(plane, 0, 1), plane = plane, version = 0 }
    local tiles, dirty, touched, old, last, known, earlier = {}, {}, {}, {}, {}, {}, {}
    function map.get(x, y)
        if x < 0 or y < 0 or x >= map.width or y >= map.height then return wmOUTOFBOUND end
        local k = key(x, y)
        local tile = tiles[k]
        if not tile then
            tile = wmGetTile(plane, x, y)
            tiles[k] = tile
            if hidden and hidden.isPart(tile) then
                hidden.look(map, x, y)
                tile = tiles[k]
            end
        end
        return tile
    end
    -- What is there, without hiding anything.
    function map.peek(x, y) return tiles[key(x, y)] or wmGetTile(plane, x, y) end
    -- Something else can be seen in a place from now on, that's no change.
    function map.cover(x, y, tile) tiles[key(x, y)] = tile end
    -- Shows everything that is hidden.
    function map.settle() if hidden then hidden.settle(map) end end
    -- Is something hidden in a place that nothing else may be drawn over? That can be allowed for what is in a place, or for everything.
    function map.isInWay(x, y) return hidden ~= nil and hidden.isInWay(map, x, y) end
    function map.allow(x, y) if hidden then hidden.allow(map, x, y) end end
    -- Puts tiles back that were there before some changes, { [key] = tile }.
    function map.undo(list)
        for k, tile in pairs(list) do tiles[k], dirty[k], touched[k] = tile, true, true end
        for k, tile in pairs(hidden and list or {}) do
            if hidden.isPart(tile) and tiles[k] == tile then hidden.look(map, split(k)) end
        end
        map.version = map.version + 1
    end
    function map.set(x, y, tile)
        if map.get(x, y) == wmOUTOFBOUND or map.get(x, y) == tile then return end
        tiles[key(x, y)] = tile
        dirty[key(x, y)], touched[key(x, y)] = true, true
        map.version = map.version + 1
    end
    -- What is still on the real map.
    function map.original(x, y)
        if x < 0 or y < 0 or x >= map.width or y >= map.height then return wmOUTOFBOUND end
        return known[key(x, y)] or earlier[key(x, y)] or wmGetTile(plane, x, y)
    end
    -- Goes back to tiles that were there before, { [key] = tile }, as if they were still on the real map. For a new map only.
    function map.rewind(list)
        for k, tile in pairs(list) do tiles[k], earlier[k] = tile, tile end
    end
    -- Takes everything so far as what was there before, for tiles that were only drawn in another way. Where nothing changes later,
    -- they stay as they are on the real map. Returns false when there are none.
    function map.accept()
        local isAny = next(touched) ~= nil
        for k in pairs(touched) do known[k] = tiles[k] end
        for k in pairs(known) do touched[k], dirty[k] = nil, nil end
        return isAny
    end
    local function restore()
        local list = {}
        for k in pairs(known) do
            local x, y = split(k)
            local isSame = true
            for j = y - 1, y + 1 do
                for i = x - 1, x + 1 do isSame = isSame and map.get(i, j) == map.original(i, j) end
            end
            if isSame then list[#list + 1] = k end
        end
        for _, k in ipairs(list) do tiles[k] = earlier[k] or wmGetTile(plane, split(k)) end
    end
    map.touched = touched -- keys of all places that have been changed
    map.held = {} -- corners that couldn't be changed because of something in the way
    -- What was there before this use of a brush.
    function map.before(x, y) return old[key(x, y)] or map.get(x, y) end
    -- Adds it to a list for `rewind`, when map.place() has changed the real map.
    function map.remember(list)
        for k, tile in pairs(old) do list[k] = list[k] or tile end
    end
    -- Places that have changed since the last call, in order.
    function map.changes()
        local list = {}
        for k in pairs(dirty) do
            if tiles[k] ~= (last[k] or map.original(split(k))) then list[#list + 1] = k end
            last[k] = tiles[k]
        end
        table.sort(list)
        dirty = {}
        return list
    end
    function map.place()
        map.settle()
        restore()
        local list = {}
        for k in pairs(tiles) do list[#list + 1] = k end
        table.sort(list)
        local x1, y1, x2, y2
        for _, k in ipairs(list) do
            local x, y = split(k)
            local tile = wmGetTile(plane, x, y)
            if tiles[k] ~= tile then
                old[k] = tile
                wmPlaceTile(plane, x, y, tiles[k])
                x1, y1, x2, y2 = min(x1 or x, x), min(y1 or y, y), max(x2 or x, x), max(y2 or y, y)
            end
        end
        return x1, y1, x2, y2
    end
    return map
end
