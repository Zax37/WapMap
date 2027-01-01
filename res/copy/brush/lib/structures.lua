-- Finds what stands on the map as one thing: a ladder, a platform, a house, a rock, or a straight edge of a big rock, so that it
-- can be moved, stretched and removed as a whole. Drawing it in another place goes by the same rules as painting, so its ends and
-- everything around are always right. See brush/README.md.

local terrain, selecting, partsOf, islandsOf = include("terrain"), include("selecting"), include("parts"), include("islands")
local scenery = include("scenery") -- from the game's directory: which objects don't stand on what is under them
local floor, min, max, abs = math.floor, math.min, math.max, math.abs
local key, AIR = terrain.key, "."
local BIG = 24 -- of a rock that has so many tiles in a row or in a column first an edge is selected
local NEAR = 3 -- how far from where they are dropped other tiles look for a place that fits
local OTHER = { name = "Other tiles", name_PL = "Inne kafelki" }
local REACH = 2 -- how high over an edge objects from `decorations` of its brush stand
local OVER, HIGHEST = 3, 8 -- how high over a structure objects go along with it, and those next to them in the same row or arc
local NEXT = 96 -- pixels between two objects of a row
local NEARBY = 8 -- how far from a structure `prepare` of `things` looks before it changes
local PIECE = 144 -- pixels between two pieces of a trunk

return function(tools)
    local lineOf, footOf, isEmpty, isInWall = tools.lineOf, tools.footOf, tools.isEmpty, tools.isInWall
    local parts = tools.things and partsOf(tools, tools.things)
    local findOwn = tools.things and tools.things.find and tools.things.find(tools)

    -- Can something stand on this tile of a structure?
    local function isGround(map, found, x, y)
        local tile, isMine = map.get(x, y), found.bears or found.has
        if tile ~= wmFILLED and (tile < 0 or not wmCanStandOn(tile)) then return false end
        if isMine then if isMine(x, y) then return true end
        elseif x >= found.x1 and x <= found.x2 and y >= found.y1 and y <= found.y2 then return true end
        for _, guest in ipairs(found.guests or {}) do if guest.isPart[key(x, y)] then return true end end
        return false
    end

    local function isOneOf(object, names)
        local logic = wmGetObjectLogic(object)
        for _, name in ipairs(names) do if logic:find(name, 1, true) then return true end end
        return false
    end

    -- Whatever else stands on a structure or hangs over it goes along too: enemies, crates, coins. Those higher up only do when they
    -- are in one row or arc with others of the same kind. Other platforms and what is over them stay.
    local function findRiders(map, found, list, seen)
        if not wmCanStandOn or found.edge and not found.bears then return end
        -- The row of the structure's tile on which an object from this place stands, if nothing else is between them.
        local function findSupport(x, y)
            for row = y, y + HIGHEST do
                local tile = map.get(x, row)
                if tile == wmFILLED or tile >= 0 and wmCanStandOn(tile) then return isGround(map, found, x, row) and row or nil end
            end
        end
        local x1, y1, x2, y2 = found.x1, found.y1, found.x2, found.y2
        local function widen(cells)
            for _, cell in ipairs(cells) do
                x1, y1, x2, y2 = min(x1, cell[1]), min(y1, cell[2]), max(x2, cell[1]), max(y2, cell[2])
            end
        end
        widen(found.all or {})
        for _, guest in ipairs(found.guests or {}) do widen(guest.cells) end
        local riders, others, platforms = {}, {}, {}
        local objects = wmGetObjectsInArea((x1 - 1) * 64, (y1 - HIGHEST) * 64, x2 * 64 + 127, y2 * 64 + 63) or {}
        for _, object in pairs(objects) do
            if isOneOf(object, scenery.platforms) then
                platforms[object] = { x = wmGetObjectParam(object, wmobjPosX), y = wmGetObjectParam(object, wmobjPosY) }
            end
        end
        -- Is there another platform between this place and the row of the ground?
        local function isOverPlatform(x, y, row)
            for _, one in pairs(platforms) do
                if abs(one.x - x) <= 64 and one.y > y and one.y < (row + 1) * 64 then return true end
            end
            return false
        end
        for _, object in pairs(objects) do
            local x, y = wmGetObjectParam(object, wmobjPosX), wmGetObjectParam(object, wmobjPosY)
            local tileX, tileY = floor(x / 64), floor(y / 64)
            local row, name = not seen[object] and not platforms[object] and findSupport(tileX, tileY), wmGetObjectImageSet(object)
            if row and not isOverPlatform(x, y, row) and not tools.isOfTile(map, name, x, y) then
                local one = { object = object, x = x, y = y, tileX = tileX, tileY = row, rides = true, name = name }
                local target, far = nil, row - tileY
                if isOneOf(object, scenery.pictures) then
                    target = far <= 1 and riders or {}
                else
                    target = far <= OVER and riders or others
                end
                target[#target + 1] = one
            end
        end
        for _, one in ipairs(riders) do -- it grows on the way
            list[#list + 1] = one
            for i = #others, 1, -1 do
                local other = others[i]
                if other.name == one.name and abs(other.x - one.x) <= NEXT and abs(other.y - one.y) <= NEXT then
                    riders[#riders + 1] = table.remove(others, i)
                end
            end
        end
    end

    -- Trunks that are made of objects: the lowest piece is right over a tile of the structure, the others are over each other.
    local function findStacks(map, found, list, seen)
        local function isMine(x, y)
            for _, guest in ipairs(found.guests or {}) do if guest.isPart[key(x, y)] then return true end end
            return not found.edge and found.has ~= nil and found.has(x, y)
        end
        local function look(x1, y1, x2, y2, below)
            for _, object in pairs(wmGetObjectsInArea(x1, y1, x2, y2) or {}) do
                local x, y, name = wmGetObjectParam(object, wmobjPosX), wmGetObjectParam(object, wmobjPosY), wmGetObjectImageSet(object)
                local tileX, tileY = floor(x / 64), floor(y / 64) + 1
                local isPiece = false
                for _, start in ipairs(scenery.stacks) do isPiece = isPiece or name:sub(1, #start) == start end
                if isPiece and not seen[object] and (below or isMine(tileX, tileY)) and not tools.isOfTile(map, name, x, y) then
                    seen[object] = true
                    list[#list + 1] = { object = object, x = x, y = y, tileX = below and below.tileX or tileX, tileY = below and below.tileY or tileY }
                    look(x - 64, y - PIECE, x + 64, y - 1, list[#list])
                end
            end
        end
        local x1, y1, x2, y2 = found.x1, found.y1, found.x2, found.y2
        for _, guest in ipairs(found.guests or {}) do
            for _, cell in ipairs(guest.cells) do x1, y1, x2, y2 = min(x1, cell[1]), min(y1, cell[2]), max(x2, cell[1]), max(y2, cell[2]) end
        end
        look(x1 * 64, y1 * 64 - 64, x2 * 64 + 63, y2 * 64 - 1)
    end

    -- Objects that go along with a structure. Those like a torch on a wall have their place on its tiles and go away with them, too;
    -- which ones is told by its brush.
    local function findObjects(found, map)
        local list, seen = {}, {}
        local function add(thing)
            local names = thing.brush and thing.brush.decorations
            if not names then return end
            if thing.measure and not thing.edge then thing.measure() end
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
        if found.edge and found.measure then found.measure() end
        if not wmMoveObject or not found.place or found.edge and not found.guests then return list end
        add(found)
        for _, guest in ipairs(found.guests or {}) do
            for _, thing in ipairs(guest.things) do add(thing) end
        end
        findStacks(map, found, list, seen)
        findRiders(map, found, list, seen)
        return list
    end

    -- They go with the structure from the place `old` to `new`, or away with it when there's no new one.
    local function moveObjects(map, list, old, new)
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
        -- Where the tile that something stands on has gone. When a tree gets higher at its foot, all of its branches go up.
        local function followGround(x, y)
            if old.follow then return old.follow(x, y) end
            local dx, dy = shift(x, old.x1, old.x2, new.x1, new.x2), shift(y, old.y1, old.y2, new.y1, new.y2)
            for _, way in ipairs({ { dx, dy }, { new.x1 - old.x1, new.y1 - old.y1 }, { new.x2 - old.x2, new.y2 - old.y2 } }) do
                if isGround(map, new, x + way[1], y + way[2]) then return way[1], way[2] end
            end
        end
        for _, one in ipairs(list) do
            local dx, dy
            if new then dx, dy = (one.rides and followGround or follow)(one.tileX, one.tileY) end
            if not dx then
                if not one.rides then wmDeleteObject(one.object) end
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
        -- Ladders that stand on a platform or hang from it get longer or shorter when it goes up or down, as long as their other end is
        -- on the same side of it. Returns nothing when there's no room, otherwise functions that make them shorter and longer.
        local function findHeld(left, right, row)
            local list = {}
            for i = max(x1, left), row ~= y1 and min(x2, right) or -1 do
                for side = -1, 1, 2 do
                    local own = lineOf[map.get(i, y1 + side)]
                    if own and own.line.dx == 0 and not own.line.spans and not isInWall(map, i, y1 + side) then
                        local thing = findLine(map, i, y1 + side)
                        local from, to = thing.y1, thing.y2
                        if side < 0 then to = row - 1 else from = row + 1 end
                        if side < 0 and row >= from or side > 0 and row <= to then
                            if to - from + 1 < tools.shortest(own.line) then return end
                            local at = tools.reader(map)
                            for j = from, to do
                                local isOwn = j >= thing.y1 and j <= thing.y2 or j == y1
                                if not isOwn and not (isEmpty(map, i, j) and tools.lineFits(map, at, own.line, i, j)) then return end
                            end
                            list[#list + 1] = { line = own.line, x = i, from = from, to = to, y1 = thing.y1, y2 = thing.y2 }
                        end
                    end
                end
            end
            return function()
                for _, one in ipairs(list) do
                    if one.from > one.y1 then erase(map, one.x, one.y1, one.x, one.from - 1) end
                    if one.to < one.y2 then erase(map, one.x, one.to + 1, one.x, one.y2) end
                end
            end, function()
                for _, one in ipairs(list) do
                    if one.from < one.y1 then tools.paintLine(map, one.line, one.x, one.from, one.x, one.y1) end
                    if one.to > one.y2 then tools.paintLine(map, one.line, one.x, one.y2, one.x, one.to) end
                end
            end
        end
        function found.place(left, top, right, bottom)
            local length, wanted = max(x2 - x1, y2 - y1) + 1, max(1, line.across and right - left + 1 or bottom - top + 1)
            if line.spans then wanted = length end
            local old = {}
            for i = 0, length - 1 do old[i] = map.get(x1 + i * dx, y1 + i * dy) end
            local shorten, lengthen = nil, nil
            if line.across and not line.edge and dy == 0 then
                shorten, lengthen = findHeld(left, right, top)
                if not shorten then return end
            end
            found.remove()
            if shorten then shorten() end
            local at, tips = tools.reader(map), tools.model().tips
            local function fits(i, j)
                return isEmpty(map, i, j) and tools.lineFits(map, at, line, i, j) and not (line.across and tips[map.get(i, j)])
            end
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
            if lengthen then lengthen() end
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
            sides = varied and varied.sides(stamp) or "", family = varied and varied.familyOf(stamp), adapts = (brush.refit or brush.adapt) ~= nil,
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
                local shift, own, ownLeft, ownTop
                if brush.resize then own, ownLeft, ownTop = brush.resize(tools, map, copy, found.x1, found.y1, newLeft, newTop, newRight, newBottom) end
                if own == false then return end
                if own then
                    picture, newLeft, newTop = own, ownLeft, ownTop
                else
                    picture, shift = varied.resize(copy, width, height, isFromLeft, isFromTop)
                end
                if not picture or picture.width == copy.width and picture.height == copy.height then return end
                if shift then
                    newLeft = isFromLeft and found.x2 - picture.width + 1 or found.x1
                    newTop = isFromTop and found.y2 - picture.height + 1 or found.y1
                    function found.follow(i, j) return shift(i - found.x1, j - found.y1) end
                end
            end
            found.remove()
            if brush.adapt and not isStretched then picture = brush.adapt(tools, map, copy, newLeft, newTop) end
            -- A house from the ground doesn't stand in the air or in spikes. A hill takes its grass along.
            local now, grass = tools.reader(map), base == brush.ground and model.floors[base] and base
            local function isRight(i, j)
                if grass then return tools.canStand(map, brush, picture, i, j) end
                return not base or findBase(now, picture, i, j) == base
            end
            local exactX, exactY
            if not isStretched then
                exactX, exactY = tools.findPlace(map, picture, newLeft, newTop, true, isRight)
                if exactX and brush.adapt and (exactX ~= newLeft or exactY ~= newTop) then
                    picture = brush.adapt(tools, map, copy, exactX, exactY)
                    if not select(2, tools.checkPlace(map, now, picture, exactX, exactY)) then return end
                end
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
            tools.placeStamp(map, picture, newLeft, newTop, grass or not exactX and brush.ground, sink)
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
        for _, row in ipairs({ y + 1, y + 2, y, y - 1 }) do -- in the last two it has to be deep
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
                local found = { x1 = x1 - 1, y1 = row - (isTall and 2 or 1), x2 = x2, y2 = row - 2 + (kind.depth or 1), moves = "", sides = "" }
                for _, brush in ipairs(tools.brushes) do if brush.pit == letter then found.brush = brush end end
                if found.brush and y >= found.y1 and y <= found.y2 then
                    function found.remove()
                        local wanted = {}
                        for i = x1, x2 do wanted[key(i, row)] = model.main end
                        -- Unusual ends of spikes go too, but a house that stands in them comes to the ground.
                        local painted = {}
                        for j = found.y1, row - 1 do
                            for i = found.x1, found.x2 do
                                if tools.letter(map, i, j) == "x" and not tools.findStamp(map, i, j) then painted[key(i, j)] = true end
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
                -- Other tiles for a shape of the terrain go when this shape goes.
                if not (".#?"):find(tools.letter(before, x, y), 1, true) and not tools.isVariant(before, x, y)
                    and not isInWall(before, x, y) then
                    return true
                end
            end
        end
        return false
    end

    -- What a brush with rules of its own can find again. Its function `find(tools, map, x, y)` returns { x1 =, y1 =, x2 =, y2 =,
    -- sides =, moves = }, maybe with functions `remove()` and `draw(left, top, right, bottom)`, which may return one of its new tiles or
    -- false when there's no room. Without them the brush removes it and paints it. `belongs(x, y)` tells what goes with it outside of
    -- this area, `has(x, y)` what is a part of it when that isn't everything in this area. When there are more such things in a place,
    -- the smallest one goes first. What `stays`, like a waterfall, doesn't go up with the ground, but gets shorter.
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

    local findIsland, findGuests -- see below

    -- Straight edges that are in this place, at most one on each side: first from above and below, then from the sides. Edges of a rock
    -- go first, then those of a wall in the background, water and whatever else is painted. What is behind a rock has no edge there.
    -- When an edge of a rock goes up or down, everything that stands on it or hangs from it goes along, and lines that something else
    -- holds too get longer or shorter.
    local function findEdges(map, x, y)
        local model, at = tools.model(), tools.reader(map)
        local tile = map.get(x, y)
        if tile == wmEMPTY or tile == wmOUTOFBOUND or not model.corners[tile] then return {} end
        local main, base, right, bottom = model.main, model.base, model.right, model.bottom
        local function material(i, j) return base[at(max(0, min(right, i)), max(0, min(bottom, j)))] end

        -- Can something go there when the ground does?
        local function isFree(map, i, j) return isEmpty(map, i, j) or isInWall(map, i, j) or tools.isVariant(map, i, j) end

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
            -- A street goes on over a sewer.
            local cover = isMain and dy < 0 and at(i, j - 1) == model.cover and at(i, j - 2) == AIR and model.cover
            local function isStreet(a, b) return cover and at(a, b) == cover and at(a, b - 1) == cover and at(a, b - 2) == AIR end
            local function goesOn(a, b) return a >= 0 and b >= 0 and a <= right and b <= bottom and (isEdge(a, b) or isStreet(a, b)) end
            if not goesOn(i, j) then return end
            local fromX, fromY, toX, toY = i, j, i, j
            while goesOn(fromX - alongX, fromY - alongY) do fromX, fromY = fromX - alongX, fromY - alongY end
            while goesOn(toX + alongX, toY + alongY) do toX, toY = toX + alongX, toY + alongY end
            -- The place where it can be found again.
            local middle, half = nil, floor((toX - fromX + toY - fromY) / 2)
            for a = 0, toX - fromX + toY - fromY do
                if isEdge(fromX + a * alongX, fromY + a * alongY) and (not middle or abs(a - half) < abs(middle - half)) then middle = a end
            end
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
            local far, guests, held, lines, isLoad, isNew = 0, {}, {}, {}, {}, {}
            function found.measure()
                if not isMain or dx ~= 0 then return end
                local strip, isLine = {}, {}
                for i = found.x1, found.x2 do strip[key(i, found.y1)] = true end
                for i = found.x1, found.x2 do
                    for _, j in ipairs(cover and { found.y1 + dy, found.y1 + 2 * dy, found.y1 } or { found.y1 + dy }) do
                        local own = not isLine[key(i, j)] and lineOf[map.get(i, j)]
                        if own and own.line.dy == 1 and not isInWall(map, i, j) then
                            local thing = findLine(map, i, j)
                            lines[#lines + 1] = thing
                            thing.line, thing.hangs = own.line, j == found.y1 -- from a street
                            thing.surface = j == found.y1 + 2 * dy and found.y1 + dy or found.y1 -- the row on which it stands
                            for row = min(thing.y1, found.y1), max(thing.y2, found.y1) do isLine[key(i, row)] = true end
                        end
                    end
                end
                local others
                guests, others = findGuests(map, at, strip, fromX, fromY, toX, toY, function(i, j)
                    return isLine[key(i, j)] or isInWall(map, i, j)
                end, true)
                found.guests, found.reach = guests, REACH
                for _, guest in ipairs(guests) do
                    for k in pairs(guest.isPart) do isLoad[k] = true end
                end
                -- What something else holds too is drawn anew in its place, because some of it may depend on the ground.
                for _, one in ipairs(others) do
                    for k in pairs(one.isPart) do isLoad[k] = true end
                    held[#held + 1] = one.thing
                end
            end
            function found.follow() return dx * far, dy * far end
            -- Is it the ground of something that stands on this tile?
            if isMain and dy < 0 then
                function found.bears(i, j) return i >= found.x1 and i <= found.x2 and j >= found.y1 - (cover and 1 or 0) and j <= found.y1 + 1 end
            end
            -- All of it has to be there then, nothing else may go away, and the terrain only changes near this edge and around what is
            -- drawn anew.
            function found.check()
                for k, letter in pairs(isNew) do
                    if tools.letter(map, terrain.split(k)) ~= letter then return false end
                end
                local x1, y1, x2, y2 = found.x1, found.y1, found.x2, found.y2
                if dx == 0 then y1, y2 = min(y1, y1 + dy * far), max(y2, y2 + dy * far) else x1, x2 = min(x1, x1 + dx * far), max(x2, x2 + dx * far) end
                local zones = { { x1 - 2 - abs(dx), y1 - 2 - abs(dy), x2 + 2 + abs(dx), y2 + 2 + abs(dy) } }
                for _, one in ipairs(held) do zones[#zones + 1] = { one.x1 - 2, one.y1 - 2, one.x2 + 2, one.y2 + 2 } end
                local before, now, corners = tools.reader({ get = map.original }), tools.reader(map), model.corners
                for k in pairs(map.touched) do
                    local i, j = terrain.split(k)
                    local old, new = map.original(i, j), map.get(i, j)
                    local isNear = old == new
                    -- When a rock changes, other things keep what is behind them.
                    local isThing = isMain and not isLoad[k] and not (".#?|x"):find(tools.letter({ get = map.original }, i, j), 1, true)
                    if isThing and (corners[old] or "....") ~= (corners[new] or "....") then return false end
                    for _, zone in ipairs(zones) do isNear = isNear or i >= zone[1] and j >= zone[2] and i <= zone[3] and j <= zone[4] end
                    if not isNear and tools.cornersOf(before, i, j) ~= tools.cornersOf(now, i, j) then return false end
                    -- Spikes over a cave stay when its ceiling goes up.
                    if dy > 0 and model.floors[before(i, j)] and before(i, j) ~= now(i, j) then return false end
                end
                -- What is left of a rock can be too thin to stay. Only the ends of the edge may look different then.
                local last, isLeft = max(toX - fromX, toY - fromY), false
                for a = 0, isMain and far < 0 and last or -1 do
                    local isThere = base[now(fromX + a * alongX + far * dx, fromY + a * alongY + far * dy)] == main
                    if not isThere and a > 0 and a < last then return false end
                    isLeft = isLeft or isThere
                end
                if isMain and far < 0 and not isLeft then return false end
                return not hasLoss(map, function(i, j) return isLoad[key(i, j)] end)
            end
            function found.place(newLeft, newTop)
                far = dx == 0 and (newTop - found.y1) * dy or (newLeft - found.x1) * dx -- positive when it grows
                -- It can't go through a rock to its other side.
                for a = 0, isMain and far < 0 and max(toX - fromX, toY - fromY) or -1 do
                    local x, y = fromX + a * alongX, fromY + a * alongY
                    if material(x, y) == main and material(x + far * dx, y + far * dy) ~= main then return end
                end
                local wanted, painted, levels = {}, {}, {}
                local tiles, longer, isTaken = {}, {}, {}
                -- Ladders and columns have another length then, unless the other end goes along too.
                for _, one in ipairs(lines) do
                    local i, j = one.x1, dy < 0 and one.y1 or one.y2
                    local isJoined, last = false, one.surface + dy * far
                    for _, guest in ipairs(guests) do isJoined = isJoined or not one.hangs and guest.isPart[key(i, j + dy)] end
                    if one.hangs then
                        if one.y2 < one.y1 - far then return end
                        if far > 0 then longer[#longer + 1] = { one.line, i, one.y1 - far, one.y1 - 1 } end
                    elseif isJoined then
                        for row = one.y1, one.y2 do tiles[#tiles + 1] = { i, row + dy * far, map.get(i, row), from = { i, row } } end
                    elseif one.y2 - one.y1 < far then
                        return
                    elseif one.line.spans then
                        longer[#longer + 1] = { one.line, i, j, j }
                    elseif far < 0 then
                        longer[#longer + 1] = { one.line, i, min(one.surface, last + dy), max(one.surface, last + dy) }
                    end
                    isNew[key(i, one.hangs and one.y1 - far or last + dy)] = "|"
                    for row = one.y1, one.y2 do
                        isLoad[key(i, row)] = isJoined or one.line.spans or row * -dy >= last * -dy
                        if one.hangs then isLoad[key(i, row)] = row < one.y1 - far end
                        if isLoad[key(i, row)] then painted[key(i, row)] = true end
                    end
                end
                -- Where this load goes. There has to be room for it.
                for _, guest in ipairs(guests) do
                    for _, cell in ipairs(guest.cells) do
                        local k = key(cell[1], cell[2]) -- a tile can belong to two pictures
                        if not isTaken[k] then tiles[#tiles + 1] = { cell[1], cell[2] + dy * far, cell[3], from = cell } end
                        isTaken[k] = true
                    end
                end
                for _, cell in ipairs(tiles) do
                    local i, j, from = cell[1], cell[2], cell.from
                    local k = key(i, j)
                    if map.get(i, j) == wmOUTOFBOUND or not isLoad[k] and not isFree(map, i, j) then return end
                    isNew[k], cell.corners = tools.letter(map, from[1], from[2]), model.corners[cell[3]] or tools.cornersOf(at, from[1], from[2])
                    painted[key(from[1], from[2])] = true
                end
                for _, thing in ipairs(held) do
                    if not thing.place or not thing.remove then return end
                    thing.remove()
                end
                -- Tiles of the edge keep their look.
                for i = found.x1, isMain and dx == 0 and found.x2 or found.x1 - 1 do
                    local tile = map.get(i, found.y1)
                    if isEmpty(map, i, found.y1) and tile ~= wmEMPTY then tiles[#tiles + 1] = { i, found.y1 + dy * far, tile, isEdge = true } end
                end
                -- What is behind the edge comes after it, but water doesn't go up.
                local function findBack(a, row)
                    local x, y = fromX + a * alongX + dx, fromY + a * alongY + dy
                    local back = at(x, y)
                    if not model.flat[back] then return back end
                    levels[a] = levels[a] or a > 0 and at(x - alongX, y - alongY) == back and levels[a - 1] or findLevel(map, at, x, y)
                    return row < levels[a] and AIR or back
                end
                local function change(a, step, letter)
                    local cornerX, cornerY = fromX + a * alongX + step * dx, fromY + a * alongY + step * dy
                    local isInside = cornerX >= 0 and cornerY >= 0 and cornerX <= right and cornerY <= bottom
                    if not isInside or not isMain and material(cornerX, cornerY) == main then return end
                    wanted[key(cornerX, cornerY)] = letter or findBack(a, cornerY)
                    for n = 1, isMain and 4 or 0 do painted[key(cornerX - tools.AROUND[n][1], cornerY - tools.AROUND[n][2])] = true end
                end
                for a = 0, max(toX - fromX, toY - fromY) do
                    -- Spikes stay on the bottom of their pit.
                    local own = at(fromX + a * alongX, fromY + a * alongY)
                    local isFloor = dy < 0 and model.floors[own] ~= nil and far ~= 0
                    local isHollow = base[own] ~= base[brush.fill] -- a street over a sewer
                    if isHollow and base[at(fromX + a, fromY - min(0, far))] ~= main and at(fromX + a, fromY - min(0, far)) ~= own then return end
                    -- What is at the end of a side goes on, like the grass above.
                    local fill = (isHollow or isMain and dx ~= 0) and own or brush.fill
                    for step = isFloor and 0 or 1, far do change(a, step, fill) end
                    for step = 0, far + 1, -1 do change(a, step) end
                    if isFloor then change(a, far, own) end
                end
                -- When a wall goes back, spikes at its foot go on to its new place.
                local foot = isMain and dx ~= 0 and at(fromX + dx, toY + 1)
                if model.floors[foot] then
                    for step = 0, far + 1, -1 do
                        local cornerX = fromX + step * dx
                        if base[at(cornerX, toY + 1)] == main then wanted[key(cornerX, toY + 1)] = foot end
                    end
                end
                -- What covers the edge and is only one corner high everywhere, like a pavement, goes along too. When it comes to the
                -- top of a wall at its end, it covers the wall.
                local function isThin(x)
                    local letter = at(x, fromY + dy)
                    for side = -1, 1, 2 do
                        local i = x
                        while at(i, fromY + dy) == letter and i >= 0 and i <= right do
                            if at(i, fromY + 2 * dy) ~= AIR then return false end
                            i = i + side
                        end
                    end
                    return true
                end
                local hasCover = false
                for a = 0, isMain and dx == 0 and far ~= 0 and toX - fromX or -1 do
                    local cover, row = at(fromX + a, fromY + dy), fromY + (far + 1) * dy
                    local isCover = model.open[cover] and cover ~= AIR
                    if isCover and not isThin(fromX + a) then
                        -- Under a rock a wall is always as wide as the rock, so a bit of it stays in sight when the rock comes lower,
                        -- also around its corners.
                        for x = fromX + a - (a == 0 and 1 or 0), fromX + a + (a == toX - fromX and 1 or 0) do
                            local isCorner = x < fromX or x > toX
                            if dy > 0 and far > 0 and (not isCorner or at(x, fromY) == cover and at(x, fromY + 1) == cover) then
                                hasCover = true
                                for j = isCorner and fromY + 2 or row, row do
                                    if at(x, j) == AIR then wanted[key(x, j)] = cover end
                                end
                            end
                        end
                    elseif isCover then
                        hasCover = true
                        for step = far + 1, 1 do wanted[key(fromX + a, fromY + step * dy)] = AIR end
                        wanted[key(fromX + a, row)] = cover
                        for side = a == 0 and -1 or 1, a == toX - fromX and 1 or -1, 2 do
                            local other = fromX + a + side
                            if base[at(other, row)] == main and at(other, row + dy) == AIR then wanted[key(other, row)] = cover end
                        end
                    end
                end
                tools.change(map, wanted, painted, far < 0 and not hasCover, function(k) return not isLoad[k] end)
                local now = tools.reader(map)
                for _, cell in ipairs(tiles) do
                    local corners, fits = cell.corners or model.corners[cell[3]] or "....", isEmpty(map, cell[1], cell[2])
                    -- It can be used for more than one shape.
                    if cell.isEdge and (corners:find("?", 1, true) or not terrain.isPossible(model, now, cell[3], cell[1], cell[2])) then fits = false end
                    for n = 1, 4 do
                        local letter, own = corners:sub(n, n), now(cell[1] + tools.AROUND[n][1], cell[2] + tools.AROUND[n][2])
                        fits = fits and (letter == "?" or base[letter] == base[own])
                        -- A floor that became level with another one has lost its grass, or got some.
                        if cell.isEdge and letter ~= own and (model.floors[letter] or model.floors[own]) then fits = false end
                    end
                    if fits then map.set(cell[1], cell[2], cell[3]) elseif not cell.isEdge then return end
                end
                tools.finishLines(map)
                for _, one in ipairs(longer) do tools.paintLine(map, one[1], one[2], one[3], one[2], one[4]) end
                for _, thing in ipairs(held) do
                    if not thing.place(thing.x1, thing.y1, thing.x2, thing.y2) then return end
                end
                if dx == 0 then return fromX + middle, newTop end
                return newLeft, fromY + middle
            end
            return found
        end

        -- The ground can also be taken by the pavement on it.
        local function findStreet(brush)
            for side = 1, -1, -2 do
                local i = x
                while i >= 0 and i <= right and at(i, y) == AIR and at(i, y + 1) == model.cover do
                    if base[at(i, y + 2)] == main then return findEdge(brush, i, y + 2, 0, -1) end
                    i = i + side
                end
            end
        end

        local list, seen = {}, {}
        local function look(brush)
            if not brush.fill or seen[base[brush.fill]] then return end
            seen[base[brush.fill]] = true
            if model.cover and base[brush.fill] == main then list[1] = findStreet(brush) end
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
    -- What stands on a rock: a thing that can be selected, or everything that is joined there and has rules of its own. On an edge that
    -- goes up or down it's only one column of a fence.
    findIsland, findGuests = islandsOf(tools, function(map, x, y, onEdge)
        local found, cells, painted = findThing(map, x, y), {}, nil
        if not found then
            painted = findPainted(map, x, y)[1]
            found = painted
        end
        if not found and parts then return parts.anything(map, x, y) end
        if not found or found.edge then return end
        if found.all then
            if not onEdge or not found.kind.pieces then return found, found.all end
            for _, cell in ipairs(found.all) do if cell[1] == x then cells[#cells + 1] = cell end end
            return found, cells
        end
        for j = found.y1, found.y2 do
            for i = found.x1, found.x2 do
                local isPart = not painted or not isEmpty(map, i, j)
                if found.has then isPart = found.has(i, j) end
                if isPart then cells[#cells + 1] = { i, j, map.get(i, j) } end
            end
        end
        return found, cells
    end, isInWall)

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
        local function isOther(i, j)
            local tile = map.get(i, j)
            return tile ~= wmOUTOFBOUND and not isEmpty(map, i, j) and tools.letter(map, i, j) == "x" and not footOf[tile]
        end
        if not isOther(x, y) or findPicture(map, x, y) then return end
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
        open = function(plane)
            local map = tools.open(plane)
            map.keepsGaps = true -- nothing grows between a rock and the wall next to it, original maps have such gaps
            return map
        end,
        close = tools.close,
        prepare = tools.things and tools.things.prepare and function(map, found)
            tools.things.prepare(tools, map, found.x1 - NEARBY, found.y1 - NEARBY, found.x2 + NEARBY, found.y2 + NEARBY, true)
            tools.finishLines(map)
            return map.accept()
        end or nil,
        attach = function(found, map)
            local list = findObjects(found, map)
            return function(new) moveObjects(map, list, found, new) end
        end,
    }, find)
end
