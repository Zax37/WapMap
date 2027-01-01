-- What level 8 is built of: ships, masts, sails, platforms on masts, crates, piers. How each is read from tiles and drawn by rules.
-- See brush/lib/scene.lua.

local key = include("terrain").key
local min, max, floor, abs = math.min, math.max, math.floor, math.abs
local WATER, DEEP = wmFILLED, 184
local STEP = 3 -- the least difference between two levels of a deck
local LOWEST = 4 -- rows of a ship under its lowest deck, with the deck
local LOW_END = 6 -- the same at the stern and at the bow, where the number of rows is always even
local LONGEST_ROPE = 40

local function toSet(...)
    local result = {}
    for _, list in ipairs({ ... }) do
        for _, value in ipairs(list) do result[value] = true end
    end
    return result
end
local function join(...)
    local result = {}
    for _, list in ipairs({ ... }) do
        for _, value in ipairs(list) do result[#result + 1] = value end
    end
    return result
end

local kinds = {}
local rules = {} -- what brushes need, too

local PLANKS = { 501, 502, 503, 504, 505, 506, 507, 513, 514, 518, 579 } -- of a pier
local LEGS = { 510, 512, 519, 520, 521, 526, 527 }
local isPlank, isLeg = toSet(PLANKS), toSet(LEGS)

-- Water has its surface in one row, the next one is the same, and the third is deadly.
function rules.surface(get, x1, x2, y1, y2)
    for y = y1, y2 do
        for x = x1, x2 do
            if get(x, y + 2) == DEEP then return y end
        end
    end
end
local function isInWater(get, x, y) return get(x, y + 1) == DEEP or get(x, y + 2) == DEEP end

-- Something that stands in columns x1 to x2 of water brings some of it when there's none, also next to it.
local function needWater(s, object, x1, x2, surface)
    for x = max(0, x1 - 1), min(s.map.width - 1, x2 + 1) do
        s.need({ { x, surface, WATER }, { x, surface + 1, WATER }, { x, surface + 2, DEEP } }, x >= x1 and x <= x2 and object or nil,
            function(get) return rules.isLevel(get, x, surface) end)
    end
end

-- Is water next to this column on the same level?
function rules.isLevel(get, x, surface)
    for y = surface - 1, surface + 5 do
        if y ~= surface + 2 and (get(x - 1, y) == DEEP or get(x + 1, y) == DEEP) then return false end
    end
    return true
end

local function hasDeepRow(s, surface) return surface + 2 < s.map.height end

local function countRope(get, x, y)
    local length = 0
    while get(x, y + length) == 83 or get(x, y + length) == 85 do length = length + 1 end
    return length
end
local function drawRope(put, x, y, length)
    for row = y, y + length - 1 do put(x, row, row == y + length - 1 and 85 or 83) end
end
-- What is left of a rope that was cut in one of these places, or 0.
local function cutRope(lost, x, y, length)
    for _, place in ipairs(lost) do
        if place[1] == x and place[2] >= y - 1 then length = min(length, place[2] - y) end
    end
    return length >= 2 and length or 0
end

-- Ships -------------------------------------------------------------------------------------------------------------------------
--
-- { x1 =, x2 =, bottom =, tops = { [x] = row of the deck }, holes = { { x, y, tile } }, hatches = { [x] = length of the ladder },
--   rope = length of the ladder under the bowsprit, nose = by how much the bowsprit is longer, tail = true with one more tile of the
--   figurehead }
-- x1 is the column of the stern, x2 of the bow. The bowsprit goes on for 6 columns, or 7 with a ladder.

local DECK = { 157, 536, 552, 553, 135, 136, 554, 555, 139 }
local RAILING = { 107, 546, 547, 148 }
local BOWSPRIT = { 140, 141, 142, 143, 145, 146, 147, 535, 206, 207, 208, 209, 210, 211, 212, 213, 214, 215 }
local EDGE = { 557, 119, 564, 123, 566, 572, 178, 182, 183, 590, 584, 188, 571 }
local HULL = {
    121, 189, 174, 560, 568, 165, 168, 169, 167, 176, 180, 149, 150, 158, 159, 556, 569, 542, 543, 544, 175, 179, 558, 559, 120, 124, 125,
    565, 571, 562, 561, 567, 573, 574, 151, 160, 161, 170, 171, 177, 181, 575,
}
local isDeck, isHull, isEdge = toSet(DECK), toSet(HULL, EDGE), toSet(EDGE)
local STANDS = toSet({ 101, 102, 104, 529 }) -- what can take the place of a deck
local isShip = toSet(DECK, RAILING, BOWSPRIT, HULL, EDGE)
local HULL_TILE = 121 -- the plain one

-- Do two tiles of ships next to each other belong to one ship? Others can be right before the bow or under the slanted ends.
local isFirst, isBowsprit, isRailing = toSet({ 546, 552, 557, 119, 564, 123, 566, 572 }), toSet(BOWSPRIT), toSet(RAILING)
local isOver = toSet({ 182, 557, 123, 572, 188 })
local function isOneShip(tile, next, isBelow)
    if isBelow then return not (isBowsprit[tile] or isBowsprit[next] or isRailing[next] or isOver[tile]) end
    return not isFirst[next] and (isBowsprit[next] or not isBowsprit[tile])
end

-- The first and the last column of a ship in a row under its deck.
local function sides(ship, y)
    local stern, bow = y - ship.tops[ship.x1], y - ship.tops[ship.x2]
    return ship.x1 + max(0, floor(stern / 2)), ship.x2 - max(0, floor((bow - 4) / 2))
end

local function readPart(get, x, y)
    local ship = { kind = "ship", bottom = 0, tops = {}, holes = {}, hatches = {}, nose = 0 }
    local list, seen, tops = { { x, y, get(x, y) } }, { [key(x, y)] = true }, {}
    for _, place in ipairs(list) do -- it grows on the way
        local i, j, tile = place[1], place[2], place[3]
        if isDeck[tile] then tops[i] = min(tops[i] or j, j) end
        if isHull[tile] then ship.bottom = max(ship.bottom, j) end
        if tile == 552 then ship.x1 = i elseif tile == 139 then ship.x2 = i end
        if tile == 536 then
            local length = 0
            while get(i, j + 2 + length) == 175 or get(i, j + 2 + length) == 179 do length = length + 1 end
            ship.hatches[i] = length
        end
        if tile == 535 then ship.rope = countRope(get, i, j + 1) elseif tile == 145 then ship.nose = ship.nose + 1 end
        ship.tail = ship.tail or tile == 215 or nil
        -- A row of plain hull goes at once, there's a lot of it.
        local from, to = i, i
        while tile == HULL_TILE and get(from - 1, j) == tile and not seen[key(from - 1, j)] do
            from = from - 1
            seen[key(from, j)] = true
        end
        while tile == HULL_TILE and get(to + 1, j) == tile and not seen[key(to + 1, j)] do
            to = to + 1
            seen[key(to, j)] = true
        end
        local function reach(column, row, next, isForward)
            local k = key(column, row)
            if isShip[next] and not seen[k] and isOneShip(isForward and tile or next, isForward and next or tile, row ~= j) then
                seen[k] = true
                list[#list + 1] = { column, row, next }
            end
        end
        reach(from - 1, j, get(from - 1, j), false)
        reach(to + 1, j, get(to + 1, j), true)
        for row = j - 1, j + 1, 2 do
            local last
            for column = from, to do
                local next = get(column, row)
                if next ~= HULL_TILE or last ~= next then reach(column, row, next, row > j) end
                if row < j and STANDS[next] and isHull[tile] then tops[column] = min(tops[column] or row, row) end
                last = next
            end
        end
    end
    if not ship.x1 or not ship.x2 then return end
    for column = ship.x1, ship.x2 do
        ship.tops[column] = tops[column]
        if not tops[column] then return end
    end
    -- The rest can be under planks of a pier.
    local function isUnderPier(column, row)
        repeat row = row - 1 until not isHull[get(column, row)] or seen[key(column, row)]
        return isPlank[get(column, row)] or isLeg[get(column, row)]
    end
    local row = ship.bottom
    while row <= ship.bottom + 1 do
        row = row + 1
        local left, right = sides(ship, row)
        for column = left, right do
            if isHull[get(column, row)] and isUnderPier(column, row) then ship.bottom = row end
        end
    end
    for column = ship.x1, ship.x2 do
        for j = tops[column] + 2, ship.bottom do
            local tile = get(column, j)
            if tile == 189 or tile == 174 or tile == 575 then ship.holes[#ship.holes + 1] = { column, j, tile } end
        end
    end
    ship.id = ship.x1 .. "," .. ship.bottom
    ship.seen = seen
    return ship
end

local function readShip(get, x, y)
    local ship = readPart(get, x, y)
    -- Under planks of a pier the way goes up.
    local isUnder = false
    while not ship and rules.kindOf(get(x, y)) do
        y = y - 1
        if not isShip[get(x, y)] then
            isUnder = true
        elseif isUnder then
            ship, isUnder = readPart(get, x, y), false
        end
    end
    return ship
end

-- Parts of the deck that lie on one level.
local function parts(ship)
    local list = {}
    for x = ship.x1, ship.x2 do
        local last, y = list[#list], ship.tops[x]
        if last and last.y == y then last.x2 = x else list[#list + 1] = { x1 = x, x2 = x, y = y } end
    end
    return list
end
rules.parts = parts

-- The fewest columns that a part of the deck can have. Its ends need some, and so does the side of a higher part that can be seen
-- on its left. The stern and the bow are slanted, so the higher they are above the next part, the longer they have to be.
local function narrowest(list, i)
    local part, before, after = list[i], list[i - 1], list[i + 1]
    local isWall, isOpen = not before or before.y > part.y, not after or after.y > part.y
    local least = isWall and (isOpen and 4 or 3) or isOpen and 3 or 1
    if not before and after and isOpen then least = max(least, floor((after.y - part.y + 2) / 2) + 3) end
    if before and not after and isWall then least = max(least, 5 + max(0, floor((before.y - part.y - 3) / 2))) end
    return least
end

-- Is there room at the waterline between the slanted stern and bow?
local function isLongEnough(ship)
    local stern, bow = ship.bottom - ship.tops[ship.x1], ship.bottom - ship.tops[ship.x2]
    return ship.x2 - ship.x1 >= floor(stern / 2) + floor((bow - 4) / 2) + 4
end

-- Makes the deck right: its levels differ enough and no part is too narrow. Columns from x1 to x2 are what a brush has changed, so
-- others give way to them. `first` is 1 when a level is rather to be lower than higher. Returns false when it can't be done.
function rules.fixDeck(ship, x1, x2, first)
    local tops = ship.tops
    local function fits(from, to, y)
        local rows = ship.bottom - y + 1
        local isEnd = from == ship.x1 or to == ship.x2
        if rows < (isEnd and LOW_END or LOWEST) or isEnd and rows % 2 == 1 then return false end
        for _, x in ipairs({ from - 1, to + 1 }) do
            if tops[x] and tops[x] ~= y and abs(tops[x] - y) < STEP then return false end
        end
        return true
    end
    -- Moves a part to the nearest level where it can be.
    local function level(from, to)
        local y = tops[from]
        if fits(from, to, y) then return true end
        for step = 1, STEP do
            for _, dy in ipairs({ step * first, -step * first }) do
                if fits(from, to, y + dy) then
                    for x = from, to do tops[x] = y + dy end
                    return true
                end
            end
        end
        return false
    end
    for _ = 1, 100 do
        if x1 and not level(x1, x2) then return false end
        local list, isRight = parts(ship), true
        for i, part in ipairs(list) do
            local isAsked = x1 and part.x1 <= x2 and part.x2 >= x1
            if isAsked then x1, x2 = part.x1, part.x2 end
            if part.x2 - part.x1 + 1 < narrowest(list, i) then
                isRight = false
                if isAsked then
                    if x2 < ship.x2 and (x1 == ship.x1 or (x2 - x1) % 2 == 0) then
                        x2 = x2 + 1
                        tops[x2] = tops[x1]
                    elseif x1 > ship.x1 then
                        x1 = x1 - 1
                        tops[x1] = tops[x2]
                    else
                        return false
                    end
                else
                    -- What is left beside it joins one of its neighbours.
                    local before, after = list[i - 1], list[i + 1]
                    if not before and not after then return false end
                    local other = before or after
                    if before and after then
                        if x1 and after.x1 == x1 then
                            other = after
                        elseif not (x1 and before.x2 == x2) and abs(after.y - part.y) < abs(before.y - part.y) then
                            other = after
                        end
                    end
                    for x = part.x1, part.x2 do tops[x] = other.y end
                    if x1 and other.x1 <= x2 and other.x2 >= x1 then x1, x2 = min(x1, part.x1), max(x2, part.x2) end
                end
                break
            end
        end
        if isRight then
            for i, part in ipairs(list) do
                if isRight and not fits(part.x1, part.x2, part.y) then
                    isRight = false
                    if not level(part.x1, part.x2) then
                        local other = list[i - 1] or list[i + 1]
                        if not other then return false end
                        for x = part.x1, part.x2 do tops[x] = other.y end
                    end
                end
            end
        end
        if isRight then return isLongEnough(ship) end
    end
    return false
end

-- Columns of a deck around `x` where something can stand, or nothing if it can't stand there. A mast needs one more at an end.
function rules.standing(ship, x, isMast)
    local list = parts(ship)
    for i, part in ipairs(list) do
        if x >= part.x1 and x <= part.x2 then
            local before, after = list[i - 1], list[i + 1]
            local from = part.x1 + ((not before or before.y > part.y) and 2 or 1) + (isMast and not before and 1 or 0)
            local to = part.x2 - ((not after or after.y > part.y) and 1 or 0) - (isMast and 1 or 0)
            if x >= from and x <= to then return from, to, part.y end
            return
        end
    end
end

-- Rows of the stern and of the bow: `row` is counted from the deck, `left` tells how many are under it. Returns how far from the
-- corner the first of the tiles is.
local function sternRow(row, left)
    if row == 0 then return 0, { 552, 553 } end
    if row == 1 then return 0, { 557, 558, 559 } end
    if row == 2 then return 1, { 119, 120 } end
    if row == 3 then return 1, { 557, 124, 125 } end
    local far = floor(row / 2)
    if left == 0 then return far, { 572, 573, 574 } end
    if left == 1 then return far, { 566, 567 } end
    if left == 2 then return far, { 123, 561, 562 } end
    if left == 3 then return far, { 564, 565 } end
    if row % 2 == 0 then return far, { 119, 565 } end
    return far, { 557, 571, 562 }
end
local function bowRow(row, left)
    if row == 0 then return 0, { 139, 140, 141, 142, 143 } end
    if row == 1 then return 1, { 151, 206, 207, 208 } end
    if row == 2 then return -1, { 160, 161, 209, 210, 211, 212 } end
    if row == 3 then return -1, { 170, 171, 213, 214 } end
    local far = -floor((row - 4) / 2)
    if left == 0 then return far, { 188 } end
    if left == 1 then return far, { 584 } end
    if left == 2 then return far - 1, { 177, 182 } end
    if left == 3 then return far - 1, { 177, 590 } end
    if row % 2 == 0 then return far - 1, { 177, 178 } end
    return far - 1, { 181, 182 }
end
-- How many columns there are in front of the bow.
function rules.nose(ship) return 6 + ship.nose + (ship.rope and 1 or 0) end

local function drawShip(s, ship, put)
    local tops, bottom, list = ship.tops, ship.bottom, parts(ship)
    local inside = {}
    local function hull(x, y, tile)
        inside[key(x, y)] = nil
        put(x, y, tile, "hull")
    end
    for x = ship.x1, ship.x2 do
        for y = tops[x] + 2, bottom do
            local left, right = sides(ship, y)
            if x >= left and x <= right then
                put(x, y, 121, "hull")
                inside[key(x, y)] = true
            end
        end
    end
    local function solid(x, y, tile)
        inside[key(x, y)] = nil
        put(x, y, tile)
    end
    for i, part in ipairs(list) do
        local before, after = list[i - 1], list[i + 1]
        local y, isWall, isOpen = part.y, not before or before.y > part.y, not after or after.y > part.y
        local last = part.x2 + (isOpen and 0 or 1) -- it can be seen under the corner of a higher part
        for x = part.x1, last do
            if x < part.x2 or not isOpen then put(x, y - 1, 107, "deck") end
            put(x, y, 157, "deck")
            solid(x, y + 1, 560)
        end
        if isWall then
            put(part.x1, y - 1, 546)
            put(part.x1, y, before and 135 or 552)
            put(part.x1 + 1, y, before and 136 or 553)
        end
        if isOpen then
            put(part.x2 - 1, y - 1, 547, "deck")
            put(part.x2 - 1, y, 554, "deck")
            put(part.x2, y, after and 555 or 139)
            if after then
                solid(part.x2 + 1, y, 556)
                solid(part.x2 + 1, y + 1, 569)
                for row = y + 2, after.y do solid(part.x2, row, 568) end
                solid(part.x2, after.y + 1, 165)
            end
        else
            solid(last, y - 1, 148)
            solid(last + 1, y, 158)
            solid(last + 1, y + 1, 560)
            solid(last + 2, y, 159)
            solid(last + 2, y + 1, 169)
        end
        if isWall and before then
            solid(part.x1, y + 1, 167)
            solid(part.x1 + 1, y + 1, 149)
            solid(part.x1 + 2, y + 1, 150)
            for row = y + 2, before.y - 1 do
                if row < before.y - 1 then solid(part.x1, row, 167) end
                solid(part.x1 + 1, row, 176)
                solid(part.x1 + 2, row, 180)
            end
        end
    end
    for row = 0, bottom - tops[ship.x1] do
        local far, tiles = sternRow(row, bottom - tops[ship.x1] - row)
        for i, tile in ipairs(tiles) do
            if row == 0 then put(ship.x1 + far + i - 1, tops[ship.x1], tile) else hull(ship.x1 + far + i - 1, tops[ship.x1] + row, tile) end
        end
    end
    for row = 0, bottom - tops[ship.x2] do
        local far, tiles = bowRow(row, bottom - tops[ship.x2] - row)
        for i, tile in ipairs(tiles) do
            local x, y = ship.x2 + far + i - 1, tops[ship.x2] + row
            if x > ship.x2 or row == 0 then put(x, y, tile) else hull(x, y, tile) end
        end
    end
    local nose, y = ship.x2 + rules.nose(ship), tops[ship.x2]
    for x = ship.x2 + 5, nose - 2 do put(x, y, 145) end
    put(nose - 1, y, 146)
    put(nose, y, 147)
    if ship.tail then put(ship.x2 + 3, y + 3, 215) end
    if ship.rope then
        put(nose - 2, y - 1, 589)
        put(nose - 2, y, 535)
        drawRope(put, nose - 2, y + 1, ship.rope)
    end
    for x, length in pairs(ship.hatches) do
        local y = tops[x]
        put(x, y, 536)
        solid(x - 1, y + 1, 542)
        solid(x, y + 1, 543)
        solid(x + 1, y + 1, 544)
        for row = 1, length do solid(x, y + 1 + row, row == length and row > 1 and 179 or 175) end
    end
    for _, hole in ipairs(ship.holes) do
        if inside[key(hole[1], hole[2])] then put(hole[1], hole[2], hole[3], "hull") end
    end
    local left, right = sides(ship, bottom)
    needWater(s, ship, left, right, bottom)
end

-- Ladders on the side of a ship and holes go away when there's no room for them any more.
local function checkShip(s, ship)
    for x, length in pairs(ship.hatches) do
        local from, to, y = rules.standing(ship, x)
        local isHigher = from and from > ship.x1 + 2 and ship.tops[from - 2] == y -- its side can be seen on the left
        if not from or x <= from + (isHigher and 1 or 0) or x == to and (ship.tops[x + 1] or y + 1) >= y then
            ship.hatches[x] = nil
        else
            length = min(length, ship.bottom - y - 1)
            for row = y + 2, y + 1 + length do
                local left, right = sides(ship, row)
                if x < left + 3 or x > right - 3 then length = min(length, row - y - 2) end
            end
            ship.hatches[x] = length >= 1 and length or nil
        end
    end
    local list = {}
    for _, hole in ipairs(ship.holes) do
        local x, y = hole[1], hole[2]
        if x >= ship.x1 and x <= ship.x2 and y >= ship.tops[x] + 2 and (y < ship.bottom or hole[3] == 575) then
            local left, right = sides(ship, y)
            if x >= left + 3 and x <= right - 3 then list[#list + 1] = hole end
        end
    end
    ship.holes = list
    return hasDeepRow(s, ship.bottom) and isLongEnough(ship)
end

local function linkShip(s, ship)
    for x = ship.x1, ship.x2 do
        local tile = s.get(x, ship.tops[x])
        if tile == 529 or tile == 102 then s.find(x, ship.tops[x]) end
        for y = ship.tops[x] + 2, ship.bottom do
            local kind = rules.kindOf(s.get(x, y))
            if kind == "pier" or kind == "mast" then s.find(x, y) end
        end
    end
end

-- A ship without some places: a hole can't be there, so what is above it goes, too, and the deck is lower. Where nothing would be
-- left, the ship is cut in two, and both parts get a new stern or bow.
local function cutShip(s, ship, lost)
    local tops, bottom = ship.tops, ship.bottom
    local lowest, isCut = {}, false
    local x1, x2 = ship.x1, ship.x2
    if ship.rope then
        local rope = cutRope(lost, ship.x2 + rules.nose(ship) - 2, tops[ship.x2] + 1, ship.rope)
        if rope ~= ship.rope then ship.rope = rope > 0 and rope or nil end
    end
    local holes = {}
    for _, hole in ipairs(ship.holes) do holes[key(hole[1], hole[2])] = true end
    for _, place in ipairs(lost) do
        local x, y, tile = place[1], place[2], place[3]
        local row = x <= ship.x2 and x >= ship.x1 and y - tops[x] or 0
        if s.lost[key(x, y)] ~= true and holes[key(x, y)] then
            -- Only what was in front.
            holes[key(x, y)] = nil
            s.lost[key(x, y)] = nil
        elseif s.lost[key(x, y)] ~= true and ship.hatches[x] and y >= tops[x] and (tile == 536 or tile == 543 or tile == 175 or tile == 179) then
            local length = min(ship.hatches[x], row - 2)
            ship.hatches[x] = length >= 1 and length or nil
            s.lost[key(x, y)] = nil
        elseif tile == 83 or tile == 85 or tile == 589 then
            s.lost[key(x, y)] = true
        elseif x > ship.x2 then
            -- The bowsprit or the figurehead: the ship gets shorter.
            local far = y - tops[ship.x2]
            x2 = min(x2, x - 1 - (far <= 0 and rules.nose(ship) or far <= 2 and 4 or 2))
        else
            lowest[x] = max(lowest[x] or y, y)
        end
    end
    local list = {}
    for _, hole in ipairs(ship.holes) do if holes[key(hole[1], hole[2])] then list[#list + 1] = hole end end
    ship.holes = list

    -- Near the slanted ends the ship gets shorter.
    for _, place in ipairs(lost) do
        local x, y = place[1], place[2]
        if lowest[x] then
            local stern, bow = y - tops[ship.x1], y - tops[ship.x2]
            local left, right = ship.x1 + max(0, floor(stern / 2)), ship.x2 - max(0, floor((bow - 4) / 2))
            if x <= left + 4 then
                x1 = max(x1, x - max(0, floor(stern / 2)) + 1)
            elseif x >= right - 4 then
                x2 = min(x2, x - 1 - (bow < 0 and 0 or bow == 0 and rules.nose(ship) or bow <= 2 and 4 or bow == 3 and 2 or -floor((bow - 4) / 2)))
            end
        end
    end

    -- Elsewhere the deck gets lower.
    local pieces, piece = {}, nil
    for x = x1, x2 do
        local y = lowest[x] and max(lowest[x] + 2, tops[x] + STEP) or tops[x]
        if y > bottom - LOWEST + 1 then
            piece, isCut = nil, true
        else
            if not piece then
                piece = { kind = "ship", id = ship.id .. " " .. x, x1 = x, bottom = bottom, tops = {}, holes = ship.holes, hatches = {}, nose = 0 }
                pieces[#pieces + 1] = piece
            end
            piece.x2, piece.tops[x] = x, y
            piece.hatches[x] = ship.hatches[x]
        end
    end
    local result = {}
    for _, part in ipairs(pieces) do
        if part.x2 == ship.x2 then
            part.rope, part.nose = ship.rope, ship.nose
        elseif part.x2 < x2 then
            -- The bowsprit has to fit before what was cut.
            local nose = rules.nose(part)
            for x = part.x2 - nose + 1, part.x2 do part.tops[x] = nil end
            part.x2 = part.x2 - nose
        end
        -- An edge of the deck sticks out over what is lower on its right.
        for x = part.x1 + 1, part.x2 do
            if part.tops[x] > part.tops[x - 1] and lowest[x] and x - 1 > part.x1 then part.tops[x - 1] = part.tops[x] end
        end
        if part.x2 - part.x1 >= LOW_END and rules.fixDeck(part, nil, nil, 1) then result[#result + 1] = part end
    end
    return result
end

kinds.ship = {
    tiles = join(DECK, RAILING, BOWSPRIT, HULL, EDGE), order = 1,
    read = readShip, link = linkShip, check = checkShip, draw = drawShip, cut = cutShip,
}

-- Masts -------------------------------------------------------------------------------------------------------------------------
--
-- { x =, top =, foot =, isWater = it stands in water, nest = row of the crow's nest or nothing, rungs = { [row] = true } }
-- Above the nest a mast is thin. Without a nest it's a post.

local THIN = toSet({ 32, 33, 34 })
local RUNGS = toSet({ 33, 516, 524, 525, 580, 508 })
local MAST = { 32, 33, 34, 37, 509, 82, 84, 515, 516, 523, 524, 528, 529, 580, 583, 586 }
local isMast = toSet(MAST, { 585, 57, 548, 525, 532, 539, 508 }) -- also behind a sail or a platform

local function readMast(get, x, y)
    local tile = get(x, y)
    if tile == 36 or tile == 40 then x = x + 1 elseif tile == 38 or tile == 42 then x = x - 1 end
    if not isMast[get(x, y)] then return end
    local top, foot = y, y
    local function goesOn(row, step) -- also behind planks of a pier
        return isMast[get(x, row + step)] or isPlank[get(x, row + step)] and isMast[get(x, row + 2 * step)]
    end
    while goesOn(top, -1) and get(x, top) ~= 32 and get(x, top - 1) ~= 529 and get(x, top - 1) ~= 528 do top = top - 1 end
    while goesOn(foot, 1) and get(x, foot) ~= 529 and get(x, foot) ~= 528 do foot = foot + 1 end
    local last = get(x, foot)
    if last ~= 529 and last ~= 528 or foot - top < 2 then return end
    local mast = { kind = "mast", id = x .. "," .. foot, x = x, top = top, foot = foot, isWater = last == 528, rungs = {} }
    for row = top, foot do
        local own = get(x, row)
        if own == 37 then mast.nest = row end
        if RUNGS[own] then mast.rungs[row] = true end
        if own == 548 then mast.rungs[row] = true end
    end
    return mast
end

-- Rows where a mast is thick and nothing stands in the way of a sail or a platform with this many rows.
function rules.carries(mast, y, rows)
    return y >= (mast.nest and mast.nest + 2 or mast.top + 1) and y + rows - 1 <= mast.foot - 3
end

-- The ship that something in this column stands on: of two, the one with its deck nearer to the row `foot`.
local function findShip(s, x, foot, isMast)
    local best, row, first, last
    for ship in s.each("ship") do
        if x >= ship.x1 and x <= ship.x2 then
            local from, to, y = rules.standing(ship, x, isMast)
            if from and (not row or abs(y - foot) < abs(row - foot)) then best, row, first, last = ship, y, from, to end
        end
    end
    return best, row, first, last
end

local function checkMast(s, mast)
    if not mast.isWater then
        local ship, y = findShip(s, mast.x, mast.foot, true)
        if not ship then return false end
        if s.lost and y > mast.foot and s.lost[key(mast.x, mast.foot)] then return false end
        mast.foot = y
    elseif not hasDeepRow(s, mast.foot - 1) then
        return false
    end
    if mast.nest and (mast.nest - mast.top < 2 or mast.foot - mast.nest < 4) then return false end
    if mast.isNew then
        for other in s.each("mast") do
            if other ~= mast and abs(other.x - mast.x) < 3 and other.top <= mast.foot and other.foot >= mast.top then return false end
        end
    end
    return mast.nest ~= nil or mast.foot - mast.top >= 2
end

local function drawMast(s, mast, put)
    local x, rungs, nest, foot = mast.x, mast.rungs, mast.nest, mast.foot
    local yards, floors = {}, {}
    for _, object in ipairs(s.objects) do
        if object.at and object.at[x] then (object.kind == "sail" and yards or floors)[object.y] = true end
    end
    -- Is there a ladder in this row? It doesn't end right above something else.
    for row = foot - 3, mast.isWater and 0 or foot - 2 do
        if rungs[row] then rungs[row + 1] = true end
    end
    local thick = nest and nest + 2 or mast.top
    local function hasRung(row)
        if row < thick or row > foot - 1 or floors[row - 1] or floors[row - 2] then return false end
        if yards[row] then return false end
        if yards[row - 1] then return rungs[row] and rungs[row + 1] or false end
        if rungs[row] then return true end
        return yards[row + 1] and row > thick and rungs[row - 1] and not yards[row - 1] or false
    end
    for row = mast.top, foot do
        local tile
        local was = row > thick and hasRung(row - 1)
        if nest and row < nest then
            tile = row == mast.top and 32 or rungs[row] and 33 or 34
        elseif row == nest then
            tile = 37
            put(x - 1, row, 36)
            put(x + 1, row, 38)
            put(x - 1, row + 1, 40)
            put(x + 1, row + 1, 42)
        elseif nest and row == nest + 1 then
            tile = 509
        elseif row == foot then
            tile = mast.isWater and 528 or 529
        elseif yards[row] then
            tile = hasRung(row + 1) and 548 or 585
        elseif yards[row - 1] then
            tile = hasRung(row) and 525 or 57
        elseif floors[row] then
            tile = was and 508 or 532
        elseif floors[row - 1] then
            tile = 539
        elseif row == foot - 1 then
            tile = mast.isWater and (hasRung(row) and 580 or 523) or hasRung(row) and 524 or 84
        elseif row == mast.top then
            tile = hasRung(row + 1) and 583 or 515
        else
            tile = hasRung(row) and 516 or was and 586 or 82
        end
        put(x, row, tile, tile == 82 and "post" or nil)
    end
    if mast.isWater then needWater(s, mast, x, x, foot - 1) end
end

local function linkMast(s, mast)
    if not mast.isWater then s.find(mast.x, mast.foot + 1) end
    for row = mast.top - 1, mast.foot do -- one can also begin right under a yard
        local kind = rules.kindOf(s.get(mast.x, row))
        if kind and kind ~= "mast" and kind ~= "ship" then s.find(mast.x, row) end -- a pier can be in front of it
    end
end

-- What is above a cut falls.
local function cutMast(_, mast, lost)
    local last = 0
    for _, place in ipairs(lost) do
        last = max(last, place[2])
        if place[1] ~= mast.x then last = max(last, mast.nest + 1) end
    end
    if last >= mast.foot - 1 then return end
    if mast.nest and last >= mast.nest - 2 then
        last = max(last, mast.nest + 1)
        mast.nest = nil
    end
    mast.top = last + 1
    return { mast }
end

kinds.mast = {
    tiles = join(MAST, { 36, 38, 40, 42 }), order = 2, covers = "deck",
    read = readMast, link = linkMast, check = checkMast, draw = drawMast, cut = cutMast,
}

-- Sails -------------------------------------------------------------------------------------------------------------------------
--
-- { x1 =, x2 =, y = row of the yard, ropes = { [x] = length of a ladder }, at = { [x] = true } for masts that carry it }

local YARD = { 44, 45, 46, 48, 49, 50, 51, 52, 53, 534, 585, 548 }
local CLOTH = { 55, 56, 58, 59, 60, 61, 62, 63, 57, 525 }
local isYard, isCloth, isLower = toSet(YARD), toSet(CLOTH), toSet({ 65, 66, 67, 68 })
local UNDER = { [45] = 55, [46] = 56, [48] = 58, [49] = 59, [50] = 60, [51] = 61, [52] = 63, [534] = 62 }
local LOWER = { [48] = 65, [49] = 66 }
local SIDE = 5 -- the fewest columns on each side of a mast: 44 45 46 48 49, 48 49 50 52 53
rules.SIDE = SIDE

local function readSail(get, x, y)
    local tile = get(x, y)
    y = isYard[tile] and y or isCloth[tile] and y - 1 or y - 2
    if not isYard[get(x, y)] then return end
    local x1, x2 = x, x
    while get(x1, y) ~= 44 and isYard[get(x1 - 1, y)] and get(x1 - 1, y) ~= 53 do x1 = x1 - 1 end
    while get(x2, y) ~= 53 and isYard[get(x2 + 1, y)] and get(x2 + 1, y) ~= 44 do x2 = x2 + 1 end
    if get(x1, y) ~= 44 or get(x2, y) ~= 53 then return end
    local sail = { kind = "sail", id = x1 .. "," .. y, x1 = x1, x2 = x2, y = y, ropes = {}, first = {} }
    for column = x1, x2 do
        local own = get(column, y)
        if own == 534 then sail.ropes[column] = countRope(get, column, y + 2) end
        sail.first[column - x1] = own == 585 and 548 or own
    end
    return sail
end

-- Tiles of a yard with masts in columns `masts`, or nothing when it can't be made: sails consist of pairs of tiles, so two masts
-- need an even number of columns between them, or at least 7. Under ladders there's no sail.
local function layOut(x1, x2, masts, ropes)
    local yard = {}
    local function fill(from, to, tile) for x = from, to do yard[x] = tile end end
    local function pairsFrom(x, count) for i = 0, count - 1 do yard[x + 2 * i], yard[x + 2 * i + 1] = 48, 49 end end
    local function isBare(from, to, bareFrom, bareTo)
        for x in pairs(ropes) do
            if x >= from and x <= to and (x < bareFrom or x > bareTo) then return false end
        end
        return true
    end
    local count = #masts
    if count == 0 then return end
    local left, right = masts[1] - x1, x2 - masts[count]
    if left < SIDE or right < SIDE then return end
    local function most(n) return max(1, min(floor((n - 3) / 2), 1 + floor((n - 1) / 6))) end
    local isDone = false
    for n = most(left), 1, -1 do
        local first = masts[1] - 2 * n -- where the sail begins
        if not isDone and isBare(x1, masts[1], x1 + 2, first - 2) then
            fill(x1 + 2, first - 2, 51)
            yard[x1], yard[x1 + 1], yard[first - 1] = 44, 45, 46
            pairsFrom(first, n)
            isDone = true
        end
    end
    if not isDone then return end
    isDone = false
    for n = most(right), 1, -1 do
        local last = masts[count] + 2 * n
        if not isDone and isBare(masts[count], x2, last + 2, x2 - 2) then
            fill(last + 2, x2 - 2, 51)
            yard[x2], yard[x2 - 1], yard[last + 1] = 53, 52, 50
            pairsFrom(masts[count] + 1, n)
            isDone = true
        end
    end
    if not isDone then return end
    for i = 2, count do
        local from, to = masts[i - 1] + 1, masts[i] - 1
        local width = to - from + 1
        isDone = false
        if width >= 2 and width % 2 == 0 and width < 12 and isBare(from, to, 0, -1) then
            pairsFrom(from, width / 2)
            isDone = true
        end
        for n = 2, 1, -1 do
            if not isDone and width >= 4 * n + 2 and isBare(from, to, from + 2 * n + 1, to - 2 * n - 1) then
                pairsFrom(from, n)
                yard[from + 2 * n], yard[to - 2 * n] = 50, 46
                fill(from + 2 * n + 1, to - 2 * n - 1, 51)
                pairsFrom(to - 2 * n + 1, n)
                isDone = true
            end
        end
        if not isDone then return end
    end
    for x in pairs(ropes) do yard[x] = 534 end
    return yard
end

-- Masts that go through rows `y` to `y + rows - 1` of columns between x1 and x2. Returns nothing when one of them can't.
local function findMasts(s, x1, x2, y, rows)
    local list, at = {}, {}
    for mast in s.each("mast") do
        if mast.x >= x1 and mast.x <= x2 and mast.top <= y + 1 and mast.foot >= y then
            if not rules.carries(mast, y, rows) or at[mast.x] then return end
            list[#list + 1], at[mast.x] = mast.x, true
        end
    end
    table.sort(list)
    return list, at
end

local function checkSail(s, sail)
    local masts, at = findMasts(s, sail.x1, sail.x2, sail.y, 3)
    sail.at = at
    if not masts then return false end
    -- When nothing has changed, it stays as it was read.
    local first, isSame = sail.first, sail.first ~= nil and sail.first[sail.x2 - sail.x1] == 53
    for x = sail.x1, isSame and sail.x2 or sail.x1 - 1 do
        local tile = first[x - sail.x1]
        if (tile == 548) ~= (at[x] == true) or (tile == 534) ~= (sail.ropes[x] ~= nil) then isSame = false end
    end
    if isSame then
        sail.yard = {}
        for x = sail.x1, sail.x2 do sail.yard[x] = not at[x] and first[x - sail.x1] or nil end
    else
        sail.yard = layOut(sail.x1, sail.x2, masts, sail.ropes)
    end
    return sail.yard ~= nil
end

local function drawSail(_, sail, put)
    if not sail.yard then return end
    local y = sail.y
    for x = sail.x1, sail.x2 do
        local tile = sail.yard[x]
        if tile then
            put(x, y, tile)
            if UNDER[tile] then put(x, y + 1, UNDER[tile]) end
            if LOWER[tile] then put(x, y + 2, LOWER[tile]) end
            if tile == 534 then drawRope(put, x, y + 2, sail.ropes[x]) end
        end
    end
end

local function linkMasts(s, object)
    for x = object.x1, object.x2 do
        local tile = s.get(x, object.y)
        if tile == 585 or tile == 548 or tile == 532 or tile == 508 then s.find(x, object.y + 2) end
    end
end

-- What is left of something that hangs on masts: each part without lost columns that still has a mast, `side` columns from its ends.
local function cutHanging(object, lost, side, fits)
    local gone = {}
    for _, place in ipairs(lost) do
        local x, y = place[1], place[2]
        local isRope = place[3] == 83 or place[3] == 85
        if not isRope then gone[x] = true end
        if object.ropes[x] and isRope then
            local length = cutRope(lost, x, object.y + 2, object.ropes[x])
            object.ropes[x] = length > 0 and length or nil
        end
    end
    local result = {}
    local function try(x1, x2)
        while x1 <= x2 and gone[x1] do x1 = x1 + 1 end
        while x2 >= x1 and gone[x2] do x2 = x2 - 1 end
        if x1 > x2 then return end
        for x = x1, x2 do
            if gone[x] then
                try(x1, x - 1)
                return try(x + 1, x2)
            end
        end
        local masts, ropes = {}, {}
        for x in pairs(object.at) do if x >= x1 and x <= x2 then masts[#masts + 1] = x end end
        table.sort(masts)
        if #masts == 0 then return end
        if masts[1] - x1 < side then return try(masts[1] + 1, x2) end
        if x2 - masts[#masts] < side then return try(x1, masts[#masts] - 1) end
        for x, length in pairs(object.ropes) do if x > x1 and x < x2 then ropes[x] = length end end
        local part = { kind = object.kind, id = object.id .. " " .. x1, x1 = x1, x2 = x2, y = object.y, ropes = ropes }
        if not fits(part, masts) then
            part.ropes = {}
            if not fits(part, masts) then return end
        end
        result[#result + 1] = part
    end
    try(object.x1, object.x2)
    return result
end

local function cutSail(_, sail, lost)
    return cutHanging(sail, lost, SIDE, function(part, masts) return layOut(part.x1, part.x2, masts, part.ropes) end)
end

kinds.sail = {
    tiles = join(YARD, CLOTH, { 65, 66, 67, 68 }), order = 3,
    read = readSail, link = linkMasts, check = checkSail, draw = drawSail, cut = cutSail,
}

-- Platforms on masts ------------------------------------------------------------------------------------------------------------
--
-- { x1 =, x2 =, y =, ropes =, at = } as for sails.

local UPPER, FRONT = { 530, 531, 532, 533, 508 }, { 537, 538, 539, 540, 541 }
local isUpper, isFront = toSet(UPPER), toSet(FRONT)
rules.NARROWEST = 4

-- Is it a tile of the highest row of a sail or a platform?
function rules.isTop(tile) return isYard[tile] or isUpper[tile] or false end

local function readPlatform(get, x, y)
    if isFront[get(x, y)] then y = y - 1 end
    if not isUpper[get(x, y)] then return end
    local x1, x2 = x, x
    while get(x1, y) ~= 530 and isUpper[get(x1 - 1, y)] and get(x1 - 1, y) ~= 533 do x1 = x1 - 1 end
    while get(x2, y) ~= 533 and isUpper[get(x2 + 1, y)] and get(x2 + 1, y) ~= 530 do x2 = x2 + 1 end
    if get(x1, y) ~= 530 or get(x2, y) ~= 533 then return end
    local platform = { kind = "platform", id = x1 .. "," .. y, x1 = x1, x2 = x2, y = y, ropes = {} }
    for column = x1, x2 do
        if get(column, y + 1) == 540 then platform.ropes[column] = countRope(get, column, y + 2) end
    end
    return platform
end

local function checkPlatform(s, platform)
    local masts, at = findMasts(s, platform.x1, platform.x2, platform.y, 2)
    platform.at = at
    if not masts or #masts == 0 or masts[1] == platform.x1 or masts[#masts] == platform.x2 then return false end
    for x in pairs(platform.ropes) do if at[x] or x <= platform.x1 or x >= platform.x2 then platform.ropes[x] = nil end end
    return platform.x2 - platform.x1 + 1 >= rules.NARROWEST
end

local function drawPlatform(_, platform, put)
    local x1, x2, y = platform.x1, platform.x2, platform.y
    for x = x1, x2 do
        if not (platform.at and platform.at[x]) then
            put(x, y, x == x1 and 530 or x == x2 and 533 or 531)
            put(x, y + 1, x == x1 and 537 or x == x2 and 541 or platform.ropes[x] and 540 or 538)
            if platform.ropes[x] then drawRope(put, x, y + 2, platform.ropes[x]) end
        end
    end
end

local function cutPlatform(_, platform, lost)
    return cutHanging(platform, lost, 1, function(part) return part.x2 - part.x1 + 1 >= rules.NARROWEST end)
end

kinds.platform = {
    tiles = join(UPPER, FRONT), order = 3,
    read = readPlatform, link = linkMasts, check = checkPlatform, draw = drawPlatform, cut = cutPlatform,
}

-- A ladder belongs to what it hangs from.
kinds.rope = {
    tiles = { 83, 85, 589 },
    read = function(get, x, y)
        if get(x, y) == 589 then return get(x, y + 1) == 535 and readShip(get, x, y + 1) or nil end
        while get(x, y) == 83 or get(x, y) == 85 do y = y - 1 end
        local tile = get(x, y)
        if tile == 62 then return readSail(get, x, y) end
        if tile == 540 then return readPlatform(get, x, y) end
        return tile == 535 and readShip(get, x, y) or nil
    end,
}

-- Crates ------------------------------------------------------------------------------------------------------------------------
--
-- { x =, foot = row of the deck, count =, colors = { [1 for the lowest] = tile }, isHidden = its left column is behind other crates }

local LEFT = toSet({ 87, 91, 92, 96, 587, 588, 101 })
local MIDDLE = toSet({ 88, 93, 98, 102 })
local GLASS = { { [91] = true, [92] = true, [96] = true, usual = 92 }, { [587] = true, [588] = true, usual = 587 } }
local CRATE = { 87, 88, 90, 91, 92, 96, 587, 588, 93, 95, 98, 100, 101, 102, 104 }
local isCrate = toSet(CRATE)

local function readCrate(get, x, y)
    local tile = get(x, y)
    x = LEFT[tile] and x + 1 or MIDDLE[tile] and x or x - 1
    local foot = y
    while get(x, foot) ~= 102 and MIDDLE[get(x, foot + 1)] do foot = foot + 1 end
    if get(x, foot) ~= 102 then return end
    local crate = { kind = "crate", id = x - 1 .. "," .. foot, x = x - 1, foot = foot, count = 0, colors = {} }
    while MIDDLE[get(x, foot - crate.count - 1)] and get(x, foot - crate.count - 1) ~= 88 do
        crate.count = crate.count + 1
        crate.colors[crate.count] = get(x - 1, foot - crate.count)
    end
    crate.isHidden = not LEFT[get(x - 1, foot)] or nil
    return crate.count > 0 and crate or nil
end

local function checkCrate(s, crate)
    local ship, y, from, to = findShip(s, crate.x, crate.foot)
    if not ship or crate.x < from or crate.x + 2 > to then return false end
    crate.foot = y
    if crate.isHidden then
        crate.isHidden = nil
        for other in s.each("crate") do
            if other.x == crate.x - 2 and other.count >= crate.count then crate.isHidden = true end
        end
    end
    return crate.count >= 1
end

local function drawCrate(_, crate, put)
    local x, foot, count = crate.x, crate.foot, crate.count
    local function row(y, a, b, c)
        if not crate.isHidden then put(x, y, a) end
        put(x + 1, y, b)
        put(x + 2, y, c)
    end
    row(foot, 101, 102, 104)
    for i = 1, count do
        local glass = GLASS[min(i, 2)]
        row(foot - i, glass[crate.colors[i]] and crate.colors[i] or glass.usual, i == count and 93 or 98, i == count and 95 or 100)
    end
    row(foot - count - 1, 87, 88, 90)
end

kinds.crate = {
    tiles = CRATE, order = 2, covers = "deck",
    read = readCrate, check = checkCrate, draw = drawCrate,
    link = function(s, crate) s.find(crate.x, crate.foot + 1) end,
    cut = function(_, crate, lost)
        local last = 0
        for _, place in ipairs(lost) do last = max(last, place[2]) end
        crate.count = crate.foot - last - 2
        return crate.count >= 1 and { crate } or nil
    end,
}

-- Piers -------------------------------------------------------------------------------------------------------------------------
--
-- { x1 =, x2 =, y =, surface = row of water, posts = { [x] = height }, bollards = { [x] = true },
--   legs = { how far from x1 the first of each two is, width = x2 - x1 } }

rules.SHORTEST_PIER = 5

local function readPier(get, x, y)
    local tile = get(x, y)
    while tile == 190 or tile == 191 or tile == 581 or tile == 582 or isLeg[tile] do
        y = y + (isLeg[tile] and -1 or 1)
        tile = get(x, y)
    end
    if not isPlank[tile] then return end
    local x1, x2 = x, x
    while get(x1, y) ~= 501 and get(x1, y) ~= 502 and isPlank[get(x1 - 1, y)] do x1 = x1 - 1 end
    while get(x2, y) ~= 507 and get(x2, y) ~= 514 and isPlank[get(x2 + 1, y)] do x2 = x2 + 1 end
    if get(x1, y) ~= 501 and get(x1, y) ~= 502 or get(x2, y) ~= 507 and get(x2, y) ~= 514 then return end
    local row = y + 1
    while isLeg[get(x1, row)] do row = row + 1 end
    if get(x1, row - 1) ~= 526 then return end
    local pier = { kind = "pier", id = x1 .. "," .. y, x1 = x1, x2 = x2, y = y, surface = row - 2, posts = {}, bollards = {}, cells = {} }
    local legs, column = {}, x1
    while column < x2 do
        if isLeg[get(column, y + 1)] then
            legs[#legs + 1] = column - x1
            column = column + 1
        end
        column = column + 1
    end
    legs.width = x2 - x1
    pier.legs = legs
    for column = x1, x2 do
        local j = y + 1
        while isLeg[get(column, j)] do
            pier.cells[#pier.cells + 1] = { column, j }
            j = j + 1
        end
        if get(column, y - 1) == 191 or get(column, y - 1) == 190 then
            local height = 0
            while get(column, y - height - 1) == 191 or get(column, y - height - 1) == 190 do height = height + 1 end
            pier.posts[column] = height >= 2 and height or nil
        elseif get(column, y) == 504 then
            pier.bollards[column] = true
        end
    end
    return pier
end

-- How far from the beginning the first of each two legs is. The last ones may only be farther from the end in front of a ship.
local function findLegs(pier, isFree)
    local far, legs = pier.x2 - pier.x1 - 2, pier.legs
    if legs and legs.width == pier.x2 - pier.x1 and (not isFree or legs[#legs] == far) then return legs end
    local count, list = max(1, floor(far / 3)), {}
    for i = 0, count do list[#list + 1] = floor(i * far / count + 0.5) end
    return list
end

local function checkPier(s, pier)
    if pier.x2 - pier.x1 + 1 < rules.SHORTEST_PIER or pier.y >= pier.surface or not hasDeepRow(s, pier.surface) then return false end
    for _, list in ipairs({ pier.posts, pier.bollards }) do
        for x in pairs(list) do if x < pier.x1 + 2 or x > pier.x2 - 2 then list[x] = nil end end
    end
    -- A post in front of a ship would leave a hole in it.
    for ship in s.each("ship") do
        for x in pairs(pier.posts) do
            if ship.tops[x] and ship.tops[x] <= pier.y and ship.bottom >= pier.y - 1 then pier.posts[x] = nil end
        end
    end
    for x in pairs(pier.posts) do pier.bollards[x] = nil end
    -- In front of a mast they would hide it.
    for mast in s.each("mast") do
        if mast.top < pier.y and mast.foot >= pier.y then pier.posts[mast.x], pier.bollards[mast.x] = nil, nil end
    end
    return true
end

local function drawPier(s, pier, put)
    local x1, x2, y, surface = pier.x1, pier.x2, pier.y, pier.surface
    -- Is a ship behind this place, and not only its edge?
    local cells = s.cells
    local function behind(x, row) return cells[key(x, row)] end
    local function isInside(tile) return isHull[tile] and not isEdge[tile] end
    local isLeft, isRight = isInside(behind(x1, y)) and isShip[behind(x1 - 1, y)], isInside(behind(x2, y)) and isShip[behind(x2 + 1, y)]
    local hull = {}
    for x = x1, x2 do
        for row = y - 1, surface do hull[key(x, row)] = isInside(behind(x, row)) end
    end
    for x = x1 + 2, x2 - 2 do
        put(x, y, pier.posts[x] and 579 or pier.bollards[x] and 504 or 505)
        if pier.bollards[x] then put(x, y - 1, hull[key(x, y - 1)] and 582 or 581) end
    end
    put(x1, y, isLeft and 501 or 502)
    put(x1 + 1, y, isLeft and 518 or 503)
    put(x2 - 1, y, isRight and 506 or 513)
    put(x2, y, isRight and 507 or 514)
    for x, height in pairs(pier.posts) do
        for i = 1, height do put(x, y - i, i == height and 190 or 191) end
    end
    for _, far in ipairs(findLegs(pier, not isRight)) do
        local x = x1 + far
        for row = y + 1, surface do
            local isHere = hull[key(x, row)] and hull[key(x + 1, row)]
            put(x, row, isHere and 510 or row == surface and 521 or 512, nil, "hull")
            put(x + 1, row, isHere and 519 or row == surface and 520 or 512, nil, "hull")
        end
        put(x, surface + 1, 526, nil, "hull")
        put(x + 1, surface + 1, 527, nil, "hull")
    end
    needWater(s, pier, x1, x2, surface)
end

local function linkPier(s, pier)
    for y = pier.y - 1, pier.surface do
        for x = pier.x1 - 1, pier.x2 + 1 do
            local kind = rules.kindOf(s.get(x, y))
            if kind == "ship" or kind == "mast" and x >= pier.x1 and x <= pier.x2 then s.find(x, y) end
        end
    end
end

local function cutPier(_, pier, lost)
    local gone, result = {}, {}
    for _, place in ipairs(lost) do
        local x, y = place[1], place[2]
        if y >= pier.y then
            gone[x] = true
        elseif pier.posts[x] then
            local height = pier.y - y - 1
            pier.posts[x] = height >= 2 and height or nil
        else
            pier.bollards[x] = nil
        end
    end
    local from
    for x = pier.x1, pier.x2 + 1 do
        if x <= pier.x2 and not gone[x] then
            from = from or x
        elseif from then
            if x - from >= rules.SHORTEST_PIER then
                local part = { kind = "pier", id = pier.id .. " " .. from, x1 = from, x2 = x - 1, y = pier.y, surface = pier.surface, posts = {}, bollards = {} }
                for column = from, x - 1 do
                    part.posts[column], part.bollards[column] = pier.posts[column], pier.bollards[column]
                end
                result[#result + 1] = part
            end
            from = nil
        end
    end
    return result
end

kinds.pier = {
    tiles = join(PLANKS, LEGS, { 190, 191, 581, 582 }), order = 4, covers = "hull post",
    read = readPier, link = linkPier, check = checkPier, draw = drawPier, cut = cutPier,
}

local scene
scene = include("scene")(kinds, {
    isBehind = function(get, x, y) return get(x, y) == WATER and isInWater(get, x, y) or get(x, y) == 216 end,
    background = function(get, x, y) return isInWater(get, x, y) and WATER or wmEMPTY end,
    goesWith = function(now, tile) return tile == WATER and (now == 216 or scene.kindOf[now] ~= nil) end,
})
function rules.kindOf(tile) return scene.kindOf[tile] end
rules.WATER, rules.DEEP, rules.isCrate, rules.layOut, rules.isInWater = WATER, DEEP, isCrate, layOut, isInWater
rules.findShip, rules.isEdge, rules.LONGEST_ROPE = findShip, isEdge, LONGEST_ROPE
return { scene = scene, rules = rules, kinds = kinds }
