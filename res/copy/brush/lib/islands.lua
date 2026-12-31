-- A rock of any shape that ends on all sides, together with what stands on it or hangs from it, so that structures.lua can move it,
-- stretch it and remove it as a whole. Bigger rocks only have edges, see there.
--
-- When it's stretched, its longest straight part gets longer or shorter. Everything else keeps its shape, and both ends go with what
-- is on them.

local terrain = include("terrain")
local min, max = math.min, math.max
local key, split, AIR = terrain.key, terrain.split, "."
local LARGEST = 60 -- corners in a row or in a column
local REACH = 2 -- objects from `decorations` of its brush stand up to so many tiles over it
local MOST = 200 -- things on a rock
local STRAIGHT = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }

-- Fits columns or rows of corners from `first` to `last` to another number of them. `isSame(i)` tells if i and i + 1 are alike.
-- Tiles from `isTaken` have to stay (tile i is between corners i and i + 1), and corners from `isJoined` can't be doubled, because
-- something stands on both sides of them. What is nearer to the end that is dragged changes first.
-- Returns a list of old tiles, false for new ones, and a list of the old corners between them. Nothing when there's no way.
local function fit(first, last, count, isEndDragged, isSame, isTaken, isJoined)
    local runs, from = {}, first
    for i = first, last do
        if i == last or not isSame(i) then
            runs[#runs + 1] = { from, i, i - from + 1 }
            from = i + 1
        end
    end
    local function sort()
        table.sort(runs, function(a, b)
            if a[3] ~= b[3] then return a[3] > b[3] end
            if isEndDragged then return a[1] > b[1] end
            return a[1] < b[1]
        end)
    end
    -- The first place in a run, from the end that is dragged, that `fits`.
    local function search(size, fits)
        sort()
        for _, run in ipairs(runs) do
            for i = 0, run[2] - run[1] - size do
                local place = isEndDragged and run[2] - size - i or run[1] + i
                if fits(place) then return place, run end
            end
        end
    end
    local extra, doubled, isGone = count - (last - first + 1), nil, {}
    if extra > 0 then
        doubled = search(0, function(corner) return not isJoined[corner] end)
        if not doubled then return end
    end
    for _ = 1, -extra do
        local tile, run = search(1, function(i) return not isGone[i] and not isTaken[i] end)
        if not tile then return end
        isGone[tile], run[3] = true, run[3] - 1
    end
    local tiles, corners = { first - 1 }, {}
    for i = first, last do
        if not isGone[i] then
            for _ = 1, i == doubled and extra or 0 do
                corners[#corners + 1], tiles[#tiles + 1] = i, false
            end
            corners[#corners + 1], tiles[#tiles + 1] = i, i
        end
    end
    return tiles, corners
end

-- `findThing(map, x, y, onEdge)` returns what stands in a place, as for selecting.lua, and a list of its tiles { x, y, tile }.
-- `isInWall(map, x, y)` tells if it's only another look of a wall. Returns a function that finds a rock in a place, and `findGuests`,
-- which finds what stands on a part of one.
return function(tools, findThing, isInWall)
    local isEmpty, isPlain, AROUND = tools.isEmpty, tools.isPlain, tools.AROUND
    local yields = tools.things and tools.things.yields or "" -- letters of what gives way to a rock

    -- Do tiles around a corner say the same about it and corners next to it as `at`?
    local function isClear(map, at, x, y)
        local model = tools.model()
        for n = 1, 4 do
            local tileX, tileY = x - AROUND[n][1], y - AROUND[n][2]
            local own = model.corners[map.get(tileX, tileY)] or "????"
            for i = 1, 4 do
                local letter, other = own:sub(i, i), at(tileX + AROUND[i][1], tileY + AROUND[i][2])
                if letter ~= "?" and model.base[letter] ~= model.base[other] then return false end
            end
        end
        return true
    end

    -- All corners of the rock, those that it encloses too, by keys, and its area. Nothing when it's too big or goes out of the map.
    local function readRock(map, at, startX, startY)
        local model = tools.model()
        local base, main, right, bottom = model.base, model.main, model.right, model.bottom
        local function isInside(x, y) return x > 0 and y > 0 and x < right and y < bottom end
        local function solid(x, y) return base[at(x, y)] == main end
        for _, side in ipairs(STRAIGHT) do -- a quick look at most walls
            local x, y, far = startX, startY, 0
            while solid(x, y) do
                if far > LARGEST or not isInside(x, y) then return end
                x, y, far = x + side[1], y + side[2], far + 1
            end
        end
        local letters, list = { [key(startX, startY)] = at(startX, startY) }, { { startX, startY } }
        local x1, y1, x2, y2 = startX, startY, startX, startY
        for _, corner in ipairs(list) do -- it grows on the way
            for y = corner[2] - 1, corner[2] + 1 do
                for x = corner[1] - 1, corner[1] + 1 do
                    if not letters[key(x, y)] and solid(x, y) then
                        letters[key(x, y)] = at(x, y)
                        list[#list + 1] = { x, y }
                        x1, y1, x2, y2 = min(x1, x), min(y1, y), max(x2, x), max(y2, y)
                        if not isInside(x, y) or x2 - x1 >= LARGEST or y2 - y1 >= LARGEST then return end
                    end
                end
            end
        end
        if #list < (x2 - x1 + 1) * (y2 - y1 + 1) then
            local outside, places = { [key(x1 - 1, y1 - 1)] = true }, { { x1 - 1, y1 - 1 } }
            for _, corner in ipairs(places) do -- it grows on the way
                for _, side in ipairs(STRAIGHT) do
                    local x, y = corner[1] + side[1], corner[2] + side[2]
                    local isNear = x >= x1 - 1 and x <= x2 + 1 and y >= y1 - 1 and y <= y2 + 1
                    if isNear and not outside[key(x, y)] and not letters[key(x, y)] then
                        outside[key(x, y)] = true
                        places[#places + 1] = { x, y }
                    end
                end
            end
            for y = y1, y2 do
                for x = x1, x2 do
                    if not outside[key(x, y)] and not letters[key(x, y)] then
                        -- Some rocks on original maps are dark inside, like what is behind them, but without any edges.
                        letters[key(x, y)] = isClear(map, at, x, y) and at(x, y) or main
                    end
                end
            end
        end
        return letters, x1, y1, x2, y2
    end

    -- What stands on the rock or hangs from it, or stands on such things: a list of { things =, cells =, contacts =, isPart = }, one for
    -- all that is joined, and a list of things next to them that something else holds, so they stay. `isOwn` has tiles of the rock by
    -- keys, the area is that of its corners. What `leaves(x, y)` tells to stay isn't in any list. `onEdge` is for `findThing`.
    local function findGuests(map, at, isOwn, x1, y1, x2, y2, leaves, onEdge)
        local model, count, owner, guests, held = tools.model(), 0, {}, {}, {}
        local function isRock(x, y)
            for n = 1, 4 do
                if model.base[at(x + AROUND[n][1], y + AROUND[n][2])] == model.main then return true end
            end
            return false
        end
        -- What is in this place, false when there's nothing that could be moved.
        local function read(x, y)
            local known = owner[key(x, y)]
            if known ~= nil then return known end
            local thing, cells = nil, nil
            if not leaves(x, y) and count < MOST then thing, cells = findThing(map, x, y, onEdge) end
            local one = thing and { thing = thing, cells = cells, contacts = {}, isPart = {}, near = {}, isHeld = thing.stays or false } or false
            owner[key(x, y)] = one
            if not one then return false end
            count = count + 1
            for _, cell in ipairs(cells) do
                local k = key(cell[1], cell[2])
                one.isPart[k], owner[k] = true, owner[k] or one
            end
            for _, cell in ipairs(cells) do
                local column, isInside = cell[1], isOwn[key(cell[1], cell[2])]
                for row = cell[2] - (thing.stands and 0 or 1), cell[2] + 1 do
                    local k = key(column, row)
                    if isOwn[k] and (row == cell[2] or not one.isPart[k]) then
                        one.contacts[#one.contacts + 1] = { column, row }
                    elseif row ~= cell[2] and not isInside and not one.isPart[k] then
                        if not isPlain(map.get(column, row)) then one.near[#one.near + 1] = { column, row } end
                        one.isHeld = one.isHeld or isRock(column, row)
                    end
                end
            end
            return one
        end
        local function add(first)
            local group, list = { things = {}, cells = {}, contacts = {}, isPart = {} }, { first }
            first.isDone = true
            for _, one in ipairs(list) do -- it grows on the way
                if one.isHeld then
                    held[#held + 1] = one
                else
                    group.things[#group.things + 1] = one.thing
                    for _, name in ipairs({ "cells", "contacts" }) do
                        for _, cell in ipairs(one[name]) do group[name][#group[name] + 1] = cell end
                    end
                    for k in pairs(one.isPart) do group.isPart[k] = true end
                    for _, place in ipairs(one.near) do
                        local other = read(place[1], place[2])
                        if other and not other.isDone then
                            other.isDone = true
                            list[#list + 1] = other
                        end
                    end
                end
            end
            if #group.contacts > 0 then guests[#guests + 1] = group end
        end
        for y = y1 - 2, y2 + 1 do
            for x = x1 - 1, x2 do
                local isNear = isOwn[key(x, y)] or isOwn[key(x, y + 1)] or isOwn[key(x, y - 1)]
                local one = isNear and not isPlain(map.get(x, y)) and read(x, y)
                if one and not one.isDone then add(one) end
            end
        end
        return guests, held
    end

    local function find(map, x, y)
        local tile = map.get(x, y)
        if tile == wmEMPTY or tile == wmOUTOFBOUND then return end
        local model, at = tools.model(), tools.reader(map)
        local base, main = model.base, model.main
        local letters, x1, y1, x2, y2
        for n = 1, 4 do
            local cornerX, cornerY = x + AROUND[n][1], y + AROUND[n][2]
            if not letters and base[at(cornerX, cornerY)] == main then letters, x1, y1, x2, y2 = readRock(map, at, cornerX, cornerY) end
        end
        if not letters then return end
        local isOwn, brush = {}, nil
        for k in pairs(letters) do
            local cornerX, cornerY = split(k)
            for n = 1, 4 do isOwn[key(cornerX - AROUND[n][1], cornerY - AROUND[n][2])] = true end
        end
        for _, one in ipairs(tools.brushes) do brush = brush or one.fill == main and one end
        local found = {
            brush = brush, x1 = x1 - 1, y1 = y1 - 1, x2 = x2, y2 = y2, moves = "xy", sides = "lrtb",
        }
        found.guests = findGuests(map, at, isOwn, x1, y1, x2, y2, function(i, j)
            return yields:find(tools.letter(map, i, j), 1, true) ~= nil or not isOwn[key(i, j)] and isInWall(map, i, j)
        end)
        function found.has(i, j) return isOwn[key(i, j)] == true end
        function found.holds(i, j)
            for row = j, j + REACH do if isOwn[key(i, row)] then return true end end
            return false
        end
        found.reach = REACH

        -- What goes on in its place when it's taken away: whatever is next to it, the air, the wall of a cave, water.
        local function findBack()
            local back = {}
            local function getBack(i, j)
                local letter = at(i, j)
                return (model.open[letter] or model.flat[letter]) and letter
            end
            for j = y1, y2 do
                local i = x1
                while i <= x2 do
                    if letters[key(i, j)] then
                        local last = i
                        while letters[key(last + 1, j)] do last = last + 1 end
                        local left, right = getBack(i - 1, j), getBack(last + 1, j)
                        -- Water doesn't go up from one side.
                        if left and right and model.flat[left] ~= model.flat[right] then
                            if model.flat[left] then left = right else right = left end
                        end
                        for column = i, last do
                            local isLeft = column - i <= last - column
                            back[key(column, j)] = isLeft and left or right or left or AIR
                        end
                        i = last
                    end
                    i = i + 1
                end
            end
            return back
        end
        -- Its tiles that have to be drawn anew then.
        local function findPainted()
            local painted = {}
            for k in pairs(isOwn) do
                if not isPlain(map.get(split(k))) then painted[k] = true end
            end
            for _, guest in ipairs(found.guests) do
                for k in pairs(guest.isPart) do painted[k] = true end
            end
            return painted
        end
        function found.remove()
            tools.change(map, findBack(), findPainted(), true)
            tools.finishLines(map)
        end

        local places, isNew = {}, {} -- where its tiles go, and what has been put there
        -- Where an object that stands in a tile goes with it: how many tiles further, or nothing.
        function found.follow(i, j)
            for row = j, j + REACH do
                local place = places[key(i, row)]
                if place then return place[1] - i, place[2] - row end
            end
        end

        -- Tiles that have to stay together when the rock is stretched, because something stands on them.
        local function findTaken(n)
            local isTaken, isJoined = {}, {}
            for _, guest in ipairs(found.guests) do
                local first, last
                for _, contact in ipairs(guest.contacts) do
                    first, last = min(first or contact[n], contact[n]), max(last or contact[n], contact[n])
                end
                for i = first, last do isTaken[i] = true end
                for i = first + 1, last do isJoined[i] = true end
            end
            return isTaken, isJoined
        end

        local function isSameColumn(i)
            for j = y1, y2 do if letters[key(i, j)] ~= letters[key(i + 1, j)] then return false end end
            return true
        end
        local function isSameRow(j)
            for i = x1, x2 do if letters[key(i, j)] ~= letters[key(i, j + 1)] then return false end end
            return true
        end

        function found.place(left, top, right, bottom)
            if right <= left or bottom <= top then return end
            local columns, columnCorners = fit(x1, x2, right - left, left == found.x1, isSameColumn, findTaken(1))
            local rows, rowCorners = fit(y1, y2, bottom - top, top == found.y1, isSameRow, findTaken(2))
            if not columns or not rows then return end
            local wanted, tiles, isRock, firstX, firstY = {}, {}, {}, nil, nil
            for b, j in ipairs(rowCorners) do
                for a, i in ipairs(columnCorners) do
                    local letter = letters[key(i, j)]
                    if letter then
                        local newX, newY = left + a, top + b
                        if newX <= 0 or newY <= 0 or newX >= model.right or newY >= model.bottom then return end
                        wanted[key(newX, newY)] = letter
                        if not firstX and base[letter] == main then firstX, firstY = newX, newY end
                        for n = 1, 4 do isRock[key(newX - AROUND[n][1], newY - AROUND[n][2])] = true end
                    end
                end
            end
            for b, j in ipairs(rows) do
                for a, i in ipairs(columns) do
                    if i and j and isOwn[key(i, j)] then
                        local newX, newY = left + a - 1, top + b - 1
                        places[key(i, j)] = { newX, newY }
                        tiles[key(newX, newY)] = map.get(i, j)
                    end
                end
            end
            for _, guest in ipairs(found.guests) do
                local dx, dy
                for _, contact in ipairs(guest.contacts) do
                    local place = places[key(contact[1], contact[2])]
                    if not place then return end
                    local newX, newY = place[1] - contact[1], place[2] - contact[2]
                    if dx and (newX ~= dx or newY ~= dy) then return end
                    dx, dy = newX, newY
                end
                for _, cell in ipairs(guest.cells) do
                    local newX, newY = cell[1] + dx, cell[2] + dy
                    local k = key(newX, newY)
                    if not isOwn[key(cell[1], cell[2])] then
                        if isRock[k] or tiles[k] then return end
                        tiles[k] = cell[3]
                        places[key(cell[1], cell[2])] = { newX, newY }
                    end
                    isNew[k] = tools.letter(map, cell[1], cell[2])
                end
            end

            -- Is there room? It can't become a part of another rock, or touch anything but itself.
            local painted = findPainted()
            for k in pairs(wanted) do
                local newX, newY = split(k)
                for j = newY - 1, newY + 1 do
                    for i = newX - 1, newX + 1 do
                        if base[at(i, j)] == main and not letters[key(i, j)] then return end
                    end
                end
            end
            for _, list in ipairs({ isRock, tiles }) do
                for k in pairs(list) do
                    if not painted[k] and not isEmpty(map, split(k))
                        and not (isRock[k] and yields:find(tools.letter(map, split(k)), 1, true)) then
                        return
                    end
                end
            end
            -- Both at once, the old place and the new one, without what is inside before and after.
            local changed = {}
            for k, letter in pairs(findBack()) do
                if not wanted[k] then changed[k] = letter end
            end
            for k, letter in pairs(wanted) do
                local newX, newY = split(k)
                local isInside = at(newX, newY) == letter
                for n = 1, #STRAIGHT do isInside = isInside and wanted[key(newX + STRAIGHT[n][1], newY + STRAIGHT[n][2])] ~= nil end
                if not isInside then changed[k] = letter end
            end
            tools.change(map, changed, painted)
            -- Everything keeps the look that it had, where that goes with what is around now.
            at = tools.reader(map)
            for k, one in pairs(tiles) do
                local newX, newY = split(k)
                local corners, fits = model.corners[one] or "????", one ~= wmEMPTY and isEmpty(map, newX, newY)
                -- A tile that is used for more than one shape doesn't tell enough.
                if model.plain[one] and corners:find("?", 1, true) then fits = false end
                for n = 1, 4 do
                    local letter, own = corners:sub(n, n), at(newX + AROUND[n][1], newY + AROUND[n][2])
                    fits = fits and (letter == "?" or base[letter] == base[own])
                end
                if fits then map.set(newX, newY, one) elseif isNew[k] then return end
            end
            tools.finishLines(map)
            return firstX, firstY
        end

        -- What is on it has to stay there, and nothing else may go away.
        function found.check()
            for k, letter in pairs(isNew) do
                local newX, newY = split(k)
                if tools.letter(map, newX, newY) ~= letter then return false end
            end
            local isMine = {}
            for _, guest in ipairs(found.guests) do
                for k in pairs(guest.isPart) do isMine[k] = true end
            end
            for k in pairs(map.touched) do
                local newX, newY = split(k)
                local before, now = map.original(newX, newY), map.get(newX, newY)
                if before ~= now and not isOwn[k] and not isMine[k] and not isPlain(before) and isEmpty(map, newX, newY)
                    and not yields:find(tools.letter({ get = map.original }, newX, newY), 1, true) then
                    return false
                end
            end
            return true
        end
        return found
    end
    return find, findGuests
end
