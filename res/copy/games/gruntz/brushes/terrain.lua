-- Brushes of Gruntz. The ground is described by corners of tiles: each has a surface (ground, dirt, water or a pit) and is
-- low or up a hill. A brush changes the corners under the cursor, and tiles that touch them follow.
--
-- include("terrain") { corners = "round", tiles = include("area1tiles") }
--   corners   the set from corners.lua
--   tiles     how often tiles are used, and next to which others
--   flatDirt  the second ground consists of separate tiles, without edges
--   onDirt    edges with the second ground behind them, for use next to it
local GROUND, DIRT, WATER, PIT = "ground", "dirt", "water", "pit"
local SIZES = 10
local unpack = table.unpack or unpack
local OFFSETS = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } } -- corners of a tile, in the order of corners.lua

-- Tiles that are the same thing everywhere. The first is the one to paint with.
local INSIDE = {
    [GROUND] = { 1, 2, 3, 4, 5, 6, 7, 8 },
    [DIRT] = { 9, 10, 11, 12, 13, 14, 15, 16 },
    [WATER] = { 157 },
    round = { [PIT] = { wmEMPTY, 117 } },
    straight = { [PIT] = { wmEMPTY, 114 } },
}
-- Things on one kind of the surface that don't change it.
local ON_DIRT = { 81, 82, 83, 84, 192, 194, 197, 198, 200 }
local ON_WATER = { 158, 165, 166, 257, 258, 261, 263, 264 }
local ON_PIT = { 115, 259, 260, 262, 265, 266 }

local RAMPS = {
    { edge = "0011", tiles = { 270, 271, 272 }, x = 1, y = 0 },
    { edge = "1100", tiles = { 273, 274, 275 }, x = 1, y = 0 },
    { edge = "0101", tiles = { 276, 278, 280 }, x = 0, y = 1 },
    { edge = "1010", tiles = { 277, 279, 281 }, x = 0, y = 1 },
}
-- The shore where a bridge begins, over water as well as over a pit.
local BRIDGE_ENDS = { ["1100"] = 282, ["1010"] = 283, ["0101"] = 284, ["0011"] = 285 }

-- Ways to the next tile, and which of its corners it shares with this one.
local WAYS = { { -1, 0, 2, 4 }, { 1, 0, 1, 3 }, { 0, -1, 3, 4 }, { 0, 1, 1, 2 } }
local SEARCH = 4000 -- how many tiles to look at for a slope
local UNKNOWN = -1 -- the height of a corner without a slope
local REACH = 3 -- how far from the painted tiles corners may change
local SEEN = 0.5 -- how much neighbours from the original maps matter, compared with seams
local KEEP = 2 -- how much worse an edge that was there before may be, and still stay

local EVERYWHERE, ON_EMPTY, ON_TILES = 0, 1, 2 -- what wmGetPaintOn returns

local function key(x, y) return y * 65536 + x end

-- The same place always gets the same number, so that the preview shows what will be painted.
local function chance(x, y, limit)
    return (x * 7919 + y * 104729 + (x * y % 1013) * 31 + math.floor(x / 3) * 577) % 9973 % limit
end

return function(area)
    local sets = include("corners")[area.corners]
    local count, right, below, seamsRight, seamsBelow = area.tiles.count, {}, {}, {}, {}
    for from, to in pairs({ [area.tiles.right] = right, [area.tiles.below] = below,
        [area.tiles.seamsRight] = seamsRight, [area.tiles.seamsBelow] = seamsBelow }) do
        for tile, list in pairs(from) do
            to[tile] = {}
            for i = 1, #list, 2 do to[tile][list[i]] = list[i + 1] end
        end
    end

    local onDirt = {}
    for _, tile in ipairs(area.onDirt or {}) do onDirt[tile] = true end

    local meaning = {} -- [tile] = { surface or "hill", which corners }
    local choices = { [DIRT] = {}, [WATER] = {}, [PIT] = {}, hill = {} }
    for surface, patterns in pairs(sets) do
        if not (area.flatDirt and surface == DIRT) then
            for pattern, list in pairs(patterns) do
                choices[surface][pattern] = {}
                for _, tile in ipairs(list) do
                    if meaning[tile] == nil then meaning[tile] = { surface, pattern } end
                    if count[tile] then table.insert(choices[surface][pattern], tile) end
                end
                -- a shape that the original maps of this area don't have, though there is a tile for it
                if not choices[surface][pattern][1] then choices[surface][pattern][1] = list[1] end
            end
        end
    end

    local inside, plain = {}, {}
    for _, surface in ipairs({ GROUND, DIRT, WATER, PIT }) do
        inside[surface], plain[surface] = { total = 0 }, {}
        local most = 0
        local list = INSIDE[surface] or INSIDE[area.corners][surface]
        for _, tile in ipairs(list) do most = math.max(most, count[tile] or 0) end
        for _, tile in ipairs(list) do
            plain[surface][tile] = true
            -- Only ground has variants to mix, and only when they are common. The rest is damaged or belongs to a pattern.
            if count[tile] and (count[tile] == most or surface == GROUND and count[tile] > most / 4) then
                table.insert(inside[surface], { tile, count[tile] })
                inside[surface].total = inside[surface].total + count[tile]
            end
            -- Some areas have pits without tiles, with another plane behind them. In the others an empty tile is just empty.
            if surface ~= GROUND and not (area.flatDirt and surface == DIRT) and (tile ~= wmEMPTY or count[tile]) then
                meaning[tile] = { surface, "1111" }
            end
        end
    end
    for surface, list in pairs({ [WATER] = ON_WATER, [PIT] = ON_PIT, [DIRT] = not area.flatDirt and ON_DIRT or {} }) do
        for _, tile in ipairs(list) do
            if not meaning[tile] then meaning[tile] = { surface, "1111" } end
        end
    end
    local rampOf = {}
    for _, ramp in ipairs(RAMPS) do
        for i, tile in ipairs(ramp.tiles) do
            meaning[tile] = { "hill", ramp.edge }
            rampOf[tile] = { ramp, i }
        end
    end
    local bridgeEnds = {}
    for pattern, tile in pairs(BRIDGE_ENDS) do bridgeEnds[tile] = pattern end

    local function insideTile(surface, x, y)
        local list = inside[surface]
        local n = chance(x, y, list.total)
        for _, item in ipairs(list) do
            n = n - item[2]
            if n < 0 then return item[1] end
        end
    end

    -- What's on the map now, and what is going to change.
    local function open(plane)
        local map = { surfaces = {}, heights = {} }
        local tiles, flatHeights = {}, {}

        function map.tile(x, y)
            local k = key(x, y)
            if not tiles[k] then tiles[k] = wmGetTile(plane, x, y) end
            return tiles[k]
        end

        -- The surface or "hill", and the pattern of corners; nothing for flat ground and for things that lie on it.
        function map.meaning(x, y)
            local tile = map.tile(x, y)
            local pattern = bridgeEnds[tile]
            if pattern then
                -- the same shore is used for water and for pits, so ask the neighbour that is under the bridge
                local i, j = 0, 0
                if pattern == "1100" then j = -1 elseif pattern == "0011" then j = 1
                elseif pattern == "1010" then i = -1 else i = 1 end
                local next = meaning[map.tile(x + i, y + j)]
                return next and next[1] == PIT and PIT or WATER, pattern
            end
            if meaning[tile] then return meaning[tile][1], meaning[tile][2] end
        end

        -- On flat tiles nothing says how high they are, but slopes that can be reached over flat ones do. All of the nearest
        -- have to agree that it's a hill, because in the original maps some slopes have gaps.
        function map.flatHeight(x, y)
            if flatHeights[key(x, y)] then return flatHeights[key(x, y)] end
            local list, seen, high, i = { x, y }, { [key(x, y)] = true }, 0, 1
            local function found(height)
                for n = 1, #list, 2 do flatHeights[key(list[n], list[n + 1])] = height end
                return height
            end
            while high < 9 and list[i] and i < SEARCH * 2 do
                for _, way in ipairs(WAYS) do
                    local nextX, nextY = list[i] + way[1], list[i + 1] + way[2]
                    local k = key(nextX, nextY)
                    if not seen[k] and map.tile(nextX, nextY) ~= wmOUTOFBOUND then
                        local surface, pattern = map.meaning(nextX, nextY)
                        if surface ~= "hill" then
                            seen[k] = true
                            list[#list + 1], list[#list + 2] = nextX, nextY
                        elseif pattern:sub(way[3], way[3]) == pattern:sub(way[4], way[4]) then
                            if pattern:sub(way[3], way[3]) == "0" then return found(0) end
                            high = high + 1
                        end
                    end
                end
                i = i + 2
            end
            return found(high > 0 and 1 or 0)
        end

        local function read(x, y)
            local k = key(x, y)
            local surface, height = GROUND, nil
            for i, offset in ipairs(OFFSETS) do
                local tileX, tileY = x - offset[1], y - offset[2]
                if map.tile(tileX, tileY) ~= wmOUTOFBOUND then
                    local kind, pattern = map.meaning(tileX, tileY)
                    local on = pattern and pattern:sub(i, i) == "1"
                    if kind == "hill" then
                        height = on and height ~= 0 and 1 or 0 -- low where broken slopes don't agree
                    elseif on then
                        surface = kind
                    end
                end
            end
            map.surfaces[k] = surface
            map.heights[k] = height or UNKNOWN
        end

        function map.surface(x, y)
            if not map.surfaces[key(x, y)] then read(x, y) end
            return map.surfaces[key(x, y)]
        end

        -- Only corners of slopes are known to be low or high.
        function map.height(x, y)
            if not map.heights[key(x, y)] then read(x, y) end
            return map.heights[key(x, y)]
        end

        return map
    end

    -- What to look seams up by: variants of the ground have the same borders.
    local function canonical(tile)
        return plain[GROUND][tile] and 1 or plain[PIT][tile] and wmEMPTY or tile
    end

    -- How well two tiles go together: as often as in the original maps, and without a visible seam.
    local function fit(pairsOf, seams, a, b)
        if not count[a] or not count[b] then return 0 end
        local seen = math.log(((pairsOf[a] and pairsOf[a][b] or 0) + 0.05) / math.sqrt(count[a] * count[b]))
        local from = seams[canonical(a)]
        return seen * SEEN - (from and from[canonical(b)] or 0)
    end

    -- Edges have variants, for example slanted and square corners. Chooses those that go together, also along the edges
    -- that were there before, and adds them to the result. An edge is { x, y, tiles }. With `only` edges of other kinds that
    -- were there before stay as they are.
    local function chooseVariants(map, edges, result, only)
        local open = {}
        local function add(x, y, list, now)
            local dirt = false
            for _, way in ipairs(area.onDirt and WAYS or {}) do
                local tile = map.tile(x + way[1], y + way[2])
                dirt = dirt or tile >= 9 and tile <= 36
            end
            local edge = { x = x, y = y, now = now, tiles = {} }
            for _, tile in ipairs(list or {}) do
                if dirt or not onDirt[tile] then edge.tiles[#edge.tiles + 1] = tile end
            end
            edge.tile = now or edge.tiles[1]
            if edge.tile then
                edges[#edges + 1] = edge
                open[key(x, y)] = edge
            end
        end

        local painted = edges
        edges = {}
        table.sort(painted, function(a, b) return key(a[1], a[2]) < key(b[1], b[2]) end)
        for _, edge in ipairs(painted) do add(edge[1], edge[2], edge[3]) end
        for i = 1, #edges do
            for _, way in ipairs(WAYS) do
                local x, y = edges[i].x + way[1], edges[i].y + way[2]
                local tile = map.tile(x, y)
                if not open[key(x, y)] and not result[key(x, y)] and count[tile] and not bridgeEnds[tile]
                    and not rampOf[tile] then
                    local kind, pattern = map.meaning(x, y)
                    if pattern and pattern ~= "1111" and (not only or kind == only) then add(x, y, choices[kind][pattern], tile) end
                end
            end
        end

        local function near(x, y)
            local k = key(x, y)
            return open[k] and open[k].tile or result[k] and result[k][3] or map.tile(x, y)
        end
        local function score(edge, tile, without)
            local x, y = edge.x, edge.y
            local total = tile == edge.now and KEEP or 0
            if without ~= 1 then total = total + fit(right, seamsRight, tile, near(x + 1, y)) end
            if without ~= 2 then total = total + fit(below, seamsBelow, tile, near(x, y + 1)) end
            if without ~= -1 then total = total + fit(right, seamsRight, near(x - 1, y), tile) end
            if without ~= -2 then total = total + fit(below, seamsBelow, near(x, y - 1), tile) end
            return total
        end
        -- Two neighbours are chosen at once, because a slanted edge takes two tiles.
        local function choose(a, b, way)
            local scores, best, bestA, bestB = {}, nil, nil, nil
            for i, tile in ipairs(b and b.tiles or {}) do scores[i] = score(b, tile, -way) end
            for _, tile in ipairs(a.tiles) do
                local own = score(a, tile, b and way)
                for i, nextTile in ipairs(b and b.tiles or { 0 }) do
                    local total = own
                    if b then
                        total = total + scores[i] + fit(way == 1 and right or below, way == 1 and seamsRight or seamsBelow,
                            tile, nextTile)
                    end
                    if not best or total > best + 0.001 then best, bestA, bestB = total, tile, nextTile end
                end
            end
            local changed = bestA and (bestA ~= a.tile or b and bestB ~= b.tile)
            if changed then
                a.tile = bestA
                if b then b.tile = bestB end
            end
            return changed
        end
        for _ = 1, 8 do
            local changed = false
            for _, edge in ipairs(edges) do
                local toRight, toBelow = open[key(edge.x + 1, edge.y)], open[key(edge.x, edge.y + 1)]
                if toRight and toRight.tiles[1] then changed = choose(edge, toRight, 1) or changed end
                if toBelow and toBelow.tiles[1] then changed = choose(edge, toBelow, 2) or changed end
                if not toRight and not toBelow then changed = choose(edge) or changed end
            end
            if not changed then break end
        end
        for _, edge in ipairs(edges) do result[key(edge.x, edge.y)] = { edge.x, edge.y, edge.tile } end
    end

    -- Paints tiles from (left, top), or only that corner when the size is 0, and returns what to place:
    -- { [key] = { x, y, tile } }. Without a level the surface changes, and is as high as what's around.
    -- `corner(x, y)` and `cell(x, y)` say which of the painted corners and tiles may change, all of them when missing.
    -- With `careful` nothing else steps back, what's painted does.
    local function paint(map, left, top, width, height, surface, level, corner, cell, careful)
        local queue, touched, first = {}, {}, 1
        local sloped = {} -- tiles with a slope, now or after the change

        if level then
            -- Only slopes are lowered. In the middle of a hill ground stays up there, for example where water was.
            local onSlope = false
            for y = top, top + height do
                for x = left, left + width do onSlope = onSlope or map.height(x, y) == 1 end
            end
            for y = top, top + height do
                for x = left, left + width do
                    if map.height(x, y) == UNKNOWN then
                        local near = 0
                        for _, offset in ipairs(OFFSETS) do
                            local tileX, tileY = x - offset[1], y - offset[2]
                            if (level == 1 or onSlope) and map.tile(tileX, tileY) ~= wmOUTOFBOUND then
                                near = map.flatHeight(tileX, tileY)
                                break
                            end
                        end
                        map.heights[key(x, y)] = near
                    end
                end
            end
        else
            for y = top, top + height do
                for x = left, left + width do
                    if not level and map.height(x, y) ~= UNKNOWN then level = map.height(x, y) end
                end
            end
        end

        local function set(x, y, newSurface, newLevel)
            local oldSurface, oldLevel = map.surface(x, y), map.height(x, y)
            if oldSurface == newSurface and oldLevel == newLevel then return end
            if x < left - REACH or x > left + width + REACH or y < top - REACH or y > top + height + REACH then return end
            local places = {}
            for _, offset in ipairs(OFFSETS) do
                local tileX, tileY = x - offset[1], y - offset[2]
                if map.tile(tileX, tileY) ~= wmOUTOFBOUND then places[#places + 1] = { tileX, tileY } end
            end
            for _, place in ipairs(places) do
                -- a flat tile was as high as this corner everywhere
                if newLevel ~= oldLevel and oldLevel ~= UNKNOWN then
                    for _, offset in ipairs(OFFSETS) do
                        local cornerX, cornerY = place[1] + offset[1], place[2] + offset[2]
                        if map.height(cornerX, cornerY) == UNKNOWN then map.heights[key(cornerX, cornerY)] = oldLevel end
                    end
                    sloped[key(place[1], place[2])] = true
                end
                touched[key(place[1], place[2])] = place
                queue[#queue + 1] = place
            end
            map.surfaces[key(x, y)], map.heights[key(x, y)] = newSurface, newLevel
        end

        local function isSloped(x, y)
            return sloped[key(x, y)] or map.meaning(x, y) == "hill"
        end

        local chosen = {}
        for y = top, top + height do
            for x = left, left + width do
                if not corner or corner(x, y) then chosen[#chosen + 1] = { x, y } end
            end
        end
        local old = {}
        for _, place in ipairs(chosen) do
            -- a known height is only changed on purpose, or where the painted tiles lie across a slope
            local x, y = place[1], place[2]
            old[key(x, y)] = { map.surface(x, y), map.height(x, y) }
            set(x, y, surface, map.height(x, y) == UNKNOWN and UNKNOWN or level or UNKNOWN)
        end

        -- A tile can show one kind of edge. Where two would meet, the painted one stays and the other steps back.
        while queue[first] do
            local tileX, tileY = queue[first][1], queue[first][2]
            first = first + 1
            local surfaces, levels, others, own = {}, {}, {}, false
            for i, offset in ipairs(OFFSETS) do
                surfaces[i] = map.surface(tileX + offset[1], tileY + offset[2])
                levels[i] = map.height(tileX + offset[1], tileY + offset[2])
                if surfaces[i] == surface then own = true
                elseif surfaces[i] ~= GROUND then others[#others + 1] = surfaces[i] end
            end
            local mixed = isSloped(tileX, tileY)
                and (levels[1] ~= levels[2] or levels[1] ~= levels[3] or levels[1] ~= levels[4])
            local slanted = mixed and levels[1] == levels[4] and levels[2] == levels[3]
            local function change(newSurface, newLevel)
                for i, offset in ipairs(OFFSETS) do
                    local x, y = tileX + offset[1], tileY + offset[2]
                    set(x, y, newSurface and newSurface(surfaces[i]) or surfaces[i], newLevel or levels[i])
                end
            end
            local function withoutOthers(s) return s == surface and s or GROUND end

            local clash = false
            for _, other in ipairs(others) do
                if other ~= others[1] or own and surface ~= GROUND then clash = true end
            end
            local function diagonal(s)
                return (surfaces[1] == s) == (surfaces[4] == s) and (surfaces[2] == s) == (surfaces[3] == s)
                    and (surfaces[1] == s) ~= (surfaces[2] == s)
            end
            if careful then
                if clash or others[1] and (mixed or diagonal(others[1])) or own and surface ~= GROUND
                    and (mixed or diagonal(surface)) or slanted then
                    for _, offset in ipairs(OFFSETS) do
                        local x, y = tileX + offset[1], tileY + offset[2]
                        local was = old[key(x, y)]
                        old[key(x, y)] = nil
                        if was then set(x, y, was[1], was[2]) end
                    end
                end
            elseif clash or others[1] and (mixed or diagonal(others[1])) then
                change(withoutOthers)
            elseif own and surface ~= GROUND and diagonal(surface) then
                change(function() return surface end)
            elseif slanted or mixed and own and surface ~= GROUND then
                -- one height for the whole stroke, or corners could go up and down forever
                for i = 1, 4 do
                    if not level and levels[i] ~= UNKNOWN then level = levels[i] end
                end
                change(nil, level)
            end
        end

        local result, edges = {}, {}
        for y = top, top + height - 1 do
            for x = left, left + width - 1 do
                if map.tile(x, y) ~= wmOUTOFBOUND and (not cell or cell(x, y)) then touched[key(x, y)] = { x, y, true } end
            end
        end
        -- Ramps take three tiles. When one of them goes, so do the others.
        local more = {}
        for _, place in pairs(touched) do
            local ramp = rampOf[map.tile(place[1], place[2])]
            if ramp then
                for i = 1, 3 do
                    local x = place[1] + (i - ramp[2]) * ramp[1].x
                    local y = place[2] + (i - ramp[2]) * ramp[1].y
                    if map.tile(x, y) == ramp[1].tiles[i] and not touched[key(x, y)] then more[#more + 1] = { x, y } end
                end
            end
        end
        for _, place in ipairs(more) do touched[key(place[1], place[2])] = place end

        for k, place in pairs(touched) do
            local x, y = place[1], place[2]
            local shown, levels, other, clash = "", "", nil, false
            for i, offset in ipairs(OFFSETS) do
                local s = map.surface(x + offset[1], y + offset[2])
                if s ~= GROUND then
                    clash = clash or other and other ~= s
                    other = s
                end
            end
            for i, offset in ipairs(OFFSETS) do
                shown = shown .. (map.surface(x + offset[1], y + offset[2]) == other and "1" or "0")
                levels = levels .. (isSloped(x, y) and map.height(x + offset[1], y + offset[2]) or 0)
            end
            local mixed = levels ~= "0000" and levels ~= "1111"
            local tile = map.tile(x, y)
            if clash or mixed and other then
                result[k] = { x, y, tile } -- too far from the painted tiles to clear up
            elseif other and shown ~= "1111" then
                edges[#edges + 1] = { x, y, choices[other][shown] }
            elseif mixed then
                edges[#edges + 1] = { x, y, choices.hill[levels] }
            else
                local now = other or GROUND
                local kind, pattern = map.meaning(x, y)
                local same = (kind or GROUND) == now and (not pattern or pattern == "1111")
                if place[3] and not plain[now][tile] or not same or tile == wmEMPTY and now ~= PIT then
                    tile = insideTile(now, x, y)
                end
                result[k] = { x, y, tile }
            end
        end

        chooseVariants(map, edges, result, careful and (level == 1 and "hill" or surface))
        return result
    end

    local function place(plane, map, list)
        for _, change in pairs(list) do
            local x, y, tile = change[1], change[2], change[3]
            local now = map.tile(x, y)
            if now ~= wmOUTOFBOUND and now ~= tile then wmPlaceTile(plane, x, y, tile) end
        end
    end

    -- The pattern of a tile that is a part of an edge or lies inside of something.
    local function onSurface(map, x, y)
        local kind, pattern = map.meaning(x, y)
        if kind == "hill" or pattern and pattern ~= "1111" then return end
        if area.flatDirt and not kind then
            local tile = map.tile(x, y)
            if tile >= 9 and tile <= 36 or tile >= 81 and tile <= 84 or tile == 192 or tile == 194 or tile == 197
                or tile == 198 or tile == 200 then return DIRT end
        end
        return kind or map.tile(x, y) >= 0 and GROUND or nil
    end

    -- "Only where empty" means plain ground here, because the original maps have hardly any empty tiles.
    local function isEmpty(tile) return tile == wmEMPTY or plain[GROUND][tile] or false end

    -- Which tiles may change with the chosen setting. Everything else in the map stays exactly as it is.
    local function allowedTiles(plane)
        local where = wmGetPaintOn and wmGetPaintOn() or EVERYWHERE
        if where == EVERYWHERE then return end
        return function(x, y) return isEmpty(wmGetTileBefore(plane, x, y)) == (where == ON_EMPTY) end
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

    local result = {}
    -- `options` is a list to choose from, or "size", or "narrow" for a size that can also be 0. The choice is a number.
    -- placed(plane, x, y, option, width, height) paints; with a width and height it fills an area from there.
    -- removed(map, x, y) returns what to put in place of a tile painted with this brush, or nothing if it isn't one:
    -- a list of { x, y, tile }.
    local function brush(name, name_PL, icon, placed, removed, options, label, label_PL)
        local setting, narrow
        local entry = { name = name, name_PL = name_PL, icon = icon, layer = "ACTION" }
        if options then
            function entry.settings()
                local polish = wmGetLangCode() == "PL"
                if type(options) == "string" then
                    setting = wmAddSetting(wmSlider, polish and "Rozmiar" or "Size", 1, SIZES)
                    -- The narrowest shape is a single corner: edges on both sides and nothing between them.
                    if options == "narrow" then narrow = wmAddSetting(wmCheckbox, polish and "Wąsko" or "Narrow") end
                    return
                end
                setting = wmAddSetting(wmDropDown, polish and label_PL or label)
                for _, option in ipairs(options) do wmAddDropDownOption(setting, polish and option[2] or option[1]) end
            end
        end
        function entry.placed(plane, x, y, x2, y2, removing)
            local option = 1
            if narrow and wmGetSettingValue(narrow) == 1 then
                option = 0
            elseif setting then
                option = type(options) == "string" and wmGetSettingValue(setting) or math.max(0, wmGetSettingValue(setting)) + 1
            end
            if not x2 and wmGetTile(plane, x, y) == wmOUTOFBOUND then return end
            local width, height = x2 and x2 - x + 1, y2 and y2 - y + 1
            if not removing then return placed(plane, x, y, option, width, height) end
            if type(removed) == "function" then
                local map, list = open(plane), {}
                for j = y, y2 or y do
                    for i = x, x2 or x do
                        if not list[key(i, j)] then
                            for _, change in ipairs(removed(map, i, j) or {}) do list[key(change[1], change[2])] = change end
                        end
                    end
                end
                place(plane, map, list)
            elseif removed then
                removed.area(plane, x, y, option, width, height)
            end
        end
        result[#result + 1] = entry
    end

    -- For brushes that change one tile.
    local function eachTile(placed)
        return function(plane, x, y, option, width, height)
            for j = y, y + (height or 1) - 1 do
                for i = x, x + (width or 1) - 1 do placed(plane, i, j, option) end
            end
        end
    end
    local function withinTiles(placed)
        return eachTile(function(plane, x, y, option)
            local allowed = allowedTiles(plane)
            if not allowed or allowed(x, y) then placed(plane, x, y, option) end
        end)
    end
    -- Puts ground back where one of these tiles is.
    local function without(tiles)
        return function(map, x, y)
            if not tiles[map.tile(x, y)] then return end
            local surface = area.flatDirt and GROUND or onSurface(map, x, y)
            return { { x, y, insideTile(surface == DIRT and DIRT or GROUND, x, y) } }
        end
    end

    -- Where the size puts an area around the cursor.
    local function areaOf(x, y, size, width, height)
        if width then return x, y, width, height end
        local shift = math.floor(math.max(0, size - 1) / 2)
        return x - shift, y - shift, size, size
    end
    local function terrain(name, name_PL, icon, surface, level)
        local removed
        if surface ~= GROUND or level == 1 then
            removed = { area = function(plane, x, y, size, width, height)
                local map = open(plane)
                local left, top, w, h = areaOf(x, y, size, width, height)
                local function corner(cornerX, cornerY)
                    return map.surface(cornerX, cornerY) == surface and (level ~= 1 or map.height(cornerX, cornerY) ~= 0)
                end
                local function cell(tileX, tileY)
                    local kind, pattern = map.meaning(tileX, tileY)
                    return level ~= 1 and kind == surface and pattern == "1111"
                end
                place(plane, map, paint(map, left, top, w, h, GROUND, level == 1 and 0 or nil, corner, cell))
            end }
        end
        brush(name, name_PL, icon, function(plane, x, y, size, width, height)
            local map = open(plane)
            local left, top, w, h = areaOf(x, y, size, width, height)
            place(plane, map, paint(map, left, top, w, h, surface, level, allowedCorners(map, surface, level),
                allowedTiles(plane), wmGetPaintOn and wmGetPaintOn() == ON_EMPTY))
        end, removed, "narrow")
    end

    terrain("Ground", "Podłoże", 1, GROUND, 0)
    if area.flatDirt then
        local function flat(name, name_PL, checkered)
            local function each(change)
                return function(plane, x, y, size, width, height)
                    local map, allowed = open(plane), allowedTiles(plane)
                    local left, top, w, h = areaOf(x, y, size, width, height)
                    for j = top, top + h - 1 do
                        for i = left, left + w - 1 do
                            local tile = change(onSurface(map, i, j), i, j)
                            if tile and (tile ~= 9 or not allowed or allowed(i, j)) then place(plane, map, { { i, j, tile } }) end
                        end
                    end
                end
            end
            brush(name, name_PL, 9, each(function(surface, i, j)
                return (surface == GROUND or surface == DIRT) and (not checkered or (i + j) % 2 == 0) and 9
            end), { area = each(function(surface, i, j)
                return surface == DIRT and insideTile(GROUND, i, j)
            end) }, "size")
        end
        flat("Second ground", "Drugie podłoże")
        flat("Checkered ground", "Podłoże w kratkę", true)
    else
        terrain("Second ground", "Drugie podłoże", 9, DIRT)
    end
    terrain("Water", "Woda", 157, WATER)
    terrain("Pit", "Przepaść", area.corners == "round" and 105 or 101, PIT)
    terrain("Hill", "Wzgórze", 71, GROUND, 1)

    -- Ramps and bridges only fit on a slope or over water, so it doesn't matter for them where to paint.
    brush("Ramp up a hill", "Podjazd na wzgórze", 274, eachTile(function(plane, x, y)
        local map = open(plane)
        for _, ramp in ipairs(RAMPS) do
            local list = {}
            for i = 1, 3 do
                local tileX, tileY = x + (i - 2) * ramp.x, y + (i - 2) * ramp.y
                local kind, pattern = map.meaning(tileX, tileY)
                if kind == "hill" and pattern == ramp.edge and not rampOf[map.tile(tileX, tileY)] then
                    list[i] = { tileX, tileY, ramp.tiles[i] }
                end
            end
            if list[1] and list[2] and list[3] then place(plane, map, list) end
        end
    end), function(map, x, y)
        local ramp = rampOf[map.tile(x, y)]
        if not ramp then return end
        local edges, list, changes = {}, {}, {}
        for i = 1, 3 do
            local tileX, tileY = x + (i - ramp[2]) * ramp[1].x, y + (i - ramp[2]) * ramp[1].y
            if map.tile(tileX, tileY) == ramp[1].tiles[i] then
                edges[#edges + 1] = { tileX, tileY, choices.hill[ramp[1].edge] }
            end
        end
        chooseVariants(map, edges, list)
        for _, change in pairs(list) do changes[#changes + 1] = change end
        return changes
    end)

    local function bridge(name, name_PL, overWater, overPit)
        brush(name, name_PL, overWater, eachTile(function(plane, x, y)
            local map = open(plane)
            local kind, pattern = map.meaning(x, y)
            if kind ~= WATER and kind ~= PIT then return end
            local tile = pattern == "1111" and (kind == WATER and overWater or overPit) or BRIDGE_ENDS[pattern]
            if tile then place(plane, map, { { x, y, tile } }) end
        end), function(map, x, y)
            local tile = map.tile(x, y)
            local kind = map.meaning(x, y)
            if bridgeEnds[tile] then return { { x, y, choices[kind][bridgeEnds[tile]][1] } } end
            if tile == overWater or tile == overPit then return { { x, y, insideTile(kind, x, y) } } end
        end)
    end
    bridge("Bridge", "Most", 257, 259)
    bridge("Crumbling bridge", "Kruszący się most", 261, 262)
    bridge("Moving bridge", "Ruchomy most", 263, 265)

    -- Things with one tile for ground and one for dirt.
    local function thing(name, name_PL, onGround, onDirt)
        local own = {}
        for _, tile in ipairs(onGround) do own[tile] = true end
        for _, tile in ipairs(onDirt) do own[tile] = true end
        brush(name, name_PL, onGround[1], withinTiles(function(plane, x, y)
            local map = open(plane)
            local surface = onSurface(map, x, y)
            local list = surface == GROUND and onGround or surface == DIRT and onDirt
            if list then place(plane, map, { { x, y, list[chance(x, y, #list) + 1] } }) end
        end), without(own))
    end
    thing("Rock", "Skała", { 77, 78, 79, 80 }, { 81, 82, 83, 84 })
    brush("Giant rock", "Wielka skała", 290, function(plane, x, y, _, width, height)
        local columns, lines = width and math.max(1, math.floor(width / 3)) or 1, height and math.max(1, math.floor(height / 3)) or 1
        if width then x, y = x + 1, y + 1 end
        for n = 0, columns * lines - 1 do
            local centerX, centerY = x + n % columns * 3, y + math.floor(n / columns) * 3
            local map, allowed, fits = open(plane), allowedTiles(plane), true
            for i = 0, 8 do
                local tileX, tileY = centerX - 1 + i % 3, centerY - 1 + math.floor(i / 3)
                if allowed and map.tile(tileX, tileY) ~= wmOUTOFBOUND and not allowed(tileX, tileY) then fits = false end
            end
            if fits then
                local list = paint(map, centerX - 1, centerY - 1, 3, 3, GROUND, map.flatHeight(centerX, centerY))
                for i = 0, 8 do
                    local tileX, tileY = centerX - 1 + i % 3, centerY - 1 + math.floor(i / 3)
                    list[key(tileX, tileY)] = { tileX, tileY, 286 + i }
                end
                place(plane, map, list)
            end
        end
    end, function(map, x, y)
        local part = map.tile(x, y) - 286
        if part < 0 or part > 8 then return end
        local list = {}
        for i = 0, 8 do
            local tileX, tileY = x - part % 3 + i % 3, y - math.floor(part / 3) + math.floor(i / 3)
            if map.tile(tileX, tileY) == 286 + i then
                list[#list + 1] = { tileX, tileY, insideTile(GROUND, tileX, tileY) }
            end
        end
        return list
    end)
    thing("Hole", "Dziura", { 196 }, { 198 })
    thing("Spikes", "Kolce", { 191 }, { 192 })

    local arrows = {
        { "Up", "W górę", 205 }, { "Down", "W dół", 206 }, { "Left", "W lewo", 207 }, { "Right", "W prawo", 208 },
        { "All ways", "W każdą stronę", 209 }, { "Switched, up", "Przełączana, w górę", 201 },
        { "Switched, down", "Przełączana, w dół", 202 }, { "Switched, left", "Przełączana, w lewo", 203 },
        { "Switched, right", "Przełączana, w prawo", 204 },
    }
    local isArrow = {}
    for _, arrow in ipairs(arrows) do isArrow[arrow[3]] = true end
    brush("Arrow", "Strzałka", 205, withinTiles(function(plane, x, y, option)
        local map = open(plane)
        local surface = onSurface(map, x, y)
        if surface == GROUND or surface == DIRT then place(plane, map, { { x, y, arrows[option][3] } }) end
    end), without(isArrow), arrows, "Direction", "Kierunek")
    return result
end
