-- Brushes of level 2. brush/README.md describes the fields.
--
-- Everything here is built of whole tiles that join each other. Their letters:
--   W a palisade, P a post, F a floor in front of them, T the surface of tar, D the deadly place under it,
--   t a tower, c its top that sticks out on both sides, k the outer half of a place for a cannon, r a room in a tower, d a door.

local letters = { -- the first tile of each is only what a brush puts before it's drawn
    W = { 48, 113, 52, 53, 39, 38, 311, 37, 12, 312 }, P = { 1, 14, 17, 15, 18, 9, 20, 23 },
    F = { 32, 29, 28, 46, 35, 58, 3, 310 }, T = { 314, 313, 315 }, D = { 107 },
    t = { 105, 96, 97, 85, 80, 81, 82, 84, 89, 93, 86, 90, 94, 506, 508 },
    c = { 72, 67, 68, 70, 71, 73, 74, 75, 76, 77, 78, 79 }, k = { 83, 88, 92, 87, 91, 95 },
    r = { 505, 500, 501, 502, 503, 504, 507, 509, 510, 511 }, d = { 401, 400, 402, 403 },
}
local BODY = "trd" -- what a tower consists of
local SOFT = ".WPFTD|x" -- what gives way to a tower or a pit
local CAP = 3 -- rows of the top of a tower
local DEPTH = 3 -- rows of a pit under the surface of tar
local floor, min, max = math.floor, math.min, math.max
local grid = include("grid")(letters)
local has, kindOf, partOf, isWhole = grid.has, grid.kindOf, grid.partOf, grid.isWhole

-- Pictures in towers. `own` is the column of it that belongs to the tower.
local CANNONS = {
    left = grid.picture({ { 83, 84 }, { 88, 89 }, { 92, 93 }, own = 2 }),
    right = grid.picture({ { 86, 87 }, { 90, 91 }, { 94, 95 }, own = 1 }),
}
local DOOR = grid.picture({ { 400 }, { 401 }, { 402 }, { 403 }, own = 1 })

-- Is it a post, and not one of its pointed ends?
local function isPost(near, dx, dy)
    if near(dx, dy) ~= "P" or not has("PF?Dt", near(dx, dy - 1)) then return false end
    local below = near(dx, dy + 1)
    return below == "?" or below == "P" and has("P?", near(dx, dy + 2))
end

-- Does a floor go on in this direction, or lean on something?
local function joins(near, dx, dy)
    return has("FTtd?", near(dx, dy)) or isPost(near, dx, dy)
end
local function floorEnd(near, dy)
    return not joins(near, -1, dy) and "left" or not joins(near, 1, dy) and "right" or nil
end

local draw = {}

function draw.W(near)
    local above, goesOn = near(0, -1), has("WFTD?", near(0, 1))
    if above == "F" then
        local side = floorEnd(near, -1)
        if not goesOn then return side == "left" and 37 or side == "right" and 312 or 12 end
        return side == "left" and 53 or side == "right" and 311 or { 39, 38, usual = 39 }
    end
    if has("WTt?", above) or above == "P" and near(0, -2) == "D" then return goesOn and 48 or 52 end
    return 113
end

function draw.P(near, _, _, x, y)
    local above, below = near(0, -1), near(0, 1)
    if above == "D" then return 14 end
    if not has("PF?t", above) or above == "?" and below == "F" then return 1 end
    if not has("P?F", below) then return 23 end
    if below == "P" and not has("P?F", near(0, 2)) then return 20 end
    if above == "P" and not has("PF?Dt", near(0, -2)) then return 18 end
    if above == "F" then return 9 end
    return { 14, 17, usual = (x * 7 + y * 5) % 11 == 0 and 17 or 14 }
end

function draw.F(near, _, _, x)
    local above, side = near(0, -1), floorEnd(near, 0)
    if above == "P" then return 3 end
    local isWall = has("Wt?", above)
    if side == "left" then return isWall and 46 or 28 end
    if side == "right" then return 310 end
    if isWall then return 32 end
    -- Tips of a palisade stand out of all of a small floor, and of parts of a big one.
    local length = 1
    for step = -1, 1, 2 do
        local dx = step
        while length < 8 and near(dx, 0) == "F" do dx, length = dx + step, length + 1 end
    end
    return { 29, 35, 58, usual = length >= 8 and floor(x / 3) % 2 == 0 and 29 or 35 }
end

function draw.T(near)
    return not has("T?", near(-1, 0)) and 313 or not has("T?", near(1, 0)) and 315 or 314
end
function draw.D(near)
    return near(0, -1) == "W" and near(0, -2) == "T" and 107 or nil
end

-- How many rows of a tower are above, in its own column or next to it.
local function rise(near, dx)
    local rows = 0
    while has(BODY, near(dx, -rows - 1)) do rows = rows + 1 end
    return rows
end
-- On which side does a tower end here: -1 is the left one, 1 the right one, 0 none. A higher part has its own sides next to
-- a lower one when it's wide enough for them. `letter` and `top` tell what is in this row and how high it reaches.
local function sideOf(letter, top)
    local own = top(0)
    local function isLower(dx) return has(BODY, letter(dx)) and top(dx) > own end
    local function isFree(dx) return not has(BODY .. "?", letter(dx)) end
    local first, last = 0, 0
    while first > -2 and has(BODY, letter(first - 1)) and top(first - 1) == own do first = first - 1 end
    while last < 2 and has(BODY, letter(last + 1)) and top(last + 1) == own do last = last + 1 end
    local function isEnd(dx) return isFree(dx) or isLower(dx) end
    local isWide = last - first >= (isEnd(first - 1) and 1 or 0) + (isEnd(last + 1) and 1 or 0)
    for side = -1, 1, 2 do
        if isFree(side) or letter(side) == "r" and letter(0) == "t" or isWide and isLower(side) then return side end
    end
    return 0
end
-- Tiles of both sides, without doors and rooms.
local SIDES = { [96] = -1, [80] = -1, [84] = -1, [89] = -1, [93] = -1, [97] = 1, [82] = 1, [86] = 1, [90] = 1, [94] = 1 }
local function findSide(near, tile)
    -- When the row above has the same shape, it's the same there. Counting all rows up to the top takes much longer.
    local above = tile(0, -1)
    local known = SIDES[above] or (above == 105 or above == 85 or above == 81) and 0
    for dx = -2, 2 do
        local own, other = near(dx, 0), near(dx, -1)
        if own ~= other and (has(BODY .. "?", own) or has(BODY .. "?", other)) or own == "r" then known = nil end
    end
    return known or sideOf(function(dx) return near(dx, 0) end, function(dx) return -rise(near, dx) end)
end

function draw.t(near, tile)
    local side, now = findSide(near, tile), tile(0, 0)
    local left, right = side < 0, side > 0
    if near(0, -1) == "c" then return left and 80 or right and 82 or 81 end
    if partOf[now] and (partOf[now][1] == CANNONS.left and left or partOf[now][1] == CANNONS.right and right) and isWhole(tile) then
        return now
    end
    if left then return near(-1, 0) == "r" and near(-1, 1) ~= "r" and 508 or 96 end
    if right then return near(1, 0) == "r" and near(1, 1) ~= "r" and 506 or 97 end
    return has(BODY, near(0, -1)) and { 105, 85, usual = 105 } or 105
end

-- Rows of the top, from the upper one: on the left, first, in the middle, last, on the right.
local TOP = { { 68, 68, 68, 68, 68 }, { 70, 71, 72, 73, 74 }, { 75, 76, 77, 78, 79 } }
function draw.c(near)
    for rows = 1, CAP do
        if near(0, rows) == "t" then
            local function isEnd(dx) return not has(BODY .. "?", near(dx, rows)) end
            return TOP[CAP + 1 - rows][isEnd(-1) and 2 or isEnd(1) and 4 or 3]
        elseif near(0, rows) ~= "c" then
            break
        end
    end
    for rows = 1, CAP do
        for side = -1, 1, 2 do
            if near(side, rows) == "t" and near(side, rows - 1) == "c" and not has(BODY, near(0, rows)) then
                return TOP[CAP + 1 - rows][side > 0 and 1 or 5]
            end
        end
    end
end

function draw.k(_, tile) return isWhole(tile) and tile(0, 0) or nil end
function draw.d(near, tile) return isWhole(tile) and not has(BODY .. "?", near(1, 0)) and tile(0, 0) or 97 end
function draw.r(near)
    if near(0, -1) ~= "r" then return 500 end
    if near(0, 1) ~= "r" then return { 507, 509, 510, 511, usual = 507 } end
    return { 505, 501, 502, 503, 504, usual = 505 }
end

local complete = {}

function complete.W(m, x, y)
    local y1, y2 = m.column(x, y, "W")
    local above, below = m.at(x, y1 - 1), m.at(x, y2 + 1)
    if y1 < y2 or has("FTD?", below) then return end
    if above == "P" and m.at(x, y1 - 2) == "D" then
        if m.isLost(x, y1 - 1) or m.isLost(x, y2 + 1) then
            complete.T(m, x, y1 - DEPTH - 1) -- the pit has lost its bottom
        elseif below == "." then
            m.put(x, y2 + 1, "W")
        end
    elseif not has("F?tT", above) then
        m.grow(x, y1, y2, "W", 2)
    end
end

function complete.P(m, x, y)
    local y1, y2 = m.column(x, y, "P")
    local above, below = m.at(x, y1 - 1), m.at(x, y2 + 1)
    if above == "D" then -- the bottom of a pit, sometimes with a post under it
        if m.isLost(x, y2 + 1) then return complete.T(m, x, y1 - DEPTH) end
        if y1 == y2 and has(".|x", below) or y2 == y1 + 1 and below ~= "?" then m.put(x, y1 + 1, "W") end
        if not has(SOFT .. "?", below) then complete.T(m, x, y1 - DEPTH) end
        return
    end
    if below == "T" then return m.put(x, y2, "W") end
    -- A side of a pit reaches to the end of the palisade where the pit is, or sticks out under it.
    local lowest, pit
    local function isFree(row) -- can a post go down through this place? What is over tar has to stay.
        return m.at(x, row) == "W" and m.at(x, row + 1) ~= "T" and (not lowest or row <= lowest or m.at(pit, row) == "W")
    end
    for row = y1 - 1, y2 do
        for side = -1, 1, 2 do
            if m.at(x + side, row) == "T" then lowest, pit = row + DEPTH + 2, x + side end
        end
    end
    if lowest and y2 < lowest and m.isLost(x, y2 + 1) then return complete.T(m, pit, lowest - DEPTH - 2) end
    if lowest and (isFree(y2 + 1) or below == "." and y2 < lowest) then
        repeat
            y2 = y2 + 1
            m.put(x, y2, "P")
        until not isFree(y2 + 1) and (m.at(x, y2 + 1) ~= "." or y2 >= lowest)
        return
    elseif lowest and y2 < lowest and below ~= "?" then
        return complete.T(m, pit, lowest - DEPTH - 2)
    end
    if below == "F" then
        local row = y2 + 2
        while row < y2 + 5 and has(".WP", m.at(x, row)) do row = row + 1 end
        if y1 == y2 and (has("Ft", above) or m.map.erasing and m.at(x, y2 + 2) ~= "P" or row < y2 + 5 and m.at(x, row) ~= "?") then
            m.put(x, y1, has("Ft", above) and "W" or ".")
        else
            -- Only the tip of a post can stand on a floor, and below it the post goes on. A higher one goes through.
            if y2 > y1 then m.put(x, y2 + 1, "P") end
            row = y2 + 2
            if m.at(x, row) == "." then m.put(x, row, "P") end
            while isFree(row) do
                m.put(x, row, "P")
                row = row + 1
            end
        end
        return
    end
    local tips = has("?t", above) and 0 or above == "F" and 1 or 2
    m.grow(x, y1, y2, "P", max(1, tips + (below == "?" and 0 or 2)))
end

function complete.F(m, x, y)
    local x1, x2 = m.row(x, y, "F")
    local isLost = false
    for column = x1, x2 do
        local below = m.at(column, y + 1)
        if m.isLost(column, y + 1) then
            m.put(column, y, ".")
            isLost = true
        elseif has(".|x", below) then
            m.put(column, y + 1, "W")
        elseif not has("WP?", below) then
            m.put(column, y, has("Wt", m.at(column, y - 1)) and "W" or ".")
            isLost = true
        elseif below == "W" and m.at(column, y - 1) == "P" then
            complete.P(m, column, y - 1)
        end
    end
    if isLost then return end
    local left, right = joins(m.near(x1, y), -1, 0), joins(m.near(x2, y), 1, 0)
    local function extend(column)
        if m.map.erasing or not has(".W", m.at(column, y)) or not has(".WP|x?", m.at(column, y + 1)) or has("FTD", m.at(column, y - 1)) then return false end
        m.put(column, y, "F")
        return true
    end
    if not left and not right and x1 == x2 then
        if not extend(x2 + 1) and not extend(x1 - 1) then
            m.put(x1, y, not m.map.erasing and has("Wt", m.at(x1, y - 1)) and m.at(x1, y + 1) == "W" and "W" or ".")
        end
        return
    end
    -- Something has to stand behind the right end, on the left it looks better.
    if not right then
        local above = m.at(x2, y - 1)
        if m.erased(x2, y - 1) == "W" then
            m.put(x2, y, ".") -- the floor gets shorter together with what stood on its end
        elseif has(".x", above) then
            m.put(x2, y - 1, "W")
        elseif not has("Wt?", above) and not extend(x2 + 1) then
            if has("P|", above) then m.put(x2, y - 1, "W") else m.put(x2, y, ".") end
        end
    end
    if not left then
        local above = m.at(x1, y - 1)
        if above == "P" then
            if not extend(x1 - 1) then m.put(x1, y - 1, "W") end
        elseif has(".x", above) and not m.map.erasing and kindOf[m.map.original(x1, y)] ~= "F" then
            m.put(x1, y - 1, "W")
        end
    end
end

-- Is there room for a pit in this column, or for its side, which is one row longer?
local function isDeep(m, x, y, isSide)
    for row = y - DEPTH - 3, y + DEPTH + 3 do
        local letter = m.at(x, row)
        if letter == "T" and row ~= y then return false end -- another pit
        if row >= y - 1 and row <= y + DEPTH + (isSide and 2 or 1) and not has(SOFT .. "?", letter) then return false end
    end
    return true
end

-- Takes away one column of a pit, with what was there only for the pit.
local function removeColumn(m, x, y)
    local last = y + DEPTH + 2
    if m.at(x, y - 1) ~= "t" and m.at(x, y - 2) ~= m.at(x, y - 1) then m.put(x, y - 1, ".") end
    for row = y, has("WFP", m.at(x, last + 1)) and y + DEPTH or last do
        if has("TFWDP", m.at(x, row)) then m.put(x, row, ".") end
    end
end

-- The same with a post on its side. In a palisade it had taken the place of a whole column. `side` points outside.
local function removeSide(m, x, y, side)
    if m.at(x, y - 1) == "P" and m.at(x, y - 2) == "P" then return end -- it goes higher, so it isn't there only for the pit
    local isFloor, last = m.at(x, y) == "F" and has("FT", m.at(x + side, y)), y + DEPTH + 2
    if m.at(x, last + 1) == "P" then
        if m.at(x - side, last + 1) ~= "W" then return end
        local row = y + DEPTH + 1
        while m.at(x, row) == "P" and m.at(x - side, row) == "W" do
            m.put(x, row, "W")
            row = row + 1
        end
        last = y + DEPTH
    end
    if not isFloor then return removeColumn(m, x, y) end
    for i = y + 1, last do
        if m.at(x, i) == "P" then m.put(x, i, ".") end
    end
end

-- A pit from which something was erased loses these columns. What is left has to be a pit, too, or goes away.
local function splitPit(m, x1, x2, y)
    local isCut, isAny = {}, false
    for column = x1 - 1, x2 + 1 do
        for row = (column < x1 or column > x2) and y or y - 1, y + DEPTH + 2 do
            if m.isLost(column, row) then isCut[column], isAny = true, true end
        end
    end
    if not isAny then return false end
    if isCut[x1 - 1] then removeSide(m, x1 - 1, y, -1) end
    if isCut[x2 + 1] then removeSide(m, x2 + 1, y, 1) end
    local first = x1
    for column = x1, x2 + 1 do
        if isCut[column] or column > x2 then
            local left, right = isCut[first - 1] and first or first - 1, isCut[column] and column - 1 or column
            if right - left < 3 then
                if left < first and first == x1 then removeSide(m, left, y, -1) end
                if right == column then removeSide(m, right, y, 1) end
                for i = first, column - 1 do removeColumn(m, i, y) end
            else
                for _, i in ipairs({ left, right }) do
                    if i >= x1 and i <= x2 then m.put(i, y, "F") end -- becomes the side of what is left
                end
            end
            if column <= x2 then removeColumn(m, column, y) end
            first = column + 1
        end
    end
    return true
end

function complete.T(m, x, y)
    local x1, x2 = m.row(x, y, "T")
    if m.map.erasing and splitPit(m, x1, x2, y) then return end
    -- Closes when there's no room for it any more.
    local function close()
        for column = x1, x2 do
            m.put(column, y, "F")
            for row = y + 1, y + DEPTH do
                if m.at(column, row) == (row == y + 1 and "W" or row == y + 2 and "D" or "P") then m.put(column, row, "W") end
            end
        end
    end
    for column = x1, x2 do
        if not isDeep(m, column, y) then return close() end
    end
    if x1 == x2 then
        for _, column in ipairs({ x2 + 1, x1 - 1 }) do
            if not m.map.erasing and has(".WF", m.at(column, y)) and isDeep(m, column, y) then return m.put(column, y, "T") end
        end
        return close()
    end
    for column = x1, x2 do
        if y > 0 and m.at(column, y - 1) ~= "t" then m.put(column, y - 1, "W") end
        for row = y + 1, min(y + DEPTH, m.map.height - 1) do
            m.put(column, row, row == y + 1 and "W" or row == y + 2 and "D" or "P")
        end
        if has(".FTD|x", m.at(column, y + DEPTH + 1)) then m.put(column, y + DEPTH + 1, "W") end
    end
    -- Posts or towers on both sides keep the tar in.
    for _, column in ipairs({ x1 - 1, x2 + 1 }) do
        local letter = m.at(column, y)
        if has(BODY, letter) then
            for row = y + 1, y + DEPTH do
                if has(SOFT, m.at(column, row)) then m.put(column, row, "t") end
            end
        elseif letter ~= "?" and not isDeep(m, column, y, true) then
            if x2 - x1 < 2 then return close() end
            return m.put(column < x1 and x1 or x2, y, "F") -- so its last tile becomes the side
        elseif letter ~= "?" then
            if letter ~= "P" then m.put(column, y, "F") end
            for row = y + 1, min(y + DEPTH, m.map.height - 1) do m.put(column, row, "P") end
            if m.at(column, y - 1) == "." and not m.map.erasing and kindOf[m.map.original(column, y)] ~= "F" then
                m.put(column, y - 1, "P")
            end
        end
    end
end

function complete.D(m, x, y)
    if m.at(x, y - 1) ~= "W" or m.at(x, y - 2) ~= "T" then return m.put(x, y, m.map.erasing and "." or "W") end
    if m.at(x, y + 1) ~= "P" then complete.T(m, x, y - 2) end
end

-- Sides of a tower depend on how high its neighbours are, so they are drawn anew from the top to the bottom.
local function drawSides(m, x, y)
    if not has(BODY, m.at(x, y)) then return end
    local first, last = m.column(x, y, BODY)
    local tops = {}
    for row = first, last do
        local isRoom = false
        for dx = -3, 3 do
            local isTower = has(BODY, m.at(x + dx, row))
            tops[dx] = isTower and (tops[dx] or m.column(x + dx, row, BODY)) or nil
            if math.abs(dx) == 1 and m.at(x + dx, row) == "r" then isRoom = true end
        end
        if m.at(x, row) == "t" and not isRoom then
            local own = sideOf(function(dx) return m.at(x + dx, row) end, function(dx) return tops[dx] end)
            if (SIDES[m.map.get(x, row)] or 0) ~= own then m.map.set(x, row, own < 0 and 96 or own > 0 and 97 or 105) end
        end
    end
end

-- Columns of a tower that is too narrow or not much higher than what is next to it get lower. `top` holds their tops.
local function lowerTops(m, top, x1, x2, y)
    local bottom = {}
    for x = x1, x2 do
        local _, last = m.column(x, y, BODY)
        bottom[x] = last
    end
    local function outside(x)
        if m.at(x, y) == "?" then return -1 end
        for row = y, bottom[x < x1 and x1 or x2] do
            if has(BODY, m.at(x, row)) then return (m.column(x, row, BODY)) end
        end
    end
    top[x1 - 1], top[x2 + 1] = outside(x1 - 1), outside(x2 + 1)
    for _ = 1, 50 do
        local isDone, a = true, x1
        while a <= x2 do
            local b, own = a, top[a]
            while b < x2 and top[b + 1] == own do b = b + 1 end
            local left, right = top[a - 1], top[b + 1]
            local needed = 1 + ((not left or left > own) and 1 or 0) + ((not right or right > own) and 1 or 0)
            local to
            if b - a + 1 < needed then
                to = max(own + 1, min(left and left > own and left or 999, right and right > own and right or 999))
            else
                for _, other in pairs({ left or own, right or own }) do
                    if other < own and own < other + CAP then to = other + CAP end
                end
                for _, other in pairs({ left or own, right or own }) do
                    if other > own and other < own + CAP then to = other end
                end
            end
            if to and own < 999 then
                for x = a, b do top[x] = to > bottom[x] and 999 or to end
                isDone = false
            elseif a == b and left and right and max(left, right) < own and math.abs(left - right) < CAP then
                -- Tops of two towers don't fit in one column between them.
                local last = b + 1
                while last < x2 and top[last + 1] == right do last = last + 1 end
                local first = a - 1
                while first > x1 and top[first - 1] == left do first = first - 1 end
                local isRight = a == x1 or b < x2 and last - b >= a - first
                if a > x1 or b < x2 then
                    top[isRight and b + 1 or a - 1] = own
                    isDone = false
                end
            end
            a = b + 1
        end
        if isDone then break end
    end
    for x = x1, x2 do
        for row = y, bottom[x] do
            if row < top[x] then m.put(x, row, top[x] < 999 and row >= top[x] - CAP and "c" or ".") end
        end
    end
end

local finishTop
function finishTop(m, x, y)
    if m.at(x, y - 1) == "?" then return end
    local function isTop(column) return has(BODY, m.at(column, y)) and not has(BODY .. "?", m.at(column, y - 1)) end
    local x1, x2 = x, x
    while isTop(x1 - 1) do x1 = x1 - 1 end
    while isTop(x2 + 1) do x2 = x2 + 1 end
    if x > x1 and x < x2 and m.at(x, y - 1) == "c" and m.at(x, y - 2) == "c" and m.at(x, y - 3) == "c" then return end
    local function isFree(column) return not has(BODY .. "?", m.at(column, y)) end
    local left, right = isFree(x1 - 1), isFree(x2 + 1)
    if m.map.erasing then
        local top, isCut = {}, x2 - x1 < (left and 1 or 0) + (right and 1 or 0)
        for column = x1, x2 do
            top[column] = y
            for row = y - CAP, y - 1 do
                -- Nothing sticks out over an erased place either.
                if has(BODY .. "c", m.erased(column, row)) or m.isLost(column - 1, row) or m.isLost(column + 1, row) then
                    top[column], isCut = row + CAP + 1, true
                end
            end
        end
        -- Tops of two towers don't fit in one column between them, so one gets lower, or loses a column next to a notch.
        for _, side in ipairs({ -1, 1 }) do
            local edge, own = side < 0 and x1 or x2, x2 - x1 + 1
            for row = y - CAP + 1, isFree(edge + side) and y + CAP - 1 or y - CAP do
                local function isOther(column) return has(BODY, m.at(column, row)) and not has(BODY, m.at(column, row - 1)) end
                local width, first = 0, y
                while isOther(edge + side * (width + 2)) do width = width + 1 end
                while has(SOFT .. "ck", m.at(edge + side, first)) do first = first + 1 end
                local isNotch = has(BODY, m.at(edge + side, first))
                if width > 0 and isNotch and own > width then
                    return finishTop(m, edge + 2 * side, row)
                elseif width > 0 then
                    isCut = true
                    if isNotch and own > 3 then
                        top[edge] = first
                    else
                        for column = x1, x2 do top[column] = max(top[column], row + CAP) end
                    end
                end
            end
        end
        if isCut then return lowerTops(m, top, x1, x2, y) end
    end
    for _, side in ipairs({ -1, 1 }) do
        local column = side < 0 and x1 - 1 or x2 + 1
        if (side < 0 and left or side > 0 and right) and not m.map.erasing then
            -- A neighbour that is almost as high becomes equal, and a gap that is too narrow for two tops is filled.
            for row = y + 1, y + CAP - 1 do
                if has(BODY, m.at(column, row)) then return m.fill(column, y, row - 1, "t") end
            end
            for row = y - CAP + 1, y + CAP - 1 do
                local other = column + side
                if has(BODY, m.at(other, row)) and not has(BODY, m.at(other, row - 1)) then
                    local start, last = max(y, row), select(2, m.column(other, row, BODY))
                    for line = start, last do
                        if not has(SOFT .. "ck", m.at(column, line)) then break end
                        m.put(column, line, "t")
                    end
                    return
                end
            end
        end
    end
    for column = left and x1 - 1 or x1, right and x2 + 1 or x2 do
        for row = max(0, y - CAP), y - 1 do
            if not has(BODY, m.at(column, row)) then m.put(column, row, "c") end
        end
    end
    for _, column in ipairs({ x1, x2 }) do
        drawSides(m, column, y)
        local next = column == x1 and x1 - 1 or x2 + 1
        local _, bottom = m.column(column, y, BODY)
        local row = y
        while row <= bottom do
            if has(BODY, m.at(next, row)) then
                drawSides(m, next, row)
                row = select(2, m.column(next, row, BODY))
            end
            row = row + 1
        end
    end
end

-- A tower that nothing holds stands on a palisade, unless a part of it was erased: then all that was above falls.
local function finishBottom(m, x, y)
    local below = m.at(x, y + 1)
    if has(BODY, m.erased(x, y + 1)) then
        m.fill(x, m.column(x, y, BODY), y, ".")
    elseif m.isLost(x, y + 1) then -- the palisade was erased, so the tower ends higher
        m.fill(x, max(y - 1, (m.column(x, y, BODY))), y, "W")
    elseif has(".|x", below) and m.map.original(x, y + 1) == wmEMPTY and has(BODY, kindOf[m.map.original(x, y)] or "-") then
        return -- it was like that, as at the bottom of original maps
    elseif has(".|x", below) then
        m.put(x, y + 1, "W")
        if m.at(x, y + 2) == "." then m.put(x, y + 2, "W") end
    elseif has("ck", below) then
        m.put(x, y + 1, "t")
    end
end

-- What is left under a tower can be too narrow, when it stood partly on something. It goes away then, up to the wider part.
local function finishNarrow(m, x, y)
    local x1, x2 = m.row(x, y, BODY)
    local function isNarrow(row)
        local left, right = m.row(x, row, BODY)
        return right - left < 2 and m.at(left - 1, row) ~= "?" and m.at(right + 1, row) ~= "?"
    end
    if not isNarrow(y) then return end
    local first = y
    while has(BODY, m.at(x, first - 1)) and isNarrow(first - 1) do first = first - 1 end
    if not has(BODY, m.at(x, first - 1)) then return end
    for column = x1, x2 do
        local _, last = m.column(column, y, BODY)
        m.fill(column, first, last, ".")
        m.fill(column, first, min(first + 1, last), "W")
    end
end

function complete.t(m, x, y)
    if m.map.erasing then finishNarrow(m, x, y) end
    if not has(BODY, m.at(x, y)) then return end
    if not has(BODY .. "?", m.at(x, y + 1)) then finishBottom(m, x, y) end
    if has(BODY, m.at(x, y)) and not has(BODY, m.at(x, y - 1)) then finishTop(m, x, y) end
end

-- A room is at least two tiles wide and three high, with a wall around it.
local function fitsRoom(m, x, y)
    for side = -1, 1, 2 do
        local next = m.at(x + side, y)
        if not has("tr", m.at(x, y + side)) or not has("tr", next) or not has("tr", m.at(x + 2 * side, y)) then return false end
        if next == "t" and SIDES[m.map.get(x + side, y)] == side then return false end
    end
    return true
end
function complete.r(m, x, y)
    local x1, x2 = m.row(x, y, "r")
    local y1, y2 = m.column(x, y, "r")
    local isWall = m.at(x - 1, y) == "t" and m.at(x - 2, y) == "r" or m.at(x + 1, y) == "t" and m.at(x + 2, y) == "r"
    if not fitsRoom(m, x, y) or x1 == x2 or y2 - y1 < 2 or isWall then m.put(x, y, "t") end
end

function complete.d(m, x, y)
    if m.map.get(x, y) ~= 402 then return end
    if has("F", m.erased(x + 1, y)) then
        m.fill(x, y - 2, y + 1, "t")
    elseif m.at(x + 1, y) == "." then
        m.put(x + 1, y, "F")
        if m.at(x + 2, y) == "." then m.put(x + 2, y, "F") end
    end
end

-- What was only an addition to a tower, such as a window, leaves its wall behind when it's erased alone.
local function isAddition(tile) return tile == 85 or partOf[tile] ~= nil or kindOf[tile] == "r" or tile == 506 or tile == 508 end
local function restore(m, places)
    for _, place in ipairs(places) do
        if not isAddition(m.map.original(place[1], place[2])) then return end
    end
    for _, place in ipairs(places) do
        if kindOf[m.map.original(place[1], place[2])] ~= "k" then m.put(place[1], place[2], "t") end
    end
end

-- The top of a tower sticks out, so what was erased there can belong to a tower that is further away.
local function finishTops(m, x, y)
    if m.erased(x, y) ~= "c" then return end
    for row = y + 1, y + CAP do
        for column = x - 1, x + 1 do
            if has(BODY, m.at(column, row)) and not has(BODY, m.at(column, row - 1)) then finishTop(m, column, row) end
        end
    end
end

-- A brush that puts one thing in each place. `choose` tells if it can be there, by what's there now.
local function painter(own, choose)
    return function(tools, map, x1, y1, x2, y2, removing, isArea)
        if removing then return tools.remove(map, x1, y1, x2, y2, own) end
        local m, list = grid.open(tools, map), {}
        for y = y1, y2 do
            for x = x1, x2 do
                if tools.isAllowed(map.plane, x, y) and choose(m.at(x, y), m, x, y, isArea) then list[#list + 1] = { x, y } end
            end
        end
        m.clear(list)
        for _, place in ipairs(list) do m.put(place[1], place[2], own) end
        tools.finishLines(map)
        return grid.isAny(m, list, own)
    end
end
local palisade = painter("W", function(letter) return has(".x", letter) end)

-- A post takes the place of a whole column of a palisade.
local function post(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then return tools.remove(map, x1, y1, x2, y2, "P") end
    local m = grid.open(tools, map)
    if not isArea then
        local y = map.press and map.press[2] or y1
        for _, x in ipairs({ x1, x1 - 1, x1 + 1 }) do
            if m.at(x, y) == "P" or m.at(x, y - 1) == "P" or m.at(x, y + 1) == "P" then
                x1, x2 = x, x
                break
            end
        end
    end
    local list, isThere = {}, false
    for x = x1, x2 do
        for y = y1, y2 do
            local letter = m.at(x, y)
            isThere = isThere or letter == "P"
            if tools.isAllowed(map.plane, x, y) then
                if has(".x", letter) then
                    list[#list + 1] = { x, y }
                elseif letter == "W" and not has("TD", m.at(x, y - 1) .. m.at(x, y + 1)) then
                    local top, bottom = m.column(x, y, "W")
                    if not has("TD", m.at(x, bottom + 1)) and not has("TP", m.at(x, top - 1)) then
                        for row = top, bottom do list[#list + 1] = { x, row } end
                    end
                elseif letter == "F" and has(".x", m.at(x, y - 1)) then
                    list[#list + 1] = { x, y - 1 }
                elseif letter == "F" and m.at(x, y - 1) == "W" then
                    list[#list + 1] = { x, y }
                end
            end
        end
    end
    m.clear(list)
    for _, place in ipairs(list) do m.put(place[1], place[2], "P") end
    tools.finishLines(map)
    if #list == 0 then return isThere end
    return grid.isAny(m, list, "P")
end

-- A floor in the air gets a palisade under it, and tips at both ends. They move when it gets longer.
local function planks(tools, map, x1, y1, x2, y2, removing, isArea)
    local m = grid.open(tools, map)
    if removing then
        for y = y1, y2 do
            for x = x1, x2 do
                if m.at(x, y) == "F" and has("Wt", m.at(x, y - 1)) and m.at(x, y + 1) == "W" then m.put(x, y, "W") end
            end
        end
        return tools.remove(map, x1, y1, x2, y2, "F")
    end
    local y = y1
    if not isArea then y = y + (m.findNear(x1, x2, y, "F", 1) or 0) end
    local list = {}
    for x = x1, x2 do
        if has(".Wx", m.at(x, y)) and has(".Wx|P?", m.at(x, y + 1)) and not has("FTD", m.at(x, y - 1)) and tools.isAllowed(map.plane, x, y)
            and m.at(x, y - 1) ~= "P" then
            list[#list + 1] = { x, y }
        end
    end
    if #list == 0 then return end
    m.clear(list)
    for _, place in ipairs(list) do
        for _, next in ipairs({ place[1] - 1, place[1] + 1 }) do
            if m.at(next, y) == "F" and m.at(place[1], y) == "." and m.at(next, y - 1) == "W" and m.at(next, y - 2) == "." then
                m.put(next, y - 1, ".")
                if m.at(next, y + 1) == "W" and m.at(next, y + 2) == "." then m.put(next, y + 2, "W") end
            end
        end
    end
    local isNew = {}
    for _, place in ipairs(list) do
        m.put(place[1], y, "F")
        isNew[place[1]] = true
    end
    for _, place in ipairs(list) do
        local x = place[1]
        if isArea then
            for row = y + 1, y2 do
                if m.at(x, row) ~= "." then break end
                m.put(x, row, "W")
            end
        end
        if m.at(x, y + 1) == "." then
            m.put(x, y + 1, "W")
            local near = m.near(x, y)
            if m.at(x, y + 2) == "." and joins(near, -1, 0) and joins(near, 1, 0) then m.put(x, y + 2, "W") end
        end
    end
    tools.finishLines(map)
    for _, place in ipairs(list) do place[2] = y end
    return grid.isAny(m, list, "F")
end

-- A tower goes down through the wood it's painted on, and then to the first thing below it. The cursor points at its floor.
local function tower(tools, map, x1, y1, x2, y2, removing, isArea)
    local m = grid.open(tools, map)
    if removing then return tools.remove(map, x1, y1, x2, y2, "tckrd") end
    if not isArea and has("tckrd", m.at(x1, y1)) then return true end -- it's here already
    local top, isLeft, isRight = y1 + CAP - 1, false, false
    local function isOld(x) -- is another tower here that is almost as high?
        for row = top - CAP, top + CAP do
            if has(BODY, m.at(x, row)) then return true end
        end
        return false
    end
    if isArea then
        top = y1 + CAP
        for dx = 0, 2 do isLeft, isRight = isLeft or isOld(x1 - dx), isRight or isOld(x2 + dx) end
        -- The cap sticks out, but not where it goes on from another tower.
        if x2 - x1 >= 4 or x2 > x1 and isLeft ~= isRight then
            x1, x2 = x1 + (isLeft and 0 or 1), x2 - (isRight and 0 or 1)
        end
    end
    while x2 - x1 < 2 do
        -- Where there's a tower already, it stays as wide as it is.
        local isOn, goesOn = isOld(x1 - 1), isOld(x2 + 1)
        if isOn and not goesOn then
            x1 = x1 - 1
        elseif goesOn and not isOn then
            x2 = x2 + 1
        else
            if not isLeft or isRight then x2 = x2 + 1 end
            if not isRight and x2 - x1 < 2 then x1 = x1 - 1 end
        end
    end
    if x1 < 0 then x1, x2 = 0, x2 - x1 end
    if x2 >= map.width then x1, x2 = max(0, x1 - (x2 - map.width + 1)), map.width - 1 end
    top = min(top, map.height - 1)
    -- Next to a tower that is almost as high it's the same tower.
    local best
    for x = x1 - 2, x2 + 2 do
        for row = top - CAP, top + CAP do
            if has(BODY, m.at(x, row)) and not has(BODY, m.at(x, row - 1)) then
                local left, right = x, x
                while has(BODY, m.at(left - 1, row)) and not has(BODY, m.at(left - 1, row - 1)) do left = left - 1 end
                while has(BODY, m.at(right + 1, row)) and not has(BODY, m.at(right + 1, row - 1)) do right = right + 1 end
                if (left < x1 or right > x2) and (not best or math.abs(row - top) < math.abs(best - top)) then best = row end
            end
        end
    end
    top = best or top
    -- What is new on a side of a higher tower is at least two tiles wide.
    local function isNew(x) return not has(BODY .. "?", m.at(x, top)) end
    local function isSide(x) return not isNew(x) and has(BODY .. "?", m.at(x, top - 1)) end
    if isNew(x1) and isNew(x1 - 1) and isSide(x1 + 1) then x1 = x1 - 1 end
    if isNew(x2) and isNew(x2 + 1) and isSide(x2 - 1) then x2 = x2 + 1 end
    -- So is what is left of a lower one.
    for _, side in ipairs({ -1, 1 }) do
        local x, row = side < 0 and x1 - 1 or x2 + 1, top
        while row < map.height and not has(BODY, m.at(x, row)) do row = row + 1 end
        if row < map.height and row > top and not has(BODY .. "?", m.at(x + side, row)) and has(BODY, m.at(x - side, row)) then
            x1, x2 = min(x1, x), max(x2, x)
        end
    end
    local stops = {}
    for x = x1, x2 do
        local row = top
        if not tools.isAllowed(map.plane, x, row) then return end
        while m.at(x, row) ~= "?" and (row <= y2 or not has("." .. BODY, m.at(x, row))) do row = row + 1 end
        while has(".|xck" .. BODY, m.at(x, row)) do row = row + 1 end
        stops[x] = row -- the first row below it
    end
    -- Parts that would be too narrow next to something that holds the rest of the tower end there, too.
    local function isEnd(x, row) -- is it a side of the tower, seen from the inside?
        if stops[x] then return stops[x] < row end
        return not has(BODY .. "?", m.at(x, row - 1)) or m.at(x, row - 1) ~= "?" and m.column(x, row - 1, BODY) > top
    end
    for _ = x1, x2 do
        local a = x1
        while a <= x2 do
            local b, own = a, stops[a]
            while b < x2 and stops[b + 1] == own do b = b + 1 end
            local higher = max(a > x1 and stops[a - 1] < own and stops[a - 1] or 0, b < x2 and stops[b + 1] < own and stops[b + 1] or 0)
            if higher > 0 and b - a < (isEnd(a - 1, own) and 1 or 0) + (isEnd(b + 1, own) and 1 or 0) then
                for x = a, b do stops[x] = higher end
            end
            a = b + 1
        end
    end
    local list = {}
    for x = x1, x2 do
        for row = top, stops[x] - 1 do list[#list + 1] = { x, row } end
    end
    m.clear(list)
    for _, place in ipairs(list) do
        if not has(BODY, m.at(place[1], place[2])) then m.put(place[1], place[2], "t") end
    end
    tools.finishLines(map)
    return grid.isAny(m, list, BODY)
end

-- Windows don't touch each other. An area gets them like towers in the game: every fourth tile, in turns.
local function window(tools, map, x1, y1, x2, y2, removing, isArea)
    local m = grid.open(tools, map)
    for y = y1, y2 do
        for x = x1, x2 do
            local tile = map.get(x, y)
            if removing then
                if tile == 85 then map.set(x, y, 105) end
            elseif tile == 105 and m.at(x, y - 1) == "t" and tools.isAllowed(map.plane, x, y)
                and (not isArea or (y - y1) % 2 == 0 and (x - x1 + (y - y1) % 4) % 4 == 0) then
                local isNear = false
                for row = y - 1, y + 1 do
                    for column = x - 1, x + 1 do isNear = isNear or map.get(column, row) == 85 end
                end
                if not isNear then map.set(x, y, 85) end
            end
        end
    end
    tools.finishLines(map)
end

-- Where on a side of a tower a picture fits: the column of the tower next to the place, or nothing.
local function findWall(m, x, y1, y2, side)
    for _, column in ipairs({ x, x - side, x + side, x - 2 * side, x + 2 * side }) do
        local fits = true
        for row = y1, y2 do
            fits = fits and m.map.get(column, row) == (side < 0 and 96 or 97) and has(".Wx", m.at(column + side, row))
        end
        if fits then return column end
    end
end

local function cannon(picture, side)
    return function(tools, map, x1, y1, x2, y2, removing, isArea)
        local m = grid.open(tools, map)
        for y = y1, isArea and max(y1, y2 - 2) or y1, 4 do
            local first = isArea and y or y - 1
            if removing then break end
            local column = findWall(m, side < 0 and x2 or x1, first, first + 2, side)
            if column and tools.isAllowed(map.plane, column, first) then
                local places = {}
                for row = first, first + 2 do places[#places + 1] = { column + side, row } end
                m.clear(places)
                for j, row in ipairs(picture) do
                    for i, tile in ipairs(row) do map.set(column + i - picture.own, first + j - 1, tile) end
                end
            end
        end
        for y = y1, removing and y2 or y1 - 1 do
            for x = x1, x2 do
                local part = partOf[map.get(x, y)]
                if part and part[1] == picture then
                    for j, row in ipairs(picture) do
                        for i in ipairs(row) do
                            local cellX, cellY = x - part[2] + i, y - part[3] + j
                            if partOf[map.get(cellX, cellY)] then m.put(cellX, cellY, i == picture.own and "t" or ".") end
                            if i == picture.own then map.set(cellX, cellY, 105) end
                        end
                    end
                end
            end
        end
        tools.finishLines(map)
    end
end

-- A door in the right side of a tower, on a floor next to it. Without one it gets a small floor of its own.
local function door(tools, map, x1, y1, x2, y2, removing)
    local m = grid.open(tools, map)
    if removing then
        for y = y1, y2 do
            for x = x1, x2 do
                if m.at(x, y) == "d" then
                    for row = y - 3, y + 3 do if m.at(x, row) == "d" then m.put(x, row, "t") end end
                end
            end
        end
        return tools.finishLines(map)
    end
    local best
    for _, dy in ipairs({ 0, 1, -1, 2, -2, 3, -3 }) do
        for _, dx in ipairs({ 0, -1, 1, -2, 2 }) do
            local x, y, fits = x1 + dx, y2 + dy, true
            for row = y - 2, y + 1 do fits = fits and map.get(x, row) == 97 end
            if fits and m.at(x + 1, y) == "F" then best = best or { x, y } end
        end
    end
    for _, dx in ipairs({ 0, -1, 1, -2, 2 }) do
        if not best and findWall(m, x1 + dx, y2 - 2, y2 + 1, 1) == x1 + dx then best = { x1 + dx, y2 } end
    end
    if best and tools.isAllowed(map.plane, best[1], best[2]) then
        for j, row in ipairs(DOOR) do map.set(best[1], best[2] - 3 + j, row[1]) end
        tools.finishLines(map)
    end
end

local function room(tools, map, x1, y1, x2, y2, removing)
    local m = grid.open(tools, map)
    if removing then
        for y = y1, y2 do
            for x = x1, x2 do if m.at(x, y) == "r" then m.put(x, y, "t") end end
        end
        return tools.finishLines(map)
    end
    while x2 - x1 < 2 do
        x2 = x2 + 1
        if x2 - x1 < 2 then x1 = x1 - 1 end
    end
    while y2 - y1 < 2 do
        y1 = y1 - 1
        if y2 - y1 < 2 then y2 = y2 + 1 end
    end
    local list = {}
    for y = y1, y2 do
        for x = x1, x2 do
            if m.at(x, y) == "t" and fitsRoom(m, x, y) and tools.isAllowed(map.plane, x, y) then list[#list + 1] = { x, y } end
        end
    end
    for _, place in ipairs(list) do m.put(place[1], place[2], "r") end
    tools.finishLines(map)
    return grid.isAny(m, list, "r")
end

-- Tar takes the place of a floor, or lies in a palisade.
local function tar(tools, map, x1, y1, x2, y2, removing, isArea)
    local m = grid.open(tools, map)
    if removing then
        for y = y1, y2 do
            for x = x1, x2 do
                if m.at(x, y) == "T" then
                    local from, to = m.row(x, y, "T")
                    for column = from, to do
                        m.put(column, y, "W")
                        for row = y + 2, y + DEPTH do
                            if has("DP", m.at(column, row)) then m.put(column, row, "W") end
                        end
                    end
                end
            end
        end
        return tools.finishLines(map)
    end
    local y = y1
    if not isArea then y = y + (m.findNear(x1, x2, y, "T", 2) or m.findNear(x1, x2, y, "F", 1) or 0) end
    local list = {}
    for x = x1, x2 do
        if has(".WFx|", m.at(x, y)) and isDeep(m, x, y) and tools.isAllowed(map.plane, x, y) then
            list[#list + 1] = { x, y }
        end
    end
    m.clear(list)
    for _, place in ipairs(list) do
        local x = place[1]
        -- A post that was a side of the pit gives way to what is under the rest of the tar.
        for _, side in ipairs({ -1, 1 }) do
            if m.at(x + side, y) == "T" and m.at(x, y + 1) == "P" then
                local row = y + DEPTH + 1
                while m.at(x, row) == "P" do
                    m.put(x, row, m.at(x + side, row) == "W" and "W" or ".")
                    row = row + 1
                end
            end
        end
        m.put(x, y, "T")
        -- What stands on the end of the floor moves away from the pit.
        for _, side in ipairs({ -1, 1 }) do
            local next = x + side
            if m.at(next, y) == "F" and not joins(m.near(next, y), side, 0) and m.at(next, y - 1) == "W" and m.at(next, y - 2) == "." then
                m.put(next, y - 1, ".")
            end
        end
    end
    -- Tips of posts stand next to the tar also on a floor that was there before.
    for _, x in ipairs({ x1 - 1, x2 + 1 }) do
        if #list > 0 and m.at(x, y) == "F" and m.at(x, y - 1) == "." then m.put(x, y - 1, "P") end
    end
    tools.finishLines(map)
    return grid.isAny(m, list, "T")
end

local GOO = { [313] = "LEVEL_GOOLEFT", [314] = "LEVEL_GOOCENTER", [315] = "LEVEL_GOORIGHT" }

-- What can be selected. Rows of a tower that are equally wide go together, with all that stands on them. A click on the top or
-- on the outer half of a cannon means the tower next to it.
local function towerPart(parts, map, x, y)
    local m = grid.open(parts.tools, map)
    if m.at(x, y) == "k" then
        x = has(BODY, m.at(x + 1, y)) and x + 1 or x - 1
    elseif m.at(x, y) == "c" then
        local foundX, foundY
        for row = y + 1, y + CAP do
            for _, dx in ipairs({ 0, 1, -1 }) do
                if not foundX and has(BODY, m.at(x + dx, row)) then foundX, foundY = x + dx, row end
            end
        end
        x, y = foundX or x, foundY or y
    end
    if not has(BODY, m.at(x, y)) then return end
    local x1, x2 = m.row(x, y, BODY)
    local function isSame(row)
        if not has(BODY, m.at(x1, row)) then return false end
        local left, right = m.row(x1, row, BODY)
        return left == x1 and right == x2
    end
    local y1, y2, isOn = y, y, false
    while isSame(y1 - 1) do y1 = y1 - 1 end
    while isSame(y2 + 1) do y2 = y2 + 1 end
    for column = x1, x2 do isOn = isOn or has(BODY, m.at(column, y2 + 1)) end
    local own, others, list, seen = {}, {}, {}, {}
    local function add(column, row, to)
        local k = parts.tools.key(column, row)
        if seen[k] then return end
        seen[k] = true
        list[#list + 1] = { column, row }
        to[#to + 1] = list[#list]
    end
    for row = y1, y2 do
        for column = x1, x2 do add(column, row, own) end
    end
    for _, cell in ipairs(list) do -- it grows on the way
        for _, step in ipairs({ { 0, -1 }, { -1, 0 }, { 1, 0 }, { 0, 1 } }) do
            local column, row = cell[1] + step[1], cell[2] + step[2]
            if row < y1 and has(BODY, m.at(column, row)) then add(column, row, others) end
        end
    end
    for i = 1, #list do
        local column, row = list[i][1], list[i][2]
        for line = has(BODY, m.at(column, row - 1)) and row or row - CAP, row do
            for next = column - 1, column + 1 do
                if m.at(next, line) == (line < row and "c" or "k") then add(next, line, others) end
            end
        end
    end
    return own, others, isOn and { sides = "lrt", moves = "x", isOn = true } or nil
end

-- Is there a floor next to a door, or room for one? `x`, `y` is the place on the right of its tile 402.
local function hasFloor(m, x, y)
    return m.at(x, y) == "F" or m.at(x, y) == "." and has(".WP|x?", m.at(x, y + 1)) and not has("FT", m.at(x, y - 1))
end
-- Can a part of a tower stand here? One that stands on a wider part can't stick out of it.
local function towerFits(parts, map, left, top, found)
    local m = grid.open(parts.tools, map)
    for x = left, found.options.isOn and left + found.x2 - found.x1 or left - 1 do
        if not has(BODY, m.at(x, top + found.y2 - found.y1 + 1)) then return false end
    end
    for _, cell in ipairs(found.all) do
        if cell[3] == 402 and not hasFloor(m, cell[1] + left - found.x1 + 1, cell[2] + top - found.y1) then return false end
    end
    return true
end

local function towerShape(parts, map, left, top, right, bottom, found)
    if right - left < 2 or bottom - top + 1 < (found.options.isOn and CAP or 1) then return end
    local m, list, seen, stands = grid.open(parts.tools, map), {}, {}, {}
    local function add(x, y, tile)
        local k = parts.tools.key(x, y)
        if seen[k] then return end
        seen[k] = true
        list[#list + 1] = { x, y, tile }
    end
    for _, cell in ipairs(found.all) do
        local x, y, tile, letter = cell[1], cell[2], cell[3], cell[4]
        if y < found.y1 then
            if letter ~= "c" and (y < top or x < left or x > right) then add(x, y, tile) end
            if y == found.y1 - 1 and has(BODY, letter) then
                stands[x] = true
                if x < left or x > right then return end
            end
        elseif partOf[tile] then
            -- Cannons and doors go with their side.
            local newX = x + (partOf[tile][1] == CANNONS.left and left - found.x1 or right - found.x2)
            if y >= top and y <= bottom then add(newX, y, tile) end
        end
    end
    for _, cell in ipairs(found.cells) do
        local x, y = cell[1], cell[2]
        local isIn = x >= left and x <= right and y >= top and y <= bottom
        if isIn or y < top and stands[x] then add(x, y, partOf[cell[3]] and letters.t[1] or cell[3]) end
    end
    for x = left, right do
        -- What sticks out of a wider part under it makes this one wider, too.
        local last, side = bottom, x < found.x1 and found.x1 or x > found.x2 and found.x2
        if side and found.options.isOn and not has(BODY, m.at(x, bottom + 1)) then last = select(2, m.column(side, bottom, BODY)) end
        for y = top, last do add(x, y, letters.t[1]) end
    end
    return list
end

-- A picture in a wall of a tower: its places, and where else it fits.
local function pictureIn(picture)
    return function(_, map, x, y)
        local list, own = grid.placesOf(map.get, x, y)
        return own == picture and list or nil
    end
end
local function fitsWall(picture, side)
    return function(parts, map, left, top)
        local m, own = grid.open(parts.tools, map), left + picture.own - 1
        for row = top, top + #picture - 1 do
            local isFree = has(".Wx", m.at(own + side, row))
            if picture == DOOR and row == top + 2 then isFree = hasFloor(m, own + side, row) end
            if m.at(own, row) ~= "t" or partOf[map.get(own, row)] or m.at(own, row - 1) == "c" or not isFree then return false end
        end
        return true
    end
end
local function leaveWall(map, x, y, letter)
    if letter ~= "k" then return "t" end
    return (kindOf[map.get(x - 1, y)] == "W" or kindOf[map.get(x + 1, y)] == "W") and "W" or nil
end

local function pit(parts, map, x, y)
    local m = grid.open(parts.tools, map)
    local row = y
    while row > y - DEPTH and m.at(x, row) ~= "T" do row = row - 1 end
    if m.at(x, row) ~= "T" then return end
    local x1, x2 = m.row(x, row, "T")
    local list = {}
    for column = x1 - 1, x2 + 1 do
        local isSide = column < x1 or column > x2
        local first, last = row, row + DEPTH
        if isSide then
            if m.at(column, row - 1) == "P" and m.at(column, row - 2) ~= "P" then first = row - 1 end
            if has(BODY .. "?", m.at(column, row)) then last = first - 1 end
            while last >= first and last < row + DEPTH + 2 and m.at(column, last + 1) == "P" do last = last + 1 end
        end
        for line = first, last do
            list[#list + 1] = { column, line, line > row and (isSide and "P" or ("WDP"):sub(line - row, line - row)) or nil }
        end
    end
    return list
end
-- Its bottom can be below the map, but not its sides beside it.
local function pitFits(_, map, left, _, found)
    return left >= 0 and left + found.x2 - found.x1 < map.width
end

-- A small platform in the air goes whole.
local function platform(parts, map, x, y)
    local m = grid.open(parts.tools, map)
    local list, x1, y1, x2, y2 = parts.joined(map, x, y, "WFPTD", nil, 24)
    if not list or y2 - y1 >= 16 or x2 - x1 < 2 then return end
    local isFloor = false
    for _, cell in ipairs(list) do
        isFloor = isFloor or m.at(cell[1], cell[2]) == "F"
        if has(BODY .. "ck?", m.at(cell[1] - 1, cell[2])) or has(BODY .. "ck?", m.at(cell[1] + 1, cell[2])) then return end
    end
    return isFloor and list or nil
end

-- Posts next to each other that are equally high.
local function posts(parts, map, x, y)
    local m = grid.open(parts.tools, map)
    local y1, y2 = m.column(x, y, "P")
    if m.at(x, y1 - 1) == "D" then return end -- the bottom of a pit
    local function isSame(column)
        if m.at(column, y1) ~= "P" then return false end
        local top, bottom = m.column(column, y1, "P")
        return top == y1 and bottom == y2
    end
    local x1, x2, list = x, x, {}
    while isSame(x1 - 1) do x1 = x1 - 1 end
    while isSame(x2 + 1) do x2 = x2 + 1 end
    for row = y1, y2 do
        for column = x1, x2 do list[#list + 1] = { column, row } end
    end
    return list
end

local WOOD = { x = { W = "W", F = "F" }, y = { W = "W" } }
local structures = {
    { brush = "Window in a tower", letters = "t", sides = "", over = "t", leaves = { t = "t" },
        cells = function(_, map, x, y) return map.get(x, y) == 85 and { { x, y } } or nil end,
        fits = function(_, map, left, top)
            local isRight = map.get(left, top) == 105 and kindOf[map.get(left, top - 1)] == "t"
            for y = top - 1, top + 1 do
                for x = left - 1, left + 1 do isRight = isRight and map.get(x, y) ~= 85 end
            end
            return isRight
        end },
    { brush = "Cannon on the left", letters = "tk", sides = "", over = "tW", leaves = leaveWall, cells = pictureIn(CANNONS.left),
        fits = fitsWall(CANNONS.left, -1) },
    { brush = "Cannon on the right", letters = "tk", sides = "", over = "tW", leaves = leaveWall, cells = pictureIn(CANNONS.right),
        fits = fitsWall(CANNONS.right, 1) },
    { brush = "Door of a tower", letters = "d", sides = "", over = "t", leaves = leaveWall, cells = pictureIn(DOOR),
        fits = fitsWall(DOOR, 1) },
    { brush = "Room in a tower", letters = "r", over = "t", leaves = { r = "t" } },
    { brush = "Tower", letters = "tckrd", over = "WPFck", behind = WOOD, loses = "c", heals = true, adapts = true, cells = towerPart,
        fits = towerFits, shape = towerShape },
    { brush = { name = "Small platform", name_PL = "Mała platforma" }, letters = "WFPTD", sides = "lr", middle = true, avoids = "P",
        cells = platform },
    { brush = "Tar pit", letters = "TDWPF", sides = "lr", middle = true, over = "WF", adapts = true, cuts = "WDP", cells = pit,
        fits = pitFits, behind = WOOD },
    { brush = "Floor", letters = "F", along = "x", sides = "lr", over = "W", leaves = function(map, x, y)
        return kindOf[map.get(x, y - 1)] == "W" and kindOf[map.get(x, y + 1)] == "W" and "W" or nil
    end },
    { brush = "Post", letters = "P", over = "W", behind = WOOD, adapts = true, cells = posts },
    { brush = "Palisade", letters = "W", edges = true, adapts = true },
}

return include("brushes") {
    things = { letters = letters, draw = draw, complete = grid.finish(complete, restore, finishTops), structures = structures },
    objects = {
        { logic = "GooCoverup", x = 32, y = 153, z = 5010, imageSets = GOO }, -- the surface of tar in front of Claw
        { logic = "TowerCannonLeft", x = 28, y = 76, z = 0, imageSets = { [83] = "LEVEL_TOWERCANNONLEFT" } },
        { logic = "TowerCannonRight", x = 101, y = 77, z = 0, imageSets = { [86] = "LEVEL_TOWERCANNONRIGHT" } },
    },
    brushes = {
        { name = "Palisade", name_PL = "Palisada", icon = 48, drag = "paint", place = palisade, sizes = true },
        { name = "Floor", name_PL = "Podłoga", icon = 29, drag = "row", place = planks },
        { name = "Post", name_PL = "Pal", icon = 14, drag = "column", place = post },
        { name = "Tower", name_PL = "Baszta", icon = 105, place = tower, sizes = true,
            decorations = { "LEVEL_TOWERCANNON", "LEVEL_TORCHSTAND", "LEVEL_RAUXPAINTING", "LEVEL_CARPET", "LEVEL_LARODOOR" } },
        { name = "Window in a tower", name_PL = "Okno w baszcie", icon = 85, drag = "move", place = window },
        { name = "Cannon on the left", name_PL = "Armata po lewej", icon = 89, drag = "move", place = cannon(CANNONS.left, -1) },
        { name = "Cannon on the right", name_PL = "Armata po prawej", icon = 90, drag = "move", place = cannon(CANNONS.right, 1) },
        { name = "Room in a tower", name_PL = "Pokój w baszcie", icon = 507, drag = "move", place = room },
        { name = "Door of a tower", name_PL = "Drzwi baszty", icon = 401, drag = "move", place = door },
        { name = "Tar pit", name_PL = "Dół ze smołą", icon = 314, drag = "row", place = tar },
        { name = "Ladder", name_PL = "Drabina", icon = 27, line = { 16, 27, 22, shortest = 3, avoids = "PTDtckrd" } },
        { name = "Cloud", name_PL = "Chmura", icon = 322, stamp = { { 322, 323 } }, avoids = "WPFTDtckrd" },
    },
}
