-- Uses all brushes of Lomax at random places. After each step the map has to be made only of pieces that follow each other and of
-- things that fit on them, with both ends everywhere. A stroke has to leave ground wherever the mouse has been. Then things and
-- ground are selected, moved, stretched and removed.
--
--     lua tests/brushes/lomax.lua res/copy [tile set] [seed] [steps]
local root = assert(arg[1], "path of res/copy expected")
local ONLY, SEED, STEPS = arg[2], tonumber(arg[3]) or 1, tonumber(arg[4]) or 30
local SETS = { "village-tiles-1", "ed-tiles-1", "bonus-tiles-1", "medieval-tiles-1", "haunted-tiles-1", "west-tiles-1" }

wmEMPTY, wmFILLED, wmOUTOFBOUND, wmDropDown, wmSlider = -2, -1, -3, 3, 5
wmobjID, wmobjPosX, wmobjPosY, wmobjPowerup, wmobjUser1 = 0, 1, 2, 7, 29
local WIDTH, HEIGHT = 90, 44
local floor, min, max = math.floor, math.min, math.max
local unpack = unpack or table.unpack
local map, before, preview, loaded, size, where, pieces, level
local objects, rides = {}, 0 -- those on the map, and how many have gone along with something

-- The same numbers in every version of Lua.
local state
local function random(from, to)
    state = (state * 16807) % 2147483647
    return from + floor(state / 7) % (to - from + 1)
end

function wmGetTile(_, x, y) return preview and preview[y * WIDTH + x] or map[y] and map[y][x] or wmOUTOFBOUND end
function wmGetTileBefore(_, x, y) return before[y] and before[y][x] or wmOUTOFBOUND end
local usesLeft, strokes = 0, 0
function wmGetUsesLeft() return usesLeft end
function wmGetStroke() return strokes end
function wmGetPaintOn() return where end
function wmPlaceTile(_, x, y, tile)
    assert(map[y] and map[y][x], "a tile outside the map")
    assert(type(tile) == "number" and tile >= wmEMPTY and tile ~= wmFILLED, "not a tile: " .. tostring(tile))
    if preview then preview[y * WIDTH + x] = tile else map[y][x] = tile end
end
function wmGetLangCode() return "EN" end
function wmAddSetting() return "size" end
function wmGetSettingValue() return size end
function wmGetObjectsInArea(x1, y1, x2, y2)
    local result, count = {}, 0 -- like in the editor: numbered from 0, nothing when there are none
    for _, object in ipairs(objects) do
        if object.x >= x1 and object.x <= x2 and object.y >= y1 and object.y <= y2 then
            result[count], count = object, count + 1
        end
    end
    return count > 0 and result or nil
end
function wmGetObjectLogic(object) return object.logic end
function wmGetObjectParam(object, id)
    return id == wmobjID and object.id or id == wmobjPosX and object.x or id == wmobjPosY and object.y
        or id == wmobjPowerup and object.link or id == wmobjUser1 and object.far or 0
end
function wmMoveObject(object, x, y) -- like in the editor: nothing goes off the map
    if x >= 0 and y >= 0 and x < 16 * WIDTH and y < 16 * HEIGHT then object.x, object.y = x, y else object.isHeld = true end
end

function include(name)
    if loaded[name] == nil then
        local path = root .. "/brush/lib/" .. name .. ".lua"
        local file = io.open(path)
        if file then file:close() else path = root .. "/games/lomax/brushes/" .. name .. ".lua" end
        local result = dofile(path)
        if name == "pieces" then
            loaded[name] = function(own)
                level, pieces = own, result(own)
                return pieces
            end
        else
            loaded[name] = result
        end
    end
    return loaded[name]
end

local function copy()
    local result = {}
    for y = 0, HEIGHT - 1 do
        result[y] = {}
        for x = 0, WIDTH - 1 do result[y][x] = map and map[y][x] or wmEMPTY end
    end
    return result
end
-- The button goes down.
local function begin() before, strokes = copy(), strokes + 1 end

-- Tiles with the same picture differ in how one walks on them.
local function picture(tile) return level.tiles.same and level.tiles.same[tile] or tile end

-- The floor that a tile has: { height on the left, on the right } in halves of a tile from its top.
local function shapeOf(tile)
    if not level.shapes then
        level.shapes = {}
        for heights, tiles in pairs(level.tiles.floors) do
            local left, right = heights:match("(%d) (%d)")
            for _, tile in ipairs(tiles) do level.shapes[tile] = left and { tonumber(left), tonumber(right) } end
        end
    end
    return level.shapes[tile]
end

-- Puts an object on the map, so many pixels over the floor of this tile, or over its lower edge.
local function put(logic, x, y, over, far, link)
    local shape, id = shapeOf(map[y][x]) or { 2, 2 }, #objects + 1
    x, y = 16 * x + 8, 16 * y + 4 * (shape[1] + shape[2]) - (over or 0)
    objects[id] = { id = id, logic = logic, x = x, y = y, far = far, link = link, was = { x, y } }
    return objects[id]
end
-- Is it so many tiles away from where it was put?
local function hasMoved(object, dx, dy) return object.x == object.was[1] + 16 * dx and object.y == object.was[2] + 16 * dy end
-- Is it on a floor? That can be a bit higher or lower where other tiles are in front of the ground.
local function isOnFloor(object)
    local x = floor(object.x / 16)
    for y = floor(object.y / 16) - 1, floor(object.y / 16) do
        local shape = map[y] and shapeOf(map[y][x])
        if shape and math.abs(16 * y + 4 * (shape[1] + shape[2]) - object.y) <= 4 then return true end
    end
    return false
end

-- A few tiles that touch nothing else, away from the edges of the map.
local function findLost()
    local seen = {}
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            if map[y][x] ~= wmEMPTY and not seen[y * WIDTH + x] then
                local list, isEdge = { { x, y } }, false
                seen[y * WIDTH + x] = true
                for _, cell in ipairs(list) do -- it gets longer meanwhile
                    isEdge = isEdge or cell[1] == 0 or cell[2] == 0 or cell[1] == WIDTH - 1 or cell[2] == HEIGHT - 1
                    for row = max(0, cell[2] - 1), min(HEIGHT - 1, cell[2] + 1) do
                        for column = max(0, cell[1] - 1), min(WIDTH - 1, cell[1] + 1) do
                            if map[row][column] ~= wmEMPTY and not seen[row * WIDTH + column] then
                                seen[row * WIDTH + column] = true
                                list[#list + 1] = { column, row }
                            end
                        end
                    end
                end
                if #list < 8 and not isEdge then return string.format("%d tiles alone at %d,%d", #list, x, y) end
            end
        end
    end
end

-- Floors of a column around a row, { { height on the left, on the right }, ... } in halves of a tile from the top of the map. `get` has the
-- tile in each row.
local function floorsOf(get, row)
    local list = {}
    for y = row - 1, row + 1 do
        local shape = shapeOf(get(y))
        if shape and (shape[1] + shape[2] == 4 or not shapeOf(get(y - 1))) then
            list[#list + 1] = { 2 * y + shape[1], 2 * y + shape[2] }
        end
    end
    return list
end

-- Where somebody who walks over ground would fall through it, though there's a floor when nothing stands on it: from column to column a
-- floor has to begin as high as the one before ends.
local function findGap(s)
    local function follow(list, next)
        local result = {}
        for _, one in ipairs(next) do
            local isNext = false
            for _, old in ipairs(list) do isNext = isNext or old[2] == one[1] end
            if isNext then result[#result + 1] = one end
        end
        return result
    end
    for _, chain in ipairs(s.chains) do
        local usual, now = {}, {}
        for _, part in ipairs(chain) do
            for i, name in ipairs(part[1].names) do
                local x, row, tiles = part[2] + i - 1, part[3] + (part[1].rows[i] or -HEIGHT), {}
                local isInside = x >= 0 and x < WIDTH and row > 1 and row < HEIGHT - 1
                for _, cell in ipairs(part[1].strips[i]) do tiles[part[3] + cell[2]] = cell[3] end
                local bare = isInside and floorsOf(function(y) return tiles[y] or wmEMPTY end, row) or {}
                local there = isInside and floorsOf(function(y) return map[y][x] end, row) or {}
                local nextUsual, nextNow = follow(usual, bare), follow(now, there)
                if #there == 0 and #bare > 0 or #nextNow == 0 and #nextUsual > 0 then
                    return string.format("the floor stops at %s, %d,%d", name, x, row)
                end
                usual, now = #nextUsual > 0 and nextUsual or bare, #nextNow > 0 and nextNow or there
            end
        end
    end
end

-- Is everything on the map something whole?
local function check()
    local lost = findLost()
    if lost then return lost end
    local s = pieces.open(0)
    s.look(0, 0, WIDTH - 1, HEIGHT - 1)
    local cells = pieces.behind(s)
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            local wanted, there = cells[(y + 16) * 65536 + x + 16] or wmEMPTY, s.map.get(x, y) -- without ropes, when they are whole
            local loose = wanted == wmEMPTY and s.looseAt(x, y)
            -- Some tall things also stand without ground, behind the lower edge of the map.
            if picture(there) ~= picture(wanted) and not (loose and loose.variant.tall) then
                return string.format("%d at %d,%d instead of %d", there, x, y, wanted)
            end
        end
    end
    for _, chain in ipairs(s.chains) do
        for i, part in ipairs(chain) do
            if i > 1 and not part[1].before[chain[i - 1][1].to] then return part[1].name .. " after " .. chain[i - 1][1].name end
        end
        local first, last = chain[1], chain[#chain]
        if chain.first == "rest" or chain.last == "rest" then
            return string.format("%s at %d,%d has no end", chain.first == "rest" and first[1].name or last[1].name,
                chain.first == "rest" and first[2] or last[2], chain.first == "rest" and first[3] or last[3])
        end
    end
    for _, thing in ipairs(s.things) do
        local hidden = {} -- nobody can tell what ground is there exactly when it goes on behind the edge of the map
        for _, part in ipairs(thing.chain) do
            local last = part[2] + part[1].width - 1
            for x = part[2], (part[2] < 0 or last >= WIDTH) and last or -1 do hidden[x] = true end
        end
        for i, name in ipairs(thing.variant.on) do
            local under = pieces.columnsOf(thing.chain)[thing.x + i - 1]
            if not under or under[3] ~= name and not hidden[thing.x + i - 1] then
                return string.format("%s at %d,%d stands on %s instead of %s", thing.variant.name, thing.x, thing.y, under and under[3], name)
            end
        end
    end
    return findGap(s)
end

-- Like the editor: a preview where the mouse goes down, then the brush at every tile on its way. `far` is how many tiles there are
-- between places where the mouse was noticed. With `isTogether` the brush knows how many are left until the next one.
local function stroke(brush, points, far, removing, isTogether)
    local x, y
    preview, strokes = {}, strokes + 1
    brush.placed(0, points[1][1], points[1][2], nil, nil, removing)
    preview, strokes = nil, strokes + 1
    local function go(toX, toY)
        local fromX, fromY = x or toX, y or toY
        local steps = max(math.abs(toX - fromX), math.abs(toY - fromY), x and 0 or 1)
        for i = 1, steps do
            usesLeft = isTogether and steps - i or 0
            brush.placed(0, floor(fromX + (toX - fromX) * i / steps + 0.5), floor(fromY + (toY - fromY) * i / steps + 0.5), nil, nil, removing)
        end
        x, y = toX, toY
    end
    for _, point in ipairs(points) do
        local fromX, fromY = x or point[1], y or point[2]
        local parts = math.ceil(max(math.abs(point[1] - fromX), math.abs(point[2] - fromY), 1) / far)
        for i = 1, parts do
            go(floor(fromX + (point[1] - fromX) * i / parts + 0.5), floor(fromY + (point[2] - fromY) * i / parts + 0.5))
        end
    end
end

local uses, changed, reshaped = 0, 0, 0
local function use(brush, points, removing, area)
    begin()
    local text = string.format("%s%s", removing and "right button, " or "", brush.name)
    local ok, message = pcall(function()
        if area then
            text = string.format("%s, area %d,%d - %d,%d", text, area[1], area[2], area[3], area[4])
            brush.placed(0, area[1], area[2], area[3], area[4], removing)
        else
            for _, point in ipairs(points) do text = text .. string.format(" %d,%d", point[1], point[2]) end
            stroke(brush, points, random(1, 12), removing, random(1, 4) > 1)
        end
    end)
    preview = nil
    uses = uses + 1
    local isChanged = false
    for y = 0, HEIGHT - 1 do for x = 0, WIDTH - 1 do isChanged = isChanged or map[y][x] ~= before[y][x] end end
    if isChanged then changed = changed + 1 end
    local problem = not ok and message or check()
    return problem and string.format("%s (size %d, where %d): %s", text, size, where, problem), isChanged
end

-- Selects something, then moves it, drags one of its sides or removes it.
local function reshape(eraser)
    begin()
    local picked, x, y = {}, nil, nil
    for _ = 1, 10 do
        for _ = 1, picked[1] and 0 or 100 do
            x, y = random(0, WIDTH - 1), random(0, HEIGHT - 1)
            if map[y][x] ~= wmEMPTY then
                picked = { eraser.pick(0, x, y) }
                break
            end
        end
    end
    if not picked[1] then return end
    local x1, y1, x2, y2, sides, moves, name = unpack(picked)
    local text = string.format("%s at %d,%d (%d,%d - %d,%d)", name, x, y, x1, y1, x2, y2)
    -- Some objects on the floor, when it's ground, and one beside each of them that has nothing to do with it.
    local s = pieces.open(0)
    objects = {}
    for row = max(0, y1), min(HEIGHT - 1, y2) do
        for column = max(0, x1), min(WIDTH - 1, x2) do
            local first, ground = nil, nil
            if shapeOf(map[row][column]) and random(1, 10) == 1 then first, ground = s.find(column, row) end
            if ground and not first.variant then
                local other = { eraser.pick(0, column, row) }
                local isIt = other[7] == name
                for i = 1, 4 do isIt = isIt and other[i] == picked[i] end
                if isIt then
                    put("Pots", column, row)
                    put("Scroller", column, row)
                end
            end
        end
    end
    local result, isWhole
    if random(1, 10) == 1 then
        text = text .. " removed"
        eraser.reshape(0, picked[9], picked[10])
    else
        local n = random(1, #sides + 2)
        local side, dx, dy = sides:sub(n, n), random(-9, 9), random(-6, 6)
        if side == "" then
            isWhole = true
            dx, dy = moves:find("x") and dx or 0, moves:find("y") and dy or 0
            x1, y1, x2, y2 = x1 + dx, y1 + dy, x2 + dx, y2 + dy
        elseif side == "l" then
            x1 = min(x1 + dx, x2)
        elseif side == "r" then
            x2 = max(x2 + dx, x1)
        elseif side == "t" then
            y1 = min(y1 + dy, y2)
        end
        text = string.format("%s to %d,%d - %d,%d", text, x1, y1, x2, y2)
        result = { eraser.reshape(0, picked[9], picked[10], x1, y1, x2, y2) }
    end
    uses = uses + 1
    local isChanged = false
    for y = 0, HEIGHT - 1 do for x = 0, WIDTH - 1 do isChanged = isChanged or map[y][x] ~= before[y][x] end end
    if isChanged then changed, reshaped = changed + 1, reshaped + 1 end
    local problem = check()
    if not problem and result and result[1] then
        for i, value in ipairs({ eraser.pick(0, result[9], result[10]) }) do
            if value ~= result[i] then problem = string.format("value %d is %s, not %s", i, tostring(result[i]), tostring(value)) end
        end
    elseif not problem and result and isChanged then
        problem = "the map has changed for nothing"
    end
    isWhole = isWhole and isChanged
    for _, object in ipairs(objects) do
        -- Ground can come to a place a bit beside the mouse, so they only have to be on a floor there.
        local isRider, isThere = isWhole and object.logic == "Pots", hasMoved(object, 0, 0)
        if not object.isHeld and (isThere == isRider or isRider and not isOnFloor(object)) then
            problem = problem or string.format("%s at %g,%g is now at %g,%g", object.logic, object.was[1], object.was[2], object.x,
                object.y)
        end
        rides = rides + (isThere and 0 or 1)
    end
    objects = {}
    return problem and text .. ": " .. problem
end

-- A straight stroke on an empty map leaves ground at its height all the way, however fast the mouse is. `below` is how many rows below
-- the floor the mouse is.
local function checkStraight(brush, below)
    for _, far in ipairs({ 1, 7, 50 }) do
        for _, from in ipairs({ 20, 70 }) do
            map = nil
            map = copy()
            begin()
            stroke(brush, { { from, 20 }, { 90 - from, 20 } }, far, false, far > 1)
            local s, rows = pieces.open(0), {}
            s.look(0, 0, WIDTH - 1, HEIGHT - 1)
            for _, chain in ipairs(s.chains) do
                for x, under in pairs(pieces.columnsOf(chain)) do rows[x] = under[1] end
                for _, part in ipairs(chain) do -- the bow of a ship goes up
                    for x = part[2], part[1].level and part[2] + part[1].width - 1 or -1 do rows[x] = part[3] end
                end
            end
            for x = 20, 70 do
                if not rows[x] or math.abs(rows[x] + below - 20) > 3 then
                    return string.format("%s: a stroke in row 20 has %s in column %d (from %d, %d at once)", brush.name, tostring(rows[x]), x, from, far)
                end
            end
        end
    end
end

-- Ground of the kind that a brush paints: { { [column] = row of the floor, x = the first column, first =, last = names of the pieces at
-- both ends, level = the rows without what goes up at the ends of a ship }, ... } from left to right.
local function groundOf(brush)
    local s, list = pieces.open(0), {}
    s.look(0, 0, WIDTH - 1, HEIGHT - 1)
    for _, chain in ipairs(s.chains) do
        local columns, one = pieces.columnsOf(chain), nil
        for x = max(0, chain.x1), min(WIDTH - 1, chain.x2) do
            local under = columns[x]
            if under and under[1] and under[2] == brush.ground then
                one = one or { x = x, first = chain[1][1].name, last = chain[#chain][1].name, level = {} }
                one[x], one.level[x], list[#list + (list[#list] == one and 0 or 1)] = under[1], under[7] or under[1], one
            elseif under and under[1] then
                one = nil -- an island ends here, clouds go on
            end
        end
    end
    table.sort(list, function(a, b) return a.x < b.x end)
    return list, s
end

local function clear()
    map = nil
    map = copy()
    begin()
end

local function draw(brush, ...)
    begin()
    stroke(brush, { ... }, 6, false, true)
end

-- Ground alone on the map, in one go.
local function lay(brush, x1, y, x2)
    clear()
    brush.placed(0, x1, y, x2, y)
end

local function isAsBefore()
    for y = 0, HEIGHT - 1 do for x = 0, WIDTH - 1 do if map[y][x] ~= before[y][x] then return false end end end
    return true
end
-- Does the map look like this one?
local function isSame(wanted)
    for y = 0, HEIGHT - 1 do for x = 0, WIDTH - 1 do if picture(map[y][x]) ~= picture(wanted[y][x]) then return false end end end
    return true
end

-- Puts a tall thing behind the lower edge of the map, with its first row in row y.
local function putFree(tall, x, y)
    local one = { x = x, y = y, cells = pieces.talls.free({ height = HEIGHT }, tall, y).cells }
    for _, cell in ipairs(one.cells) do if y + cell[2] < HEIGHT then map[y + cell[2]][x + cell[1]] = cell[3] end end
    return one
end

-- What is there already stays: a click on ground with its brush changes nothing, a stroke that begins on its side goes on with it at the
-- same height, and one that is painted beside it leaves the rest, with everything that stands there. Brushes for flat ground stay in
-- one row.
local function checkBeside(brushes, brush, own)
    local ROW, below = 22, own.below or 0
    lay(brush, 10, ROW, 35)
    brush.placed(0, 43, ROW, 75, ROW)
    for _, ground in ipairs(groundOf(own)) do
        for x = 0, WIDTH - 1 do
            for up = 0, ground[x] and (own.below and 0 or 2) or -1 do
                draw(brush, { x, ground[x] + below - up })
                if not isAsBefore() then
                    return string.format("%s: a click %d rows above its floor at %d,%d changes it", brush.name, up, x, ground[x])
                end
            end
        end
    end
    for deep = 0, own.below and 0 or 2 do
        lay(brush, 15, ROW, 45)
        local first = groundOf(own)[1]
        draw(brush, { 43, first[30] + below + deep }, { 75, first[30] + below + deep })
        local ground = groundOf(own)
        for x = 30, 60 do
            if #ground ~= 1 or not ground[1][x] or math.abs(ground[1][x] - first[30]) > 1 then
                return string.format("%s: a stroke from %d,%d to the right doesn't go on with the ground in column %d", brush.name, 43,
                    first[30] + below + deep, x)
            end
        end
    end
    -- The mouse can go down anywhere on it, also in the earth far below the floor.
    for _, x2 in ipairs(own.below and {} or { 32, 45 }) do
        lay(brush, 28, ROW, x2)
        local first, deepest = groundOf(own)[1], nil
        for x = 29, 31 do
            for y = first[x] + 1, HEIGHT - 1 do
                if map[y][x] ~= wmEMPTY then
                    draw(brush, { x, y })
                    if not isAsBefore() then
                        return string.format("%s: a click at %d,%d changes ground in row %d", brush.name, x, y, first[x])
                    end
                    deepest = y - first[x] <= 6 and y or deepest
                end
            end
        end
        draw(brush, { 31, deepest or first[31] }, { 60, deepest or first[31] })
        local ground = groundOf(own)
        for x = 31, own.flat and 45 or 60 do -- the end of flat ground can go up
            if #ground ~= 1 or not ground[1][x] or math.abs(ground[1][x] - first[31]) > 1 then
                return string.format("%s: a stroke from 31,%d doesn't go on with the ground in column %d", brush.name,
                    deepest or first[31], x)
            end
        end
    end
    for _, y in ipairs({ ROW - 9, ROW - 6, ROW + 6, ROW + 9 }) do
        lay(brush, 5, ROW, 85)
        local old = groundOf(own)[1]
        draw(brush, { 42, y }, { 48, y })
        local ground = groundOf(own)
        for x = 5, 85 do
            local isThere = x > 20 and x < 70
            for _, one in ipairs(ground) do isThere = isThere or one[x] and old[x] and math.abs(one[x] - old[x]) <= 1 end
            if not isThere then return string.format("%s: a stroke in row %d removes ground in row %d, column %d", brush.name, y, ROW, x) end
        end
    end
    for i, other in ipairs(brushes) do
        local names = level.brushes[i] and level.brushes[i].names or {}
        local function find()
            local _, s = groundOf(own)
            for _, thing in ipairs(names[1] and s.things or {}) do
                if thing.x + #thing.variant.on < 40 and (thing.variant.name == names[1] or thing.variant.name == names[2]) then return thing end
            end
        end
        lay(brush, 5, ROW, 85)
        if names[1] then draw(other, { 30, ROW - 1 }) end
        if find() then
            draw(brush, { 46, ROW - 4 }, { 56, ROW - 4 })
            if not find() then return string.format("%s: a stroke that ends at 46,%d removes a thing: %s", brush.name, ROW - 4, other.name) end
        end
    end
    if own.flat then
        clear()
        draw(brush, { 20, 15 }, { 60, 27 })
        local ground = groundOf(own)
        for x = 21, 59 do
            if #ground ~= 1 or ground[1].level[x] ~= ground[1].level[40] then return brush.name .. " isn't flat after a slanting stroke" end
        end
    end
end

-- An area that reaches into ground goes on with it at its height, one inside of it changes nothing, and one that goes up from there raises
-- it.
local function checkArea(brush, own)
    lay(brush, 15, 22, 45)
    local first = groundOf(own)[1]
    local y = first[30]
    local function fill(x1, y1, x2, y2)
        lay(brush, 15, 22, 45)
        begin()
        brush.placed(0, x1, y1, x2, y2)
        return groundOf(own)
    end
    fill(25, y + 1, 35, y + 4)
    if not isAsBefore() then return string.format("%s: an area inside ground changes it", brush.name) end
    for _, rows in ipairs({ { 0, 3 }, { 2, 4 }, { -1, -1 } }) do
        local ground = fill(38, y + rows[1], 70, y + rows[2])
        for x = 30, 60 do
            if #ground ~= 1 or not ground[1][x] or math.abs(ground[1][x] - y) > 1 then
                return string.format("%s: an area in rows %d to %d doesn't go on with the ground in row %d, column %d", brush.name,
                    y + rows[1], y + rows[2], y, x)
            end
        end
    end
    local up = min(4, level.near)
    local ground = not own.flat and fill(20, y - up, 40, y + 1)
    for x = 22, ground and 38 or 0 do
        if #ground ~= 1 or not ground[1][x] or math.abs(ground[1][x] - y + up) > 2 then
            return string.format("%s: an area from row %d up to row %d doesn't raise ground in column %d", brush.name, y, y - up, x)
        end
    end
end

-- Islands stay as they are when a stroke begins on the clouds between them or in the sky above, and there's a new one where it was.
local function checkClouds(brush, own)
    for y = 12, 26, 2 do
        lay(brush, 10, 20, 24)
        brush.placed(0, 62, 22, 80, 22)
        local old, isThere = groundOf(own), {}
        draw(brush, { 42, y }, { 48, y })
        for _, one in ipairs(groundOf(own)) do
            for x = 0, WIDTH - 1 do if one[x] then isThere[one[x] * WIDTH + x], isThere[-x] = true, true end end
        end
        for _, one in ipairs(old) do
            for x = 0, WIDTH - 1 do
                if one[x] and not isThere[one[x] * WIDTH + x] then
                    return string.format("%s: a stroke in row %d between islands changes one at %d,%d", brush.name, y, x, one[x])
                end
            end
        end
        if not isThere[-45] then return string.format("%s: a stroke in row %d between islands makes nothing", brush.name, y) end
    end
end

-- Two pieces of ground with something unknown that stands on both are one thing: from either of them they are selected, moved and removed
-- together, and they look the same in another place. Only their outer ends can be dragged.
local function checkGroup(brush, eraser, own)
    local ROW = 22
    lay(brush, 12, ROW, 28)
    strokes = strokes + 1
    brush.placed(0, 46, ROW, 62, ROW)
    local ground = groundOf(own)
    if #ground ~= 2 or ground[1][20] ~= ground[2][54] then return brush.name .. " doesn't make two islands" end
    local y, old = ground[1][20], nil
    for x = 20, 54 do map[y - 1][x] = 900000 + x end
    old = copy()
    local function pick(x) return { eraser.pick(0, x, y) } end
    local all, other = pick(16), pick(58)
    if all[1] ~= other[1] or all[3] ~= other[3] or not (all[1] and all[1] <= 12 and all[3] >= 62) then
        return brush.name .. ": two islands with something on both aren't selected together"
    end
    if all[6] ~= "xy" or all[5]:gsub("t", "") ~= "l" or other[5]:gsub("t", "") ~= "r" then
        return string.format("%s: two islands can be changed in the ways %s %s and %s", brush.name, all[6], all[5], other[5])
    end
    for _, x in ipairs({ 16, 58 }) do
        for _, step in ipairs({ { 3, 2 }, { -2, 0 }, { 0, -4 } }) do
            map = nil
            map = {}
            for row = 0, HEIGHT - 1 do
                map[row] = {}
                for column = 0, WIDTH - 1 do map[row][column] = old[row][column] end
            end
            eraser.reshape(0, x, y, all[1] + step[1], all[2] + step[2], all[3] + step[1], all[4] + step[2])
            for row = 0, HEIGHT - 1 do
                for column = 0, WIDTH - 1 do
                    local was = old[row - step[2]] and old[row - step[2]][column - step[1]] or wmEMPTY
                    if map[row][column] ~= was and old[row - step[2]] then -- but not what was below the map before
                        return string.format("%s: two islands moved by %d,%d have %d at %d,%d instead of %d", brush.name, step[1], step[2],
                            map[row][column], column, row, was)
                    end
                end
            end
        end
    end
    map = old
    old = copy()
    eraser.reshape(0, 16, y, all[1] - 6, all[2], all[3], all[4])
    ground = groundOf(own)
    if #ground ~= 2 or ground[1].x >= all[1] then return brush.name .. ": the left one of two islands can't get longer" end
    for row = 0, HEIGHT - 1 do
        for column = 20, WIDTH - 1 do
            if map[row][column] ~= old[row][column] then return brush.name .. ": dragging the end of an island changes the other one" end
        end
    end
    eraser.reshape(0, 58, y)
    for row = 0, HEIGHT - 1 do
        for column = 0, WIDTH - 1 do
            if map[row][column] ~= wmEMPTY then return brush.name .. ": a part of two islands stays when they are removed" end
        end
    end
end

-- A ship gets both of its ends from one click. What the eraser leaves of it keeps the end that is on its side, and masts stand on it.
local function checkShips(brushes, brush, own)
    local eraser = brushes[#brushes]
    local function has(name) return name and own.isEnd[name] end
    for _, to in ipairs({ 45, 80 }) do
        lay(brush, 90 - to, 25, to)
        local ground = groundOf(own)
        if #ground ~= 1 or not has(ground[1].first) or not has(ground[1].last) then
            return string.format("%s from %d to %d has no ends", brush.name, 90 - to, to)
        end
        begin()
        eraser.placed(0, 44, 0, 46, HEIGHT - 1)
        ground = groundOf(own)
        local isLeft, isRight = has(ground[1] and ground[1].first), has(ground[#ground] and ground[#ground].last)
        if not (isLeft or isRight) or to == 80 and not (#ground == 2 and isLeft and isRight and not has(ground[1].last) and not has(ground[2].first)) then
            return string.format("%s from %d to %d loses its ends under the eraser", brush.name, 90 - to, to)
        end
    end
    for i, other in ipairs(brushes) do
        local name = level.brushes[i] and level.brushes[i].names[1]
        local tall = name and pieces.tall[name]
        if name and name:find("mast") then
            lay(brush, 10, 34, 80)
            draw(other, { 45, 14 })
            local _, s = groundOf(own)
            local isThere = false
            for _, thing in ipairs(s.things) do isThere = isThere or thing.variant.tall == tall and thing.chain ~= nil end
            if not isThere then return other.name .. " doesn't stand on a ship" end
        end
    end
end

-- Tiles that no piece or thing of the level has go with what they belong to: beside a thing, for example a branch, with that thing, and
-- on ground or below it with the ground.
local function checkUnknown(brushes)
    local eraser, FIRST, SECOND = brushes[#brushes], 900001, 900002
    local function places()
        local result = {}
        for y = 0, HEIGHT - 1 do
            for x = 0, WIDTH - 1 do
                local tile = map[y][x]
                if tile == FIRST or tile == SECOND then
                    if result[tile] then return {} end
                    result[tile] = { x, y }
                end
            end
        end
        return result
    end
    local function isEmpty(x, y) return map[y] and (map[y][x] or wmOUTOFBOUND) == wmEMPTY end
    -- Moves what is in a place. The two tiles have to go as far as it does.
    local function drag(what, x, y, dx, dy)
        local was, old, picked = places(), copy(), { eraser.pick(0, x, y) }
        if not picked[1] then return what .. " can't be selected" end
        local new = { eraser.reshape(0, x, y, picked[1] + dx, picked[2] + dy, picked[3] + dx, picked[4] + dy) }
        local now = places()
        map = old
        -- Something tall can end elsewhere, its foot counts.
        dx, dy = (new[3] or picked[3]) - picked[3], (new[4] or picked[4]) - picked[4]
        for _, tile in ipairs({ FIRST, SECOND }) do
            local from, to = was[tile], now[tile]
            if not to or to[1] ~= from[1] + dx or to[2] ~= from[2] + dy then
                return string.format("%s moved by %d, %d without an unknown tile at %d,%d", what, dx, dy, from[1], from[2])
            end
        end
        return nil, new[1] ~= nil
    end
    for i, brush in ipairs(brushes) do
        local own, thing, start = level.brushes[i], nil, nil
        map = nil
        map = copy()
        begin()
        if own then stroke(brush, own.thing and { { 45, 22 } } or { { 30, 22 }, { 60, 22 } }, 1) end
        local s = pieces.open(0)
        s.look(0, 0, WIDTH - 1, HEIGHT - 1)
        for _, one in ipairs(own and s.things or {}) do
            for _, name in ipairs(own.names or {}) do if one.variant.name == name then thing = one end end
        end
        for _, cell in ipairs(thing and thing.variant.cells or {}) do
            local x, y = thing.x + cell[1], thing.y + cell[2]
            for side = -1, 1, 2 do
                local isFree = cell[2] < -4 and (not start or y > start[2])
                for row = y - 1, y + 1 do isFree = isFree and isEmpty(x + side, row) and isEmpty(x + 2 * side, row) and isEmpty(x + 3 * side, row) end
                if isFree then start = { x, y, side } end
            end
        end
        if start then
            local x, y, side = start[1], start[2], start[3]
            map[y][x + side], map[y][x + 2 * side] = FIRST, SECOND
            local a, b = { eraser.pick(0, x, y) }, { eraser.pick(0, x + 2 * side, y) }
            for n = 1, 10 do if a[n] ~= b[n] then return brush.name .. " can't be selected by its branch" end end
            local count = 0
            for _, far in ipairs({ { 4, 0 }, { -4, 0 }, { 8, 1 }, { -8, -1 } }) do
                local problem, isDone = drag(brush.name, x, y, far[1], far[2])
                if problem then return problem end
                count = count + (isDone and 1 or 0)
            end
            for _, far in ipairs({ { 0, 2 }, { 0, -2 }, { 5, 1 } }) do
                for column, under in pairs(pieces.columnsOf(thing.chain)) do
                    if under[1] and column == thing.x then
                        local problem = drag("ground with " .. brush.name, column, under[1] + 1, far[1], far[2])
                        if problem then return problem end
                    end
                end
            end
            eraser.reshape(0, x, y)
            if next(places()) then return brush.name .. " was removed without its branch" end
        end
    end
end

-- Tiles that nobody knows and that touch nothing else are one thing: it's selected, moved and removed as a whole, only to where nothing
-- is, and what is behind the edge of the map stays there.
local function checkLoose(eraser)
    local ONE, OTHER, ATEDGE = { { 30, 20 }, { 31, 20 }, { 32, 21 }, { 32, 22 } }, { { 40, 20 }, { 41, 20 } }, { { 0, 30 }, { 1, 30 } }
    -- Does something with the map that has all three and says whether the first ones are away from where they were as far as expected.
    -- Without a distance they have to be gone.
    local function try(text, what, moved, dx, dy)
        local old, wanted = map, {}
        map = nil
        map = copy()
        for i, list in ipairs({ ONE, OTHER, ATEDGE }) do
            for j, place in ipairs(list) do
                map[place[2]][place[1]] = 900000 + 10 * i + j
                local x, y = place[1] + (list == moved and dx or 0), place[2] + (list == moved and dy or 0)
                if (list ~= moved or dx) and x >= 0 and y < HEIGHT then wanted[y * WIDTH + x] = 900000 + 10 * i + j end
            end
        end
        begin()
        what()
        local problem
        for y = 0, HEIGHT - 1 do
            for x = 0, WIDTH - 1 do
                local tile = wanted[y * WIDTH + x] or wmEMPTY
                if map[y][x] ~= tile then problem = string.format("unknown tiles, %s: %d at %d,%d instead of %d", text, map[y][x], x, y, tile) end
            end
        end
        map = old
        return problem
    end
    local function drag(list, dx, dy, isRefused)
        return try(string.format("moved by %d,%d", dx, dy), function()
            for _, place in ipairs(list) do
                local x1, y1, x2, y2, sides, moves = eraser.pick(0, place[1], place[2])
                assert(x1 == list[1][1] and y1 == list[1][2] and x2 == list[#list][1] and y2 == list[#list][2], "they aren't selected whole")
                assert(sides == "" and moves == "xy", "they can't be moved")
            end
            local x, y = list[2][1], list[2][2]
            local new = { eraser.reshape(0, x, y, list[1][1] + dx, list[1][2] + dy, list[#list][1] + dx, list[#list][2] + dy) }
            assert(isRefused == (new[1] == nil), isRefused and "something was in the way" or "nothing was in the way")
        end, list, isRefused and 0 or dx, isRefused and 0 or dy)
    end
    return drag(ONE, 3, 5, false) or drag(ONE, 1, 0, false) or drag(ONE, 0, 22, false) -- partly below the map
        or drag(ONE, 9, 0, true) or drag(ONE, 7, 0, true) -- on the other ones, right beside them
        or drag(ATEDGE, 2, 0, true) or drag(ATEDGE, -1, 2, false)
        or try("removed", function() eraser.reshape(0, 31, 20) end, ONE)
        or try("clicked with the eraser", function() stroke(eraser, { { 32, 21 } }, 1) end, ONE)
        or try("one of them erased in an area", function() eraser.placed(0, 30, 20, 30, 20) end, ONE)
        or try("so many that only the ones in an area are erased", function()
            for y = 2, 17 do for x = 50, 64 do map[y][x] = 900099 end end
            eraser.placed(0, 53, 4, 56, 9)
            for y = 2, 17 do
                for x = 50, 64 do
                    local isIn = x >= 53 and x <= 56 and y >= 4 and y <= 9
                    assert(map[y][x] == (isIn and wmEMPTY or 900099), "a tile is there or not, and it should be the other way round")
                    map[y][x] = wmEMPTY
                end
            end
        end, ONE, 0, 0)
end

-- Where something stands on ground, the ground has a tile.
local function checkFloors()
    for _, piece in ipairs(level.tiles.pieces) do
        local isThere = {}
        for _, cell in ipairs(piece.cells) do isThere[cell[1] .. "," .. cell[2]] = cell[3] ~= wmFILLED end
        for i = 1, piece.kind ~= level.spans and piece.width or 0 do
            if piece.rows[i] and not isThere[i - 1 .. "," .. piece.rows[i]] then
                return string.format("%s has no tile on its floor in column %d", piece.name, i)
            end
        end
    end
end

-- Ground with tiles that are missing or that nobody knows looks the same in its new place. What isn't known in front of ground, under it
-- and farther down, can be selected, moved and erased, and the ground is whole without it.
local function checkLooks(brushes, brush, own)
    local eraser, STRANGE, LEFT, RIGHT, ROW = brushes[#brushes], 900001, 30, 58, 16
    local y = ROW + (own.below or 0)
    lay(brush, LEFT, y, RIGHT)
    local whole, places = copy(), {}
    for row = ROW, HEIGHT - 1 do
        for x = LEFT + 4, RIGHT - 4 do
            local isInside = true
            for side = -1, 1 do
                for up = -1, 1 do isInside = isInside and (whole[row + up] and whole[row + up][x + side] or wmEMPTY) ~= wmEMPTY end
            end
            if isInside and row < ROW + 6 then places[#places + 1] = { x, row } end
        end
    end
    if #places == 0 then return end
    for _, far in ipairs({ { 3, -2 }, { -4, 0 }, { 0, 3 }, { 7, 2 }, { -2, -5 } }) do
        map = whole
        map = copy()
        local one, other = places[random(1, #places)], places[random(1, #places)]
        map[one[2]][one[1]], map[other[2]][other[1]] = wmEMPTY, STRANGE
        begin()
        local text = string.format("%s, without %d,%d and with something at %d,%d", brush.name, one[1], one[2], other[1], other[2])
        local x1, y1, x2, y2, _, moves, _, _, x, row = eraser.pick(0, LEFT + 2, ROW + 1)
        if not x1 then x1, y1, x2, y2, _, moves, _, _, x, row = eraser.pick(0, places[1][1], places[1][2]) end
        if not x1 or moves ~= "xy" then return text .. ", can't be moved" end
        if not eraser.reshape(0, x, row, x1 + far[1], y1 + far[2], x2 + far[1], y2 + far[2]) then
            return string.format("%s, doesn't move by %d,%d", text, far[1], far[2])
        end
        for toY = 0, HEIGHT - 1 do
            for toX = 0, WIDTH - 1 do
                local from, now = before[toY - far[2]] and before[toY - far[2]][toX - far[1]], map[toY][toX]
                if from and picture(from) ~= picture(now) then
                    return string.format("%s, moved by %d,%d: %d at %d,%d instead of %d", text, far[1], far[2], now, toX, toY, from)
                end
            end
        end
    end
    -- The lowest row of the ground in the middle, where it ends in the air.
    local low
    for row = ROW, HEIGHT - 16 do if whole[row][45] ~= wmEMPTY then low = row end end
    if not low or whole[HEIGHT - 1][45] ~= wmEMPTY then return end
    for i, text in ipairs({ "clicked with the eraser", "removed", "moved away", "erased in an area" }) do
        map = whole
        map = copy()
        for row = low, low + 6 do for x = 43, 46 do map[row][x] = STRANGE end end
        begin()
        if i == 1 then
            stroke(eraser, { { 44, low + 5 } }, 1)
        elseif i == 2 then
            eraser.reshape(0, 44, low + 5)
        elseif i == 3 then
            local x1, y1, x2, y2 = eraser.pick(0, 44, low + 5)
            -- The end of a root beside it can look as if it belongs to it.
            if not x1 or x1 < 42 or x1 > 43 or y1 > low + 1 or x2 < 46 or x2 > 47 or y2 ~= low + 6 then
                return brush.name .. ": something in front of it isn't selected whole"
            end
            if eraser.reshape(0, 44, low + 5, x1, y1 + 8, x2, y2 + 8) then
                for row = low + 8, low + 14 do
                    for x = 43, 46 do
                        if map[row][x] ~= STRANGE then return brush.name .. ": something in front of it was lost on its way" end
                        map[row][x] = wmEMPTY
                    end
                end
            else -- it can't be anywhere without ground
                if not isAsBefore() then return brush.name .. ": something in front of it changed although it wasn't moved" end
                map = whole
            end
        else
            eraser.placed(0, 44, low + 4, 45, low + 5)
        end
        for toY = 0, HEIGHT - 1 do
            for toX = 0, WIDTH - 1 do
                local now, usual = map[toY][toX], whole[toY][toX]
                if picture(now) ~= picture(usual) then
                    return string.format("%s, something in front of it %s: %d at %d,%d instead of %d", brush.name, text, now, toX, toY, usual)
                end
            end
        end
    end
end

-- Things that also stand behind the lower edge of the map: a click there makes one, clicks on it or below its end change nothing, and one
-- above it makes it taller. It's moved and removed whole, with a branch on its side. Of two that overlap each is whole without the other.
-- Those that can hang only do so when the mouse is right under other ground.
local function checkFree(brushes, brush, names)
    local eraser, tall, BRANCH = brushes[#brushes], pieces.tall[names[1]], 900001
    if not tall or not tall.free then return end
    -- Is there nothing else on the map than these? `branch` is the place of one more tile.
    local function isOnly(list, branch)
        local now = map
        map = nil
        map = copy()
        for _, one in ipairs(list) do
            for _, cell in ipairs(one.cells) do
                if one.y + cell[2] < HEIGHT then map[one.y + cell[2]][one.x + cell[1]] = cell[3] end
            end
        end
        if branch then map[branch[2]][branch[1]] = BRANCH end
        local problem
        for y = 0, HEIGHT - 1 do
            for x = 0, WIDTH - 1 do
                local is, was = now[y][x], map[y][x]
                if picture(is) ~= picture(was) then problem = string.format("%d at %d,%d instead of %d", is, x, y, was) end
            end
        end
        map = now
        return problem
    end
    local function drag(x, y, dx, dy)
        local box = { eraser.pick(0, x, y) }
        return { eraser.reshape(0, x, y, box[1] + dx, box[2] + dy, box[3] + dx, box[4] + dy) }
    end
    clear()
    draw(brush, { 45, HEIGHT - 9 })
    local s = pieces.open(0)
    local loose, count = nil, 0
    for y = HEIGHT - 1, 0, -1 do for x = 0, WIDTH - 1 do loose = loose or map[y][x] ~= wmEMPTY and s.looseAt(x, y) end end
    if not loose or loose.variant.tall ~= tall then return "isn't there" end
    local made = { x = loose.x, y = loose.y, cells = loose.variant.cells }
    local isNear = false
    for _, cell in ipairs(made.cells) do isNear = isNear or math.abs(made.x + cell[1] - 45) <= 3 end
    if not isNear or made.y > HEIGHT - 3 then return string.format("is at %d,%d", made.x, made.y) end
    local problem = isOnly({ made })
    if problem then return problem end
    local tipX = made.x + tall.tip
    for _, y in ipairs({ made.y, made.y + 1, HEIGHT - 1 }) do
        draw(brush, { tipX, y })
        if not isAsBefore() then return "changes when it's clicked" end
    end
    if #tall.again > 0 then
        draw(brush, { tipX, made.y - 2 * #tall.again })
        local higher = pieces.open(0).looseAt(tipX + 2 * tall.lean, made.y - 2 * #tall.again)
        if not higher or higher.y ~= made.y - 2 * #tall.again or higher.x ~= made.x + 2 * tall.lean then return "doesn't get taller" end
        made = { x = higher.x, y = higher.y, cells = higher.variant.cells }
        problem = isOnly({ made })
        if problem then return "gets taller: " .. problem end
    end
    -- A branch on its side, in the highest place where nothing else is around.
    local at, branch
    for _, cell in ipairs(made.cells) do
        local x, y = made.x + cell[1], made.y + cell[2]
        for side = -1, 1, 2 do
            local isFree = y > made.y and y < HEIGHT and (not branch or y < branch[2])
            for row = y - 1, y + 1 do isFree = isFree and (map[row] and map[row][x + side] or wmEMPTY) == wmEMPTY end
            if isFree then at, branch = { x, y }, { x + side, y } end
        end
    end
    map[branch[2]][branch[1]] = BRANCH
    for _, far in ipairs({ { 7, 0 }, { -9, -2 }, { 0, 3 }, { 2, 0 } }) do
        local old = pieces.open(0).looseAt(at[1], at[2])
        if not old or old.variant.tall ~= tall then return "isn't known with a branch" end
        if drag(at[1], at[2], far[1], far[2])[1] then
            made.x, made.y = made.x + far[1], #tall.again > 0 and made.y + far[2] or max(made.y + far[2], HEIGHT - #tall.top)
            local dx, dy = far[1], made.y - old.y
            at, branch, count = { at[1] + dx, at[2] + dy }, { branch[1] + dx, branch[2] + dy }, count + 1
            made.cells = pieces.talls.free({ height = HEIGHT }, tall, made.y).cells
            problem = isOnly({ made }, branch)
            if problem then return string.format("moved by %d,%d: %s", far[1], far[2], problem) end
        end
    end
    if count < 3 then return "can't be moved" end
    eraser.reshape(0, branch[1], branch[2])
    problem = isOnly({})
    if problem then return "removed: " .. problem end
    local hangs = #tall.joins == 0
    for i, other in ipairs(#tall.joins > 0 and brushes or {}) do
        for _, y in ipairs(level.brushes[i] and level.brushes[i].ground and { 18, 21 } or {}) do
            lay(other, 20, 9, 70)
            draw(brush, { 45, y })
            s = pieces.open(0)
            s.look(0, 0, WIDTH - 1, HEIGHT - 1)
            for _, thing in ipairs(s.things) do
                if thing.variant.tall == tall and y > 18 then return "hangs from ground that is far above the mouse" end
                hangs = hangs or thing.variant.tall == tall and thing.variant.join ~= nil
            end
        end
    end
    if not hangs then return "doesn't hang from ground right above the mouse" end
    -- Two of them, and the second one is in front of the first one.
    for _, name in ipairs(#tall.again == 0 and names or {}) do
        local other = pieces.tall[name]
        for _, side in ipairs({ -1, 1 }) do
            clear()
            local first = putFree(tall, 45, HEIGHT - #tall.top)
            local second = putFree(other, side < 0 and 45 - other.width + 1 or 45 + tall.width - 1, HEIGHT - #other.top)
            for _, one in ipairs({ first, second }) do
                local rest = one == first and second or first
                local before, x, y = copy(), nil, nil
                for _, cell in ipairs(one.cells) do
                    local cellX, cellY = one.x + cell[1], one.y + cell[2]
                    if cellY < HEIGHT and picture(map[cellY][cellX]) == picture(cell[3]) then x, y = cellX, cellY end
                end
                eraser.placed(0, x, y)
                problem = isOnly({ rest })
                if problem then return string.format("beside %s, one of two erased: %s", name, problem) end
                map = before
            end
        end
    end
end

-- Pillars, things without a top: a click under ground makes one that goes from that ground down to the lower edge of the map, or to the
-- ground below when the distance fits. Clicks on it change nothing. It can be moved below its ground, it gets longer when that is raised,
-- and after the eraser the ground is as it was before.
local function checkPillars(brushes, brush, names)
    local ground, eraser, kinds = brushes[1], brushes[#brushes], {}
    for _, name in ipairs(names) do
        local tall = pieces.tall[name]
        if not tall or #tall.top > 0 then return end
        kinds[tall] = true
    end
    -- The only pillar on the map and a place where the mouse is on it.
    local function find()
        local s, found = pieces.open(0), nil
        s.look(0, 0, WIDTH - 1, HEIGHT - 1)
        for _, thing in ipairs(s.things) do
            if kinds[thing.variant.tall] then
                if found then return end
                found = thing
            end
        end
        local list = {}
        for _, cell in ipairs(found and found.variant.cells or {}) do
            if s.find(found.x + cell[1], found.y + cell[2]) == found then list[#list + 1] = cell end
        end
        local middle = list[math.ceil(#list / 2)]
        if middle then return found, found.x + middle[1], found.y + middle[2] end
    end
    for y = 9, 29, 5 do
        lay(ground, 20, y - 4, 70)
        local higher = copy()
        lay(ground, 20, y, 70)
        local bare, where = copy(), " under ground at row " .. y
        draw(brush, { 45, y + 7 })
        local thing, x, row = find()
        if not thing or thing.variant.stands or math.abs(x - 45) > 6 then return "isn't there" .. where end
        local made = copy()
        for _, other in ipairs({ row, HEIGHT - 1 }) do
            draw(brush, { x, other })
            if not isAsBefore() then return "changes when it's clicked" .. where end
        end
        local box = { eraser.pick(0, x, row) }
        for _, far in ipairs({ 4, -8 }) do
            begin()
            eraser.reshape(0, x, row, box[1] + far, box[2], box[3] + far, box[4])
            local moved = find()
            if not moved or moved.x ~= thing.x + far then return string.format("can't be moved by %d%s", far, where) end
            map = made
            made = copy()
        end
        local problem
        for i, wanted in ipairs({ bare, higher }) do
            if i == 2 then
                begin()
                ground.placed(0, 20, y - 4, 70, y + 1)
                thing, x, row = find()
                problem = not thing and "is gone when the ground is raised" or check()
            end
            begin()
            if not problem then eraser.placed(0, x, row) end
            if not problem and not isSame(wanted) then problem = "leaves something when it's erased" end
            if problem then return problem .. where end
            map = made
        end
    end
    -- Under a slope, where those that fit are different.
    for x = 32, 58, 3 do
        clear()
        draw(ground, { 20, 32 }, { 40, 32 }, { 44, 30 }, { 70, 30 })
        draw(brush, { x, HEIGHT - 2 })
        if not find() then return "isn't there under a slope, at " .. x end
        begin()
        ground.placed(0, 20, 24, 70, 33)
        local problem = not find() and "is gone when a slope is raised" or check()
        if problem then return problem .. ", at " .. x end
    end
    -- On other ground, whose tiles repeat, so it doesn't fit everywhere.
    local count = 0
    for x = 30, 33 do
        lay(ground, x, 23, x + 30)
        begin()
        ground.placed(0, 20, 12, 70, 12)
        local bare = copy()
        draw(brush, { 45, 18 })
        local thing, column, row = find()
        local problem = check()
        if problem then return "between two grounds: " .. problem end
        if thing then
            if not thing.variant.stands then return "goes through the ground below it" end
            count = count + 1
            begin()
            eraser.placed(0, column, row)
            if not isSame(bare) then return "leaves something between two grounds when it's erased" end
        elseif not isSame(bare) then
            return "changes something where it doesn't fit"
        end
    end
    if count == 0 then return "doesn't stand on other ground" end
end

-- Rocks above something that stands behind the lower edge of the map hang there or stand beside it, and their sides do the same as what
-- is next to them.
local function checkAbove(brushes, brush, own)
    local hasTips = false
    for _, piece in ipairs(level.tiles.pieces) do
        for _, down in ipairs(piece.kind == own.ground and piece.downs or {}) do hasTips = hasTips or down.tip ~= nil end
    end
    for i, other in ipairs(hasTips and brushes or {}) do
        local tall = level.brushes[i] and pieces.tall[level.brushes[i].names[1]]
        for x = 40, tall and tall.free and 50 or 0 do
            clear()
            draw(other, { x, HEIGHT - 9 })
            draw(brush, { 30, HEIGHT - 12 - x % 4 }, { 60, HEIGHT - 12 - x % 4 })
            local s = pieces.open(0)
            s.look(0, 0, WIDTH - 1, HEIGHT - 1)
            pieces.behind(s)
            local list = {}
            for _, chain in ipairs(s.chains) do
                for _, part in ipairs(chain) do
                    for _, down in ipairs(part[1].downs) do
                        local column, row, isSeen = part[2] + down.x, part[3] + down.y, false
                        for n = 1, down.tip and min(#down.tiles, HEIGHT - row) or 0 do
                            isSeen = isSeen or down.tiles[n] ~= (down.tip[n] or -1)
                        end
                        list[#list + 1] = isSeen and {
                            x = column, holds = down.holds, name = part[1].name, hangs = s.tips[(row + 16) * 65536 + column + 16] == down,
                        } or nil
                    end
                end
            end
            for _, side in ipairs(list) do
                local isAlike = side.holds
                for _, next in ipairs(list) do
                    isAlike = isAlike or next.holds and math.abs(next.x - side.x) <= 2 and next.hangs == side.hangs
                end
                if not isAlike then
                    return string.format("%s above %s at %d: the side of %s at %d %s alone", brush.name, other.name, x, side.name, side.x,
                        side.hangs and "hangs" or "stands")
                end
            end
        end
    end
end

-- Objects that go along with ground: those that stand on it, reach down to it, hover low enough over it or hang from it, and those that
-- belong to one of them. Others stay, and all of them do when only an end of the ground is dragged or when it's removed.
local function checkRiders(brushes, brush, own)
    local eraser, count = brushes[#brushes], 0
    for i, far in ipairs({ { 4, -2 }, { -8, 3 }, { 0, -4 }, { 0, 1 }, {}, {} }) do
        lay(brush, 20, 24, 60)
        local y = groundOf(own)[1][40]
        local low, goes, stays = y, {}, {}
        for row = y, HEIGHT - 1 do if map[row][40] ~= wmEMPTY then low = row end end
        objects = {}
        goes[1] = put("Pots", 40, y)
        goes[2] = put("Flower", 40, y, 100, 100)
        goes[3] = put("Magic", 40, y, 200)
        goes[4] = put("Generator", 30, 5, 0, 0, goes[1].id)
        if low < HEIGHT - 10 and not level.spans then -- there are clouds under islands
            goes[5] = put("Swing", 40, low, -52, 50)
            goes[6] = put("Moneybag", 40, low, -10)
        end
        stays[1] = put("Scroller", 40, y)
        stays[2] = put("Magic", 40, y, 250)
        stays[3] = put("Pots", 40, y, 60)
        stays[4] = put("Generator", 30, 5, 0, 0, stays[3].id)
        local box = { eraser.pick(0, 40, y) }
        local new, text = {}, string.format("%s moved by %d,%d", brush.name, far[1] or 0, far[2] or 0)
        if far[1] then
            new = { eraser.reshape(0, 40, y, box[1] + far[1], box[2] + far[2], box[3] + far[1], box[4] + far[2]) }
            count = count + (new[1] and 1 or 0)
        elseif i == 5 then
            text = brush.name .. " made longer"
            eraser.reshape(0, 40, y, box[1], box[2], box[3] + 8, box[4])
        else
            text = brush.name .. " removed"
            eraser.reshape(0, 40, y)
        end
        for j, list in ipairs({ goes, stays }) do
            local dx, dy = j == 1 and new[1] and new[1] - box[1] or 0, j == 1 and new[1] and new[2] - box[2] or 0
            for n, one in pairs(list) do
                if not hasMoved(one, dx, dy) then
                    objects = {}
                    return string.format("%s: %s %d goes %g,%g tiles instead of %d,%d", text, one.logic, n, (one.x - one.was[1]) / 16,
                        (one.y - one.was[2]) / 16, dx, dy)
                end
                rides = rides + ((dx ~= 0 or dy ~= 0) and 1 or 0)
            end
        end
    end
    objects = {}
    if count == 0 then return brush.name .. " can't be moved" end
    -- Where ground goes down to the edge of the map, other ground can look the same, and from some places it's read as that.
    lay(brush, 20, HEIGHT - 3, 60)
    local old, rows = copy(), groundOf(own)[1] or {}
    for x = rows.x or 0, rows.x and 60 or -1 do
        map = old
        map = copy()
        local one, from = rows[x] and put("Pots", x, rows[x]), rows.x + 1
        local box = { eraser.pick(0, from, rows[from]) }
        local new = one and { eraser.reshape(0, from, rows[from], box[1] + 4, box[2] - 4, box[3] + 4, box[4] - 4) } or {}
        local isRight = not one or hasMoved(one, new[1] and 4 or 0, new[1] and -4 or 0)
        objects = {}
        if not isRight then return string.format("%s at the lower edge: pots at %d don't go along", brush.name, x) end
    end
end

-- When something tall gets higher or lower, objects at its upper end go along and those further down stay. All go along when it's moved.
local function checkTallRiders(brushes, brush, name)
    local eraser, tall = brushes[#brushes], pieces.tall[name]
    if not tall or #tall.top == 0 or #tall.again == 0 or #tall.feet == 0 then return end
    for i, ground in ipairs(brushes) do
        local own, thing = level.brushes[i], nil
        if own and own.ground then
            lay(ground, 10, 38, 80)
            draw(brush, { 45, 8 })
            local _, s = groundOf(own)
            for _, one in ipairs(s.things) do if one.variant.tall and one.variant.stands and not one.variant.join then thing = one end end
        end
        if thing then
            local below, upper, lower = thing.y + pieces.talls.below(thing.variant), nil, nil
            for _, cell in ipairs(thing.variant.cells) do
                local x, y = thing.x + cell[1], thing.y + cell[2]
                if y >= 0 and y < below then upper = { x, y } end
                if y >= below and not lower and y < thing.y - 4 then lower = { x, y } end
            end
            if not upper or not lower then return string.format("is too low, %d rows", -thing.variant.first) end
            local old, count, box = copy(), { 0, 0 }, { eraser.pick(0, lower[1], lower[2]) }
            for _, step in ipairs({ { 0, 2 }, { 0, 4 }, { 0, 8 }, { 0, -4 }, { 4, 0 }, { -8, 0 }, { 12, 0 } }) do
                map = old
                map = copy()
                objects = {}
                local first, second = put("Pots", upper[1], upper[2], 8), put("Pots", lower[1], lower[2], 8)
                local dx, dy = step[1], step[2]
                strokes = strokes + 1
                local new = { eraser.reshape(0, lower[1], lower[2], box[1] + dx, box[2] + dy, box[3] + dx, box[4]) }
                local isRight = hasMoved(first, 0, 0) and hasMoved(second, 0, 0)
                if new[1] and dx ~= 0 then
                    count[2] = count[2] + 1
                    isRight = second.x - second.was[1] == first.x - first.was[1] and second.y - second.was[2] == first.y - first.was[2]
                        and first.x - first.was[1] == 16 * (new[1] - box[1])
                elseif new[1] and box[2] > 0 and new[2] > 0 then
                    count[1] = count[1] + (new[2] ~= box[2] and 1 or 0)
                    isRight = first.y - first.was[2] == 16 * (new[2] - box[2]) and hasMoved(second, 0, 0)
                end
                objects = {}
                if not isRight then
                    return string.format("changed by %d,%d: objects go %d,%d and %d,%d pixels", dx, dy, first.x - first.was[1],
                        first.y - first.was[2], second.x - second.was[1], second.y - second.was[2])
                end
            end
            return (count[1] == 0 or count[2] == 0) and string.format("%d ways to stretch and %d to move it", count[1], count[2]) or nil
        end
    end
end

-- Where the sides of two of them meet, for example after one was dragged there, they stay as they are when one gets higher or lower.
local function checkSides(brushes, brush, name)
    local eraser, tall, count = brushes[#brushes], pieces.tall[name], 0
    if not tall or #tall.top == 0 or #tall.again == 0 then return end
    local function put(one, isSide)
        local meets = false
        for _, cell in ipairs(one.variant.cells) do
            local x, y = one.x + cell[1], one.y + cell[2]
            if not cell.isSoft or map[y][x] == wmEMPTY then map[y][x] = cell[3] else meets = meets or isSide[y * WIDTH + x] end
            isSide[y * WIDTH + x] = cell.isSoft
        end
        return meets
    end
    for i, ground in ipairs(brushes) do
        local own, places = level.brushes[i], {}
        if own and own.ground then
            lay(ground, 10, 38, 80)
            local _, s = groundOf(own)
            local _, chain = s.find(45, 38)
            local columns = chain and pieces.columnsOf(chain) or {}
            for x = 40, 48 do
                for _, foot in ipairs(tall.feet) do
                    local fits = true
                    for j, under in ipairs(foot.on) do
                        local column = columns[x + j - 1]
                        fits = fits and column and column[1] and column[3] == under
                    end
                    places[#places + 1] = fits and { variant = pieces.talls.raise(tall, foot, 3), x = x, y = columns[x][1] } or nil
                end
            end
        end
        local bare = copy()
        for _, one in ipairs(places) do
            for _, other in ipairs(places) do
                map = bare
                map = copy()
                local isSide = {}
                put(one, isSide)
                local meets = other.x - one.x >= #one.variant.on and put(other, isSide)
                local old = copy()
                for _, now in ipairs(meets and { one, other } or {}) do
                    for _, step in ipairs({ -1, 1 }) do
                        map = old
                        map = copy()
                        strokes = strokes + 1
                        local x, y = now.x + now.variant.tip, now.y + now.variant.first
                        local x1, y1, x2, y2 = eraser.pick(0, x, y)
                        if x1 then eraser.reshape(0, x, y, x1, y1 + step * #tall.again, x2, y2) end
                        local problem = check()
                        if problem then return string.format("at %d and %d, one changed by %d: %s", one.x, other.x, step, problem) end
                        count = count + 1
                    end
                end
            end
        end
    end
end

-- A rope goes from where the button went down to the mouse, whatever the mouse did in between, and has a pole at each end. The right
-- button takes only the rope, and a click between the two poles ties it again. It goes along when a pole is moved, with what hangs from
-- it, and when one is removed, it goes too, while the other pole stays.
local function checkRopes(brushes, brush)
    local eraser, ROW = brushes[#brushes], 18
    local function find()
        local opened = pieces.ropes.open(0)
        for y = 0, HEIGHT - 1 do for x = 0, WIDTH - 1 do opened.get(x, y) end end
        return opened.ropes
    end
    -- One object near each pole of a rope. They have to be as far from it as they were, right on the rope.
    local function hang(rope)
        objects = {}
        for i = 1, 2 do
            local pole, x = i == 1 and rope.left or rope.right, i == 1 and rope.left[2] + 3 or rope.right[2] - 3
            for _, cell in ipairs(rope) do if cell[1] == x and not objects[i] then put("Skylift", x, cell[2], 8).aside = x - pole[2] end end
        end
        return #objects == 2
    end
    local function isHanging(rope)
        for i, object in ipairs(objects) do
            local x, isOn = floor(object.x / 16), false
            for _, cell in ipairs(rope) do isOn = isOn or cell[1] == x and math.abs(cell[2] - floor(object.y / 16)) <= 1 end
            if not isOn or x - (i == 1 and rope.left or rope.right)[2] ~= object.aside then return false end
            rides = rides + (hasMoved(object, 0, 0) and 0 or 1)
        end
        return true
    end
    for _, isOnGround in ipairs({ true, false }) do
        for _, far in ipairs({ { 20, 0 }, { -24, 12 }, { 24, 12 }, { -9, 0 }, { 40, -5 } }) do
            local isDown = far[1] * far[2] > 0
            local text = string.format("a rope over %d columns and %d rows%s", far[1], far[2], isOnGround and " above ground" or "")
            if isOnGround then lay(brushes[1], 4, ROW + 16, 85) else clear() end
            local bare, from = copy(), { 45 - floor(far[1] / 2), ROW - floor(far[2] / 2) }
            local to = { from[1] + far[1], from[2] + far[2] }
            draw(brush, from, to)
            local list, made = find(), copy()
            local problem = #list ~= 1 and "isn't there" or check()
            if problem then return text .. ": " .. problem end
            local left, right = list[1].left, list[1].right
            local first, last = far[1] > 0 and from or to, far[1] > 0 and to or from
            local wide = math.abs(left[2] - first[1]) + math.abs(right[2] - last[1])
            local high = isOnGround and isDown and 0 or math.abs(left[3] - first[2]) + math.abs(right[3] - last[2])
            if wide > 8 or high > 6 then
                return string.format("%s is at %d,%d - %d,%d", text, left[2], left[3], right[2], right[3])
            end
            map = bare
            map = copy()
            draw(brush, from, { from[1], from[2] - 6 }, { to[1], to[2] + 5 }, { from[1] + 1, from[2] }, to)
            if not isSame(made) then return text .. " is different after a detour" end
            local x, y = floor((left[2] + right[2]) / 2), nil
            for _, cell in ipairs(list[1]) do if cell[1] == x then y = cell[2] end end
            begin()
            stroke(brush, { { x, y } }, 1, true)
            problem = #find() > 0 and "is still there" or check()
            if problem then return string.format("%s, right button at %d,%d: %s", text, x, y, problem) end
            draw(brush, { x, y })
            if not isSame(made) then return string.format("%s isn't the same after a click at %d,%d between its poles", text, x, y) end
            for i, one in ipairs({ left, right }) do
                local count = 0
                for _, step in ipairs({ { 2, 0 }, { -4, 0 }, { 12, 0 }, { -12, 2 } }) do
                    map = made
                    map = copy()
                    local box = { eraser.pick(0, one[2], one[3] + 1) }
                    if box[6] ~= "xy" then return string.format("%s: pole %d can't be moved", text, i) end
                    if not hang(list[1]) then return text .. " has no tiles beside its poles" end
                    local dx, dy = step[1], step[2]
                    local new = eraser.reshape(0, one[2], one[3] + 1, box[1] + dx, box[2] + dy, box[3] + dx, box[4] + dy)
                    count = count + (new and 1 or 0)
                    problem = #find() ~= 1 and "has lost the rope" or not isHanging(find()[1]) and "has lost what was on the rope"
                        or not new and not isSame(made) and "changes for nothing" or check()
                    objects = {}
                    if problem then return string.format("%s: pole %d moved by %d,%d %s", text, i, dx, dy, problem) end
                end
                if count == 0 then return string.format("%s: pole %d doesn't move", text, i) end
                map = made
                map = copy()
                eraser.reshape(0, one[2], one[3] + 1)
                local other = i == 1 and right or left
                problem = #find() > 0 and "leaves the rope" or map[other[3] + 1][other[2]] == wmEMPTY and "takes the other one" or check()
                if problem then return string.format("%s: removing pole %d %s", text, i, problem) end
            end
        end
    end
end

-- Branches: a click beside something that can have them adds one in the nearest place, another click there changes nothing, and without
-- it everything is as before. It goes with the mouse while the button is down, and to other places when it's dragged. Something with
-- many of them has them all when it's moved or made higher.
local function checkTwigs(brushes, brush)
    local eraser, talls = brushes[#brushes], pieces.talls
    local function find()
        local s = pieces.open(0)
        for y = 0, HEIGHT - 1 do
            for x = 0, WIDTH - 1 do
                local object, ground = s.find(x, y)
                if not object and not ground and map[y][x] ~= wmEMPTY then object = s.looseAt(x, y) end
                local tall = object and object.variant and object.variant.tall
                if tall and tall.twigs[1] then return object, talls.twigsOn(s.map, object) end
            end
        end
        return nil, {}
    end
    -- The box of a branch, as in the editor.
    local function boxOf(thing, twig)
        local x1, y1, x2, y2 = WIDTH, HEIGHT, 0, 0
        for _, cell in ipairs(twig) do
            local x, y = thing.x + cell[1], thing.y + cell[2]
            if not cell[4] then x1, y1, x2, y2 = min(x1, x), min(y1, y), max(x2, x), max(y2, y) end
        end
        return x1, y1, x2, y2
    end
    local function drag(x, y, dx, dy, isTop)
        begin()
        local box = { eraser.pick(0, x, y) }
        if isTop then return eraser.reshape(0, x, y, box[1], box[2] + dy, box[3], box[4]) end
        return eraser.reshape(0, x, y, box[1] + dx, box[2] + dy, box[3] + dx, box[4] + dy)
    end
    local function checkOne(tall, text, higher)
        local bare, thing = copy(), find()
        if not thing or thing.variant.tall ~= tall then return "isn't there" end
        local tipX, tipY = thing.x + thing.variant.tip, thing.y + thing.variant.first
        local sides, count = {}, 0
        for _, place in ipairs(talls.twigPlaces(thing.variant)) do
            local x1, y1, x2, y2 = boxOf(thing, place)
            if y2 < HEIGHT then
                map = nil
                map = bare
                map = copy()
                local x, y = floor((x1 + x2) / 2), floor((y1 + y2) / 2)
                draw(brush, { x, y })
                local _, list = find()
                local made, problem = copy(), #list ~= 1 and #list .. " branches" or check()
                if problem then return string.format("click at %d,%d: %s", x, y, problem) end
                x1, y1, x2, y2 = boxOf(thing, list[1])
                if x < x1 or x > x2 or y < y1 or y > y2 then return string.format("the branch for %d,%d is at %d,%d", x, y, x1, y1) end
                sides[x1 < thing.x and "left" or "right"], count = true, count + 1
                local cell = list[1][1]
                for _, one in ipairs(list[1]) do if not one[4] then cell = one end end
                x, y = thing.x + cell[1], thing.y + cell[2]
                draw(brush, { x, y })
                if not isAsBefore() then return "changes when it's clicked" end
                local box = { eraser.pick(0, x, y) }
                if box[1] ~= x1 or box[2] ~= y1 or box[3] ~= x2 or box[4] ~= y2 or box[6] ~= "xy" then return "isn't selected as it is" end
                for _, way in ipairs({ "right button", "eraser", "delete" }) do
                    begin()
                    if way == "right button" then brush.placed(0, x, y, nil, nil, true)
                    elseif way == "eraser" then eraser.placed(0, x, y)
                    else eraser.reshape(0, x, y) end
                    if not isSame(bare) then return string.format("%s at %d,%d leaves something", way, x, y) end
                    map = made
                    map = copy()
                end
                -- To the other side, where there's the same height for one.
                if drag(x, y, x1 < thing.x and 7 or -7, 0) then
                    local _, now = find()
                    local newX = #now == 1 and boxOf(thing, now[1])
                    if not newX or (newX < thing.x) == (x1 < thing.x) then return "doesn't get to the other side" end
                    problem = check()
                    if problem then return "on the other side: " .. problem end
                end
                map = made
                map = copy()
                if drag(x, y, 30, 0) or not isAsBefore() then return "goes to where nothing holds it" end
            end
        end
        if not sides.left or not sides.right then return "isn't on both sides" end
        map = bare
        map = copy()
        draw(brush, { tipX - 5, tipY + 5 }, { tipX + 7, tipY + 5 })
        local _, one = find()
        if #one ~= 1 then return string.format("%d branches after a move of the mouse", #one) end
        draw(brush, { tipX + 20, tipY + 5 })
        if not isAsBefore() then return "far from the mouse" end
        -- As many as there can be.
        for row = tipY, HEIGHT - 1 do for _, column in ipairs({ -2, 4 }) do draw(brush, { tipX + column, row }) end end
        local full, old, list = copy(), find()
        local problem = #list < count / 4 and "only " .. #list .. " branches" or check()
        if problem then return "with many branches: " .. problem end
        for _, far in ipairs({ { 4, 0 }, { -8, 0 }, { 0, -2 }, { 0, -4 } }) do
            map = full
            map = copy()
            local isMoved = drag(tipX, tipY, far[1], far[2], far[1] == 0 and old.variant.stands)
            local new, now = find()
            problem = not isMoved and "refused" or #now ~= #list and string.format("%d branches instead of %d", #now, #list) or check()
            if problem then return string.format("moved by %d,%d with branches: %s", far[1], far[2], problem) end
        end
        if higher then
            map = full
            map = copy()
            draw(higher, { tipX, tipY - 4 })
            local new, now = find()
            problem = new.y + new.variant.first ~= tipY - 4 and "no change" or #now ~= #list and "other branches" or check()
            if problem then return "made higher with branches: " .. problem end
        end
        map = full
        map = copy()
        begin()
        eraser.placed(0, tipX, tipY)
        if find() then return "is still there after the eraser" end
        problem = check()
        return problem and "after the eraser: " .. problem
    end
    for _, tall in ipairs(talls) do
        local own
        for i, one in ipairs(level.brushes) do if one.names[1] == tall.name then own = brushes[i] end end
        if tall.twigs[1] and own then
            lay(brushes[1], 15, 32, 75)
            draw(own, { 45, 19 })
            local problem = checkOne(tall, tall.name, own)
            if problem then return string.format("%s on ground: %s", tall.name, problem) end
        end
        if tall.twigs[1] then
            clear()
            putFree(tall, 45, HEIGHT - 13)
            local problem = checkOne(tall, tall.name, own)
            if problem then return string.format("%s without ground: %s", tall.name, problem) end
        end
    end
end

local failed = 0
for _, name in ipairs(SETS) do
    if not ONLY or name:sub(1, #ONLY) == ONLY then
        for _, empty in ipairs({ false, true }) do
            loaded, map, size, where = {}, nil, 1, 0
            map = copy()
            state = SEED * 7919 + #name + (empty and 1 or 0)
            random(1, 2)
            local brushes = include(name)
            for i, brush in ipairs(brushes) do
                if brush.settings then brush.settings() end
                local own = level.brushes[i]
                local problem = empty and own and own.ground and (checkStraight(brush, own.below or 0) or checkAbove(brushes, brush, own)
                    or own.ground ~= level.spans and checkBeside(brushes, brush, own)
                    or not own.below and checkArea(brush, own) or level.spans and not own.below and checkClouds(brush, own)
                    or not level.spans and checkLooks(brushes, brush, own) or own.isEnd and checkShips(brushes, brush, own)
                    or not level.spans and not own.flat and checkGroup(brush, brushes[#brushes], own))
                problem = problem or empty and own and own.ground and own.ground ~= level.spans and checkRiders(brushes, brush, own)
                local riders = empty and own and own.names[1] and checkTallRiders(brushes, brush, own.names[1])
                problem = problem or riders and string.format("%s with objects: %s", brush.name, riders)
                local sides = empty and own and own.names[1] and checkSides(brushes, brush, own.names[1])
                problem = problem or sides and string.format("%s: %s", brush.name, sides)
                local free = empty and own and own.names[1] and checkFree(brushes, brush, own.names)
                problem = problem or free and string.format("%s without ground: %s", brush.name, free)
                local pillar = empty and own and own.names[1] and checkPillars(brushes, brush, own.names)
                problem = problem or pillar and string.format("%s: %s", brush.name, pillar)
                problem = problem or empty and own and own.rope and checkRopes(brushes, brush)
                local twigs = empty and own and own.twig and checkTwigs(brushes, brush)
                problem = problem or twigs and string.format("%s: %s", brush.name, twigs)
                if problem then
                    failed = failed + 1
                    print(name .. ", " .. problem)
                end
            end
            local problem = empty and (checkFloors() or checkLoose(brushes[#brushes]) or checkUnknown(brushes))
            if problem then
                failed = failed + 1
                print(name .. ", " .. problem)
            end
            map = nil
            map = copy()
            for step = 1, STEPS do
                if empty then map = nil map = copy() end
                local index = random(1, 3) == 1 and 1 or random(1, #brushes)
                local brush = brushes[index]
                size = random(1, 4) == 1 and random(2, 8) or 1
                where = random(1, 12) == 1 and random(1, 2) or 0
                local x, y = random(0, WIDTH - 1), random(0, HEIGHT - 1)
                if level.brushes[index] and level.brushes[index].twig then -- there are few things that it can be used on
                    local s = pieces.open(0)
                    for _ = 1, 300 do
                        local column, row = random(0, WIDTH - 1), random(0, HEIGHT - 1)
                        local object = map[row][column] ~= wmEMPTY and (s.find(column, row) or s.looseAt(column, row))
                        local tall = object and object.variant and object.variant.tall
                        if tall and tall.twigs[1] then
                            x, y = max(0, min(WIDTH - 1, column + random(-4, 4))), row
                            break
                        end
                    end
                end
                local points, area = { { x, y } }, nil
                if random(1, 3) == 1 then
                    area = { x, y, min(WIDTH - 1, x + random(0, 30)), min(HEIGHT - 1, y + random(0, 6)) }
                else
                    for _ = 1, random(0, 3) do
                        x, y = max(0, min(WIDTH - 1, x + random(-12, 12))), max(0, min(HEIGHT - 1, y + random(-4, 4)))
                        points[#points + 1] = { x, y }
                    end
                end
                local problem = use(brush, points, random(1, 6) == 1, area)
                for _ = 1, 3 do problem = problem or reshape(brushes[#brushes]) end
                if problem then
                    failed = failed + 1
                    print(string.format("%s, seed %d, step %d%s: %s", name, SEED, step, empty and " on an empty map" or "", problem))
                    if DUMP then DUMP(before, map, WIDTH, HEIGHT) end
                    map = nil
                    map = copy()
                    if failed > 20 then os.exit(1) end
                end
            end
        end
    end
end
if failed > 0 then os.exit(1) end
assert(rides > 0, "no object has gone along with what it was on")
print(string.format("ok, %d of %d uses changed something, %d after selecting, %d objects went along", changed, uses, reshaped, rides))
