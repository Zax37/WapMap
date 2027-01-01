-- Things of any height that stand on ground, such as vines in Lomax: they go up to an end in the air or to other ground above them.
-- From ground they can also hang down behind the lower edge of the map. lib/pieces.lua uses it, everything else is the same as there.
--
-- tiles.tall[name] = { x =, again =, top =, feet =, joins =, merge =, lean =, most =, free =, kin = } has lists of rows from top to bottom.
-- A row has tiles from column `x` on, counted from the first column of the ground below, -1 is a hole:
--     again    rows that repeat, there may be none, and `most` is how often they can do so
--     top      its end in the air. Without it, it always reaches ground above, such as a pillar of rocks
--     feet     { on = "columns of the ground", y = place of the first row counted from the floor, cost =, x =, rows... } for each kind
--              of ground, `cost` is how many columns further away another place can be and still be better. Where not all lists begin
--              in the same column, such as those of a pillar with a wide foot, `x` is how many columns further to the right this one does
--     joins    the same for its end at the ground above, these rows are under the floor there. The first one that fits is the best one
--     merge    [picture of the ground][picture of the thing] = tile with both of them, for places where it touches ground beside it.
--              Without such a tile only the ground is there.
--     lean     how many columns to the right everything above `again` goes each time that it repeats, such as a mast that isn't straight
--     free     if it can also stand without ground, behind the lower edge of the map. There may be no feet, and with nothing in `again`
--              its first row is never higher than the whole `top` needs.
--     kin      a name that is the same for those that look alike, so that one can take the place of another
--     twigs    branches that one that doesn't lean can have on its sides: { from =, { x, row, tile }, ... }, where `from` is which of the
--              rows in `again` is beside the first row of the branch. { x, row, tile, own } is instead of this tile of the thing, and there
--              can be more such pairs of tiles for places where that looks otherwise.

local key = include("terrain").key

local HOLE = -1
local SURE, LIKELY = 0.7, 0.45 -- how much of its foot, or of the rows above, has to be on the map
local JOIN = 3 -- how many rows further away an end at other ground can be than one in the air, and still be better
local floor, ceil, abs, min, max, huge = math.floor, math.ceil, math.abs, math.min, math.max, math.huge

-- `help` has functions of lib/pieces.lua: pictureOf, isLike, readCells, columnsOf, words, nextIndex. `around` are the places around one,
-- and `few` is how many unknown tiles are still something small.
return function(data, help)
    local pictureOf, columnsOf = help.pictureOf, help.columnsOf
    local talls = { width = 0 }
    local places = {} -- [picture] = { { tall thing, column }, ... }
    -- For those that lean: [picture] = { { tall thing, column, rows below it in its list, foot that it's in or nothing }, ... }
    local leaning = {}
    local tips = {} -- [picture] = { tall thing, ... } for the uppermost tile of those that can be free
    local kin = {} -- [name] = { tall thing, ... }
    local begins = {} -- [picture][picture of a tile of the thing] = true for those with a branch that begins there

    local names = {}
    for name in pairs(data.tall or {}) do names[#names + 1] = name end
    table.sort(names) -- so that everything goes the same way each time
    for _, name in ipairs(names) do
        local tall = data.tall[name]
        tall.name, tall.x, tall.made, tall.width, tall.lean = name, tall.x or 0, {}, 0, tall.lean or 0
        tall.again, tall.feet, tall.joins, tall.merge = tall.again or {}, tall.feet or {}, tall.joins or {}, tall.merge or {}
        tall.top, kin[tall.kin or name], tall.twigs = tall.top or {}, kin[tall.kin or name] or {}, tall.twigs or {}
        table.insert(kin[tall.kin or name], tall)
        for _, twig in ipairs(tall.twigs) do
            for _, cell in ipairs(twig) do
                for i = 4, #cell, 2 do
                    local picture = pictureOf(cell[i - 1])
                    begins[picture] = begins[picture] or {}
                    begins[picture][pictureOf(cell[i])] = true
                end
            end
        end
        local filled = {} -- [column] = in how many rows it isn't a hole
        for i, list in ipairs { tall.feet, tall.joins, { tall.again, tall.top } } do
            for index, rows in ipairs(list) do
                if i < 3 then rows.index, rows.on = index, help.words(rows.on) end
                rows.x = rows.x or 0
                for number, row in ipairs(rows) do
                    tall.width = max(tall.width, rows.x + #row)
                    for i, tile in ipairs(row) do
                        local j = rows.x + i
                        local isBody = tall.lean == 0 or rows == tall.again
                        filled[j] = (filled[j] or 0) + (isBody and tile ~= HOLE and 1 or 0)
                        local picture = pictureOf(tile)
                        local place = { tall, tall.x + j - 1, #rows - number, list == tall.feet and rows or nil }
                        local list = tall.lean == 0 and places or leaning
                        list[picture] = list[picture] or {}
                        table.insert(list[picture], place)
                    end
                end
            end
        end
        places[HOLE], leaning[HOLE] = nil, nil
        -- A column that is in all rows leads from any of them to the ground.
        for j = 1, tall.width do
            if not tall.middle or (filled[j] or 0) > (filled[tall.middle - tall.x + 1] or 0) then tall.middle = tall.x + j - 1 end
        end
        tall.tip = 0
        while tall.top[1] and (tall.top[1][tall.tip + 1] or 0) == HOLE do tall.tip = tall.tip + 1 end
        local picture = tall.top[1] and pictureOf(tall.top[1][tall.tip + 1])
        if tall.free then
            tips[picture] = tips[picture] or {}
            table.insert(tips[picture], tall)
        end
        tall.tip = tall.tip + tall.x -- the column of its uppermost tile, when nothing repeats
        talls[#talls + 1], talls.width = tall, max(talls.width, tall.width)
    end
    -- Their uppermost tile can look otherwise.
    local more = {}
    for other, list in pairs(data.other or {}) do
        local found = {}
        for _, usual in ipairs(tips[other] and {} or list) do
            for _, tall in ipairs(tips[usual] or {}) do found[#found + 1] = tall end
        end
        if found[1] then more[other] = found end
    end
    for other, list in pairs(more) do tips[other] = list end

    local function isLike(picture, usual)
        return help.isLike(picture, usual) or begins[picture] ~= nil and begins[picture][usual] == true
    end

    -- Those that look like this one and can take its place, which is the first of them.
    function talls.kinOf(tall)
        local result = { tall }
        for _, other in ipairs(kin[tall.kin or tall.name]) do result[#result + 1] = other ~= tall and other or nil end
        return result
    end

    -- One with this foot, or nothing for one that hangs, with rows that repeat `count` times and an end at other ground or in the air.
    -- It's a variant of a thing as in lib/pieces.lua. Cells that aren't above its columns of ground are soft, other things and ground
    -- can be there instead of them, unless it leans or has no end in the air. With neither foot nor join its place is the one of its first
    -- row.
    function talls.raise(tall, foot, count, join)
        local id = (foot and foot.index or 0) .. " " .. count .. " " .. (join and join.index or 0)
        if tall.made[id] then return tall.made[id] end
        local rows, shifts, columns, left, right = {}, {}, {}, huge, -huge
        local aside = (foot or join or { x = 0 }).x
        local function add(list, shift)
            for _, row in ipairs(list) do
                rows[#rows + 1], shifts[#shifts + 1] = row, shift + list.x - aside
                left, right = min(left, shifts[#shifts]), max(right, shifts[#shifts])
            end
        end
        local top = (foot or join) and count * tall.lean or 0
        add(join or tall.top, top)
        for i = 1, count do add(tall.again, top - i * tall.lean) end
        local first = foot and foot.y - #rows or join and join.y or 0
        add(foot or #tall.again == 0 and tall.feet[1] or {}, top - count * tall.lean)
        for i = 1, tall.width + right - left do
            columns[i] = { first }
            for j, row in ipairs(rows) do columns[i][j + 1] = row[i + left - shifts[j]] or HOLE end
        end
        local on = (foot or join or {}).on or {}
        local variant = {
            name = tall.name, on = on, tall = tall, stands = foot, join = join, first = first, index = help.nextIndex(),
            foot = { 0, #on - 1, 0 }, strips = {}, count = count, tip = tall.tip + top - aside,
        }
        local strips
        variant.cells, strips = help.readCells(columns, tall.x + left)
        local isWhole = tall.lean ~= 0 or #tall.top == 0
        for _, cell in ipairs(variant.cells) do cell.isSoft = not isWhole and (cell[1] < 0 or cell[1] >= #on) end
        for _, strip in ipairs(strips) do
            if isWhole or strip.x >= 0 and strip.x < #on then variant.strips[#variant.strips + 1] = strip end
        end
        tall.made[id] = variant
        return variant
    end
    local raise = talls.raise

    -- The first row below its upper end.
    function talls.below(variant) return variant.first + #(variant.join or variant.tall.top) end

    -- Where a variant can have branches: lists of { x, y, tile, what is there without it or nothing }, counted from its place, with the
    -- `twig` that they are. All of them are above the floor.
    function talls.twigPlaces(variant)
        if variant.twigPlaces then return variant.twigPlaces end
        local tall, own, result, lowest = variant.tall, {}, {}, -huge
        for _, cell in ipairs(#tall.twigs > 0 and variant.cells or {}) do own[key(cell[1], cell[2])], lowest = cell, max(lowest, cell[2]) end
        lowest = variant.stands and -1 or lowest
        for _, twig in ipairs(tall.twigs) do
            for row = variant.first, lowest do
                local place, isRow = { twig = twig }, (row - talls.below(variant)) % max(1, #tall.again) == twig.from - 1
                for _, cell in ipairs(isRow and twig or {}) do
                    local x, y = variant.tip - tall.tip + cell[1], row + cell[2]
                    local there, tile = own[key(x, y)], cell[3]
                    if there or cell[4] then tile = nil end
                    for i = 4, there and #cell or 0, 2 do
                        if pictureOf(cell[i]) == there.picture then tile = cell[i - 1] end
                    end
                    if not tile or y > lowest then break end
                    place[#place + 1] = { x, y, tile, there and there[3] }
                end
                if #place == #twig then result[#result + 1] = place end
            end
        end
        variant.twigPlaces = result
        return result
    end
    -- Those where the thing in a place on the map has one, as far as it can be seen.
    function talls.twigsOn(map, thing)
        local result = {}
        for _, place in ipairs(talls.twigPlaces(thing.variant)) do
            local isThere, isSeen = true, false
            for _, cell in ipairs(place) do
                local tile = map.get(thing.x + cell[1], thing.y + cell[2])
                isThere = isThere and (tile == wmOUTOFBOUND or pictureOf(tile) == pictureOf(cell[3]))
                isSeen = isSeen or tile ~= wmOUTOFBOUND and not cell[4]
            end
            if isThere and isSeen then result[#result + 1] = place end
        end
        return result
    end

    -- The row of the floor in the first one of these columns of the ground, when all of them are there.
    local function rowOn(columns, on, x)
        local row = columns[x] and columns[x][1]
        for i, look in ipairs(row and on or {}) do
            local under = columns[x + i - 1]
            if not under or under[3] ~= look then return end
        end
        return row or nil
    end
    talls.rowOn = rowOn

    -- How much of these rows is on the map, and how many of their tiles can be seen. Behind its edges everything is as it should be. `x` is
    -- the first column of the lists that aren't further to the right.
    local function share(map, tall, rows, x, y)
        local good, count = 0, 0
        for i, row in ipairs(rows) do
            for j, tile in ipairs(row) do
                local there = tile ~= HOLE and map.get(x + tall.x + rows.x + j - 1, y + i - 1) or wmOUTOFBOUND
                if there ~= wmOUTOFBOUND then
                    count = count + 1
                    if isLike(pictureOf(there), pictureOf(tile)) then good = good + 1 end
                end
            end
        end
        return count == 0 and 1 or good / count, count
    end

    -- One that hangs from ground, whose floor is in row y, to behind the lower edge of the map. Nothing when it can't reach that.
    function talls.hang(map, tall, join, y)
        local left = map.height - (y + join.y + #join)
        if #tall.again > 0 then return raise(tall, nil, max(0, ceil(left / #tall.again)), join) end
        return left <= (tall.feet[1] and -tall.feet[1].y or 0) and raise(tall, nil, 0, join) or nil
    end

    -- What stands here on the map, as far as it's known where it ends.
    local function readUp(map, tall, foot, x, y, find)
        local top, count = y + foot.y, 0 -- the highest row that has been read
        x = x - foot.x
        while top > 0 do
            local best, most, shown = nil, LIKELY, huge
            -- Of those at other ground that fit equally well it's the one with more tiles.
            local function try(rows, isJoin)
                local good, seen = 0, 0
                if #rows > 0 then good, seen = share(map, tall, rows, x + count * tall.lean, top - #rows) end
                if good > most or isJoin and good == most and seen > shown then
                    best, most, shown = rows, good, isJoin and seen or huge
                end
            end
            -- The end can have the rows that repeat in it.
            try(tall.top)
            local isEnd = #tall.top > #tall.again and most >= SURE
            if not isEnd and count < (tall.most or huge) then
                best, most = nil, LIKELY
                try(tall.again)
                try(tall.top)
            end
            for _, join in ipairs(tall.joins) do
                local row = top - #join - join.y
                -- Its floor can be behind a thing.
                for y = row + 1, row, -1 do
                    local object, ground = find(x + tall.middle, y)
                    ground = ground or object and object.chain
                    if ground and rowOn(columnsOf(ground), join.on, x + join.x) == row then
                        try(join, true)
                        break
                    end
                end
            end
            if not best then return end
            if best ~= tall.again then return raise(tall, foot, count, best ~= tall.top and best or nil) end
            top, count = top - #tall.again, count + 1
        end
        return raise(tall, foot, count) -- it goes on behind the upper edge
    end

    -- What hangs here down to the edge of the map. When it stands on other ground, it belongs to that.
    local function readDown(map, tall, join, x, y, find)
        local row = y + join.y + #join
        x = x - join.x
        while row < map.height do
            local again = #tall.again > 0 and share(map, tall, tall.again, x, row) or 0
            local isDone = false
            for _, foot in ipairs(tall.feet) do
                if share(map, tall, foot, x, row) > max(LIKELY, again) then
                    isDone = row - foot.y < map.height and "on ground" or "behind the edge"
                    if isDone == "on ground" then find(x, row - foot.y) end
                    break
                end
            end
            if isDone == "behind the edge" then break end
            if isDone or again <= LIKELY then return end
            row = row + #tall.again
        end
        return talls.hang(map, tall, join, y)
    end

    -- How many tiles of a variant are on the map, less those that are something else there.
    local function count(map, variant, x, y)
        local result = 0
        for _, cell in ipairs(variant.cells) do
            local there = map.get(x + cell[1], y + cell[2])
            if there ~= wmOUTOFBOUND then result = result + (isLike(pictureOf(there), cell.picture) and 1 or -1) end
        end
        return result
    end

    -- Is there something else in half of a column where it should be? Then it's a part of something wider, such as a wall of rocks.
    local function isWider(map, variant, x, y)
        local good = {}
        for _, cell in ipairs(variant.cells) do
            local there = map.get(x + cell[1], y + cell[2])
            if there ~= wmOUTOFBOUND and there ~= wmEMPTY then
                good[cell[1]] = (good[cell[1]] or 0) + (isLike(pictureOf(there), cell.picture) and 1 or -1)
            end
        end
        for _, sum in pairs(good) do if sum <= 0 then return true end end
        return false
    end

    -- Is something that was found on the map the same as what was made there? It can also be something else that looks like it, when the
    -- edges of the map hide where they differ.
    function talls.isAlike(map, found, made)
        local one, other = found.variant, made.variant
        if one == other or not (one.tall and other.tall) then return one == other and found.x == made.x and found.y == made.y end
        local aside = one.stands and other.stands and 0 or one.tip - other.tip
        return found.y == made.y and found.x + aside == made.x
            and count(map, one, found.x, found.y) <= count(map, other, made.x, made.y)
    end

    -- All that stands on ground or hangs from it down to the edge of the map. Of those with the same foot, such as masts that differ
    -- further up, it's the one with most of its tiles there, or the lowest one when nobody can see the difference. The same goes for
    -- pillars that only differ right under the ground.
    function talls.read(map, chain, find)
        local result, columns, known = {}, columnsOf(chain), {}
        for _, tall in ipairs(talls) do
            for x = chain.x1, chain.x2 do
                for _, list in ipairs { tall.feet, tall.joins } do
                    for _, rows in ipairs(list) do
                        local y = rowOn(columns, rows.on, x)
                        local good, seen = 0, 0
                        if y then good, seen = share(map, tall, rows, x - rows.x, y + rows.y) end
                        local variant = good >= SURE and seen > 0
                            and (list == tall.feet and readUp or readDown)(map, tall, rows, x, y, find)
                        if variant and (#tall.top > 0 or not isWider(map, variant, x, y)) then
                            local thing, place = { variant = variant, x = x, y = y, chain = chain }, variant.stands and x
                            if not place and #tall.top == 0 then
                                place = table.concat({ tall.name, x - rows.x, y + rows.y + #rows }, " ")
                            end
                            local other = place and known[place]
                            if other then
                                local own, old = count(map, variant, x, y), count(map, other.variant, other.x, other.y)
                                if own > old or own == old and variant.first > other.variant.first then
                                    other.variant, other.x, other.y = variant, x, y
                                end
                            else
                                result[#result + 1] = thing
                                if place then known[place] = thing end
                            end
                            break
                        end
                    end
                end
            end
        end
        return result
    end

    -- One that stands behind the lower edge of the map, with its first row in row y: a variant whose place is x, y. Nothing when it can't
    -- be as tall as that.
    function talls.free(map, tall, y)
        local left = map.height - y - #tall.top
        if #tall.again == 0 then return left <= 0 and raise(tall, nil, 0) or nil end
        return raise(tall, nil, max(0, ceil(left / #tall.again)))
    end

    -- These tiles as such things, or nothing when some of them are something else: cells = { { x, y, tile }, ... }. Returns a list of
    -- { variant =, x =, y =, more =, under = }. `more` are its tiles that aren't as usual and small things on its sides, such as branches
    -- of a trunk: { { x, y, tile }, ... } counted from its place. `under` has tiles of others that are there when it goes:
    -- { { x, y, tile, the other one }, ... }.
    function talls.findFree(map, cells)
        local tileAt, result, owners, count = {}, {}, {}, 0
        for _, cell in ipairs(cells) do tileAt[key(cell[1], cell[2])] = cell[3] end
        -- Is it one whose first row begins here? With `isBehind` most of it can be behind others, but not something else. Returns it,
        -- { { cell, tile, is it the usual one }, ... } and how many of them are like that.
        local function read(tall, x, y, isBehind)
            local variant, own, good = talls.free(map, tall, y), {}, 0
            for _, cell in ipairs(variant and variant.cells or {}) do
                local cellX, cellY = x + cell[1], y + cell[2]
                if map.get(cellX, cellY) ~= wmOUTOFBOUND then
                    local tile = tileAt[key(cellX, cellY)]
                    if not tile then return end
                    local isUsual = isLike(pictureOf(tile), cell.picture)
                    if isBehind and not isUsual and not owners[key(cellX, cellY)] then return end
                    own[#own + 1], good = { cell, tile, pictureOf(tile) == cell.picture }, good + (isUsual and 1 or 0)
                end
            end
            if #own == 0 or good < (isBehind and LIKELY or SURE) * #own then return end
            return { variant = variant, x = x, y = y, more = {}, under = {} }, own, good
        end
        local function add(one, own)
            for _, place in ipairs(own) do
                local cell, k = place[1], key(one.x + place[1][1], one.y + place[1][2])
                local other = owners[k]
                if other then
                    -- Both are here, and each of them is as usual when the other one goes.
                    for _, side in ipairs { { one, other.cell[3], cell, other.one }, { other.one, cell[3], other.cell, one } } do
                        local mine, own = side[1], side[3]
                        mine.under[#mine.under + 1] = { own[1], own[2], side[2], side[4] }
                        for i = #mine.more, 1, -1 do
                            if mine.more[i][1] == own[1] and mine.more[i][2] == own[2] then table.remove(mine.more, i) end
                        end
                    end
                else
                    owners[k], count = { one = one, cell = cell }, count + 1
                    if not place[3] then one.more[#one.more + 1] = { cell[1], cell[2], place[2] } end
                end
            end
            result[#result + 1] = one
        end
        for step = 1, 2 do
            for _, cell in ipairs(count < #cells and cells or {}) do
                local best, own, most = nil, nil, 0
                for _, tall in ipairs(not owners[key(cell[1], cell[2])] and tips[pictureOf(cell[3])] or {}) do
                    local one, places, good = read(tall, cell[1] - tall.tip, cell[2], step == 2)
                    if one and good > most then best, own, most = one, places, good end
                end
                if best then add(best, own) end
            end
        end
        if #result == 0 then return end
        for _, one in ipairs(result) do
            for _, place in ipairs(talls.twigsOn(map, one)) do
                for _, cell in ipairs(place) do
                    local k = key(one.x + cell[1], one.y + cell[2])
                    if tileAt[k] and not owners[k] then
                        owners[k], count, one.more[#one.more + 1] = { one = one, cell = cell }, count + 1, { cell[1], cell[2], tileAt[k] }
                    end
                end
            end
        end
        -- What else there is has to be small, and to touch only one of them.
        for _, cell in ipairs(count < #cells and cells or {}) do
            if not owners[key(cell[1], cell[2])] then
                local list, seen, owner = { cell }, { [key(cell[1], cell[2])] = true }, nil
                for _, place in ipairs(list) do -- which gets longer
                    for _, side in ipairs(help.around) do
                        local x, y = place[1] + side[1], place[2] + side[2]
                        local k = key(x, y)
                        if owners[k] then
                            if owner and owner ~= owners[k].one then return end
                            owner = owners[k].one
                        elseif tileAt[k] and not seen[k] then
                            seen[k], list[#list + 1] = true, { x, y, tileAt[k] }
                        end
                    end
                end
                if not owner or #list > help.few then return end
                for _, place in ipairs(list) do
                    local own = { place[1] - owner.x, place[2] - owner.y, place[3] }
                    owners[key(place[1], place[2])], owner.more[#owner.more + 1] = { one = owner, cell = own }, own
                end
            end
        end
        return result
    end

    -- The column of the middle of one that stands on ground, in a row counted from its floor, as if it had no upper end.
    function talls.columnAt(variant, row)
        local tall = variant.tall
        return tall.middle + tall.lean * max(0, floor((variant.stands.y - 1 - row) / max(1, #tall.again)))
    end

    function talls.has(picture) return (places[picture] or leaning[picture]) ~= nil end

    -- Calls visit(x, y) for places where ground can be under a tile of such a thing or above it, as long as it returns nothing.
    function talls.visitEnds(map, x, y, visit)
        local seen = {}
        for _, place in ipairs(leaning[pictureOf(map.get(x, y))] or {}) do
            local tall, left, row, foot = place[1], x - place[2], y + place[3] + 1, place[4]
            local function visitUnder(foot, left, row)
                return visit(left, row - foot.y + 1) or visit(left + #foot.on - 1, row - foot.y + 1)
            end
            if foot and visitUnder(foot, left, row - #foot) then return end
            while not foot and row < map.height do
                for _, one in ipairs(tall.feet) do
                    if share(map, tall, one, left, row) > LIKELY and visitUnder(one, left, row) then return end
                end
                if #tall.again == 0 then break end
                left, row = left - tall.lean, row + #tall.again
            end
        end
        for _, place in ipairs(places[pictureOf(map.get(x, y))] or {}) do
            local column = x - place[2] + place[1].middle
            for step = seen[column] and -3 or 1, -1, -2 do
                local row = y
                while places[pictureOf(map.get(column, row))] do row = row + step end
                if visit(column, row) then return end
            end
            seen[column] = true
        end
    end

    -- All ways to draw one that stands on ground with its floor in row y: { variant =, top = the row where it ends, far = }. Those that
    -- end nearest to a row come first. One that is there already is better than others that are as near.
    function talls.heights(chains, tall, foot, x, y, wanted, old)
        local list, first, isShort = {}, y + foot.y, #tall.again == 0
        local function add(count, join, top, far)
            local variant = raise(tall, foot, count, join)
            list[#list + 1] = { variant = variant, top = top, far = variant == old and -1 or far }
        end
        local most = isShort and 0 or min(tall.most or huge, ceil(max(0, first) / #tall.again))
        for count = 0, #tall.top > 0 and most or -1 do
            local top = first - count * #tall.again - #tall.top
            add(count, nil, top, abs(top - wanted))
        end
        for _, chain in ipairs(chains) do
            local columns = columnsOf(chain)
            for _, join in ipairs(tall.joins) do
                local row = rowOn(columns, join.on, x - foot.x + join.x)
                local left = row and first - (row + join.y + #join) or -1
                if left == 0 or left > 0 and not isShort and left % #tall.again == 0 then
                    local top = row + join.y
                    add(left == 0 and 0 or floor(left / #tall.again + 0.5), join, top, max(0, abs(top - wanted) - JOIN))
                end
            end
        end
        table.sort(list, function(a, b)
            if a.far ~= b.far then return a.far < b.far end
            if a.top ~= b.top then return a.top < b.top end
            return a.variant.index < b.variant.index
        end)
        return list
    end

    -- The ground above that a thing reaches, and the first column of `on` there. For one that hangs it's the one that it belongs to.
    function talls.ceiling(chains, thing)
        local join, foot = thing.variant.join, thing.variant.stands
        local x, row = thing.x + (join and foot and join.x - foot.x or 0), join and thing.y + thing.variant.first - join.y
        for _, chain in ipairs(join and chains or {}) do
            if rowOn(columnsOf(chain), join.on, x) == row then return chain, x end
        end
    end

    -- Other ways to draw a thing that has no room any more or whose ground above is gone: lower ones, or for one that hangs, ones that
    -- stand on ground below.
    function talls.others(chains, thing)
        local variant, result = thing.variant, {}
        local main, top = variant.stands or variant.join or { x = 0 }, thing.y + variant.first
        for _, tall in ipairs(talls.kinOf(variant.tall)) do
            for _, chain in ipairs(#tall.feet > 0 and chains or {}) do
                for _, foot in ipairs((not variant.stands or chain == thing.chain) and tall.feet or {}) do
                    local x = thing.x - main.x + foot.x
                    local y = rowOn(columnsOf(chain), foot.on, x)
                    if y and (y == thing.y and foot == variant.stands or not variant.stands and y > top) then
                        for _, one in ipairs(talls.heights(chains, tall, foot, x, y, top)) do
                            if (one.top >= top or #tall.top == 0) and one.variant ~= variant then
                                result[#result + 1] = { variant = one.variant, x = x, y = y, chain = chain, isMoved = true, far = one.far }
                            end
                        end
                    end
                end
            end
        end
        table.sort(result, function(a, b)
            if a.far ~= b.far then return a.far < b.far end
            if a.y ~= b.y then return a.y < b.y end
            return a.variant.index < b.variant.index
        end)
        return result
    end

    -- Where a thing is when its ground has changed: in the same place, or up to `most` columns from there if the floor isn't more than
    -- `near` rows away. Its upper end stays as near to where it was as it can. One without an end in the air goes with the ground above.
    -- With `isFree` it's only put where isFree(place) says so.
    function talls.settle(map, chains, thing, most, near, isFree)
        local variant = thing.variant
        near = #variant.tall.top == 0 and not variant.stands and huge or near
        local main, top, places = variant.stands or variant.join or { x = 0 }, thing.y + variant.first, {}
        for _, tall in ipairs(talls.kinOf(variant.tall)) do
            for _, rows in ipairs(variant.stands and tall.feet or tall.joins) do places[#places + 1] = { tall, rows } end
        end
        for step = 0, 2 * most do
            local left = thing.x - main.x + (step % 2 == 0 and 1 or -1) * floor((step + 1) / 2)
            for _, chain in ipairs(chains) do
                for _, place in ipairs(chain.from and chain.from[thing.chain] and places or {}) do
                    local tall, rows, x = place[1], place[2], left + place[2].x
                    local y = rowOn(columnsOf(chain), rows.on, x)
                    if y and abs(y - thing.y) <= near then
                        local isSame = x == thing.x and y == thing.y
                        local new = not variant.stands and talls.hang(map, tall, rows, y)
                        if variant.stands then
                            local best = talls.heights(chains, tall, rows, x, y, top, isSame and variant or nil)[1]
                            new = best and best.variant
                        end
                        local result = new and {
                            variant = new, x = x, y = y, chain = chain, isNew = thing.isNew, came = thing, canBeCut = thing.canBeCut,
                            isMoved = thing.isMoved or not isSame or new ~= variant,
                        }
                        if result and (not isFree or isFree(result)) then return result end
                    end
                end
            end
        end
    end

    return talls
end
