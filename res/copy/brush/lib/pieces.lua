-- Ground made of pieces that follow each other, as in Lomax: flat ones, slopes and both ends. Not every piece can come after every
-- other one, so a brush looks for a way through them: from what is already on the map, or from an end, to another end, as near as
-- possible to where it was painted. Things such as trees change tiles of the ground under them and only fit in some places of it.
--
--     local pieces = include("pieces") { tiles = include("villagetiles"), near = 12, reach = 60, spans = "c" }
--
-- tiles.pieces is a list of { name =, from = "states", to = "state", rise =, floor =, kind =, cost =, columns... }. Without `from` or
-- `to` a piece is an end. Each column is { row of its first tile, tiles... }, counted from the floor on the left of the piece; -1 is
-- a hole. `rise` is how much lower the floor is behind the piece, `floor` has its row in each column, false where nothing can stand.
-- `like` has names of columns that look the same to things, so that what stands on one of them can stand on the other. `cost` tells how
-- rare the piece is after each of these states, or after all of them when it's a number: ground looks like in the maps of the game when
-- a piece that comes n times less often than the most usual one there costs ln n.
--
-- A column can have `down = { tiles }` too: earth below it that ends where other ground begins. The last tiles, as many as `again` of
-- the piece, repeat to the bottom of the map; in a column with fewer rows than others nothing does. tiles.fill are other pictures that
-- can be there, such as stones, and tiles.feet[picture] = tile is what the floor of the other ground looks like with earth above it,
-- `foot = tile` of a column what it looks like below this one. Earth stands on floors without such tiles only when there's no other way,
-- and without tiles.feet it can't stand on other ground. `beside = { 1 or -1, tiles }` is what comes in the next or the previous column
-- in the same rows, where there's only tiles.plain, for example the edges of stones.
-- `joints = { [name of the piece before] = { { -1 or 0, row, tile }, ... } }` is what looks different where this piece comes after that
-- one: in the last column of that piece or in the first one of this piece, counted from the floor on the left of this piece.
-- All earth between two ends has to reach the same ground, or the bottom of the map; after a piece with `apart` it can be another one.
-- With `tip = { tiles }` earth doesn't repeat: when `down` is too short to reach anything, the tip hangs in the air instead of it.
-- tiles.stands[picture][picture of a floor] = tile are the only floors that such earth can stand on, with its last tile above them.
-- tiles.things[name] is a list of variants { on = "columns of the ground", x =, columns... }, `x` is where its first column is.
-- tiles.same[tile] is a tile with the same picture and another collision, tiles.other[picture] a list of those that it can be instead of.
-- In some maps everything below the ground is filled with tiles.below, and its lowest tiles look like tiles.closed[picture] then.
--
-- `near` is how far from the floor something painted still changes this ground instead of making another one, `reach` how far to the
-- sides it can change, `spans` a kind of ground that goes from edge to edge of the map, such as clouds. `instead[kind]` is a kind of
-- ground for places where there's no room for the earth of another kind. `period` is the length of the longest part that repeats, when
-- it isn't made of pieces of one column. `split[kind]` is how bad it is to put ground of its own in the place of a part of other
-- ground that is a bit lower or higher, instead of joining them; it's much for ground with slopes and little for rocks. A piece with
-- `link` only joins ground, so it isn't bad to lose it.
--
-- Ground on the map is a list of { piece, x, y } from left to right. Its `first` and `last` tell where it stops: "end", "edge" of the
-- map or "rest", which is something unknown that it has to go on with.

local terrain = include("terrain")
local openMap = include("map")

local HOLE = -1
local HIGHEST = 16 -- rows above the floor that things can take
local MOST = 4096 -- pieces and variants of things
local EARTH = 4 -- rows of earth that tell what ground it is
local LEAST = 3 -- rows of ground that have to be on the map, so that it can be recognized
local SHOWN = 5 -- columns and rows of ground in the picture of a brush
-- How bad it is when ground is a row away from where it was painted, to change or remove a column of it, one that is only a link, or
-- to have another kind there.
local FAR, CHANGED, GONE, LINK, OTHER = 8, 3, 40, 10, 3
-- And for a column of earth to stand on a floor that no tile fits, such as a slope, or to go through a thing below.
local UNEVEN, CROSSED = 40, 25
local LOOSE, COVERED = 25, 5 -- and for a column of ground under a thing to get another shape, or for a tile of a thing to be covered
local MOST_CHANGES = 400 -- how bad it can be, for the first column that was painted
local SPLIT = 120 -- and for ground of its own in the place of a part of other ground, when the level doesn't tell
-- How far from the mouse a thing can be, and how much the ground can change, when it has to make room for the thing. Without ground
-- the thing brings its own, and that's how bad it can be.
local AWAY, ROOM, ISLAND = 6, 36, 60
local END, EDGE = { 1 }, { 0.5 } -- ground that is finished, and ground that goes on behind the edge of the map
local AIR = "air" -- what a tip stands on
local SIDES = { { -1, 0 }, { 1, 0 }, { 0, 1 }, { 0, -1 } }
local floor, min, max, abs, huge = math.floor, math.min, math.max, math.abs, math.huge
local key, split = terrain.key, terrain.split

local function words(text)
    local list = {}
    for word in (text or ""):gmatch("%S+") do list[#list + 1] = word end
    return list
end

local function addTo(list, name, value)
    list[name] = list[name] or {}
    table.insert(list[name], value)
end

return function(level)
    local data = level.tiles
    local same, near, reach, spans, instead = data.same or {}, level.near or 5, level.reach or 30, level.spans, level.instead or {}
    local other, fill = {}, {} -- [picture] = { [picture that it can be instead of] = true }, pictures of earth
    local unusual = {} -- [picture] = { pictures that can be instead of it }
    for picture, list in pairs(data.other or {}) do
        other[picture] = {}
        for _, usual in ipairs(list) do
            other[picture][usual] = true
            addTo(unusual, usual, picture)
        end
    end
    for _, picture in ipairs(data.fill or {}) do fill[picture] = true end
    local follow, precede, starts = {}, {}, {} -- pieces by the state before and after them, and those that can begin ground
    local where, thingAt = {}, {} -- [picture] = { { piece or variant, cell }, ... }
    local looksAt = {} -- [name of a column] = { { piece, number }, ... } of all columns like that
    local hasEarth, lowest = false, 0
    local closed = data.closed or {}
    local depths = {} -- [picture] = { [row below the floor where it can be] = true }
    local looksLike = {} -- [name of a column] = { [row below the floor] = { cells of all columns like that } }
    local period, widest = level.period or 1, 1 -- the longest part that repeats, the widest piece
    local steepest, uneven = 0, 0 -- how many rows a piece goes up or down for each of its columns, and how far its floor is from its ends

    local function pictureOf(tile) return same[tile] or tile end

    -- Cells of a piece or a thing: { x, y, tile, picture =, also = pictures that can be there because of a thing }.
    -- `strips` has those of each column, with its first and last row.
    local function readCells(columns, left)
        local cells, strips = {}, {}
        for i, column in ipairs(columns) do
            local strip = { x = left + i - 1, top = column[1], bottom = column[1] + #column - 2 }
            for j = 2, #column do
                if column[j] ~= HOLE then
                    strip[#strip + 1] = {
                        strip.x, column[1] + j - 2, column[j], picture = pictureOf(column[j]), also = {}, weight = j < 6 and 2 or 1,
                    }
                    cells[#cells + 1] = strip[#strip]
                end
            end
            strips[i] = strip
        end
        return cells, strips
    end

    for n, piece in ipairs(data.pieces) do
        local rows = piece.floor
        piece.index, piece.width = n, #piece
        piece.cells, piece.strips = readCells(piece, 0)
        piece.rise, piece.kind = piece.rise or 0, piece.kind or "g"
        widest, steepest = max(widest, piece.width), max(steepest, abs(piece.rise) / #piece)
        piece.rows, piece.names, piece.before, piece.costs = {}, {}, {}, {}
        for i = 1, piece.width do
            piece.rows[i] = not rows and 0 or rows[i]
            uneven = max(uneven, abs(piece.rows[i] or 0))
            piece.names[i] = piece.width == 1 and piece.name or piece.name .. "/" .. i
        end
        piece.tops, piece.lows = {}, {} -- pictures of its floor, the lowest row of each column
        for _, cell in ipairs(piece.cells) do
            if cell[2] == piece.rows[cell[1] + 1] then piece.tops[cell[1] + 1] = cell.picture end
            piece.lows[cell[1] + 1] = max(piece.lows[cell[1] + 1] or -huge, cell[2])
        end
        piece.looks, piece.downs = words(piece.like), {}
        local bottom = 0
        for _, column in ipairs(piece) do bottom = max(bottom, column.down and column[1] + #column + #column.down or 0) end
        for i, column in ipairs(piece) do
            local look = piece.looks[i]
            piece.looks[i] = look and look ~= "." and look or piece.names[i]
            addTo(looksAt, piece.looks[i], { piece, i })
            if column.down then
                local again, isWhole = column[1] + #column + #column.down == bottom and piece.again or 0, true
                hasEarth = true
                for _, tile in ipairs(column.down) do
                    if tile == HOLE then isWhole = false else fill[pictureOf(tile)] = true end
                end
                for _, tile in ipairs(column.tip or {}) do fill[pictureOf(tile)] = true end
                for j = 2, #(column.beside or {}) do fill[pictureOf(column.beside[j])] = true end
                piece.downs[#piece.downs + 1] = {
                    x = i - 1, y = column[1] + #column - 1, again = again, tiles = column.down, tip = column.tip, foot = column.foot,
                    beside = column.beside,
                    holds = again > 0 or column.tip and isWhole, -- it has to stand on something
                }
            end
        end
        for i, state in ipairs(words(piece.from)) do
            piece.before[state] = true
            piece.costs[state] = type(piece.cost) == "table" and piece.cost[i] or piece.cost or 0
            addTo(follow, state, piece)
        end
        if not piece.from then
            piece.costs.none = piece.cost or 0
            starts[#starts + 1] = piece
        end
        if piece.to then addTo(precede, piece.to, piece) end
        for _, cell in ipairs(piece.cells) do
            local look, row = piece.looks[cell[1] + 1], cell[2] - (piece.rows[cell[1] + 1] or 0)
            addTo(where, cell.picture, { piece, cell })
            depths[cell.picture], looksLike[look] = depths[cell.picture] or {}, looksLike[look] or {}
            depths[cell.picture][row] = true
            addTo(looksLike[look], row, cell)
        end
    end

    -- The number of a tile in a column of earth, for a row counted from 0.
    local function numberAt(down, row)
        local count = #down.tiles
        return row < count and row + 1 or down.again > 0 and count - down.again + 1 + (row - count) % down.again
    end
    local function earthAt(down, row, isTip)
        if isTip then return down.tip[row + 1] end
        return down.tiles[numberAt(down, row)]
    end

    -- What a column of earth stands on, when there's `under` as many rows below as `far`: ground with this floor, false for something
    -- unknown or nothing, which is the bottom of the map. AIR is for its tip, and nothing for earth that can't be there. The second
    -- value is the tile that the floor gets, if any. `last` is what the map has now in the last row above it.
    local function standOf(down, far, under, top, last)
        if not down.tip then
            if under and not data.feet then return end
            local foot = data.feet and data.feet[top]
            return under == nil and 0 or under, foot and down.foot or foot
        end
        if far > #down.tiles then return AIR end
        if under == nil then return 0 end
        if under == false and fill[pictureOf(last)] then return false end
        local own = earthAt(down, far - 1)
        local foot = under and own and data.stands and data.stands[pictureOf(own)]
        foot = foot and foot[top]
        if foot then return under, foot end
        return far >= #down.tip and AIR or nil
    end

    -- A piece of one column that goes on straight, after or before a state.
    local function flat(list, kind)
        for _, piece in ipairs(list or {}) do
            if piece.width == 1 and piece.kind == kind and piece.from and piece.to then return piece end
        end
    end
    for _, piece in ipairs(data.pieces) do
        local one, count = piece, 1
        while one and one.width == 1 and one.to and not piece.before[one.to] and count < 64 do
            one, count = flat(follow[one.to], piece.kind), count + 1
        end
        if one and one.width == 1 and count < 64 then period = max(period, count) end
    end

    -- Pieces that a thing can stand on, for each kind of ground: lists of { piece, x, y } with `skip` columns before the thing and `row` of
    -- the floor under it.
    local function basesOf(variant)
        local result, best, on = {}, {}, variant.on
        local function go(parts, width, rise, skip, cost)
            local last = parts[#parts]
            for i = last[2] + 1, width do
                if i > skip and on[i - skip] and last[1].looks[i - last[2]] ~= on[i - skip] then return end
            end
            if width - skip < #on then
                for _, piece in ipairs(follow[last[1].to] or {}) do
                    if piece.looks[1] == on[width - skip + 1] then
                        parts[#parts + 1] = { piece, width, rise }
                        go(parts, width + piece.width, rise + piece.rise, skip, cost + piece.costs[last[1].to])
                        parts[#parts] = nil
                    end
                end
                return
            end
            local first = parts[1][1]
            local base = {
                variant = variant, width = width, rise = rise, skip = skip, row = first.rows[skip + 1] or 0, cost = cost,
                from = first.from, before = first.before, to = last[1].to,
            }
            for i, part in ipairs(parts) do base[i] = part end
            local kind = first.kind .. " " .. last[1].kind
            if not best[kind] or width < result[best[kind]].width then
                best[kind] = best[kind] or #result + 1
                result[best[kind]] = base
            end
        end
        for _, one in ipairs(looksAt[on[1]] or {}) do go({ { one[1], 0, 0 } }, one[1].width, one[1].rise, one[2] - 1, 0) end
        return result
    end

    local count, names = 0, {}
    for name in pairs(data.things or {}) do names[#names + 1] = name end
    table.sort(names) -- so that everything goes the same way each time
    for _, name in ipairs(names) do
        for _, variant in ipairs(data.things[name]) do
            count = count + 1
            variant.name, variant.on, variant.index = name, words(variant.on), #data.pieces + count
            variant.cells, variant.strips = readCells(variant, variant.x or 0)
            -- Columns of the two lowest rows above the floor, and the lower one of these. They show in a map where it stands.
            local left, right, row = huge, -huge, -HIGHEST
            for _, cell in ipairs(variant.cells) do
                addTo(thingAt, cell.picture, { variant, cell })
                if cell[2] <= 0 then row = max(row, cell[2]) end
            end
            for _, cell in ipairs(variant.cells) do
                if cell[2] == row or cell[2] == row - 1 then left, right = min(left, cell[1]), max(right, cell[1]) end
            end
            variant.foot, lowest = { left, right, row }, min(lowest, row - 1)
            variant.bases = basesOf(variant)
            -- Tiles that it changes in the ground still belong to it.
            for _, base in ipairs(variant.bases) do
                for _, part in ipairs(base) do
                    for i = 1, part[1].width do
                        for _, own in ipairs(variant.cells) do
                            if own[1] == part[2] + i - 1 - base.skip then
                                local row = own[2] + base.row - part[3] - (part[1].rows[i] or 0)
                                for _, cell in ipairs(looksLike[part[1].looks[i]][row] or {}) do
                                    cell.also[own.picture] = true
                                    for _, picture in ipairs(unusual[own.picture] or {}) do cell.also[picture] = true end
                                end
                            end
                        end
                    end
                end
            end
        end
    end

    -- A number for a part of ground, or a thing, in its place.
    local function idOf(part)
        local object = part.variant or part[1]
        return key(part.x or part[2], part.y or part[3]) * MOST + object.index
    end

    -- [x] = { row of the floor or false, kind, name of the column, picture of the floor, only a link between other ground }
    local function columnsOf(chain)
        if chain.columns then return chain.columns end
        chain.columns = {}
        for _, part in ipairs(chain) do
            local piece = part[1]
            for i = 1, piece.width do
                local row = piece.rows[i]
                chain.columns[part[2] + i - 1] = { row and part[3] + row, piece.kind, piece.looks[i], piece.tops[i], piece.link }
            end
        end
        chain.x1, chain.x2 = chain[1][2], chain[#chain][2] + chain[#chain][1].width - 1
        return chain.columns
    end

    local function isInside(map, variant, x, y)
        local foot = variant.foot
        return x + foot[1] >= 0 and x + foot[2] < map.width and y + foot[3] >= 0
    end

    -- The first variant of a thing that fits on these columns.
    local function findVariant(map, name, columns, x)
        for _, variant in ipairs(data.things[name] or {}) do
            local fits = columns[x] and columns[x][1] and isInside(map, variant, x, columns[x][1])
            for i, column in ipairs(variant.on) do
                local under = columns[x + i - 1]
                fits = fits and under and under[3] == column
            end
            if fits then return variant end
        end
    end

    -- What is on a plane: ground and things on it, as far as it was looked for. Everything else is in the way.
    local function open(plane)
        local map = openMap(plane)
        local s = { map = map, chains = {}, things = {} }
        local grounds, tops = {}, {} -- what has a place: ground, and a thing in front of it or above it
        local inWay = {}
        local scores, before, after = {}, {}, {} -- what was found out about pieces in places
        local below = {} -- places where earth of known ground ends
        s.extras = {} -- lists of { x, y, tile }: other earth around and under earth with a tip, with `parts` that it touches
        local extraAt = {} -- other ground can come there
        local columns, standing = {}, {} -- [x] = { { row, ground or false }, ... } for s.under, [x] = { { row, thing }, ... } for s.isCrossed
        local filled = {} -- [x] = { [row] = the first row from there on that isn't empty }

        -- Is there this picture or one that can be in its place? Then it's nearly as good.
        local function isLike(picture, cell)
            return (picture == cell.picture or cell.also[picture]) and 1 or other[picture] and other[picture][cell.picture] and 0.9
        end

        -- How many tiles are like that. The top of the ground counts more, because it's always there.
        local function match(object, x, y)
            local good, count = 0, 0
            for _, cell in ipairs(object.cells) do
                local tile = map.get(x + cell[1], y + cell[2])
                if tile ~= wmOUTOFBOUND then
                    count = count + cell.weight
                    good = good + cell.weight * (isLike(pictureOf(tile), cell) or 0)
                end
            end
            for _, down in ipairs(object.downs or {}) do
                local most, least = 0, 0
                for _, tiles in ipairs { down.tiles, down.tip } do
                    local alike, rows = 0, 0
                    for row = 0, min(#tiles, EARTH) - 1 do
                        local picture = pictureOf(map.get(x + down.x, y + down.y + row))
                        -- Other ground can begin there, or this isn't earth but the lower part of another piece.
                        local isLower = depths[picture] and depths[picture][down.y + row - (object.rows[down.x + 1] or 0)]
                        if picture ~= wmEMPTY and not fill[picture] and not isLower then break end
                        if tiles[row + 1] ~= HOLE then
                            rows = rows + 1
                            if picture == pictureOf(tiles[row + 1]) then alike = alike + 1 end
                        end
                    end
                    if tiles == down.tiles or 2 * alike - rows > 2 * most - least then most, least = alike, rows end
                end
                good, count = good + most, count + least
            end
            return good, count
        end

        -- How well a piece explains what is in a place, nothing when something else is there.
        local function score(piece, x, y)
            local k = key(x, y) * MOST + piece.index
            if scores[k] == nil then
                local good, count = match(piece, x, y)
                scores[k] = good * 10 >= count * 6 and (count == 0 or good > 0) and good - 1.5 * (count - good)
            end
            return scores[k] or nil
        end

        -- The best pieces on one side of a place, as { how well they explain what is there, the nearest of them }.
        local function goRight(x, y, state)
            if x >= map.width then return EDGE end
            local k = key(x, y)
            after[state] = after[state] or {}
            if not after[state][k] then
                local best, found = 0, nil
                for _, piece in ipairs(follow[state] or {}) do
                    local own = score(piece, x, y)
                    own = own and own + (piece.to and goRight(x + piece.width, y + piece.rise, piece.to)[1] or 1)
                    if own and (not found or own > best) then best, found = own, piece end
                end
                after[state][k] = { best, found }
            end
            return after[state][k]
        end
        local goLeft
        local function goLeftOf(piece, x, y)
            local result = not piece.from and END or x <= 0 and EDGE
            for state in pairs(result and {} or piece.before) do
                local one = goLeft(x, y, state)
                if not result or one[1] > result[1] or one[1] == result[1] and one[2] and one[2].index < (result[2] or one[2]).index then
                    result = one
                end
            end
            return result
        end
        function goLeft(x, y, state)
            local k = key(x, y)
            before[state] = before[state] or {}
            if not before[state][k] then
                local best, found = 0, nil
                for _, piece in ipairs(precede[state] or {}) do
                    local left, top = x - piece.width, y - piece.rise
                    local own = score(piece, left, top)
                    own = own and own + goLeftOf(piece, left, top)[1]
                    if own and (not found or own > best) then best, found = own, piece end
                end
                before[state][k] = { best, found }
            end
            return before[state][k]
        end

        local function readThings(chain)
            local columns = columnsOf(chain)
            for x = max(0, chain.x1), min(map.width - 1, chain.x2) do
                local bottom = columns[x][1]
                for y = bottom or 0, bottom and bottom + lowest or 1, -1 do
                    local tile, found, most = map.get(x, y), nil, nil
                    for _, one in ipairs(not tops[key(x, y)] and tile ~= wmOUTOFBOUND and thingAt[pictureOf(tile)] or {}) do
                        local variant, left = one[1], x - one[2][1]
                        local base = columns[left]
                        if base and base[1] and base[2] ~= spans and base[1] + one[2][2] == y then
                            local good, count = match(variant, left, base[1])
                            local share = good / count + good / 1000
                            for i, name in ipairs(variant.on) do
                                local under = columns[left + i - 1]
                                if not under or under[3] ~= name then share = share - 0.1 end
                            end
                            if good * 10 >= count * 7 and (not most or share > most) then
                                found, most = { variant = variant, x = left, y = base[1], chain = chain }, share
                            end
                        end
                    end
                    if found then
                        s.things[#s.things + 1] = found
                        for _, cell in ipairs(found.variant.cells) do
                            local i, j = found.x + cell[1], found.y + cell[2]
                            if pictureOf(map.get(i, j)) == cell.picture then tops[key(i, j)] = found end
                        end
                    end
                end
            end
        end

        -- Calls visit(key, part) for all places below ground where everything is filled, as long as it doesn't return true.
        function s.goBelow(chain, visit)
            for _, part in ipairs(chain.isClosed and chain or {}) do
                for i, low in pairs(part[1].lows) do
                    local x = part[2] + i - 1
                    for y = max(0, part[3] + low + 1), x >= 0 and x < map.width and map.height - 1 or -1 do
                        if visit(key(x, y), part, x, y) then break end
                    end
                end
            end
        end
        local function findBelow(chain)
            local shut = 0
            for _, part in ipairs(chain) do
                for _, cell in ipairs(part[1].cells) do
                    local tile = closed[cell.picture]
                    local picture = tile and pictureOf(map.get(part[2] + cell[1], part[3] + cell[2]))
                    shut = shut + (not tile and 0 or picture == tile and 1 or picture == cell.picture and -1 or 0)
                end
            end
            chain.isClosed = shut > 0
            s.goBelow(chain, function(k, _, x, y)
                if map.get(x, y) ~= data.below then return true end
                grounds[k] = grounds[k] or chain
            end)
        end

        -- Finds other earth that touches earth with a tip. It goes as a whole when one of the parts that it touches does.
        local function readAround(chain)
            local ownerOf, places, isDeep = {}, {}, {}
            for _, part in ipairs(chain) do
                for _, down in ipairs(part[1].downs) do
                    local x, y = part[2] + down.x, part[3] + down.y
                    for row = 0, down.tip and #down.tiles - 1 or -1 do
                        local k, isHole = key(x, y + row), down.tiles[row + 1] == HOLE
                        if not isHole and grounds[k] ~= chain then break end
                        if not isHole then
                            ownerOf[k], isDeep[k], places[#places + 1] = idOf(part), row >= #down.tip, { x, y + row }
                        end
                    end
                end
            end
            local function flood(startX, startY)
                local extra = { parts = {} }
                local function add(x, y)
                    local k = key(x, y)
                    if extraAt[k] or tops[k] or grounds[k] and not isDeep[k] or not fill[pictureOf(map.get(x, y))] then return end
                    extra[#extra + 1], extraAt[k], grounds[k] = { x, y, map.get(x, y) }, extra, chain
                end
                add(startX, startY)
                for _, place in ipairs(extra) do -- which gets longer
                    local own = ownerOf[key(place[1], place[2])]
                    if own then extra.parts[own] = true end
                    for _, step in ipairs(SIDES) do
                        local x, y = place[1] + step[1], place[2] + step[2]
                        own = ownerOf[key(x, y)]
                        if own then extra.parts[own] = true end
                        add(x, y)
                    end
                end
                if #extra > 0 then s.extras[#s.extras + 1] = extra end
            end
            for _, place in ipairs(places) do
                local x, y = place[1], place[2]
                if isDeep[key(x, y)] then flood(x, y) end
                for _, step in ipairs(SIDES) do
                    local extra = extraAt[key(x + step[1], y + step[2])]
                    if extra then extra.parts[ownerOf[key(x, y)]] = true else flood(x + step[1], y + step[2]) end
                end
            end
        end

        -- The next part of ground on each side.
        local function leftOf(part)
            local left = goLeftOf(part[1], part[2], part[3])
            return left[2] and { left[2], part[2] - left[2].width, part[3] - left[2].rise }, left
        end
        local function rightOf(part)
            local right = part[1].to and goRight(part[2] + part[1].width, part[3] + part[1].rise, part[1].to) or END
            return right[2] and { right[2], part[2] + part[1].width, part[3] + part[1].rise }, right
        end
        -- How well ground through this part explains what is there.
        local function shareOf(part)
            local _, left = leftOf(part)
            local _, right = rightOf(part)
            return score(part[1], part[2], part[3]) + left[1] + right[1]
        end

        -- Reads the ground that a tile belongs to: the pieces that explain best what is there.
        local partAt = {}
        local function read(x, y)
            local picture, found, most, tried = pictureOf(map.get(x, y)), nil, nil, {}
            local function try(list)
                for _, one in ipairs(list or {}) do
                    local piece, left, top = one[1], x - one[2][1], y - one[2][2]
                    local good, count = match(piece, left, top)
                    if good >= min(5, count) and good * 10 >= count * 7 and not tried[key(left, top) * MOST + piece.index] then
                        tried[key(left, top) * MOST + piece.index] = true
                        local share = shareOf { piece, left, top }
                        if not most or share > most then found, most = { piece, left, top }, share end
                    end
                end
            end
            try(where[picture])
            for _, usual in ipairs(data.other and data.other[picture] or {}) do try(where[usual]) end
            if not found then return end
            -- This tile can be an unusual one, so ground that doesn't explain it is better when the parts beside it fit more.
            for _ = 1, 4 do
                local isBetter = false
                for _, part in ipairs { leftOf(found) or found, rightOf(found) or found } do
                    local share = shareOf(part)
                    if share > most + 0.001 then found, most, isBetter = part, share, true end
                end
                if not isBetter then break end
            end
            local chain, part = { found, first = "rest", last = "rest" }, found
            while part do
                local left
                part, left = leftOf(part)
                if left == END or left == EDGE then chain.first = left == END and "end" or "edge" end
                if part then table.insert(chain, 1, part) end
            end
            part = found
            while part do
                local right
                part, right = rightOf(part)
                if right == END or right == EDGE then chain.last = right == END and "end" or "edge" end
                if part then chain[#chain + 1] = part end
            end
            for _, part in ipairs(chain) do
                local owner = partAt[idOf(part)]
                if owner then
                    -- It has been read already, without this tile.
                    local isInside = false
                    for _, one in ipairs(owner) do
                        for _, cell in ipairs(one[1].cells) do
                            isInside = isInside or one[2] + cell[1] == x and one[3] + cell[2] == y
                        end
                    end
                    if isInside then grounds[key(x, y)] = owner end
                    return owner
                end
            end
            for _, part in ipairs(chain) do partAt[idOf(part)] = chain end
            s.chains[#s.chains + 1] = chain
            for _, part in ipairs(chain) do
                for _, cell in ipairs(part[1].cells) do
                    local i, j = part[2] + cell[1], part[3] + cell[2]
                    if isLike(pictureOf(map.get(i, j)), cell) then grounds[key(i, j)] = grounds[key(i, j)] or chain end
                end
                for _, down in ipairs(part[1].downs) do
                    local i, j, row = part[2] + down.x, part[3] + down.y, 0
                    while earthAt(down, row) do
                        local isHole, k, picture = earthAt(down, row) == HOLE, key(i, j + row), pictureOf(map.get(i, j + row))
                        if isHole and picture ~= wmEMPTY or not isHole and (not fill[picture] or grounds[k]) then break end
                        if not isHole then grounds[k] = chain end
                        row = row + 1
                    end
                    if earthAt(down, row) then below[#below + 1] = { i, j + row } end
                end
            end
            findBelow(chain)
            readAround(chain)
            readThings(chain)
            return chain
        end

        -- Reads ground under a thing that a tile can belong to.
        local function readUnder(x, y)
            local tried = {}
            for _, one in ipairs(thingAt[pictureOf(map.get(x, y))] or {}) do
                local left, bottom = x - one[2][1], y - one[2][2]
                if not tried[key(left, bottom)] then
                    tried[key(left, bottom)] = true
                    for i = 0, #one[1].on - 1 do
                        for row = bottom + 1, bottom, -1 do
                            if left + i >= 0 and left + i < map.width and row >= 0 and row < map.height then s.find(left + i, row) end
                            if tops[key(x, y)] then return end
                        end
                    end
                end
            end
        end

        -- What is in a place: a thing or ground. The second value is the ground under a thing.
        function s.find(x, y)
            local k = key(x, y)
            if tops[k] == nil and grounds[k] == nil then
                local tile, top = map.get(x, y), y
                grounds[k] = false
                -- Earth belongs to what is above it.
                while fill[pictureOf(map.get(x, top))] and not grounds[key(x, top)] do top = top - 1 end
                if top < y and map.get(x, top) ~= wmEMPTY and map.get(x, top) ~= wmOUTOFBOUND then s.find(x, top) end
                if not grounds[k] and tile ~= wmEMPTY and tile ~= wmOUTOFBOUND and not read(x, y) then readUnder(x, y) end
            end
            return tops[k] or grounds[k] or nil, grounds[k] or nil
        end
        -- The first thing below a place that isn't one of these grounds or a thing on them: ground, false for something unknown or nil.
        -- The second value is its row.
        function s.under(x, y, gone)
            if not columns[x] then
                columns[x], standing[x] = {}, {}
                for row = 0, map.height - 1 do
                    if map.get(x, row) ~= wmEMPTY then
                        local object, ground = s.find(x, row)
                        if (ground or not object) and not extraAt[key(x, row)] then table.insert(columns[x], { row, ground or false }) end
                        if object and object.variant then table.insert(standing[x], { row, object }) end
                    end
                end
            end
            for _, one in ipairs(columns[x]) do
                if one[1] >= y and not gone[one[2]] then return one[2], one[1] end
            end
        end
        -- Is there a thing on other ground between these rows? Only after s.under in this column.
        function s.isCrossed(x, y1, y2, gone)
            for _, one in ipairs(standing[x]) do
                if one[1] >= y1 and one[1] <= y2 and not gone[one[2].chain] then return true end
            end
        end
        -- The first row from a place down that isn't empty.
        local function nextFilled(x, y)
            if not filled[x] then
                filled[x] = {}
                local row = map.height
                for i = map.height - 1, 0, -1 do
                    if map.get(x, i) ~= wmEMPTY then row = i end
                    filled[x][i] = row
                end
            end
            return filled[x][max(0, y)] or map.height
        end
        -- What is where a piece or a thing would be: false for something unknown, or a list of { object, first and last column, count }.
        -- For a piece that's the ground there, also under a thing.
        function s.obstacles(piece, x, y)
            local k = key(x, y) * MOST + piece.index
            if inWay[k] ~= nil then return inWay[k] end
            local list, places = {}, {}
            for _, strip in ipairs(piece.strips) do
                local cellX = x + strip.x
                local isFree = cellX < 0 or cellX >= map.width or nextFilled(cellX, y + strip.top) > y + strip.bottom
                for _, cell in ipairs(isFree and {} or strip) do
                    local cellY = y + cell[2]
                    local place = key(cellX, cellY)
                    local object, ground, isEmpty = tops[place], grounds[place], false
                    if not object and not ground then
                        local tile = map.get(cellX, cellY)
                        isEmpty = tile == wmEMPTY or tile == wmOUTOFBOUND
                        if not isEmpty then object, ground = s.find(cellX, cellY) end
                    end
                    object = not piece.on and ground or object or ground
                    if not isEmpty then
                        if not object then
                            inWay[k] = false
                            return false
                        end
                        if not (object == ground and extraAt[place]) then
                            if not places[object] then
                                places[object] = { object, cellX, cellX, 0 }
                                list[#list + 1] = places[object]
                            end
                            local place = places[object]
                            place[2], place[3], place[4] = min(place[2], cellX), max(place[3], cellX), place[4] + 1
                        end
                    end
                end
            end
            inWay[k] = list
            return list
        end
        -- Finds all ground whose earth stands on what is changed, and all on which earth stands or would stand.
        function s.lookAround(chains)
            local isThere = {}
            for _, chain in ipairs(chains) do isThere[chain] = true end
            for i = 1, #s.chains do
                local chain = s.chains[i]
                for _, part in ipairs(not isThere[chain] and chain or {}) do
                    for _, cell in ipairs(part[1].cells) do
                        local x, y = part[2] + cell[1], part[3] + cell[2] - 1
                        if hasEarth and map.get(x, y) ~= wmEMPTY then s.find(x, y) end
                    end
                end
            end
            local function lookUnder(chain)
                for _, part in ipairs(chain) do
                    for _, down in ipairs(part[1].downs) do
                        local x, y, row = part[2] + down.x, part[3] + down.y, 0
                        while (chain.isNew or down.tip) and x >= 0 and x < map.width and y + row < map.height
                            and (earthAt(down, row) or down.tip and row == #down.tiles) do
                            if y + row >= 0 then s.find(x, y + row) end
                            row = row + 1
                        end
                    end
                end
            end
            for _, chain in ipairs(chains) do lookUnder(chain) end
            for _, chain in ipairs(s.chains) do lookUnder(chain) end -- which gets longer
            while #below > 0 do
                local place = table.remove(below)
                s.find(place[1], place[2])
            end
        end
        function s.look(x1, y1, x2, y2)
            for y = max(0, y1), min(map.height - 1, y2) do
                for x = max(0, x1), min(map.width - 1, x2) do s.find(x, y) end
            end
        end
        return s
    end

    -- What ground and things look like together: [key] = tile, who has each place, things that there is room for, what earth stands on
    -- and which parts of ground and things each tile is from. Returns nothing when there's no room for new ground or a new thing.
    local function draw(s, chains, things, isOld)
        local map, cells, owners, kept, sources = s.map, {}, {}, {}, {}
        local grown = {} -- where earth is that wasn't there
        local chainOf, hasExtra, extras = {}, {}, {}
        for _, chain in ipairs(chains) do for _, part in ipairs(chain) do chainOf[idOf(part)] = chain end end
        if isOld then s.isUsual = {} end
        for _, chain in ipairs(chains) do
            for _, part in ipairs(chain) do
                local source = idOf(part)
                for _, cell in ipairs(part[1].cells) do
                    local x, y = part[2] + cell[1], part[3] + cell[2]
                    if x >= 0 and y >= 0 and x < map.width and y < map.height then
                        local k = key(x, y)
                        local owner = owners[k]
                        if owner and owner ~= chain and (owner.isNew or chain.isNew) then return end
                        cells[k], owners[k], sources[k] = chain.isClosed and closed[cell.picture] or cell[3], chain, source
                    end
                end
            end
            for i = 2, #chain do
                local before, part = chain[i - 1], chain[i]
                local isInside = part[2] > 0 and part[2] < map.width
                for _, cell in ipairs(isInside and part[1].joints and part[1].joints[before[1].name] or {}) do
                    local x, y, tile = part[2] + cell[1], part[3] + cell[2], cell[3]
                    local k = key(x, y)
                    local joint = idOf(before) .. " " .. idOf(part) .. " " .. k
                    -- On the map it can be as usual, and then it stays so.
                    if isOld and cells[k] and pictureOf(map.get(x, y)) == pictureOf(cells[k]) then s.isUsual[joint] = true end
                    if owners[k] == chain and not s.isUsual[joint] then
                        if tile == HOLE then
                            cells[k], owners[k], sources[k] = nil, nil, nil
                        else
                            cells[k] = chain.isClosed and closed[pictureOf(tile)] or tile
                        end
                    end
                end
            end
        end
        for _, extra in ipairs(s.extras) do
            local owner = true
            for id in pairs(extra.parts) do owner = owner and chainOf[id] end
            for _, cell in ipairs(owner and extra or {}) do
                -- What comes in front of it can't leave a part of it behind.
                local isCovered = owners[key(cell[1], cell[2])] ~= nil
                if isOld then cell.isCovered = isCovered elseif isCovered and not cell.isCovered then owner = nil end
            end
            if owner then extras[#extras + 1] = { extra, owner } end
            for id in pairs(owner and extra.parts or {}) do hasExtra[id] = true end
        end
        -- Earth goes down to other ground, whose floor looks a bit different there, or to something unknown.
        local downs, stands = {}, {} -- stands[ground][x] is what its earth in a column reaches: ground, false for something unknown or 0
        for _, chain in ipairs(chains) do
            stands[chain] = {}
            for _, part in ipairs(chain) do
                local source = idOf(part) + (hasExtra[idOf(part)] and 0.5 or 0)
                for _, down in ipairs(part[1].downs) do
                    downs[#downs + 1] = { x = part[2] + down.x, y = part[3] + down.y, down = down, chain = chain, source = source }
                end
            end
        end
        table.sort(downs, function(a, b)
            if a.y ~= b.y then return a.y < b.y end
            return a.x < b.x
        end)
        if isOld then s.contacts = {} end
        for _, one in ipairs(downs) do
            local down, x, far, under, isFar = one.down, one.x, 0, nil, false
            local limit = down.again > 0 and huge or #down.tiles
            while x >= 0 and x < map.width and one.y + far < map.height do
                local k = key(x, one.y + far)
                under = owners[k]
                if not under and one.y + far >= 0 and map.get(x, one.y + far) ~= wmEMPTY and not s.find(x, one.y + far) then
                    under = false
                end
                isFar = under == nil and far >= limit
                if under ~= nil or isFar then break end
                far = far + 1
            end
            if x >= 0 and x < map.width then
                local bottom = key(x, one.y + far)
                local top = under and pictureOf(cells[bottom])
                local on, foot = standOf(down, isFar and huge or far, under, top, map.get(x, one.y + far - 1))
                if on == nil then
                    -- Only what was already like that can stay.
                    local last, was = earthAt(down, far - 1), s.contacts[bottom]
                    if isOld then
                        s.contacts[bottom] = { last, top }
                    elseif not was or was[1] ~= last or was[2] ~= top then
                        return
                    end
                    on = under
                end
                one.rows = on == AIR and 0 or far
                for row = 0, (on == AIR and min(far, #down.tip) or far) - 1 do
                    local tile, k = earthAt(down, row, on == AIR), key(x, one.y + row)
                    if tile ~= HOLE and one.y + row >= 0 then
                        cells[k], owners[k], sources[k] = tile, one.chain, one.source
                        grown[k] = not fill[pictureOf(map.get(x, one.y + row))]
                    end
                end
                if foot and under and under ~= one.chain and on ~= AIR then cells[bottom] = foot end
                if down.holds then stands[one.chain][x] = on end
            end
        end
        for _, one in ipairs(downs) do
            local beside = one.down.beside
            for row = 0, beside and one.rows and one.rows - 1 or -1 do
                local tile, k = beside[numberAt(one.down, row) + 1], key(one.x + beside[1], one.y + row)
                if tile ~= HOLE and cells[k] == data.plain and owners[k] == one.chain then cells[k] = tile end
            end
        end
        for _, chain in ipairs(chains) do
            s.goBelow(chain, function(k, part, x, y)
                local tile = map.get(x, y)
                if owners[k] or tile ~= data.below and (isOld or tile ~= wmEMPTY and not s.find(x, y)) then return true end
                cells[k], owners[k], sources[k] = data.below, chain, idOf(part)
            end)
        end
        for _, one in ipairs(extras) do
            for _, cell in ipairs(one[1]) do
                local k = key(cell[1], cell[2])
                if not owners[k] then cells[k], owners[k] = cell[3], one[2] end
            end
        end
        for _, thing in ipairs(things) do
            local fits, columns = true, columnsOf(thing.chain)
            for _, cell in ipairs(thing.variant.cells) do
                local x, y = thing.x + cell[1], thing.y + cell[2]
                local owner, under = owners[key(x, y)], columns[x]
                local isBase = owner == thing.chain and under and under[1]
                    and (y >= under[1] or cell[1] >= 0 and cell[1] < #thing.variant.on)
                -- What was like that on the map stays, for example leaves of two trees or a tree that touches ground above it.
                local isSame = s.sources and s.sources[key(x, y)] == idOf(thing) .. " " .. (sources[key(x, y)] or "")
                if owner and not isBase and not isSame and (thing.isMoved or owner.isNew or owner.isMoved or grown[key(x, y)]) then
                    fits = false
                end
            end
            if fits or isOld then
                kept[#kept + 1] = thing
                for _, cell in ipairs(thing.variant.cells) do
                    local x, y = thing.x + cell[1], thing.y + cell[2]
                    if x >= 0 and y >= 0 and x < map.width and y < map.height then
                        local k = key(x, y)
                        cells[k], owners[k], sources[k] = cell[3], thing, idOf(thing) .. " " .. (sources[k] or "")
                    end
                end
            elseif thing.isNew then
                return
            end
        end
        return cells, owners, kept, stands, sources
    end

    -- Finds earth that partly stands on something and partly goes on beside it, where it didn't before. Returns its columns.
    local function findHanging(chains, stands, was)
        for _, chain in ipairs(chains) do
            local now, before = stands[chain], {}
            for old in pairs(chain.from or { [chain] = true }) do
                for x, on in pairs(was[old] or {}) do before[x] = on end
            end
            local function isAsBefore(x)
                local from = type(now[x]) == "table" and now[x].from
                return now[x] == before[x] or from and before[x] and from[before[x]]
            end
            local first, isHanging = nil, false
            for x = columnsOf(chain) and chain.x1, chain.x2 + 1 do
                if now[x] == nil then
                    if isHanging then return first, x - 1 end
                    first = nil
                else
                    first = first or x
                    if x > first and now[x] ~= now[x - 1] and not (isAsBefore(x - 1) and isAsBefore(x)) then isHanging = true end
                end
            end
        end
    end

    -- Things stay on their ground when it changes: in the same place if they can, or as near as possible.
    local function settle(map, chains, things)
        local result, isThere = {}, {}
        for _, chain in ipairs(chains) do isThere[chain] = true end
        for _, thing in ipairs(things) do
            local place = isThere[thing.chain] and thing
            local old = columnsOf(thing.chain)
            for step = 0, place and -1 or 2 * period do
                local x = thing.x + (step % 2 == 0 and 1 or -1) * floor((step + 1) / 2)
                for _, chain in ipairs(chains) do
                    local columns = columnsOf(chain)
                    if not place and chain.from and chain.from[thing.chain] and columns[x] and columns[x][1]
                        and abs(columns[x][1] - thing.y) <= 2 * near then
                        local isSame = step == 0
                        for i = 0, #thing.variant.on - 1 do
                            isSame = isSame and old[x + i] and columns[x + i] and old[x + i][3] == columns[x + i][3]
                        end
                        local variant = isSame and thing.variant or findVariant(map, thing.variant.name, columns, x)
                        if variant then
                            place = {
                                variant = variant, x = x, y = columns[x][1], chain = chain,
                                isMoved = not isSame or columns[x][1] ~= thing.y,
                            }
                        end
                    end
                end
            end
            if place then result[#result + 1] = place end
        end
        return result
    end

    -- Changes the map to what ground and things are now. Returns false and changes nothing when something is in the way, with columns of
    -- earth that wouldn't have anything to stand on.
    local function commit(s, chains, things)
        local map, chainCount, thingCount = s.map, #s.chains, #s.things
        s.lookAround(chains)
        for i = chainCount + 1, chains ~= s.chains and #s.chains or 0 do chains[#chains + 1] = s.chains[i] end
        for i = thingCount + 1, things ~= s.things and #s.things or 0 do things[#things + 1] = s.things[i] end
        if #s.chains > chainCount then s.drawn = nil end
        if not s.drawn then
            local cells, _, _, stands, sources = draw(s, s.chains, s.things, true)
            s.drawn, s.stands, s.sources = cells, stands, sources
        end
        local old = s.drawn
        local cells, kept, owners, sources
        things = settle(map, chains, things)
        for _ = 1, 50 do
            local stands
            cells, owners, kept, stands, sources = draw(s, chains, things)
            if not cells then return false end
            local first, last = findHanging(chains, stands, s.stands)
            if first then return false, first, last end
            local inWay
            for k, tile in pairs(cells) do
                if old[k] ~= tile and not old[k] and map.get(split(k)) ~= wmEMPTY then
                    inWay = owners[k]
                    if not inWay.variant or inWay.isNew then return false end
                end
            end
            things = {}
            for _, thing in ipairs(kept) do if thing ~= inWay then things[#things + 1] = thing end end
            if not inWay then break end
        end
        -- A tile that isn't known goes with what it's in, unless it belongs to something bigger.
        local isAlone = {}
        local function isOwn(x, y)
            local first, places = key(x, y), { { x, y } }
            if isAlone[first] == nil then
                local result, seen = true, { [first] = true }
                for _, place in ipairs(places) do -- which gets longer
                    result = result and old[key(place[1], place[2])] ~= nil
                    for _, side in ipairs(result and SIDES or {}) do
                        local nextX, nextY = place[1] + side[1], place[2] + side[2]
                        local k, tile = key(nextX, nextY), map.get(nextX, nextY)
                        if not seen[k] and tile ~= wmEMPTY and tile ~= wmOUTOFBOUND and not s.find(nextX, nextY) then
                            seen[k], places[#places + 1] = true, { nextX, nextY }
                        end
                    end
                end
                for k in pairs(seen) do isAlone[k] = result end
            end
            return isAlone[first]
        end
        local changes = {}
        for k in pairs(old) do
            if not cells[k] then
                local x, y = split(k)
                local thing, ground = s.find(x, y)
                if thing or ground or map.get(x, y) ~= wmEMPTY and isOwn(x, y) then changes[k] = wmEMPTY end
                -- Earth can have changed the floor below it.
                local floor = key(x, y + 1)
                if hasEarth and cells[floor] and owners[floor] and not owners[floor].variant then changes[floor] = cells[floor] end
            end
        end
        -- Tiles that are a bit different in the map stay like that as long as they are part of the same thing.
        for k, tile in pairs(cells) do
            if old[k] ~= tile or sources[k] ~= s.sources[k] then changes[k] = tile end
        end
        for k, tile in pairs(changes) do
            local x, y = split(k)
            map.set(x, y, tile)
        end
        return true
    end

    -- Other ground stays as it is, `new` comes in place of `gone`.
    local function replace(s, gone, new)
        local isGone, list = {}, {}
        for _, chain in ipairs(gone) do isGone[chain] = true end
        for _, chain in ipairs(s.chains) do if not isGone[chain] then list[#list + 1] = chain end end
        for _, chain in ipairs(new) do list[#list + 1] = chain end
        return list
    end

    -- The best way for ground through a place. `want` has:
    --     x1, x2, rows, kind   what was painted: columns, the row of the floor in each of them and its kind. Without a kind nothing can
    --                          be in these columns
    --     keep                 rows where the mouse has been in the same move before, these columns have to stay ground
    --     bases                or a list of what the ground needs for a thing that was put at these columns and rows
    --     left, right          ground that it goes on with on both sides, may be the same one
    --     chains               all ground that is replaced
    --     limit                how bad it can be at most
    --     ground               ground that has to be among these, with all its columns and everything that stands on it. The thing
    --                          has to be near to the column x
    -- Returns the new ground and how good it is, less is better. `place` of the ground is where the thing stands.
    local function search(s, want)
        local map, x1, x2, bases, right, isCareful = s.map, want.x1, want.x2, want.bases, want.right, want.ground ~= nil
        local old, was, isReplaced, isFresh, isBusy, keep = {}, {}, {}, {}, {}, want.keep or {}
        for _, chain in ipairs(want.chains) do
            isReplaced[chain] = true
            for _, part in ipairs(chain) do old[idOf(part)] = true end
            for x, column in pairs(columnsOf(chain)) do was[x] = column end
        end
        -- What was made by the same move of the mouse, such as the end of a platform that isn't finished yet, changes easily.
        for x, column in pairs(was) do
            isFresh[x] = column[1] and wmGetTileBefore and wmGetTileBefore(map.plane, x, column[1]) == wmEMPTY
        end
        for _, thing in ipairs(s.things) do
            for x = thing.x, isReplaced[thing.chain] and thing.x + #thing.variant.on - 1 or -huge do isBusy[x] = true end
        end
        local from, to = max(x1 - reach, -period), min(x2 + reach, map.width + period)
        local top, bottom = huge, -huge
        for x = from, to do
            local row = want.rows and want.rows[x] or was[x] and was[x][1]
            if row then top, bottom = min(top, row), max(bottom, row) end
        end
        top, bottom = top - 5, bottom + 5

        -- Columns of ground that would be gone.
        local function dropping(first, last)
            local cost = 0
            if want.isApart then return 0 end
            for x = max(0, first), min(map.width - 1, last) do
                local column = was[x]
                if column and column[1] and column[2] ~= spans and (bases or x < x1 or x > x2) then
                    if isCareful or keep[x] then return huge end
                    cost = cost + (isFresh[x] and 0.3 or column[5] and LINK or GONE)
                end
            end
            return cost
        end

        -- What the earth of a piece stands on: a number, 0 when it has none and nothing when it can't stand there. New earth has to be on
        -- the same thing everywhere. The second value is how bad it is.
        local ids, idCount = { [0] = 1 }, 1
        local function supportOf(piece, x, y)
            local result, cost, isOld = 0, 0, old[key(x, y) * MOST + piece.index]
            for _, down in ipairs(piece.downs) do
                local column, row = x + down.x, y + down.y
                if (down.holds or down.tip) and column >= 0 and column < map.width then
                    local under, top = s.under(column, row, isReplaced)
                    local ground = under and columnsOf(under)[column]
                    local on, foot = standOf(down, (top or map.height) - row, under, ground and ground[1] == top and ground[4],
                        map.get(column, (top or map.height) - 1))
                    if not isOld then
                        local last = on == AIR and row + #down.tip or top or map.height
                        if under and on ~= AIR and not foot then cost = cost + UNEVEN end
                        if s.isCrossed(column, row, last - 1, isReplaced) then cost = cost + CROSSED end
                    end
                    if not on and not isOld then return end
                    if on and not ids[on] then idCount, ids[on] = idCount + 1, idCount + 1 end
                    local id = ids[on or 0]
                    if down.holds then
                        if result ~= 0 and result ~= id and not isOld then return end
                        result = id
                    end
                end
            end
            return result, cost
        end

        -- Earth of other ground that stands on this one in a column: { earth, row where it begins }.
        local over = {}
        local function earthOver(x)
            if over[x] == nil then
                local row, ground = hasEarth and was[x] and was[x][1], nil
                over[x] = false
                if row and row > 0 and map.get(x, row - 1) ~= wmEMPTY then ground = select(2, s.find(x, row - 1)) end
                for _, part in ipairs(ground and not isReplaced[ground] and ground or {}) do
                    for _, down in ipairs(part[1].downs) do
                        if part[2] + down.x == x and part[3] + down.y < row then over[x] = { down, part[3] + down.y } end
                    end
                end
            end
            return over[x]
        end
        -- How bad a floor is for the earth above it, nothing when that can't stand there.
        local function bearing(x, row, top)
            local above = earthOver(x)
            if not above or row <= above[2] then return 0 end
            local on, foot = standOf(above[1], row - above[2], true, top)
            return on and (on ~= AIR and not foot and UNEVEN or 0)
        end

        local function isBeside(x, y)
            local _, ground = s.find(x, y)
            return ground and not isReplaced[ground]
        end

        -- How bad a piece is in a place, nothing when it can't be there. `row` is where it was wanted, when it's under a thing.
        local function price(piece, x, y, wanted)
            if y < top or y > bottom then return end
            local isOld = old[key(x, y) * MOST + piece.index]
            local cost = isOld and 0 or 0.01
            for i = 1, piece.width do
                local column, row = x + i - 1, piece.rows[i]
                row = row and y + row
                if row and not isOld then
                    local bad = bearing(column, row, piece.tops[i])
                    if not bad then return end
                    cost = cost + bad
                end
                if column < 0 or column >= map.width then
                    -- Nobody sees it.
                elseif row and not isOld and piece.kind ~= spans and (row < 0 or row > map.height - LEAST) then
                    return
                elseif not bases and column >= x1 and column <= x2 then
                    if not want.kind or not row or piece.kind ~= want.kind and piece.kind ~= instead[want.kind] then return end
                    local far = abs(row - want.rows[column])
                    if far > near then return end
                    cost = cost + far * far * FAR + (isOld and 0 or 0.1) + (piece.kind == want.kind and 0 or OTHER)
                elseif keep[column] then
                    if not row or piece.kind == spans and want.kind ~= spans then return end
                    cost = cost + (row - keep[column]) ^ 2 / 4 + (isOld and 0 or 0.1) + (piece.kind == want.kind and 0 or OTHER)
                elseif not isOld then
                    local before = was[column]
                    before = before and before[1] and before
                    local wasGround, far = before and before[2] ~= spans, before and row and abs(row - before[1])
                    if isCareful and (isBusy[column] or wasGround and not row) then return end
                    -- A thing goes up or down with its ground, but not where that gets another shape.
                    if isBusy[column] then cost = cost + (row and before and before[3] == piece.looks[i] and 1 or LOOSE) end
                    if row and want.kind and piece.kind ~= want.kind and piece.kind ~= spans then cost = cost + 0.5 end
                    if not want.kind and #piece.downs > 0 then cost = cost + 0.05 end
                    if wasGround and row and piece.kind ~= spans then
                        cost = cost + (isFresh[column] and 0.15 + far / 2 or CHANGED + far) + (before[2] == piece.kind and 0 or OTHER)
                    elseif wasGround then
                        cost = cost + (isFresh[column] and 0.3 or before[5] and LINK or GONE)
                    elseif piece.kind == spans then
                        far = far or abs(row - want.rows[column < x1 and x1 or x2])
                        cost = cost + (before and 0.3 or 0.02) + far * 0.15
                    elseif wanted then
                        cost = cost + 0.1
                    else
                        cost = cost + (row and 1.5 + (far or 0) * 0.15 or 0.2)
                    end
                end
            end
            if isOld then return cost end
            -- An end can't be right beside other ground, they have to be joined.
            if not piece.from and isBeside(x - 1, y + (piece.rows[1] or 0)) then return end
            if not piece.to and isBeside(x + piece.width, y + (piece.rows[piece.width] or piece.rise)) then return end
            local obstacles = s.obstacles(piece, x, y)
            if not obstacles then return end
            for _, one in ipairs(obstacles) do
                local object = one[1]
                if not object.variant then
                    if not isReplaced[object] then return end
                elseif not isReplaced[object.chain] then
                    -- A tree in the way of what was painted will go, elsewhere it stays.
                    if bases or one[2] < x1 - 1 or one[3] > x2 + 1 then return end
                    cost = cost + one[4] * COVERED
                end
            end
            return cost
        end

        -- The same for all pieces under a thing.
        local function priceOfBase(base, x, y)
            local left, row = x + base.skip, y + base.row
            local cost = base.cost + abs(left - (x1 + x2 - #base.variant.on + 1) / 2) * 1.5 + abs(row - want.rows[x1]) * 2
            if left < 0 or left + #base.variant.on > map.width or not isInside(map, base.variant, left, row) then return end
            if want.ground and abs(left + (#base.variant.on - 1) / 2 - want.x) > AWAY then return end
            if abs(row - want.rows[x1]) > near then return end
            for _, part in ipairs(base) do
                local own = price(part[1], x + part[2], y + part[3], true)
                if not own then return end
                cost = cost + own
            end
            for _, one in ipairs(s.obstacles(base.variant, left, row) or { { {} } }) do
                if not isReplaced[one[1]] then return end
            end
            return cost
        end

        -- Places between pieces: x, y, the state, what earth there stands on and if the painted columns or the thing are already behind.
        local count, numberOf, stateOf, supports = 0, {}, {}, {}
        local least, back, by, seen = {}, {}, {}, {}
        local buckets, highest = {}, 0
        local done
        local lastStart = bases and x1 + period or x1
        -- What going on from a place costs at least: ground can only go up and down so fast to get where it was painted or where a
        -- thing has to stand.
        local function ahead(x, y)
            if x > lastStart then return bases and huge or 0 end
            local far = (want.kind or bases) and abs(y - want.rows[x1]) - steepest * (lastStart - x) - uneven or 0
            return far <= 0 and 0 or far > near and huge or bases and far * 2 or far * far * FAR
        end
        local function reachNode(cost, x, y, state, support, isPast, previous, piece)
            local total = cost + (isPast and 0 or ahead(x, y))
            if total >= (done and done.cost or want.limit or huge) then return end
            numberOf[support] = numberOf[support] or {}
            local n = numberOf[support][state]
            if not n then
                count = count + 1
                n, numberOf[support][state], stateOf[count], supports[count] = count, count, state, support
            end
            local k = (key(x, y) * MOST + n) * 2 + (isPast and 1 or 0)
            if not least[k] or cost < least[k] - 1e-9 then
                least[k], back[k], by[k] = cost, previous, piece
                local b = floor(total * 50)
                highest = max(highest, b)
                buckets[b] = buckets[b] or {}
                table.insert(buckets[b], k)
            end
        end
        local function finish(cost, previous, part, index)
            if cost < (done and done.cost or want.limit or huge) then
                done = { cost = cost, previous = previous, part = part, index = index }
            end
        end
        -- What earth stands on after pieces and how bad it is, nothing when it can't be there.
        local function supportAfter(piece, x, y, support)
            local cost = 0
            for i = 1, piece.variant and #piece or 1 do
                local part, partX, partY = piece, x, y
                if piece.variant then part, partX, partY = piece[i][1], x + piece[i][2], y + piece[i][3] end
                local own, bad = 0, 0
                if #part.downs > 0 then own, bad = supportOf(part, partX, partY) end
                if part.apart then support = 0 end
                if not own or own ~= 0 and support ~= 0 and own ~= support and not old[key(partX, partY) * MOST + part.index] then return end
                support, cost = own, cost + bad
            end
            return support, cost
        end
        local function step(x, y, piece, state, cost, support, isPast, previous)
            local after, first = x + piece.width, piece.variant and piece[1][1] or piece
            if after - 1 > to and after < map.width then return end
            local own = piece.variant and priceOfBase(piece, x, y) or not piece.variant and price(piece, x, y)
            -- What was made by the same move is as good as new.
            if own and (not old[key(x, y) * MOST + first.index] or keep[x]) then own = own + (first.costs[state] or 0) end
            if not own or cost + own >= (done and done.cost or want.limit or huge) then return end
            local bad
            support, bad = supportAfter(piece, x, y, support)
            if not support then return end
            cost = cost + own + bad
            if bases then isPast = isPast or piece.variant ~= nil else isPast = after > x2 end
            if piece.to then
                reachNode(cost, after, y + piece.rise, piece.to, support, isPast, previous, piece)
            elseif (isPast or not want.kind and not bases) and not (right and right.last == "rest") then
                local far = want.kind and after - 1 - x2 or 0
                finish(cost + dropping(after, map.width) + far * far * 0.01, previous, { piece, x, y })
            end
        end
        local function begin(x, y, cost)
            for _, piece in ipairs(starts) do step(x, y, piece, "none", cost, 0, false, nil) end
            for _, base in ipairs(bases or {}) do if not base.from then step(x, y, base, "none", cost, 0, false, nil) end end
        end

        -- Where it can begin: after a piece that is already there, with an end, or at the edge of the map.
        local left = want.left
        for i = 2, left and #left + 1 or 0 do
            local last = left[i - 1]
            local x, state = last[2] + last[1].width, last[1].to
            if state and x <= lastStart and x >= from then
                local support = supportAfter(last[1], last[2], last[3], 0)
                reachNode(0, x, last[3] + last[1].rise, state, support, false, nil, i)
            end
        end
        local isOpen = not (left and left.first == "rest")
        local isBuilding = want.kind or bases
        if isOpen and isBuilding then
            for x = max(1 - widest, x1 - period - 8), lastStart do
                local cost = dropping(0, x - 1) + (bases and 0 or (x1 - x) * (x1 - x) * 0.01)
                for d = -2, 2 do begin(x, want.rows[x1] + d, cost) end
            end
        elseif isOpen then
            for x = x2 + 1, min(map.width - 1, x2 + period + 8) do
                local column = was[x] and was[x][1] and was[x] or was[x + 1]
                for d = -2, column and column[1] and 2 or -3 do begin(x, column[1] + d, dropping(x2 + 1, x - 1)) end
            end
        end
        local isAtEdge = left and left.first == "edge"
        if isOpen and from <= 0 and (isAtEdge or spans or isBuilding and x1 <= period + 8) then
            local rows = {}
            for d = -2, isBuilding and 2 or -3 do rows[want.rows[x1] + d] = true end
            if isAtEdge then rows[left[1][3]] = true end
            for row in pairs(rows) do
                for _, piece in ipairs(data.pieces) do
                    for x = 1 - piece.width, 0 do
                        if piece.from then step(x, row, piece, nil, (isAtEdge or spans or x1 <= 1) and 0 or 4, 0, false, nil) end
                    end
                end
            end
        elseif spans and not left then
            for d = -2, 2 do
                for _, piece in ipairs(data.pieces) do
                    if piece.kind == spans and piece.width == 1 then
                        step(from, want.rows[x1] + d, piece, nil, abs(d) / 10, 0, false, nil)
                    end
                end
            end
        end

        local rightAt = {} -- parts of the ground on the right that it can go on with
        for i, part in ipairs(right or {}) do rightAt[key(part[2], part[3])] = i end
        local b = 0
        while b <= highest and not (done and b > done.cost * 50) do
            local list, i = buckets[b] or {}, 1
            while i <= #list do
                local k = list[i]
                local cost = least[k]
                i = i + 1
                if not seen[k] or cost < seen[k] then
                    seen[k] = cost
                    local isPast, n = k % 2 == 1, floor(k / 2)
                    local state, support = stateOf[n % MOST], supports[n % MOST]
                    local x, y = split(floor(n / MOST))
                    if isPast or not isBuilding and x > x2 then
                        if x >= map.width and not (right and right.last == "rest") then finish(cost, k) end
                        local index = rightAt[key(x, y)]
                        local part = right and right[index]
                        if part and part[1].before[state] and supportAfter(part[1], part[2], part[3], support) then
                            finish(cost, k, nil, index)
                        end
                        if spans and not right and x >= x2 + reach - period and flat(follow[state], spans) then finish(cost, k) end
                    end
                    for _, piece in ipairs(x < map.width and follow[state] or {}) do step(x, y, piece, state, cost, support, isPast, k) end
                    if bases and not isPast and x <= lastStart then
                        for _, base in ipairs(bases) do
                            if base.before[state] then step(x, y, base, state, cost, support, false, k) end
                        end
                    end
                end
            end
            b = b + 1
        end
        if not done then return end

        local parts, source, k = {}, nil, done.previous
        local result = { from = {}, isNew = true }
        local function add(piece, x, y)
            if not piece.variant then
                parts[#parts + 1] = { piece, x, y }
                return
            end
            for i = #piece, 1, -1 do parts[#parts + 1] = { piece[i][1], x + piece[i][2], y + piece[i][3] } end
            result.place = { variant = piece.variant, x = x + piece.skip, y = y + piece.row }
        end
        if done.part then add(done.part[1], done.part[2], done.part[3]) end
        while k do
            local piece = by[k]
            if type(piece) == "number" then
                source = piece
            else
                local x, y = split(floor(floor(k / 2) / MOST))
                add(piece, x - piece.width, y - piece.rise)
            end
            k = back[k]
        end
        for _, chain in ipairs(want.chains) do
            result.from[chain], result.isClosed = true, result.isClosed or chain.isClosed
        end
        for i = 1, source and source - 1 or 0 do result[i] = left[i] end
        for i = #parts, 1, -1 do result[#result + 1] = parts[i] end
        for i = done.index or 1, done.index and #right or 0 do result[#result + 1] = right[i] end
        if #result == 0 then return end
        -- What goes from edge to edge of the map does so in a straight line where nothing was painted, or to an end.
        while spans and result[1][1].from and result[1][2] > 0 do
            local first, piece = result[1], nil
            for _, state in ipairs(words(first[1].from)) do piece = piece or flat(precede[state], spans) end
            if not piece or not price(piece, first[2] - 1, first[3]) then return end
            table.insert(result, 1, { piece, first[2] - 1, first[3] })
        end
        while spans and result[#result][1].to and result[#result][2] + result[#result][1].width < map.width do
            local last = result[#result]
            local piece = flat(follow[last[1].to], spans)
            local x, y = last[2] + last[1].width, last[3] + last[1].rise
            if not piece or not price(piece, x, y) then return end
            result[#result + 1] = { piece, x, y }
        end
        local first, last = result[1], result[#result]
        result.first = source and left.first or first[1].from and "edge" or "end"
        result.last = done.index and right.last or last[1].to and "edge" or "end"
        return result, done.cost
    end

    -- Takes columns x1 to x2 out of ground. Returns a list of what is left of it and how bad it is.
    local function cut(s, chain, x1, x2, keep)
        local columns, list, cost = columnsOf(chain), {}, 0
        local function leave(first, last, want)
            want.chains, want.keep = { chain }, keep
            local part, own = search(s, want)
            list[#list + 1] = part
            cost = cost + (own or 0)
            for x = part and 1 or first, part and 0 or last do cost = cost + (columns[x] and columns[x][1] and GONE or 0) end
        end
        if chain.x1 < x1 then leave(chain.x1, x1 - 1, { x1 = x1, x2 = max(x2, chain.x2), left = chain }) end
        if chain.x2 > x2 then leave(x2 + 1, chain.x2, { x1 = min(x1, chain.x1), x2 = x2, right = chain }) end
        return list, cost
    end

    -- Makes ground in columns x1 to x2: of a kind, or with a place for a thing. Returns the list of all ground with it, the new one and
    -- how good it is.
    local function make(s, want)
        local x1, x2, rows = want.x1, want.x2, want.rows
        local top, bottom = huge, -huge
        for x = x1, x2 do top, bottom = min(top, rows[x]), max(bottom, rows[x]) end
        s.look(x1 - period - 6, top - near, x2 + period + 6, bottom + near)
        -- Which ground is changed: the nearest one on each side and what is between them. Ground a few columns away may be joined.
        local both, left, right, farLeft, farRight, inside = nil, nil, nil, nil, nil, {}
        local function isNear(chain, x, side, row)
            local columns = columnsOf(chain)
            while columns[x] and not columns[x][1] do x = x + side end -- the last column of an end may have no floor
            return columns[x] and abs(columns[x][1] - row) <= near
        end
        for _, chain in ipairs(s.chains) do
            local columns, least = columnsOf(chain), huge
            for x = x1 - 1, x2 + 1 do
                local column = columns[x]
                if column and column[1] then least = min(least, abs(column[1] - rows[max(x1, min(x2, x))])) end
            end
            local isLeft, isRight = chain.x1 < x1, chain.x2 > x2
            if least <= near then
                chain.far = least
                if isLeft and isRight then
                    if not both or least < both.far then both = chain end
                elseif isLeft then
                    if not left or least < left.far then left = chain end
                elseif isRight then
                    if not right or least < right.far then right = chain end
                else
                    inside[#inside + 1] = chain
                end
            elseif chain.x2 < x1 and x1 - chain.x2 <= period + 6 and isNear(chain, chain.x2, -1, rows[x1]) then
                if not farLeft or chain.x2 > farLeft.x2 then farLeft = chain end
            elseif chain.x1 > x2 and chain.x1 - x2 <= period + 6 and isNear(chain, chain.x1, 1, rows[x2]) then
                if not farRight or chain.x1 < farRight.x1 then farRight = chain end
            end
        end
        if both and not (left and left.far < both.far) and not (right and right.far < both.far) then left, right = both, both end
        local best, gone
        local least = want.limit or MOST_CHANGES + 100 * (x2 - x1)
        for try = 0, 3 do
            local isLeft, isRight = try % 2 == 1, try >= 2
            if not (isLeft and (left or not farLeft)) and not (isRight and (right or not farRight)) then
                want.left, want.right = left or isLeft and farLeft or nil, right or isRight and farRight or nil
                want.chains, want.limit = {}, least - try / 2
                for _, chain in ipairs(inside) do want.chains[#want.chains + 1] = chain end
                want.chains[#want.chains + 1] = want.left
                if want.right ~= want.left then want.chains[#want.chains + 1] = want.right end
                local isThere = not want.ground
                for _, chain in ipairs(want.chains) do isThere = isThere or chain == want.ground end
                local found, cost
                if isThere then found, cost = search(s, want) end
                if found then best, least, gone = found, cost + try / 2, want.chains end
            end
        end
        local new = { best }
        -- It can be ground of its own too, for example rocks beside lower ones. Then a part of the other ground makes room for it.
        local split = level.split and level.split[want.kind] or SPLIT
        if want.kind and want.kind ~= spans and not spans and least > split and (left or right or #inside > 0) then
            local others = {}
            for _, chain in ipairs(inside) do others[#others + 1] = chain end
            others[#others + 1] = left
            if right ~= left then others[#others + 1] = right end
            want.left, want.right, want.chains, want.limit, want.isApart = nil, nil, others, least - split, true
            local found, cost = search(s, want)
            if found then
                local list = { found }
                columnsOf(found)
                cost = cost + split
                for _, chain in ipairs(others) do
                    local parts, own = cut(s, chain, found.x1, found.x2, want.keep)
                    for _, part in ipairs(parts) do list[#list + 1] = part end
                    cost = cost + own
                end
                if cost < least then best, least, gone, new = found, cost, others, list end
            end
        end
        if best then return replace(s, gone, new), best, least end
    end

    local function paint(s, kind, x1, x2, rows, keep)
        x1, x2 = max(0, x1), min(s.map.width - 1, x2)
        if x2 >= x1 then return make(s, { x1 = x1, x2 = x2, rows = rows, kind = kind, keep = keep }) end
    end

    -- Makes ground for a thing with one of these names. When there's ground already, it only changes a bit. Returns the list of all
    -- ground and the thing.
    local function found(s, names, x, y, ground)
        local bases, width = {}, huge
        for _, name in ipairs(names) do
            local isThere = {}
            for _, variant in ipairs(data.things[name] or {}) do
                local id = table.concat(variant.on, " ")
                if not isThere[id] then
                    isThere[id], width = true, min(width, #variant.on)
                    for _, base in ipairs(variant.bases) do bases[#bases + 1] = base end
                end
            end
        end
        if #bases == 0 then return end
        local x1 = max(0, x - floor((width - 1) / 2))
        local want = {
            x1 = x1, x2 = min(s.map.width - 1, x1 + width - 1), rows = {}, bases = bases, ground = ground, x = x, limit = ground and ROOM or ISLAND,
        }
        for column = want.x1, want.x2 do want.rows[column] = y end
        local list, chain = make(s, want)
        if not list then return end
        local thing = chain.place
        thing.chain, thing.isNew, thing.isMoved = chain, true, true
        return list, thing
    end

    -- What a thing, or the beginning of ground of a kind, looks like: { width =, tiles row by row }.
    local function show(name)
        local thing, x, y, cells = data.things[name], 0, 0, {}
        local piece
        for _, one in ipairs(thing and {} or data.pieces) do
            local isFirst = one.kind == name and one.to
            for state in pairs(one.before) do
                for _, before in ipairs(precede[state] or {}) do isFirst = isFirst and before.kind ~= name end
            end
            if isFirst and (not piece or piece.from and not one.from) then piece = one end
        end
        while piece and x < SHOWN do
            for _, cell in ipairs(piece.cells) do cells[#cells + 1] = { x + cell[1], y + cell[2], cell[3] } end
            x, y, piece = x + piece.width, y + piece.rise, flat(follow[piece.to], name)
        end
        if thing then cells = thing[1].cells end
        local left, right, top, bottom = huge, -huge, huge, -huge
        for _, cell in ipairs(cells) do
            left, right, top, bottom = min(left, cell[1]), max(right, cell[1]), min(top, cell[2]), max(bottom, cell[2])
        end
        if #cells == 0 then return end
        if not thing then right, bottom = min(right, left + SHOWN - 1), min(bottom, top + SHOWN - 1) end
        local width = right - left + 1
        local result = { width = width }
        for i = 1, width * (bottom - top + 1) do result[i] = HOLE end
        for _, cell in ipairs(cells) do
            if cell[1] <= right and cell[2] <= bottom then result[(cell[2] - top) * width + cell[1] - left + 1] = cell[3] end
        end
        return result
    end

    return {
        open = open, paint = paint, cut = cut, commit = commit, draw = draw, replace = replace, findVariant = findVariant, show = show,
        columnsOf = columnsOf, found = found, things = data.things or {}, period = period, near = near, highest = HIGHEST,
    }
end
