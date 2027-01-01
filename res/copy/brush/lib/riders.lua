-- Objects that go along with what is dragged with the select button: those that stand on it, hover a bit over it, hang from it, or are
-- right in front of it. What kinds of objects there are is told by the game, in pixels:
--
-- scenery = {
--     tile =     how many pixels a tile has
--     sign =     so many letters of its logic tell what kind an object is, all further fields are { [kind] = ... }
--     stays =    true for those that have nothing to do with what is around them
--     over =     how far over a floor they belong to it at most, when they aren't always right on it
--     on =       how far over anything else they stand on it at most
--     hangs =    how far below something they hang from it at most
--     reach =    1 when their foot is as far below their place as their first parameter says, -1 when they hang from that far above
--     links =    true for those that belong to another object, when they don't hold on to anything themselves
-- }
--
-- tiles.floors has floors of ground, see lib/floors.lua, and tiles.ledges has those of everything else in the same way.

local floor, ceil, max, abs, huge = math.floor, math.ceil, math.max, math.abs, math.huge

local SUNK, RAISED = 24, 20 -- how far below and over a floor something can be that stands on it, pictures have some room around them
local EDGE = 4 -- so many pixels below a tile still belong to it

return function(level, pieces, findWhole)
    local scenery, columnsOf = level.scenery, pieces.columnsOf
    local size = scenery.tile
    local riders = {}

    local shapes = {} -- [tile] = { height of its floor on the left, on the right }, in halves of a tile from its top
    for _, list in ipairs { level.tiles.floors or {}, level.tiles.ledges or {} } do
        for shape, tiles in pairs(list) do
            local left, right = shape:match("(%d) (%d)")
            for _, tile in ipairs(left and tiles or {}) do shapes[tile] = { tonumber(left), tonumber(right) } end
        end
    end

    -- What has the nearest floor under a place, at most so many pixels below it. That's the ground also where something stands on it.
    local function findFloor(s, x, y, most)
        local column, best, least = floor(x / size), nil, huge
        for row = floor((y - SUNK) / size), floor((y + most) / size) do
            local shape = shapes[s.map.get(column, row)]
            local gap = shape and (row + (shape[1] + (shape[2] - shape[1]) * (x % size) / size) / 2) * size - y
            if gap and gap >= -SUNK and gap <= most and abs(gap) < least then best, least = row, abs(gap) end
        end
        for row = best or 0, best and best + 1 or -1 do -- a flat floor is the lower edge of its tile, where there can be nothing else
            local _, ground = s.find(column, row)
            local own = ground and columnsOf(ground)[column]
            if own and own[1] and abs(own[1] - best) <= 1 then return findWhole(s, column, row, true) end
        end
        return best and findWhole(s, column, best)
    end

    -- What an object holds on to in this place, nothing when it's on its own.
    local function ownerOf(s, kind, x, y)
        if scenery.stays[kind] then return end
        local column, row, hangs = floor(x / size), floor(y / size), scenery.hangs[kind] or scenery.reach[kind] == -1 and size
        local owner = not hangs and findFloor(s, x, y, max(RAISED, scenery.over[kind] or 0))
        -- Where a pillar goes up to ground, something rather hangs from the ground.
        for far = 0, ceil((hangs or -size) / size) do owner = owner or findWhole(s, column, row - far, true) end
        owner = owner or s.map.ropeAt and s.map.ropeAt(column, row) or findWhole(s, column, row)
        for far = 1, ceil(max(hangs or 0, EDGE - y % size) / size) do owner = owner or findWhole(s, column, row - far) end
        for far = 1, ceil((scenery.on[kind] or 0) / size) do owner = owner or findWhole(s, column, row + far) end
        return owner or nil
    end

    -- Objects in an area of tiles that hold on to something: { { object =, x =, y =, column =, row =, owner = }, ... }, where the column
    -- and row tell where they do so.
    function riders.find(s, x1, y1, x2, y2)
        local result, known, linked = {}, {}, {}
        for _, object in pairs(wmGetObjectsInArea(x1 * size, y1 * size, (x2 + 1) * size - 1, (y2 + 1) * size - 1) or {}) do
            local kind, x, y = wmGetObjectLogic(object), wmGetObjectParam(object, wmobjPosX), wmGetObjectParam(object, wmobjPosY)
            kind = kind:sub(1, scenery.sign)
            local foot = y + (scenery.reach[kind] and scenery.reach[kind] * wmGetObjectParam(object, wmobjUser1) or 0)
            local one = { object = object, x = x, y = y, column = floor(x / size), row = floor(foot / size) }
            one.owner = ownerOf(s, kind, x, foot)
            known[wmGetObjectParam(object, wmobjID)] = one
            if one.owner then result[#result + 1] = one elseif scenery.links[kind] then linked[#linked + 1] = one end
        end
        for _, one in ipairs(linked) do
            local other = known[wmGetObjectParam(one.object, wmobjPowerup)]
            if other and other.owner then
                one.owner, one.row = other.owner, other.row
                result[#result + 1] = one
            end
        end
        return result
    end

    -- Puts an object so many columns and rows away from where it was.
    function riders.move(one, dx, dy)
        if dx ~= 0 or dy ~= 0 then wmMoveObject(one.object, one.x + dx * size, one.y + dy * size) end
    end
    return riders
end
