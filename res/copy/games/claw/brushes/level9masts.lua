-- Masts of level 9: a column of tiles down to a belt or to a thin post, or to its own end in the air. Yards lie across it, with sails and
-- nets on them. A mast with all its yards is one picture for the shared brushes, see `varied` in level9.lua.
local floor, min, max = math.floor, math.min, math.max
local TOP, BODY, KNOT, BOTTOM = 111, 114, 115, 116
local LONGEST = 40 -- how far down it looks for something to stand on
local NET = { 58, 64 } -- a net's middle and its end
-- Columns of a yard, each from the yard down. What hangs from it is in the third row.
local CROSS, LEFT, RIGHT, BEAM = { 112, 113 }, { 129, 134 }, { 121, 126 }, { 120, 125 }
local SAILS = {
    { { 131, 136 }, { 117, 122, 127 }, { 118, 123, 128 }, { 119, 124 } },
    { { 131, 136 }, { 132, 137, 139 }, { 133, 138, 140 }, { 119, 124 } },
}
local TIED = { 141, 142, NET[2] } -- where a net is tied to the yard
local PARTS = { 6, 5 } -- how many columns the left and the right half of a new yard have
local WIDEST = 23 -- and how many they can have

local rowOf = { [135] = 1 } -- [tile] = its row in a yard, counted from 0
for _, column in ipairs({ CROSS, LEFT, RIGHT, BEAM, TIED, SAILS[1][1], SAILS[1][2], SAILS[1][3], SAILS[1][4], SAILS[2][2], SAILS[2][3] }) do
    for row, tile in ipairs(column) do rowOf[tile] = tile ~= NET[2] and row - 1 or nil end
end
local isMast = { [BODY] = true, [KNOT] = true, [BOTTOM] = true, [CROSS[1]] = true, [CROSS[2]] = true }

local result = { isMast = isMast }

-- Half of a yard with so many columns, from the left to the right. It has a sail and a net when there's room for them. The net is at
-- the end on the left, and next to the sail on the right.
local function half(count, isRight)
    local rest = count - 1
    local sail = rest >= 5 and SAILS[isRight and 1 or 2] or {}
    rest = rest - #sail
    local net = rest >= 2 and (#sail > 0 or not isRight) and { TIED } or {}
    local list = {}
    local function add(columns) for _, column in ipairs(columns) do list[#list + 1] = column end end
    add(isRight and sail or { LEFT })
    add(net)
    for _ = 1, rest - #net do add({ BEAM }) end
    add(isRight and { RIGHT } or sail)
    return list
end
-- Tiles of a yard { x, y, tile } with its mast in the column 0.
local function yard(left, right)
    local cells, columns = {}, half(left, false)
    columns[#columns + 1] = CROSS
    for _, column in ipairs(half(right, true)) do columns[#columns + 1] = column end
    for i, column in ipairs(columns) do
        for row, tile in ipairs(column) do cells[#cells + 1] = { i - 1 - left, row - 1, tile } end
    end
    return cells
end

-- One half of a yard with another number of columns. They are listed from its end to the mast. Pieces of the yard without anything on
-- them come and go first. Then the sail goes, and the net is the last one, because it's for climbing.
local function resizeHalf(columns, count, isRight)
    local family, list = result.varied, {}
    for i, column in ipairs(columns) do list[i] = column end
    local function isSail(column) return column and column[1] ~= BEAM[1] and column[1] ~= TIED[1] end
    local function replace(first, last, others)
        local new = {}
        for i = 1, first - 1 do new[i] = list[i] end
        for _, column in ipairs(others) do new[#new + 1] = column end
        for i = last + 1, #list do new[#new + 1] = list[i] end
        for i = first - 1, first - 1 + #others do
            local one, other = new[i], new[i + 1] or CROSS
            if isRight then one, other = other, one end
            if not family.meets(family.across, one[1], other[1]) then return end
        end
        return new
    end
    local function without(tile)
        for i = 2, #list do
            local new = list[i][1] == tile and replace(i, i, {})
            if new then return new end
        end
    end
    local function withoutSail()
        for i = 2, #list do
            if isSail(list[i]) then
                local last, beams = i, {}
                while isSail(list[last + 1]) and last < i + 3 do last = last + 1 end
                for n = 1, last - i do beams[n] = BEAM end
                return replace(i, last, beams)
            end
        end
    end
    while #list > count do
        list = without(BEAM[1]) or withoutSail() or without(TIED[1])
        if not list then return end
    end
    while #list < count do
        local i = list[2] and list[2][1] == TIED[1] and 3 or 2 -- a net at the end stays there
        table.insert(list, i, list[i] and list[i][1] == BEAM[1] and list[i] or BEAM)
    end
    return list
end
-- A yard { x1 =, x2 =, y =, mast =, cells = } from other columns: its tiles, or nothing when they don't fit there.
local function resizeYard(own, x1, x2)
    if x1 >= own.mast or x2 <= own.mast or own.mast - x1 > WIDEST or x2 - own.mast > WIDEST then return end
    local columns, cells = {}, {}
    for _, cell in ipairs(own.cells) do
        columns[cell[1]] = columns[cell[1]] or {}
        columns[cell[1]][cell[2] - own.y + 1] = cell[3]
    end
    local halves = { {}, {} }
    for x = own.x1, own.mast - 1 do table.insert(halves[1], columns[x]) end
    for x = own.x2, own.mast + 1, -1 do table.insert(halves[2], columns[x]) end
    for i, side in ipairs({ x1, x2 }) do
        local list = resizeHalf(halves[i], math.abs(own.mast - side), i == 2)
        if not list then return end
        for n, column in ipairs(list) do columns[i == 1 and side + n - 1 or side - n + 1] = column end
    end
    for x = x1, x2 do
        for row, tile in ipairs(columns[x]) do cells[#cells + 1] = { x, own.y + row - 1, tile } end
    end
    return cells
end

-- Where the mast in this column ends when it goes down from a row: its last row, and whether something holds it there.
local function findEnd(tools, map, x, y)
    for row = y, y + LONGEST do
        local letter = tools.letter(map, x, row)
        if letter == "P" or letter == "C" then return row - 1, true end
        if letter ~= "." then return row - 1, false end
    end
    return y + LONGEST, false
end
local function bodyTile(x, y) return (x * 3 + y) % 4 == 0 and KNOT or BODY end
-- Tiles of a mast from a row to the one where it ends. It has an end of its own when nothing holds it.
local function addBody(cells, x, y, last, isHeld)
    for row = y, last do cells[#cells + 1] = { x, row, not isHeld and row == last and BOTTOM or bodyTile(x, row) } end
end

-- Makes a picture from a list of { x, y, tile } in places on the map: the picture and its upper left corner.
local function toPicture(cells)
    local left, top, right, bottom = math.huge, math.huge, -math.huge, -math.huge
    for _, cell in ipairs(cells) do
        left, top, right, bottom = min(left, cell[1]), min(top, cell[2]), max(right, cell[1]), max(bottom, cell[2])
    end
    local picture = { width = right - left + 1, height = bottom - top + 1 }
    for i, cell in ipairs(cells) do picture[i] = { cell[1] - left, cell[2] - top, cell[3], own = true } end
    return picture, left, top
end

local function isFree(tools, map, x, y) return map.get(x, y) == wmEMPTY and tools.isAllowed(map.plane, x, y) end

-- A moved mast stands on what is below it, or ends in the air.
function result.adapt(tools, map, picture, left, top)
    local column, last
    for _, cell in ipairs(picture) do
        if isMast[cell[3]] and (not last or cell[2] > last) then column, last = cell[1], cell[2] end
    end
    if not column then return picture end
    local fixed = 0 -- what is above this row stays as it is
    for _, cell in ipairs(picture) do if cell[1] == column and cell[3] == CROSS[2] then fixed = max(fixed, cell[2]) end end
    local x, bottom, isHeld = left + column, findEnd(tools, map, left + column, top + fixed + 1)
    if not isHeld then bottom = min(bottom, top + last) end
    if bottom <= top + fixed then return picture end
    local new = { width = picture.width, height = 0, brush = picture.brush, varied = picture.varied }
    for _, cell in ipairs(picture) do
        if not (cell[1] == column and cell[2] > fixed) then
            new[#new + 1] = cell
            new.height = max(new.height, cell[2] + 1)
        end
    end
    local body = {}
    addBody(body, x, top + fixed + 1, bottom, isHeld)
    for _, cell in ipairs(body) do new[#new + 1] = { column, cell[2] - top, cell[3], own = true } end
    new.height = max(new.height, bottom - top + 1)
    return new
end

function result.mast(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then
        local painted = {}
        for y = y1, y2 do
            for x = x1, x2 do
                for _, k in ipairs(tools.findStamp(map, x, y, result.brush) or {}) do painted[k] = true end
            end
        end
        tools.change(map, {}, painted, true)
        return tools.finishLines(map)
    end
    local x, left, right = isArea and floor((x1 + x2) / 2) or x2, PARTS[1], PARTS[2]
    if isArea and x2 - x1 >= 4 then left, right = min(x - x1, WIDEST), min(x2 - x, WIDEST) end
    if tools.findStamp(map, x, y1, result.brush) then return end -- it's already here
    local cells = { { x, y1, TOP } }
    for _, cell in ipairs(yard(left, right)) do cells[#cells + 1] = { x + cell[1], y1 + 1 + cell[2], cell[3] } end
    local last, isHeld = findEnd(tools, map, x, y1 + 3)
    if not isHeld then last = min(last, isArea and max(y2, y1 + 4) or y1 + 4) end
    if last < y1 + 4 then return end
    addBody(cells, x, y1 + 3, last, isHeld)
    for _, cell in ipairs(cells) do if not isFree(tools, map, cell[1], cell[2]) then return end end
    tools.placeStamp(map, toPicture(cells))
end

-- A yard with all that hangs from it: its first and last column, its upper row, the column of the mast and all of its tiles.
local function readYard(get, x, y)
    while get(x, y) == NET[1] or get(x, y) == NET[2] do y = y - 1 end
    local row = rowOf[get(x, y)]
    if not row then return end
    y = y - row
    local x1, x2, mast, cells = x, x, nil, {}
    while get(x1, y) ~= LEFT[1] and rowOf[get(x1 - 1, y)] == 0 do x1 = x1 - 1 end
    while get(x2, y) ~= RIGHT[1] and rowOf[get(x2 + 1, y)] == 0 do x2 = x2 + 1 end
    for column = x1, x2 do
        if get(column, y) == CROSS[1] then mast = column end
        for j = y, y + 2 do
            local tile = get(column, j)
            if rowOf[tile] == j - y then cells[#cells + 1] = { column, j, tile } end
        end
        if get(column, y + 1) == TIED[2] then
            local j = y + 2
            while get(column, j) == NET[1] or get(column, j) == NET[2] do
                cells[#cells + 1] = { column, j, get(column, j) }
                j = j + 1
            end
        end
    end
    return mast and { x1 = x1, x2 = x2, y = y, mast = mast, cells = cells }
end

-- A mast that is dragged at its left or right side: yards that reach this side follow it, others only get shorter. Returns the picture
-- and where it is then, false when that's not possible, and nothing when it's another side.
function result.resize(tools, map, picture, left, top, newLeft, newTop, newRight, newBottom)
    if newTop ~= top or newBottom ~= top + picture.height - 1 then return end
    local at, right, cells, isYard = {}, left + picture.width - 1, {}, {}
    for _, cell in ipairs(picture) do at[tools.key(left + cell[1], top + cell[2])] = cell[3] end
    local function get(x, y) return at[tools.key(x, y)] or wmEMPTY end
    for _, cell in ipairs(picture) do
        if cell[3] == CROSS[1] then
            local own = readYard(get, left + cell[1], top + cell[2])
            for _, one in ipairs(own.cells) do isYard[tools.key(one[1], one[2])] = true end
            local x1, x2 = max(own.x1, newLeft), min(own.x2, newRight)
            if own.x1 == left then x1 = newLeft end
            if own.x2 == right then x2 = newRight end
            local new = resizeYard(own, min(x1, own.mast - 1), max(x2, own.mast + 1))
            if not new then return false end
            for _, one in ipairs(new) do cells[#cells + 1] = one end
        end
    end
    for _, cell in ipairs(picture) do
        local x, y = left + cell[1], top + cell[2]
        if not isYard[tools.key(x, y)] then cells[#cells + 1] = { x, y, cell[3] } end
    end
    return toPicture(cells)
end

-- Puts a yard on a mast that is already here, false when there's no room.
local function putYard(tools, map, mast, y, cells)
    local function isBody(row) return map.get(mast, row) == BODY or map.get(mast, row) == KNOT end
    if not isBody(y) or not isBody(y + 1) or not isMast[map.get(mast, y + 2)] then return false end
    for _, cell in ipairs(cells) do
        if cell[1] ~= mast and not isFree(tools, map, cell[1], cell[2]) then return false end
    end
    for _, cell in ipairs(cells) do map.set(cell[1], cell[2], cell[3]) end
    tools.finishLines(map)
    return true
end

-- Takes a yard from its mast.
local function strip(map, own)
    for _, cell in ipairs(own.cells) do map.set(cell[1], cell[2], cell[1] == own.mast and bodyTile(cell[1], cell[2]) or wmEMPTY) end
end

function result.yard(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then
        for y = y1, y2 do
            for x = x1, x2 do
                local own = readYard(map.get, x, y)
                if own then strip(map, own) end
            end
        end
        return tools.finishLines(map)
    end
    local x, left, right = nil, PARTS[1], PARTS[2]
    for column = x1, x2 do if map.get(column, y1) == BODY or map.get(column, y1) == KNOT then x = x or column end end
    if not x then return end
    if isArea and x - x1 >= 1 and x2 - x >= 1 then left, right = min(x - x1, WIDEST), min(x2 - x, WIDEST) end
    local cells = yard(left, right)
    for _, cell in ipairs(cells) do cell[1], cell[2] = cell[1] + x, cell[2] + y1 end
    putYard(tools, map, x, y1, cells)
end

-- What is left of a yard when something is built in one of its places, or when it's erased there: a net ends higher, a sail goes, and
-- otherwise the yard ends next to that place. Returns its tiles, or nothing when all of it has to go.
local function cutYard(own, x, y)
    local columns, row = {}, y - own.y + 1
    for column = own.x1, own.x2 do columns[column] = {} end
    for _, cell in ipairs(own.cells) do columns[cell[1]][cell[2] - own.y + 1] = cell[3] end
    if row > 2 then
        local first, last = x, x
        if columns[x][1] == TIED[1] then
            if row > 3 then
                for i = #columns[x], row, -1 do columns[x][i] = nil end
                columns[x][row - 1] = NET[2]
            end
        else
            while columns[first - 1] and columns[first][1] ~= SAILS[1][1][1] do first = first - 1 end
            last = min(first + #SAILS[1] - 1, own.x2)
        end
        if columns[x][row] then
            for column = first, last do columns[column] = BEAM end
        end
        local family = result.varied
        local isRight = first > own.x1 and last < own.x2 and family.meets(family.across, columns[first - 1][1], columns[first][1])
            and family.meets(family.across, columns[last][1], columns[last + 1][1])
        if isRight then
            local cells = {}
            for column = own.x1, own.x2 do
                for i, tile in ipairs(columns[column]) do cells[#cells + 1] = { column, own.y + i - 1, tile } end
            end
            return cells
        end
    end
    return resizeYard(own, x < own.mast and x + 1 or own.x1, x > own.mast and x - 1 or own.x2)
end
-- Something is built across a mast, or erases a part of a yard. What is below that place goes, and the mast stands on what was built
-- there or ends above it. Returns true when the rest can stay.
function result.cut(tools, map, x, y)
    local own = readYard(map.get, x, y)
    if own and x ~= own.mast then
        local cells = cutYard(own, x, y)
        strip(map, own)
        for _, cell in ipairs(cells or {}) do map.set(cell[1], cell[2], cell[3]) end
        return true
    end
    if map.erasing or not isMast[map.get(x, y)] then return false end
    local top, last, isKept, gone = y, y, false, {}
    while isMast[map.get(x, top - 1)] do top = top - 1 end
    while isMast[map.get(x, last + 1)] do last = last + 1 end
    for row = top, last do
        if map.get(x, row) == CROSS[1] then
            if row + 2 < y then isKept = true else gone[#gone + 1] = readYard(map.get, x, row) end
        end
    end
    if not isKept then return false end
    for _, one in ipairs(gone) do strip(map, one) end
    for row = y, last do map.set(x, row, wmEMPTY) end
    return true
end
-- The lowest tile of a mast: it goes down to a belt and to a thin post, and has an end of its own over everything else.
function result.finish(tools, map, x, y)
    local tile, below = map.get(x, y), tools.letter(map, x, y + 1)
    if not isMast[tile] or isMast[map.get(x, y + 1)] or below == "?" then return end
    local isHeld = below == "P" or below == "C"
    if tile == CROSS[2] then
        if below == "." then map.set(x, y + 1, BOTTOM) end
    elseif isHeld ~= (tile ~= BOTTOM) then
        map.set(x, y, isHeld and bodyTile(x, y) or BOTTOM)
    end
end

-- For selecting: a yard goes up and down its mast and has any width.
function result.findYard(tools, map, x, y)
    local own = readYard(map.get, x, y)
    if not own then return end
    local isPart, last = {}, own.y
    for _, cell in ipairs(own.cells) do isPart[tools.key(cell[1], cell[2])], last = true, max(last, cell[2]) end
    local found = { x1 = own.x1, y1 = own.y, x2 = own.x2, y2 = last, sides = "lr", moves = "y" }
    function found.has(i, j) return isPart[tools.key(i, j)] == true end
    found.belongs = found.has
    function found.remove()
        strip(map, own)
        tools.finishLines(map)
    end
    function found.draw(left, top, right)
        local cells = resizeYard(own, min(left, own.mast - 1), max(right, own.mast + 1))
        if not cells then return false end
        for _, cell in ipairs(cells) do cell[2] = cell[2] + top - own.y end
        found.remove()
        if not putYard(tools, map, own.mast, top, cells) then return false end
        return own.mast, top, cells[1][1], top
    end
    return found
end

result.brush = {
    name = "Mast with sails", name_PL = "Maszt z żaglami", icon = 132, place = result.mast, adapt = result.adapt, resize = result.resize, cut = result.cut,
    hangs = true, stamp = {
        { -9, -9, -9, -9, -9, -9, 111, -9, -9, -9, -9, -9 },
        { 129, 141, 131, 132, 133, 119, 112, 131, 117, 118, 119, 121 },
        { 134, 142, 136, 137, 138, 124, 113, 136, 122, 123, 124, 126 },
        { -9, 58, -9, 139, 140, -9, 114, -9, 127, 128, -9, -9 },
        { -9, 64, -9, -9, -9, -9, 116, -9, -9, -9, -9, -9 },
    },
}
-- A mast with nets right next to it. `rows` are tiles below the yard: the one of both nets and the one of the mast.
local function withNets(rows)
    local picture = { { -9, -9, 111, -9, -9 }, { 129, 141, 112, 141, 121 }, { 134, 142, 113, 142, 126 } }
    for _, row in ipairs(rows) do picture[#picture + 1] = { -9, row[1], row[2], row[1], -9 } end
    return picture
end
-- How sails, nets and a yard without anything on it follow each other, and what a mast is like without yards. Two masts that touch each
-- other stay two.
result.varied = { brushes = { result.brush.name }, strict = true, examples = {
    { { 111 }, { 115 }, { 115 }, { 114 } }, { { 111 }, { 114 }, { 115 }, { 116 } },
    { { -9, 111, -9 }, { 129, 112, 121 }, { 134, 113, 126 }, { -9, 116, -9 } },
    { { -9, 111, -9 }, { -9, 115, -9 }, { 129, 112, 121 }, { 134, 113, 126 }, { -9, 114, -9 }, { -9, 116, -9 } },
    withNets({ { 58, 114 }, { 58, 115 }, { 58, 116 }, { 64, -9 } }), withNets({ { 64, 114 }, { -9, 116 } }),
    withNets({ { 64, 115 }, { -9, 116 } }), withNets({ { 58, 115 }, { 64, 116 } }),
    { { -9, 111, -9, -9, -9 }, { 129, 112, 120, 141, 121 }, { 134, 113, 125, 142, 126 }, { -9, 116, -9, 64, -9 } },
    {
        { -9, -9, -9, -9, -9, 111, -9 },
        { 129, 131, 132, 133, 119, 112, 121 },
        { 134, 136, 137, 138, 124, 113, 126 },
        { -9, -9, 139, 140, -9, 116, -9 },
    },
    {
        { -9, -9, -9, -9, -9, -9, -9, -9, -9, 111, -9, -9, -9, -9, -9, -9, -9, -9, -9 },
        { -9, -9, -9, -9, -9, -9, -9, -9, -9, 114, -9, -9, -9, -9, -9, -9, -9, -9, -9 },
        { 129, 120, 120, 131, 117, 118, 119, 120, 120, 112, 131, 132, 133, 119, 141, 120, 120, 120, 121 },
        { 134, 125, 125, 136, 122, 123, 124, 125, 125, 113, 136, 137, 138, 124, 142, 125, 125, 125, 126 },
        { -9, -9, -9, -9, 127, 128, -9, -9, -9, 114, -9, 139, 140, -9, 64, -9, -9, -9, -9 },
        { -9, -9, -9, -9, -9, -9, -9, -9, -9, 115, -9, -9, -9, -9, -9, -9, -9, -9, -9 },
        { -9, -9, -9, -9, -9, -9, -9, -9, -9, 114, -9, -9, -9, -9, -9, -9, -9, -9, -9 },
        { -9, -9, -9, -9, -9, -9, -9, -9, -9, 114, -9, -9, -9, -9, -9, -9, -9, -9, -9 },
        { -9, -9, -9, -9, -9, -9, -9, 129, 120, 112, 120, 120, 121, -9, -9, -9, -9, -9, -9 },
        { -9, -9, -9, -9, -9, -9, -9, 134, 125, 113, 125, 125, 126, -9, -9, -9, -9, -9, -9 },
        { -9, -9, -9, -9, -9, -9, -9, -9, -9, 115, -9, -9, -9, -9, -9, -9, -9, -9, -9 },
        { -9, -9, -9, -9, -9, -9, -9, -9, -9, 114, -9, -9, -9, -9, -9, -9, -9, -9, -9 },
        { -9, -9, -9, -9, -9, -9, -9, -9, -9, 116, -9, -9, -9, -9, -9, -9, -9, -9, -9 },
    }, {
        { -9, -9, -9, -9, -9, -9, -9, -9, 111, -9, -9, -9, -9, -9, -9 },
        { 129, 141, 120, 120, 131, 117, 118, 119, 112, 131, 117, 118, 119, 121 },
        { 134, 142, 135, 135, 136, 122, 123, 124, 113, 136, 122, 123, 124, 126 },
        { -9, 58, -9, -9, -9, 127, 128, -9, 114, -9, 127, 128, -9, -9 },
        { -9, 58, -9, -9, -9, -9, -9, -9, 114, -9, -9, -9, -9, -9 },
        { -9, 64, -9, -9, -9, -9, -9, -9, 115, -9, -9, -9, -9, -9 },
    },
} }

return result
