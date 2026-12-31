-- Pictures that come in many sizes, such as houses with more or fewer floors. A level lists them in `varied`:
--
--     brushes = { "House" }     brushes that put such pictures on a map; their tiles belong together
--     examples = { rows, ... }  other tiles that these pictures have, and what else can stand next to what, written like a stamp
--     alike = { [261] = 266 }   tiles that can take each other's place
--     free = { [509] = true }   tiles that aren't such a picture when nothing else is there
--     strict = true             tiles are only joined when they are next to each other in a stamp or an example
--     hidden = true             other rules of the level find such pictures, here they are only stretched
--
-- All tiles that are joined are one picture then, whatever its size is. Things and lines from a stamp, like a roof or a fence at a
-- wall, belong to it when they stand next to it as they do in a stamp. It's stretched by repeating rows or columns, or by leaving some
-- out, but only so that no tiles meet that don't do so in the picture itself or somewhere in the stamps and examples.

local terrain = include("terrain")
local key = terrain.key
local min, max, abs = math.min, math.max, math.abs
local LARGEST = 48 -- the most tiles in a row or a column
local NOTHING = 0 -- what is around a picture, in pairs of neighbours
local STEPS = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }

-- `tools.stamps(name)` returns the pictures of a brush and the brush, `tools.read(rows)` turns rows into such a picture, and
-- `tools.isOther(tile)` tells if a tile can also be there without the picture. These tiles are only joined as in a stamp.
return function(families, tools)
    local familyOf, result = {}, {}

    local function learn(family, stamp)
        local at = {}
        table.insert(family.pictures, stamp)
        for _, cell in ipairs(stamp) do
            if cell.own then
                at[key(cell[1], cell[2])] = cell[3]
                family.set[cell[3]], familyOf[cell[3]] = true, family
            end
        end
        for y = -1, stamp.height - 1 do
            for x = -1, stamp.width - 1 do
                local own = at[key(x, y)]
                family.link(family.across, own, at[key(x + 1, y)])
                family.link(family.down, own, at[key(x, y + 1)])
            end
        end
    end

    for _, family in ipairs(families) do
        local alike = family.alike or {}
        family.set, family.across, family.down, family.own, family.pictures = {}, {}, {}, {}, {}
        function family.link(pairsOf, one, other)
            one, other = one and (alike[one] or one) or NOTHING, other and (alike[other] or other) or NOTHING
            pairsOf[one] = pairsOf[one] or {}
            pairsOf[one][other] = (pairsOf[one][other] or 0) + 1
        end
        -- How often this is somewhere, or nothing.
        function family.meets(pairsOf, one, other)
            local list = pairsOf[one and (alike[one] or one) or NOTHING]
            return list and list[other and (alike[other] or other) or NOTHING]
        end
        for _, name in ipairs(family.brushes or {}) do
            local stamps, brush = tools.stamps(name)
            local tiles = {}
            for _, stamp in ipairs(stamps) do
                learn(family, stamp)
                for _, cell in ipairs(stamp) do if cell.own then tiles[cell[3]] = true end end
            end
            local size = stamps[1] or { width = 0, height = 0 }
            family.own[#family.own + 1] = { brush = brush, tiles = tiles, width = size.width, height = size.height }
        end
        for _, rows in ipairs(family.examples or {}) do learn(family, tools.read(rows)) end
        for tile in pairs(alike) do family.set[tile], familyOf[tile] = true, family end
    end

    -- Do two tiles next to each other belong to one picture?
    local function joins(family, one, other, dx, dy)
        if not family.strict and not tools.isOther(one) and not tools.isOther(other) then return true end
        if dx < 0 or dy < 0 then one, other = other, one end
        return family.meets(dx ~= 0 and family.across or family.down, one, other)
    end

    -- The picture that a tile is a part of: a stamp and its upper left corner. Nothing when only a roof or a fence is there.
    local function read(map, x, y, family)
        local list, seen = { { x, y, map.get(x, y) } }, { [key(x, y)] = true }
        local x1, y1, x2, y2, isPicture = x, y, x, y, false
        for _, cell in ipairs(list) do -- it grows on the way
            if not isPicture and family.free then isPicture = not family.free[cell[3]] end
            if not isPicture and not family.free then isPicture = not tools.isOther(cell[3]) end
            for _, step in ipairs(STEPS) do
                local column, row = cell[1] + step[1], cell[2] + step[2]
                local k = key(column, row)
                if not seen[k] then
                    local tile = map.get(column, row)
                    if familyOf[tile] == family and joins(family, cell[3], tile, step[1], step[2]) then
                        seen[k] = true
                        list[#list + 1] = { column, row, tile }
                        x1, y1, x2, y2 = min(x1, column), min(y1, row), max(x2, column), max(y2, row)
                        if x2 - x1 >= LARGEST or y2 - y1 >= LARGEST then return list end
                    end
                end
            end
        end
        if not isPicture then return list end
        table.sort(list, function(a, b) return a[2] < b[2] or a[2] == b[2] and a[1] < b[1] end)
        local stamp, brush, most = { width = x2 - x1 + 1, height = y2 - y1 + 1, count = #list, varied = family }, nil, nil
        for i, cell in ipairs(list) do stamp[i] = { cell[1] - x1, cell[2] - y1, cell[3], own = true } end
        -- It's called like the brush that has the most of its tiles, or a picture that is nearly as big.
        for _, one in ipairs(family.own) do
            local count = -min(0.9, (abs(one.width - stamp.width) + abs(one.height - stamp.height)) / 100)
            for _, cell in ipairs(list) do if one.tiles[cell[3]] then count = count + 1 end end
            if not most or count > most then brush, most = one.brush, count end
        end
        stamp.brush = brush
        return list, stamp, x1, y1
    end

    function result.find(map, x, y)
        local family = familyOf[map.get(x, y)]
        if not family or family.hidden then return end
        local known = map.pictures
        if not known or known.version ~= map.version then
            known = { version = map.version }
            if map.version then map.pictures = known end
        end
        local one = known[key(x, y)]
        if one == nil then
            local list, stamp, left, top = read(map, x, y, family)
            one = stamp and { stamp = stamp, left = left, top = top, cells = {} } or false
            for i, cell in ipairs(list) do
                local k = key(cell[1], cell[2])
                known[k] = one
                if one then one.cells[i] = k end
            end
        end
        if one then return one.cells, one.stamp, one.left, one.top end
    end
    function result.has(tile) return familyOf[tile] ~= nil and not familyOf[tile].hidden end
    -- Does everything stand next to what it can in a picture?
    function result.isWhole(stamp)
        local family, at = stamp.varied, {}
        for _, cell in ipairs(stamp) do at[key(cell[1], cell[2])] = cell[3] end
        for _, cell in ipairs(stamp) do
            local x, y, tile = cell[1], cell[2], cell[3]
            if not family.meets(family.across, tile, at[key(x + 1, y)]) or not family.meets(family.down, tile, at[key(x, y + 1)])
                or not family.meets(family.across, at[key(x - 1, y)], tile) or not family.meets(family.down, at[key(x, y - 1)], tile) then
                return false, x, y
            end
        end
        return true
    end

    function result.familyOf(stamp)
        if stamp.varied then return stamp.varied end
        for _, cell in ipairs(stamp) do if cell.own and familyOf[cell[3]] then return familyOf[cell[3]] end end
    end
    local function readTiles(stamp)
        local at = {}
        for _, cell in ipairs(stamp) do if cell.own then at[key(cell[1], cell[2])] = cell[3] end end
        return at
    end
    -- Rows of a picture, or columns, together with those of all stamps and examples that are as wide: { tiles by place, own =
    -- its number in the picture }. Next to each one is the one that follows it there.
    local function readLines(family, stamp, isRows)
        local lines, count, width = {}, isRows and stamp.height or stamp.width, isRows and stamp.width or stamp.height
        local function add(picture, isOwn)
            local at = readTiles(picture)
            for i = 0, (isRows and picture.height or picture.width) - 1 do
                local line = { own = isOwn and i or nil, isFirst = i == 0 }
                for n = 0, width - 1 do line[n] = at[isRows and key(n, i) or key(i, n)] end
                lines[#lines + 1] = line
            end
        end
        add(stamp, true)
        for _, other in ipairs(family.pictures) do
            if (isRows and other.width or other.height) == width then add(other) end
        end
        return lines, count, width
    end
    -- Which lines make a picture with `wanted` of them, or with as many as there can be: a list of lines and their number. The first and
    -- the last one stay. What is repeated, added or left out is as near as it can be to the end that is dragged.
    local function repeatLines(family, stamp, isRows, wanted, fromStart)
        local lines, count, width = readLines(family, stamp, isRows)
        local jumps, along, across = {}, {}, {} -- the last two are pairs of neighbours in the picture itself
        local alongAll, acrossAll = isRows and family.down or family.across, isRows and family.across or family.down
        for i = 1, count do
            for n = 0, width - 1 do
                family.link(along, lines[i][n], i < count and lines[i + 1][n])
                family.link(across, lines[i][n], n < width - 1 and lines[i][n + 1])
            end
        end
        local function goesAlong(one, other) return family.meets(along, one, other) or family.meets(alongAll, one, other) end
        local function goesAcross(one, other) return family.meets(across, one, other) or family.meets(acrossAll, one, other) end
        -- Can a line follow another one? They have to touch somewhere.
        local function follows(one, other)
            local isJoined = false
            for n = 0, width - 1 do
                if (one[n] or other[n]) and not goesAlong(one[n], other[n]) then return false end
                isJoined = isJoined or one[n] ~= nil and other[n] ~= nil
            end
            return isJoined
        end
        -- A new line that fits between two others and, if possible, next to itself, from the most common tiles.
        local function between(one, other)
            local best = { { false, 0 } } -- tiles in a place: { tile, cost, the one before it }
            for n = 0, width - 1 do
                local new, isEmpty = {}, not one[n] and not other[n]
                local function add(tile)
                    local own = tile ~= NOTHING and tile or nil
                    if not isEmpty and not goesAlong(own, other[n]) then return end
                    local often = own and goesAlong(own, own)
                    local cost = isEmpty and 0 or 1 / (1 + (often or 0)) + (own and not often and 1 or 0)
                    local least
                    for _, last in ipairs(best) do
                        local before = last[1] or nil
                        if (not before and not own) or goesAcross(before, own) then
                            if not least or last[2] + cost < least[2] then least = { own or false, last[2] + cost, last } end
                        end
                    end
                    new[#new + 1] = least
                end
                if isEmpty then
                    add(NOTHING)
                else
                    local list, seen = {}, {}
                    for _, pairsOf in ipairs({ along, alongAll }) do
                        for tile in pairs(pairsOf[one[n] and ((family.alike or {})[one[n]] or one[n]) or NOTHING] or {}) do
                            if not seen[tile] then list[#list + 1], seen[tile] = tile, true end
                        end
                    end
                    table.sort(list)
                    for _, tile in ipairs(list) do add(tile) end
                end
                best = new
            end
            local least
            for _, last in ipairs(best) do
                if (not last[1] or goesAcross(last[1], nil)) and (not least or last[2] < least[2]) then least = last end
            end
            if not least then return end
            local line = { isFirst = true }
            for n = width - 1, 0, -1 do
                line[n] = least[1] or nil
                least = least[3]
            end
            return line
        end
        for i = 1, count - 1 do lines[#lines + 1] = wanted > count and between(lines[i], lines[i + 1]) or nil end
        for i, line in ipairs(lines) do
            jumps[i] = {}
            local far = (fromStart and i or count + 1 - i) / 100
            for j, other in ipairs(lines) do
                if j == i + 1 and not other.isFirst then
                    jumps[i][#jumps[i] + 1] = { j, 0 }
                elseif follows(line, other) then
                    jumps[i][#jumps[i] + 1] = { j, 1 + (line.own and far or 0) + (other.own and 0 or 0.5) }
                end
            end
        end
        local best, from = { { 0 } }, {}
        for n = 2, max(count, wanted) do
            best[n], from[n] = {}, {}
            for i = 1, #lines do
                local cost = best[n - 1][i]
                for _, jump in ipairs(cost and jumps[i] or {}) do
                    local j, new = jump[1], cost + jump[2]
                    if not best[n][j] or new < best[n][j] then best[n][j], from[n][j] = new, i end
                end
            end
        end
        for n = wanted, count, wanted < count and 1 or -1 do
            if n >= 1 and best[n][count] then
                local list, line = {}, count
                for i = n, 1, -1 do
                    list[i] = lines[line]
                    line = i > 1 and from[i][line]
                end
                return list, n
            end
        end
    end

    -- Sides that can be dragged: a house grows up from the ground.
    local known = {} -- by all tiles of a picture
    function result.sides(stamp)
        local family = result.familyOf(stamp)
        if not family then return "" end
        local list = { stamp.width }
        for _, cell in ipairs(stamp) do list[#list + 1] = cell.own and cell[1] .. " " .. cell[2] .. " " .. cell[3] or "" end
        local name = table.concat(list, ",")
        if not known[name] then
            local sides = ""
            for _, isRows in ipairs({ false, true }) do
                local count = isRows and stamp.height or stamp.width
                local _, more = repeatLines(family, stamp, isRows, count + 2)
                local _, less = repeatLines(family, stamp, isRows, max(1, count - 2))
                if more ~= count or less ~= count then sides = sides .. (isRows and "t" or "lr") end
            end
            known[name] = sides
        end
        return known[name]
    end

    -- The same picture in another size, or in the nearest one that is possible. Also returns a function that tells how far a tile of
    -- the old one has gone, when both have the same corner that isn't dragged.
    function result.resize(stamp, width, height, fromLeft, fromTop)
        local family = result.familyOf(stamp)
        if not family then return end
        local new, columns, rows = stamp, nil, nil
        local function rebuild(isRows, wanted, fromStart)
            local list, count = repeatLines(family, new, isRows, wanted, fromStart)
            local old = new
            new = { width = isRows and old.width or count, height = isRows and count or old.height, brush = stamp.brush, varied = family }
            for i = 1, count do
                for n = 0, (isRows and old.width or old.height) - 1 do
                    if list[i][n] then new[#new + 1] = { isRows and n or i - 1, isRows and i - 1 or n, list[i][n], own = true } end
                end
            end
            new.count = #new
            return function(own)
                local best
                for i, line in ipairs(list) do
                    local far = i - 1 - own + (fromStart and (isRows and old.height or old.width) - count or 0)
                    if line.own == own and (not best or abs(far) < abs(best)) then best = far end
                end
                return best
            end
        end
        columns = width ~= stamp.width and rebuild(false, width, fromLeft)
        rows = height ~= stamp.height and rebuild(true, height, fromTop)
        return new, function(x, y)
            local dx, dy = 0, 0
            if columns then dx = columns(x) end
            if rows then dy = rows(y) end
            if dx and dy then return dx, dy end
        end
    end
    return result
end
