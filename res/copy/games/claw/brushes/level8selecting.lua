-- What can be selected on level 8: a ship with all that stands on it, a mast with its sails, a sail, crates, a pier, or a part of one
-- of them like a porthole, a rope ladder or a level of the deck. See brush/lib/selecting.lua and level8objects.lua.

local objects = include("level8objects")
local scene, rules, kinds = objects.scene, objects.rules, objects.kinds
local key = include("terrain").key
local min, max, abs = math.min, math.max, math.abs
local NEAR = 12 -- how far things look for water and for a deck
local ASIDE = 3 -- how far from the wanted place something can end up
local REACH = 2 -- how many rows over a deck there can be objects that stand on it

local function moveKeys(list, dx)
    local result = {}
    for x, value in pairs(list) do result[x + dx] = value end
    return result
end
local function moveValues(list, dy)
    local result = {}
    for x, value in pairs(list) do result[x] = value + dy end
    return result
end

-- For each kind of an object: its brush, which sides can be dragged, `box` that it takes, `tile` that is always its own, and how
-- to `move` and `stretch` it. A side is dragged by `by` tiles.
local things = {}

things.ship = {
    brush = "Ship", sides = "lrt",
    box = function(ship)
        local top = ship.bottom
        for x = ship.x1, ship.x2 do top = min(top, ship.tops[x]) end
        return ship.x1, top - 1, ship.x2 + rules.nose(ship), ship.bottom
    end,
    tile = function(ship) return ship.x1, ship.tops[ship.x1] end,
    move = function(ship, dx, dy)
        local holes = {}
        for i, hole in ipairs(ship.holes) do holes[i] = { hole[1] + dx, hole[2] + dy, hole[3] } end
        ship.x1, ship.x2, ship.bottom, ship.holes = ship.x1 + dx, ship.x2 + dx, ship.bottom + dy, holes
        ship.tops, ship.hatches = moveValues(moveKeys(ship.tops, dx), dy), moveKeys(ship.hatches, dx)
    end,
    stretch = function(ship, side, by)
        local tops, x1, x2 = ship.tops, ship.x1 + (side == "l" and by or 0), ship.x2 + (side == "r" and by or 0)
        if side == "t" then
            -- Holes stay as far under the deck as they were, because the stern and the bow are slanted.
            things.ship.move(ship, 0, by)
            ship.bottom = ship.bottom - by
        else
            if x1 > x2 then return false end
            for x = min(x1, ship.x1), max(x2, ship.x2) do
                tops[x] = x >= x1 and x <= x2 and (tops[x] or tops[x < ship.x1 and ship.x1 or ship.x2]) or nil
            end
            ship.x1, ship.x2 = x1, x2
        end
        return rules.fixDeck(ship, nil, nil, 1)
    end,
}

things.mast = {
    brush = "Mast", sides = "t",
    box = function(mast)
        local side = mast.nest and 1 or 0
        return mast.x - side, mast.top, mast.x + side, mast.foot
    end,
    tile = function(mast) return mast.x, mast.top end,
    move = function(mast, dx, dy)
        mast.x, mast.top, mast.foot = mast.x + dx, mast.top + dy, mast.foot + dy
        mast.nest, mast.rungs = mast.nest and mast.nest + dy, moveKeys(mast.rungs, dy)
    end,
    stretch = function(mast, _, by)
        local function first() return mast.nest and mast.nest + 2 or mast.top + 1 end
        local before, rungs = first(), {}
        mast.top, mast.nest = mast.top + by, mast.nest and mast.nest + by
        for row in pairs(mast.rungs) do
            if row < before - 1 then rungs[row + by] = true elseif row >= first() then rungs[row] = true end
        end
        -- A ladder that goes all the way up still does.
        if mast.rungs[before] then for row = first(), before do rungs[row] = true end end
        mast.rungs = rungs
        return mast.foot - mast.top >= 2
    end,
}

local function moveHanging(object, dx, dy)
    object.x1, object.x2, object.y, object.ropes = object.x1 + dx, object.x2 + dx, object.y + dy, moveKeys(object.ropes, dx)
end
local function stretchHanging(object, side, by)
    object[side == "l" and "x1" or "x2"] = object[side == "l" and "x1" or "x2"] + by
    for x in pairs(object.ropes) do if x <= object.x1 + 1 or x >= object.x2 - 1 then return false end end
    return object.x1 < object.x2
end
things.sail = {
    brush = "Sail", sides = "lr",
    box = function(sail) return sail.x1, sail.y, sail.x2, sail.y + 2 end,
    tile = function(sail) return sail.x1, sail.y end,
    move = moveHanging, stretch = stretchHanging,
}
things.platform = {
    brush = "Platform on a mast", sides = "lr",
    box = function(platform) return platform.x1, platform.y, platform.x2, platform.y + 1 end,
    tile = things.sail.tile, move = moveHanging, stretch = stretchHanging,
}

things.crate = {
    brush = "Crate", sides = "t",
    box = function(crate) return crate.x, crate.foot - crate.count - 1, crate.x + 2, crate.foot end,
    tile = function(crate) return crate.x + 1, crate.foot - 1 end,
    move = function(crate, dx, dy) crate.x, crate.foot = crate.x + dx, crate.foot + dy end,
    stretch = function(crate, _, by)
        crate.count = crate.count - by
        return crate.count >= 1
    end,
}

things.pier = {
    brush = "Pier", sides = "lr", adapts = true,
    box = function(pier) return pier.x1, pier.y, pier.x2, pier.surface + 1 end,
    tile = function(pier) return pier.x1, pier.y end,
    move = function(pier, dx, dy)
        pier.x1, pier.x2, pier.y = pier.x1 + dx, pier.x2 + dx, pier.y + dy
        pier.posts, pier.bollards = moveKeys(pier.posts, dx), moveKeys(pier.bollards, dx)
    end,
    stretch = function(pier, side, by)
        pier[side == "l" and "x1" or "x2"] = pier[side == "l" and "x1" or "x2"] + by
        return pier.x2 - pier.x1 + 1 >= rules.SHORTEST_PIER
    end,
}

-- The surface of water nearest to the row `y`, or nothing.
local function findSurface(map, x1, x2, y)
    for far = 0, NEAR do
        for side = -1, far == 0 and -1 or 1, 2 do
            if rules.surface(map.get, max(0, x1), min(map.width - 1, x2), y + far * side, y + far * side) then return y + far * side end
        end
    end
end

-- Everything that goes along with an object: what stands on a ship, and what hangs only on masts that go.
local function findCarried(s, object)
    local list, goes = { object }, { [object] = true }
    local function add(other)
        if not goes[other] then goes[other], list[#list + 1] = true, other end
    end
    if object.kind == "ship" then
        for _, kind in ipairs({ "mast", "crate" }) do
            for other in s.each(kind) do
                if not other.isWater and rules.findShip(s, other.x, other.foot, kind == "mast") == object then add(other) end
            end
        end
    end
    for _, kind in ipairs({ "sail", "platform" }) do
        for other in s.each(kind) do
            local isCarried = false
            for mast in s.each("mast") do
                if other.at and other.at[mast.x] and mast.top <= other.y and mast.foot > other.y then
                    if not goes[mast] then
                        isCarried = false
                        break
                    end
                    isCarried = true
                end
            end
            if isCarried then add(other) end
        end
    end
    return list
end

-- How many small things there are on all objects, to know when one of them has gone.
local function countParts(s)
    local count = #s.objects
    for _, object in ipairs(s.objects) do
        for _, name in ipairs({ "hatches", "holes", "ropes", "posts", "bollards" }) do
            for _ in pairs(object[name] or {}) do count = count + 1 end
        end
        count = count + (object.rope and 1 or 0) + (object.nest and 1 or 0)
    end
    return count
end

-- Changes objects and puts them on the map, if nothing else goes away because of that.
local function change(s, how)
    local count = countParts(s)
    s.isStrict = true
    function s.isRight() return countParts(s) == count end
    return s.try(how)
end

-- Objects around these places have to be known, too, because they are drawn anew together.
local function findAround(s, x1, y1, x2, y2)
    for y = max(0, y1 - 1), min(s.map.height - 1, y2 + 1) do
        for x = max(0, x1 - 1), min(s.map.width - 1, x2 + 1) do
            if scene.kindOf[s.get(x, y)] then s.find(x, y) end
        end
    end
end

-- Places near the wanted one where an object could stand, as distances from where it is now.
local function findPlaces(s, object, dx, dy)
    local map, list = s.map, {}
    if object.kind == "ship" then
        -- It floats, and it brings some water where there's none.
        local surface = findSurface(map, object.x1 + dx, object.x2 + dx, object.bottom + dy)
        list[1] = { dx, surface and surface - object.bottom or dy }
    elseif object.kind == "pier" then
        list[1] = { dx, dy }
    elseif object.kind == "mast" or object.kind == "crate" then
        local isMast = object.kind == "mast"
        for far = 0, ASIDE do
            for side = -1, far == 0 and -1 or 1, 2 do
                local x, foot, best = object.x + dx + far * side, object.foot + dy, nil
                for ship in s.each("ship") do
                    local from, to, y = nil, nil, nil
                    if x >= ship.x1 and x <= ship.x2 then from, to, y = rules.standing(ship, x, isMast) end
                    local isRoom = from and (isMast or x + 2 <= to)
                    if isRoom and abs(y - foot) <= NEAR and (not best or abs(y - foot) < abs(best - foot)) then best = y end
                end
                local surface = isMast and not best and findSurface(map, x, x, foot - 1)
                if best or surface then
                    list[#list + 1] = { x - object.x, (best or surface + 1) - object.foot, isWater = surface and true or false }
                end
            end
        end
    else
        for far = 0, ASIDE do
            for step = -1, far == 0 and -1 or 1, 2 do list[#list + 1] = { dx, dy + far * step } end
        end
        for far = 1, ASIDE do
            for step = -1, 1, 2 do list[#list + 1] = { dx + far * step, dy } end
        end
    end
    return list
end

local function moveObject(s, object, dx, dy)
    local list = findCarried(s, object)
    local isMast = object.kind == "mast"
    -- Decks and masts that it could stand or hang on.
    local x1, y1, x2, y2 = things[object.kind].box(object)
    if isMast or object.kind == "crate" then
        findAround(s, x1 + dx - ASIDE, y2 + dy - NEAR, x2 + dx + ASIDE, min(s.map.height - 1, y2 + dy + NEAR))
    end
    for _, place in ipairs(findPlaces(s, object, dx, dy)) do
        for _, one in ipairs(list) do
            local left, top, right, bottom = things[one.kind].box(one)
            findAround(s, left + place[1], top + place[2], right + place[1], bottom + place[2])
        end
        local isDone = change(s, function()
            for _, one in ipairs(list) do
                things[one.kind].move(one, place[1], place[2])
                one.isNew = true
            end
            if isMast then object.isWater = place.isWater end
            if object.kind == "pier" then
                object.surface = findSurface(s.map, object.x1, object.x2, object.surface + dy) or object.surface + dy
            end
            return kinds[object.kind].check(s, object)
        end)
        if isDone then
            local left, top = things[object.kind].box(object)
            local x, y = things[object.kind].tile(object)
            return x, y, left, top
        end
    end
end

local function stretchObject(s, object, side, by)
    local x1, y1, x2, y2 = things[object.kind].box(object)
    local list = object.kind == "ship" and side == "t" and findCarried(s, object) or { object }
    -- The stern and the bow of a ship are always an even number of rows high.
    local steps = object.kind == "ship" and side == "t" and { 0, 1, -1 } or { 0 }
    for _, step in ipairs(steps) do
        findAround(s, x1 + min(0, by), y1 + min(0, by + step), x2 + max(0, by), y2)
        local isDone = change(s, function()
            for i, one in ipairs(list) do
                if i == 1 then
                    if not things[one.kind].stretch(one, side, by + step) then return false end
                else
                    things[one.kind].move(one, 0, by + step)
                end
                one.isNew = true
            end
        end)
        if isDone then return things[object.kind].tile(object) end
    end
end

return function(tools)
    local brushes = {}
    for _, brush in ipairs(tools.brushes) do brushes[brush.name] = brush end

    -- Something that is on another object: `parts` returns { brush =, x1 =, y1 =, x2 =, y2 =, sides =, moves =, set = function } where
    -- set(dx, dy, side, by) takes it away without arguments, and moves or stretches it with them.
    local function part(s, brush, box, sides, moves, set)
        local found = { brush = brush, x1 = box[1], y1 = box[2], x2 = box[3] or box[1], y2 = box[4] or box[2], sides = sides, moves = moves }
        found.adapts = true
        function found.remove()
            s.lost = {}
            s.try(function() set() end)
        end
        function found.place(left, top, right, bottom)
            local side = left ~= found.x1 and right == found.x2 and "l" or right ~= found.x2 and left == found.x1 and "r"
                or top ~= found.y1 and bottom == found.y2 and "t" or bottom ~= found.y2 and top == found.y1 and "b"
            local by = side == "l" and left - found.x1 or side == "r" and right - found.x2 or side == "t" and top - found.y1
                or side == "b" and bottom - found.y2 or 0
            local x, y
            findAround(s, left, top, right, bottom)
            local isDone = change(s, function()
                x, y = set(side and 0 or left - found.x1, side and 0 or top - found.y1, side or nil, by)
                return x ~= nil
            end)
            if isDone then return x, y end
        end
        return found
    end

    -- Small things in front of an object, from the tile where they are.
    local function findParts(s, x, y)
        local map, tile, list = s.map, s.get(x, y), {}
        local object = s.find(x, y)
        if not object then return list end
        if object.kind == "ship" then
            for i, hole in ipairs(object.holes) do
                if hole[1] == x and hole[2] == y then
                    list[1] = part(s, brushes[hole[3] == 174 and "Gun port" or "Porthole"], { x, y }, "", "xy", function(dx, dy)
                        table.remove(object.holes, i)
                        if not dx then return end
                        local newX, newY = x + dx, y + dy
                        if map.get(newX, newY) ~= 121 then return end
                        local ship = s.find(newX, newY)
                        for _, other in ipairs(ship and ship.holes or {}) do
                            if abs(other[1] - newX) + abs(other[2] - newY) == 1 then return end
                        end
                        ship.holes[#ship.holes + 1] = { newX, newY, hole[3] == 575 and 189 or hole[3] }
                        return newX, newY
                    end)
                end
            end
            local length = object.hatches[x]
            local top = object.tops[x]
            if length and y >= top and y <= top + 1 + length then
                list[1] = part(s, brushes["Rope ladder"], { x, top, x, top + 1 + length }, "b", "x", function(dx, _, _, by)
                    object.hatches[x] = nil
                    if not dx then return end
                    for near = x + dx - 2, x + dx + 2 do if object.hatches[near] then return end end
                    object.hatches[x + dx] = max(1, length + by)
                    return x + dx, object.tops[x + dx]
                end)
            end
        end
        local isRope = tile == 83 or tile == 85
        if isRope and object.kind == "ship" and object.rope then
            local from = object.tops[object.x2] + 1
            list[1] = part(s, brushes["Rope ladder"], { x, from, x, from + object.rope - 1 }, "b", "", function(dx, _, _, by)
                object.rope = dx and max(2, object.rope + by) or nil
                return x, from
            end)
        elseif isRope and object.ropes and object.ropes[x] then
            local length = object.ropes[x]
            list[1] = part(s, brushes["Rope ladder"], { x, object.y + 2, x, object.y + 1 + length }, "b", "x", function(dx, _, _, by)
                object.ropes[x] = nil
                if not dx then return end
                local column = x + dx
                if column <= object.x1 or column >= object.x2 or object.at[column] then return end
                if object.ropes[column - 1] or object.ropes[column] or object.ropes[column + 1] then return end
                object.ropes[column], object.isNew = max(2, length + by), true
                return column, object.y + 2
            end)
        end
        if object.kind == "mast" and object.nest and y >= object.nest and y <= object.nest + 1 then
            list[1] = part(s, brushes["Crow's nest"], { object.x - 1, object.nest, object.x + 1, object.nest + 1 }, "", "y", function(_, dy)
                if not dy then
                    object.top, object.nest = object.nest + 2, nil
                    return
                end
                object.nest = object.nest + dy
                return object.x, object.nest
            end)
        end
        if object.kind == "pier" and object.bollards[x] and y >= object.y - 1 and y <= object.y then
            list[1] = part(s, brushes.Bollard, { x, object.y - 1, x, object.y }, "", "x", function(dx)
                object.bollards[x] = nil
                if not dx or object.bollards[x + dx] or object.posts[x + dx] then return end
                object.bollards[x + dx] = true
                return x + dx, object.y
            end)
        elseif object.kind == "pier" and object.posts[x] and y <= object.y and y >= object.y - object.posts[x] then
            local height = object.posts[x]
            list[1] = part(s, brushes.Post, { x, object.y - height, x, object.y - 1 }, "t", "x", function(dx, _, _, by)
                object.posts[x] = nil
                if not dx or object.bollards[x + dx] or object.posts[x + dx] then return end
                object.posts[x + dx], object.isNew = max(2, height - by), true
                return x + dx, object.y - 1
            end)
        end
        return list
    end

    local LADDER = { name = "Ladder", name_PL = "Drabina" }
    -- What is only a part of something bigger: a level of the deck, a ladder on a mast.
    local function findSections(s, object, x, y, list)
        if object.kind == "ship" and x >= object.x1 and x <= object.x2 and (y == object.tops[x] or y == object.tops[x] - 1) then
            local levels = rules.parts(object)
            for i, level in ipairs(levels) do
                if #levels > 1 and x >= level.x1 and x <= level.x2 then
                    local found = part(s, brushes.Deck, { level.x1, level.y - 1, level.x2, level.y }, "", "y", function(_, dy)
                        if not dy then return end
                        for column = level.x1, level.x2 do object.tops[column] = level.y + dy end
                        object.isNew = true
                        if rules.fixDeck(object, level.x1, level.x2, dy < 0 and -1 or 1) then return level.x1, object.tops[level.x1] end
                    end)
                    -- It gets as low as what is next to it. When all of that is higher, it gets as high, or the other one as low.
                    function found.remove()
                        local next
                        for _, other in ipairs({ levels[i - 1] or false, levels[i + 1] or false }) do
                            if other and (not next or other.y > next.y) then next = other end
                        end
                        if next.y > level.y then return brushes.Deck.place(tools, s.map, level.x1, level.y, level.x2, level.y, true, true) end
                        local function change(part, y)
                            return s.try(function()
                                for column = part.x1, part.x2 do object.tops[column] = y end
                                object.isNew = true
                                return rules.fixDeck(object, part.x1, part.x2, y < part.y and -1 or 1)
                            end)
                        end
                        return change(level, next.y) or change(next, level.y)
                    end
                    list[#list + 1] = found
                end
            end
        elseif object.kind == "mast" and object.rungs[y] then
            local first, last = y, y
            while object.rungs[first - 1] do first = first - 1 end
            while object.rungs[last + 1] do last = last + 1 end
            list[#list + 1] = part(s, LADDER, { object.x, first, object.x, last }, "tb", "y", function(_, dy, side, by)
                for row = first, last do object.rungs[row] = nil end
                if not dy then return end
                local from, to = first + dy + (side == "t" and by or 0), last + dy + (side == "b" and by or 0)
                from, to = max(from, object.nest and object.nest + 2 or object.top + 1), min(to, object.foot - 1)
                if from > to then return end
                for row = from, to do object.rungs[row] = true end
                return object.x, from
            end)
        end
    end

    local function describe(s, object)
        local kind = things[object.kind]
        local found = { brush = brushes[object.kind == "mast" and not object.nest and "Post" or kind.brush], moves = "xy" }
        found.x1, found.y1, found.x2, found.y2 = kind.box(object)
        found.sides, found.adapts = kind.sides, kind.adapts
        function found.remove()
            s.lost = {}
            -- What stands on a deck goes with it and doesn't fall on another ship.
            for column, row in pairs(object.tops or {}) do
                local other = s.find(column, row)
                if other and other ~= object and other.foot == row then s.lost[tools.key(column, row)] = 0 end
            end
            s.remove(object)
            s.commit()
        end
        -- Which objects go along: those on anything that goes, and those that stand on it.
        found.reach = REACH
        function found.measure()
            local goes = {}
            found.all = {}
            for _, one in ipairs(findCarried(s, object)) do
                local x1, y1, x2, y2 = things[one.kind].box(one)
                goes[one] = true
                table.insert(found.all, { x1, y1 })
                table.insert(found.all, { x2, y2 })
            end
            function found.bears(column, row)
                local other = s.find(column, row)
                return other ~= nil and goes[other] == true
            end
            function found.holds(column, row)
                local last = row + REACH
                while row < last and s.get(column, row) == wmEMPTY do row = row + 1 end
                -- On a pier in front of a ship it's the pier that holds it.
                return found.bears(column, row) and (not s.find(column, row + 1) or found.bears(column, row + 1))
            end
        end
        function found.place(left, top, right, bottom)
            local dx, dy = left - found.x1, top - found.y1
            local isMove, side = right - found.x2 == dx and bottom - found.y2 == dy, dx ~= 0 and "l" or dy ~= 0 and "t" or "r"
            local x, y, newLeft, newTop
            if isMove then
                x, y, newLeft, newTop = moveObject(s, object, dx, dy)
            else
                x, y = stretchObject(s, object, side, side == "l" and dx or side == "t" and dy or right - found.x2)
            end
            if not x then return end
            local x1, y1, x2, y2 = kind.box(object)
            function found.follow(column, row)
                if isMove then return newLeft - found.x1, newTop - found.y1 end
                if side == "t" then return 0, (object.kind == "ship" or row <= found.y1 + REACH) and y1 - found.y1 or 0 end
                if column >= x1 and column <= x2 then return 0, 0 end
            end
            return x, y, newLeft, newTop
        end
        return found
    end

    -- All that is in this place, from the front.
    return function(map, x, y)
        if not scene.kindOf[map.get(x, y)] then return {} end
        local s = scene.open(tools, map)
        local list = findParts(s, x, y)
        local objectsHere = s.at(x, y)
        for _, object in ipairs(objectsHere) do list[#list + 1] = describe(s, object) end
        for _, object in ipairs(objectsHere) do findSections(s, object, x, y, list) end
        return list
    end
end
