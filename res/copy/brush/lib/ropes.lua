-- Ropes between two poles, such as in Lomax's haunted world. Other brushes don't have to know about them: a map that was opened here looks
-- as if there were none, with nothing in their places and with poles that have no knots. They come back before the map is placed. When a
-- pole is gone by then, or something else is there, the whole rope goes, unless it can follow a pole that was dragged away. Only where
-- the mouse was on a rope something else can be drawn over it.
--
-- tiles.ropes[name] = { rise =, columns =, left =, right = }:
--     columns      they repeat from left to right, each time `rise` rows further down: { row, look, another look, ... }, where a look has
--                  tiles from top to bottom, and `row` is the one of the first of them. New ropes look like the first one, and here and
--                  there like the second one.
--     left, right  what it looks like at poles that it can be tied to: { at = { x, y }, width =, { x, y, tile, tile of the pole }, ... },
--                  all counted from the knot. Without a tile of the pole there's nothing when the rope goes. The first of the columns
--                  would be at `at`, with its row 0 there, and the pole is `width` columns wide, 1 if that isn't given. Instead of tiles
--                  there can be `posts = { tiles }`, those of thin poles that stay as they are: one of them is at the knot.

local terrain = include("terrain")
local openMap = include("map")
local key = terrain.key
local floor, min, max, abs, huge = math.floor, math.min, math.max, math.abs, math.huge

local LEAST = 2 -- columns between two poles
local SELDOM = 5 -- every so many columns can have another look
local NEAR = 3 -- how far from where a pole should be it's looked for

return function(data, pictureOf)
    if not data.ropes then return end
    local kinds, parts = {}, {} -- parts[picture] = { { kind, x, y, its end if it's in one, is that on the left }, ... }
    local function addPart(picture, part)
        parts[picture] = parts[picture] or {}
        table.insert(parts[picture], part)
    end
    for name, kind in pairs(data.ropes) do
        kind.name, kinds[#kinds + 1] = name, kind
        for i, column in ipairs(kind.columns) do
            for _, look in ipairs { (table.unpack or unpack)(column, 2) } do
                for j, tile in ipairs(look) do addPart(pictureOf(tile), { kind, i - 1, column[1] + j - 1 }) end
            end
        end
        for i, side in ipairs { kind.left, kind.right } do
            for _, one in ipairs(side) do
                one.width = one.width or 1
                for _, cell in ipairs(one) do addPart(pictureOf(cell[3]), { kind, cell[1], cell[2], one, i == 1 }) end
                for _, tile in ipairs(one.posts or {}) do
                    one.isPost = one.isPost or {}
                    one.isPost[pictureOf(tile)] = true
                end
            end
        end
    end
    table.sort(kinds, function(a, b) return a.name < b.name end) -- so that everything goes the same way each time

    -- The looks of a rope in column x and the row of their first tile, when the first of its columns can begin at x0, y0.
    local function columnAt(kind, x0, y0, x)
        local i = (x - x0) % #kind.columns
        local column = kind.columns[i + 1]
        return column, y0 + floor((x - x0 - i) / #kind.columns + 0.5) * kind.rise + column[1]
    end
    -- A number for all ropes of a kind that would go on with each other.
    local function lineOf(kind, x0, y0)
        local phase = x0 % #kind.columns
        return (y0 - floor((x0 - phase) / #kind.columns + 0.5) * kind.rise) * #kind.columns + phase
    end
    -- The row of a knot on a pole whose first column is x, or nothing when this rope can't be tied to it there.
    local function knotRow(kind, one, x0, y0, x)
        local far = x + one.at[1] - x0
        if far % #kind.columns == 0 then return y0 + floor(far / #kind.columns + 0.5) * kind.rise - one.at[2] end
    end

    -- Which look of the rope is in a column of the map, or nothing when there's none.
    local function lookAt(map, kind, x0, y0, x)
        local column, row = columnAt(kind, x0, y0, x)
        for i = 2, x >= 0 and x < map.width and #column or 0 do
            local isSame, isSeen = true, false
            for j, tile in ipairs(column[i]) do
                local there = map.peek(x, row + j - 1)
                isSeen = isSeen or there ~= wmOUTOFBOUND
                isSame = isSame and (there == wmOUTOFBOUND or pictureOf(there) == pictureOf(tile))
            end
            if isSame and isSeen then return i end
        end
    end
    -- Is there an end of a rope? With `isNew` it's a place where a rope can be tied: the pole without a knot and nothing else.
    local function isEnd(map, one, x, y, isNew)
        if one.posts then return one.isPost[pictureOf(map.get(x, y))] or false end
        local count = 0
        for _, cell in ipairs(one) do
            local cellX, cellY, tile = x + cell[1], y + cell[2], isNew and (cell[4] or wmEMPTY) or cell[3]
            local there = isNew and map.get(cellX, cellY) or map.peek(cellX, cellY)
            if there ~= wmOUTOFBOUND then
                if pictureOf(there) ~= pictureOf(tile) or isNew and map.ropeAt(cellX, cellY, true) then return false end
                count = count + (cell[4] and 1 or 0)
            end
        end
        return count > 0
    end

    -- A rope with its tiles, { { x, y, tile, tile without a rope, is it on a pole }, ... }. `looks` has its looks by column.
    local function make(map, kind, x0, y0, left, right, looks)
        local rope = { kind = kind, x0 = x0, y0 = y0, left = left, right = right, looks = looks, x1 = left[2], x2 = right[2], y1 = huge, y2 = -1 }
        local function add(x, y, tile, other, isPole)
            if x < 0 or x >= map.width or y < 0 or y >= map.height then return end
            rope[#rope + 1], rope.y1, rope.y2 = { x, y, tile, other, isPole }, min(rope.y1, y), max(rope.y2, y)
        end
        for x = left[2] + left[1].width, right[2] - 1 do
            local column, row = columnAt(kind, x0, y0, x)
            for i, tile in ipairs(column[looks[x]]) do add(x, row + i - 1, tile, wmEMPTY, false) end
        end
        for _, one in ipairs { left, right } do
            for _, cell in ipairs(one[1]) do add(one[2] + cell[1], one[3] + cell[2], cell[3], cell[4] or wmEMPTY, cell[4] ~= nil) end
            local post = one[1].posts and map.get(one[2], one[3])
            if post then add(one[2], one[3], post, post, true) end
        end
        rope.x2 = right[2] + right[1].width - 1
        return rope
    end

    -- The rope in column x of the map that could begin at x0, y0, or nothing when it has no knots on both sides.
    local function read(map, kind, x0, y0, x)
        local looks, x1, x2 = { [x] = lookAt(map, kind, x0, y0, x) }, x, x
        if not looks[x] then return end
        for side = -1, 1, 2 do
            local column = x + side
            local look = lookAt(map, kind, x0, y0, column)
            while look do
                looks[column], x1, x2, column = look, min(x1, column), max(x2, column), column + side
                look = lookAt(map, kind, x0, y0, column)
            end
        end
        local function find(list, isLeft)
            for _, one in ipairs(list) do
                local column = isLeft and x1 - one.width or x2 + 1
                local row = knotRow(kind, one, x0, y0, column)
                if row and isEnd(map, one, column, row) then return { one, column, row } end
            end
        end
        local left, right = find(kind.left, true), find(kind.right, false)
        return left and right and make(map, kind, x0, y0, left, right, looks) or nil
    end

    -- From now on a rope can't be seen on the map.
    local function hide(map, rope)
        map.ropes[#map.ropes + 1] = rope
        for _, cell in ipairs(rope) do
            map.cover(cell[1], cell[2], cell[4])
            cell.rope, map.tied[key(cell[1], cell[2])] = rope, cell
        end
    end
    -- Is everything there as it was without the rope?
    local function isWhole(map, cells)
        for _, cell in ipairs(cells) do if pictureOf(map.get(cell[1], cell[2])) ~= pictureOf(cell[4]) then return false end end
        return true
    end

    local hidden = {}
    function hidden.isPart(tile) return parts[pictureOf(tile)] ~= nil end
    function hidden.look(map, x, y)
        for _, part in ipairs(parts[pictureOf(map.peek(x, y))] or {}) do
            local kind, one = part[1], part[4]
            local x0, y0, column = x - part[2], y - part[3], x
            if one then x0, y0, column = x0 + one.at[1], y0 + one.at[2], part[5] and x0 + one.width or x0 - 1 end
            local rope = read(map, kind, x0, y0, column)
            if rope then return hide(map, rope) end
        end
    end
    function hidden.settle(map)
        for _, rope in ipairs(map.ropes) do
            local isThere = not rope.isGone and isWhole(map, rope)
            for _, cell in ipairs(rope.isSettled and {} or rope) do
                if isThere then map.cover(cell[1], cell[2], cell[3]) end
                map.touched[key(cell[1], cell[2])] = true
            end
            rope.isSettled = true
        end
    end
    function hidden.isInWay(map, x, y)
        local rope = not map.isAllowed and map.ropeAt(x, y)
        return rope and not rope.canGo or false
    end
    function hidden.allow(map, x, y)
        local rope = x and map.ropeAt(x, y)
        if rope then rope.canGo = true end
        map.isAllowed = map.isAllowed or not x
    end

    local ropes = {}

    -- Opens a plane. Its map has a list of ropes that were found yet.
    function ropes.open(plane)
        local map = openMap(plane, hidden)
        map.ropes, map.tied = {}, {} -- tied[key] = the last rope's tile there
        -- The rope in a place, with `isAny` also when it's a knot on a pole.
        function map.ropeAt(x, y, isAny)
            local tile = map.get(x, y)
            local cell = tile ~= wmOUTOFBOUND and map.tied[key(x, y)]
            return cell and not cell.rope.isGone and (isAny or tile == wmEMPTY and not cell[5]) and cell.rope or nil
        end
        return map
    end

    -- Is there nothing in a column where a rope would be?
    local function isFree(map, kind, x0, y0, x)
        local column, row = columnAt(kind, x0, y0, x)
        for y = row, row + #column[2] - 1 do
            local tile = map.get(x, y)
            if tile ~= wmEMPTY and tile ~= wmOUTOFBOUND or map.ropeAt(x, y) then return false end
        end
        return true
    end
    -- Ways to tie ropes of some kinds to two poles that have nothing between them, the best one first: { kind, x0, y0, { end, x, y },
    -- { end, x, y }, price = }. `from` and `to` say where the left and the right knot can be: the first and the last column, and for one of
    -- them also rows. rate(x, y, x2, y2) tells how bad it is when they are there, nothing when they can't be. `poleAt(end, x, y, isLeft)`
    -- does the same for the pole of a knot, when there can be other ones than those on the map.
    function ropes.ways(map, list, from, to, rate, poleAt)
        poleAt = poleAt or function(one, x, y) return isEnd(map, one, x, y, true) and 0 end
        local isLeft, result, lines = to[3] == nil, {}, {} -- lines[kind][number of the line that a rope is on][column] = is nothing there
        local first, second = isLeft and from or to, isLeft and to or from
        local function isClear(kind, x0, y0, x1, x2)
            local number = lineOf(kind, x0, y0)
            lines[kind] = lines[kind] or {}
            local line = lines[kind][number] or {}
            lines[kind][number] = line
            for x = x1, x2 do
                if line[x] == nil then line[x] = isFree(map, kind, x0, y0, x) end
                if not line[x] then return false end
            end
            return true
        end
        local function add(kind, one, x, y, pole)
            local x0, y0 = x + one.at[1], y + one.at[2]
            for _, other in ipairs(isLeft and kind.right or kind.left) do
                local near = isLeft and x + one.width + LEAST or 0
                local last = isLeft and map.width - 1 or x - other.width - LEAST
                for x2 = max(second[1], near), min(second[2], last) do
                    local y2 = knotRow(kind, other, x0, y0, x2)
                    local price = y2 and y2 >= 0 and y2 < map.height and poleAt(other, x2, y2, not isLeft)
                    local own = price and (isLeft and rate(x, y, x2, y2) or not isLeft and rate(x2, y2, x, y))
                    if own and isClear(kind, x0, y0, isLeft and x + one.width or x2 + other.width, (isLeft and x2 or x) - 1) then
                        local left, right = { one, x, y }, { other, x2, y2 }
                        if not isLeft then left, right = right, left end
                        result[#result + 1] = { kind, x0, y0, left, right, price = pole + own + price, index = #result }
                    end
                end
            end
        end
        for _, kind in ipairs(list) do
            for _, one in ipairs(isLeft and kind.left or kind.right) do
                for x = max(0, first[1]), min(first[2], map.width - 1) do
                    for y = max(0, first[3] or 0), min(first[4] or huge, map.height - 1) do
                        local pole = poleAt(one, x, y, isLeft)
                        if pole then add(kind, one, x, y, pole) end
                    end
                end
            end
        end
        table.sort(result, function(a, b) return a.price < b.price or a.price == b.price and a.index < b.index end)
        return result
    end
    -- The first and the last row of a rope in a column between its poles.
    function ropes.rowsAt(way, x)
        local column, row = columnAt(way[1], way[2], way[3], x)
        return row, row + #column[2] - 1
    end
    -- Is there a pole that a rope can be tied to with a knot in this place?
    function ropes.isPole(map, one, x, y) return isEnd(map, one, x, y, true) end
    -- Is everything ready for such a way, and are all other ropes whole?
    function ropes.isReady(map, way)
        local left, right = way[4], way[5]
        for _, rope in ipairs(map.ropes) do if not rope.isGone and not isWhole(map, rope) then return false end end
        for x = left[2] + left[1].width, right[2] - 1 do if not isFree(map, way[1], way[2], way[3], x) then return false end end
        return isEnd(map, left[1], left[2], left[3], true) and isEnd(map, right[1], right[2], right[3], true)
    end
    -- How many rows below the upper end of something tall a knot is at least, nothing when such a rope can't be tied to it.
    local depths = {}
    function ropes.depthOn(tall, one)
        depths[one] = depths[one] or {}
        if depths[one][tall] == nil then
            local rows, found = {}, false
            for _, list in ipairs { tall.top, tall.again, tall.again } do for _, row in ipairs(list) do rows[#rows + 1] = row end end
            for depth = #tall.top + #tall.again - 1, 0, -1 do
                local isSame = one[1] ~= nil
                for _, cell in ipairs(one) do
                    local row = rows[depth + cell[2] + 1]
                    isSame = isSame and (not cell[4] or row and row[cell[1] + 1] and pictureOf(row[cell[1] + 1]) == pictureOf(cell[4]))
                end
                found = isSame and depth or found
            end
            depths[one][tall] = found
        end
        return depths[one][tall] or nil
    end
    -- Puts a rope on the map, when `old` goes away it looks like that one.
    function ropes.add(map, new, old)
        local kind, x0, y0, left, right = new[1], new[2], new[3], new[4], new[5]
        local looks, isSame = {}, old and old.kind == kind and (x0 - old.x0) % #kind.columns == 0
        for x = left[2] + left[1].width, right[2] - 1 do
            local isOther = (x * 7 + lineOf(kind, x0, y0) * 3) % SELDOM == 0
            looks[x] = isSame and old.looks[x] or isOther and 3 or 2
        end
        local rope = make(map, kind, x0, y0, left, right, looks)
        hide(map, rope)
        return rope
    end

    -- When something was moved so many columns and rows away, ropes that were tied to it follow. Returns whether all of them are whole
    -- then. With `canGo` those that can't be just go.
    function ropes.follow(map, dx, dy, canGo)
        for i = 1, #map.ropes do
            local rope = map.ropes[i]
            if not rope.isGone and not isWhole(map, rope) then
                local areas = {}
                for j, side in ipairs { rope.left, rope.right } do
                    local pole = {}
                    for _, cell in ipairs(rope) do
                        local x = cell[1] - side[2]
                        if cell[5] and x >= 0 and x < side[1].width then pole[#pole + 1] = cell end
                    end
                    local isHere = isWhole(map, pole)
                    areas[j] = { side[2] + (isHere and 0 or dx - NEAR), side[2] + (isHere and 0 or dx + NEAR), isHere = isHere,
                        x = side[2] + (isHere and 0 or dx), y = side[3] + (isHere and 0 or dy) }
                end
                rope.isGone = true
                local from, to = areas[1], areas[2]
                local first, last = from.isHere and 2 or 1, to.isHere and 2 or 1 -- the knot that is where it was rather stays there
                local new = not (from.isHere and to.isHere) and ropes.ways(map, { rope.kind }, from, to, function(x, y, x2, y2)
                    return abs(x - from.x) + first * abs(y - from.y) + abs(x2 - to.x) + last * abs(y2 - to.y)
                end)[1]
                if not new and not canGo then return false end
                if new then rope.became = ropes.add(map, new, rope) end
            end
        end
        return true
    end

    ropes.kinds = kinds
    return ropes
end
