-- Finds what stands on the map as one thing: a ladder, a platform, a house, a rock, or a straight edge of a big rock, so that it
-- can be moved, stretched and removed as a whole. Drawing it in another place goes by the same rules as painting, so its ends and
-- everything around are always right. See brush/README.md.

local terrain = include("terrain")
local floor, min, max = math.floor, math.min, math.max
local key, AIR = terrain.key, "."
local LARGEST = 60 -- a rock with more corners in a row is too big to be taken as a whole, only its edges are

return function(tools)
    local lineOf, footOf, isEmpty = tools.lineOf, tools.footOf, tools.isEmpty

    -- Objects like a torch on a wall that have their place on tiles of a structure. Which ones is told by its brush.
    local function findDecorations(found)
        local list, names = {}, found.brush and found.brush.decorations
        if not names or not wmMoveObject or found.edge or not found.place then return list end
        local objects = wmGetObjectsInArea(found.x1 * 64, found.y1 * 64, found.x2 * 64 + 63, found.y2 * 64 + 63)
        for _, object in pairs(objects or {}) do
            local x, y = wmGetObjectParam(object, wmobjPosX), wmGetObjectParam(object, wmobjPosY)
            local tileX, tileY, imageSet = floor(x / 64), floor(y / 64), wmGetObjectImageSet(object)
            local isIn = tileX >= found.x1 and tileX <= found.x2 and tileY >= found.y1 and tileY <= found.y2
            if isIn and (not found.has or found.has(tileX, tileY)) then
                for _, name in ipairs(names) do
                    if imageSet:sub(1, #name) == name then
                        list[#list + 1] = { object = object, x = x, y = y, tileX = tileX, tileY = tileY }
                        break
                    end
                end
            end
        end
        return list
    end

    -- They go with the structure from the place `old` to `new`, or away with it when there's no new one.
    local function moveDecorations(list, old, new)
        -- When it's stretched, what is at an end stays at this end and what is in the middle stays where it was.
        local function shift(at, first, last, newFirst, newLast)
            if at == first or newLast - newFirst == last - first then return newFirst - first end
            return at == last and newLast - last or 0
        end
        for _, one in ipairs(list) do
            local dx = new and shift(one.tileX, old.x1, old.x2, new.x1, new.x2)
            local dy = new and shift(one.tileY, old.y1, old.y2, new.y1, new.y2)
            if not new or one.tileX + dx < new.x1 or one.tileX + dx > new.x2 or one.tileY + dy < new.y1 or one.tileY + dy > new.y2 then
                wmDeleteObject(one.object)
            elseif dx ~= 0 or dy ~= 0 then
                wmMoveObject(one.object, one.x + dx * 64, one.y + dy * 64)
            end
        end
    end

    local function erase(map, x1, y1, x2, y2, belongs)
        local painted = {}
        for y = y1, y2 do
            for x = x1, x2 do
                if not belongs or belongs(x, y) then painted[key(x, y)] = true end
            end
        end
        tools.change(map, {}, painted, true)
        tools.finishLines(map)
    end

    -- Ladders, posts, platforms.
    local function findLine(map, x, y)
        local foot = footOf[map.get(x, y)]
        if foot then y = y - 1 end
        local own = lineOf[map.get(x, y)]
        if not own or foot and own.line ~= foot.line then return end
        local line = own.line
        -- What lies on an edge, like the surface of a river, can be something else where the edge isn't there.
        local corners = tools.model().corners
        local above, below = corners[map.get(x, y - 1)], corners[map.get(x, y + 1)]
        if line.edge and (above and above:sub(3) ~= own.letter:sub(1, 2) or below and below:sub(1, 2) ~= own.letter:sub(3)) then
            return
        end
        local dx, dy = line.dx, line.dy
        local function isSame(i, j)
            local other = lineOf[map.get(i, j)]
            return other and other.line == line
        end
        local x1, y1, x2, y2 = x, y, x, y
        while isSame(x1 - dx, y1 - dy) do x1, y1 = x1 - dx, y1 - dy end
        while isSame(x2 + dx, y2 + dy) do x2, y2 = x2 + dx, y2 + dy end
        local last = footOf[map.get(x2 + dx, y2 + dy)]
        local found = {
            brush = line.brush, x1 = x1, y1 = y1, x2 = x2, y2 = y2, moves = line.spans and "x" or "xy",
            sides = line.spans and "" or line.across and "lr" or "tb",
        }
        if last and last.line == line and line.spans then found.y2 = y2 + 1 end
        function found.remove() erase(map, x1, y1, x2, y2) end
        function found.place(left, top, right, bottom)
            local length, wanted = max(x2 - x1, y2 - y1) + 1, max(1, line.across and right - left + 1 or bottom - top + 1)
            if line.spans then wanted = length end
            local old = {}
            for i = 0, length - 1 do old[i] = map.get(x1 + i * dx, y1 + i * dy) end
            found.remove()
            local at = tools.reader(map)
            local function fits(i, j) return isEmpty(map, i, j) and tools.lineFits(map, at, line, i, j) end
            local shift = 0 -- how far the beginning went from where it was
            if line.spans then
                if not fits(left, y) then return end
                tools.paintLine(map, line, left, y, left, y)
                return left, y
            elseif wanted == length then
                for i = 0, length - 1 do
                    if not fits(left + i * dx, top + i * dy) then return end
                end
            else
                -- It grows from the end that stays, as far as there's room.
                local fromStart = left == x1 and top == y1
                local startX, startY, side = fromStart and x1 or x2, fromStart and y1 or y2, fromStart and 1 or -1
                local count = 0
                while count < wanted and fits(startX + count * side * dx, startY + count * side * dy) do count = count + 1 end
                if count < min(wanted, tools.shortest(line)) then return end
                count = max(count, tools.shortest(line))
                if fromStart then
                    left, top, right, bottom = x1, y1, x1 + (count - 1) * dx, y1 + (count - 1) * dy
                else
                    left, top, right, bottom = x2 - (count - 1) * dx, y2 - (count - 1) * dy, x2, y2
                    shift = length - count
                end
                wanted = count
            end
            tools.paintLine(map, line, left, top, right, bottom)
            -- The middle keeps the tiles that it had.
            for i = 0, wanted - 1 do
                local now, before = lineOf[map.get(left + i * dx, top + i * dy)], lineOf[old[i + shift]]
                if now and before and now.letter == before.letter then
                    local variant = line.variants[now.letter]
                    if variant.isMiddle[map.get(left + i * dx, top + i * dy)] and variant.isMiddle[old[i + shift]] then
                        map.set(left + i * dx, top + i * dy, old[i + shift])
                    end
                end
            end
            return left, top
        end
        return found
    end

    -- Houses, doors and other pictures.
    local function findPicture(map, x, y)
        local cells, stamp, left, top = tools.findStamp(map, x, y)
        if not cells then
            cells, stamp, left, top = { key(x, y) }, tools.windows[map.get(x, y)], x, y
            if not stamp then return end
        end
        local model, brush = tools.model(), stamp.brush or {}
        local found = {
            brush = brush, x1 = left, y1 = top, x2 = left + stamp.width - 1, y2 = top + stamp.height - 1, moves = "xy", sides = "",
        }
        -- The picture as it is on the map, because someone could have changed it a little.
        local copy = { width = stamp.width, height = stamp.height }
        for i, cell in ipairs(stamp) do
            local tile = map.get(left + cell[1], top + cell[2])
            local isOther = tile == wmEMPTY or tile == wmOUTOFBOUND or model.plain[tile]
            copy[i] = { cell[1], cell[2], isOther and cell[3] or tile, own = cell.own }
        end
        local belongs = {}
        for _, k in ipairs(cells) do belongs[k] = true end
        for _, cell in ipairs(copy) do
            if cell.own then belongs[key(left + cell[1], top + cell[2])] = true end
        end
        function found.has(i, j) return belongs[key(i, j)] end
        function found.remove() erase(map, found.x1, found.y1, found.x2, found.y2, found.has) end
        function found.place(newLeft, newTop)
            found.remove()
            local exactX, exactY = tools.findPlace(map, copy, newLeft, newTop, true)
            if exactX then
                newLeft, newTop = exactX, exactY
            elseif not brush.ground or not tools.checkPlace(map, tools.reader(map), copy, newLeft, newTop) then
                return -- only what stands on the ground takes the ground along
            end
            tools.placeStamp(map, copy, newLeft, newTop, not exactX and brush.ground, brush.sink)
            for _, cell in ipairs(stamp) do
                if cell.own then return newLeft + cell[1], newTop + cell[2], newLeft, newTop end
            end
        end
        return found
    end

    -- Spikes at the bottom of a pit. They always reach from wall to wall, so they can only be removed.
    local function findPit(map, x, y)
        local model, at = tools.model(), tools.reader(map)
        for _, row in ipairs({ y + 1, y + 2, y }) do
            local letter = at(x, row)
            local kind = model.floors[letter]
            if not kind then letter = at(x + 1, row) kind = model.floors[letter] end
            if kind and kind.walls and (row ~= y + 2 or kind.tall) then
                local x1 = at(x, row) == letter and x or x + 1
                local x2 = x1
                while at(x1 - 1, row) == letter and x1 > 0 do x1 = x1 - 1 end
                while at(x2 + 1, row) == letter and x2 < map.width do x2 = x2 + 1 end
                local found = { x1 = x1 - 1, y1 = row - (kind.tall and 2 or 1), x2 = x2, y2 = row - 1, moves = "", sides = "" }
                for _, brush in ipairs(tools.brushes) do if brush.pit == letter then found.brush = brush end end
                if y >= found.y1 and y <= found.y2 then
                    function found.remove()
                        local wanted = {}
                        for i = x1, x2 do wanted[key(i, row)] = model.main end
                        -- What reaches down to it goes too.
                        local painted = {}
                        for j = found.y1, found.y2 do
                            for i = found.x1, found.x2 do
                                if not isEmpty(map, i, j) then painted[key(i, j)] = true end
                            end
                        end
                        map.erasing = true
                        tools.change(map, wanted, painted, true)
                        tools.finishLines(map)
                    end
                    return found
                end
            end
        end
    end

    -- The top row of water, or of something else that is flat, in the nearest place where there's no rock above it.
    local function findLevel(map, at, x, y)
        local model, letter, goesOn, level = tools.model(), at(x, y), { [-1] = true, [1] = true }, y
        for far = 0, map.width do
            for side = -1, 1, 2 do
                local column, row = x + far * side, y
                goesOn[side] = goesOn[side] and column >= 0 and column <= map.width and at(column, y) == letter
                if goesOn[side] then
                    while row > 0 and at(column, row - 1) == letter do row = row - 1 end
                    if model.base[at(column, row - 1)] ~= model.main then return row end
                    level = min(level, row)
                end
            end
            if not goesOn[-1] and not goesOn[1] then break end
        end
        return level
    end

    -- Rocks. One that is a rectangle is taken as a whole, others by a straight edge.
    local function findRock(map, x, y)
        local model, at = tools.model(), tools.reader(map)
        local tile = map.get(x, y)
        if tile == wmEMPTY or tile == wmOUTOFBOUND or not model.corners[tile] then return end
        local main, base = model.main, model.base
        local right, bottom = model.single and map.width - 1 or map.width, model.single and map.height - 1 or map.height
        local function solid(i, j) return base[at(max(0, min(right, i)), max(0, min(bottom, j)))] == main end
        local startX, startY
        for n = 1, 4 do
            local i, j = x + tools.AROUND[n][1], y + tools.AROUND[n][2]
            if not startX and solid(i, j) then startX, startY = i, j end
        end
        if not startX then return end
        local brush
        for _, one in ipairs(tools.brushes) do brush = brush or one.fill == main and one end

        -- A rectangle: go to its corner, then check that it's full and nothing sticks out.
        local x1, y1, x2, y2 = startX, startY, startX, startY
        while x1 > 0 and startX - x1 <= LARGEST and solid(x1 - 1, startY) do x1 = x1 - 1 end
        while x2 < right and x2 - x1 <= LARGEST and solid(x2 + 1, startY) do x2 = x2 + 1 end
        while y1 > 0 and startY - y1 <= LARGEST and solid(startX, y1 - 1) do y1 = y1 - 1 end
        while y2 < bottom and y2 - y1 <= LARGEST and solid(startX, y2 + 1) do y2 = y2 + 1 end
        local isWhole = x2 - x1 <= LARGEST and y2 - y1 <= LARGEST and x1 > 0 and y1 > 0 and x2 < right and y2 < bottom
        for j = y1 - 1, y2 + 1 do
            for i = x1 - 1, x2 + 1 do
                if not isWhole then break end
                local inside = i >= x1 and i <= x2 and j >= y1 and j <= y2
                if solid(i, j) ~= inside then isWhole = false end
            end
        end
        if isWhole then
            local found = { brush = brush, x1 = x1 - 1, y1 = y1 - 1, x2 = x2, y2 = y2, moves = "xy", sides = "lrtb" }
            local cover = model.floors[at(x1, y1)] and not model.floors[at(x1, y1)].walls and at(x1, y1)
            local windows = {}
            for j = y1 - 1, y2 do
                for i = x1 - 1, x2 do
                    local own = map.get(i, j)
                    if not model.plain[own] and model.corners[own] and not lineOf[own] and not footOf[own] then
                        windows[#windows + 1] = { i, j, own }
                    end
                end
            end
            -- What is next to the rock takes its place: the air, the wall of a cave, water.
            local function clear(wanted)
                for j = y1, y2 do
                    local left, right = at(x1 - 1, j), at(x2 + 1, j)
                    for i = x1, x2 do
                        local near, other = left, right
                        if i - x1 > x2 - i then near, other = right, left end
                        if not (model.open[near] or model.flat[near]) then near = other end
                        wanted[key(i, j)] = (model.open[near] or model.flat[near]) and near or AIR
                    end
                end
                return wanted
            end
            function found.remove()
                local painted = {}
                for _, one in ipairs(windows) do painted[key(one[1], one[2])] = true end
                tools.change(map, clear({}), painted, true)
                tools.finishLines(map)
            end
            function found.place(newLeft, newTop, newRight, newBottom)
                found.remove()
                at = tools.reader(map)
                local moved = newRight - newLeft == x2 - x1 + 1 and newBottom - newTop == y2 - y1 + 1
                local wanted = {}
                for j = newTop + 1, max(newBottom, newTop + 1) do
                    for i = newLeft + 1, max(newRight, newLeft + 1) do
                        if moved and (solid(i, j) or i < 0 or j < 0 or i > right or j > bottom) then return end
                        wanted[key(i, j)] = cover and j == newTop + 1 and cover or main
                    end
                end
                for j = newTop, newBottom do
                    for i = newLeft, newRight do
                        if not isEmpty(map, i, j) then return end
                    end
                end
                tools.change(map, wanted, {}, false, true)
                -- Windows move together with the rock. When it's stretched, those that still have it all around stay.
                local shiftX, shiftY = moved and newLeft - x1 + 1 or 0, moved and newTop - y1 + 1 or 0
                at = tools.reader(map)
                for _, one in ipairs(windows) do
                    local i, j, fits = one[1] + shiftX, one[2] + shiftY, model.plain[map.get(one[1] + shiftX, one[2] + shiftY)]
                    for n = 1, 4 do
                        local letter = model.corners[one[3]]:sub(n, n)
                        local own = at(i + tools.AROUND[n][1], j + tools.AROUND[n][2])
                        fits = fits and (letter == "?" or base[letter] == base[own])
                    end
                    if fits then map.set(i, j, one[3]) end
                end
                tools.finishLines(map)
                return newLeft + 1, newTop + 1
            end
            return found
        end

        -- An edge: first from above and below, then from the sides.
        local function findEdge(i, j, dx, dy)
            if not solid(i, j) or solid(i + dx, j + dy) then return end
            local alongX, alongY = dx == 0 and 1 or 0, dy == 0 and 1 or 0
            local function goesOn(a, b)
                return a >= 0 and b >= 0 and a <= right and b <= bottom and solid(a, b) and not solid(a + dx, b + dy)
            end
            if not goesOn(i, j) then return end
            local fromX, fromY, toX, toY = i, j, i, j
            while goesOn(fromX - alongX, fromY - alongY) do fromX, fromY = fromX - alongX, fromY - alongY end
            while goesOn(toX + alongX, toY + alongY) do toX, toY = toX + alongX, toY + alongY end
            -- Corner to tiles: an edge between two corners is drawn on the tile between them.
            local found = { brush = brush, sides = "", moves = dx == 0 and "y" or "x", edge = true }
            if dx == 0 then
                found.x1, found.x2 = fromX - 1, toX
                found.y1 = dy < 0 and j - 1 or j
                found.y2 = found.y1
            else
                found.y1, found.y2 = fromY - 1, toY
                found.x1 = dx < 0 and i - 1 or i
                found.x2 = found.x1
            end
            function found.place(newLeft, newTop)
                local far = dx == 0 and (newTop - found.y1) * dy or (newLeft - found.x1) * dx -- positive when the rock grows
                local wanted, painted, levels = {}, {}, {}
                -- What is behind the edge comes after it, but water doesn't go up.
                local function findBack(a, row)
                    local x, y = fromX + a * alongX + dx, fromY + a * alongY + dy
                    local back = at(x, y)
                    if not model.flat[back] then return back end
                    levels[a] = levels[a] or a > 0 and at(x - alongX, y - alongY) == back and levels[a - 1] or findLevel(map, at, x, y)
                    return row < levels[a] and AIR or back
                end
                for step = far > 0 and 1 or 0, far > 0 and far or far + 1, far > 0 and 1 or -1 do
                    for a = 0, max(toX - fromX, toY - fromY) do
                        local cornerX, cornerY = fromX + a * alongX + step * dx, fromY + a * alongY + step * dy
                        if cornerX >= 0 and cornerY >= 0 and cornerX <= right and cornerY <= bottom then
                            wanted[key(cornerX, cornerY)] = far > 0 and main or findBack(a, cornerY)
                            -- What stands in the way goes, as when it's painted over.
                            for n = 1, 4 do painted[key(cornerX - tools.AROUND[n][1], cornerY - tools.AROUND[n][2])] = true end
                        end
                    end
                end
                tools.change(map, wanted, painted, far < 0, true)
                tools.finishLines(map)
                local middle = floor(max(toX - fromX, toY - fromY) / 2)
                if dx == 0 then return fromX + middle, newTop end
                return newLeft, fromY + middle
            end
            return found
        end
        local order = { { 1, 0, -1 }, { 2, 0, -1 }, { 3, 0, -1 }, { 4, 0, -1 }, { 1, 0, 1 }, { 2, 0, 1 }, { 3, 0, 1 }, { 4, 0, 1 },
            { 1, -1, 0 }, { 2, -1, 0 }, { 3, -1, 0 }, { 4, -1, 0 }, { 1, 1, 0 }, { 2, 1, 0 }, { 3, 1, 0 }, { 4, 1, 0 } }
        for _, one in ipairs(order) do
            local i, j = x + tools.AROUND[one[1]][1], y + tools.AROUND[one[1]][2]
            local otherX, otherY = i + one[2], j + one[3]
            -- Both ends of the step have to belong to this tile.
            if otherX >= x and otherX <= x + 1 and otherY >= y and otherY <= y + 1 then
                local found = findEdge(i, j, one[2], one[3])
                if found then return found end
            end
        end
    end

    local function find(map, x, y)
        if map.get(x, y) == wmOUTOFBOUND then return end
        return findPicture(map, x, y) or findLine(map, x, y) or findPit(map, x, y) or findRock(map, x, y)
    end

    local function describe(map, x, y)
        local found = find(map, x, y)
        if not found then return end
        local brush = found.brush or {}
        return found.x1, found.y1, found.x2, found.y2, found.sides, found.moves,
            wmGetLangCode() == "PL" and brush.name_PL or brush.name or "", found.edge or false, x, y
    end

    local result = {}
    -- What stands in this place: x1, y1, x2, y2, sides that can be dragged ("l", "r", "t", "b"), directions in which all of it can
    -- be moved ("x", "y"), its name, true if it's only an edge, and one of its tiles.
    function result.pick(plane, x, y) return describe(tools.open(plane), x, y) end
    -- Draws the structure from this place anew in another one, or removes it when there's no other. Returns what pick would for the
    -- new one. Returns nothing and leaves the map as it is when there's no room.
    function result.reshape(plane, x, y, x1, y1, x2, y2)
        local map = tools.open(plane)
        local found = find(map, x, y)
        if not found then return end
        local attached = findDecorations(found)
        if not x1 then
            if found.remove then
                found.remove()
                moveDecorations(attached)
                tools.close(map)
            end
            return
        end
        local newX, newY, left, top = found.place(x1, y1, x2, y2)
        if not newX then return end
        left, top = left or x1, top or y1
        local width, height = found.x2 - found.x1, found.y2 - found.y1
        local isMoved, isDone = x2 - x1 == width and y2 - y1 == height, false
        tools.close(map, function()
            -- Something else could have come out of it, when there's no floor under a column for example.
            local new = find(map, newX, newY)
            isDone = new and new.brush == found.brush and new.edge == found.edge
            if isDone and isMoved and not new.edge then
                isDone = new.x1 == left and new.y1 == top and new.x2 == left + width and new.y2 == top + height
            end
            if isDone then moveDecorations(attached, found, new) end
            return isDone
        end)
        if isDone then return describe(map, newX, newY) end
    end
    return result
end
