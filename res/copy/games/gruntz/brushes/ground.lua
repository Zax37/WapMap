-- The ground of Gruntz. It's described by corners of tiles: each has a surface (ground, dirt, water or a pit) and is low or up a
-- hill. A brush changes the corners under the cursor, and tiles that touch them follow. things.lua makes brushes of it.
--
-- include("ground") { corners = "round", tiles = include("area1tiles") }
--   corners   the set from corners.lua
--   tiles     how often tiles are used, and next to which others
--   flatDirt  the second ground consists of separate tiles, without edges
--   onDirt    edges with the second ground behind them, for use next to it
local GROUND, DIRT, WATER, PIT = "ground", "dirt", "water", "pit"
local openMap = include("map")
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
local isOnDirt = {}
for _, tile in ipairs(ON_DIRT) do isOnDirt[tile] = true end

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
local SEEN = 0.5 -- how much neighbours from the original maps matter, compared with seams
local KEEP = 2 -- how much worse an edge that was there before may be, and still stay

local key, split = include("terrain").key, include("terrain").split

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
        for _, tile in ipairs(ramp.tiles) do
            meaning[tile] = { "hill", ramp.edge }
            rampOf[tile] = ramp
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

    -- What's on the map, with changes that aren't placed yet.
    local function open(plane)
        local map = openMap(plane)
        local flatHeights = {}
        map.surfaces, map.heights, map.tile = {}, {}, map.get

        -- Changes tiles: a table of { x, y, tile }. What is known about corners has to be read anew then.
        function map.put(list)
            for _, change in pairs(list) do map.set(change[1], change[2], change[3]) end
            map.surfaces, map.heights, flatHeights = {}, {}, {}
        end

        -- The surface or "hill", and the pattern of corners; nothing for flat ground and for things that lie on it.
        function map.meaning(x, y)
            local tile = map.tile(x, y)
            local pattern = bridgeEnds[tile]
            if pattern then
                -- The same shore is used for water and for pits, so ask the neighbour under the bridge, then those along the shore.
                local i, j = 0, 0
                if pattern == "1100" then j = -1 elseif pattern == "0011" then j = 1
                elseif pattern == "1010" then i = -1 else i = 1 end
                for _, way in ipairs({ { i, j }, { j, i }, { -j, -i }, { 2 * j, 2 * i }, { -2 * j, -2 * i } }) do
                    local next = meaning[map.tile(x + way[1], y + way[2])]
                    if next and (next[1] == PIT or next[1] == WATER) then return next[1], pattern end
                end
                return WATER, pattern
            end
            if meaning[tile] then return meaning[tile][1], meaning[tile][2] end
        end

        -- The surface of a tile, or "hill", when it's always the same one.
        function map.kindOf(tile) return meaning[tile] and meaning[tile][1] end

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

        -- In the original maps some tiles don't agree about a corner, for example around a hole of one tile without edges. There
        -- it's ground, unless most of them say something else, and low.
        local function read(x, y)
            local k = key(x, y)
            local surface, votes, height = GROUND, 0, nil
            for i, offset in ipairs(OFFSETS) do
                local tileX, tileY = x - offset[1], y - offset[2]
                local tile = map.tile(tileX, tileY)
                if tile ~= wmOUTOFBOUND then
                    local kind, pattern = map.meaning(tileX, tileY)
                    local isOn = pattern and pattern:sub(i, i) == "1"
                    if kind == "hill" then
                        height = isOn and height ~= 0 and 1 or 0
                    elseif isOn then
                        surface, votes = kind, votes + 1
                    elseif kind or plain[GROUND][tile] then
                        votes = votes - 1
                    end
                end
            end
            map.surfaces[k] = votes > 0 and surface or GROUND
            map.heights[k] = height or UNKNOWN
        end

        function map.surface(x, y)
            if not map.surfaces[key(x, y)] then read(x, y) end
            return map.surfaces[key(x, y)]
        end

        -- Only corners of slopes are known to be low or high.
        function map.heightAt(x, y)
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
    -- `options.corner(x, y)` and `options.cell(x, y)` say which of the painted corners and tiles may change, all of them when missing.
    -- `options.reach` is how far from the painted tiles corners may change. With `options.careful` nothing else steps back, what's
    -- painted does. With `options.keeps` only heights change.
    local function paint(map, left, top, width, height, surface, level, options)
        local corner, cell, careful, reach = options.corner, options.cell, options.careful, options.reach
        local queue, touched, first = {}, {}, 1
        local sloped = {} -- tiles with a slope, now or after the change

        if level then
            -- Only slopes are lowered. In the middle of a hill ground stays up there, for example where water was.
            local onSlope = false
            for y = top, top + height do
                for x = left, left + width do onSlope = onSlope or map.heightAt(x, y) == 1 end
            end
            for y = top, top + height do
                for x = left, left + width do
                    if map.heightAt(x, y) == UNKNOWN then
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
                    if not level and map.heightAt(x, y) ~= UNKNOWN then level = map.heightAt(x, y) end
                end
            end
        end

        local function set(x, y, newSurface, newLevel)
            local oldSurface, oldLevel = map.surface(x, y), map.heightAt(x, y)
            if oldSurface == newSurface and oldLevel == newLevel then return end
            if x < left - reach or x > left + width + reach or y < top - reach or y > top + height + reach then return end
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
                        if map.heightAt(cornerX, cornerY) == UNKNOWN then map.heights[key(cornerX, cornerY)] = oldLevel end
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
            old[key(x, y)] = { map.surface(x, y), map.heightAt(x, y) }
            set(x, y, options.keeps and map.surface(x, y) or surface, map.heightAt(x, y) == UNKNOWN and UNKNOWN or level or UNKNOWN)
        end

        -- A tile can show one kind of edge. Where two would meet, the painted one stays and the other steps back.
        while queue[first] do
            local tileX, tileY = queue[first][1], queue[first][2]
            first = first + 1
            local surfaces, levels, others, own = {}, {}, {}, false
            for i, offset in ipairs(OFFSETS) do
                surfaces[i] = map.surface(tileX + offset[1], tileY + offset[2])
                levels[i] = map.heightAt(tileX + offset[1], tileY + offset[2])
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
                levels = levels .. (isSloped(x, y) and map.heightAt(x + offset[1], y + offset[2]) or 0)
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

    -- What lies in a place when there's nothing on it.
    local function bare(map, x, y)
        local kind, pattern = map.meaning(x, y)
        if kind and pattern ~= "1111" then return nil, choices[kind][pattern] end
        if kind then return insideTile(kind, x, y) end
        if area.flatDirt then
            -- Checkered ground has the same tile on the slant.
            local near = 0
            for i = -1, 1, 2 do
                for j = -1, 1, 2 do near = near + (plain[DIRT][map.tile(x + i, y + j)] and 1 or 0) end
            end
            return insideTile((isOnDirt[map.tile(x, y)] or near > 2) and DIRT or GROUND, x, y)
        end
        for _, offset in ipairs(OFFSETS) do
            if map.surface(x + offset[1], y + offset[2]) ~= DIRT then return insideTile(GROUND, x, y) end
        end
        return insideTile(DIRT, x, y)
    end

    -- Takes things away from places, a list of { x, y }.
    local function clear(map, places)
        local result, edges = {}, {}
        for _, place in ipairs(places) do
            local x, y = place[1], place[2]
            local tile, list = bare(map, x, y)
            if tile then result[key(x, y)] = { x, y, tile } else edges[#edges + 1] = { x, y, list } end
        end
        if edges[1] then chooseVariants(map, edges, result) end
        map.put(result)
    end

    -- Whether corner i of a tile lies on a surface or up a hill, or nothing when the tile doesn't say. A shore doesn't say how high it is.
    local function cornerOf(map, x, y, i, surface)
        local kind, pattern = map.meaning(x, y)
        if kind and (kind == "hill" or surface ~= "hill") then return kind == surface and pattern:sub(i, i) == "1" end
        if surface ~= "hill" and plain[GROUND][map.tile(x, y)] then return false end
    end
    -- Two tiles next to each other have to agree about the corners that they share, and a slope can't end beside a flat tile.
    local function fitsNext(map, x, y, way)
        local nextX, nextY = x + (way == 1 and 1 or 0), y + (way == 2 and 1 or 0)
        if map.tile(x, y) == wmOUTOFBOUND or map.tile(nextX, nextY) == wmOUTOFBOUND then return true end
        local first, last, nextFirst, nextLast = way == 1 and 2 or 3, 4, 1, way == 1 and 3 or 2
        for _, surface in ipairs({ DIRT, WATER, PIT, "hill" }) do
            local a, b = cornerOf(map, x, y, first, surface), cornerOf(map, nextX, nextY, nextFirst, surface)
            local c, d = cornerOf(map, x, y, last, surface), cornerOf(map, nextX, nextY, nextLast, surface)
            if a ~= nil and b ~= nil and (a ~= b or c ~= d) then return false end
            if surface == "hill" and (a == nil) ~= (b == nil) and (a ~= c or b ~= d) then return false end
        end
        return true
    end

    -- Whether all edges around the changes are whole. Those that weren't before don't count.
    local function isWhole(map, before)
        for k in pairs(map.touched) do
            local x, y = split(k)
            if map.tile(x, y) ~= before.tile(x, y) then
                for way = 1, 2 do
                    local i, j = x - (way == 1 and 1 or 0), y - (way == 2 and 1 or 0)
                    if not fitsNext(map, x, y, way) and fitsNext(before, x, y, way)
                        or not fitsNext(map, i, j, way) and fitsNext(before, i, j, way) then return false end
                end
            end
        end
        return true
    end

    -- The pattern of a tile that is a part of an edge or lies inside of something.
    local function onSurface(map, x, y)
        local kind, pattern = map.meaning(x, y)
        if kind == "hill" or pattern and pattern ~= "1111" then return end
        if area.flatDirt and not kind then
            local tile = map.tile(x, y)
            if tile >= 9 and tile <= 36 or isOnDirt[tile] then return DIRT end
        end
        return kind or map.tile(x, y) >= 0 and GROUND or nil
    end

    return {
        GROUND = GROUND, DIRT = DIRT, WATER = WATER, PIT = PIT, OFFSETS = OFFSETS, RAMPS = RAMPS, BRIDGE_ENDS = BRIDGE_ENDS,
        plain = plain, rampOf = rampOf, bridgeEnds = bridgeEnds, chance = chance, insideTile = insideTile,
        open = open, paint = paint, clear = clear, isWhole = isWhole, onSurface = onSurface,
    }
end
