-- Rock, walls, caves and other things that fill an area. The map says where they are: a tile from the inside of a material
-- means that the material is there. Everything else, edges, corners and shading, follows from that, so it doesn't matter
-- in what order an area was painted, or whether something was added or removed later.
--
-- A shape is a key of nine digits, for a tile and its neighbours, row by row: 0 where there's no material, or the number of
-- the material. shapes[key] lists tiles that the original map has in the middle of such a shape, each followed by a count.
-- Works in Lua 5.1 and 5.4.

local autotile = include("autotile")

local material = {}

local EMPTY = -2
local OUTSIDE = -3
local NOTHING = "000000000"
local UNKNOWN = 7 -- cost of two tiles that aren't next to each other anywhere in the original
local STRANGE = 1.2 -- cost of a shape that differs by one corner from the one in the original; a side costs four times that
local RANDOM = 0.5
local ROUNDS = 4
local floor, log = math.floor, math.log

local function key(x, y) return y * 65536 + x end

local function chance(x, y, tile)
    local n = (x * 374761 + y * 668265 + tile * 127413) % 1000003
    n = (n * 7919 + 104729) % 1000003
    n = (n * 6101 + 7) % 1000003
    return n / 1000003
end

-- Brushes with sizes are materials. The inside of one is what the brush paints and tiles of the same kind from the first
-- list of `use`. Edges are all the other tiles that these brushes use, except for things that kill or can be climbed.
function material.describe(level)
    local groups = level.groups or {}
    local kinds = { [-1] = "solid" }
    for kind, list in pairs(level.tiles.kinds) do
        for _, tile in ipairs(list) do kinds[tile] = kind end
    end
    local result = { class = {}, edges = {}, inside = {}, of = {}, own = {} }
    local classOfKind, first = {}, {}
    for _, brush in ipairs(level.brushes) do
        local paint = brush.paint
        if brush.sizes and paint ~= EMPTY then
            paint = type(paint) == "table" and paint or { paint }
            local list = {}
            for _, tile in ipairs(autotile.expand(paint, groups)) do list[#list + 1] = tile end
            local number = #result.inside + 1
            local kind = kinds[list[1]]
            for _, tile in ipairs(autotile.expand(brush.inside or { brush.use[1] }, groups)) do
                if brush.inside or kinds[tile] == kind then list[#list + 1] = tile end
            end
            result.inside[number], result.of[brush] = list, number
            for _, tile in ipairs(list) do result.class[tile] = result.class[tile] or number end
            classOfKind[kind] = classOfKind[kind] or number
            for _, tile in ipairs(autotile.expand(brush.use, groups)) do
                if kinds[tile] ~= "death" and kinds[tile] ~= "climb" then result.edges[tile] = true end
            end
            for _, tile in ipairs(list) do result.edges[tile] = true end
            first[number], result.own[number] = {}, {}
            for _, tile in ipairs(autotile.expand({ brush.use[1] }, groups)) do first[number][tile] = true end
            for _, tile in ipairs(autotile.expand(brush.use, groups)) do result.own[number][tile] = true end
            for _, tile in ipairs(list) do result.own[number][tile] = true end
        end
    end
    -- A tower isn't finished with the tip of a palisade: every material has its own edges.
    for number, own in ipairs(result.own) do
        for other, tiles in ipairs(first) do
            if other ~= number then
                for tile in pairs(tiles) do
                    if not first[number][tile] then own[tile] = nil end
                end
            end
        end
    end
    -- Windows and other things built into a wall are a part of it, although this never draws them.
    for tile, kind in pairs(kinds) do
        if not result.edges[tile] and not result.class[tile] then result.class[tile] = classOfKind[kind] end
    end
    return result
end

function material.learn(level)
    local model = material.describe(level)
    local costs = autotile.learn(level.tiles)
    model.right, model.below = costs.right, costs.below
    model.shapes, model.found = {}, {}
    for shape, tiles in pairs(level.shapes) do model.shapes[shape] = tiles end
    model.chosen = level.edges or {}
    return model
end

-- Tiles that fit a shape, with costs.
local function choices(model, shape)
    local found = model.found[shape]
    if found then return found end
    for _, choice in ipairs(model.chosen) do
        if shape:find("^" .. choice[1] .. "$") then
            found = { [choice[2]] = 0 }
            model.found[shape] = found
            return found
        end
    end
    found = {}
    local drawn = false
    local function add(list, extra)
        local total = 0
        for i = 2, #list, 2 do total = total + list[i] end
        for i = 1, #list, 2 do
            local cost = extra - log(list[i + 1] / total)
            local tile, fits = list[i], list[i] == EMPTY
            -- What's outside of a material can't look like its inside, or the next stroke would take it for one.
            local wrong = model.class[tile] and shape:sub(5, 5) == "0"
            for number, own in ipairs(model.own) do
                if own[tile] and shape:find(number, 1, true) then fits = true end
            end
            if not fits or wrong then
                cost = nil
            elseif not found[list[i]] or cost < found[list[i]] then
                found[tile] = cost
                if tile ~= EMPTY then drawn = true end
            end
        end
        return total
    end
    local list = model.shapes[shape]
    local total = list and add(list, 0) or 0
    local nothing = list and #list == 2 and list[1] == EMPTY
    if total < (nothing and 40 or 4) and shape ~= NOTHING then
        -- rare or never seen: ask the most similar shapes
        local similar = {}
        drawn = false
        for other, tiles in pairs(model.shapes) do
            if other:byte(5) == shape:byte(5) and other ~= shape then
                local distance = 0
                for i = 1, 9 do
                    if other:byte(i) ~= shape:byte(i) then distance = distance + (i % 2 == 0 and 4 or 1) end
                end
                similar[distance] = similar[distance] or {}
                table.insert(similar[distance], tiles)
            end
        end
        for distance = 1, 20 do
            for _, tiles in ipairs(similar[distance] or {}) do
                add(tiles, STRANGE * distance)
            end
            if drawn then break end
        end
    end
    if next(found) == nil then found[EMPTY] = 0 end
    if shape == NOTHING and not found[EMPTY] then found = { [EMPTY] = 0 } end
    model.found[shape] = found
    return found
end

-- Straight edges and corners: is anything drawn next to a material that lies that way?
local WAYS = {
    { 0, 1, "000000111" }, { 0, -1, "111000000" }, { 1, 0, "001001001" }, { -1, 0, "100100100" },
    { 1, 1, "000000001" }, { -1, 1, "000000100" }, { 1, -1, "001000000" }, { -1, -1, "100000000" },
}

local function drawsEdge(model, number, way)
    local best, least
    for tile, cost in pairs(choices(model, (WAYS[way][3]:gsub("1", tostring(number))))) do
        if not least or cost < least or cost == least and tile < best then best, least = tile, cost end
    end
    return best ~= EMPTY
end

-- Paints tiles listed in `cells` (key = { x, y }) with a material, or removes it when `number` is 0. Returns what to place:
-- a list of { x, y, tile }. A removed cell with `edges` isn't left empty when something around it needs an edge there.
function material.paint(model, get, cells, number)
    local tiles, classes = {}, {}
    local function tileAt(x, y)
        local k = key(x, y)
        if not tiles[k] then tiles[k] = get(x, y) end
        return tiles[k]
    end
    local function before(x, y)
        local tile = tileAt(x, y)
        if tile == OUTSIDE then
            -- What touches the border goes on behind it.
            return nil
        end
        return model.class[tile] or 0
    end
    local function now(x, y) return classes[key(x, y)] or before(x, y) end
    local function shapeOf(at, x, y)
        local result = {}
        for j = -1, 1 do
            for i = -1, 1 do
                local class = at(x + i, y + j)
                if not class then
                    -- outside of the map: like the nearest tile inside
                    local nearX = at(x, y + j) and x or nil
                    class = nearX and at(x, y + j) or at(x + i, y) or at(x, y) or 0
                end
                result[#result + 1] = class
            end
        end
        return table.concat(result)
    end

    local x1, y1, x2, y2
    local function cover(x, y)
        x1, x2 = math.min(x1 or x, x), math.max(x2 or x, x)
        y1, y2 = math.min(y1 or y, y), math.max(y2 or y, y)
    end
    -- Two edges don't fit in one tile, so a gap like that between what's painted and what was there is filled. A crack
    -- between two walls isn't of any use either, but a low passage may be.
    local function closeGaps(x, y)
        for i = 1, 4 do
            local way = WAYS[i]
            local nearX, nearY = x + way[1], y + way[2]
            local farX, farY = nearX + way[1], nearY + way[2]
            local opposite = i % 2 == 1 and i + 1 or i - 1
            local one, other = drawsEdge(model, number, i), drawsEdge(model, number, opposite)
            if now(nearX, nearY) == 0 and now(farX, farY) == number and (one and other or i > 2 and (one or other)) then
                local tile = tileAt(nearX, nearY)
                if tile == EMPTY or model.edges[tile] then
                    classes[key(nearX, nearY)] = number
                    cover(nearX, nearY)
                    closeGaps(nearX, nearY)
                end
            end
        end
    end
    if number ~= 0 then
        for k, cell in pairs(cells) do
            classes[k] = number
            cover(cell[1], cell[2])
        end
        for _, cell in pairs(cells) do closeGaps(cell[1], cell[2]) end
    end
    for _, cell in pairs(cells) do
        local x, y = cell[1], cell[2]
        if number ~= 0 then
            break
        elseif cell.edges then
            classes[key(x, y)] = 0
            cover(x, y)
        elseif tileAt(x, y) ~= EMPTY and tileAt(x, y) ~= OUTSIDE then
            -- The tile will be empty, so edges have to fit in what's around it.
            classes[key(x, y)] = 0
            cover(x, y)
            for i, way in ipairs(WAYS) do
                local nearX, nearY = x + way[1], y + way[2]
                local class = before(nearX, nearY)
                if class and class ~= 0 and model.edges[tileAt(nearX, nearY)] and drawsEdge(model, class, i) then
                    classes[key(nearX, nearY)] = 0
                    cover(nearX, nearY)
                end
            end
        end
    end
    if not x1 then return {} end

    -- Every tile follows from the shape around it and from what suits its neighbours. Neighbours are asked only for what
    -- they'd be on their own, and then even and odd tiles take turns, so the result depends just on what's nearby and never on earlier strokes.
    local right, below = model.right, model.below
    local function pair(costs, a, b)
        if a == OUTSIDE or b == OUTSIDE or a == EMPTY and b == EMPTY then return 0 end
        return costs[a] and costs[a][b] or UNKNOWN
    end
    local function byHand(x, y)
        -- Tiles of other brushes stay, and so does an edge that has nothing to surround: someone put it there.
        local tile = tileAt(x, y)
        return tile ~= EMPTY and (not model.edges[tile] or not cells[key(x, y)] and shapeOf(before, x, y) == NOTHING)
    end
    local function picker(at)
        local shapes, rounds = {}, { {}, {}, {}, {} }
        local function shape(x, y)
            local k = key(x, y)
            shapes[k] = shapes[k] or shapeOf(at, x, y)
            return shapes[k]
        end
        local function pick(x, y, round)
            local k = key(x, y)
            local known = rounds[round][k]
            if known then return known end
            local best, least
            if tileAt(x, y) == OUTSIDE or byHand(x, y) and not (at == now and cells[k]) then
                best = tileAt(x, y)
            elseif at == now and number == 0 and cells[k] and not cells[k].edges then
                best = EMPTY
            elseif round > 1 and (x + y + round) % 2 == 1 then
                best = pick(x, y, round - 1)
            else
                for tile, cost in pairs(choices(model, shape(x, y))) do
                    cost = cost + chance(x, y, tile) * RANDOM
                    if round > 1 then
                        cost = cost + pair(right, pick(x - 1, y, round - 1), tile) + pair(right, tile, pick(x + 1, y, round - 1))
                            + pair(below, pick(x, y - 1, round - 1), tile) + pair(below, tile, pick(x, y + 1, round - 1))
                    end
                    if not least or cost < least or cost == least and tile < best then best, least = tile, cost end
                end
            end
            rounds[round][k] = best
            return best
        end
        return pick, shape
    end

    local pickBefore, shapeBefore = picker(before)
    local pickNow, shapeNow = picker(now)
    local result = {}
    for y = y1 - ROUNDS, y2 + ROUNDS do
        for x = x1 - ROUNDS, x2 + ROUNDS do
            local k, tile = key(x, y), tileAt(x, y)
            if tile ~= OUTSIDE and (cells[k] or not byHand(x, y)) and (number ~= 0 or tile ~= EMPTY or cells[k]) then
                local new = pickNow(x, y, ROUNDS)
                -- A variant that someone chose stays as long as its shape does.
                if new ~= tile and (number == 0 and cells[k]
                    or shapeBefore(x, y) ~= shapeNow(x, y) or tile == pickBefore(x, y, ROUNDS)) then
                    result[#result + 1] = { x, y, new }
                end
            end
        end
    end
    return result
end

return material
