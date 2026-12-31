-- Brushes of level 8. brush/README.md describes the fields.
--
-- A ship, a mast or a sail is one object here, see level8objects.lua. A brush adds one or changes one that is there, and all that
-- goes with it is drawn anew: a mast stands on the deck wherever the deck goes, and a sail goes around each mast.

local objects = include("level8objects")
local scene, rules = objects.scene, objects.rules
local key, split = include("terrain").key, include("terrain").split
local min, max, floor, abs = math.min, math.max, math.floor, math.abs
local WATER, DEEP = rules.WATER, rules.DEEP
local FAR = 40 -- how far down a mast looks for a deck
local NEAR = 12 -- how far things look for what they belong to, and how high above water a pier can be

local function isWater(tile) return tile == WATER or tile == DEEP or tile == 216 end
local function middle(a, b) return floor((a + b) / 2) end

-- The row of the surface of water near the row `y`, not further than from y1 to y2, or above it when it's deep in water.
local function findSurface(map, x1, x2, y, y1, y2)
    x1, x2 = max(0, x1), min(map.width - 1, x2)
    for x = x1, x2 do
        local row = map.get(x, y) == wmEMPTY and y - 1 or y
        while map.get(x, row) == WATER do row = row - 1 end
        if map.get(x, row) == DEEP then return row - 2 end
    end
    return rules.surface(map.get, x1, x2, max(0, y1), min(map.height - 3, y2))
end

-- The right button removes whole things of a kind. What stands or hangs on them falls.
local function removeAll(tools, map, x1, y1, x2, y2, kind)
    local s = scene.open(tools, map)
    s.lost = {}
    for _, object in ipairs(s.findAll(x1, y1, x2, y2, kind)) do s.remove(object) end
    s.commit()
end

-- Ships -------------------------------------------------------------------------------------------------------------------------

local LENGTH, HEIGHT = 24, 10 -- of a ship that is put by a click

local function newShip(x1, x2, y, bottom)
    local ship = { kind = "ship", id = "new", isNew = true, x1 = x1, x2 = x2, bottom = bottom, tops = {}, holes = {}, hatches = {}, nose = 0 }
    local length = x2 - x1 + 1
    local isLow = length >= 20 and bottom - y + 1 >= HEIGHT -- the deck is lower in the middle
    local from, to = x1 + max(8, floor(length * 0.36)), x2 - max(7, floor(length * 0.28))
    for x = x1, x2 do ship.tops[x] = isLow and x >= from and x <= to and y + 3 or y end
    return ship
end

-- Is there no other ship? They never touch.
local function isFree(map, x1, x2, y1, y2)
    for y = y1, y2 do
        for x = x1, x2 do if rules.kindOf(map.get(x, y)) == "ship" then return false end end
    end
    return true
end

-- Piers that a new ship will be behind. They keep everything that is on them.
local function findPiers(s, x1, x2, bottom)
    local piers = s.findAll(x1, bottom - 2, x2, bottom, "pier")
    local function countPosts()
        local count = 0
        for _, pier in ipairs(piers) do for _ in pairs(pier.posts) do count = count + 1 end end
        return count
    end
    local posts = countPosts()
    s.isStrict = true
    s.isRight = function() return countPosts() == posts end
end

local function putShip(tools, map, x, y)
    local length = min(LENGTH, map.width - 6)
    for _, height in ipairs({ HEIGHT, HEIGHT - 2, HEIGHT - 4 }) do
        for far = 0, 8 do
            for side = -1, far == 0 and -1 or 1, 2 do
                local x1 = max(0, min(map.width - length - 6, x - floor(length / 2) + far * side))
                local bottom = findSurface(map, x1 - 2, x1 + length + 1, y, y - 1, map.height) or min(y, map.height - 3)
                if isFree(map, x1 - 1, x1 + length + 6, bottom - height, bottom) then
                    local s = scene.open(tools, map)
                    findPiers(s, x1, x1 + length, bottom)
                    if s.try(function() s.add(newShip(x1, x1 + length - 1, bottom - height + 1, bottom)) end) then return true end
                end
            end
        end
    end
end

local function ship(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then return removeAll(tools, map, x1, y1, x2, y2, "ship") end
    local s = scene.open(tools, map)
    local there = s.findAll(x1, y1, x2, y2, "ship")[1]
    if there then
        -- It gets longer.
        local from, to = min(there.x1, x1), max(there.x2, x2 - rules.nose(there))
        if not isArea or from == there.x1 and to == there.x2 then return end
        s.isStrict = true
        s.try(function()
            for x = from, there.x1 - 1 do there.tops[x] = there.tops[there.x1] end
            for x = there.x2 + 1, to do there.tops[x] = there.tops[there.x2] end
            there.x1, there.x2, there.isNew = from, to, true
        end)
        return
    end
    if not isArea or x2 - x1 < NEAR + 4 or y2 - y1 < 6 then return putShip(tools, map, middle(x1, x2), y2) end
    local last = min(x2, map.width - 1) - 6
    local bottom = findSurface(map, x1 - 2, last + 2, y2, y1 + 6, y2 + 3)
    local rows = min((bottom or y2) - y1, last - x1)
    bottom = bottom or findSurface(map, x1 - 2, last + 2, y2, y2, map.height) or min(y2, map.height - 3)
    rows = max(6, rows - rows % 2)
    if not isFree(map, x1 - 1, last + 7, bottom - rows, bottom) then return end
    findPiers(s, x1, last, bottom)
    s.try(function() s.add(newShip(x1, last, bottom - rows + 1, bottom)) end)
end

local function deck(tools, map, x1, y1, x2, y2, removing, isArea)
    local s, there = scene.open(tools, map), nil
    for y = y1, removing and y2 or min(map.height - 1, y1 + NEAR) do
        for x = x1, x2 do
            if not there and rules.kindOf(map.get(x, y)) == "ship" then there = s.find(x, y) end
        end
    end
    if not there then
        if not removing then putShip(tools, map, middle(x1, x2), findSurface(map, x1, x2, y1, y1, y1 + NEAR + HEIGHT) or y1 + HEIGHT - 1) end
        return
    end
    local from, to = max(there.x1, x1), min(there.x2, x2)
    if from > to then return end
    if removing then
        -- A part that is higher than its neighbours gets as low as they are.
        s.lost = {}
        s.try(function()
            local isAny, list = false, rules.parts(there)
            for i, part in ipairs(list) do
                local level
                for _, other in ipairs({ list[i - 1] or false, list[i + 1] or false }) do
                    if other and other.y > part.y then level = min(level or other.y, other.y) end
                end
                if not isAny and level and part.x1 <= to and part.x2 >= from then
                    for x = part.x1, part.x2 do there.tops[x] = level end
                    -- Both together, because the end of a ship can't be at any level.
                    from, to, isAny = part.x1, part.x2, true
                    while there.tops[from - 1] == level do from = from - 1 end
                    while there.tops[to + 1] == level do to = to + 1 end
                end
            end
            there.isNew = true
            return isAny and rules.fixDeck(there, from, to, 1)
        end)
        return
    end
    local isSame = true
    for x = from, to do isSame = isSame and there.tops[x] == y1 end
    if isSame then return end
    s.isStrict = true
    s.try(function()
        for x = from, to do there.tops[x] = y1 end
        there.isNew = true
        return rules.fixDeck(there, from, to, -1)
    end)
end

-- Portholes and gun ports, never next to each other.
local function hole(tile)
    return function(tools, map, x1, y1, x2, y2, removing)
        local s = scene.open(tools, map)
        local isAny = false
        local function isHole(ship, x, y)
            for _, one in ipairs(ship.holes) do if one[1] == x and one[2] == y then return true end end
        end
        s.try(function()
            for y = y1, y2 do
                for x = x1, x2 do
                    local own = map.get(x, y)
                    if own == tile and removing then
                        local ship = s.find(x, y)
                        for i, one in ipairs(ship and ship.holes or {}) do
                            if one[1] == x and one[2] == y then
                                table.remove(ship.holes, i)
                                isAny, s.lost = true, {}
                                break
                            end
                        end
                    elseif own == 121 and not removing then
                        local ship = s.find(x, y)
                        if ship and not (isHole(ship, x - 1, y) or isHole(ship, x + 1, y) or isHole(ship, x, y - 1) or isHole(ship, x, y + 1)) then
                            ship.holes[#ship.holes + 1] = { x, y, tile }
                            isAny = true
                        end
                    end
                end
            end
            return isAny
        end)
    end
end

-- Masts -------------------------------------------------------------------------------------------------------------------------

-- Where a mast in this column would stand: the row of its foot, on a deck or in water.
local function findFoot(s, x, y, isMast)
    for row = y, y + FAR do
        local tile = s.map.get(x, row)
        local kind = rules.kindOf(tile)
        if kind == "ship" then
            local there = s.find(x, row)
            local from, _, level = nil, nil, nil
            if there then from, _, level = rules.standing(there, x, isMast) end
            return from and level, false
        end
        if isWater(tile) then
            for surface = row - 2, row do if s.map.get(x, surface + 2) == DEEP then return surface + 1, true end end
            return
        end
        if kind == "crate" or kind == "pier" or tile == wmOUTOFBOUND then return end
        -- Right beside water: there will be some here, too.
        for near = x - 2, x + 2 do
            if tile == wmEMPTY and s.map.get(near, row + 2) == DEEP then return row + 1, true end
        end
    end
end

-- The mast that goes through a place, also behind a sail or a platform.
local function findMast(s, x, y)
    local kind = rules.kindOf(s.map.get(x, y))
    if kind ~= "mast" and kind ~= "sail" and kind ~= "platform" then return end
    s.find(x, y)
    for mast in s.each("mast") do
        if mast.x == x and mast.top <= y and mast.foot >= y then return mast end
    end
end

local function newMast(x, top, foot, isWater, isPost)
    local rows = foot - top + 1
    local mast = { kind = "mast", id = "new " .. x, isNew = true, x = x, top = top, foot = foot, isWater = isWater, rungs = {} }
    if not isPost and rows >= 7 then mast.nest = top + (rows >= 14 and 4 or rows >= 10 and 3 or 2) end
    return mast
end

-- Sails and platforms in the way of a mast, also those that it would only touch from below.
local function findHanging(s, x, top, foot)
    s.findAll(x, max(0, top - 1), x, foot, "sail")
    s.findAll(x, max(0, top - 1), x, foot, "platform")
end

-- Puts a mast from the row `y` down to a deck or water. `change` can do something else with it.
local function putMast(tools, map, x, y, last, isPost, change)
    for _, dx in ipairs({ 0, 1, -1, 2, -2, 3, -3 }) do
        local s = scene.open(tools, map)
        local foot, isInWater = findFoot(s, x + dx, y, true)
        local isOwn = foot == nil and map.get(x, y) == wmEMPTY
        if isOwn then
            for row = y, y + FAR do if map.get(x + dx, row) ~= wmEMPTY and map.get(x + dx, row) ~= wmOUTOFBOUND then isOwn = false end end
        end
        if isOwn then foot, isInWater = min(max(last, y + (isPost and 6 or 15)), map.height - 2), true end
        if foot then
            -- One that would be too short is put as high as the ones on original maps.
            local heights = foot - y >= (isPost and 2 or 8) and { foot - y } or isPost and { 6, 4, 2 } or { 15, 11, 8, 6 }
            for _, height in ipairs(heights) do
                local top = foot - height
                if top >= 0 then
                    s.isStrict = true
                    findHanging(s, x + dx, top, foot)
                    local isDone = s.try(function()
                        local mast = s.add(newMast(x + dx, top, foot, isInWater, isPost))
                        if change then return change(mast, s) end
                    end)
                    if isDone then return true end
                end
            end
        end
    end
end

local function mast(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then return removeAll(tools, map, x1, y1, x2, y2, "mast") end
    local x, s = middle(x1, x2), scene.open(tools, map)
    -- One that is there gets higher. There's no room for two next to each other.
    for _, dx in ipairs({ 0, 1, -1, 2, -2 }) do
        local row = y1
        while row < y1 + NEAR and map.get(x + dx, row) == wmEMPTY do row = row + 1 end
        local there = findMast(s, x + dx, row)
        if there then
            if y1 >= there.top then return end
            findHanging(s, there.x, y1, there.top)
            s.isStrict = true
            s.try(function()
                if there.nest then there.nest = there.nest - there.top + y1 end
                there.top, there.isNew = y1, true
            end)
            return
        end
    end
    putMast(tools, map, x, y1, isArea and y2 or y1)
end

local function mastWithLadder(tools, map, x1, y1, x2, y2, removing, isArea)
    local s, isAny = scene.open(tools, map), false
    for y = y1, y2 do
        for x = x1, x2 do findMast(s, x, y) end
    end
    if not s.each("mast")() and not removing and not isArea then
        for _, x in ipairs({ x1 - 1, x1 + 1 }) do if not s.each("mast")() then findMast(s, x, y1) end end
        x1, x2 = x1 - 1, x2 + 1
    end
    s.lost = removing and {} or nil
    s.try(function()
        for there in s.each("mast") do
            if there.x >= x1 and there.x <= x2 and there.top <= y2 and there.foot >= y1 then
                isAny = true
                local last = min(max(y2, y1 + 1), there.foot)
                for y = max(removing and last >= there.foot - 3 and min(y1, there.foot - 3) or y1, there.top), last do
                    there.rungs[y] = not removing or nil
                end
            end
        end
        return isAny
    end)
    if isAny or removing then return end
    putMast(tools, map, middle(x1, x2), y1, isArea and y2 or y1, false, function(new)
        for y = new.nest and new.nest + 2 or new.top, new.foot do new.rungs[y] = true end
    end)
end

local function nest(tools, map, x1, y1, x2, y2, removing)
    local s, there = scene.open(tools, map), nil
    if removing then
        s.lost = {}
        s.try(function()
            for _, one in ipairs(s.findAll(x1, y1, x2, y2, "mast")) do
                if one.nest and one.nest + 1 >= y1 and one.nest <= y2 then
                    one.top, one.nest, there = one.nest + 2, nil, one
                end
            end
            return there ~= nil
        end)
        return
    end
    local x = middle(x1, x2)
    for _, dx in ipairs({ 0, 1, -1 }) do
        local row = y1
        while not there and row < y1 + NEAR and map.get(x + dx, row) == wmEMPTY do row = row + 1 end
        there = there or findMast(s, x + dx, row)
    end
    if not there then
        return putMast(tools, map, x, max(0, y1 - 4), y1 + 11, false, function(new)
            if y1 - new.top >= 2 then new.nest = y1 end
        end)
    end
    if there.nest and y1 >= there.nest and y1 <= there.nest + 1 then return end
    findHanging(s, there.x, min(there.top, max(0, y1 - 4)), there.foot)
    s.isStrict = true
    s.try(function()
        there.nest, there.isNew = y1, true
        if y1 - there.top < 2 then there.top = max(0, y1 - 4) end
    end)
end

-- Sails and platforms on masts --------------------------------------------------------------------------------------------------

-- `rows` is how many rows of a mast it needs, `side` how many columns there must be on both sides of a mast, `usual` how many there
-- are when it's put by a click.
local function hanging(kind, rows, side, usual)
    return function(tools, map, x1, y1, x2, y2, removing, isArea)
        if removing then return removeAll(tools, map, x1, y1, x2, y2, kind) end
        local x = middle(x1, x2)
        if not isArea then
            local own = rules.kindOf(map.get(x1, y1))
            if own == kind then return end
            -- Next to one that is there: it gets longer.
            for far = 1, usual do
                for direction = -1, 1, 2 do
                    local s = scene.open(tools, map)
                    if rules.kindOf(map.get(x1 + far * direction, y1)) == kind then
                        local there = s.find(x1 + far * direction, y1)
                        if there and (x1 < there.x1 or x1 > there.x2) and y1 <= there.y + 1 then
                            s.isStrict = true
                            s.findAll(min(x1, there.x1), there.y, max(x1, there.x2), there.y + 1, "mast")
                            s.try(function() there.x1, there.x2, there.isNew = min(x1, there.x1), max(x1, there.x2), true end)
                            return
                        end
                    end
                end
            end
        end
        -- Masts that it's going to hang on.
        local function findAround(s, y, from, to)
            local list = {}
            for column = from, to do
                local row = y
                while row < y + 6 and map.get(column, row) == wmEMPTY do row = row + 1 end
                local one = findMast(s, column, row)
                if one then list[#list + 1] = one end
            end
            return list
        end
        local function put(y, width)
            local s = scene.open(tools, map)
            s.isStrict = true
            local from, to = isArea and x1 or x, isArea and x2 or x
            local list = findAround(s, y, max(0, from), min(map.width - 1, to))
            for far = 1, usual do
                if #list == 0 then
                    list = findAround(s, y, max(0, from - far), from - far)
                    if #list == 0 then list = findAround(s, y, to + far, to + far) end
                end
            end
            if #list == 0 then return nil end
            if not isArea then from, to = list[1].x - width, list[1].x + width end
            return s.try(function()
                -- Others that are too near its ends carry it, too.
                local isAgain = true
                while isAgain do
                    isAgain = false
                    local first, last = list[1].x, list[1].x
                    for _, one in ipairs(findAround(s, y, max(0, from), min(map.width - 1, to))) do
                        first, last = min(first, one.x), max(last, one.x)
                    end
                    if first - from < side then from, isAgain = first - (isArea and side or width), true end
                    if to - last < side then to, isAgain = last + (isArea and side or width), true end
                end
                if from < 0 or to >= map.width then return false end
                for one in s.each("mast") do
                    if one.x >= from and one.x <= to and one.top <= y + 6 and one.foot > y and not rules.carries(one, y, rows) then
                        if y + rows - 1 > one.foot - 3 then return false end
                        -- A mast that is too low gets higher.
                        local old = one.nest or one.top - 2
                        if one.nest then one.nest, one.top = y - 2, one.top - old + y - 2 else one.top = y - 1 end
                        findHanging(s, one.x, one.top, one.top)
                    end
                end
                s.add({ kind = kind, id = "new", isNew = true, x1 = from, x2 = to, y = y, ropes = {} })
            end)
        end
        for _, dy in ipairs({ 0, -1, 1, -2, 2, -3, 3 }) do
            for width = usual, isArea and usual or side, -1 do
                local isDone = put(y1 + dy, width)
                if isDone then return end
                if isDone == nil then break end
            end
        end
        -- There's no mast here yet.
        for row = y1 - 2, y1 + rows + 2 do
            for column = x - side, x + side do if map.get(column, row) ~= wmEMPTY then return end end
        end
        putMast(tools, map, x, max(0, y1 - 7), y1 + 12, false, function(new, s)
            new.nest = y1 - 3
            if new.nest - new.top < 2 then return false end
            local from, to = isArea and min(x1, x - side) or x - usual, isArea and max(x2, x + side) or x + usual
            s.add({ kind = kind, id = "new", isNew = true, x1 = from, x2 = to, y = y1, ropes = {} })
        end)
    end
end

-- Ladders of rope ---------------------------------------------------------------------------------------------------------------

local function rope(tools, map, x1, y1, x2, y2, removing, isArea)
    local x, s = middle(x1, x2), scene.open(tools, map)
    s.isStrict = not removing
    if removing then
        local isAny = false
        s.lost = {}
        s.try(function()
            for y = y1, y2 do
                for column = x1, x2 do
                    local tile = map.get(column, y)
                    local isRope = tile == 83 or tile == 85 or tile == 62 or tile == 534 or tile == 540 or tile == 589 or tile == 535
                    local isHatch = tile == 536 or tile == 543 or tile == 175 or tile == 179
                    local there = (isRope or isHatch) and s.find(column, y)
                    if there then
                        isAny = true
                        if isHatch then there.hatches[column] = nil elseif there.kind == "ship" then there.rope = nil else there.ropes[column] = nil end
                    end
                end
            end
            return isAny
        end)
        return
    end
    -- What it hangs from: something above the cursor, or right under it.
    local row, last = y1, y2
    while isArea and row < y2 and map.get(x, row) == wmEMPTY do row = row + 1 end
    if map.get(x, row) == wmEMPTY then
        row = y1
        while row > y1 - FAR and map.get(x, row) == wmEMPTY do row = row - 1 end
    end
    while map.get(x, row) == 83 or map.get(x, row) == 85 do row = row - 1 end
    local there = s.find(x, row)
    if not there then return end
    if there.kind == "ship" and x <= there.x2 then
        for _, dx in ipairs({ 0, 1, -1, 2, -2, 3, -3 }) do
            local from, _, level = rules.standing(there, x + dx)
            if from and last >= level - 1 and row >= level - 1 then
                local length = last - level - 1
                if length < 2 then length = 3 end
                -- It ends above a pier that is in the way.
                for rows = length, 2, -1 do
                    if there.hatches[x + dx] and there.hatches[x + dx] >= rows then return end
                    local isDone = s.try(function()
                        for near = x + dx - 2, x + dx + 2 do if near ~= x + dx and there.hatches[near] then return false end end
                        if map.get(x + dx, level) ~= 157 and map.get(x + dx, level) ~= 536 then return false end
                        there.hatches[x + dx] = rows
                        objects.kinds.ship.check(s, there)
                        return there.hatches[x + dx] ~= nil
                    end)
                    if isDone then return end
                end
            end
        end
    elseif there.kind == "ship" then
        local y = there.tops[there.x2]
        local column = there.x2 + rules.nose(there) - (there.rope and 2 or 1)
        if abs(column - x) > 3 then return end
        s.try(function() there.rope = max(there.rope or 0, last > y and last - y >= 2 and last - y or 3) end)
    elseif there.kind == "sail" or there.kind == "platform" then
        local length = last - there.y - 1
        if length < 2 then length = 3 end
        for _, dx in ipairs({ 0, 1, -1, 2, -2, 3, -3, 4, -4 }) do
            local column = x + dx
            if column > there.x1 and column < there.x2 and not (there.at[column]) then
                for rows = length, 2, -1 do
                    if there.ropes[column] and there.ropes[column] >= rows then return end
                    local isDone = s.try(function()
                        if there.ropes[column - 1] or there.ropes[column + 1] then return false end
                        there.ropes[column], there.isNew = rows, true
                    end)
                    if isDone and rules.kindOf(map.get(column, there.y + 2)) == "rope" then return end
                end
            end
        end
    end
end

-- Crates ------------------------------------------------------------------------------------------------------------------------

local function crate(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then return removeAll(tools, map, x1, y1, x2, y2, "crate") end
    if not isArea then
        local own = map.get(x1, y1)
        if rules.isCrate[own] then return end
        -- Above others: one more.
        for row = y1 + 1, y1 + 2 do
            if rules.isCrate[map.get(x1, row)] then
                local s = scene.open(tools, map)
                local there = s.find(x1, row)
                s.isStrict = true
                if there then s.try(function() there.count, there.isNew = there.count + 1, true end) end
                return
            end
        end
    end
    local function put(x, count)
        for _, dx in ipairs(isArea and { 0, 1, -1 } or { 0, 1, -1, 2, -2, 3, -3 }) do
            local s = scene.open(tools, map)
            local foot, isInWater = findFoot(s, x + dx + 1, y1)
            s.isStrict = true
            for height = foot and not isInWater and (count or max(1, foot - y1 - 1)) or 0, 1, -1 do
                local isDone = s.try(function()
                    s.add({ kind = "crate", id = "new", isNew = true, x = x + dx, foot = foot, count = height, colors = {} })
                end)
                if isDone then return end
            end
        end
    end
    if not isArea then return put(x1 - 1, 1) end
    for i = 0, max(1, floor((x2 - x1 + 1) / 3)) - 1 do put(x1 + 3 * i) end
end

-- Piers -------------------------------------------------------------------------------------------------------------------------

local function pier(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then
        local s, lost = scene.open(tools, map), {}
        for y = y1, y2 do
            for x = x1, x2 do if rules.kindOf(map.get(x, y)) == "pier" then lost[#lost + 1] = { x, y } end end
        end
        if #lost > 0 then s.erase(lost, false, "pier") end
        return
    end
    local s = scene.open(tools, map)
    if not isArea and rules.kindOf(map.get(x1, y1)) == "pier" then return end
    -- One that is there gets longer.
    local there = s.findAll(max(0, x1 - (isArea and 0 or 3)), y1, x2 + (isArea and 0 or 3), isArea and y2 or y1 + 1, "pier")[1]
    if there then
        s.isStrict = true
        s.try(function()
            for _, other in ipairs(s.findAll(x1, there.y, x2, there.y, "pier")) do
                if other ~= there and other.y == there.y then
                    there.x1, there.x2 = min(there.x1, other.x1), max(there.x2, other.x2)
                    for x, height in pairs(other.posts) do there.posts[x] = height end
                    for x in pairs(other.bollards) do there.bollards[x] = true end
                    s.remove(other)
                end
            end
            there.x1, there.x2, there.isNew = min(there.x1, x1), max(there.x2, x2), true
            s.findAll(there.x1 - 1, there.y - 1, there.x2 + 1, there.surface, "ship")
        end)
        return
    end
    if not isArea then x1, x2 = x1 - 2, x1 + 3 end
    while x2 - x1 + 1 < rules.SHORTEST_PIER do x2 = x2 + 1 end
    if x1 < 0 then x1, x2 = 0, x2 - x1 end
    if x2 >= map.width then x1, x2 = x1 - x2 + map.width - 1, map.width - 1 end
    local surface = findSurface(map, x1 - 2, x2 + 2, y1, y1 - 3, map.height)
    surface = surface or min(max(y1 + 1, isArea and y2 - 1 or 0), map.height - 3)
    local y = max(min(y1, surface - 1), surface - NEAR)
    for _, dx in ipairs(isArea and { 0 } or { 0, 1, -1, 2, -2, 3, -3 }) do
        s = scene.open(tools, map)
        s.findAll(x1 + dx - 1, y - 1, x2 + dx + 1, surface, "ship")
        s.findAll(x1 + dx, y, x2 + dx, surface + 1, "mast")
        s.isStrict = true
        local new = { kind = "pier", id = "new", isNew = true, x1 = x1 + dx, x2 = x2 + dx, y = y, surface = surface, posts = {}, bollards = {} }
        if s.try(function() s.add(new) end) then return end
    end
end

-- The pier under a place.
local function findPier(s, x, y, far)
    for row = y, y + far do
        local kind = rules.kindOf(s.map.get(x, row))
        if kind == "pier" then
            local there = s.find(x, row)
            return there and there.y >= y and there or nil
        end
        if kind then return end
    end
end

-- A thin post on a pier, or a thick one in water or on a deck.
local function post(tools, map, x1, y1, x2, y2, removing, isArea)
    local s, x = scene.open(tools, map), middle(x1, x2)
    if removing then
        s.lost = {}
        local isAny = false
        s.try(function()
            for _, there in ipairs(s.findAll(x1, y1, x2, y2, "mast")) do
                if not there.nest then
                    s.remove(there)
                    isAny = true
                end
            end
            for y = y1, y2 do
                for column = x1, x2 do
                    local tile = map.get(column, y)
                    local there = (tile == 190 or tile == 191 or tile == 579) and s.find(column, y)
                    if there then there.posts[column], isAny = nil, true end
                end
            end
            return isAny
        end)
        return
    end
    local there = findPier(s, x, y1, NEAR)
    if there then
        if there.posts[x] and there.posts[x] >= there.y - y1 then return end
        s.isStrict = true
        for _, dx in ipairs({ 0, 1, -1, 2, -2 }) do
            local isDone = s.try(function()
                local height = there.y - y1
                there.posts[x + dx], there.isNew = height >= 2 and height or 3, true
                objects.kinds.pier.check(s, there)
                return there.posts[x + dx] ~= nil
            end)
            if isDone then return end
        end
        return
    end
    local row = y1
    while row < y1 + NEAR and map.get(x, row) == wmEMPTY do row = row + 1 end
    local other = findMast(s, x, row)
    if other then
        if other.nest or y1 >= other.top then return end
        s.isStrict = true
        s.try(function() other.top, other.isNew = y1, true end)
        return
    end
    putMast(tools, map, x, y1, isArea and y2 or y1, true)
end

local function bollard(tools, map, x1, y1, x2, y2, removing)
    local s, isAny = scene.open(tools, map), false
    s.lost = removing and {} or nil
    if removing then
        s.try(function()
            for y = y1, y2 do
                for x = x1, x2 do
                    local tile = map.get(x, y)
                    local there = (tile == 504 or tile == 581 or tile == 582) and s.find(x, y)
                    if there then there.bollards[x], isAny = nil, true end
                end
            end
            return isAny
        end)
        return
    end
    local x = middle(x1, x2)
    local there = findPier(s, x, y1, 3)
    if not there or there.bollards[x] then return end
    s.isStrict = true
    for _, dx in ipairs({ 0, 1, -1, 2, -2 }) do
        local isDone = not there.posts[x + dx] and s.try(function()
            there.bollards[x + dx], there.isNew = true, true
            objects.kinds.pier.check(s, there)
            return there.bollards[x + dx] ~= nil
        end)
        if isDone then return end
    end
end

-- Water -------------------------------------------------------------------------------------------------------------------------

-- Empties columns of water in these places, all below the cut. Where something stands in it, water stays.
local function dry(map, s, lost)
    for _, place in ipairs(lost) do
        local x, y = place[1], place[2]
        if map.get(x, y) == wmEMPTY then
            local deep
            for row = y + 2, y, -1 do if map.original(x, row) == DEEP then deep = row end end
            if deep and s.isNeeded(x, deep) then
                for row = deep - 2, deep do if map.get(x, row) == wmEMPTY then map.set(x, row, row == deep and DEEP or WATER) end end
            else
                local row = deep and deep - 2 or y
                while row < map.height and (row <= y or isWater(map.get(x, row))) do
                    if isWater(map.get(x, row)) then map.set(x, row, wmEMPTY) end
                    row = row + 1
                end
            end
        end
    end
end

local function water(tools, map, x1, y1, x2, y2, removing)
    if removing then
        local s, lost = scene.open(tools, map), {}
        for y = y1, y2 do
            for x = x1, x2 do
                if isWater(map.get(x, y)) then
                    lost[#lost + 1] = { x, y }
                    -- What stands in it, so that it's known where water has to stay.
                    s.findAll(max(0, x - 1), max(0, y - 3), min(map.width - 1, x + 1), y + 1, "ship")
                    s.findAll(max(0, x - 1), max(0, y - 3), min(map.width - 1, x + 1), y + 1, "pier")
                    s.findAll(max(0, x - 1), max(0, y - 3), min(map.width - 1, x + 1), y + 1, "mast")
                end
            end
        end
        if #lost == 0 then return end
        s.commit()
        for _, place in ipairs(lost) do map.set(place[1], place[2], wmEMPTY) end
        return dry(map, s, lost)
    end
    -- Water next to it has the same level.
    local y = findSurface(map, x1 - 3, x2 + 3, y1, y1 - 3, y2 + 3) or y1
    local last = max(y2, y + 2)
    for x = x1, x2 do
        local isFree = map.get(x, y) == wmEMPTY and y + 2 < map.height
        for row = y, y + 2 do isFree = isFree and map.get(x, row) == wmEMPTY and tools.isAllowed(map.plane, x, row) end
        if isFree and rules.isLevel(map.get, x, y) then
            local row = y
            while row <= last and map.get(x, row) == wmEMPTY do
                map.set(x, row, row == y + 2 and DEEP or WATER)
                row = row + 1
            end
        elseif map.get(x, y + 2) == DEEP then
            -- Only deeper.
            local row = y + 3
            while row <= last and (map.get(x, row) == wmEMPTY or isWater(map.get(x, row))) do
                map.set(x, row, WATER)
                row = row + 1
            end
        end
    end
end

-- The eraser: called for all places that have changed, but it does everything at once.
local function erase(tools, map)
    if not map.erasing or map.isErased then return end
    map.isErased = true
    local lost = {}
    local isThing = false -- is it more than water?
    for k in pairs(map.touched) do
        local x, y = split(k)
        if map.get(x, y) == wmEMPTY and map.original(x, y) ~= wmEMPTY then
            lost[#lost + 1] = { x, y }
            isThing = isThing or not isWater(map.original(x, y))
        end
    end
    if isThing and not map.isArea then
        for i = #lost, 1, -1 do
            local x, y = lost[i][1], lost[i][2]
            if isWater(map.original(x, y)) then
                map.set(x, y, map.original(x, y))
                table.remove(lost, i)
            end
        end
    end
    table.sort(lost, function(a, b) return a[2] < b[2] or a[2] == b[2] and a[1] < b[1] end)
    local s = scene.open(tools, map, map.original)
    for _, place in ipairs(lost) do
        local x, y = place[1], place[2]
        if isWater(map.original(x, y)) then
            for _, kind in ipairs({ "ship", "pier", "mast" }) do
                s.findAll(max(0, x - 1), max(0, y - 3), min(map.width - 1, x + 1), y, kind)
            end
        end
    end
    s.erase(lost, map.isArea)
    dry(map, s, lost)
end

local list = {}
for tile in pairs(scene.kindOf) do list[#list + 1] = tile end
table.sort(list)
local function keep(_, tile) return tile(0, 0) end

local ON_SHIPS = {
    "LEVEL_ARROWSIGN", "LEVEL_BOTTLE", "LEVEL_BROOM", "LEVEL_BUCKET", "LEVEL_CANNON2", "LEVEL_CHAINLINK", "LEVEL_LANTERN", "LEVEL_RAILING2",
    "LEVEL_ROPE1", "LEVEL_ROPE2", "LEVEL_ROPECOIL", "LEVEL_WINDOWLIGHT",
}

return include("brushes") {
    things = {
        letters = { o = list, w = { WATER, DEEP, 216 } }, draw = { o = keep, w = keep }, complete = erase, find = include("level8selecting"),
    },
    objects = { { logic = "GooCoverup", x = 32, y = 25, z = 8000, imageSets = { [DEEP] = "LEVEL_WATERCOVER1" } } },
    brushes = {
        { name = "Ship", name_PL = "Statek", icon = 189, place = ship, step = { LENGTH + 7, HEIGHT }, decorations = ON_SHIPS },
        { name = "Deck", name_PL = "Pokład", icon = 157, place = deck },
        { name = "Porthole", name_PL = "Bulaj", icon = 189, place = hole(189), step = { 2, 2 } },
        { name = "Gun port", name_PL = "Furta działowa", icon = 174, place = hole(174), step = { 2, 2 },
            decorations = { "LEVEL_CANNON2" } },
        { name = "Mast", name_PL = "Maszt", icon = 82, place = mast, step = { 6, 1 }, decorations = ON_SHIPS },
        { name = "Mast with a ladder", name_PL = "Maszt z drabiną", icon = 516, place = mastWithLadder },
        { name = "Crow's nest", name_PL = "Bocianie gniazdo", icon = 37, place = nest, step = { 3, 1 } },
        { name = "Sail", name_PL = "Żagiel", icon = 48, place = hanging("sail", 3, rules.SIDE, 7), step = { 1, 4 },
            decorations = ON_SHIPS },
        { name = "Platform on a mast", name_PL = "Platforma na maszcie", icon = 538, place = hanging("platform", 2, 1, 2),
            step = { 1, 4 }, decorations = ON_SHIPS },
        { name = "Rope ladder", name_PL = "Drabinka linowa", icon = 83, place = rope, step = { 3, 1 } },
        { name = "Crate", name_PL = "Skrzynia", icon = 93, place = crate, step = { 3, 1 }, decorations = ON_SHIPS },
        { name = "Pier", name_PL = "Pomost", icon = 505, place = pier, decorations = ON_SHIPS },
        { name = "Bollard", name_PL = "Poler", icon = 504, place = bollard, step = { 3, 1 } },
        { name = "Post", name_PL = "Słup", icon = 191, place = post, step = { 4, 1 }, decorations = ON_SHIPS },
        { name = "Water", name_PL = "Woda", icon = DEEP, place = water },
    },
}
