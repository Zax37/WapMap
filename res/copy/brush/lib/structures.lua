-- Finds what stands on the map as one thing: a ladder, a platform, a house, a rock, or a straight edge of a big rock, so that it
-- can be moved, stretched and removed as a whole. Drawing it in another place goes by the same rules as painting, so its ends and
-- everything around are always right. See brush/README.md.

local terrain, selecting, partsOf, islandsOf = include("terrain"), include("selecting"), include("parts"), include("islands")
local floor, min, max = math.floor, math.min, math.max
local key, AIR = terrain.key, "."
local BIG = 24 -- of a rock that has so many tiles in a row or in a column first an edge is selected
local NEAR = 3 -- how far from where they are dropped other tiles look for a place that fits
local OTHER = { name = "Other tiles", name_PL = "Inne kafelki" }

return function(tools)
    local lineOf, footOf, isEmpty = tools.lineOf, tools.footOf, tools.isEmpty
    local parts = tools.things and partsOf(tools, tools.things)
    local findOwn = tools.things and tools.things.find and tools.things.find(tools)

    -- Objects like a torch on a wall that have their place on tiles of a structure. Which ones is told by its brush.
    local function findDecorations(found)
        local list, seen = {}, {}
        local function add(thing)
            local names = thing.brush and thing.brush.decorations
            if not names then return end
            if thing.measure then thing.measure() end
            local x1, y1, x2, y2 = thing.x1, thing.y1, thing.x2, thing.y2
            local has = thing.holds or thing.has
            for _, cell in ipairs(thing.all or {}) do
                x1, y1, x2, y2 = min(x1, cell[1]), min(y1, cell[2]), max(x2, cell[1]), max(y2, cell[2])
            end
            y1 = y1 - (thing.reach or 0)
            local objects = wmGetObjectsInArea(x1 * 64, y1 * 64, x2 * 64 + 63, y2 * 64 + 63)
            for _, object in pairs(objects or {}) do
                local x, y = wmGetObjectParam(object, wmobjPosX), wmGetObjectParam(object, wmobjPosY)
                local tileX, tileY, imageSet = floor(x / 64), floor(y / 64), wmGetObjectImageSet(object)
                local isIn = tileX >= x1 and tileX <= x2 and tileY >= y1 and tileY <= y2
                if isIn and not seen[object] and (not has or has(tileX, tileY)) then
                    for _, name in ipairs(names) do
                        if imageSet:sub(1, #name) == name then
                            list[#list + 1] = { object = object, x = x, y = y, tileX = tileX, tileY = tileY }
                            seen[object] = true
                            break
                        end
                    end
                end
            end
        end
        if not wmMoveObject or found.edge or not found.place then return list end
        add(found)
        for _, guest in ipairs(found.guests or {}) do add(guest.thing) end
        return list
    end

    -- They go with the structure from the place `old` to `new`, or away with it when there's no new one.
    local function moveDecorations(list, old, new)
        -- When it's stretched, what is at an end stays at this end and what is in the middle stays where it was.
        local function shift(at, first, last, newFirst, newLast)
            if at <= first or newLast - newFirst == last - first then return newFirst - first end
            return at >= last and newLast - last or 0
        end
        local function isIn(x, y)
            if new.all then return new.holds(x, y) end
            return x >= new.x1 and x <= new.x2 and y >= new.y1 and y <= new.y2
        end
        local function follow(x, y)
            if old.follow then return old.follow(x, y) end
            local dx, dy = shift(x, old.x1, old.x2, new.x1, new.x2), shift(y, old.y1, old.y2, new.y1, new.y2)
            if isIn(x + dx, y + dy) then return dx, dy end
        end
        for _, one in ipairs(list) do
            local dx, dy
            if new then dx, dy = follow(one.tileX, one.tileY) end
            if not dx then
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
        local model, varied, brush = tools.model(), tools.varied, stamp.brush or {}
        local found = {
            brush = brush, x1 = left, y1 = top, x2 = left + stamp.width - 1, y2 = top + stamp.height - 1, moves = "xy",
            sides = varied and varied.sides(stamp) or "", family = varied and varied.familyOf(stamp), adapts = brush.refit ~= nil,
        }
        -- The picture as it is on the map, because someone could have changed it a little.
        local copy, at = { width = stamp.width, height = stamp.height, brush = stamp.brush, varied = stamp.varied }, tools.reader(map)
        local sink = stamp.varied and 0 or brush.sink -- is its last row in the ground?
        for i, cell in ipairs(stamp) do
            local tile = map.get(left + cell[1], top + cell[2])
            local isOther = tile == wmEMPTY or tile == wmOUTOFBOUND or model.plain[tile]
            copy[i] = { cell[1], cell[2], isOther and cell[3] or tile, own = cell.own }
            if cell[2] == stamp.height - 1 and (model.corners[tile] or "...."):sub(3) ~= ".." then sink = brush.sink end
        end
        local belongs = {}
        for _, k in ipairs(cells) do belongs[k] = true end
        for _, cell in ipairs(copy) do
            if cell.own then belongs[key(left + cell[1], top + cell[2])] = true end
        end
        -- What it stands on: the letter of the rock or of a floor, such as spikes, or nothing when it isn't on the ground.
        local function findBase(at, picture, left, top)
            local row, count, all, kind = top + picture.height + 1 - (sink or 0), 0, 0, nil
            for _, cell in ipairs(picture) do
                if cell.own and cell[2] == picture.height - 1 then
                    all = all + 1
                    local letter = at(left + cell[1], row)
                    if model.base[letter] == model.main then count, kind = count + 1, model.floors[letter] and letter or kind end
                end
            end
            return count * 2 >= all and (kind or model.main) or nil
        end
        local base = brush.ground and findBase(at, copy, left, top)
        function found.has(i, j) return belongs[key(i, j)] end
        function found.remove() erase(map, found.x1, found.y1, found.x2, found.y2, found.has) end
        function found.place(newLeft, newTop, newRight, newBottom)
            local width, height, picture = newRight - newLeft + 1, newBottom - newTop + 1, copy
            local isStretched = width ~= copy.width or height ~= copy.height
            if isStretched then
                local isFromLeft, isFromTop = newLeft ~= found.x1, newTop ~= found.y1
                local shift
                picture, shift = varied.resize(copy, width, height, isFromLeft, isFromTop)
                if not picture or picture.width == copy.width and picture.height == copy.height then return end
                newLeft = isFromLeft and found.x2 - picture.width + 1 or found.x1
                newTop = isFromTop and found.y2 - picture.height + 1 or found.y1
                function found.follow(i, j) return shift(i - found.x1, j - found.y1) end
            end
            found.remove()
            -- A house from the ground doesn't stand in the air or in spikes.
            local now = tools.reader(map)
            local function isRight(i, j) return not base or findBase(now, picture, i, j) == base end
            local exactX, exactY
            if not isStretched then
                exactX, exactY = tools.findPlace(map, picture, newLeft, newTop, true, isRight)
            elseif select(2, tools.checkPlace(map, now, picture, newLeft, newTop)) and isRight(newLeft, newTop) then
                exactX, exactY = newLeft, newTop
            end
            if exactX then
                newLeft, newTop = exactX, exactY
            elseif brush.refit and not isStretched then
                -- It gets the size that it needs there.
                local newX, newY = brush.refit(tools, map, newLeft + floor((picture.width - 1) / 2), newTop, newLeft + floor((picture.width - 1) / 2), newTop)
                if not newX then return end
                local _, _, exactLeft, exactTop = tools.findStamp(map, newX, newY)
                return newX, newY, exactLeft, exactTop
            elseif not base or base ~= brush.ground or not tools.checkPlace(map, now, picture, newLeft, newTop) then
                return -- only what stands on the ground takes the ground along
            end
            tools.placeStamp(map, picture, newLeft, newTop, not exactX and brush.ground, sink)
            for _, cell in ipairs(picture) do
                if cell.own then return newLeft + cell[1], newTop + cell[2], newLeft, newTop end
            end
        end
        return found
    end

    -- Spikes at the bottom of a pit. They always reach from wall to wall, so they can only be removed.
    local function findPit(map, x, y)
        local model, at = tools.model(), tools.reader(map)
        -- Tips of spikes can be in the row above.
        local function isTip(i, j)
            local tile = map.get(i, j)
            return tile ~= wmEMPTY and model.plain[tile] == "...."
        end
        for _, row in ipairs({ y + 1, y + 2, y }) do
            local letter = at(x, row)
            local kind = model.floors[letter]
            if not kind then letter = at(x + 1, row) kind = model.floors[letter] end
            if kind and kind.walls and (row ~= y + 2 or kind.tall or isTip(x, y)) then
                local x1 = at(x, row) == letter and x or x + 1
                local x2 = x1
                while at(x1 - 1, row) == letter and x1 > 0 do x1 = x1 - 1 end
                while at(x2 + 1, row) == letter and x2 < map.width do x2 = x2 + 1 end
                local isTall = kind.tall
                for i = x1 - 1, x2 do isTall = isTall or isTip(i, row - 2) end
                local found = { x1 = x1 - 1, y1 = row - (isTall and 2 or 1), x2 = x2, y2 = row - 1, moves = "", sides = "" }
                for _, brush in ipairs(tools.brushes) do if brush.pit == letter then found.brush = brush end end
                if found.brush and y >= found.y1 and y <= found.y2 then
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

    -- Did any thing go away because of a change, apart from what `isMine`?
    local function hasLoss(map, isMine)
        local before = { get = map.original }
        for k in pairs(map.touched) do
            local x, y = terrain.split(k)
            if not isMine(x, y) and isEmpty(map, x, y) then
                local letter = tools.letter(before, x, y)
                -- Other tiles for a shape of the terrain go when this shape goes.
                local isTerrain = letter == "x" and tools.model().corners[map.original(x, y)] and not tools.findStamp(before, x, y)
                if not isTerrain and not (".#?"):find(letter, 1, true) then return true end
            end
        end
        return false
    end

    -- What a brush with rules of its own can find again. Its function `find(tools, map, x, y)` returns { x1 =, y1 =, x2 =, y2 =,
    -- sides =, moves = }, maybe with functions `remove()` and `draw(left, top, right, bottom)`, which may return one of its new tiles or
    -- false when there's no room. Without them the brush removes it and paints it. `belongs(x, y)` tells what goes with it outside of
    -- this area. When there are more such things in a place, the smallest one goes first.
    local function findPainted(map, x, y)
        local list = {}
        for i, brush in ipairs(tools.brushes) do
            local found = brush.find and brush.find(tools, map, x, y)
            if found then
                found.order = (found.x2 - found.x1 + 1) * (found.y2 - found.y1 + 1) + i / 1000
                found.brush, found.sides, found.moves = brush, found.sides or "", found.moves or ""
                local x1, y1, x2, y2 = found.x1, found.y1, found.x2, found.y2
                local remove, draw = found.remove, found.draw
                function found.remove()
                    map.erasing = true
                    if remove then remove() else brush.place(tools, map, x1, y1, x2, y2, true, true) end
                    map.erasing = nil
                end
                function found.place(left, top, right, bottom)
                    if not draw then
                        found.remove()
                        brush.place(tools, map, left, top, right, bottom, false, true)
                    else
                        local newX, newY = draw(left, top, right, bottom)
                        if newX then return newX, newY end
                        if newX == false then return end
                    end
                    return min(max(x + left - x1, left), right), min(max(y + top - y1, top), bottom)
                end
                function found.check()
                    return not hasLoss(map, function(i, j)
                        return i >= x1 and i <= x2 and j >= y1 and j <= y2 or found.belongs ~= nil and found.belongs(i, j)
                    end)
                end
                list[#list + 1] = found
            end
        end
        table.sort(list, function(a, b) return a.order < b.order end)
        return list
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

    -- Straight edges that are in this place, at most one on each side: first from above and below, then from the sides. Edges of a rock
    -- go first, then those of a wall in the background, water and whatever else is painted. What is behind a rock has no edge there.
    local function findEdges(map, x, y)
        local model, at = tools.model(), tools.reader(map)
        local tile = map.get(x, y)
        if tile == wmEMPTY or tile == wmOUTOFBOUND or not model.corners[tile] then return {} end
        local main, base, right, bottom = model.main, model.base, model.right, model.bottom
        local function material(i, j) return base[at(max(0, min(right, i)), max(0, min(bottom, j)))] end

        local function findEdge(brush, i, j, dx, dy)
            local own = base[brush.fill]
            local isMain = own == main
            local function isEdge(a, b)
                if material(a, b) ~= own then return false end
                local other = material(a + dx, b + dy)
                return other ~= own and (isMain or other ~= main)
            end
            if not isEdge(i, j) then return end
            local alongX, alongY = dx == 0 and 1 or 0, dy == 0 and 1 or 0
            local function goesOn(a, b) return a >= 0 and b >= 0 and a <= right and b <= bottom and isEdge(a, b) end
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
                local far = dx == 0 and (newTop - found.y1) * dy or (newLeft - found.x1) * dx -- positive when it grows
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
                        local isInside = cornerX >= 0 and cornerY >= 0 and cornerX <= right and cornerY <= bottom
                        if isInside and (isMain or material(cornerX, cornerY) ~= main) then
                            wanted[key(cornerX, cornerY)] = far > 0 and brush.fill or findBack(a, cornerY)
                            -- What stands in the way goes, as when it's painted over.
                            for n = 1, isMain and 4 or 0 do painted[key(cornerX - tools.AROUND[n][1], cornerY - tools.AROUND[n][2])] = true end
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

        local list, seen = {}, {}
        local function look(brush)
            if not brush.fill or seen[base[brush.fill]] then return end
            seen[base[brush.fill]] = true
            for _, way in ipairs({ { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } }) do
                for n = 1, 4 do
                    local i, j = x + tools.AROUND[n][1], y + tools.AROUND[n][2]
                    local otherX, otherY = i + way[1], j + way[2]
                    -- Both ends of the step have to belong to this tile.
                    if otherX >= x and otherX <= x + 1 and otherY >= y and otherY <= y + 1 then
                        local found = findEdge(brush, i, j, way[1], way[2])
                        if found then
                            list[#list + 1] = found
                            break
                        end
                    end
                end
            end
        end
        for _, brush in ipairs(tools.brushes) do if brush.fill and base[brush.fill] == main then look(brush) end end
        for _, brush in ipairs(tools.brushes) do look(brush) end
        return list
    end

    local function findThing(map, x, y)
        return findPicture(map, x, y) or parts and parts.find(map, x, y, true) or findLine(map, x, y) or parts and parts.find(map, x, y)
    end
    -- What stands on a rock: a thing that can be selected, or everything that is joined there and has rules of its own.
    local findIsland = islandsOf(tools, function(map, x, y)
        local found, cells = findThing(map, x, y), {}
        if not found and parts then return parts.anything(map, x, y) end
        if not found or found.edge then return end
        if found.all then return found, found.all end
        for j = found.y1, found.y2 do
            for i = found.x1, found.x2 do
                if not found.has or found.has(i, j) then cells[#cells + 1] = { i, j, map.get(i, j) } end
            end
        end
        return found, cells
    end)

    -- A rock as a whole and its edges in this place. The whole goes first, but not when it's big.
    local function findRocks(map, x, y)
        local list, island = findEdges(map, x, y), findIsland(map, x, y)
        if island then
            local isBig = max(island.x2 - island.x1, island.y2 - island.y1) >= BIG
            table.insert(list, isBig and #list + 1 or 1, island)
        end
        return list
    end

    -- Joined tiles that no brush draws, such as a hole in a wall. They can be moved to a place of the same shape and removed.
    local function findOther(map, x, y)
        local function isOther(i, j) return map.get(i, j) ~= wmOUTOFBOUND and not isEmpty(map, i, j) and tools.letter(map, i, j) == "x" end
        if not isOther(x, y) then return end
        local list, seen, at = { { x, y } }, { [key(x, y)] = true }, tools.reader(map)
        local x1, y1, x2, y2 = x, y, x, y
        for _, cell in ipairs(list) do -- it grows on the way
            cell[3], cell[4] = map.get(cell[1], cell[2]), tools.cornersOf(at, cell[1], cell[2])
            for _, step in ipairs({ { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) do
                local i, j = cell[1] + step[1], cell[2] + step[2]
                if not seen[key(i, j)] and isOther(i, j) then
                    seen[key(i, j)] = true
                    list[#list + 1] = { i, j }
                    x1, y1, x2, y2 = min(x1, i), min(y1, j), max(x2, i), max(y2, j)
                    if x2 - x1 >= BIG or y2 - y1 >= BIG then return end
                end
            end
        end
        local found = { brush = OTHER, x1 = x1, y1 = y1, x2 = x2, y2 = y2, sides = "", moves = "xy" }
        function found.has(i, j) return seen[key(i, j)] == true end
        function found.remove() erase(map, x1, y1, x2, y2, found.has) end
        function found.place(left, top)
            found.remove()
            local now, best, bestX, bestY = tools.reader(map), nil, nil, nil
            local function fits(dx, dy)
                for _, cell in ipairs(list) do
                    local i, j = cell[1] + dx, cell[2] + dy
                    if not isEmpty(map, i, j) or tools.cornersOf(now, i, j) ~= cell[4] then return false end
                end
                return true
            end
            for dy = -NEAR, NEAR do
                for dx = -NEAR, NEAR do
                    local far = math.abs(dx) + math.abs(dy)
                    if (not best or far < best) and fits(left - x1 + dx, top - y1 + dy) then best, bestX, bestY = far, left + dx, top + dy end
                end
            end
            if not best then return end
            for _, cell in ipairs(list) do map.set(cell[1] + bestX - x1, cell[2] + bestY - y1, cell[3]) end
            tools.finishLines(map)
            return x + bestX - x1, y + bestY - y1, bestX, bestY
        end
        function found.check() return not hasLoss(map, found.has) end
        return found
    end

    -- What is in a place. There can be more: a ladder, the rock behind it and an edge of this rock. `level` says which one, 0 is what
    -- stands in front; after the last one comes the first one again.
    local function find(map, x, y, level)
        if map.get(x, y) == wmOUTOFBOUND then return end
        level = level or 0
        local count = 0
        for _, look in ipairs(findOwn and { findOwn } or { findThing, findPainted, findPit, findRocks, findOther }) do
            local found = look(map, x, y)
            for _, one in ipairs((look == findRocks or look == findOwn or look == findPainted) and found or { found }) do
                if count == level then
                    one.level = level
                    return one
                end
                count = count + 1
            end
        end
        if count > 0 then return find(map, x, y, level % count) end
    end

    return selecting({
        open = tools.open, close = tools.close,
        attach = function(found)
            local list = findDecorations(found)
            return function(new) moveDecorations(list, found, new) end
        end,
    }, find)
end
