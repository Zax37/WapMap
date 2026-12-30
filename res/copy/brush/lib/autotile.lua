-- Brushes that learn from maps. A level describes which tiles lie next to each other in its original map (`right` and
-- `below`, lists of tile and count), a brush says which tiles it paints. The rest, edges, corners and variants, comes from
-- finding the cheapest way to fit the painted tiles into what's already there: neighbours known from the original cost
-- little, unknown ones a lot, and so does replacing tiles that matter, such as solid ones.
--
-- The result only depends on the map and the place, so the preview shows exactly what will be placed.
-- See brush/README.md for the description of brushes. Works in Lua 5.1 and 5.4.

local autotile = {}

local EMPTY = -2
local OUTSIDE = -3
local UNKNOWN = 14 -- cost of two tiles that aren't next to each other anywhere in the original
local BEAM = 90 -- how many partial solutions are kept
local LOSS = 8 -- extra for replacing a tile that was painted with one that only surrounds
local OWN = 20 -- the same for a tile that this brush has painted
local RANDOM = 0.6 -- how much chance matters when several tiles fit

local floor, log = math.floor, math.log

-- What it costs to replace one kind of tile with another. Edges are made and removed along with what they surround;
-- insides, ladders and deadly tiles were put there on purpose.
local replacing = {
    empty = { fringe = 1.5, edge = 2, back = 4, solid = 4, climb = 5, death = 5 },
    fringe = { empty = 1.5, fringe = 1, edge = 1.5, back = 2, solid = 3, climb = 4, death = 4 },
    edge = { empty = 2.5, fringe = 2, edge = 1, back = 2.5, solid = 2, climb = 5, death = 4 },
    back = { empty = 9, fringe = 3, edge = 2.5, back = 1, solid = 4, climb = 6, death = 5 },
    solid = { empty = 13, fringe = 9, edge = 2, back = 9, solid = 1, climb = 13, death = 9 },
    climb = { empty = 13, fringe = 13, edge = 13, back = 13, solid = 13, climb = 1, death = 13 },
    death = { empty = 13, fringe = 13, edge = 13, back = 13, solid = 13, climb = 13, death = 1 },
}

-- When something is removed, what's left closes up around the hole instead of growing back into it.
local removing = {}
for from, costs in pairs(replacing) do
    removing[from] = {}
    for to, cost in pairs(costs) do removing[from][to] = cost end
end
removing.empty = { fringe = 6, edge = 8, back = 12, solid = 14, climb = 14, death = 14 }
removing.solid = { empty = 13, fringe = 3, edge = 1.5, back = 9, solid = 1, climb = 13, death = 13 }
removing.back = { empty = 9, fringe = 1.5, edge = 3, back = 1, solid = 9, climb = 13, death = 13 }
removing.edge = { empty = 2, fringe = 1.5, edge = 1, back = 4, solid = 4, climb = 13, death = 13 }

-- Lists can hold ranges written as { from, to } and other lists' names from `groups`.
local function expand(list, groups, result)
    result = result or {}
    for _, value in ipairs(list or {}) do
        if type(value) == "table" then
            for tile = value[1], value[2] do result[#result + 1] = tile end
        elseif type(value) == "string" then
            if not groups or not groups[value] then error("unknown group of tiles: " .. value) end
            expand(groups[value], groups, result)
        else
            result[#result + 1] = value
        end
    end
    return result
end
autotile.expand = expand

-- Turns counts into costs: 0 when two tiles nearly always come together, about 3 when hardly ever.
local function learn(lists)
    local costs, before, totals, totalsBefore = {}, {}, {}, {}
    for a, list in pairs(lists) do
        for i = 1, #list, 2 do
            totals[a] = (totals[a] or 0) + list[i + 1]
            totalsBefore[list[i]] = (totalsBefore[list[i]] or 0) + list[i + 1]
        end
    end
    for a, list in pairs(lists) do
        costs[a] = costs[a] or {}
        for i = 1, #list, 2 do
            local b, count = list[i], list[i + 1]
            local common = count / math.sqrt(totals[a] * totalsBefore[b])
            local cost = -0.5 * log(common)
            costs[a][b] = cost < 3 and cost or 3
            before[b] = before[b] or {}
            before[b][a] = costs[a][b]
        end
    end
    return costs, before
end

function autotile.learn(tiles)
    local model = { kinds = { [EMPTY] = "empty", [-1] = "solid" } }
    model.right, model.left = learn(tiles.right)
    model.below, model.above = learn(tiles.below)
    for kind, list in pairs(tiles.kinds) do
        for _, tile in ipairs(list) do model.kinds[tile] = kind end
    end
    return model
end

-- The same place always gives the same number from 0 to 1.
local function chance(x, y, tile)
    local n = (x * 374761 + y * 668265 + tile * 127413) % 1000003
    n = (n * 7919 + 104729) % 1000003
    n = (n * 6101 + 7) % 1000003
    return n / 1000003
end

-- `fixed` maps "x,y" keys (y * 65536 + x) to sets of tiles that must be there; `use` is a set of tiles that may be placed
-- around. `reach` is how far around that may be, in tiles: { left, up, right, down }. Tiles in `model.keep` don't disappear
-- even when they are edges. Returns a list of { x, y, tile } that differ from the map read with `get`. With `loose` tiles
-- of the same kind may be put in place of the fixed ones, for the sides of a large area. `own` is a set of tiles that were
-- drawn just like the fixed ones and should stay next to them. `stays(here, tile, use)` returns true when a tile that isn't fixed
-- can't be replaced with that other one.
function autotile.solve(model, get, fixed, use, reach, loose, own, stays)
    local keep = model.keep or {}
    local costsOf = replacing
    local x1, y1, x2, y2
    for key in pairs(fixed) do
        local x, y = key % 65536, floor(key / 65536)
        if fixed[key][EMPTY] then costsOf = removing end
        x1, x2 = math.min(x1 or x, x), math.max(x2 or x, x)
        y1, y2 = math.min(y1 or y, y), math.max(y2 or y, y)
    end
    if not x1 then return {} end
    x1, y1, x2, y2 = x1 - reach[1], y1 - reach[2], x2 + reach[3], y2 + reach[4]

    local old = {}
    for y = y1 - 1, y2 + 1 do
        old[y] = {}
        for x = x1 - 1, x2 + 1 do old[y][x] = get(x, y) end
    end

    local right, left, below, above, kinds = model.right, model.left, model.below, model.above, model.kinds
    -- Neighbours that didn't fit before and stay as they were aren't a reason to change anything.
    local function pair(costs, a, b, oldA, oldB)
        if a == OUTSIDE or b == OUTSIDE or (a == EMPTY and b == EMPTY) then return 0 end
        local known = costs[a]
        known = known and known[b]
        if known then return known end
        if a == oldA and b == oldB then return UNKNOWN * 0.7 end
        -- The same goes for swapping one of them for another of its kind.
        if kinds[a] == kinds[oldA] and kinds[b] == kinds[oldB] and not (costs[oldA] and costs[oldA][oldB]) then
            return UNKNOWN * 0.7
        end
        return UNKNOWN
    end

    local width = x2 - x1 + 1
    local beam = { { cost = 0 } } -- a state: cost, tile, the state before it
    for y = y1, y2 do
        local row, rowAbove, rowBelow = old[y], old[y - 1], old[y + 1]
        for x = x1, x2 do
            local here, must = row[x], fixed[y * 65536 + x]
            local nextState, found = {}, {}
            local mustRight = x < x2 and fixed[y * 65536 + x + 1]
            local mustBelow = y < y2 and fixed[(y + 1) * 65536 + x]
            local from = costsOf[kinds[here] or "solid"]
            -- Edges disappear when nothing needs them. What was put there on purpose never does.
            local isEdge = kinds[here] == "edge" or kinds[here] == "fringe"
            local canGo = isEdge and not keep[here]
            local kept = isEdge and keep[here] and costsOf == replacing
            local isOwn = own and own[here]
            local known = {} -- the part of the cost that doesn't depend on the state

            local function cost(tile)
                local value = known[tile]
                if value then return value end
                value = 0
                if tile ~= here and not must then
                    value = (from[kinds[tile] or "solid"] or 5) + chance(x, y, tile) * RANDOM
                    -- Drawing a row backwards mustn't turn what was drawn into its end.
                    if kept and not keep[tile] then value = value + LOSS end
                    if isOwn and not own[tile] then value = value + OWN end
                elseif must and not must[tile] then
                    value = 1 + chance(x, y, tile) * RANDOM
                elseif must then
                    value = chance(x, y, tile) * RANDOM + (tile == here and -0.5 or 0)
                end
                if x == x2 then value = value + pair(right, tile, row[x + 1], here, row[x + 1]) end
                if y == y2 then value = value + pair(below, tile, rowBelow[x], here, rowBelow[x]) end
                -- What has to be next to it is known before the search gets there.
                if mustRight then
                    local best = UNKNOWN
                    local fits = right[tile]
                    for other in pairs(mustRight) do
                        local c = tile == EMPTY and other == EMPTY and 0 or fits and fits[other]
                        if c and c < best then best = c end
                    end
                    value = value + (best == UNKNOWN and UNKNOWN or 0)
                end
                if mustBelow then
                    local best = UNKNOWN
                    local fits = below[tile]
                    for other in pairs(mustBelow) do
                        local c = tile == EMPTY and other == EMPTY and 0 or fits and fits[other]
                        if c and c < best then best = c end
                    end
                    value = value + (best == UNKNOWN and UNKNOWN or 0)
                end
                known[tile] = value
                return value
            end

            for s = 1, #beam do
                local state = beam[s]
                local a, b
                if x == x1 then a = row[x - 1] else a = state.tile end
                if y == y1 then
                    b = rowAbove[x]
                else
                    local up = state
                    for _ = 2, width do up = up.before end
                    b = up.tile
                end
                local oldA, oldB = row[x - 1], rowAbove[x]
                local function try(tile)
                    local value = state.cost + cost(tile) + pair(right, a, tile, oldA, here)
                        + pair(below, b, tile, oldB, here)
                    -- States that only differ further back than one row continue the same way.
                    local list = found[tile]
                    if not list then list = {}; found[tile] = list end
                    list[#list + 1] = { cost = value, tile = tile, before = state }
                end
                if must then
                    local kind
                    for tile in pairs(must) do try(tile); kind = kinds[tile] end
                    if loose and kind ~= "empty" then
                        local after, under = right[a], below[b]
                        if after and under then
                            for tile in pairs(after) do
                                if under[tile] and use[tile] and kinds[tile] == kind and not must[tile] then try(tile) end
                            end
                        end
                    end
                elseif here == OUTSIDE then
                    try(here)
                else
                    try(here)
                    local after, under = right[a], below[b]
                    if after and under then
                        for tile in pairs(after) do
                            if tile ~= here and under[tile] and use[tile] and not (stays and stays(here, tile, use)) then try(tile) end
                        end
                    end
                    -- One side may not fit when the other does and nothing fits both.
                    if state.cost < beam[1].cost + 3 then
                        if after then
                            for tile in pairs(after) do
                                if tile ~= here and not (under and under[tile]) and use[tile]
                                    and not (stays and stays(here, tile, use)) then try(tile) end
                            end
                        end
                        if under then
                            for tile in pairs(under) do
                                if tile ~= here and not (after and after[tile]) and use[tile]
                                    and not (stays and stays(here, tile, use)) then try(tile) end
                            end
                        end
                    end
                    if canGo and not (stays and stays(here, EMPTY, use)) then try(EMPTY) end
                end
            end
            for _, list in pairs(found) do
                for i = 1, #list do nextState[#nextState + 1] = list[i] end
            end
            table.sort(nextState, function(p, q)
                if p.cost ~= q.cost then return p.cost < q.cost end
                return p.tile < q.tile
            end)
            -- Of states with the same last row only the best one can win.
            beam = {}
            local seen = {}
            for i = 1, #nextState do
                local state = nextState[i]
                local key, back = {}, state
                for k = 1, width do
                    if not back or not back.tile then break end
                    key[k] = back.tile
                    back = back.before
                end
                key = table.concat(key, ",")
                if not seen[key] then
                    seen[key] = true
                    beam[#beam + 1] = state
                    if #beam >= BEAM then break end
                end
            end
        end
    end

    local result = {}
    local state = beam[1]
    for y = y2, y1, -1 do
        for x = x2, x1, -1 do
            if state.tile ~= old[y][x] and state.tile ~= OUTSIDE then
                result[#result + 1] = { x, y, state.tile }
            end
            state = state.before
        end
    end
    return result, beam[1].cost
end

return autotile
