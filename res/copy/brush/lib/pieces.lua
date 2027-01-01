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
-- `foot = tile` of a column what it looks like below this one. Earth can't stand on floors without such tiles, for example on slopes.
-- `beside = { 1 or -1, tiles }` is what comes in the next or the previous column in the same rows, where there's only tiles.plain, for
-- example the edges of stones.
-- `joints = { [name of the piece before] = { { -1 or 0, row, tile }, ... } }` is what looks different where this piece comes after that
-- one: in the last column of that piece or in the first one of this piece, counted from the floor on the left of this piece. Where
-- neither of them has a tile, it's one more, such as the end of a root.
-- All earth between two ends has to reach the same ground, or the bottom of the map; after a piece with `apart` it can be another one.
-- With `tip = { tiles }` earth doesn't repeat: when `down` is too short to reach anything, the tip hangs in the air instead of it.
-- tiles.stands[picture][picture of a floor] = tile are the only floors that such earth can stand on, with its last tile above them. Or
-- it's { tile, another last tile of the earth }.
-- tiles.things[name] is a list of variants { on = "columns of the ground", x =, columns... }, `x` is where its first column is.
-- tiles.tall[name] is a thing of any height, such as a vine, see lib/tall.lua.
-- tiles.same[tile] is a tile with the same picture and another collision, tiles.other[picture] a list of those that it can be instead of.
-- tiles.floors has shapes of floors, see lib/floors.lua, tiles.ropes has ropes between poles, see lib/ropes.lua, and tiles.ledges has
-- shapes of floors that aren't ground, see lib/riders.lua.
-- In some maps everything below the ground is filled with tiles.below, and its lowest tiles look like tiles.closed[picture] then.
-- tiles.beside[picture] = { left, right, below, above } tells for tiles.other and tiles.fill what fits next to them: pictures, "." for
-- nothing, and "=12" when the picture looks like the usual picture 12 on this side. tiles.open has pictures with nothing at the edge on
-- some sides, as "sum: numbers", where the sum has 1 for the left side, 2 for the right, 4 for the lower and 8 for the upper one. Where
-- ground changes beside such an unusual picture, and it would look cut off there, the usual one comes back.
--
-- `near` is how far from the floor something painted still changes this ground instead of making another one, `reach` how far to the sides
-- it can change, `spans` a kind of ground that goes from edge to edge of the map, such as clouds. `instead[kind]` is a kind of ground for
-- places where there's no room for the earth of another kind. `alone[kind]` is true for ground that neither gives way to other ground nor
-- takes its place, such as ships. `period` is the length of the longest part that repeats, when it isn't made of pieces of one column.
-- `split[kind]` is how bad it is to put ground of its own in the place of a part of other ground that is a bit lower or higher, instead of
-- joining them; it's much for ground with slopes and little for rocks. A piece with `link` only joins ground, so it isn't bad to lose it.
-- One with `kept` is known when it's on the map, but never made. When it's an end, it's partly behind other ground or in front of it, and
-- becomes a usual one without that other ground. An end with `chosen` is only made by brushes that want it, see `ends` in lib/chains.lua.
-- The floor of a piece with `level` can go up and down as much as it wants, such as the bow of a ship: the whole piece counts as if it was
-- as high as the ground beside it.
--
-- Ground on the map is a list of { piece, x, y } from left to right. Its `first` and `last` tell where it stops: "end", "edge" of the
-- map or "rest", which is something unknown that it has to go on with. A few tiles that aren't known are a part of the ground or the
-- thing that they are in. More of them become a thing of the ground on which they stand or from which they hang, with the name "?".

local terrain = include("terrain")
local openMap = include("map")

local HOLE = -1
local HIGHEST = 16 -- rows above the floor that things can take
local MOST = 4096 -- pieces and variants of things
local WIDE = 64 -- columns of a piece
local EARTH, DEEP = 4, 13 -- rows of earth that tell what ground it is, and which one of those that look the same above
local LEAST = 3 -- rows of ground that have to be on the map, so that it can be recognized
local SURE = 0.69 -- how much of something has to be on the map
local ENOUGH = { usual = 0.59, kept = 0.8 } -- and of ground beside what is already known, more of a piece with `kept`
local ODD = 12 -- how much has to be there beside a column that looks otherwise, so that it's still the same ground
local FEW = 5 -- so many places at the edge of the map tell what other ground is there
local SHOWN = 5 -- columns and rows of ground in the picture of a brush
-- How bad it is when ground is a row away from where it was painted, to change or remove a column of it, one that is only a link, or
-- to have another kind there.
local FAR, CHANGED, GONE, LINK, OTHER = 8, 3, 40, 10, 3
-- For the eraser: how bad it is to take one more column, and more for each column on the way there, or to change one that stays, and more
-- for each row that it moves.
local TAKEN, TAKEN_FAR, KEPT, KEPT_FAR = 4, 2, 4, 8
local AWAY_FROM = 100
local BEFORE = 6 -- as FAR, for places where the mouse was before in the same move
local UNLIKE = 8 -- for each row that ground goes up or down where the mouse didn't
local CROSSED = 25 -- and for a column of earth to go through a thing below
local EXACT = 20 -- how many times worse it is for an island than for a new thing to be farther from the place where it should go
local LOOSE, COVERED = 60, 5 -- and for a column of ground under a thing to get another shape, or for a tile of a thing to be covered
local BESIDE = { -- beside what was painted
    steep = 4, next = 6, -- a column that goes up or down is worse when that's more than so many rows, and for each so many columns away
    few = 6, many = 150, -- so many columns can go, and that's how bad each more of them is
    least = 0, most = 400, -- the same for the other end of ground that a brush goes on with
    mixed = 20, -- for a column of another kind that doesn't look the same
}
-- How bad it can be: for the first column that was painted, for each more, and how many times as much for an island between others that
-- have to stay, because the clouds under it can only rise as far as there's room for them.
local CHANGES = { most = 300, more = 50, kept = 4 }
local OTHER_END = 60 -- and for an end that isn't one of those that a brush wants
local MOST_ASIDE = 8 -- how many columns more of ground can stay, so that it keeps an end that can't be made again
local SPLIT = 120 -- and for ground of its own in the place of a part of other ground, when the level doesn't tell
local LEVEL = 4 -- how many times worse it is to go up or down on the way to a usual end than elsewhere
local LONGER = 8 -- and how bad each more column on this way is
-- How far from the mouse a thing can be, and how much the ground can change, when it has to make room for the thing. Without ground
-- the thing brings its own, and that's how bad it can be.
local AWAY, ROOM, ISLAND = 6, 36, 60
local END, EDGE, BEHIND = { 1 }, { 0.5 }, { 0.5 } -- ground that is finished, and that goes on or ends behind the edge of the map
local REST = -0.5 -- and ground that just stops
local AIR = "air" -- what a tip stands on
local SIDES = { { -1, 0 }, { 1, 0 }, { 0, 1 }, { 0, -1 } }
local AROUND = { { -1, 0 }, { 1, 0 }, { 0, 1 }, { 0, -1 }, { -1, -1 }, { 1, -1 }, { -1, 1 }, { 1, 1 } }
local SEAM = 4 -- columns and rows between two halves of ground
local STRANGE = { -- tiles that aren't known
    few = 12, -- so many are only something small that goes with what it touches
    mainly = 0.75, -- which share of the places where it touches something has to be one ground
    most = 160, -- and so many can be a thing on ground
}
local SPREAD = 8 -- so many tiles that would stay as they are can get another look so that something isn't cut off in one place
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
    local alone = level.alone or {}
    local other, fill = {}, {} -- [picture] = { [picture that it can be instead of] = true }, pictures of earth
    local isFoot = {} -- pictures of floors below a wall
    local isSpan = { [data.below or HOLE] = true } -- those of ground that goes from edge to edge of the map
    local unusual = {} -- [picture] = { pictures that can be instead of it }
    for picture, list in pairs(data.other or {}) do
        other[picture] = {}
        for _, usual in ipairs(list) do
            other[picture][usual] = true
            addTo(unusual, usual, picture)
        end
    end
    for _, picture in ipairs(data.fill or {}) do fill[picture] = true end
    local fits, isAlike = {}, {} -- [picture] = for each of SIDES { [picture] = true }, those of tiles.beside
    for picture, sides in pairs(data.beside or {}) do
        fits[picture], isAlike[picture] = {}, {}
        for i, side in ipairs(sides) do
            fits[picture][i], isAlike[picture][i] = {}, {}
            for alike, one in side:gmatch("(=?)([%d.]+)") do
                (alike == "=" and isAlike or fits)[picture][i][tonumber(one) or wmEMPTY] = true
            end
        end
    end
    local openSides = { [wmEMPTY] = 15 } -- sums of 2 ^ (number in SIDES - 1) for sides of pictures where nothing is at the edge
    for _, text in ipairs(data.open or {}) do
        local sides, numbers = text:match("(%d+): (.*)")
        for first, last in numbers:gmatch("(%d+)%-?(%d*)") do
            for picture = tonumber(first), tonumber(last) or tonumber(first) do openSides[picture] = tonumber(sides) end
        end
    end
    -- Can another picture be on that side of an unusual one, when they aren't beside each other in the maps? Nothing is cut off there when
    -- both have nothing at the edge, and nobody knows about a picture that no brush has.
    local function isOpen(picture, other, side)
        local function hasNothing(one, i) return floor((openSides[one] or 0) / 2 ^ (i - 1)) % 2 == 1 end
        if not openSides[other] then return true end
        local isCut = not hasNothing(picture, side) and not (fits[picture] and fits[picture][side][wmEMPTY])
        return not isCut and hasNothing(other, side + (side % 2 == 1 and 1 or -1))
    end
    local follow, precede, starts, ends = {}, {}, {}, {} -- pieces by the state before and after them, and those that begin or end ground
    local where, thingAt = {}, {} -- [picture] = { { piece or variant, cell }, ... }
    local looksAt = {} -- [name of a column] = { { piece, number }, ... } of all columns like that
    local hasEarth, hasKept, lowest, deepest = false, false, 0, 0
    local closed = data.closed or {}
    local depths = {} -- [picture] = { [row below the floor where it can be] = true }
    local columnAs = {} -- [everything that a column consists of] = its number, the same one for columns of several pieces that are equal
    local looksLike = {} -- [name of a column] = { [row below the floor] = { cells of all columns like that } }
    local nextColumn = 0
    local period, widest = level.period or 1, 1 -- the longest part that repeats, the widest piece
    local isFlat = {} -- [kind] = true for ground that never goes up or down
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
        piece.rise, piece.kind, hasKept = piece.rise or 0, piece.kind or "g", hasKept or piece.kept or false
        widest, steepest = max(widest, piece.width), max(steepest, abs(piece.rise) / #piece)
        piece.rows, piece.names, piece.same, piece.before, piece.costs = {}, {}, {}, {}, {}
        for i = 1, piece.width do
            piece.rows[i] = not rows and 0 or rows[i]
            uneven = max(uneven, piece.level and 0 or abs(piece.rows[i] or 0))
            isFlat[piece.kind] = isFlat[piece.kind] ~= false and piece.rise == 0 and (piece.level or (piece.rows[i] or 0) == 0) and true
            piece.names[i] = piece.width == 1 and piece.name or piece.name .. "/" .. i
        end
        piece.tops, piece.lows = {}, {} -- pictures of its floor, the lowest row of each column
        for _, cell in ipairs(piece.cells) do
            if cell[2] == piece.rows[cell[1] + 1] then piece.tops[cell[1] + 1] = cell.picture end
            if piece.kind == spans then isSpan[cell.picture], isSpan[pictureOf(closed[cell.picture] or cell[3])] = true, true end
            piece.lows[cell[1] + 1] = max(piece.lows[cell[1] + 1] or -huge, cell[2])
        end
        piece.looks, piece.downs = words(piece.like), {}
        local bottom = 0
        for _, column in ipairs(piece) do bottom = max(bottom, column.down and column[1] + #column + #column.down or 0) end
        for i, column in ipairs(piece) do
            local look, all = piece.looks[i], { piece.kind, column[1] - (piece.rows[i] or 0), table.concat(column, " ", 2) }
            piece.looks[i] = look and look ~= "." and look or piece.names[i]
            addTo(looksAt, piece.looks[i], { piece, i })
            for _, list in ipairs { "down", "tip", "beside" } do all[#all + 1] = column[list] and table.concat(column[list], " ") or "" end
            all = table.concat(all, "/") .. "/" .. (column.foot or "") .. "/" .. (column.down and piece.again or 0)
            nextColumn = columnAs[all] and nextColumn or nextColumn + 1
            columnAs[all] = columnAs[all] or nextColumn
            piece.same[i] = columnAs[all]
            if column.down then
                local again, isWhole = column[1] + #column + #column.down == bottom and piece.again or 0, true
                hasEarth = true
                for _, tile in ipairs(column.down) do
                    if tile == HOLE then isWhole = false else fill[pictureOf(tile)] = true end
                end
                for _, tile in ipairs(column.tip or {}) do fill[pictureOf(tile)] = true end
                for j = 2, #(column.beside or {}) do fill[pictureOf(column.beside[j])] = true end
                if column.foot then isFoot[pictureOf(column.foot)] = true end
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
            piece.costs.edge = min(piece.costs.edge or huge, piece.costs[state]) -- where nobody sees what is before it
            addTo(follow, state, piece)
        end
        if not piece.from then
            piece.costs.none = piece.cost or 0
            starts[#starts + 1] = piece
        end
        if piece.to then addTo(precede, piece.to, piece) else ends[#ends + 1] = piece end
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
    -- value is the tile that the floor gets, if any, and the third one the last tile of earth above it, if it isn't the usual one.
    -- `last` is what the map has now in the last row above it.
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
        if type(foot) == "table" then return under, foot[1], foot[2] end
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

    -- [x] = { row of the floor or false, kind, name of the column, picture of the floor, only a link between other ground, its number, the
    -- row that counts instead of the floor in a piece with `level` }
    local function columnsOf(chain)
        if chain.columns then return chain.columns end
        chain.columns = {}
        for _, part in ipairs(chain) do
            local piece = part[1]
            for i = 1, piece.width do
                local row = piece.rows[i]
                chain.columns[part[2] + i - 1] = {
                    row and part[3] + row, piece.kind, piece.looks[i], piece.tops[i], piece.link, piece.same[i],
                    piece.level and part[3],
                }
            end
        end
        chain.x1, chain.x2 = chain[1][2], chain[#chain][2] + chain[#chain][1].width - 1
        return chain.columns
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
                    if piece.looks[1] == on[width - skip + 1] and not piece.kept then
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
        for _, one in ipairs(looksAt[on[1]] or {}) do
            if not one[1].kept then go({ { one[1], 0, 0 } }, one[1].width, one[1].rise, one[2] - 1, 0) end
        end
        return result
    end

    -- Tiles that a thing changes in the ground still belong to that, also in the columns beside those that it stands on.
    local function learnGround(variant)
        variant.bases, variant.rises = basesOf(variant), {}
        local left, right, rises = 0, #variant.on - 1, variant.rises
        for _, cell in ipairs(variant.cells) do
            if cell[2] >= 0 and not cell.isSoft then left, right = min(left, cell[1]), max(right, cell[1]) end
        end
        -- All places are counted from that of the thing.
        local function learn(piece, x, y)
            for _, own in ipairs(variant.cells) do
                local i = own[1] - x + 1
                for _, cell in ipairs(piece.looks[i] and looksLike[piece.looks[i]][own[2] - y - (piece.rows[i] or 0)] or {}) do
                    cell.also[own.picture] = true
                    for _, picture in ipairs(unusual[own.picture] or {}) do cell.also[picture] = true end
                end
            end
        end
        local function goRight(x, y, state)
            for _, piece in ipairs(x <= right and follow[state] or {}) do
                learn(piece, x, y)
                goRight(x + piece.width, y + piece.rise, piece.to)
            end
        end
        local function goLeft(x, y, states)
            for state in pairs(x > left and states or {}) do
                for _, piece in ipairs(precede[state] or {}) do
                    learn(piece, x - piece.width, y - piece.rise)
                    goLeft(x - piece.width, y - piece.rise, piece.before)
                end
            end
        end
        for _, base in ipairs(variant.bases) do
            for _, part in ipairs(base) do
                learn(part[1], part[2] - base.skip, part[3] - base.row)
                -- Rows of the floor under it, counted from its first column. Two ends of ground side by side look the same when one of
                -- them is higher. False where it can be different.
                for i = 1, part[1].width do
                    local column, row = part[2] + i - base.skip, part[1].rows[i] and part[3] + part[1].rows[i] - base.row
                    if rises[column] == nil then rises[column] = row end
                    if rises[column] ~= row then rises[column] = false end
                end
            end
            goRight(base.width - base.skip, base.rise - base.row, base.to)
            goLeft(-base.skip, -base.row, base.before)
        end
    end

    local count, names, things = #data.pieces, {}, data.things or {}
    local function nextIndex()
        count = count + 1
        return count
    end
    for name in pairs(things) do names[#names + 1] = name end
    table.sort(names) -- so that everything goes the same way each time
    for _, name in ipairs(names) do
        for _, variant in ipairs(things[name]) do
            variant.name, variant.on, variant.index = name, words(variant.on), nextIndex()
            variant.cells, variant.strips = readCells(variant, variant.x or 0)
            -- Columns of the two lowest rows above the floor, and the lower one of these. They show in a map where it stands.
            local left, right, row = huge, -huge, -HIGHEST
            for _, cell in ipairs(variant.cells) do
                if cell[3] ~= wmEMPTY then addTo(thingAt, cell.picture, { variant, cell }) end
                if cell[2] <= 0 then row = max(row, cell[2]) end
            end
            variant.isLow = row == -HIGHEST -- it only changes what is below the floor
            local first = huge
            for _, cell in ipairs(variant.cells) do
                first = min(first, cell[2])
                if variant.isLow or cell[2] == row or cell[2] == row - 1 then left, right = min(left, cell[1]), max(right, cell[1]) end
            end
            row = variant.isLow and 0 or row
            variant.foot, lowest, deepest = { left, right, row }, min(lowest, row - 1), max(deepest, variant.isLow and first or 0)
            learnGround(variant)
        end
    end
    local mendFloors = include("floors")(data, pictureOf, columnsOf)
    local ropes = include("ropes")(data, pictureOf)
    -- Tall things are known by the lowest ones, which are the first that are drawn.
    local talls = include("tall")(data, {
        pictureOf = pictureOf, readCells = readCells, columnsOf = columnsOf, words = words, nextIndex = nextIndex, around = AROUND,
        few = STRANGE.few,
        isLike = function(picture, usual) return picture == usual or other[picture] and other[picture][usual] or false end,
    })
    for _, tall in ipairs(talls) do
        things[tall.name] = {}
        for i, foot in ipairs(tall.feet) do
            learnGround(talls.raise(tall, foot, 0))
            things[tall.name][i] = #tall.top > 0 and talls.raise(tall, foot, 0) or nil
        end
        for _, join in ipairs(tall.joins) do learnGround(talls.raise(tall, nil, 0, join)) end
        for _, piece in ipairs(data.pieces) do
            for _, cell in ipairs(piece.cells) do
                for _, tile in pairs(tall.merge[cell.picture] or {}) do cell.also[pictureOf(tile)] = true end
            end
        end
    end

    -- A number for a part of ground, or a thing, in its place.
    local function idOf(part)
        local object = part.variant or part[1]
        return key(part.x or part[2], part.y or part[3]) * MOST + object.index
    end

    -- What a tile of a thing is. It's the same for all heights of one that can have any, as long as it looks the same.
    local function sourceOf(thing, cell)
        local foot = thing.variant.stands
        if not foot then return idOf(thing) .. " " end
        return thing.variant.name .. foot.index .. "=" .. cell.picture .. " " .. key(thing.x, thing.y) .. " "
    end

    -- Is enough of a thing on the map? One that was cut off by an edge in its `old` place can stay like that.
    local function isInside(map, variant, x, y, old)
        local foot = variant.foot
        return (x + foot[1] >= 0 and x + foot[2] < map.width or old and x == old.x) and (y + foot[3] >= 0 or old and y >= old.y)
    end

    -- Is this the name of a thing that only changes the ground below its floor?
    local function isLow(name) return things[name] and things[name][1] and things[name][1].isLow or false end

    -- The first variant of a thing that fits on these columns, or the thing itself when it isn't in tiles.things.
    local function findVariant(map, name, columns, x)
        for _, variant in ipairs(type(name) == "table" and { name } or things[name] or {}) do
            local fits = columns[x] and columns[x][1] and isInside(map, variant, x, columns[x][1])
            for i, column in ipairs(variant.on) do
                local under, rise = columns[x + i - 1], variant.rises and variant.rises[i]
                fits = fits and under and under[3] == column and (not rise or under[1] == columns[x][1] + rise)
            end
            if fits then return variant end
        end
    end

    -- Where ground stops without an end on a side, -1 or 1: the first column behind it, and its floor there.
    local function restOf(chain, side)
        local part = side < 0 and chain[1] or chain[#chain]
        if (side < 0 and chain.first or side > 0 and chain.last) ~= "rest" then return end
        return side < 0 and part[2] - 1 or part[2] + part[1].width, side < 0 and part[3] or part[3] + part[1].rise
    end

    -- A thing that isn't in tiles.things, which stands on these columns of ground or hangs from them: list = { { x, y, tile }, ... }.
    local strange = {}
    local function strangeThing(list, columns, x1, x2)
        local left, right, tops, rows = x1, x2, {}, {}
        for _, place in ipairs(list) do
            local x, y = place[1], place[2] - columns[x1][1]
            left, right, tops[x], rows[x] = min(left, x), max(right, x), min(tops[x] or huge, y), rows[x] or {}
            rows[x][y] = place[3]
        end
        local variant, id = { name = "?", x = left - x1, on = {}, bases = {}, foot = { 0, x2 - x1, 0 }, isStrange = true }, {}
        for x = left, right do
            local column = { tops[x] or 0 }
            for y = tops[x] or 0, rows[x] and HIGHEST * MOST or -1 do
                if not next(rows[x]) then break end
                column[#column + 1], rows[x][y] = rows[x][y] or HOLE, nil
            end
            variant[#variant + 1], id[#id + 1] = column, table.concat(column, " ")
        end
        for x = x1, x2 do variant.on[#variant.on + 1] = columns[x][3] end
        id = left - x1 .. "/" .. table.concat(variant.on, " ") .. "/" .. table.concat(id, "/")
        if not strange[id] then
            variant.cells, variant.strips = readCells(variant, variant.x)
            strange[id], variant.index = variant, nextIndex()
        end
        return strange[id]
    end

    -- All tiles of a variant, as { [key of the place] = tile }.
    local function tilesOf(variant)
        if not variant.tiles then
            variant.tiles = {}
            for _, cell in ipairs(variant.cells) do variant.tiles[key(cell[1], cell[2])] = cell[3] end
        end
        return variant.tiles
    end

    -- The thing on the map that this one was before it changed.
    local function originOf(thing)
        while thing.came or thing.was do thing = thing.came or thing.was end
        return thing
    end

    -- What is on a plane: ground and things on it, as far as it was looked for. Everything else is in the way. `map` is for one that has
    -- been changed, but isn't placed yet.
    local function open(plane, map)
        map = map or (ropes and ropes.open or openMap)(plane)
        local s = { map = map, chains = {}, things = {} }
        local grounds, tops = {}, {} -- what has a place: ground, and a thing in front of it or above it
        local inWay = {}
        local scores, before, after = {}, {}, {} -- what was found out about pieces in places
        local below = {} -- places where earth of known ground ends
        s.odd = {} -- places of ground with a tile that isn't in any of its pieces
        s.cleared = {} -- [key] = true where something that isn't known was taken from the map just now
        s.seams = {} -- [key] = { one half of ground, the other half, on which side of the first one } for such tiles between them
        s.extras = {} -- lists of { x, y, tile }: other earth around and under earth with a tip, with `parts` that it touches
        local extraAt = {} -- other ground can come there
        local placeOf, changed = {}, {} -- what ground should be there, where the tile isn't known, and where something changes it
        local isStrange, isTried, depth = {}, {}, 0 -- places that aren't known, as long as nobody looked what they belong to
        local columns = {} -- [x] = { { row, ground or false }, ... } for s.under
        local standing = {} -- [x] = { { row, thing }, ... } for s.isCrossed
        local filled = {} -- [x] = { [row] = the first row from there on that isn't empty }

        -- Is there this picture or one that can be in its place? Then it's nearly as good.
        local function isLike(picture, cell)
            if picture == cell.picture then return 1 end
            return cell.also[picture] and 0.98 or other[picture] and other[picture][cell.picture] and 0.9
        end

        -- How many tiles are like that. The top of the ground counts more, because it's always there. The third value tells how well the
        -- floor under its earth fits, that matters only when nothing else does.
        local function match(object, x, y)
            local good, count, fits = 0, 0, 0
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
                        if picture ~= wmEMPTY and not fill[picture] and not isLower then
                            if isFoot[picture] then fits = fits + (down.foot and pictureOf(down.foot) == picture and 1 or -1) end
                            break
                        end
                        if tiles[row + 1] ~= HOLE then
                            rows = rows + 1
                            if picture == pictureOf(tiles[row + 1]) then alike = alike + 1 end
                        end
                    end
                    if tiles == down.tiles or 2 * alike - rows > 2 * most - least then most, least = alike, rows end
                end
                good, count = good + most, count + least
            end
            return good, count, fits
        end

        -- How many rows further down are like the earth of a piece.
        local function depthOf(piece, x, y)
            local alike = 0
            for _, down in ipairs(piece.downs) do
                for row = EARTH, DEEP - 1 do
                    local tile, picture = earthAt(down, row), pictureOf(map.get(x + down.x, y + down.y + row))
                    if not tile or not fill[picture] then break end
                    if tile ~= HOLE and pictureOf(tile) == picture then alike = alike + 1 end
                end
            end
            return alike
        end

        -- How well a piece explains what is in a place, nothing when something else is there. EDGE is for one that nobody can see,
        -- because it's above or below the map.
        local function score(piece, x, y)
            local k = key(x, y) * MOST + piece.index
            if scores[k] == nil then
                local good, count, fits = match(piece, x, y)
                local least = count * (piece.kept and ENOUGH.kept or ENOUGH.usual)
                scores[k] = count == 0 and EDGE
                    or good >= least and good > 0 and good - 1.5 * (count - good) + (depthOf(piece, x, y) + fits) / 1000
            end
            return scores[k] or nil
        end

        -- One column can look otherwise when the ground goes on behind it. Then it's like the piece that should be there.
        local function isOdd(piece, x, y)
            local filled, count = 0, 0
            for _, cell in ipairs(piece.width == 1 and piece.cells or {}) do
                local tile = map.get(x, y + cell[2])
                if tile ~= wmOUTOFBOUND then count = count + cell.weight end
                if tile ~= wmOUTOFBOUND and tile ~= wmEMPTY then filled = filled + cell.weight end
            end
            return filled > count * SURE
        end

        -- The best pieces on one side of a place, as { how well they explain what is there, the nearest of them }. `value` is the same with
        -- other ground that begins right behind the end.
        local goRight
        local function goRightOf(piece, x, y)
            local after = x + piece.width
            return piece.to and goRight(after, y + piece.rise, piece.to) or after > map.width and BEHIND or END
        end
        -- How well a piece and everything on one side of it explain what is there. Right behind an end that's other ground, so that this
        -- one doesn't rather go on to it with a piece that fits less.
        local goLeftOf
        local behindEnds = { {}, {} }
        local function valueOf(piece, x, y, isLeft)
            local own = score(piece, x, y)
            if own == EDGE then return EDGE[1] end
            local next, value = (isLeft and goLeftOf or goRightOf)(piece, x, y), 0
            if not (isLeft and piece.from or not isLeft and piece.to) then
                local column, row = x + (isLeft and 0 or piece.width), y + (isLeft and 0 or piece.rise)
                local behind, k = behindEnds[isLeft and 1 or 2], key(column, row)
                for _, other in ipairs(behind[k] and {} or isLeft and ends or starts) do
                    local left, top = column - (isLeft and other.width or 0), row - (isLeft and other.rise or 0)
                    local isThere = (score(other, left, top) or EDGE) ~= EDGE
                    behind[k] = max(behind[k] or 0, isThere and valueOf(other, left, top, isLeft) or 0)
                end
                value = behind[k]
            end
            return (own or 0) + (next.value or next[1]) + value
        end
        function goRight(x, y, state)
            if x >= map.width then return EDGE end
            local k = key(x, y)
            after[state] = after[state] or {}
            if not after[state][k] then
                local best, found, canHide, isOpen, most = 0, nil, false, true, 0
                for _, piece in ipairs(follow[state] or {}) do
                    local own = score(piece, x, y)
                    local isHidden = own == EDGE
                    canHide = canHide or isHidden
                    own = isHidden and EDGE[1] or own and own + goRightOf(piece, x, y)[1]
                    local value = own and valueOf(piece, x, y)
                    if own and (not found or value > most) then best, most, found = own, value, isHidden and EDGE or piece end
                end
                local isOne = not found
                for _, piece in ipairs(isOne and follow[state] or {}) do
                    local next = piece.to and isOdd(piece, x, y) and goRight(x + 1, y + piece.rise, piece.to)
                    if next and next[2] and not next.isOdd and next[1] > max(best, ODD) then
                        best, found, isOpen = next[1], piece, next.isOpen
                    end
                end
                if not isOne and found ~= EDGE then isOpen = goRightOf(found, x, y).isOpen end
                -- When it can go on where nobody sees it, a few tiles that lead nowhere are rather from other ground.
                if canHide and isOpen and best < FEW then found = EDGE end
                local isOdd = isOne and found ~= nil
                if not found then best, most = REST, REST end
                after[state][k] = found == EDGE and EDGE or { best, found, isOdd = isOdd, isOpen = isOpen, value = max(best, most) }
            end
            return after[state][k]
        end
        local goLeft
        function goLeftOf(piece, x, y)
            local result, canHide = not piece.from and (x < 0 and BEHIND or END) or x <= 0 and EDGE, false
            for state in pairs(result and {} or piece.before) do
                local one = goLeft(x, y, state)
                local value, most = one.value or one[1], result and (result.value or result[1]) or -huge
                canHide = canHide or one == EDGE
                if value > most or value == most and one[2] and one[2].index < (result[2] or one[2]).index then result = one end
            end
            return canHide and result.isOpen and result[1] < FEW and EDGE or result
        end
        function goLeft(x, y, state)
            local k = key(x, y)
            before[state] = before[state] or {}
            if not before[state][k] then
                local best, found, canHide, isOpen, most = 0, nil, false, true, 0
                for _, piece in ipairs(precede[state] or {}) do
                    local left, top = x - piece.width, y - piece.rise
                    local own = score(piece, left, top)
                    local isHidden = own == EDGE
                    canHide = canHide or isHidden
                    own = isHidden and EDGE[1] or own and own + goLeftOf(piece, left, top)[1]
                    local value = own and valueOf(piece, left, top, true)
                    if own and (not found or value > most) then best, most, found = own, value, isHidden and EDGE or piece end
                end
                local isOne = not found
                for _, piece in ipairs(isOne and precede[state] or {}) do
                    local next = piece.from and isOdd(piece, x - 1, y - piece.rise) and goLeftOf(piece, x - 1, y - piece.rise)
                    if next and next[2] and not next.isOdd and next[1] > max(best, ODD) then
                        best, found, isOpen = next[1], piece, next.isOpen
                    end
                end
                if not isOne and found ~= EDGE then isOpen = goLeftOf(found, x - found.width, y - found.rise).isOpen end
                if canHide and isOpen and best < FEW then found = EDGE end
                local isOdd = isOne and found ~= nil
                if not found then best, most = REST, REST end
                before[state][k] = found == EDGE and EDGE or { best, found, isOdd = isOdd, isOpen = isOpen, value = max(best, most) }
            end
            return before[state][k]
        end

        local function addThing(thing)
            s.things[#s.things + 1] = thing
            for _, cell in ipairs(thing.variant.cells) do
                local x, y = thing.x + cell[1], thing.y + cell[2]
                if pictureOf(map.get(x, y)) == cell.picture then tops[key(x, y)] = thing end
            end
        end
        -- Adds tiles that aren't its own to a thing, such as branches, as lists like this: extra = { { x, y, tile }, ... } from the place of
        -- the thing has `holds`, those of its own tiles that they are instead of or that they touch from outside, `on`, columns of ground
        -- that some of them are in: { x, name, floor }, and `over`, all columns where they are over ground: { [x] = true }.
        s.extraCount = 0
        local function addParts(thing, list)
            local own, columns, left = tilesOf(thing.variant), columnsOf(thing.chain), {}
            thing.extras, s.extraCount = thing.extras or {}, s.extraCount + 1
            for _, place in ipairs(list) do
                local k = key(place[1], place[2])
                left[k], tops[k] = place, map.get(place[1], place[2]) ~= wmOUTOFBOUND and thing or nil
            end
            for _, start in ipairs(list) do -- each branch is one of its own
                local extra, isHeld, isOutside, next = { holds = {}, on = {}, over = {} }, {}, false, { start }
                for _, place in ipairs(next) do -- which gets longer
                    local k, x, y = key(place[1], place[2]), place[1] - thing.x, place[2] - thing.y
                    if left[k] then
                        local isInside, column = own[key(x, y)] ~= nil, columns[place[1]]
                        extra[#extra + 1], left[k], isOutside = { x, y, place[3] }, nil, isOutside or not isInside
                        extra.over[x] = column and column[1] and true or nil
                        if extra.over[x] and place[2] >= column[1] then
                            extra.on[#extra.on + 1] = { x, column[3], column[1] - thing.y }
                        end
                        for _, side in ipairs(isInside and { { 0, 0 } } or SIDES) do
                            local hold = key(x + side[1], y + side[2])
                            if own[hold] and not isHeld[hold] then
                                isHeld[hold], extra.holds[#extra.holds + 1] = true, { x + side[1], y + side[2], own[hold] }
                            end
                        end
                        for _, side in ipairs(AROUND) do next[#next + 1] = left[key(place[1] + side[1], place[2] + side[2])] end
                    end
                end
                if isOutside then table.insert(thing.extras, extra) end -- otherwise only a tile looks a bit different
            end
        end
        -- Is a thing only a part of another kind of thing that is there, such as one of two horns?
        local function isWithin(one, other)
            if one.variant.name == other.variant.name or one.good >= other.good then return false end
            local tiles = tilesOf(other.variant)
            for _, cell in ipairs(one.variant.cells) do
                local tile = tiles[key(cell[1] + one.x - other.x, cell[2] + one.y - other.y)]
                if not tile or pictureOf(tile) ~= cell.picture then return false end
            end
            return true
        end
        -- The best thing with the tile in a place, when most of it is there. The second value tells whether it's exactly like that.
        local function thingWith(chain, columns, x, y)
            local tile, found, most, isWhole = map.get(x, y), nil, nil, false
            for _, one in ipairs(not tops[key(x, y)] and tile ~= wmOUTOFBOUND and thingAt[pictureOf(tile)] or {}) do
                local variant, left = one[1], x - one[2][1]
                local base = columns[left]
                if base and base[1] and base[2] ~= spans and base[1] + one[2][2] == y then
                    local good, count = match(variant, left, base[1])
                    local share, isUsual = good / count + good / 1000, true
                    for i, name in ipairs(variant.on) do
                        local under = columns[left + i - 1]
                        if not under or under[3] ~= name then share, isUsual = share - 0.1, false end
                    end
                    local thing = good >= count * SURE and { variant = variant, x = left, y = base[1], chain = chain, good = good }
                    if thing and (not found or isWithin(found, thing) or share > most and not isWithin(thing, found)) then
                        found, most, isWhole = thing, share, isUsual and good == count
                    end
                end
            end
            return found, isWhole
        end
        local function readThings(chain)
            local columns, others, known = columnsOf(chain), {}, #s.things
            for _, thing in ipairs(talls.read(map, chain, s.find)) do
                addThing(thing)
                for _, twig in ipairs(talls.twigsOn(map, thing)) do
                    local list = {}
                    for _, cell in ipairs(twig) do list[#list + 1] = { thing.x + cell[1], thing.y + cell[2], cell[3] } end
                    addParts(thing, list)
                end
            end
            for x = max(0, chain.x1), min(map.width - 1, chain.x2) do
                local bottom = columns[x][1]
                for y = bottom and bottom + deepest or 0, bottom and bottom + lowest or 1, -1 do
                    local found, isWhole = thingWith(chain, columns, x, y)
                    if isWhole then addThing(found) elseif found then others[#others + 1] = { x, y } end
                end
            end
            -- Those that look a bit different, but not when it's one of the first ones again, on other ground.
            for _, place in ipairs(others) do
                local found, count = thingWith(chain, columns, place[1], place[2]), 0
                for _, cell in ipairs(found and found.variant.cells or {}) do
                    if tops[key(found.x + cell[1], found.y + cell[2])] then count = count + 1 end
                end
                if found and 2 * count <= #found.variant.cells then addThing(found) end
            end
            -- The end of other ground can be under one of them too.
            for i = known + 1, #s.things do
                local thing, links = s.things[i], {}
                for x = thing.x, thing.x + (thing.chain == chain and not thing.variant.tall and #thing.variant.on or 0) - 1 do
                    local other = not columns[x] and select(2, s.find(x, thing.y + 1))
                    if other and other ~= chain then
                        if not links[other] then links[#links + 1], links[other] = { other, {} }, #links + 1 end
                        links[links[other]][2][x] = true
                    end
                end
                thing.links = links[1] and links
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

        -- Earth belongs to what is above it.
        local function readAbove(x, y)
            local top = y
            while fill[pictureOf(map.get(x, top))] and not grounds[key(x, top)] do top = top - 1 end
            if top < y and map.get(x, top) ~= wmEMPTY and map.get(x, top) ~= wmOUTOFBOUND then s.find(x, top) end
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
                    if not fill[pictureOf(map.get(x, y))] then return end
                    if grounds[k] == nil then readAbove(x, y) end
                    if extraAt[k] or tops[k] or grounds[k] and not isDeep[k] then return end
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
            local right = goRightOf(part[1], part[2], part[3])
            return right[2] and { right[2], part[2] + part[1].width, part[3] + part[1].rise }, right
        end
        -- How well ground through this part explains what is there.
        local function shareOf(part)
            local piece, x, y = part[1], part[2], part[3]
            local own = score(piece, x, y) or 0
            return valueOf(piece, x, y, true) + valueOf(piece, x, y) - own
        end

        -- All ground that a part belongs to.
        local function wholeOf(found)
            local chain, part = { found, first = "rest", last = "rest" }, found
            while part do
                local left
                part, left = leftOf(part)
                if left == END or left == EDGE or left == BEHIND then chain.first = left == EDGE and "edge" or "end" end
                if part then table.insert(chain, 1, part) end
            end
            part = found
            while part do
                local right
                part, right = rightOf(part)
                if right == END or right == EDGE or right == BEHIND then chain.last = right == EDGE and "edge" or "end" end
                if part then chain[#chain + 1] = part end
            end
            return chain
        end
        -- Calls visit(key) for all tiles that ground explains.
        local function visitLike(chain, visit)
            for _, part in ipairs(chain) do
                for _, cell in ipairs(part[1].cells) do
                    local x, y = part[2] + cell[1], part[3] + cell[2]
                    if isLike(pictureOf(map.get(x, y)), cell) then visit(key(x, y)) end
                end
            end
        end
        -- The part of ground that explains best what is in one of these places and beside it, its share and whether it's all there.
        local function bestPart(x, y, places)
            local found, most, isWhole, tried = nil, nil, false, {}
            local function try(list, column, row)
                for _, one in ipairs(list or {}) do
                    local piece, left, top = one[1], column - one[2][1], row - one[2][2]
                    local strip = piece.strips[x - left + 1]
                    local isIn = strip and y >= top + strip.top and y <= top + strip.bottom
                    local good, count = match(piece, left, top)
                    if isIn and good >= min(4.9, count) and good >= count * SURE and not tried[key(left, top) * MOST + piece.index] then
                        tried[key(left, top) * MOST + piece.index] = true
                        local share = shareOf { piece, left, top }
                        if not most or share > most then found, most, isWhole = { piece, left, top }, share, good == count end
                    end
                end
            end
            for _, place in ipairs(places) do
                local picture = pictureOf(map.get(x + place[1], y + place[2]))
                try(where[picture], x + place[1], y + place[2])
                for _, usual in ipairs(#places == 1 and data.other and data.other[picture] or {}) do try(where[usual], x, y) end
            end
            -- This tile can be an unusual one, so ground that doesn't explain it is better when the parts beside it fit more.
            for _ = 1, found and 4 or 0 do
                local isBetter = false
                for _, part in ipairs { leftOf(found) or found, rightOf(found) or found } do
                    local share = shareOf(part)
                    if share > most + 0.001 then found, most, isBetter = part, share, true end
                end
                if not isBetter then break end
            end
            return found, most, isWhole
        end

        -- Reads the ground that a tile belongs to: the pieces that explain best what is there.
        local partAt = {}
        local function read(x, y)
            local found, most, isWhole = bestPart(x, y, { { 0, 0 } })
            if not found then return end
            local chain = wholeOf(found)
            -- The same when it's a bad explanation of what the tiles beside it show better, or ground that is too short.
            local other, more = nil, nil
            local isShort = #chain == 1 or chain.first == "rest" or chain.last == "rest"
            if isShort or not isWhole then other, more = bestPart(x, y, SIDES) end
            for _, cell in ipairs(isShort and found[1].cells or {}) do
                local one, share = bestPart(found[2] + cell[1], found[3] + cell[2], { { 0, 0 } })
                if one and share > (more or most) then other, more = one, share end
            end
            local start, isUnusual = key(x, y), false
            if other and more > most + 0.001 then
                local better, isThere, count, same = wholeOf(other), {}, 0, 0
                visitLike(better, function(k) isThere[k] = true end)
                visitLike(chain, function(k) count, same = count + 1, same + (isThere[k] and 1 or 0) end)
                if same > count / 2 then chain, isUnusual = better, isShort and #chain > 1 and not isThere[start] end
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
                    if isInside or isUnusual then grounds[start], s.odd[start] = owner, not isInside or s.odd[start] end
                    return owner
                end
            end
            -- What is mostly other ground already is only an unusual place of that.
            local count, shares, owner = 0, {}, nil
            visitLike(chain, function(k)
                local ground = grounds[k]
                count = count + 1
                if ground then shares[ground] = (shares[ground] or 0) + 1 end
                if ground and shares[ground] > (shares[owner] or 0) then owner = ground end
            end)
            if owner and shares[owner] > count / 2 then
                grounds[start], s.odd[start] = owner, true
                return owner
            end
            for _, part in ipairs(chain) do partAt[idOf(part)] = chain end
            s.chains[#s.chains + 1] = chain
            for i, part in ipairs(chain) do
                for _, cell in ipairs(i > 1 and part[1].joints and part[1].joints[chain[i - 1][1].name] or {}) do
                    local k = key(part[2] + cell[1], part[3] + cell[2])
                    if cell[3] ~= HOLE and pictureOf(map.get(split(k))) == pictureOf(cell[3]) then grounds[k] = grounds[k] or chain end
                end
                local isWhole = score(part[1], part[2], part[3]) == nil
                for _, cell in ipairs(part[1].cells) do
                    local i, j = part[2] + cell[1], part[3] + cell[2]
                    local picture, k = pictureOf(map.get(i, j)), key(i, j)
                    if isLike(picture, cell) or isWhole and picture ~= wmEMPTY or picture == data.below then
                        grounds[k], changed[k] = grounds[k] or chain, not grounds[k] and picture ~= cell.picture or changed[k]
                    else
                        placeOf[k] = placeOf[k] or chain
                    end
                end
                for _, down in ipairs(part[1].downs) do
                    local i, j, row = part[2] + down.x, part[3] + down.y, 0
                    local function isEarthAt(row)
                        local tile, picture = earthAt(down, row), pictureOf(map.get(i, j + row))
                        if tile == HOLE then return picture == wmEMPTY end
                        return tile and fill[picture] and not grounds[key(i, j + row)], tile and picture == pictureOf(tile)
                    end
                    while earthAt(down, row) do
                        local k, isHole = key(i, j + row), earthAt(down, row) == HOLE
                        if isEarthAt(row) then
                            if not isHole then grounds[k] = chain end
                        else
                            -- One tile can be missing or unknown.
                            local isEarth, isUsual = isEarthAt(row + 1)
                            if isHole or not isEarth or not isUsual then break end
                            placeOf[k] = placeOf[k] or chain
                        end
                        row = row + 1
                    end
                    if earthAt(down, row) then below[#below + 1] = { i, j + row } end
                end
            end
            if isUnusual and not grounds[start] then grounds[start], s.odd[start] = chain, true end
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
            talls.visitEnds(map, x, y, function(endX, endY)
                s.find(endX, endY)
                return tops[key(x, y)]
            end)
        end

        -- Which column of its ground a place belongs to. Earth that gets wider further down belongs to the nearest piece above it. Nothing
        -- when it's what other ground stands in, such as clouds: that only goes when nothing else is left there.
        function s.columnAt(x, y)
            local extra, ground, best = extraAt[key(x, y)], grounds[key(x, y)], nil
            for _, part in ipairs(spans and isSpan[pictureOf(map.get(x, y))] and ground or {}) do
                if part[1].kind ~= spans then return end
            end
            for _, part in ipairs(extra and ground or {}) do
                local column = max(part[2], min(part[2] + part[1].width - 1, x))
                if extra.parts[idOf(part)] and (not best or abs(column - x) < abs(best - x)) then best = column end
            end
            return best or x
        end
        -- How many rows below its floor a place is, when ground has a tile of its own there, and what kind of ground it is. Earth isn't
        -- one.
        function s.depthAt(x, y)
            local _, ground = s.find(x, y)
            for _, part in ipairs(ground or {}) do
                for _, cell in ipairs(x >= part[2] and x < part[2] + part[1].width and part[1].cells or {}) do
                    if part[2] + cell[1] == x and part[3] + cell[2] == y then
                        local column = columnsOf(ground)[x]
                        return y - (column[7] or column[1] or part[3]), part[1].kind
                    end
                end
            end
            local column = ground and columnsOf(ground)[x] -- the earth under it
            if column and column[1] and y > column[1] then return y - (column[7] or column[1]), column[2] end
        end
        -- The ground that stops without an end right beside a place, as a list of { ground, its last column there }.
        function s.restAt(x, y)
            local result = {}
            for _, chain in ipairs(s.chains) do
                for side = -1, 1, 2 do
                    local column, row = restOf(chain, side)
                    if column == x and abs(row - y) <= SEAM then result[#result + 1] = { chain, x - side } end
                end
            end
            return result
        end

        -- A few tiles that aren't known are a part of a thing when one of them is instead of a tile of it, or when they touch no other
        -- thing and don't stand on ground. For example a branch. Returns true when there's such a thing.
        local function addExtra(list, isAlone)
            local thing, isOwn, isOther = nil, false, false
            for _, place in ipairs(#list <= 2 * STRANGE.few and list or {}) do
                for _, side in ipairs(SIDES) do
                    local other = tops[key(place[1] + side[1], place[2] + side[2])]
                    if other and not other.variant.isStrange then
                        local row = place[2] - other.y
                        local isInstead = row < 0 and tilesOf(other.variant)[key(place[1] - other.x, row)] ~= nil
                        if not thing or isInstead and not isOwn then thing, isOwn = other, isInstead end
                    end
                    isOther = isOther or other ~= nil and other ~= thing
                end
            end
            if not thing or not isOwn and (isOther or not isAlone) then return end
            local own, ceiling = {}, talls.ceiling(s.chains, thing)
            for _, place in ipairs(list) do
                -- What is only an unusual look of other ground that it doesn't touch stays there.
                local ground = grounds[key(place[1], place[2])]
                if not ground or ground == thing.chain or ground == ceiling then own[#own + 1] = place end
            end
            addParts(thing, own)
            return true
        end
        -- Finds all of them.
        function s.lookBeside(thing)
            for _, cell in ipairs(not thing.isLookedAt and thing.variant.cells or {}) do
                s.find(thing.x + cell[1], thing.y + cell[2])
                for _, side in ipairs(SIDES) do s.find(thing.x + cell[1] + side[1], thing.y + cell[2] + side[2]) end
            end
            thing.isLookedAt = true
        end

        -- Tiles that aren't known are a thing all the same when they stand on ground or hang from it, and there aren't too many. Those in
        -- places of ground belong to that when they don't touch any others, or when they are under earth of other ground. Things that lean
        -- and stand below the map are always things without ground.
        local function readStrange(startX, startY)
            local list, isIn, isBig = {}, {}, false
            local function add(x, y)
                local k, tile = key(x, y), map.get(x, y)
                if isIn[k] or tile == wmEMPTY or tile == wmOUTOFBOUND then return end
                s.find(x, y)
                if tops[k] or grounds[k] and not changed[k] then return end
                local ground, above = grounds[k] or placeOf[k], y > 0 and select(2, s.find(x, y - 1))
                if ground and above and above ~= ground and fill[pictureOf(map.get(x, y - 1))] then
                    if not grounds[k] then grounds[k], s.odd[k], isStrange[k] = ground, true, nil end
                    return
                end
                isIn[k], list[#list + 1], isBig = true, { x, y, tile }, isBig or isStrange[k] == false
            end
            add(startX, startY)
            for _, place in ipairs(list) do -- which gets longer
                for _, side in ipairs(#list <= STRANGE.most and AROUND or {}) do add(place[1] + side[1], place[2] + side[2]) end
            end
            for i = #list, 1, -1 do -- the rest of it can be known by now
                local k = key(list[i][1], list[i][2])
                isTried[k] = true -- it's the same list from each of them
                if tops[k] or grounds[k] and not changed[k] then table.remove(list, i) elseif isStrange[k] then isStrange[k] = false end
            end
            if isBig or #list > STRANGE.most or talls.findFree(map, list) then return end
            -- Where ground stops without an end, this is more of it.
            for _, place in ipairs(list) do
                if s.restAt(place[1], place[2])[1] then return end
            end
            if addExtra(list) then return end
            -- Columns where it's on ground or below it: touched[ground] = { on = { [x] = true }, below = { [x] = true } }.
            local touched, order, isInside, isIn, left, right = {}, {}, true, false, huge, -huge
            local function touch(ground, name, x)
                if not touched[ground] then
                    order[#order + 1] = ground
                    touched[ground] = { on = {}, below = {}, count = { on = 0, below = 0 } }
                end
                local one = touched[ground]
                if not one[name][x] then one[name][x], one.count[name] = true, one.count[name] + 1 end
            end
            local function groundAt(x, y) return grounds[key(x, y)] or placeOf[key(x, y)] end
            for _, place in ipairs(list) do
                local x, y = place[1], place[2]
                local ground = groundAt(x, y)
                local under, above = ground or grounds[key(x, y + 1)], not ground and groundAt(x, y - 1)
                local floorUnder, floorAbove = under and columnsOf(under)[x], above and columnsOf(above)[x]
                isInside, isIn, left, right = isInside and ground, isIn or ground, min(left, x), max(right, x)
                if floorUnder and floorUnder[1] and y <= floorUnder[1] then touch(under, "on", x) end
                if floorAbove and floorAbove[1] and y > floorAbove[1] then touch(above, "below", x) end
            end
            if isInside then
                for _, place in ipairs(list) do
                    local k = key(place[1], place[2])
                    if not grounds[k] then grounds[k], s.odd[k] = placeOf[k], true end
                end
                return
            end
            -- What only touches ground at one side, such as a tree beside it, isn't on it.
            local least, best, how = { on = (right - left + 1) / 6, below = (right - left + 1) / 3 }, nil, nil
            for _, name in ipairs { "on", "below" } do
                for _, ground in ipairs(best and {} or order) do
                    local count = touched[ground].count[name]
                    if count >= least[name] and count > (best and touched[best].count[name] or 0) then best, how = ground, name end
                end
            end
            if not isIn and addExtra(list, true) or not best then return end
            local columns, x1, x2 = columnsOf(best), huge, -huge
            for x in pairs(touched[best][how]) do x1, x2 = min(x1, x), max(x2, x) end
            for x = x1, x2 do if not columns[x][1] then return end end
            local variant = strangeThing(list, columns, x1, x2)
            local thing = { variant = variant, x = x1, y = columns[x1][1], chain = best, isBelow = how == "below" }
            for _, ground in ipairs(order) do
                local one = touched[ground]
                local name = one.count.on >= least.on and "on" or one.count.below >= least.below and "below"
                if ground ~= best and name then
                    thing.links = thing.links or {}
                    table.insert(thing.links, { ground, one[name] })
                end
            end
            s.things[#s.things + 1] = thing
            for _, place in ipairs(list) do
                local k = key(place[1], place[2])
                tops[k], grounds[k] = thing, grounds[k] or placeOf[k]
            end
        end

        -- What is in a place: a thing or ground. The second value is the ground under a thing.
        function s.find(x, y)
            local k = key(x, y)
            if tops[k] == nil and grounds[k] == nil then
                local tile = map.get(x, y)
                grounds[k], depth = false, depth + 1
                readAbove(x, y)
                if not grounds[k] and tile ~= wmEMPTY and tile ~= wmOUTOFBOUND and not read(x, y) then readUnder(x, y) end
                isStrange[k], depth = tile ~= wmEMPTY and tile ~= wmOUTOFBOUND or nil, depth - 1
            end
            -- An unusual tile in the place of ground can be a part of something that isn't known too.
            if depth == 0 and not tops[k] and (isStrange[k] and not grounds[k] or changed[k] and not isTried[k]) then
                isTried[k], depth = true, 1
                readStrange(x, y)
                depth = 0
            end
            return tops[k] or grounds[k] or nil, grounds[k] or nil
        end
        -- Finds out which unusual tiles in places of ground belong to something that isn't known.
        function s.lookAtUnusual()
            local list = {}
            for k in pairs(changed) do if not isTried[k] and not tops[k] then list[#list + 1] = k end end
            table.sort(list)
            for _, k in ipairs(list) do s.find(split(k)) end
        end
        -- All tiles that aren't known around one of them, like a thing without ground: { variant =, x =, y =, isLoose = true }, or false
        -- when there's something known or nothing. When they are things that stand below the map, it's one of these, see talls.findFree.
        local loose = {}
        function s.looseAt(x, y)
            local start = key(x, y)
            if loose[start] == nil then
                local list, one = {}, { variant = { isStrange = true, on = {}, cells = {} }, x = x, y = y, isLoose = true }
                local function add(i, j)
                    local k, tile = key(i, j), map.get(i, j)
                    if loose[k] == nil and tile ~= wmEMPTY and tile ~= wmOUTOFBOUND and not s.find(i, j) then
                        loose[k], list[#list + 1], one.variant.cells[#list + 1] = one, { i, j }, { i - x, j - y, tile }
                    end
                end
                add(x, y)
                for _, place in ipairs(list) do -- which gets longer
                    for _, side in ipairs(AROUND) do add(place[1] + side[1], place[2] + side[2]) end
                end
                for i, place in ipairs(list) do place[3] = one.variant.cells[i][3] end
                for _, free in ipairs(#list > 0 and talls.findFree(map, list) or {}) do
                    free.isLoose, free.isMore = true, {} -- isMore has places of small things on its sides
                    for _, cell in ipairs(free.more) do
                        if not tilesOf(free.variant)[key(cell[1], cell[2])] then
                            free.isMore[key(free.x + cell[1], free.y + cell[2])] = true
                        end
                    end
                    for _, some in ipairs { free.variant.cells, free.more } do
                        for _, cell in ipairs(some) do
                            -- Where two of them overlap it's the one that is seen there.
                            local i, j = free.x + cell[1], free.y + cell[2]
                            local k = key(i, j)
                            local isBehind = loose[k] and loose[k] ~= one and pictureOf(map.get(i, j)) ~= pictureOf(cell[3])
                            if not isBehind then loose[k] = free end
                        end
                    end
                end
                loose[start] = loose[start] or false
            end
            return loose[start]
        end
        -- Is there something in a place that nobody could tell from something else that is right beside it? That's what isn't known, and
        -- parts of known things that aren't in the tiles, such as branches.
        function s.isUnknown(x, y)
            local object = s.find(x, y) or s.looseAt(x, y)
            local variant = object and object.variant
            return variant and (variant.isStrange or not tilesOf(variant)[key(x - object.x, y - object.y)]) or false
        end
        -- The only ground that something unknown touches, false when there's none or more of them. When it's small, another one can be
        -- beside it in a few places. one.grounds are all that it touches then, without such ones.
        local function onlyGround(one)
            if one.ground ~= nil then return one.ground end
            local counts, sum, best, isSmall = {}, 0, nil, #one.variant.cells <= STRANGE.few
            for _, sides in ipairs { isSmall and SIDES or {}, AROUND } do
                for _, cell in ipairs(sum == 0 and one.variant.cells or {}) do
                    for _, side in ipairs(sides) do
                        local object, ground = s.find(one.x + cell[1] + side[1], one.y + cell[2] + side[2])
                        ground = ground or object and object.chain
                        if object then
                            counts[ground], sum = (counts[ground] or 0) + 1, sum + 1
                            if counts[ground] > (counts[best] or 0) then best = ground end
                        end
                    end
                end
            end
            one.ground = best and counts[best] >= sum * (isSmall and STRANGE.mainly or 1) and best or false
            one.grounds = one.ground and { [best] = true } or counts
            return one.ground
        end
        function s.groundsOf(one)
            onlyGround(one)
            return one.grounds
        end
        -- A few tiles that aren't known go with the ground that they touch: returns that ground and the tiles as in looseAt.
        function s.partAt(x, y)
            local part = s.looseAt(x, y)
            local ground = part and #part.variant.cells <= STRANGE.few and not part.variant.tall and onlyGround(part)
            if ground then return ground, part end
        end
        -- Is a tile between two halves of ground that both move?
        function s.isInside(k, new)
            local halves = s.seams[k]
            return not halves or new.group and new.group.new[halves[1]] and new.group.new[halves[2]] and true or false
        end
        -- Finds everything else that goes along with ground when it becomes `new` in another place: what isn't known and only touches this
        -- ground, and unusual tiles of it where none of its pieces has one.
        function s.findParts(ground, new)
            if ground.parts then return end
            local isIn, list = new.group and new.group.isPart or {}, {} -- isIn has parts and keys of places
            ground.parts, ground.hasPart = {}, isIn
            for k, owner in pairs(s.owners) do if (owner.chain or owner) == ground then list[#list + 1] = k end end
            for _, one in ipairs(new.group and new.group.unknown or {}) do
                if not isIn[one] then isIn[one], ground.parts[#ground.parts + 1] = true, one end
            end
            for _, place in ipairs(list) do -- which gets longer
                local x, y = split(place)
                for _, side in ipairs(AROUND) do
                    local i, j = x + side[1], y + side[2]
                    local k, on, part = key(i, j), s.partAt(i, j)
                    if on == ground and not isIn[part] then isIn[part], ground.parts[#ground.parts + 1] = true, part end
                    if not isIn[k] and s.find(i, j) == ground and s.odd[k] and not s.drawn[k] and s.isInside(k, new) then
                        isIn[k], list[#list + 1] = true, k
                        ground.parts[#ground.parts + 1] = { variant = { cells = { { 0, 0, map.get(i, j) } } }, x = i, y = j }
                    end
                end
            end
        end
        -- Where these parts go: adds { x, y, new x, new y, tile } to a list. `cells` is what ground and things look like then, and `owners`
        -- who has these places. Returns false when there's no room for one of them, or when one is cut off by the edge of the map and would
        -- show that.
        function s.moveParts(ground, new, cells, owners, along)
            local shift, hasRoom = new.shift, true
            for _, part in ipairs(ground.parts) do
                local places, isMoved, isFree = {}, true, true
                for i, cell in ipairs(part.variant.cells) do
                    local x, y = part.x + cell[1], part.y + cell[2]
                    local newX, newY = x + shift[1], y + shift[2]
                    local tile, k = map.get(newX, newY), key(newX, newY)
                    places[i] = { x, y, newX, newY, cell[3] }
                    for _, side in ipairs(shift[3] and AROUND or {}) do -- only a part of the ground moves
                        local isOn = s.find(x + side[1], y + side[2])
                        if isOn and (newX + side[1] < shift[3] or newX + side[1] > shift[4]) then isMoved = false end
                    end
                    -- It can be in front of the same tile as before, or of earth that goes on below its ground.
                    local isCovered = cells[k] and cells[k] ~= s.drawn[key(x, y)] and (owners[k] ~= new or shift[3])
                    local isGone = s.drawn[k] or ground.hasPart[s.looseAt(newX, newY) or k]
                    if tile ~= wmOUTOFBOUND and (isCovered or tile ~= wmEMPTY and not isGone) then isFree = false end
                    local behindX = shift[1] > 0 and x == 0 and -1 or shift[1] < 0 and x == map.width - 1 and 1 or 0
                    local behindY = shift[2] > 0 and y == 0 and -1 or shift[2] < 0 and y == map.height - 1 and 1 or 0
                    if behindX ~= 0 and not cells[key(newX + behindX, newY)] then isFree = false end
                    if behindY ~= 0 and not cells[key(newX, newY + behindY)] then isFree = false end
                end
                for _, place in ipairs(isMoved and isFree and places or {}) do along[#along + 1] = place end
                hasRoom = hasRoom and (isFree or not isMoved)
            end
            return hasRoom
        end
        -- The first thing below a place that isn't one of these grounds or a thing on them: ground, false for something unknown or nil.
        -- The second value is its row.
        function s.under(x, y, gone)
            if not columns[x] then
                columns[x], standing[x] = {}, {}
                for row = 0, map.height - 1 do
                    if map.get(x, row) ~= wmEMPTY then
                        local object, ground = s.find(x, row)
                        if not object and not ground then ground = s.partAt(x, row) end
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
        -- The first row from a place down that isn't empty, or the one below the map.
        local function nextFilled(x, y)
            if not filled[x] then
                filled[x] = {}
                local row = map.height
                for i = map.height - 1, 0, -1 do
                    if map.get(x, i) ~= wmEMPTY or map.isInWay(x, i) then row = i end
                    filled[x][i] = row
                end
            end
            return filled[x][max(0, y)] or map.height
        end
        s.nextFilled = nextFilled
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
                        isEmpty = (tile == wmEMPTY or tile == wmOUTOFBOUND) and not map.isInWay(cellX, cellY)
                        if not isEmpty then object, ground = s.find(cellX, cellY) end
                        if not isEmpty and not object and not ground then ground = s.partAt(cellX, cellY) end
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
        -- Calls visit(key) for all places that belong to ground.
        function s.visitOwn(ground, visit)
            for k, owner in pairs(grounds) do if owner == ground then visit(k) end end
        end
        -- Tiles that aren't known between two halves of ground, near a place, belong to both.
        function s.addSeam(one, other, side, x, y)
            for column = x - SEAM, x + SEAM - 1 do
                for row = y - SEAM / 2, y + 2 * SEAM do
                    local k, tile = key(column, row), map.get(column, row)
                    if tile ~= wmEMPTY and tile ~= wmOUTOFBOUND and not s.find(column, row) then
                        grounds[k], s.odd[k], s.seams[k] = one, true, { one, other, side }
                    end
                end
            end
        end
        -- Finds what is on ground and right below it.
        function s.lookOn(chain)
            for _, part in ipairs(chain) do
                for _, cell in ipairs(part[1].cells) do
                    for row = cell[2] - 1, cell[2] + 1 do s.find(part[2] + cell[1], part[3] + row) end
                end
            end
        end
        function s.look(x1, y1, x2, y2)
            for y = max(0, y1), min(map.height - 1, y2) do
                for x = max(0, x1), min(map.width - 1, x2) do s.find(x, y) end
            end
        end
        return s
    end

    -- Both ends of ground, as { side, part }.
    local function endsOf(chain) return { { -1, chain[1] }, { 1, chain[#chain] } } end

    -- The ground that begins where this one stops without an end, on the right or, with side -1, on the left. It's in maps where ground was
    -- put together from two halves in a way that isn't usual.
    local function otherHalf(s, chain, side)
        chain.halves = chain.halves or {}
        if chain.halves[side] ~= nil then return chain.halves[side] or nil end
        chain.halves[side] = false
        local x, y = restOf(chain, side)
        if not x then return end
        x = side < 0 and x + 1 or x
        s.look(x - SEAM - 1, y - SEAM, x + SEAM, y + SEAM)
        for _, other in ipairs(s.chains) do
            local column, row = restOf(other, -side)
            column = column and (side > 0 and column + 1 or column)
            if other ~= chain and column and abs(column - x) <= SEAM and abs(row - y) <= SEAM then
                chain.halves[side], other.halves = other, other.halves or {}
                other.halves[-side] = chain
                s.addSeam(chain, other, side, x, y)
                return other
            end
        end
    end
    local function findHalves(s, chain)
        otherHalf(s, chain, -1)
        otherHalf(s, chain, 1)
    end
    -- Everything that has to move together with ground: a list of ground, where something stands on both or where one stops without an end
    -- and the other one goes on. `unknown` is what isn't known and stands on it or is where it stops, as in s.looseAt.
    local function groupOf(s, ground)
        local group, isIn = { ground, unknown = {}, isPart = {} }, { [ground] = true }
        local function add(other)
            if other and not isIn[other] then isIn[other], group[#group + 1] = true, other end
        end
        local function addUnknown(x, y)
            local one = s.looseAt(x, y)
            if not one or one.variant.tall or isIn[one] then return end
            isIn[one], group.unknown[#group.unknown + 1] = true, one
            for other in pairs(s.groundsOf(one)) do add(other) end
        end
        for _, chain in ipairs(group) do -- which gets longer
            s.lookOn(chain)
            for _, one in ipairs(endsOf(chain)) do
                local side, part = one[1], one[2]
                local isRest = (side < 0 and chain.first or side > 0 and chain.last) == "rest"
                if isRest then add(otherHalf(s, chain, side)) end
                for _, cell in ipairs(isRest and part[1].cells or {}) do
                    local isLast = cell[1] == (side < 0 and 0 or part[1].width - 1)
                    for row = -1, isLast and 1 or -2 do addUnknown(part[2] + cell[1] + side, part[3] + cell[2] + row) end
                end
            end
            local columns = columnsOf(chain)
            local function hasFloor(x) return columns[x] and columns[x][1] end
            for x, column in pairs(columns) do
                local y = column[1]
                while y and select(2, s.find(x, y)) == chain do y = y - 1 end
                -- What is instead of the floor stands there, but at an end it can be another island beside it.
                if y and (y < column[1] or hasFloor(x - 2) and hasFloor(x + 2)) then addUnknown(x, min(y, column[1] - 1)) end
            end
            for _, thing in ipairs(s.things) do
                for _, link in ipairs(thing.links or {}) do
                    if thing.chain == chain then add(link[1]) elseif link[1] == chain then add(thing.chain) end
                end
                local tall = thing.variant.stands and thing.variant.tall
                local ceiling = tall and #tall.top == 0 and #tall.again == 0 and talls.ceiling(s.chains, thing) -- it's always as tall
                if ceiling and thing.chain == chain then add(ceiling) elseif ceiling == chain then add(thing.chain) end
            end
        end
        return group
    end
    -- Is something unknown that ground went on with, also other ground, still where it goes on?
    local function hasRest(chain, list, side)
        if (side < 0 and chain.first or side > 0 and chain.last) ~= "rest" then return true end
        for _, one in ipairs(list) do
            if side < 0 and one.first == "rest" and one[1] == chain[1] then return true end
            if side > 0 and one.last == "rest" and one[#one] == chain[#chain] then return true end
        end
        return false
    end

    -- Draws the extras of a thing in its place, as far up from its foot or down from its top as they were. Returns false when there's no
    -- room for one, or nothing to hold it. One with `canBeCut` can lose those, and when two of them come to the same place, the one that
    -- stays as far from the foot is there. `was` has the sources of all places before.
    local function drawExtras(thing, map, cells, owners, sources, was)
        local old, own, columns, isWhole = originOf(thing), tilesOf(thing.variant), columnsOf(thing.chain), true
        local list, later, isTaken = {}, {}, {}
        for _, extra in ipairs(old.extras or {}) do
            local rise, isSame = old == thing and 0 or nil, true
            for _, on in ipairs(extra.on) do
                local column = columns[thing.x + on[1]]
                isSame = isSame and column and column[3] == on[2] and column[1] == thing.y + on[3]
            end
            for _, one in ipairs(isSame and { 0, #extra.on == 0 and (thing.variant.first or 0) - (old.variant.first or 0) or nil } or {}) do
                local fits = true
                for _, hold in ipairs(extra.holds) do fits = fits and own[key(hold[1], hold[2] + one)] == hold[3] end
                if fits then rise = rise or one end
            end
            table.insert((rise or 0) == 0 and list or later, { extra, rise })
        end
        for _, one in ipairs(later) do list[#list + 1] = one end
        for _, one in ipairs(list) do
            local extra, rise, hasRoom, isFree = one[1], one[2], true, true
            for _, cell in ipairs(rise and extra or {}) do
                local k = key(thing.x + cell[1], thing.y + cell[2] + rise)
                local owner = owners[k]
                local isGround = owner == thing.chain and #extra.on > 0 and extra.over[cell[1]]
                local isSame = old == thing and (not was or was[k] == "extra" .. (sources[k] or ""))
                -- Ground that it was in front of can have moved with it.
                local shift = owner and owner.shift
                local isAlong = shift and not shift[3] and shift[1] == thing.x - old.x and shift[2] == thing.y + rise - old.y
                hasRoom = hasRoom and (not owner or owner == thing or isGround or isSame or isAlong)
                isFree = isFree and not isTaken[k]
            end
            isWhole = isWhole and hasRoom and (rise and isFree or thing.canBeCut) and true or false
            for _, cell in ipairs(rise and hasRoom and isFree and extra or {}) do
                local x, y = thing.x + cell[1], thing.y + cell[2] + rise
                if x >= 0 and y >= 0 and x < map.width and y < map.height then
                    local k = key(x, y)
                    cells[k], owners[k], sources[k], isTaken[k] = cell[3], thing, "extra" .. (sources[k] or ""), true
                end
            end
        end
        return isWhole
    end

    -- What ground and things look like together: [key] = tile, who has each place, things that there is room for, what earth stands on
    -- and which parts of ground and things each tile is from. The last value tells if a part of a thing had to go that isn't known. Returns
    -- nothing when there's no room for new ground or a new thing, and nil with a column when earth can't stand on what is below it there.
    local function draw(s, chains, things, isOld)
        local map, cells, owners, kept, sources = s.map, {}, {}, {}, {}
        local grown = {} -- where earth is that wasn't there
        local chainOf, movedTo, hasExtra, extras = {}, {}, {}, {} -- movedTo is for parts of ground that has moved as a whole
        for _, chain in ipairs(chains) do
            for _, part in ipairs(chain) do
                chainOf[idOf(part)] = chain
                if chain.shift and not chain.shift[3] then
                    movedTo[idOf { part[1], part[2] - chain.shift[1], part[3] - chain.shift[2] }] = chain
                end
            end
        end
        if isOld then s.isUsual, s.inFront, s.behind, s.beside = {}, {}, {}, {} end
        for _, chain in ipairs(chains) do
            for _, part in ipairs(chain) do
                local source = idOf(part)
                for _, cell in ipairs(part[1].cells) do
                    local x, y = part[2] + cell[1], part[3] + cell[2]
                    if x >= 0 and y >= 0 and x < map.width and y < map.height then
                        local k, tile = key(x, y), chain.isClosed and closed[cell.picture] or cell[3]
                        local owner, isBehind = owners[k], false
                        if owner and owner ~= chain then
                            -- Other ground can only be in front of it or behind it where it was so on the map, or looks as if it was.
                            local other, own, over = sources[k], "=" .. pictureOf(tile), "=" .. pictureOf(cells[k])
                            local front, behind = s.inFront[k] or {}, s.behind[k] or {}
                            local isOver = (front[source] or front[own]) and (behind[other] or behind[over])
                            if isOld then
                                local picture = "=" .. pictureOf(map.get(x, y))
                                isBehind = picture == over and picture ~= own
                                s.inFront[k] = { [isBehind and other or source] = true, [isBehind and over or own] = true }
                                behind[isBehind and source or other], behind[isBehind and own or over] = true, true
                                s.behind[k] = behind
                            elseif (front[other] or front[over]) and (behind[source] or behind[own]) then
                                isBehind = not (front[source] and behind[other]) -- when both look the same
                            elseif not isOver and (owner.isNew or chain.isNew) then
                                return
                            end
                        end
                        if not isBehind then cells[k], owners[k], sources[k] = tile, chain, source end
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
                    if isOld and pictureOf(map.get(x, y)) == pictureOf(cells[k] or wmEMPTY) then s.isUsual[joint] = true end
                    if not s.isUsual[joint] and y >= 0 and y < map.height and (owners[k] or chain) == chain then
                        if tile == HOLE then
                            cells[k], owners[k], sources[k] = nil, nil, nil
                        else
                            sources[k] = cells[k] and sources[k] or idOf(part)
                            cells[k], owners[k] = chain.isClosed and closed[pictureOf(tile)] or tile, chain
                        end
                    end
                end
            end
        end
        -- Which end of other ground is right beside an end that needs it, see `kept`.
        for _, chain in ipairs(isOld and chains or {}) do
            for _, one in ipairs(endsOf(chain)) do
                local side, part = one[1], one[2]
                local id, isKept = idOf(part), part[1].kept
                s.beside[id] = isKept and s.beside[id] or isKept and {} or nil
                for _, cell in ipairs(isKept and part[1].cells or {}) do
                    for _, step in ipairs(SIDES) do
                        local other = owners[key(part[2] + cell[1] + step[1], part[3] + cell[2] + step[2])]
                        if other and other ~= chain then s.beside[id][idOf(side < 0 and other[#other] or other[1])] = true end
                    end
                end
            end
        end
        -- Earth goes down to other ground, whose floor looks a bit different there, or to something unknown.
        local downs, stands = {}, {} -- stands[ground][x] is what its earth in a column reaches: ground, false for something unknown or 0
        local tipAt = {} -- tipAt[ground][x] is the one with a tip there
        for _, chain in ipairs(chains) do
            stands[chain] = {}
            for _, part in ipairs(chain) do
                -- Where this part was before its ground moved.
                local shift = chain.shift
                if shift and shift[3] and (part[2] < shift[3] or part[2] > shift[4]) then shift = nil end
                local was = shift and idOf { part[1], part[2] - shift[1], part[3] - shift[2] } or idOf(part)
                for _, down in ipairs(part[1].downs) do
                    downs[#downs + 1] = {
                        x = part[2] + down.x, y = part[3] + down.y, down = down, chain = chain, id = was * WIDE + down.x,
                        shift = shift, part = idOf(part), was = was,
                    }
                    if down.tip then
                        tipAt[chain] = tipAt[chain] or {}
                        tipAt[chain][part[2] + down.x] = downs[#downs]
                    end
                end
            end
        end
        table.sort(downs, function(a, b)
            if a.y ~= b.y then return a.y < b.y end
            return a.x < b.x
        end)
        if isOld then s.contacts, s.tips, s.hung, s.shown, s.known = {}, {}, {}, {}, {} end
        -- Where the map shows nothing though there should be earth it ends, and it stays so: how many rows of it there are.
        local function shownRows(one)
            local count, shown = 0, nil
            for row = 0, #one.down.tiles - 1 do
                local x, y, wanted = one.x, one.y + row, one.down.tiles[row + 1]
                local owner = owners[key(x, y)]
                if x < 0 or x >= map.width or y >= map.height or owner and owner ~= one.chain then return shown end
                if wanted ~= HOLE and y >= 0 then
                    local tile = map.get(x, y)
                    if tile == wmEMPTY and not s.cleared[key(x, y)] then
                        shown = shown or count
                    elseif not shown or pictureOf(tile) == pictureOf(wanted) then -- only a tile is missing above it
                        count, shown = row + 1, nil
                    end
                end
            end
            return shown
        end
        -- Does the map show the tip of earth, and not earth that goes on to the ground below? Something else than the end of the tip can
        -- only be right above that ground when it goes on, even if the rest looks like a tip.
        local function isTip(down, x, y, far, chain)
            local last, count = pictureOf(map.get(x, y + far - 1)), 0
            if last ~= wmEMPTY and s.find(x, y + far - 1) == chain and last ~= pictureOf(down.tip[far] or HOLE) then return false end
            for row = 0, far - 1 do
                local picture = pictureOf(map.get(x, y + row))
                local tip, tile = row < #down.tip and earthAt(down, row, true) or HOLE, earthAt(down, row)
                if picture == pictureOf(tip == HOLE and wmEMPTY or tip) then count = count + 1 end
                if picture == pictureOf(tile == HOLE and wmEMPTY or tile) then count = count - 1 end
            end
            return count > 0
        end
        for _, one in ipairs(downs) do -- how far each of them goes
            local down, x, far, under, isFar = one.down, one.x, 0, nil, false
            if isOld and not down.tip then s.shown[one.id] = shownRows(one) end
            local limit = s.shown[one.id] or down.again > 0 and huge or #down.tiles
            while x >= 0 and x < map.width and one.y + far < map.height and limit > 0 do
                local k = key(x, one.y + far)
                under = owners[k]
                if not under and one.y + far >= 0 and map.get(x, one.y + far) ~= wmEMPTY and not s.find(x, one.y + far)
                    and (isOld or not s.lost[k] and not s.goesAlong(k)) then
                    -- What is on the side of a rock below its tip is in front of it.
                    local isBeside = down.tip and not down.holds and far >= #down.tip
                    if isBeside then one.isBehind = one.isBehind or {} one.isBehind[far] = true else under = false end
                end
                isFar = under == nil and far >= limit
                if under ~= nil or isFar then break end
                far = far + 1
            end
            if x >= 0 and x < map.width and limit > 0 then
                local bottom = key(x, one.y + far)
                local top = under and pictureOf(cells[bottom])
                local on, foot, last = standOf(down, isFar and huge or far, under, top, map.get(x, one.y + far - 1))
                if down.tip then
                    -- One that hangs above other ground or something unknown stays like that, also where it could go on. So does an
                    -- arch when its ground moves.
                    local k, canHang = key(x, one.y), on ~= nil and on ~= AIR and far >= #down.tip
                    local isHung = isOld and canHang and isTip(down, x, one.y, far, one.chain)
                    if isHung then s.hung[k] = down end
                    if one.shift then
                        isHung = s.hung[key(x - one.shift[1], one.y - one.shift[2])] == down
                    else
                        isHung = isHung or s.tips[k] == down
                    end
                    if canHang and isHung then on, foot = AIR, nil end
                    if isOld and on == AIR then s.tips[k] = down end
                    if isOld then s.known[k] = down end
                    one.isNew, one.canHang, one.isBlocked = s.known[k] ~= down, canHang, on == AIR and under == false
                end
                if on == nil then
                    -- Only what was already like that can stay.
                    local last, was = earthAt(down, far - 1), s.contacts[bottom]
                    if isOld then
                        s.contacts[bottom] = { last, top }
                    elseif not was or was[1] ~= last or was[2] ~= top then
                        return nil, x
                    end
                    on = under
                end
                one.on, one.far, one.foot, one.last, one.under, one.bottom = on, far, foot, last, under, bottom
            end
        end
        -- The side of a rock hangs where the rest of it has to, because there's something unknown below.
        for _, one in ipairs(isOld and {} or downs) do
            for side = -1, one.isNew and one.canHang and not one.down.holds and 1 or -2, 2 do
                local other = tipAt[one.chain][one.x + side]
                if other and other.isBlocked and other.down.holds and other.y == one.y then one.on, one.foot = AIR, nil end
            end
        end
        -- What else there is around earth with a tip goes with the parts of ground that it touches.
        local isPlain = {} -- parts of ground on the map that lose something of it
        s.plain = {} -- places that don't show it any more, see commit
        s.unsure = {} -- floors under earth of other ground where nobody knows what they look like there
        -- Often it gets wider where it stands on something. That only fits in the same distance, or when earth goes on below it.
        local function hasBottom(cell, chain, x, y, isMoved)
            if cell[2] + 1 < map.height then
                return not isMoved and not cell.on or owners[key(x, y + 1)] and y == cell[2]
            end
            local one = tipAt[chain] and tipAt[chain][x]
            for row = y + 1, map.height - 1 do
                local number = row - (one and one.y or 0)
                if not one or not one.far or one.on == AIR or number < 0 or number >= one.far or earthAt(one.down, number) == HOLE then
                    return false
                end
            end
            return true
        end
        for _, extra in ipairs(s.extras) do
            local owner, moved, isBetween = true, true, false
            for id in pairs(extra.parts) do
                isBetween = isBetween or moved and moved ~= true and movedTo[id] and movedTo[id] ~= moved
                owner, moved = owner and chainOf[id], moved and movedTo[id]
            end
            local shift = not owner and moved and moved.shift or { 0, 0 }
            owner = owner or moved
            local isWhole = owner and true
            for _, cell in ipairs(owner and extra or {}) do
                local x, y = cell[1] + shift[1], cell[2] + shift[2]
                -- What comes in front of it can't leave a part of it behind.
                local isCovered = owners[key(x, y)] ~= nil
                if isOld then
                    local below, isUnknown = owners[key(x, y + 1)], map.get(x, y + 1) ~= wmEMPTY and not s.find(x, y + 1)
                    cell.isCovered, cell.on, cell.isBottom = isCovered, below, isUnknown or below ~= nil and below ~= owner
                elseif isCovered and not cell.isCovered or cell.isBottom and not hasBottom(cell, owner, x, y, owner == moved) then
                    isWhole = false
                end
            end
            -- Two halves of ground wouldn't fit together without it.
            if isBetween and not isWhole then return end
            if isWhole then extras[#extras + 1] = { extra, owner, shift } end
            for id in pairs(extra.parts) do if isWhole then hasExtra[id] = true end end
            for id in pairs(not isWhole and extra.near or {}) do isPlain[id] = true end
            for _, cell in ipairs(isWhole and {} or extra) do s.plain[key(cell[1] + shift[1], cell[2] + shift[2])] = true end
        end
        for _, one in ipairs(downs) do
            local down, x, on, source = one.down, one.x, one.on, one.part + (hasExtra[one.part] and 0.5 or 0)
            if one.far then
                one.rows = on == AIR and 0 or one.far
                local isOver = one.under and one.under ~= one.chain and on ~= AIR
                local isFoot = isOver and one.foot
                for row = 0, (on == AIR and min(one.far, #down.tip) or one.far) - 1 do
                    local tile, k = isFoot and row == one.far - 1 and one.last or earthAt(down, row, on == AIR), key(x, one.y + row)
                    if tile ~= HOLE and one.y + row >= 0 and not (one.isBehind and one.isBehind[row]) then
                        cells[k], owners[k], sources[k], s.plain[k] = tile, one.chain, source, s.plain[k] or isPlain[one.was]
                        grown[k] = not fill[pictureOf(map.get(x, one.y + row))]
                    end
                end
                if isFoot then cells[one.bottom] = one.foot elseif isOver then s.unsure[one.bottom] = true end
                if down.holds then stands[one.chain][x] = on end
            end
        end
        for _, extra in ipairs(isOld and s.extras or {}) do
            extra.near = {}
            for _, cell in ipairs(extra) do
                for _, side in ipairs(AROUND) do
                    local k = key(cell[1] + side[1], cell[2] + side[2])
                    if sources[k] and owners[k] then extra.near[floor(sources[k])] = true end
                end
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
                local x, y = cell[1] + one[3][1], cell[2] + one[3][2]
                local k = key(x, y)
                if not owners[k] and x >= 0 and y >= 0 and x < map.width and y < map.height then
                    cells[k], owners[k] = cell[3], one[2]
                end
            end
        end
        local function hasRoom(thing)
            local variant, columns, ceiling = thing.variant, columnsOf(thing.chain), nil
            if variant.join then
                ceiling = talls.ceiling(chains, thing)
                if not ceiling then return false end
            end
            for _, cell in ipairs(variant.cells) do
                local x, y = thing.x + cell[1], thing.y + cell[2]
                local owner, under = owners[key(x, y)], columns[x]
                local isBase = owner == thing.chain and under and under[1] and (y >= under[1] or cell[1] >= 0 and cell[1] < #variant.on)
                    or owner == ceiling
                -- What was like that on the map stays, for example leaves of two trees or a tree that touches ground above it.
                local isSame = s.sources and s.sources[key(x, y)] == sourceOf(thing, cell) .. (sources[key(x, y)] or "")
                -- The same goes for what has moved together with it, unless that wasn't on the map.
                local was = owner and thing.was
                if was and not isSame and map.get(x - thing.x + was.x, y - thing.y + was.y) ~= wmOUTOFBOUND then
                    local range = (owner == thing.chain or owner.group and owner.group == thing.chain.group) and owner.shift
                    isSame = owner.was or range and (not range[3] or x >= range[3] and x <= range[4])
                end
                if owner and not cell.isSoft and not isBase and not isSame
                    and (thing.isMoved or owner.isNew or owner.isMoved or grown[key(x, y)]) then
                    return false
                end
            end
            return true
        end
        local isCut, isSide = false, {} -- isSide is for places where only the side of a tall thing is
        for _, thing in ipairs(things) do
            local place = (isOld or hasRoom(thing)) and thing
            -- What can end anywhere gets shorter.
            for _, other in ipairs(not place and not thing.isNew and thing.variant.tall and talls.others(chains, thing) or {}) do
                place, other.came = place or hasRoom(other) and other, thing
            end
            kept[#kept + 1] = place or nil
            for _, cell in ipairs(place and place.variant.cells or {}) do
                local x, y, tile = place.x + cell[1], place.y + cell[2], cell[3]
                if x >= 0 and y >= 0 and x < map.width and y < map.height then
                    local k, isThere = key(x, y), true
                    if cell.isSoft and owners[k] then
                        local both = place.variant.tall.merge[pictureOf(cells[k])]
                        tile = both and not owners[k].variant and both[cell.picture]
                        -- Where the sides of two of them meet, the one that is in front on the map stays there.
                        tile = tile or isSide[k] and pictureOf(map.get(x, y)) == cell.picture and cell[3]
                        isThere = tile ~= nil and tile ~= false
                    end
                    if isThere then
                        cells[k], owners[k], isSide[k] = tile, place, cell.isSoft
                        sources[k] = sourceOf(place, cell) .. (sources[k] or "")
                    end
                end
            end
            if not place and thing.isNew then return end
            isCut = place and not drawExtras(place, map, cells, owners, sources, not isOld and s.sources) or isCut
        end
        return cells, owners, kept, stands, sources, isCut
    end

    -- Finds earth that partly stands on something and partly goes on beside it, where it didn't before. Returns its columns.
    local function findHanging(chains, stands, was)
        for _, chain in ipairs(chains) do
            local now, before = stands[chain] or {}, {} -- one that was only found while it was drawn stays as it is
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

    -- Things stay on their ground when it changes: in the same place if they can, or as near as possible where nothing else stands. The
    -- second value tells if one of them can't.
    local function settle(s, chains, things)
        local map, places, isThere, isLost, taken = s.map, {}, {}, false, nil
        for _, chain in ipairs(chains) do isThere[chain] = true end
        local function take(place)
            for _, cell in ipairs(place.variant.cells) do
                if not cell.isSoft then taken[key(place.x + cell[1], place.y + cell[2])] = true end
            end
        end
        local function isFree(place)
            if not taken then
                taken = {}
                for i = 1, #things do if places[i] then take(places[i]) end end
            end
            for _, cell in ipairs(place.variant.cells) do
                if not cell.isSoft and taken[key(place.x + cell[1], place.y + cell[2])] then return false end
            end
            return true
        end
        -- Is ground still the same under a thing? For one that isn't in tiles.things that's everywhere where it has tiles in the ground,
        -- but it doesn't matter which piece looks like that. It can stand partly on the other half of the ground too.
        local function isStill(thing, old, columns)
            local variant = thing.variant
            local isStrange = variant.isStrange
            local function isSame(x)
                local was, now = old[x], columns[x]
                return not was and not now or was and now and (not thing.isBelow and was[3] == now[3] or isStrange and was[6] == now[6])
            end
            local from, to = old[thing.x], columns[thing.x]
            for i = 0, #variant.on - 1 do
                local was, now = old[thing.x + i], columns[thing.x + i]
                if not isSame(thing.x + i) then return false end
                -- A step between two ends of ground that were side by side can come or go.
                if now and now[1] and was[1] and to[1] and from[1] and now[1] - to[1] ~= was[1] - from[1] then return false end
            end
            for _, cell in ipairs(isStrange and variant.cells or {}) do
                local x, y = thing.x + cell[1], thing.y + cell[2]
                local was, now = old[x] and old[x][1], columns[x] and columns[x][1]
                if (was and y >= was or now and y >= now) and not (was == now and isSame(x)) then return false end
            end
            return true
        end
        -- The place of a thing `far` columns from where it was, or nothing. Without `far` everything under it has to be the same.
        local function findPlace(thing, far)
            local x, old = thing.x + (far or 0), columnsOf(thing.chain)
            for _, chain in ipairs(chains) do
                local columns = chain.from and chain.from[thing.chain] and columnsOf(chain) or {}
                if columns[x] and columns[x][1] and abs(columns[x][1] - thing.y) <= 2 * near then
                    local isSame = not far and isStill(thing, old, columns)
                    local name = thing.variant.isStrange and thing.variant or thing.variant.name
                    local variant = isSame and thing.variant or far and findVariant(map, name, columns, x)
                    if variant then
                        return {
                            variant = variant, x = x, y = columns[x][1], chain = chain, isNew = thing.isNew, came = thing,
                            isMoved = thing.isMoved or not isSame or columns[x][1] ~= thing.y, canBeCut = thing.canBeCut,
                            links = isSame and thing.links or nil,
                        }
                    end
                end
            end
        end
        -- Does it still touch the same other ground?
        local function isLinked(thing)
            for _, link in ipairs(thing.links or {}) do
                local old, isSame = columnsOf(link[1]), isThere[link[1]]
                for _, chain in ipairs(isSame and {} or chains) do
                    local columns, isAll = chain.from and chain.from[link[1]] and columnsOf(chain), true
                    for x in pairs(columns and link[2] or {}) do
                        isAll = isAll and columns[x] and columns[x][1] == old[x][1] and columns[x][6] == old[x][6]
                    end
                    isSame = isSame or columns and isAll
                end
                if not isSame then return false end
            end
            return true
        end
        for i, thing in ipairs(things) do
            local isSame, tall = isThere[thing.chain] and isLinked(thing), thing.variant.tall
            places[i] = isSame and thing or tall and talls.settle(map, chains, thing, #tall.top > 0 and period or 0, 2 * near)
                or not tall and isLinked(thing) and findPlace(thing)
        end
        for i, thing in ipairs(things) do
            if not places[i] and thing.variant.tall and #thing.variant.tall.top == 0 then
                -- It fits in few places, so it can go further than others.
                places[i] = talls.settle(map, chains, thing, 2 * period, 2 * near, isFree)
                if places[i] then take(places[i]) end
            end
            for step = 0, (places[i] or thing.variant.tall or thing.links or thing.isBelow) and -1 or 2 * period do
                local place = not places[i] and findPlace(thing, (step % 2 == 0 and 1 or -1) * floor((step + 1) / 2))
                if place and isFree(place) then
                    places[i] = place
                    take(place)
                end
            end
        end
        local result = { known = #s.things }
        for i = 1, #things do result[#result + 1], isLost = places[i] or nil, isLost or not places[i] end
        return result, isLost
    end

    -- Ground on the map that isn't in a list any more, as { [ground] = true }.
    local function goneFrom(s, chains)
        local gone = {}
        for _, chain in ipairs(s.chains) do gone[chain] = true end
        for _, chain in ipairs(chains) do gone[chain] = nil end
        return gone
    end

    -- Finds what is right beside ends of ground that goes.
    local function lookBeside(s, chains)
        local gone = goneFrom(s, chains)
        for i = 1, #s.chains do
            for _, one in ipairs(gone[s.chains[i]] and endsOf(s.chains[i]) or {}) do
                local part = one[2]
                for _, cell in ipairs(part[1].cells) do
                    for _, step in ipairs(SIDES) do s.find(part[2] + cell[1] + step[1], part[3] + cell[2] + step[2]) end
                end
            end
        end
    end

    local search

    -- Gives usual ends to ground that has one with `kept` in a new place, or on the map without the ground beside it. `mended` of ground
    -- is what it has become then. Returns false when there's no room for that in a new place.
    local function mend(s, chains)
        local isThere, wasThere, taken, gone = {}, {}, {}, goneFrom(s, chains)
        local function take(chain)
            for _, part in ipairs(chain) do
                for _, cell in ipairs(part[1].cells) do taken[key(part[2] + cell[1], part[3] + cell[2])] = chain end
            end
        end
        local function rowOfEnd(chain, side)
            local columns = columnsOf(chain)
            local last = side < 0 and chain.x1 or chain.x2
            local x = last
            while columns[x] and not columns[x][1] do x = x - side end
            return columns[x] and columns[x][1], last
        end
        for _, chain in ipairs(s.chains) do for _, part in ipairs(chain) do wasThere[idOf(part)] = true end end
        local isMoving = false
        for _, chain in ipairs(chains) do
            for _, part in ipairs(chain) do isThere[idOf(part)] = true end
            if chain.isNew then take(chain) end
            isMoving = isMoving or chain.shift ~= nil
        end
        for n = 1, 2 * #chains do -- at first those in new places
            local i = (n - 1) % #chains + 1
            local chain = chains[i]
            for _, one in ipairs((n <= #chains) == (chain.isNew or false) and endsOf(chain) or {}) do
                local side, part = one[1], one[2]
                local id = idOf(part)
                local isFine = not part[1].kept or wasThere[id] and not next(s.beside[id])
                for other in pairs(wasThere[id] and s.beside[id] or {}) do isFine = isFine or isThere[other] end
                if not isFine then
                    local row, last = rowOfEnd(chain, side)
                    local x = last + side * (period + 1)
                    local want = {
                        x1 = x, x2 = x, chains = { chain }, gone = gone, taken = taken, isUsual = true, isLevel = true, row = row,
                        left = side > 0 and chain or nil, right = side < 0 and chain or nil,
                    }
                    -- The other end stays where it is.
                    local other = endsOf(chain)[side < 0 and 2 or 1][2]
                    local function find()
                        local new = search(s, want)
                        return new and idOf(endsOf(new)[side < 0 and 2 or 1][2]) == idOf(other) and new or nil
                    end
                    local new = find()
                    if not new and isMoving then
                        -- What is moved only isn't far enough away yet.
                        want.taken = nil
                        if find() then return false end
                        want.taken = taken
                    end
                    if not new then
                        want.isLevel = nil
                        new = find()
                    end
                    if new then
                        for old in pairs(chain.from or {}) do new.from[old] = true end
                        new.shift, new.group = chain.shift, chain.group
                        take(new)
                        chain.mended, chains[i], chain = new, new, new
                    elseif not wasThere[id] then
                        return false
                    end
                end
            end
        end
        return true
    end

    -- Where nothing is left of ground, also those of its tiles go that aren't a part of its pieces, and what isn't known when it's small
    -- and touches nothing else. Finds these places: s.lost = { [key] = true }.
    local function findLost(s, chains)
        s.lost = {}
        local goes, seen = {}, {}
        for i = 1, #s.chains do
            local chain, isGone, columns = s.chains[i], true, {}
            for _, one in ipairs(chains) do
                isGone = isGone and one ~= chain
                for x in pairs(one.from and one.from[chain] and columnsOf(one) or {}) do columns[x] = true end
            end
            if isGone then s.visitOwn(chain, function(k) if not columns[split(k)] and not s.seams[k] then goes[k] = true end end) end
        end
        for k in pairs(goes) do s.lost[k] = true end
        for start in pairs(goes) do
            local list, isIn, stays = { start }, {}, false
            for i, k in ipairs(list) do -- which gets longer
                local x, y = split(k)
                for _, side in ipairs(stays and {} or AROUND) do
                    local nextX, nextY = x + side[1], y + side[2]
                    local place, tile = key(nextX, nextY), s.map.get(nextX, nextY)
                    if not isIn[place] and not goes[place] and tile ~= wmEMPTY and tile ~= wmOUTOFBOUND then
                        local isKnown = s.find(nextX, nextY)
                        if not isKnown and seen[place] == nil then
                            isIn[place], list[#list + 1] = true, place
                        end
                        -- The first one is a part of the ground, and can touch anything.
                        stays = stays or i > 1 and isKnown or #list > STRANGE.few or seen[place]
                    end
                end
            end
            for k in pairs(isIn) do
                seen[k] = stays and true or false
                if not stays then s.lost[k] = true end
            end
        end
    end

    -- Finds what else is a part of things that go or change, or whose ground does.
    local function lookBesideThings(s, chains, things)
        local isThere = {}
        for _, chain in ipairs(chains) do isThere[chain] = true end
        for _, thing in ipairs(things) do isThere[thing] = true end
        for i = 1, #s.things do
            local thing = s.things[i]
            if not isThere[thing.chain] or i <= (things.known or 0) and not isThere[thing] then s.lookBeside(thing) end
        end
    end

    -- Does it look as if something was cut off between a picture and the one on a side of it? Two usual ones are fine, where wmEMPTY is
    -- for a place that is usually empty.
    local function isCut(tile, now, usual, usualNow, i)
        local back = i + (i % 2 == 1 and 1 or -1)
        local function isLike(one, as, side)
            as = as and pictureOf(as)
            return one == as or as and fits[one] and isAlike[one][side][as]
        end
        if tile == wmEMPTY and now == wmEMPTY then return false end
        if isLike(tile, usual, i) and isLike(now, usualNow, back) then return false end
        return not (fits[tile] and fits[tile][i][now] or fits[now] and fits[now][back][tile] or isOpen(tile, now, i))
    end

    -- Draws everything that is known as it is on the map: s.drawn has its tiles, also where something unknown is in front of them.
    local function drawKnown(s)
        s.drawnCount, s.drawnThings, s.drawnExtras = #s.chains, #s.things, s.extraCount
        local cells, owners, _, stands, sources = draw(s, s.chains, s.things, true)
        s.drawn, s.owners, s.stands, s.sources = cells, owners, stands, sources
        return cells
    end

    -- How often that is so around the places that have been changed on a map.
    local function countCuts(map)
        local s, places, count = open(map.plane, map), {}, 0
        for k in pairs(map.touched) do places[#places + 1] = k end
        table.sort(places)
        for _, k in ipairs(places) do
            local x, y = split(k)
            s.look(x - 1, y - 1, x + 1, y + 1)
        end
        local usual = drawKnown(s)
        for _, k in ipairs(places) do
            local x, y = split(k)
            for i, side in ipairs(SIDES) do
                local nextX, nextY = x + side[1], y + side[2]
                local next, tile, now = key(nextX, nextY), pictureOf(map.get(x, y)), pictureOf(map.get(nextX, nextY))
                local isSame = now == pictureOf(map.original(nextX, nextY)) and tile == pictureOf(map.original(x, y))
                if not isSame and now ~= wmOUTOFBOUND and not (map.touched[next] and next < k) then
                    count = count + (isCut(tile, now, usual[k], usual[next], i) and 1 or 0)
                end
            end
        end
        return count
    end
    -- What is behind a thing, or something without ground: tiles by key, and the ground or things that they belong to.
    local function behind(s, object)
        local things = {}
        for _, thing in ipairs(s.things) do if thing ~= object then things[#things + 1] = thing end end
        local cells, owners = draw(s, s.chains, things, true)
        return cells, owners
    end

    -- Changes the map to what ground and things are now. Returns false and changes nothing when something is in the way, with columns of
    -- earth that wouldn't have anything to stand on. Other things go when there's no room for them, unless it's `careful`.
    local function commit(s, chains, things, careful, mayGo)
        local map = s.map
        -- Adds what was found since these lists were made, it stays as it is.
        local function add(list, all)
            for i = list == all and huge or (list.known or #all) + 1, #all do list[#list + 1] = all[i] end
            list.known = list ~= all and #all or nil
        end
        local function isMore() return s.drawnCount ~= #s.chains or s.drawnThings ~= #s.things or s.drawnExtras ~= s.extraCount end
        local function addFound()
            s.lookAtUnusual()
            while isMore() do -- drawing can find more
                lookBesideThings(s, chains, things)
                drawKnown(s)
                s.lookAtUnusual()
            end
            add(chains, s.chains)
            add(things, s.things)
        end
        -- Where something goes, a part of a tall thing can come out from behind it.
        local function findBehind(cells)
            for k in pairs(talls.width > 0 and s.drawn or {}) do
                local x, y = split(k)
                for column = x - talls.width, cells[k] and -huge or x + talls.width do
                    if talls.has(pictureOf(map.get(column, y))) then s.find(column, y) end
                end
            end
        end
        -- Is it a tile between two halves of ground that aren't what they were?
        local function isLoose(k)
            local halves = s.seams[k]
            return halves and not hasRest(halves[1], chains, halves[3]) and not hasRest(halves[2], chains, -halves[3])
        end
        -- Is it one of a few tiles that were a part of ground which has changed in this column? Then all of them go. When all of the
        -- ground moves, they move with it.
        function s.goesAlong(k)
            local x, y = split(k)
            local ground, part = s.partAt(x, y)
            local was, isChanged = ground and columnsOf(ground)[x], false
            for _, chain in ipairs(ground and chains or {}) do
                local isFrom = chain.from and chain.from[ground]
                if chain == ground or isFrom and chain.shift and not chain.shift[3] then return chain ~= ground end
                local now = isFrom and columnsOf(chain)[x]
                isChanged = isChanged or now and not (was and was[1] == now[1] and was[6] == now[6])
            end
            for _, cell in ipairs(isChanged and part.variant.cells or {}) do
                s.lost[key(part.x + cell[1], part.y + cell[2])] = true
            end
            return isChanged
        end
        s.lookAround(chains)
        if hasKept then lookBeside(s, chains) end
        addFound()
        if not mend(s, chains) then return false end
        for _, chain in ipairs(chains) do for old in pairs(chain.from or {}) do s.lookOn(old) end end
        addFound()
        findLost(s, chains)
        addFound()
        local cells, kept, owners, sources
        local isLost
        things, isLost = settle(s, chains, things)
        if careful and isLost then return false end
        for _ = 1, 50 do
            local stands, isCut
            cells, owners, kept, stands, sources, isCut = draw(s, chains, things)
            if not cells then return false, owners, owners end
            if careful and isCut then return false end
            local first, last = findHanging(chains, stands, s.stands)
            if first then return false, first, last end
            local inWay
            for k, tile in pairs(cells) do
                local isNew = s.drawn[k] ~= tile and not s.drawn[k]
                local isRope = isNew and map.isInWay(split(k))
                if isRope or isNew and map.get(split(k)) ~= wmEMPTY and not isLoose(k) and not s.goesAlong(k) then
                    inWay = owners[k]
                    if not inWay.variant or inWay.isNew then return false end
                end
            end
            if careful and (inWay or #kept < #things) then return false end
            if not inWay then findBehind(cells) end
            things = { known = things.known }
            for _, thing in ipairs(kept) do if thing ~= inWay then things[#things + 1] = thing end end
            if isMore() then addFound() elseif not inWay then break end
        end
        local isThere = {}
        for _, thing in ipairs(mayGo and things or {}) do
            while thing do isThere[thing], thing = true, thing.came end
        end
        local isFine = true
        for _, thing in ipairs(mayGo and s.things or {}) do if not isThere[thing] and not mayGo(thing) then isFine = false end end
        if not isFine then return false end
        local old = s.drawn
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
        -- What stands below the map stays there, and is whole again where the ground was in front of it.
        local free = {}
        local function showFree(x, y)
            local one = s.looseAt(x, y)
            if not one or not one.variant.tall or free[one] then return end
            free[one] = true
            for _, cell in ipairs(one.variant.cells) do
                local i, j = one.x + cell[1], one.y + cell[2]
                local k = key(i, j)
                if old[k] and not cells[k] and map.get(i, j) ~= wmOUTOFBOUND then changes[k] = cell[3] end
            end
        end
        for k in pairs(old) do
            if not cells[k] then
                local x, y = split(k)
                showFree(x, y)
                for _, side in ipairs(AROUND) do showFree(x + side[1], y + side[2]) end
            end
        end
        for k in pairs(old) do
            if not cells[k] and not changes[k] then
                local x, y = split(k)
                local thing, ground = s.find(x, y)
                if thing or ground or map.get(x, y) ~= wmEMPTY and isOwn(x, y) then changes[k] = wmEMPTY end
                -- Earth can have changed the floor below it.
                local floor = key(x, y + 1)
                if hasEarth and cells[floor] and owners[floor] and not owners[floor].variant then changes[floor] = cells[floor] end
            end
        end
        for k in pairs(s.lost) do if not cells[k] and map.get(split(k)) ~= wmEMPTY then changes[k] = wmEMPTY end end
        for k in pairs(s.seams) do if not cells[k] and isLoose(k) then changes[k] = wmEMPTY end end
        for k in pairs(s.cleared) do changes[k] = changes[k] or cells[k] or wmEMPTY end
        -- Tiles that are a bit different in the map stay like that as long as they are part of the same thing, also when it's moved.
        local cameFrom = {} -- [key] = where such a tile was before
        local function groundAt(all, k) return all[k] and (all[k].chain or all[k]) end
        for k, tile in pairs(cells) do
            local ground, x, y = groundAt(owners, k), split(k)
            local shift = owners[k].shift or ground.shift or { 0, 0 }
            if shift[3] and (x < shift[3] or x > shift[4]) then shift = { 0, 0 } end -- only this part of the ground has moved
            local from = x >= shift[1] and x - shift[1] < map.width and key(x - shift[1], y - shift[2])
            -- Ground can look the same after it has moved, with other tiles that are a bit different.
            local isOther = from and from ~= k and old[k] and map.get(x, y) ~= map.get(x - shift[1], y - shift[2])
            if old[k] ~= tile or sources[k] ~= s.sources[k] or isOther then
                local isSame = from and from ~= k and old[from] == tile and not s.plain[k]
                local was = isSame and s.isInside(from, ground) and groundAt(s.owners, from)
                -- Something else can have been in front of it there, or the tile shows something unknown beside it too. What was missing
                -- there still is, but not in another row of a tall thing.
                local shown, here = was and s.find(x - shift[1], y - shift[2]), was and map.get(x - shift[1], y - shift[2])
                shown = shown and shown.variant and shown.chain or shown
                local isOwn = shown == was or shown and ground.group and ground.group.new[shown]
                if was and here ~= wmEMPTY and not isOwn then was = nil end
                if was and here == wmEMPTY and owners[k].variant ~= s.owners[from].variant then was = nil end
                was = was and ground.from[was]
                changes[k], cameFrom[k] = was and here or tile, was and from or nil
            end
        end
        -- A few tiles that aren't known go along with ground that moves.
        local along = {}
        for _, chain in ipairs(chains) do
            for ground in pairs(chain.shift and chain.from or {}) do s.findParts(ground, chain) end
        end
        for _, chain in ipairs(chains) do
            for ground in pairs(chain.shift and chain.from or {}) do
                local hasRoom = s.moveParts(ground, chain, cells, owners, along)
                if careful and not hasRoom then return false end
            end
        end
        for _, one in ipairs(along) do
            local k = key(one[1], one[2])
            if not cells[k] then changes[k] = wmEMPTY end
        end
        local isAlong = {}
        for _, one in ipairs(along) do
            local k = key(one[3], one[4])
            if map.get(one[3], one[4]) ~= wmOUTOFBOUND then changes[k], cameFrom[k], isAlong[k] = one[5], key(one[1], one[2]), true end
        end
        -- A few tiles that aren't known go when what stays isn't more than half of what they touch, for example the end of a root.
        local lost, isKept = {}, {} -- isKept[key] is nil as long as nobody looked there
        local function isThere(x, y)
            local tile = map.get(x, y)
            return tile ~= wmEMPTY and tile ~= wmOUTOFBOUND and not changes[key(x, y)]
        end
        local function isKnown(x, y)
            local k, loose = key(x, y), s.looseAt(x, y)
            return cells[k] or s.find(x, y) and not s.odd[k] or loose and loose.variant.tall and not loose.isMore[k]
        end
        local function lookAt(startX, startY)
            local list, isIn, stays, goes, isNear = { { startX, startY } }, { [key(startX, startY)] = true }, 0, 0, false
            for _, place in ipairs(list) do -- which gets longer
                for _, side in ipairs(#list <= STRANGE.few and AROUND or {}) do
                    local x, y = place[1] + side[1], place[2] + side[2]
                    local k, tile = key(x, y), map.get(x, y)
                    local isEmpty = (tile == wmEMPTY or tile == wmOUTOFBOUND) and not s.cleared[k]
                    if not isEmpty and not isIn[k] and not changes[k] and not isKnown(x, y) then
                        isIn[k], list[#list + 1] = true, { x, y }
                    elseif not isEmpty and not isIn[k] then
                        local isGone = changes[k] and pictureOf(changes[k]) ~= pictureOf(tile)
                        if side[1] ~= 0 and side[2] ~= 0 then
                            isNear = isNear or not isGone
                        elseif isGone then
                            goes = goes + 1
                        else
                            stays = stays + 1
                        end
                    end
                end
            end
            local isLost = #list <= STRANGE.few and (goes > 0 and goes >= stays or goes + stays == 0 and not isNear)
            for k in pairs(isIn) do
                isKept[k] = isKept[k] or not isLost
                if isLost then lost[#lost + 1] = k end
            end
        end
        for k in pairs(changes) do
            local x, y = split(k)
            for _, side in ipairs(AROUND) do
                local nextX, nextY = x + side[1], y + side[2]
                if isKept[key(nextX, nextY)] == nil and isThere(nextX, nextY) and not isKnown(nextX, nextY) then lookAt(nextX, nextY) end
            end
        end
        for _, k in ipairs(lost) do changes[k] = wmEMPTY end
        local function pictureAt(x, y) return pictureOf(changes[key(x, y)] or map.get(x, y)) end
        -- Was there a picture on a side of where the tile in a place was before?
        local function wasBeside(x, y, side, sign, picture)
            local k = key(x, y)
            local from = cameFrom[k] or not changes[k] and k
            local oldX, oldY = split(from or 0)
            oldX, oldY = oldX + sign * side[1], oldY + sign * side[2]
            return from and not s.cleared[key(oldX, oldY)] and pictureOf(map.get(oldX, oldY)) == picture
        end
        local function isSame(x, y, i, tile, now)
            local side = SIDES[i]
            return now == wmOUTOFBOUND or wasBeside(x, y, side, 1, now) or wasBeside(x + side[1], y + side[2], side, -1, tile)
        end
        -- Tiles that are a bit different only stay beside what they have beside them somewhere in the maps. Otherwise it's the usual ones
        -- again, so that nothing is cut off there.
        local function fitsThere(x, y, tile, usual)
            for i, side in ipairs(SIDES) do
                local now = pictureAt(x + side[1], y + side[2])
                local isFine = usual and isSame(x, y, i, tile, now) or now == wmOUTOFBOUND
                    or fits[tile] and (fits[tile][i][now] or usual and isAlike[tile][i][usual])
                if not isFine and not isOpen(tile, now, i) then return false end
            end
            return true
        end
        -- Other earth around the one of its pieces comes and goes, see s.extras.
        local function isExtra(k) return cells[k] and not sources[k] and not owners[k].variant end
        local function usualAt(x, y)
            local k = key(x, y)
            return isExtra(k) and wmEMPTY or not s.unsure[k] and cells[k] or nil
        end
        -- Is something cut off between a place and the one on a side of it?
        local function isCutThere(x, y, i)
            local nextX, nextY = x + SIDES[i][1], y + SIDES[i][2]
            local tile, now = pictureAt(x, y), pictureAt(nextX, nextY)
            return not isSame(x, y, i, tile, now) and isCut(tile, now, usualAt(x, y), usualAt(nextX, nextY), i)
        end
        local places = {}
        for k in pairs(changes) do places[#places + 1] = k end
        table.sort(places)
        -- Earth that goes down farther than before goes on there as it did above, when it isn't as usual: a new tile is the same as in
        -- another row with the same usual tile, below the same tile or beside one that was taken from there.
        local function copyFrom(x, y, row, ground)
            local k, from = key(x, y), key(x, row)
            if cameFrom[k] or not changes[k] or owners[k] ~= ground or owners[from] ~= ground or ground.variant then return false end
            if not cells[k] or not cells[from] or pictureOf(cells[k]) ~= pictureOf(cells[from]) then return false end
            changes[k], cameFrom[k] = changes[from] or map.get(x, row), cameFrom[from] or not changes[from] and from or nil
            return true
        end
        local copied = {}
        for i, k in ipairs(places) do
            local x, y = split(k)
            local above, ground, over = pictureAt(x, y - 1), owners[k], key(x, y - 1)
            local isOdd = ground and ground == owners[over] and cells[over] and above ~= wmEMPTY and above ~= pictureOf(cells[over])
            for row = isOdd and y - 1 or 0, 1, -1 do
                if owners[key(x, row)] ~= ground then break end
                if pictureAt(x, row - 1) == above and copyFrom(x, y, row, ground) then
                    copied[#copied + 1], copied[k] = { x, row, ground }, true
                    break
                end
            end
            if #copied > 0 and (not places[i + 1] or select(2, split(places[i + 1])) ~= y) then
                for _, one in ipairs(copied) do -- which gets longer
                    for nextX = one[1] - 1, one[1] + 1, 2 do
                        local next = key(nextX, y)
                        if not copied[next] and copyFrom(nextX, y, one[2], one[3]) then
                            copied[#copied + 1], copied[next] = { nextX, one[2], one[3] }, true
                        end
                    end
                end
                copied = {}
            end
        end
        local reset, was, isCompared = {}, {}, {}
        local function change(k, tile)
            if not was[k] then reset[#reset + 1], was[k] = k, { changes[k] or false, cameFrom[k] or false } end
            changes[k], cameFrom[k], places[#places + 1] = tile, nil, k
        end
        for _, place in ipairs(places) do -- which gets longer
            local x, y = split(place)
            for i = 0, #SIDES do
                local nextX, nextY = x + (i > 0 and SIDES[i][1] or 0), y + (i > 0 and SIDES[i][2] or 0)
                local k = key(nextX, nextY)
                local tile, new = pictureAt(nextX, nextY), usualAt(nextX, nextY)
                local usual = new and pictureOf(new)
                if usual and tile ~= usual and not isAlong[k] and not fitsThere(nextX, nextY, tile, usual) then
                    change(k, new)
                end
            end
        end
        -- When that looks worse than before, because there's something beside it that isn't known, or isn't worth it, it stays as it was.
        local function cutsOf(list)
            local count = 0
            for _, k in ipairs(list) do
                local x, y = split(k)
                for i, side in ipairs(SIDES) do
                    local next = key(x + side[1], y + side[2])
                    if not (was[next] and next < k) and isCutThere(x, y, i) then count = count + 1 end
                end
            end
            return count
        end
        for _, first in ipairs(reset) do
            local list = not isCompared[first] and { first } or {}
            isCompared[first] = true
            for _, k in ipairs(list) do -- which gets longer
                local x, y = split(k)
                for _, side in ipairs(SIDES) do
                    local next = key(x + side[1], y + side[2])
                    if was[next] and not isCompared[next] then isCompared[next], list[#list + 1] = true, next end
                end
            end
            local still = 0
            local function swap()
                still = 0
                for _, k in ipairs(list) do
                    local old = was[k]
                    was[k] = { changes[k] or false, cameFrom[k] or false }
                    changes[k], cameFrom[k], still = old[1] or nil, old[2] or nil, still + (old[1] and 0 or 1)
                end
            end
            local count = cutsOf(list)
            swap()
            if cutsOf(list) - count > still / SPREAD then swap() end
        end
        -- Places beside changed ones where something is cut off now.
        s.cuts = {}
        for _, k in ipairs(places) do
            local x, y = split(k)
            for i, side in ipairs(SIDES) do
                local nextX, nextY = x + side[1], y + side[2]
                if not changes[key(nextX, nextY)] and isCutThere(x, y, i) then s.cuts[#s.cuts + 1] = { nextX, nextY } end
            end
        end
        if mendFloors then mendFloors(chains, map, changes, owners, s.chains) end
        for k, tile in pairs(changes) do
            local x, y = split(k)
            map.set(x, y, tile)
        end
        -- What these few unknown tiles were in front of is whole now.
        if #lost > 0 then
            local new = open(map.plane, map)
            for _, k in ipairs(lost) do
                local x, y = split(k)
                new.look(x - 1, y - 1, x + 1, y + 1)
                new.cleared[k] = true
            end
            for _, cut in ipairs(commit(new, new.chains, new.things) and new.cuts or {}) do s.cuts[#s.cuts + 1] = cut end
        end
        return true
    end

    -- Other ground stays as it is, `new` comes in place of `gone`. `known` is how much ground was found when the list was made, what is
    -- found later has to be added.
    local function replace(s, gone, new)
        local isGone, list = {}, { known = s.chains.known or #s.chains }
        for _, chain in ipairs(gone) do isGone[chain] = true end
        for _, chain in ipairs(s.chains) do if not isGone[chain] then list[#list + 1] = chain end end
        for _, chain in ipairs(new) do list[#list + 1] = chain end
        return list
    end

    -- Adds what goes from edge to edge of the map, such as clouds, to the left and to the right of ground, in a straight line. Returns
    -- false when something is missing for that or `canBe`, which may be nil, doesn't allow it in a place.
    local function goOn(map, chain, isLeft, isRight, canBe)
        while isLeft and chain[1][1].from and chain[1][2] > 0 do
            local first, piece = chain[1], nil
            for _, state in ipairs(words(first[1].from)) do piece = piece or flat(precede[state], spans) end
            if not piece or canBe and not canBe(piece, first[2] - 1, first[3]) then return false end
            table.insert(chain, 1, { piece, first[2] - 1, first[3] })
        end
        while isRight and chain[#chain][1].to and chain[#chain][2] + chain[#chain][1].width < map.width do
            local last = chain[#chain]
            local piece, x, y = flat(follow[last[1].to], spans), last[2] + last[1].width, last[3] + last[1].rise
            if not piece or canBe and not canBe(piece, x, y) then return false end
            chain[#chain + 1] = { piece, x, y }
        end
        return true
    end

    -- How bad it is for ground to be so many rows from what was painted in a column. `want` as in search.
    local function priceOf(far, x, want)
        if x < (want.from or want.x1) or x > (want.to or want.x2) then return min(far, near) ^ 2 * BEFORE end
        return far > near and huge or far < 2 and far * FAR or FAR + (far - 1) ^ 2 * AWAY_FROM
    end

    -- The best way for ground through a place. `want` has:
    --     x1, x2, rows, kind   what was painted: columns, the row of the floor in each of them and its kind. Without a kind nothing can
    --                          be in these columns
    --     from, to             columns of the last use of the brush, all of them without that. Ground has to be near to the mouse there,
    --                          in the others it can also be further away
    --     bases                or a list of what the ground needs for a thing that was put at these columns and rows
    --     left, right          ground that it goes on with on both sides, may be the same one
    --     chains               all ground that is replaced
    --     limit                how bad it can be at most
    --     ground               ground that has to be among these, with all its columns and everything that stands on it. The thing
    --                          has to be near to the column x
    --     gone                 { [ground] = true } of other ground that goes
    --     isExact              the thing has to be as near to its place as it can
    --     taken                { [key] = ground } of places that belong to other ground, which isn't on the map yet
    --     isUsual, row         all its ends have to be usual ones, see `kept`, and it goes on in this row to get there, if it can
    --     isLevel              it can't go up or down where something changes
    --     ends                 { [name of a piece] = true } of the ends that it should get, others are a lot worse
    --     isJoined             it can't be ground of its own beside what is there
    --     isKept               ground that is there has to stay where it is, it can only get longer
    --     isNew                no ground was where the mouse went down
    --     canStay              nothing has to change when there's ground already
    --     isErasing            the rest of the ground should stay like it is, rather than reach these columns
    --     isRest               it's what is left of ground, so it can't be where there was none
    --     fixed                { [column] = true } where nothing may change, such as other islands
    -- Returns the new ground and how good it is, less is better. `place` of the ground is where the thing stands.
    function search(s, want)
        local map, x1, x2, bases, right, isCareful = s.map, want.x1, want.x2, want.bases, want.right, want.ground ~= nil
        local old, was, isReplaced, isBusy = {}, {}, {}, {} -- old[piece in a place] = the state before it
        local ends = want.ends -- ground that is changed for a thing keeps the kind of ends that it has
        for _, chain in ipairs(want.chains) do
            isReplaced[chain] = true
            for _, one in ipairs(bases and endsOf(chain) or {}) do
                if one[2][1].chosen then ends = ends or {} end
            end
            for _, one in ipairs(bases and ends and endsOf(chain) or {}) do ends[one[2][1].name] = true end
            local state = chain[1][1].from and "edge" or "none"
            for _, part in ipairs(chain) do old[idOf(part)], state = state, part[1].to end
            for x, column in pairs(columnsOf(chain)) do was[x] = column end
        end
        -- The ends that ground of this kind has already, { piece, is it outside of what was painted }. An end stays like it is as long as
        -- the brush doesn't come there, and one that the brush makes too can't get lost.
        local there = {}
        for _, chain in ipairs(want.kind and ends and want.chains or {}) do
            local left, right = there[-1], there[1]
            if not left or chain.x1 < left[3] then
                there[-1] = { chain.first == "end" and chain[1][1], chain.x1 < x1, chain.x1 }
            end
            if not right or chain.x2 > right[3] then
                there[1] = { chain.last == "end" and chain[#chain][1], chain.x2 > x2, chain.x2 }
            end
        end
        -- How bad an end is that isn't there yet, nothing when it can't be there. Without a piece it's the edge of the map.
        local function endPrice(piece, side)
            local before = there[side] or {}
            local usual, isFar = before[1], before[2]
            if usual and isFar then
                return (piece == usual or not usual.chosen and not (piece and piece.chosen)) and (piece and 0 or OTHER_END) or nil
            end
            if piece and ends and ends[piece.name] then return 0 end
            if piece and piece.chosen or usual and ends[usual.name] then return end
            return (ends and (piece or usual) or want.isUsual and not piece) and OTHER_END or 0
        end
        for chain in pairs(want.gone or {}) do isReplaced[chain] = true end
        for _, thing in ipairs(s.things) do
            local variant = thing.variant
            local loose = max(LOOSE, want.kind and COVERED * #variant.cells / max(1, #variant.on) or 0)
            for x = thing.x, isReplaced[thing.chain] and thing.x + #variant.on - 1 or -huge do isBusy[x] = loose end
            local ceiling, left = talls.ceiling(want.chains, thing)
            for x = left or 0, ceiling and left + #variant.join.on - 1 or -huge do isBusy[x] = loose end
        end
        local from, to = max(x1 - reach, -period), min(x2 + reach, map.width + period)
        local isErasing, fixed = want.isErasing, want.fixed
        -- How bad it is to remove a column of ground.
        local function removing(x, column)
            if isErasing then return TAKEN + TAKEN_FAR * max(x1 - x, x - x2) + (isBusy[x] or 0) end
            return (column[5] or column[2] == spans) and LINK or GONE + (isBusy[x] or 0)
        end
        -- And for one to go up or down.
        local function moving(x, far)
            return bases and far or far * max(1, far / BESIDE.steep) * (1 + max(x1 - x, x - x2) / BESIDE.next)
        end
        -- How bad it is that so many columns go at one end.
        local few, many = want.kind and BESIDE.least or BESIDE.few, isErasing and 0 or want.kind and BESIDE.most or BESIDE.many
        local function tooMany(count) return max(0, count - few) * many end

        local top, bottom = huge, -huge
        for x = from, to do
            local row = want.rows and want.rows[x] or was[x] and was[x][1]
            if row then top, bottom = min(top, row), max(bottom, row) end
        end
        top, bottom = top - 5, bottom + 5

        -- Columns of ground that would be gone: how bad it is and how many there are.
        local function dropping(first, last)
            local cost, count = 0, 0
            for x = max(0, first), want.isApart and -huge or min(map.width - 1, last) do
                local column = was[x]
                if column and column[1] and (bases or x < x1 or x > x2) then
                    if isCareful or fixed and fixed[x] then return huge, 1 end
                    cost, count = cost + removing(x, column), count + ((column[5] or column[2] == spans) and 0 or 1)
                end
            end
            return cost + tooMany(count), count
        end

        -- What the earth of a piece stands on: a number, 0 when it has none and nothing when it can't stand there. New earth has to be on
        -- the same thing everywhere, and only where there's a tile for that, so not on slopes. The second value is how bad it is.
        local ids, idCount = { [0] = 1 }, 1
        local function supportOf(piece, x, y)
            local result, cost, isOld, isCut = 0, 0, old[key(x, y) * MOST + piece.index], false
            for _, down in ipairs(piece.downs) do
                local column, row = x + down.x, y + down.y
                if (down.holds or down.tip) and column >= 0 and column < map.width then
                    local under, top = s.under(column, row, isReplaced)
                    local ground = under and columnsOf(under)[column]
                    local on, foot = standOf(down, (top or map.height) - row, under, ground and ground[1] == top and ground[4],
                        map.get(column, (top or map.height) - 1))
                    if not isOld then
                        local last = on == AIR and row + #down.tip or top or map.height
                        if under and on ~= AIR and not foot then return end
                        if s.isCrossed(column, row, last - 1, isReplaced) then cost = cost + CROSSED end
                        isCut = isCut or under == false and on == AIR and not down.holds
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
            if isCut and result ~= ids[AIR] then return end -- the side of a rock that stands can't hang above something unknown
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
        -- Can earth above it stand on a floor?
        local function isBearing(x, row, top)
            local above = earthOver(x)
            if not above or row <= above[2] then return true end
            local on, foot = standOf(above[1], row - above[2], true, top)
            return on == AIR or on and foot
        end

        local function isBeside(x, y)
            local _, ground = s.find(x, y)
            return ground and not isReplaced[ground]
        end

        -- How bad a piece is in a place, nothing when it can't be there. `row` is where it was wanted, when it's under a thing.
        local function price(piece, x, y, wanted)
            if y < top or y > bottom then return end
            local isOld = old[key(x, y) * MOST + piece.index]
            if piece.kept and (want.isUsual and not (piece.from and piece.to) or not isOld) then return end
            local cost, lost = isOld and 0 or 0.01, 0
            if not isOld and not (piece.from and piece.to) then
                local left, right = piece.from and 0 or endPrice(piece, -1), piece.to and 0 or endPrice(piece, 1)
                if not left or not right then return end
                cost = cost + left + right
            end
            for i = 1, piece.width do
                local column, row = x + i - 1, piece.rows[i]
                row = row and y + row
                -- An island doesn't join other ones on the way, so there's always something between them.
                if not isOld and fixed and (fixed[column] or piece.kind ~= spans and (fixed[column - 1] or fixed[column + 1])) then return end
                if want.isLevel and row and not isOld and row ~= want.row then return end
                if row and not isOld and not isBearing(column, row, piece.tops[i]) then return end
                local isAsBefore = isOld or was[column] and was[column][1] == row
                if want.isKept and not isAsBefore and was[column] and was[column][1] and was[column][2] ~= spans then return end
                if column < 0 or column >= map.width then
                    -- Nobody sees it.
                elseif row and not isAsBefore and piece.kind ~= spans and (row < 0 or row > map.height - LEAST) then
                    return
                elseif not bases and column >= x1 and column <= x2 then
                    if not want.kind or not row or piece.kind ~= want.kind and piece.kind ~= instead[want.kind] then return end
                    cost = cost + priceOf(abs((piece.level and y or row) - want.rows[column]), column, want)
                    if cost == huge then return end
                    cost = cost + (isOld and 0 or 0.1) + (piece.kind == want.kind and 0 or OTHER)
                    local isLike = was[column] and was[column][3] == piece.looks[i]
                    if isBusy[column] and not isOld then cost = cost + (isLike and 1 or isBusy[column]) end
                    local before = i == 1 and 0 or piece.rows[i - 1]
                    if before and column > x1 then
                        local step = piece.level and 0 or piece.rows[i] - before
                        cost = cost + abs(step - want.rows[column] + want.rows[column - 1]) * UNLIKE
                    end
                elseif not isOld then
                    local before = was[column]
                    before = before and before[1] and before
                    local wasGround = before and before[2] ~= spans
                    local far = before and row and abs((piece.level and y or row) - (before[7] or before[1]))
                    if isCareful and (isBusy[column] or wasGround and not row) then return end
                    if wasGround and far and far > 0 and before[2] == piece.kind and isFlat[piece.kind] then return end
                    local isOther = wasGround and row and piece.kind ~= spans and before[2] ~= piece.kind and before[3] ~= piece.looks[i]
                    if isOther and piece.kind ~= want.kind then return end
                    -- A thing goes up or down with its ground, but not where that gets another shape.
                    if isBusy[column] then cost = cost + (row and before and before[3] == piece.looks[i] and 1 or isBusy[column]) end
                    if row and want.kind and piece.kind ~= want.kind and piece.kind ~= spans then cost = cost + 0.5 end
                    if not want.kind and #piece.downs > 0 then cost = cost + 0.05 end
                    local isSame = row and before and far == 0 and before[6] == piece.same[i]
                    if wasGround and row and piece.kind ~= spans then
                        cost = cost + (isErasing and (isSame and 0.1 or KEPT + far * KEPT_FAR) or CHANGED + moving(column, far))
                            + (before[2] == piece.kind and 0 or before[3] == piece.looks[i] and OTHER or BESIDE.mixed)
                    elseif wasGround then
                        cost, lost = cost + removing(column, before), lost + 1
                    elseif piece.kind == spans and isErasing then
                        cost = cost + (isSame and 0.1 or KEPT / 2) + (far or 0) * KEPT_FAR / 2
                    elseif piece.kind == spans then
                        far = far or abs(row - want.rows[column < x1 and x1 or x2])
                        cost = cost + (before and 0.3 or 0.02) + far * 0.15
                    elseif wanted then
                        cost = cost + 0.1
                    elseif isErasing or want.isRest then
                        if row then return end
                        cost = cost + 0.2
                    else
                        far = far or row and want.row and abs(row - want.row) * LEVEL or 0
                        cost = cost + (row and (want.isLevel and LONGER or 1.5) + far * 0.15 or 0.2)
                    end
                end
            end
            if isOld then return cost end
            if lost > 0 and not want.isApart and not (piece.from and piece.to) then
                local _, before = dropping(0, piece.from and -1 or x - 1)
                local _, behind = dropping(piece.to and map.width or x + piece.width, map.width)
                cost = cost + tooMany(before + behind + lost) - tooMany(before + behind)
            end
            -- An end can't be right beside other ground, they have to be joined.
            if not piece.from and isBeside(x - 1, y + (piece.rows[1] or 0)) then return end
            if not piece.to and isBeside(x + piece.width, y + (piece.rows[piece.width] or piece.rise)) then return end
            for _, cell in ipairs(want.taken and piece.cells or {}) do
                local ground = want.taken[key(x + cell[1], y + cell[2])]
                if ground and ground ~= want.chains[1] then return end
            end
            local obstacles = s.obstacles(piece, x, y)
            if not obstacles then return end
            for _, one in ipairs(obstacles) do
                local object = one[1]
                if not object.variant then
                    if not isReplaced[object] then return end
                elseif not isReplaced[object.chain] then
                    -- A tree in the way of what was painted will go, elsewhere it stays. A tall thing only gets shorter.
                    if bases or not object.variant.tall and (one[2] < x1 - 1 or one[3] > x2 + 1) then return end
                    cost = cost + one[4] * COVERED
                end
            end
            return cost
        end

        -- The same for all pieces under a thing.
        local function priceOfBase(base, x, y)
            local left, row = x + base.skip, y + base.row
            local far = abs(left - (x1 + x2 - #base.variant.on + 1) / 2) * 1.5 + abs(row - want.rows[x1]) * 2
            local cost = base.cost + far * (want.isExact and EXACT or 1)
            if left < 0 or left + #base.variant.on > map.width or not isInside(map, base.variant, left, row) then return end
            if abs(left + (#base.variant.on - 1) / 2 - want.x) > AWAY then return end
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
                local isOld = old[key(partX, partY) * MOST + part.index]
                if not own or own ~= 0 and support ~= 0 and own ~= support and not isOld then return end
                support, cost = own, cost + bad
            end
            return support, cost
        end
        -- How bad it is that a piece in a place comes after a state, nothing where it did before.
        local function joining(piece, id, state) return old[id] ~= state and piece.costs[state] or 0 end
        local function step(x, y, piece, state, cost, support, isPast, previous)
            local after, first = x + piece.width, piece.variant and piece[1][1] or piece
            if after - 1 > to and after < map.width then return end
            local own = piece.variant and priceOfBase(piece, x, y) or not piece.variant and price(piece, x, y)
            if own then own = own + joining(first, key(x, y) * MOST + first.index, state or "edge") end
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
        elseif isOpen and left then
            for x = left[1][2] - 2, min(lastStart, left[1][2] + period) do
                for d = -2, 2 do begin(x, left[1][3] + d, dropping(0, x - 1)) end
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
            local cost = (isAtEdge or spans or x1 <= 1) and 0 or 4 + (endPrice(nil, -1) or huge)
            for row in pairs(rows) do
                for _, piece in ipairs(data.pieces) do
                    for x = 1 - piece.width, 0 do
                        if piece.from then step(x, row, piece, nil, cost, 0, false, nil) end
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
                        if x >= map.width and not (right and right.last == "rest") then
                            finish(cost + (endPrice(nil, 1) or huge), k)
                        end
                        local index = rightAt[key(x, y)]
                        local part = right and right[index]
                        if part and part[1].before[state] and supportAfter(part[1], part[2], part[3], support) then
                            finish(cost + joining(part[1], idOf(part), state), k, nil, index)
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
        local isLeftKept, isRightKept = source and left.first == "rest", done.index and right.last == "rest"
        if spans and not goOn(map, result, not isLeftKept, not isRightKept, price) then return end
        local first, last = result[1], result[#result]
        result.first = source and left.first or first[1].from and "edge" or "end"
        result.last = done.index and right.last or last[1].to and "edge" or "end"
        return result, done.cost
    end

    -- Takes columns x1 to x2 out of ground. Returns a list of what is left of it and how bad it is. `isErasing` and `ends` as in search. An
    -- end that nothing makes again, such as the bow of a ship, needs some ground beside it. So that it stays, what is left can go on a few
    -- columns into x1 to x2. Without room for that it goes. The third value has the new ends of what can't get any shorter without losing
    -- the other end: { { piece, x, y }, ... }. For things in columns from1 to from2 it isn't bad to go, because something was painted
    -- there.
    local function cut(s, chain, x1, x2, isErasing, ends, from1, from2)
        local columns = columnsOf(chain)
        findHalves(s, chain)
        local function endOf(ground, isLeft) return isLeft and ground[1] or ground[#ground] end
        -- How bad it is when all of it goes on one side or everywhere, from a column to another one.
        local function costOf(first, last, few, many)
            -- Something unknown goes on from there.
            if first == chain.x1 and chain.first == "rest" or last == chain.x2 and chain.last == "rest" then return huge end
            local lost = 0
            for x = first, last do
                local isPainted = from1 and x >= from1 and x <= from2
                lost = lost + (columns[x] and columns[x][1] and not isPainted and 1 or 0)
            end
            return lost * GONE + max(0, lost - few) * many
        end
        -- What is left on one side, `far` columns farther than it should go: { the ground or nothing, how bad it is, far }.
        local function leave(isLeft, x1, x2, far)
            local part, own = search(s, {
                x1 = isLeft and x1 + far or min(x1, chain.x1), x2 = isLeft and max(x2, chain.x2) or x2 - far,
                left = isLeft and chain or nil, right = not isLeft and chain or nil, chains = { chain }, isErasing = isErasing, ends = ends,
                isRest = true,
            })
            -- A bit of an end at the edge of the map isn't worth to stay.
            local count = part == nil and 0 or part[1] == chain[1] and part[#part] == chain[#chain] and LEAST or 0
            for x, column in pairs(part and columnsOf(part) or {}) do
                if x >= 0 and x < s.map.width and column[1] then count = count + 1 end
            end
            local usual = endOf(chain, isLeft)[1]
            if count >= LEAST and (not usual.chosen or endOf(part, isLeft)[1] == usual) then return { part, own, far } end
            return { nil, costOf(isLeft and chain.x1 or x2 + 1, isLeft and x1 - 1 or chain.x2, BESIDE.few, BESIDE.many), 0 }
        end
        local none = { nil, 0, 0 }
        local left = chain.x1 < x1 and leave(true, x1, x2, 0) or none
        local right = chain.x2 > x2 and leave(false, x1, x2, 0) or none
        local function goAside(isLeft)
            for far = 1, isErasing and MOST_ASIDE or 0 do
                local one = leave(isLeft, x1, x2, far)
                local isShorter = one[1] and one[1].x1 >= chain.x1 and one[1].x2 <= chain.x2 and one[1].x2 - one[1].x1 < chain.x2 - chain.x1
                if isShorter then return one end
            end
        end
        local isFirst, isLast = chain[1][1].chosen, chain[#chain][1].chosen
        local otherLeft = isFirst and not left[1] and chain.x1 < x1 and goAside(true) or nil
        local otherRight = isLast and not right[1] and chain.x2 > x2 and goAside(false) or nil
        -- When there isn't room for both ends, the one that is nearer to where it should be stays.
        if otherLeft and isLast and right[1] and right[1].x1 <= otherLeft[1].x2 then otherLeft = nil end
        if otherRight and isFirst and left[1] and left[1].x2 >= otherRight[1].x1 then otherRight = nil end
        if otherLeft and otherRight then
            if otherLeft[3] <= otherRight[3] then otherRight = nil else otherLeft = nil end
        end
        if otherLeft then left, right = otherLeft, chain.x2 > otherLeft[1].x2 and leave(false, x1, otherLeft[1].x2, 0) or none end
        if otherRight then left, right = chain.x1 < otherRight[1].x1 and leave(true, otherRight[1].x1, x2, 0) or none, otherRight end
        local list, cost, stays = {}, left[2] + right[2], {}
        list[1] = left[1]
        list[#list + 1] = right[1]
        if #list == 0 and from1 then cost = costOf(chain.x1, chain.x2, BESIDE.least, BESIDE.most) end -- also where other ground comes
        for _, part in ipairs(list) do for x in pairs(columnsOf(part)) do stays[x] = true end end
        for _, thing in ipairs(s.things) do
            for x = thing.x, thing.chain == chain and thing.x + #thing.variant.on - 1 or -huge do
                if columns[x] and not stays[x] and not (from1 and x >= from1 and x <= from2) then cost = cost + LOOSE end
            end
        end
        local short = {}
        for _, isLeft in ipairs(isErasing and (isFirst or isLast) and { true, false } or {}) do
            local part = (isLeft and left or right)[1]
            local x = part and (isLeft and part.x2 or part.x1)
            local isShort = part and endOf(chain, isLeft)[1].chosen and not leave(isLeft, x, x, 0)[1]
            if isShort then short[#short + 1] = endOf(part, not isLeft) end
        end
        return list, cost, short
    end

    -- Has ground an end right beside other ground? Then they would have to be joined.
    local function isBesideEnd(ground, other)
        local ends = {}
        for _, one in ipairs(endsOf(ground)) do
            local piece, x, y = one[2][1], one[2][2], one[2][3]
            local isLeft = one[1] < 0
            if isLeft and not piece.from then ends[key(x - 1, y + (piece.rows[1] or 0))] = true end
            if not isLeft and not piece.to then ends[key(x + piece.width, y + (piece.rows[piece.width] or piece.rise))] = true end
        end
        for _, part in ipairs(other) do
            for _, cell in ipairs(part[1].cells) do if ends[key(part[2] + cell[1], part[3] + cell[2])] then return true end end
        end
        return false
    end

    -- Makes ground in columns x1 to x2: of a kind, or with a place for a thing. Returns the list of all ground with it, the new one and
    -- how good it is.
    local function make(s, want)
        local x1, x2, rows = want.x1, want.x2, want.rows
        local top, bottom = huge, -huge
        for x = x1, x2 do top, bottom = min(top, rows[x]), max(bottom, rows[x]) end
        s.look(x1 - period - 6, top - near, x2 + period + 6, bottom + near)
        for i = 1, #s.chains do findHalves(s, s.chains[i]) end
        -- Which ground is changed: the nearest one on each side and what is between them. Ground a few columns away may be joined.
        local both, left, right, farLeft, farRight, inside = nil, nil, nil, nil, nil, {}
        local kinds, isAlone = {}, false
        for _, base in ipairs(want.bases or { { { { kind = want.kind } } } }) do
            for _, part in ipairs(base) do kinds[part[1].kind], isAlone = true, isAlone or alone[part[1].kind] end
        end
        local function isNear(chain, x, side, row)
            local columns = columnsOf(chain)
            while columns[x] and not columns[x][1] do x = x + side end -- the last column of an end may have no floor
            return columns[x] and abs(columns[x][1] - row) <= near
        end
        for _, chain in ipairs(s.chains) do
            local columns, least = columnsOf(chain), huge
            local kind = chain[1][1].kind
            local isApart = (isAlone or alone[kind]) and not kinds[kind]
            for x = x1 - 1, isApart and -huge or x2 + 1 do
                local column = columns[x]
                if column and column[1] then least = min(least, abs((column[7] or column[1]) - rows[max(x1, min(x2, x))])) end
            end
            local isLeft, isRight = chain.x1 < x1, chain.x2 > x2
            if isApart then
                -- It stays there.
            elseif least <= near then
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
        -- Something unknown that ground goes on with stays there, so the ground has to go on with it. Two halves can become one.
        local function hasRests(old, list)
            local isOld = {}
            for _, chain in ipairs(old) do isOld[chain] = true end
            for _, chain in ipairs(old) do
                for side = -1, 1, 2 do
                    if not hasRest(chain, list, side) and not isOld[otherHalf(s, chain, side)] then return false end
                end
            end
            return true
        end
        -- When ground can only be added, its floor stays everywhere.
        local function isKept(old, list)
            local stays = {}
            for _, chain in ipairs(want.isKept and list or {}) do
                for x, column in pairs(columnsOf(chain)) do if column[1] then stays[key(x, column[1])] = true end end
            end
            for _, chain in ipairs(want.isKept and old or {}) do
                for x, column in pairs(columnsOf(chain)) do
                    if column[1] and column[2] ~= spans and not stays[key(x, column[1])] then return false end
                end
            end
            return true
        end
        local best, gone
        local least = want.limit or want.isErasing and huge or CHANGES.most + CHANGES.more * (x2 - x1)
        if want.isNew and spans and not want.limit then least = least * CHANGES.kept end
        -- Is it there already?
        for i = 1, want.canStay and #s.chains or 0 do
            local columns, cost = columnsOf(s.chains[i]), 0
            for x = x1, x2 do
                local column = columns[x]
                local isLike = column and column[1] and (column[2] == want.kind or column[2] == instead[want.kind])
                local far = isLike and abs((column[7] or column[1]) - rows[x]) or huge
                cost = cost + (far > near and huge or priceOf(far, x, want) + (column[2] == want.kind and 0 or OTHER))
            end
            if cost < least then best, least, gone = false, cost, {} end
        end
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
                if found and hasRests(want.chains, { found }) and isKept(want.chains, { found }) then
                    best, least, gone = found, cost + try / 2, want.chains
                end
            end
        end
        local new = { best or nil }
        -- It can be ground of its own too, for example rocks beside lower ones. Then a part of the other ground makes room for it.
        local split = level.split and level.split[want.kind] or SPLIT
        if want.kind and not want.isJoined and want.kind ~= spans and not spans and least > split and (left or right or #inside > 0) then
            local others = {}
            for _, chain in ipairs(inside) do others[#others + 1] = chain end
            others[#others + 1] = left
            if right ~= left then others[#others + 1] = right end
            want.left, want.right, want.chains, want.limit, want.isApart = nil, nil, want.isKept and {} or others, least - split, true
            local found, cost = search(s, want)
            if found and want.isKept then
                best, least, gone, new = found, cost + split, {}, { found }
            elseif found then
                local list = { found }
                columnsOf(found)
                cost = cost + split
                for _, chain in ipairs(others) do
                    local parts, own = cut(s, chain, found.x1, found.x2, false, nil, x1, x2)
                    local isBeside = false
                    for _, part in ipairs(parts) do
                        isBeside = isBeside or isBesideEnd(part, found) or isBesideEnd(found, part)
                    end
                    if isBeside then parts, own = cut(s, chain, found.x1 - 1, found.x2 + 1, false, nil, x1, x2) end
                    for _, part in ipairs(parts) do list[#list + 1] = part end
                    cost = cost + own
                end
                if cost < least and hasRests(others, list) then best, least, gone, new = found, cost, others, list end
            end
        end
        if gone then return replace(s, gone, new), best, least end
    end

    -- `more` has other fields of `want`, see search.
    local function paint(s, kind, x1, x2, rows, more)
        local want = { x1 = max(0, x1), x2 = min(s.map.width - 1, x2), rows = rows, kind = kind }
        for name, value in pairs(more or {}) do want[name] = value end
        if want.x2 >= want.x1 then return make(s, want) end
    end

    -- Puts a part of ground that goes from edge to edge of the map, such as an island between clouds, in another place of it. `fixed` are
    -- columns that stay as they are. Returns the list of all ground, the new one, and how far that part went.
    local function carry(s, chain, part, dx, dy, fixed)
        local columns, first, last, rows = columnsOf(part), part[1], part[#part], {}
        for x = part.x1, part.x2 do rows[x] = columns[x][1] or first[3] end
        local _, rest = paint(s, spans, part.x1, part.x2, rows, { isErasing = true, fixed = fixed })
        if not rest then return end
        local width = part.x2 - part.x1 + 1
        local base = {
            variant = { on = {}, cells = {}, strips = {}, foot = { 0, width - 1, 0 }, index = 0 }, width = width, skip = 0, cost = 0,
            rise = last[3] + last[1].rise - first[3], row = first[1].rows[1] or 0, from = first[1].from, before = first[1].before,
            to = last[1].to,
        }
        for i, one in ipairs(part) do base[i] = { one[1], one[2] - first[2], one[3] - first[3] } end
        for i = 1, width do base.variant.on[i] = columns[part.x1 + i - 1][3] end
        local want = {
            x1 = part.x1 + dx, x2 = part.x2 + dx, rows = {}, bases = { base }, left = rest, right = rest, chains = { rest },
            gone = { [chain] = true }, ground = rest, x = part.x1 + dx + (width - 1) / 2, fixed = fixed, isExact = true,
        }
        for x = want.x1, want.x2 do want.rows[x] = first[3] + base.row + dy end
        -- What stands on it goes with it, so only the rest of the things are in the way.
        local others = {}
        for _, thing in ipairs(s.things) do
            if thing.chain ~= chain or thing.x < part.x1 or thing.x > part.x2 then others[#others + 1] = thing end
        end
        local new = search(setmetatable({ things = others }, { __index = s }), want)
        if not new then return end
        local farX, farY = new.place.x - part.x1, new.place.y - first[3] - base.row
        new.from, new.place, new.shift = { [chain] = true }, nil, { farX, farY, part.x1 + farX, part.x2 + farX }
        return replace(s, { chain }, { new }), new, farX, farY
    end

    -- Makes ground for a thing with one of these names. When there's ground already, it only changes a bit. Returns the list of all
    -- ground and the thing.
    local function found(s, names, x, y, ground)
        local bases, width = {}, huge
        for _, name in ipairs(names) do
            local isThere = {}
            for _, variant in ipairs(things[name] or {}) do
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
            x1 = x1, x2 = min(s.map.width - 1, x1 + width - 1), rows = {}, bases = bases, ground = ground, x = x,
            limit = ground and ROOM or ISLAND,
        }
        if want.x1 > want.x2 then return end
        for column = want.x1, want.x2 do want.rows[column] = y end
        local list, chain = make(s, want)
        if not list then return end
        local thing = chain.place
        thing.chain, thing.isNew, thing.isMoved = chain, true, true
        return list, thing
    end

    -- What a thing, or the beginning of ground of a kind, looks like: { width =, tiles row by row }. `ends` are those that a brush wants,
    -- ground is shown with all of the one where it begins.
    local function show(name, ends)
        local thing, x, y, cells = things[name], 0, 0, {}
        local piece
        for _, one in ipairs(thing and {} or data.pieces) do
            local isFirst = one.kind == name and one.to and (ends and ends[one.name] or not ends and not one.chosen)
            for state in pairs(one.before) do
                for _, before in ipairs(precede[state] or {}) do isFirst = isFirst and before.kind ~= name end
            end
            if isFirst and (not piece or piece.from and not one.from) then piece = one end
        end
        local shown, rows = ends and piece and max(SHOWN, piece.width) or SHOWN, ends and huge or SHOWN
        while piece and x < shown do
            for _, cell in ipairs(piece.cells) do cells[#cells + 1] = { x + cell[1], y + cell[2], cell[3] } end
            x, y, piece = x + piece.width, y + piece.rise, flat(follow[piece.to], name)
        end
        if thing then cells = (thing[1] or talls.raise(data.tall[name], nil, #data.tall[name].top == 0 and 1 or 0)).cells end
        local left, right, top, bottom = huge, -huge, huge, -huge
        for _, cell in ipairs(cells) do
            left, right, top, bottom = min(left, cell[1]), max(right, cell[1]), min(top, cell[2]), max(bottom, cell[2])
        end
        if #cells == 0 then return end
        if not thing then right, bottom = min(right, left + shown - 1), min(bottom, top + rows - 1) end
        local width = right - left + 1
        local result = { width = width }
        for i = 1, width * (bottom - top + 1) do result[i] = HOLE end
        for _, cell in ipairs(cells) do
            if cell[1] <= right and cell[2] <= bottom then result[(cell[2] - top) * width + cell[1] - left + 1] = cell[3] end
        end
        return result
    end

    return {
        open = open, AROUND = AROUND, STRANGE = STRANGE, paint = paint, cut = cut, commit = commit, replace = replace,
        findVariant = findVariant, isLow = isLow, otherHalf = otherHalf, hasRest = hasRest, carry = carry, goOn = goOn,
        groupOf = groupOf,
        behind = behind, countCuts = countCuts,
        isInside = isInside, show = show, columnsOf = columnsOf, found = found, things = things, tall = data.tall or {}, talls = talls,
        ropes = ropes, period = period, near = near, highest = HIGHEST, least = LEAST,
    }
end
