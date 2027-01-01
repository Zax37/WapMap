-- Floors that one can walk on. Besides its picture a tile has a shape of its floor, and some pictures have several tiles with different
-- ones. Which of them fits depends on what is beside it: where a post stands in a hollow of the ground, for example, the floor is flat.
-- So where the map changes, tiles give way to others with the same picture until the floor goes on from column to column as it does in
-- ground without anything on it. lib/pieces.lua uses it.
--
-- tiles.floors["left right"] = { tiles } are those with a floor that is so high at both edges, in halves of a tile from its top: "2 2" is
-- flat, right at the lower edge, and "0 1" goes down. Those in tiles.floors["."] have none, but others with their pictures do. When a
-- picture has several tiles in a list, the first one is the best.

local terrain = include("terrain")
local key, split = terrain.key, terrain.split
local abs, min, max, huge = math.abs, math.min, math.max, math.huge

local SHAPES = { "2 2", "0 1", "1 2", "2 1", "1 0", "0 2", "2 0", "." }
local GAP = 20 -- how bad it is when the floor doesn't go on, or isn't there
local NEW, OLD = 1, 1.5 -- and another tile in a place that changes anyway, or in one that wouldn't change
local BESIDE = 6 -- so many columns beside a change can get other tiles too, as many as the longest hollow has
local NEAR = 20 -- and in so many it shows whether the ground has a floor at all

return function(data, pictureOf, columnsOf)
    if not data.floors then return end
    -- [tile] = { height on the left, on the right }, [picture] = { { tile, left, right }, ... }, [picture] = its tile without a floor
    local shapes, ways, without = {}, {}, {}
    for _, shape in ipairs(SHAPES) do
        local left, right = shape:match("(%d) (%d)")
        local isThere = {}
        for _, tile in ipairs(data.floors[shape] or {}) do
            local picture = pictureOf(tile)
            if left then
                shapes[tile], ways[picture] = { tonumber(left), tonumber(right) }, ways[picture] or {}
                if not isThere[picture] then table.insert(ways[picture], { tile, tonumber(left), tonumber(right) }) end
            elseif not isThere[picture] then
                without[picture] = tile
            end
            isThere[picture] = true
        end
    end

    -- Floors of a column around a row, { { left, right, price, { { x, y, tile }, ... } }, ... } with heights from the top of the map. With
    -- `priceOf`, which tells how bad another tile is in a place, or nothing when there can't be one, also those that it could have.
    local function floorsOf(x, row, tileAt, priceOf)
        local list = {}
        for y = row - 1, row + 1 do
            local tile, above = tileAt(x, y), tileAt(x, y - 1)
            local now = shapes[tile]
            local function add(other, left, right)
                local price, changes = other == tile and 0 or priceOf(x, y), {}
                if other ~= tile then changes[1] = { x, y, other } end
                -- On a slope the one above would be found first.
                if price and shapes[above] and (left < 2 or right < 2) then
                    local free = priceOf and without[pictureOf(above)]
                    local more = free and priceOf(x, y - 1)
                    price, changes[#changes + 1] = more and price + more, { x, y - 1, free }
                end
                if price then list[#list + 1] = { 2 * y + left, 2 * y + right, price, changes } end
            end
            if now then add(tile, now[1], now[2]) end
            for _, way in ipairs(priceOf and ways[pictureOf(tile)] or {}) do
                if not now or way[2] ~= now[1] or way[3] ~= now[2] then add(way[1], way[2], way[3]) end
            end
        end
        return list
    end

    -- Does the floor go on from one column to the next one, which is `rise` lower?
    local function isJoined(list, next, rise)
        for _, one in ipairs(list) do
            for _, other in ipairs(next) do if one[2] == other[1] + rise then return true end end
        end
        return false
    end

    local bare = {} -- [piece] = { floors of each of its columns when there's nothing on it }
    local function bareOf(piece, i)
        bare[piece] = bare[piece] or {}
        if not bare[piece][i] then
            local tiles = {}
            for _, cell in ipairs(piece.strips[i]) do tiles[cell[2]] = cell[3] end
            bare[piece][i] = piece.rows[i] and floorsOf(0, piece.rows[i], function(_, y) return tiles[y] or wmEMPTY end) or {}
        end
        return bare[piece][i]
    end

    -- [column] = { piece, number of its column, row of the piece }. Ground is made anew when it changes, so this can be kept.
    local function placesOf(chain)
        if not chain.places then
            chain.places = {}
            for _, part in ipairs(chain) do
                for i = 1, part[1].width do chain.places[part[2] + i - 1] = { part[1], i, part[3] } end
            end
        end
        return chain.places
    end

    -- Changes `changes`, { [key] = tile } for everything that is going to be put on the map, so that the floor of ground goes on.
    -- owners[key] is the ground or the thing that a tile belongs to then, `old` is all ground that was on the map before.
    return function(chains, map, changes, owners, old)
        local isTouched, first, last, isOld = {}, huge, -huge, {}
        for k in pairs(changes) do
            local x = split(k)
            isTouched[x], first, last = true, min(first, x), max(last, x)
        end
        for _, chain in ipairs(old) do isOld[chain] = true end
        local function tileAt(x, y) return changes[key(x, y)] or map.get(x, y) end
        -- Was something else where a column of old ground has its floor?
        local function isCovered(place, x)
            local piece, i, top = place[1], place[2], place[3]
            for _, cell in ipairs(piece.strips[i]) do
                local isNear = piece.rows[i] and abs(cell[2] - piece.rows[i]) <= 1
                if isNear and pictureOf(map.get(x, top + cell[2])) ~= pictureOf(cell[3]) then return true end
            end
            return false
        end

        local function mend(chain)
            local columns, places = columnsOf(chain), placesOf(chain)
            local left, right = max(0, chain.x1), min(map.width - 1, chain.x2)
            local from, shift = chain.from or isOld[chain] and { [chain] = true } or {}, chain.shift or { 0, 0 }
            local function isOwn(owner) return owner and (owner.chain or owner) == chain end
            -- Other ground that comes right above it doesn't change it.
            local function isChanged(x)
                local row = isTouched[x] and columns[x][1]
                for y = row and row - 2 or 0, row and row + 1 or -1 do
                    local k = key(x, y)
                    if changes[k] and changes[k] ~= map.get(x, y) and (not owners[k] or isOwn(owners[k])) then return true end
                end
                return false
            end
            -- Floors that were in a column before, or nothing when the ground wasn't there. And did anything cover them?
            local function oldFloors(x)
                local isMoved = not shift[3] or x >= shift[3] and x <= shift[4]
                local oldX, row = x - (isMoved and shift[1] or 0), columns[x][1] - (isMoved and shift[2] or 0)
                for ground in pairs(from) do
                    local under = columnsOf(ground)[oldX]
                    if under and under[1] == row then return floorsOf(oldX, row, map.get), isCovered(placesOf(ground)[oldX], oldX) end
                end
            end
            -- Some ground in the maps is only something to look at, without a floor. It stays like that, also where it gets longer.
            local function isPicture(x1, x2)
                local count = 0
                for ground in pairs(from) do
                    local under, parts = columnsOf(ground), placesOf(ground)
                    for x = max(0, ground.x1, x1 - shift[1] - NEAR), min(map.width - 1, ground.x2, x2 - shift[1] + NEAR) do
                        local row = under[x][1]
                        if row and row > 0 and row < map.height and #bareOf(parts[x][1], parts[x][2]) > 0 then
                            local hasNone = #floorsOf(x, row, map.get) == 0
                            if not hasNone or not isCovered(parts[x], x) then count = count + (hasNone and 1 or -1) end
                        end
                    end
                end
                return count > 0
            end
            local function priceOf(x, y)
                local k = key(x, y)
                return isOwn(owners[k]) and (changes[k] and NEW or OLD) or nil
            end
            -- The cheapest way over these columns: how bad it is, and its last floor, which knows the one before. Only tiles from `x3` to
            -- `x4` can change.
            local function walk(x1, x2, x3, x4)
                local before
                for x = x1, x2 do
                    local row, place, beside = columns[x][1], places[x], places[x - 1]
                    local was, wasCovered = oldFloors(x)
                    local usual = bareOf(place[1], place[2])
                    local list = floorsOf(x, row, tileAt, x3 and x >= x3 and x <= x4 and priceOf or nil)
                    -- It doesn't have to go on where it doesn't without anything on the ground either, or where it didn't before.
                    local isFree = not before or not isJoined(bareOf(beside[1], beside[2]), usual, 2 * (place[3] - beside[3]))
                    local isGap = before and before.was and was and not isJoined(before.was, was, 0)
                    local hadNone = was and #was == 0 and not wasCovered and #floorsOf(x, row, tileAt) == 0
                    list[#list + 1] = { false, false, #usual > 0 and not hadNone and GAP or 0, {} }
                    for _, one in ipairs(list) do
                        local isSame = isGap and not one[1] == (#was == 0)
                        for _, other in ipairs(before or { { price = 0 } }) do
                            local goesOn = isFree or one[1] and other[2] == one[1] or isSame and not other[1] == (#before.was == 0)
                            local price = other.price + one[3] + (goesOn and 0 or GAP)
                            if not one.price or price < one.price then one.price, one.before = price, other end
                        end
                    end
                    list.was, before = was, list
                end
                local best = before[1]
                for _, one in ipairs(before) do if one.price < best.price then best = one end end
                return best
            end
            local function beside(x, step, count)
                while count > 0 and x + step >= left and x + step <= right and columns[x + step][1] do x, count = x + step, count - 1 end
                return x
            end
            local x = max(left, first)
            while x <= min(right, last) do
                local x1, x2 = x, x
                if columns[x][1] and isChanged(x) then
                    -- Everything that changes here, with a few columns beside it. One more on both sides stays as it is.
                    local next = x
                    while next < right and columns[next + 1][1] and next - x2 <= 2 * BESIDE do
                        next = next + 1
                        if isChanged(next) then x2 = next end
                    end
                    if isPicture(x1, x2) then
                        for column = x1, x2 do
                            for y = columns[column][1] - 1, columns[column][1] + 1 do
                                local k, tile = key(column, y), tileAt(column, y)
                                if changes[k] and shapes[tile] and priceOf(column, y) then changes[k] = without[pictureOf(tile)] or tile end
                            end
                        end
                    else
                        local x3, x4 = beside(x1, -1, BESIDE), beside(x2, 1, BESIDE)
                        local now = walk(beside(x3, -1, 1), beside(x4, 1, 1))
                        local new = now.price > 0 and walk(beside(x3, -1, 1), beside(x4, 1, 1), x3, x4)
                        while new and new.price < now.price and new.before do
                            for _, one in ipairs(new[4]) do changes[key(one[1], one[2])] = one[3] end
                            new = new.before
                        end
                    end
                end
                x = x2 + 1
            end
        end

        for _, chain in ipairs(chains) do
            columnsOf(chain)
            if chain.x1 <= last and chain.x2 >= first then mend(chain) end
        end
    end
end
