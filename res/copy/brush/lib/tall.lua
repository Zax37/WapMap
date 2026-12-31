-- Things of any height that stand on ground, such as vines in Lomax: they go up to an end in the air or to other ground above them.
-- From ground they can also hang down behind the lower edge of the map. lib/pieces.lua uses it, everything else is the same as there.
--
-- tiles.tall[name] = { x =, again =, top =, feet =, joins =, merge = } has lists of rows from top to bottom. A row has tiles from
-- column `x` on, counted from the first column of the ground below, -1 is a hole:
--     again    rows that repeat, there may be none
--     top      its end in the air
--     feet     { on = "columns of the ground", y = place of the first row counted from the floor, cost =, rows... } for each kind of
--              ground, `cost` is how many columns further away another place can be and still be better
--     joins    the same for its end at the ground above, these rows are under the floor there
--     merge    [picture of the ground][picture of the thing] = tile with both of them, for places where it touches ground beside it.
--              Without such a tile only the ground is there.

local HOLE = -1
local SURE, LIKELY = 0.7, 0.45 -- how much of its foot, or of the rows above, has to be on the map
local JOIN = 3 -- how many rows further away an end at other ground can be than one in the air, and still be better
local floor, ceil, abs, max = math.floor, math.ceil, math.abs, math.max

-- `help` has functions of lib/pieces.lua: pictureOf, readCells, columnsOf, words, nextIndex.
return function(data, help)
    local pictureOf, columnsOf = help.pictureOf, help.columnsOf
    local talls = { width = 0 }
    local places = {} -- [picture] = { { tall thing, column }, ... }

    local names = {}
    for name in pairs(data.tall or {}) do names[#names + 1] = name end
    table.sort(names) -- so that everything goes the same way each time
    for _, name in ipairs(names) do
        local tall = data.tall[name]
        tall.name, tall.x, tall.made, tall.width = name, tall.x or 0, {}, 0
        tall.again, tall.joins, tall.merge = tall.again or {}, tall.joins or {}, tall.merge or {}
        local filled = {} -- [column] = in how many rows it isn't a hole
        for i, list in ipairs { tall.feet, tall.joins, { tall.again, tall.top } } do
            for index, rows in ipairs(list) do
                if i < 3 then rows.index, rows.on = index, help.words(rows.on) end
                for _, row in ipairs(rows) do
                    tall.width = max(tall.width, #row)
                    for j, tile in ipairs(row) do
                        filled[j] = (filled[j] or 0) + (tile == HOLE and 0 or 1)
                        local picture = pictureOf(tile)
                        places[picture] = places[picture] or {}
                        table.insert(places[picture], { tall, tall.x + j - 1 })
                    end
                end
            end
        end
        places[HOLE] = nil
        -- A column that is in all rows leads from any of them to the ground.
        for j = 1, tall.width do
            if not tall.middle or filled[j] > filled[tall.middle - tall.x + 1] then tall.middle = tall.x + j - 1 end
        end
        talls[#talls + 1], talls.width = tall, max(talls.width, tall.width)
    end

    -- One with this foot, or nothing for one that hangs, with rows that repeat `count` times and an end at other ground or in the air.
    -- It's a variant of a thing as in lib/pieces.lua. Cells that aren't above its columns of ground are soft, other things and ground
    -- can be there instead of them.
    function talls.raise(tall, foot, count, join)
        local id = (foot and foot.index or 0) .. " " .. count .. " " .. (join and join.index or 0)
        if tall.made[id] then return tall.made[id] end
        local rows, columns = {}, {}
        local function add(list) for _, row in ipairs(list) do rows[#rows + 1] = row end end
        add(join or tall.top)
        for _ = 1, count do add(tall.again) end
        local first = foot and foot.y - #rows or join.y
        add(foot or #tall.again == 0 and tall.feet[1] or {})
        for i = 1, tall.width do
            columns[i] = { first }
            for j, row in ipairs(rows) do columns[i][j + 1] = row[i] or HOLE end
        end
        local on = (foot or join).on
        local variant = {
            name = tall.name, on = on, tall = tall, stands = foot, join = join, first = first, index = help.nextIndex(),
            foot = { 0, #on - 1, 0 }, strips = {},
        }
        local strips
        variant.cells, strips = help.readCells(columns, tall.x)
        for _, cell in ipairs(variant.cells) do cell.isSoft = cell[1] < 0 or cell[1] >= #on end
        for _, strip in ipairs(strips) do
            if strip.x >= 0 and strip.x < #on then variant.strips[#variant.strips + 1] = strip end
        end
        tall.made[id] = variant
        return variant
    end
    local raise = talls.raise

    -- The first row below its upper end.
    function talls.below(variant) return variant.first + #(variant.join or variant.tall.top) end

    -- The row of the floor, when these columns of the ground are there and all of them are level.
    local function rowOn(columns, on, x)
        local row = columns[x] and columns[x][1]
        for i, look in ipairs(row and on or {}) do
            local under = columns[x + i - 1]
            if not under or under[1] ~= row or under[3] ~= look then return end
        end
        return row or nil
    end
    talls.rowOn = rowOn

    -- How much of these rows is on the map, and how many of their tiles can be seen. Behind its edges everything is as it should be.
    local function share(map, tall, rows, x, y)
        local good, count = 0, 0
        for i, row in ipairs(rows) do
            for j, tile in ipairs(row) do
                local there = tile ~= HOLE and map.get(x + tall.x + j - 1, y + i - 1) or wmOUTOFBOUND
                if there ~= wmOUTOFBOUND then
                    count = count + 1
                    if pictureOf(there) == pictureOf(tile) then good = good + 1 end
                end
            end
        end
        return count == 0 and 1 or good / count, count
    end

    -- One that hangs from ground, whose floor is in row y, to behind the lower edge of the map. Nothing when it can't reach that.
    function talls.hang(map, tall, join, y)
        local left = map.height - (y + join.y + #join)
        if #tall.again > 0 then return raise(tall, nil, max(0, ceil(left / #tall.again)), join) end
        return left <= -tall.feet[1].y and raise(tall, nil, 0, join) or nil
    end

    -- What stands here on the map, as far as it's known where it ends.
    local function readUp(map, tall, foot, x, y, find)
        local top, count = y + foot.y, 0 -- the highest row that has been read
        while top > 0 do
            local best, most = nil, LIKELY
            local function try(rows)
                local good = #rows > 0 and share(map, tall, rows, x, top - #rows) or 0
                if good > most then best, most = rows, good end
            end
            try(tall.again)
            try(tall.top)
            for _, join in ipairs(tall.joins) do
                local row = top - #join - join.y
                -- Its floor can be behind a thing.
                for y = row + 1, row, -1 do
                    local object, ground = find(x + tall.middle, y)
                    ground = ground or object and object.chain
                    if ground and rowOn(columnsOf(ground), join.on, x) == row then
                        try(join)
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

    -- All that stands on ground or hangs from it down to the edge of the map.
    function talls.read(map, chain, find)
        local result, columns = {}, columnsOf(chain)
        for _, tall in ipairs(talls) do
            for x = chain.x1, chain.x2 do
                for _, list in ipairs { tall.feet, tall.joins } do
                    for _, rows in ipairs(list) do
                        local y = rowOn(columns, rows.on, x)
                        local good, count = 0, 0
                        if y then good, count = share(map, tall, rows, x, y + rows.y) end
                        local variant = good >= SURE and count > 0
                            and (list == tall.feet and readUp or readDown)(map, tall, rows, x, y, find)
                        if variant then
                            result[#result + 1] = { variant = variant, x = x, y = y, chain = chain }
                            break
                        end
                    end
                end
            end
        end
        return result
    end

    talls.places = places
    -- Calls visit(x, y) for places where ground can be under a tile of such a thing or above it, as long as it returns nothing.
    function talls.visitEnds(map, x, y, visit)
        local seen = {}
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
        local list, first = {}, y + foot.y
        local function add(count, join, top, far)
            local variant = raise(tall, foot, count, join)
            list[#list + 1] = { variant = variant, top = top, far = variant == old and -1 or far }
        end
        for count = 0, #tall.again > 0 and ceil(max(0, first) / #tall.again) or 0 do
            local top = first - count * #tall.again - #tall.top
            add(count, nil, top, abs(top - wanted))
        end
        for _, chain in ipairs(chains) do
            local columns = columnsOf(chain)
            for _, join in ipairs(columns[x] and tall.joins or {}) do
                local row = rowOn(columns, join.on, x)
                local left = row and first - (row + join.y + #join) or -1
                if left == 0 or left > 0 and #tall.again > 0 and left % #tall.again == 0 then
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

    -- The ground above that a thing reaches. For one that hangs it's the one that it belongs to.
    function talls.ceiling(chains, thing)
        local join = thing.variant.join
        local row = join and thing.y + thing.variant.first - join.y
        for _, chain in ipairs(join and chains or {}) do
            if rowOn(columnsOf(chain), join.on, thing.x) == row then return chain end
        end
    end

    -- Other ways to draw a thing that has no room any more or whose ground above is gone: lower ones, or for one that hangs, ones that
    -- stand on ground below.
    function talls.others(chains, thing)
        local variant, result = thing.variant, {}
        local tall, top = variant.tall, thing.y + variant.first
        for _, chain in ipairs(chains) do
            for _, foot in ipairs((not variant.stands or chain == thing.chain) and tall.feet or {}) do
                local y = rowOn(columnsOf(chain), foot.on, thing.x)
                if y and (y == thing.y and foot == variant.stands or not variant.stands and y > top) then
                    for _, one in ipairs(talls.heights(chains, tall, foot, thing.x, y, top)) do
                        if one.top >= top and one.variant ~= variant then
                            result[#result + 1] = {
                                variant = one.variant, x = thing.x, y = y, chain = chain, isMoved = true, far = one.far,
                            }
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
    -- `near` rows away. Its upper end stays as near to where it was as it can.
    function talls.settle(map, chains, thing, most, near)
        local variant = thing.variant
        local tall, top = variant.tall, thing.y + variant.first
        for step = 0, 2 * most do
            local x = thing.x + (step % 2 == 0 and 1 or -1) * floor((step + 1) / 2)
            for _, chain in ipairs(chains) do
                for _, rows in ipairs(chain.from and chain.from[thing.chain] and (variant.stands and tall.feet or tall.joins) or {}) do
                    local y = rowOn(columnsOf(chain), rows.on, x)
                    if y and abs(y - thing.y) <= near then
                        local isSame = x == thing.x and y == thing.y
                        local new = not variant.stands and talls.hang(map, tall, rows, y)
                            or variant.stands and talls.heights(chains, tall, rows, x, y, top, isSame and variant or nil)[1].variant
                        if new then
                            local isMoved = thing.isMoved or not isSame or new ~= variant
                            return {
                                variant = new, x = x, y = y, chain = chain, isNew = thing.isNew, isMoved = isMoved, came = thing,
                                canBeCut = thing.canBeCut,
                            }
                        end
                    end
                end
            end
        end
    end

    return talls
end
