-- Brushes of level 7. brush/README.md describes the fields.

local max, min = math.max, math.min
local LONGEST = 40 -- how far down legs of a pier look for the ground
local REACH = 12 -- how far down a hut looks for a pier or a rock to stand on
local NEAR = 6 -- two waters that are nearer to each other become one, because rocks between them need their feet and tops
local function has(list, letter) return list:find(letter, 1, true) ~= nil end

-- Letters of the terrain: r is the rock, b the rock in the background, a the water.
local tiles = {
    ["...."] = { { "<rr_rr", 328 }, { ">rr_rr", 325 }, -2 },
    ["rrrr"] = {
        { "_aa", 348 }, { "<bb_!!", 371 }, { "<!!_!!", 343 }, { ">!!_!!", 340 }, { "_!r", 374 }, { "_r!", 364 }, 392, 393,
    },
    ["...r"] = { 316 }, [".b.r"] = { 316 }, ["..br"] = { 316 }, ["***r"] = { 367 },
    ["..r."] = { 320 }, ["b.r."] = { 320 }, ["..rb"] = { 320 }, ["**r*"] = { 372 },
    ["**rr"] = { { ">rr", 332 }, { "<rr", 335 }, { ">!!", 319, 317 }, 317, 318 },
    [".r.r"] = { { "_!!", 342 }, 321 }, ["*r*r"] = { { "_!!", 370 }, { "_rr", 326 }, 321 },
    ["r.r."] = { { "_!!", 341 }, { "_rr", 327 }, 322 }, ["r*r*"] = { { "_!!", 369 }, { "_rr", 327 }, 322 },
    [".r.."] = { 352 }, ["rr.."] = { { "<!!", 353 }, { ">!!", 350 }, 349 }, ["r..."] = { 351 },
    ["brbb"] = { 381 }, ["rrbb"] = { { "<!!", 382 }, { ">!!", 379 }, 378 }, ["rbbb"] = { 380 },
    ["*rrr"] = { { "_aa", 347 }, 333 }, ["r*rr"] = { { "_aa", 354 }, 334 },
    ["rrr*"] = { 375 }, ["rr*r"] = { 385 },
    -- the rock in the background
    ["bbbb"] = { { "<rr_rr", 383 }, { ">rr_rr", 377 }, 309 },
    ["...b"] = { 304 }, ["..bb"] = { 305 }, ["..b."] = { 303 }, [".b.b"] = { 308 }, ["b.b."] = { 310 },
    [".b.."] = { 314 }, ["bb.."] = { 311 }, ["b..."] = { 315 },
    [".bbb"] = { 306 }, ["b.bb"] = { 307 }, ["bb.b"] = { 312 }, ["bbb."] = { 313 },
    -- water, and feet of rocks that stand in it
    ["..aa"] = { -2 }, [".baa"] = { 308 }, ["b.aa"] = { 310 }, ["bbaa"] = { 309 },
    ["**ar"] = { 346 }, ["**ra"] = { 355 }, ["araa"] = { { "<r*", 359 }, 358 }, ["raaa"] = { { ">r*", 359 }, 361 },
    ["rraa"] = { 359, 360 }, ["aaaa"] = { { "_a*", 363 }, { "_*a", 363 }, 337 }, ["aa.."] = { 118 },
}

-- Shapes of water that have no tiles. They are there only until `complete` below changes them.
local like = {}
local function add(corners)
    if #corners < 4 then
        for letter in (".rba"):gmatch(".") do add(corners .. letter) end
    elseif has(corners, "a") and not tiles[corners] and not (corners:match("^[.b][.b]") and tiles["**" .. corners:sub(3)]) then
        like[corners] = corners:match("^aa[^a][^a]") and "aa.." or "aaaa"
    end
end
add("")

-- Water lies along the whole level. Rocks that stand in it end under its surface, and they are wider there.
local function findWater(shape)
    local before, right, list, y = shape.before, shape.right, {}, 0
    local function isNew(row) return shape.wanted(0, row) == "a" and before(0, row) ~= "a" end
    -- The surface of water that goes down as a whole becomes something else.
    local function isOld(x, row)
        local wanted = shape.wanted(x, row)
        return before(x, row) == "a" and (shape.erasing or not wanted or wanted == "a")
    end
    local function isWater(row) return isNew(row) or isOld(0, row) or isOld(right, row) end
    while y <= shape.bottom do
        if isWater(y) then
            local own = { top = y }
            if not isNew(y) and before(0, y - 1) == "r" and before(right, y - 1) == "r" then own.top = y - 1 end
            while y < shape.bottom and isWater(y + 1) do y = y + 1 end
            own.last, own.from, own.to = y, 0, right
            -- On the original map it ends far from the right side.
            local function isIn(x) return before(x, y) == "a" or shape.wanted(x, y) == "a" end
            while own.from < right and not isIn(own.from) do own.from = own.from + 1 end
            while own.to > 0 and not isIn(own.to) do own.to = own.to - 1 end
            list[#list + 1] = own
        end
        y = y + 1
    end
    return list
end

local function finishWater(shape, own, x, y)
    if x < own.from or x > own.to then return end
    local at, put, top = shape.at, shape.put, own.top
    if y > top and y <= own.last then put(x, y, "a") end
    -- Original maps have it higher between two rocks. When one of them is gone, it's like everywhere else.
    if y == top - 1 and at(x, y) == "a" then put(x, y, ".") end
    for side = -1, 1, (y == top or y == top - 1) and at(x, top - 1) ~= "r" and 2 or 3 do
        local i = x + side
        while i >= 0 and i <= shape.right and at(i, top - 1) == "a" do
            put(i, top - 1, ".")
            i = i + side
        end
    end
    if y == own.last + 1 then put(x, y, ".") end
    if y ~= top and y ~= top - 1 then return end
    local isLess = shape.erasing or shape.material ~= "r" and shape.material ~= "b"
    local function isRock(i) return i >= 0 and i <= shape.right and at(i, top - 1) == "r" end
    -- There are no tiles for a gap of this width.
    for i = x - 2, x + 1 do
        if isRock(i - 1) and not isRock(i) and not isRock(i + 1) and isRock(i + 2) then
            if isLess then
                put(i + 2, top - 1, ".")
            else
                put(i, top - 1, "r")
                put(i + 1, top - 1, "r")
            end
        end
    end
    for i = max(own.from, x - 1), min(own.to, x + 1) do
        local isFoot = isRock(i - 1) or isRock(i) or isRock(i + 1)
        if at(i, top) ~= (isFoot and "r" or "a") and not put(i, top, isFoot and "r" or "a") and isFoot then
            -- There's no room for a foot, so this side of the rock moves away.
            for column = i - 1, i + 1 do
                local row = top - 1
                while row > 0 and at(column, row) == "r" and (at(column - 1, row) ~= "r" or at(column + 1, row) ~= "r")
                    and put(column, row, ".") do
                    row = row - 1
                end
            end
        end
    end
end

-- The bottom of a rock in the air can't have a width of two corners.
local function finishBottom(shape, x, y)
    local at, put, right = shape.at, shape.put, shape.right
    local function isBottom(i) return i >= 0 and i <= right and at(i, y) == "r" and not has("ra", at(i, y + 1)) end
    if y >= shape.bottom or not isBottom(x) then return end
    local x1, x2 = x, x
    while isBottom(x1 - 1) and x - x1 < 2 do x1 = x1 - 1 end
    while isBottom(x2 + 1) and x2 - x < 2 do x2 = x2 + 1 end
    local function isAlone(row)
        return at(x1, row) == "r" and at(x2, row) == "r" and at(x1 - 1, row) ~= "r" and at(x2 + 1, row) ~= "r"
    end
    if x2 - x1 ~= 1 or x1 == 0 or x2 == right then return end
    while y >= 0 and isAlone(y) do
        if shape.erasing or shape.material ~= "r" or not put(x2 + 1, y, "r") and not put(x1 - 1, y, "r") then put(x2, y, ".") end
        y = y - 1
    end
end

local function complete(shape, list)
    local notes, before, at, split = shape.notes, shape.before, shape.at, shape.split
    if not notes.water then
        notes.water = findWater(shape)
        -- The eraser takes rocks out of the water, and the water only when there was nothing else.
        for _, own in ipairs(shape.erasing and notes.water or {}) do
            local isTouched, isOther = false, false
            for _, k in ipairs(list) do
                local x, y = split(k)
                -- What is right above the water shares its first corners, so they don't count.
                if y > own.top and y <= own.last and before(x, y) == "a" and shape.wanted(x, y) == "." then isTouched = true end
                if before(x, y) == "r" then isOther = true end
            end
            if isTouched and not isOther or shape.wanted(own.from, own.last) == "." then
                for x = 0, shape.right do
                    local top = own.top
                    while top > 0 and at(x, top - 1) == "a" do top = top - 1 end -- higher between two rocks
                    for y = top, own.last do
                        if at(x, y) ~= "r" or at(x, y - 1) ~= "r" then
                            shape.put(x, y, shape.can(x, y, ".") and "." or "b") -- a ladder keeps the wall behind it
                        end
                    end
                end
                own.isGone = true
            end
        end
    end
    for _, k in ipairs(list) do
        local x, y = split(k)
        for _, own in ipairs(notes.water) do
            if not own.isGone then finishWater(shape, own, x, y) end
        end
        for row = y - 1, y do finishBottom(shape, x, row) end
    end
end

-- Things. A pier has an upper row B and a lower one, with legs L and without them M; p are posts under legs, J and K join a pier
-- with a rock. h is a hut.
local letters = {
    B = { 43, 42, 44, 58, 110 }, M = { 49, 112 }, L = { 47, 48, 50, 64 }, p = { 56 }, J = { 301, 302 }, K = { 387, 388 },
    h = { 24, 1, 2, 3, 5, 6, 7, 8, 11, 13, 14, 16, 18, 19, 20, 21, 22, 23, 27, 28, 29, 30, 31, 32, 33, 34, 35 },
}
local draw = {}

local function isLadder(tile) return tile >= 113 and tile <= 115 end

-- Where a place lies in a pier whose upper row is `dy` rows away.
local function part(near, dy)
    local function isPier(dx) return has("BJ?", near(dx, dy)) end
    if not isPier(-1) then return "first" end
    if not isPier(1) then return "last" end
    if near(-1, dy) == "B" and not isPier(-2) then return "second" end
    if near(1, dy) == "B" and not isPier(2) then return "beforeLast" end
    return "middle"
end
local upper, lower = { first = 58, second = 42, last = 44 }, { first = 64, second = 47, beforeLast = 48, last = 50 }
function draw.B(near, tile)
    local own = part(near, 0)
    return upper[own] or own == "middle" and near(0, 1) == "M" and isLadder(tile(0, 2)) and 110 or 43
end
function draw.M(near, tile)
    if near(0, -1) ~= "B" then return end
    return lower[part(near, -1)] or isLadder(tile(0, 1)) and 112 or 49
end
draw.L = draw.M
function draw.p(near) return has("pL", near(0, -1)) and 56 or nil end

-- The side of a rock that a pier can lean on: straight, also above and below the pier. `side` is where the pier is.
local function isSide(corner, side, dy)
    local own, other = side < 0 and 1 or 0, side < 0 and 0 or 1
    for row = dy - 1, dy + 3 do
        if corner(own, row) ~= "r" or not has(".b", corner(other, row)) then return false end
    end
    return true
end
function draw.J(near, tile, corner)
    local side = tile(0, 0) == 301 and 1 or -1
    return near(side, 0) == "B" and near(0, 1) == "K" and isSide(corner, side, 0) and tile(0, 0) or nil
end
function draw.K(near, tile, corner)
    local side = tile(0, 0) == 387 and 1 or -1
    return near(side, -1) == "B" and near(0, -1) == "J" and isSide(corner, side, -1) and tile(0, 0) or nil
end

-- A hut of any size. Columns are counted from the wall, the edge of the roof before it is -1.
local function hutTile(column, row, width, height)
    local last, isLast, isSmall = width - 1, column == width - 1, width == 5
    if row == 0 then return column < 0 and 1 or column == 0 and 2 or isLast and 6 or column == last - 1 and 5 or 3 end
    if column < 0 then return end
    if row == 1 then return column == 0 and 7 or isLast and 11 or 8 end
    local isDoor, isWindow = column == (isSmall and 2 or 3), width <= 6 and column == last - 1 or column > 4 and column % 2 == 1
    if row == height - 1 then
        if column < 4 and not isLast and not isDoor and not isWindow then return ({ [0] = 29, isSmall and 32 or 30, 31 })[column] end
        return isLast and 35 or isDoor and 33 or isWindow and 34 or 24
    end
    if row == height - 2 then
        if column == 0 then return height == 4 and 13 or 27 end
        if column == 1 then return height == 4 and 14 or isSmall and 21 or height == 5 and 19 or 28 end
        return isLast and 16 or isDoor and 22 or isWindow and 23 or column == 2 and 20 or 24
    end
    if column < 2 then return row == 2 and 13 + column or column == 0 and 18 or 28 end
    return isLast and 16 or 24
end
function draw.h(_, tile) return tile(0, 0) end

-- Finishing.
local PIER = {} -- tiles of the upper row
for _, tile in ipairs(letters.B) do PIER[tile] = true end
local function put(map, x, y, letter) map.set(x, y, letters[letter][1]) end
local function empty(map, x, y) map.set(x, y, wmEMPTY) end
local function follow(tools, map, x, y, dx, set)
    while has(set, tools.letter(map, x + dx, y)) do x = x + dx end
    return x
end

-- Can a part of a pier or a post take this place? There can be only the background, or water right below it.
local function isFree(tools, map, at, x, y)
    local letter, corners = tools.letter(map, x, y), tools.cornersOf(at, x, y)
    return has(".#p", letter) and corners:match("^[.b][.b][.ba][.ba]$") ~= nil
end

-- Cuts the background around places that something is put in. The water stays.
local function cut(tools, map, places)
    local at, wanted, painted = tools.reader(map), {}, {}
    for _, place in ipairs(places) do
        painted[tools.key(place[1], place[2])] = true
        for y = place[2], place[2] + 1 do
            for x = place[1], place[1] + 1 do
                if has("br", at(x, y)) then wanted[tools.key(x, y)] = "." end
            end
        end
    end
    if next(wanted) then tools.change(map, wanted, painted) end
end

-- Posts under a leg go down to water, a rock or another pier. Without any of them, or when they are erased, the leg has none.
local function stand(tools, map, x, y, isBack)
    local at, last, places = tools.reader(map), nil, {}
    for row = y, y + LONGEST do
        local letter, corners = tools.letter(map, x, row), tools.cornersOf(at, x, row)
        if map.erasing and letter ~= "p" and map.original(x, row) == letters.p[1] then break end
        if letter == "B" or corners:match("^a") or corners:match("^.a") or corners:match("^r") or corners:match("^.r") then
            last = row - 1
        elseif not has(".#p", letter) and (letter ~= "x" or not has(corners:sub(3), "r")) then
            break
        elseif has(corners:sub(3), "r") then
            last = row - 1
            -- The round corner of a rock is too low for a post.
            if corners:match("..[.b]r") then
                if isBack then
                    last = nil
                    break
                end
                tools.change(map, { [tools.key(x, row + 1)] = "r" }, {})
            end
        elseif corners:sub(3) == "aa" then
            last = row
        end
        if last then break end
    end
    if not last then
        while tools.letter(map, x, y) == "p" do
            tools.plain(map, x, y)
            y = y + 1
        end
        return
    end
    for row = y, last do
        if tools.letter(map, x, row) ~= "p" then places[#places + 1] = { x, row } end
    end
    cut(tools, map, places)
    for _, place in ipairs(places) do put(map, place[1], place[2], "p") end
end

local function completePier(tools, map, x, y)
    local x1, x2 = follow(tools, map, x, y, -1, "B"), follow(tools, map, x, y, 1, "B")
    local at = tools.reader(map)
    -- Both rows go together, also when only the lower one is erased.
    for column = x1, x2 do
        if not has("LM", tools.letter(map, column, y + 1)) then
            if map.erasing or not isFree(tools, map, at, column, y + 1) then
                empty(map, column, y)
                return
            end
            cut(tools, map, { { column, y + 1 } })
            put(map, column, y + 1, "M")
        end
    end
    local function isJoined(column, side)
        if tools.letter(map, column, y) == "J" then return true end
        at = tools.reader(map)
        local function corner(dx, dy) return at(column + dx, y + dy) end
        if tools.letter(map, column, y) ~= "#" or tools.letter(map, column, y + 1) ~= "#" or not isSide(corner, side, 0) then
            return tools.letter(map, column, y) == "?"
        end
        map.set(column, y, side > 0 and 301 or 302)
        map.set(column, y + 1, side > 0 and 387 or 388)
        return true
    end
    local left, right = isJoined(x1 - 1, 1), isJoined(x2 + 1, -1)
    local function grow(column)
        at = tools.reader(map)
        if not has(".p", tools.letter(map, column, y)) or not has(".p", tools.letter(map, column, y + 1)) then return false end
        if not isFree(tools, map, at, column, y) or not isFree(tools, map, at, column, y + 1) then return false end
        put(map, column, y, "B")
        put(map, column, y + 1, "M")
        return true
    end
    while x2 - x1 + 1 < (left and right and 1 or (left or right) and 3 or 4) do
        if not map.erasing and not right and grow(x2 + 1) then
            x2 = x2 + 1
            right = isJoined(x2 + 1, -1)
        elseif not map.erasing and not left and grow(x1 - 1) then
            x1 = x1 - 1
            left = isJoined(x1 - 1, 1)
        else
            for column = x1, x2 do empty(map, column, y) end
            return
        end
    end
    -- Two legs always reach the ground, the other two do under a short pier.
    local function hasPost(column) return tools.letter(map, column, y + 2) == "p" end
    local function isNew(column, tile) return map.original(column, y + 1) ~= tile end
    local isShort = x2 - x1 < 5 or not left and hasPost(x1 + 1) or not right and hasPost(x2)
    -- A pier that got shorter may need all of them.
    local function wasPier(column) return PIER[map.original(column, y)] end
    local isCut = not left and isNew(x1, 64) or not right and isNew(x2, 50) or wasPier(x1 - 1) or wasPier(x2 + 1)
    for _, leg in ipairs({ not left and { x1, 64 } or 0, not left and { x1 + 1, 47, true } or 0,
        not right and { x2 - 1, 48 } or 0, not right and { x2, 50, true } or 0 }) do
        if leg ~= 0 and (hasPost(leg[1]) or map.isAbove or isNew(leg[1], leg[2]) or isCut) and (isShort or not leg[3]) then
            map.set(leg[1], y + 1, leg[2])
            stand(tools, map, leg[1], y + 2, leg[3])
        end
    end
end

local STARTS, ENDS = { [1] = true, [2] = true, [7] = true, [13] = true, [18] = true, [27] = true, [29] = true },
    { [6] = true, [11] = true, [16] = true, [35] = true }
local TOPS, BOTTOMS = { [1] = true, [2] = true, [3] = true, [5] = true, [6] = true },
    { [29] = true, [30] = true, [31] = true, [32] = true, [33] = true, [34] = true, [35] = true }
-- All tiles of the hut in this place, and its area.
local function findHut(tools, map, x, y)
    local list, seen = { { x, y } }, { [tools.key(x, y)] = true }
    local x1, y1, x2, y2 = x, y, x, y
    for _, place in ipairs(list) do -- it grows on the way
        local column, row = place[1], place[2]
        local tile = map.get(column, row)
        x1, y1, x2, y2 = min(x1, column), min(y1, row), max(x2, column), max(y2, row)
        for _, side in ipairs({ { -1, 0, STARTS }, { 1, 0, ENDS }, { 0, -1, TOPS }, { 0, 1, BOTTOMS } }) do
            local k = tools.key(column + side[1], row + side[2])
            if (not side[3][tile] or tile == 2 and side[1] < 0) and not seen[k]
                and tools.letter(map, column + side[1], row + side[2]) == "h" then
                seen[k] = true
                list[#list + 1] = { column + side[1], row + side[2] }
            end
        end
    end
    return list, x1, y1, x2, y2
end
-- Huts that were painted over each other in one row become a wider one. One without some of its parts goes away.
local function completeHut(tools, map, x, y)
    local list, x1, y1, x2, y2 = findHut(tools, map, x, y)
    local width, height = x2 - x1, y2 - y1 + 1
    local isWhole = width >= (height == 4 and 6 or 5) and height >= 4 and #list == width * height + 1
    local function find(place) return hutTile(place[1] - x1 - 1, place[2] - y1, width, height) end
    for _, place in ipairs(list) do isWhole = isWhole and find(place) ~= nil end
    for _, place in ipairs(list) do map.set(place[1], place[2], isWhole and find(place) or wmEMPTY) end
end

-- Legs of a pier far above.
local function finishLegs(tools, map, x, y)
    local own = tools.letter(map, x, y)
    if own == "p" or own ~= "#" and own ~= "B" and tools.letter(map, x, y - 1) ~= "p" then return end
    local isGround = own == "B" or own == "#" and not has(tools.cornersOf(tools.reader(map), x, y):sub(3), ".")
        or not map.erasing and map.original(x, y) == letters.p[1] -- something was painted over a post
    local row = y - 1
    while row > 0 and y - row < LONGEST and has(isGround and ".#p" or "p", tools.letter(map, x, row)) do row = row - 1 end
    if tools.letter(map, x, row) == "L" and tools.letter(map, x, row - 1) == "B" and (isGround or row < y - 1) then
        map.isAbove = true
        completePier(tools, map, x, row - 1)
        map.isAbove = nil
    end
end

local function finish(tools, map, x, y)
    for row = y - 2, y + 1 do
        for column = x - 1, x + 1 do
            local letter = tools.letter(map, column, row)
            if letter == "B" then
                completePier(tools, map, column, row)
            elseif letter == "h" and row > y - 2 then
                completeHut(tools, map, column, row)
            end
        end
    end
    finishLegs(tools, map, x, y)
    for column = x - 1, x + 1, 2 do
        if tools.letter(map, column, y - 1) == "p" and tools.letter(map, column, y) == "#" then finishLegs(tools, map, column, y) end
    end
end

-- Brushes.
-- The first and the last row of corners of the water that goes through this row.
local function findRows(map, at, y)
    local function isWater(row) return at(0, row) == "a" or at(map.width, row) == "a" end
    if not isWater(y) then return end
    local first, last = y, y
    while isWater(first - 1) and first > 0 do first = first - 1 end
    while isWater(last + 1) and last < map.height do last = last + 1 end
    return first, last
end

local function water(tools, map, x1, y1, _, y2, removing, isArea)
    local at, right, wanted, painted = tools.reader(map), map.width, {}, {}
    local first, last = y1, max(y1 + 4, y2)
    if removing then
        first, last = y1, y2
    elseif not tools.isAllowed(map.plane, x1, y1) then
        return
    elseif isArea then
        first = min(first, map.height - 5)
        last = min(last, map.height - 1)
    else
        first = min(first, map.height - 5)
        last = first + 4
    end
    if not removing and not isArea then
        for y = y1 - 3, y1 + 3 do
            local from, to = findRows(map, at, y)
            if from then
                first, last = from, to
                if at(x1, last) == "a" then return end -- it's already here, otherwise it gets longer
                break
            end
        end
    end
    local top, bottom, old = first, last, nil
    for y = first - NEAR, last + NEAR do
        local from, to = findRows(map, at, y)
        if from and (not removing or y >= first and y <= last) then top, bottom, old = min(top, from), max(bottom, to), min(old or from, from) end
    end
    for x = 0, right do
        for y = top, bottom + 1 do
            if removing then
                if at(x, y) == "a" then wanted[tools.key(x, y)] = "." end
            elseif old ~= top or y > top + 2 then -- a shore that doesn't move stays as it is
                wanted[tools.key(x, y)] = y <= bottom and "a" or "."
                if y <= bottom then painted[tools.key(x, y)] = true end
            end
        end
    end
    tools.change(map, wanted, painted, removing)
    tools.finishLines(map)
end

-- Puts both rows of a pier where there's room for them.
local function putPier(tools, map, x1, x2, y)
    local at, places = tools.reader(map), {}
    for x = x1, x2 do
        if tools.letter(map, x, y) ~= "B" and isFree(tools, map, at, x, y) and isFree(tools, map, at, x, y + 1)
            and not has(tools.cornersOf(at, x, y), "a") and tools.isAllowed(map.plane, x, y) then
            places[#places + 1] = { x, y }
            places[#places + 1] = { x, y + 1 }
        end
    end
    cut(tools, map, places)
    for i, place in ipairs(places) do put(map, place[1], place[2], i % 2 == 1 and "B" or "M") end
    return places
end

local function pier(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then
        local painted = {}
        for y = y1, y2 do
            for x = x1, x2 do
                local letter = tools.letter(map, x, y)
                if letter == "B" then painted[tools.key(x, y)] = true end
                if has("LM", letter) then painted[tools.key(x, y - 1)] = true end
            end
        end
        if next(painted) then tools.change(map, {}, painted, true) end
        return tools.finishLines(map)
    end
    if not isArea then
        -- It goes on from the pier next to the cursor, on the same level.
        local x = map.press and map.press[1] or x1
        for _, row in ipairs({ y1, y1 - 1, y1 + 1, y1 - 2, y1 + 2 }) do
            if tools.letter(map, x - 1, row) == "B" or tools.letter(map, x, row) == "B" or tools.letter(map, x + 1, row) == "B" then
                y1 = row
                break
            end
        end
    end
    local places = putPier(tools, map, x1, x2, y1)
    tools.finishLines(map)
    for _, place in ipairs(places) do if tools.letter(map, place[1], place[2]) == "B" then return true end end
    return false -- there's no room for it, so nothing changes
end

-- Does a hut have a pier or a rock under all of its columns? `y` is the row under it.
local function stands(tools, map, x1, x2, y)
    local at = tools.reader(map)
    for x = x1 + 1, x2 do
        if tools.letter(map, x, y) ~= "B" and not tools.cornersOf(at, x, y):match("^[.b][.b]rr$") then return false end
    end
    return true
end

-- A hut stands on a pier or a rock. When there's none, it gets a pier.
local function hut(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then return tools.remove(map, x1, y1, x2, y2, "h") end
    local at = tools.reader(map)
    local width, height = 7, 5
    local function isStand(x, y)
        return tools.letter(map, x, y) == "B" or tools.cornersOf(at, x, y):match("^[.b][.b]rr$") ~= nil
    end
    local isWide, isHigh = isArea and x2 - x1 >= 5, isArea and y2 - y1 >= 3
    if not isWide and not isHigh and tools.letter(map, x2, tools.fall(map, x2, y2)) == "h" then return end -- it's already here
    local middle, fallen = isArea and math.floor((x1 + x2) / 2) or x2, nil
    if not isWide then x1 = middle - math.floor(width / 2) - 1 end
    if not isHigh then
        for y = y2 - 1, y2 + REACH do
            local letter = tools.letter(map, middle, y)
            if isStand(middle, y) then
                y2 = y - 1
                break
            elseif y > y2 and not has(".#", letter) then
                if letter == "h" then fallen = { findHut(tools, map, middle, y) } end
                break
            end
        end
    end
    -- A place without any rock in the way for a hut with its lowest row here or a bit higher: its first column, its last row, how wide
    -- and how high it is. A hut that isn't on a rock with all of its columns stands on a pier, maybe right on it.
    local function findRoom(last)
        local from, to, first, columns, rows = x1, x2, y1, width, height
        if isWide or isHigh then
            if isWide then columns = to - from else to = from + columns end
            if isHigh then rows = last - first + 1 else first = last - rows + 1 end
            local ground, isOnRock
            for y = last + 1, first + 4, -1 do
                local count = 0
                for x = from + 1, to do
                    if isStand(x, y) then ground = y end
                    if isStand(x, y) and tools.letter(map, x, y) ~= "B" then count = count + 1 end
                end
                if ground == y then isOnRock = count == columns end
            end
            -- The pier is 2 tiles longer than the hut, and when it isn't there yet, all of it is in the area.
            if isWide and columns >= 7 and not isOnRock and not (ground and isStand(to + 2, ground)) then columns = columns - 2 end
            if ground then
                rows, last = ground - first, ground - 1
            elseif columns >= 5 and rows >= 6 then
                rows, last = rows - 2, last - 2
            end
        end
        if rows == 4 then columns = max(columns, 6) end
        from, last = max(0, min(map.width - columns - 3, from)), max(rows - 1, min(map.height - 3, last))
        for _, dx in ipairs({ 0, -1, 1, -2, 2, -3, 3 }) do
            for dy = 0, -2, -1 do
                local left, bottom, isOnRock, isFree = from + dx, last + dy, true, true
                for x = left + 1, left + columns do
                    isOnRock = isOnRock and isStand(x, bottom + 1) and tools.letter(map, x, bottom + 1) ~= "B"
                end
                for y = bottom - rows + 1, isOnRock and bottom + 1 or bottom + 3 do
                    for x = left, left + columns + (isOnRock and 1 or 3) do isFree = isFree and at(x, y) ~= "r" end
                end
                if isFree and left >= 0 and left + columns + 2 < map.width and bottom - rows + 1 >= 0 then
                    return left, bottom, columns, rows, isOnRock
                end
            end
        end
    end
    -- Is all of a new one in one that is there?
    local function isIn(old, left, last, columns, rows)
        return left >= old[2] and left + columns <= old[4] and last == old[5] and last - rows + 1 >= old[3]
    end
    if fallen then
        -- It would fall on another hut. When that one has all that would be here without it, it's already here.
        local left, last, columns, rows = findRoom(fallen[5])
        if left and isIn(fallen, left, last, columns, rows) then return true end
    end
    local left, bottom, isOnRock
    left, bottom, width, height, isOnRock = findRoom(y2)
    if not left then return false end
    x1, y2 = left, bottom
    if tools.letter(map, x1 + 1, y2) == "h" and isIn({ findHut(tools, map, x1 + 1, y2) }, x1, y2, width, height) then return true end
    local y1 = y2 - height + 1
    local wanted, painted, count = {}, {}, 0
    for y = y1, y2 do
        for x = x1, x1 + width do
            if x > x1 or y == y1 then
                if not tools.isAllowed(map.plane, x, y) then return end
                painted[tools.key(x, y)] = true
                if tools.letter(map, x, y) == "h" then count = count + 1 end
            end
        end
    end
    if count * 4 > width * height * 3 then return false end -- there's already a larger one
    if not isOnRock then
        for x = x1, x1 + width + 2 do
            for y = y2 + 1, y2 + 2 do
                if not has("BLMJK", tools.letter(map, x, y)) then painted[tools.key(x, y)] = true end
            end
        end
    end
    for k in pairs(painted) do
        local x, y = tools.split(k)
        for i = 0, 1 do
            for j = 0, 1 do
                if at(x + i, y + j) == "a" then return end -- it doesn't stand in water
                if at(x + i, y + j) ~= "." and (y + j <= y2 or not isOnRock) then wanted[tools.key(x + i, y + j)] = "." end
            end
        end
    end
    tools.change(map, wanted, painted)
    for row = 0, height - 1 do
        for column = -1, width - 1 do
            local tile = hutTile(column, row, width, height)
            if tile then map.set(x1 + 1 + column, y1 + row, tile) end
        end
    end
    if not isOnRock then putPier(tools, map, x1, x1 + width + 2, y2 + 1) end
    tools.finishLines(map)
    return tools.letter(map, x1 + 1, y1) == "h" and stands(tools, map, x1, x1 + width, y2 + 1)
end

-- Selecting.
-- Water goes up and down as a whole. Rocks that stand in it and posts change their length.
local function findWaterLevel(tools, map, x, y)
    local at = tools.reader(map)
    local corners = tools.cornersOf(at, x, y)
    if not has(corners, "a") or map.get(x, y) == wmEMPTY then return end
    local first, last = findRows(map, at, has(corners:sub(1, 2), "a") and y or y + 1)
    if not first then return end
    local found = { x1 = 0, y1 = first, x2 = map.width - 1, y2 = min(last, map.height - 1), sides = "tb", moves = "y" }
    function found.belongs(i, j) return tools.letter({ get = map.original }, i, j) == "p" end
    function found.draw(_, top, _, bottom)
        if bottom - top < 4 or top < 1 or bottom >= map.height then return false end
        local wanted, painted = {}, {}
        for i = 0, map.width do
            local ground = has("rb", at(i, first - 1)) and at(i, first - 1) or "."
            for j = min(first, top) - 1, max(last, bottom) do
                local k = tools.key(i, j)
                if j >= top and j <= bottom then
                    if j < first and i < map.width and not has(".#p", tools.letter(map, i, j)) then return false end
                    if top ~= first or j > top + 2 then wanted[k], painted[k] = "a", true end -- a shore that doesn't move stays as it is
                elseif j >= first or at(i, j) == "a" then
                    wanted[k], painted[k] = j >= first and j < top and ground or ".", true
                end
            end
        end
        tools.change(map, wanted, painted)
        tools.finishLines(map)
        return min(x, map.width - 1), top
    end
    return found
end

local function wholeHut(parts, map, x, y) return (findHut(parts.tools, map, x, y)) end
local function hutFits(parts, map, left, top, found)
    return stands(parts.tools, map, left, left + found.x2 - found.x1, top + found.y2 - found.y1 + 1)
end
local function canStretchHut(parts, map, left, top, right, bottom)
    local width, height = right - left, bottom - top + 1
    return height >= 4 and width >= (height == 4 and 6 or 5) and stands(parts.tools, map, left, right, bottom + 1)
end
local function hutShape(_, _, left, top, right, bottom)
    local list = {}
    for y = top, bottom do
        for x = left, right do
            local tile = hutTile(x - left - 1, y - top, right - left, bottom - top + 1)
            if tile then list[#list + 1] = { x, y, tile, "h" } end
        end
    end
    return list
end

-- A pier with ladders that hang from it and with huts that stand on it.
local function wholePier(parts, map, x, y)
    local function letter(column, row) return parts.tools.letter(map, column, row) end
    while letter(x, y) == "p" do y = y - 1 end
    if has("LMK", letter(x, y)) then y = y - 1 end
    if letter(x, y) == "J" then x = letter(x + 1, y) == "B" and x + 1 or x - 1 end
    if letter(x, y) ~= "B" then return end
    local list, others, isKnown, x1, x2 = {}, {}, {}, parts.row(map, x, y, "B")
    for column = x1, x2 do
        list[#list + 1], list[#list + 2] = { column, y }, { column, y + 1 }
        for row = y + 2, select(2, parts.column(map, column, y + 1, "ML|")) do others[#others + 1] = { column, row } end
        if letter(column, y - 1) == "h" and not isKnown[column] then
            for _, cell in ipairs(findHut(parts.tools, map, column, y - 1)) do
                if cell[2] == y - 1 then isKnown[cell[1]] = true end
                others[#others + 1] = cell
            end
        end
    end
    return list, others
end
-- Huts have to stay over it.
local function canStretchPier(_, _, left, _, right, _, found)
    for _, cell in ipairs(found.all) do
        if cell[2] == found.y1 - 1 and (cell[1] < left or cell[1] > right) then return false end
    end
    return right - left >= 2
end
local function pierRoom(parts, map, at, x, y, letter)
    local corners = parts.tools.cornersOf(at, x, y)
    if letter == "|" or letter == "h" then return has(".#", parts.tools.letter(map, x, y)) and corners:match("^[.b]+$") ~= nil end
    return isFree(parts.tools, map, at, x, y) and (letter ~= "B" or not has(corners, "a"))
end
-- As many legs reach the ground as before, and a ladder makes room for new ones.
local function keepLegs(parts, map, found, dx, dy, left, right)
    local tools, at, row = parts.tools, parts.tools.reader(map), found.y2 + dy + 1
    for side = -1, right - left < 4 and -1 or 1, 2 do
        local last = side < 0 and left or right
        local isLeaning = isSide(function(i, j) return at(last + side + i, row - 2 + j) end, -side, 0)
        for x = last, last - side, -side do
            for y = row, row + (isLeaning and -1 or LONGEST) do
                local tile, column = map.get(x, y), last - 2 * side
                if not isLadder(tile) or not has(".#", tools.letter(map, column, y)) then break end
                if tools.cornersOf(at, column, y) == "...." then map.set(column, y, tile) end
                empty(map, x, y)
            end
        end
    end
    for x = found.x1, dx == 0 and dy == 0 and -1 or found.x2 do
        if parts.before(map, x, row - dy) == "p" and isFree(tools, map, at, x + dx, row) then put(map, x + dx, row, "p") end
    end
end

local ON_PIERS = { "LEVEL_ARROWSIGN", "LEVEL_BOTTLE", "LEVEL_BUCKET", "LEVEL_CHAINPIECE", "LEVEL_POST", "LEVEL_ROPE", "LEVEL_SIGN" }
local structures = {
    { brush = "Hut", letters = "h", sides = "lrt", digs = "b", cells = wholeHut, fits = hutFits, canStretch = canStretchHut, shape = hutShape },
    { brush = "Pier", letters = "BMLpJK", sides = "lr", digs = "b", shortens = "|", loses = "JKp|", reach = 2, cells = wholePier, room = pierRoom,
        canStretch = canStretchPier, after = keepLegs, base = function(_, row) return row == 0 and "B" or "M" end },
}

return include("brushes") {
    terrain = {
        open = "b", flat = "a", tiles = tiles, like = like, complete = complete,
        -- Only `complete` changes water.
        costs = { [".a"] = 1000, ["ra"] = 1000, ["ba"] = 1000, ["a."] = 1000, ["ar"] = 1000, ["ab"] = 1000 },
        -- Right above it the background goes away rather than becomes a rock, which would need a foot.
        cost = function(from, to, x, y, now) return from == "b" and to == "." and now(x, y + 1) == "a" and 1 or nil end,
        also = {
            rrrr = { 365, 373 }, rrbb = { 376, 384 },
            ["?r?r"] = { 323, 329, 339, 389 }, ["r?r?"] = { 324, 338, 344, 390 }, ["??rr"] = { 331 },
            ["..ar"] = { 345 }, ["..ra"] = { 356 }, ["araa"] = { 357 }, ["raaa"] = { 362 },
        },
    },
    things = {
        letters = letters, draw = draw, complete = finish, columns = "p", yields = "p", structures = structures,
        corners = { J = { [301] = "r.r.", [302] = ".r.r" }, K = { [387] = "r.r.", [388] = ".r.r" } },
    },
    objects = { { logic = "GooCoverup", x = 32, y = 56, z = 0, imageSets = { [337] = "LEVEL_WATERCOVERUP" } } },
    brushes = {
        { name = "Rock", name_PL = "Skała", icon = 317, fill = "r",
            decorations = { "LEVEL_BEACHGRASS", "LEVEL_BEACHTORCH", "LEVEL_ROPE" } },
        { name = "Rock in the background", name_PL = "Skała w tle", icon = 309, fill = "b",
            limit = function(at, x, y) return at(x, y) ~= "a" and at(x, y + 1) ~= "a" end },
        { name = "Water", name_PL = "Woda", icon = 363, place = water, find = findWaterLevel },
        { name = "Pier", name_PL = "Pomost", icon = 43, drag = "row", place = pier, decorations = ON_PIERS },
        { name = "Hut", name_PL = "Chata", icon = 13, least = { 6, 4 }, place = hut, decorations = ON_PIERS },
        { name = "Ladder", name_PL = "Drabina", icon = 114, decorations = { "LEVEL_POST-MID", "LEVEL_TUNNELCOVERUP" },
            line = { 113, 114, 115, from = "M", on = { b = { 119, 120, 121 } } } },
    },
}
