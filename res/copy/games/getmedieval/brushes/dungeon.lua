-- Brushes of Get Medieval. All dungeons share the numbers of tiles, and in the original maps a tile follows from what is
-- around it, so a brush only says where walls, floor, doors and tables are.
local tiles = include("dungeontiles")

local WALL, FLOOR = "W", "F"
local HORIZONTAL_DOOR, VERTICAL_DOOR = "H", "V" -- in a wall that runs horizontally or vertically
local TABLE, EMPTY = "T", "E"
local SIZES = 5
local EVERYWHERE, ON_EMPTY = 0, 1 -- what wmGetPaintOn returns, besides 2 for only where something is

local function kindOf(tile)
    if tile < 1 then return EMPTY end
    if tile <= 70 then return WALL end
    if tile <= 73 then return HORIZONTAL_DOOR end
    if tile <= 76 then return VERTICAL_DOOR end
    return tile <= 128 and FLOOR or TABLE
end

-- A key has one letter for each neighbour, row by row. A corner matters only between two walls.
local function wallKey(at, x, y)
    local function side(kind, door)
        if kind == door then return kind end
        return (kind == FLOOR or kind == TABLE or kind == EMPTY) and FLOOR or WALL
    end
    local function corner(kind, a, b)
        return a == WALL and b == WALL and side(kind) or "."
    end
    local top, bottom = side(at(x, y - 1), VERTICAL_DOOR), side(at(x, y + 1), VERTICAL_DOOR)
    local left, right = side(at(x - 1, y), HORIZONTAL_DOOR), side(at(x + 1, y), HORIZONTAL_DOOR)
    return corner(at(x - 1, y - 1), top, left) .. top .. corner(at(x + 1, y - 1), top, right) .. left .. right
        .. corner(at(x - 1, y + 1), bottom, left) .. bottom .. corner(at(x + 1, y + 1), bottom, right)
end

-- Walls cast shadows on the floor to the right and up. The numbers choose one of four pieces of the floor's pattern.
local function floorKey(at, x, y)
    local function near(kind)
        return kind == TABLE and FLOOR or kind == EMPTY and WALL or kind
    end
    return near(at(x - 1, y)) .. near(at(x - 1, y + 1)) .. near(at(x, y + 1)) .. string.format("%d%d", x % 2, y % 2)
end

-- What never appears in the original maps gets the tile of the most similar neighbours.
local function find(list, key)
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

local HORIZONTAL_TABLE, VERTICAL_TABLE = 129, 132 -- the first of three tiles: the beginning, the middle, the end

-- Longer tables consist of tiles in one direction. first: which direction this one has.
local function tableTile(get, first, x, y)
    local function continues(i, j)
        local tile = get(x + i, y + j)
        return tile >= first and tile <= first + 2
    end
    local before, after
    if first == HORIZONTAL_TABLE then
        before, after = continues(-1, 0), continues(1, 0)
    else
        before, after = continues(0, -1), continues(0, 1)
    end
    return before and (after and first + 1 or first + 2) or first
end

-- `allowed(x, y)` says which of the tiles may change.
local function placeKind(plane, left, top, width, height, kind, firstTile, allowed)
    local changed = {} -- tiles of the new kind, before they get their final look
    local function read(tiled, x, y)
        local tile = tiled and changed[y * 65536 + x] or wmGetTile(plane, x, y)
        return tile
    end
    local function get(x, y) return read(true, x, y) end
    local function at(x, y) return kindOf(get(x, y)) end
    local function before(x, y) return kindOf(read(false, x, y)) end

    for y = top, top + height - 1 do
        for x = left, left + width - 1 do
            if get(x, y) ~= wmOUTOFBOUND and allowed(x, y) then changed[y * 65536 + x] = firstTile end
        end
    end
    if next(changed) == nil then return end
    if kind ~= WALL then
        local walls = {}
        for key in pairs(changed) do
            for i = 0, 8 do
                local x, y = key % 65536 + i % 3 - 1, math.floor(key / 65536) + math.floor(i / 3) - 1
                if get(x, y) == wmEMPTY then walls[y * 65536 + x] = true end
            end
        end
        for key in pairs(walls) do changed[key] = 43 end
    end

    local result = {}
    for y = top - 2, top + height + 1 do
        for x = left - 2, left + width + 1 do
            local tile = get(x, y)
            if tile ~= wmOUTOFBOUND then
                local new, now = changed[y * 65536 + x], at(x, y)
                -- Tiles whose surroundings stay the same aren't touched, they may have been chosen by hand.
                if now == WALL then
                    local key = wallKey(at, x, y)
                    if new or key ~= wallKey(before, x, y) then tile = find(tiles.walls, key) end
                elseif now == FLOOR then
                    local key = floorKey(at, x, y)
                    if new or key ~= floorKey(before, x, y) then tile = find(tiles.floors, key) end
                elseif now == TABLE then
                    local near = x >= left - 1 and x <= left + width and y >= top - 1 and y <= top + height
                    if near then
                        tile = tableTile(get, tile < VERTICAL_TABLE and HORIZONTAL_TABLE or VERTICAL_TABLE, x, y)
                    end
                end
                if tile ~= wmGetTile(plane, x, y) then result[#result + 1] = { x, y, tile } end
            end
        end
    end
    for _, change in ipairs(result) do wmPlaceTile(plane, change[1], change[2], change[3]) end
end

-- What is left when the right button takes something away.
local BEHIND = {
    [FLOOR] = { WALL, 43 }, [WALL] = { FLOOR, 125 }, [TABLE] = { FLOOR, 125 },
    [HORIZONTAL_DOOR] = { WALL, 43 }, [VERTICAL_DOOR] = { WALL, 43 },
}
-- Doors are only made in walls and tables on the floor, so that's an empty place for them.
local FREE = { [FLOOR] = EMPTY, [WALL] = EMPTY, [TABLE] = FLOOR, [HORIZONTAL_DOOR] = WALL, [VERTICAL_DOOR] = WALL }

local function brush(name, name_PL, icon, kind, firstTile, sizes)
    local entry = { name = name, name_PL = name_PL, icon = icon, layer = "ACTION" }
    local setting
    if sizes then
        function entry.settings()
            setting = wmAddSetting(wmDropDown, wmGetLangCode() == "PL" and "Rozmiar" or "Size")
            for n = 1, SIZES do wmAddDropDownOption(setting, n .. " x " .. n) end
        end
    end
    function entry.placed(plane, x, y, x2, y2, removing)
        local width, height
        if x2 then
            width, height = x2 - x + 1, y2 - y + 1
        else
            width = setting and math.max(0, wmGetSettingValue(setting)) + 1 or 1
            height = width
            x, y = x - math.floor((width - 1) / 2), y - math.floor((width - 1) / 2)
        end
        if removing then
            placeKind(plane, x, y, width, height, BEHIND[kind][1], BEHIND[kind][2], function(tileX, tileY)
                local tile = wmGetTile(plane, tileX, tileY)
                return kindOf(tile) == kind and (kind ~= TABLE or tile >= firstTile and tile <= firstTile + 2)
            end)
        else
            local where = wmGetPaintOn and wmGetPaintOn() or EVERYWHERE
            placeKind(plane, x, y, width, height, kind, firstTile, function(tileX, tileY)
                if where == EVERYWHERE then return true end
                local before = kindOf(wmGetTileBefore(plane, tileX, tileY))
                if where == ON_EMPTY then return before == FREE[kind] end
                return before ~= EMPTY
            end)
        end
    end
    return entry
end

return {
    brush("Floor", "Podłoga", 125, FLOOR, 125, true),
    brush("Wall", "Ściana", 43, WALL, 43, true),
    brush("Door in a horizontal wall", "Drzwi w poziomej ścianie", 71, HORIZONTAL_DOOR, 71),
    brush("Door in a vertical wall", "Drzwi w pionowej ścianie", 74, VERTICAL_DOOR, 74),
    brush("Horizontal table", "Stół poziomy", 130, TABLE, HORIZONTAL_TABLE),
    brush("Vertical table", "Stół pionowy", 133, TABLE, VERTICAL_TABLE),
}
