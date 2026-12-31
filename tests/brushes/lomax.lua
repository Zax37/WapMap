-- Uses all brushes of Lomax at random places. After each step the map has to be made only of pieces that follow each other and of
-- things that fit on them, with both ends everywhere. A stroke has to leave ground wherever the mouse has been. Then things and
-- ground are selected, moved, stretched and removed.
--
--     lua tests/brushes/lomax.lua res/copy [tile set] [seed] [steps]
local root = assert(arg[1], "path of res/copy expected")
local ONLY, SEED, STEPS = arg[2], tonumber(arg[3]) or 1, tonumber(arg[4]) or 30
local SETS = { "village-tiles-1", "ed-tiles-1", "bonus-tiles-1", "medieval-tiles-1", "haunted-tiles-1", "west-tiles-1" }

wmEMPTY, wmFILLED, wmOUTOFBOUND, wmDropDown, wmSlider = -2, -1, -3, 3, 5
local WIDTH, HEIGHT = 90, 44
local floor, min, max = math.floor, math.min, math.max
local unpack = unpack or table.unpack
local map, before, preview, loaded, size, where, pieces, level

-- The same numbers in every version of Lua.
local state
local function random(from, to)
    state = (state * 16807) % 2147483647
    return from + floor(state / 7) % (to - from + 1)
end

function wmGetTile(_, x, y) return preview and preview[y * WIDTH + x] or map[y] and map[y][x] or wmOUTOFBOUND end
function wmGetTileBefore(_, x, y) return before[y] and before[y][x] or wmOUTOFBOUND end
local usesLeft = 0
function wmGetUsesLeft() return usesLeft end
function wmGetPaintOn() return where end
function wmPlaceTile(_, x, y, tile)
    assert(map[y] and map[y][x], "a tile outside the map")
    assert(type(tile) == "number" and tile >= wmEMPTY and tile ~= wmFILLED, "not a tile: " .. tostring(tile))
    if preview then preview[y * WIDTH + x] = tile else map[y][x] = tile end
end
function wmGetLangCode() return "EN" end
function wmAddSetting() return "size" end
function wmGetSettingValue() return size end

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

-- Tiles with the same picture differ in how one walks on them.
local function picture(tile) return level.tiles.same and level.tiles.same[tile] or tile end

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

-- Is everything on the map something whole?
local function check()
    local lost = findLost()
    if lost then return lost end
    local s = pieces.open(0)
    s.look(0, 0, WIDTH - 1, HEIGHT - 1)
    local cells = pieces.draw(s, s.chains, s.things, true)
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            local wanted = cells[(y + 16) * 65536 + x + 16] or wmEMPTY
            local loose = wanted == wmEMPTY and s.looseAt(x, y)
            -- Some tall things also stand without ground, behind the lower edge of the map.
            if picture(map[y][x]) ~= picture(wanted) and not (loose and loose.variant.tall) then
                return string.format("%d at %d,%d instead of %d", map[y][x], x, y, wanted)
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
        for i, name in ipairs(thing.variant.on) do
            local under = pieces.columnsOf(thing.chain)[thing.x + i - 1]
            if not under or under[3] ~= name then
                return string.format("%s at %d,%d stands on %s instead of %s", thing.variant.name, thing.x, thing.y, under and under[3], name)
            end
        end
    end
end

-- Like the editor: a preview where the mouse goes down, then the brush at every tile on its way. `far` is how many tiles there are
-- between places where the mouse was noticed. With `isTogether` the brush knows how many are left until the next one.
local function stroke(brush, points, far, removing, isTogether)
    local x, y
    preview = {}
    brush.placed(0, points[1][1], points[1][2], nil, nil, removing)
    preview = nil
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
    before = copy()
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
    before = copy()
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
    local result
    if random(1, 10) == 1 then
        text = text .. " removed"
        eraser.reshape(0, picked[9], picked[10])
    else
        local n = random(1, #sides + 2)
        local side, dx, dy = sides:sub(n, n), random(-9, 9), random(-6, 6)
        if side == "" then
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
    return problem and text .. ": " .. problem
end

-- A straight stroke on an empty map leaves ground at its height all the way, however fast the mouse is. `below` is how many rows below
-- the floor the mouse is.
local function checkStraight(brush, below)
    for _, far in ipairs({ 1, 7, 50 }) do
        for _, from in ipairs({ 20, 70 }) do
            map = nil
            map = copy()
            before = copy()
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
    before = copy()
end

local function draw(brush, ...)
    before = copy()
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

-- What is there already stays: a click on ground with its brush changes nothing, a stroke that begins on its side goes on with it at the
-- same height, and one that is painted beside it leaves the rest, with everything that stands there. Brushes for flat ground stay in
-- one row.
local function checkBeside(brushes, brush, own)
    local ROW, below = 22, own.below or 0
    lay(brush, 10, ROW, 35)
    brush.placed(0, 43, ROW, 75, ROW)
    for _, ground in ipairs(groundOf(own)) do
        for x = 0, WIDTH - 1 do
            if ground[x] then
                draw(brush, { x, ground[x] + below })
                if not isAsBefore() then return string.format("%s: a click on its floor at %d,%d changes it", brush.name, x, ground[x]) end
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
        before = copy()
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
        before = copy()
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
        before = copy()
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
        or try("one of them erased in an area", function()
            eraser.placed(0, 30, 20, 30, 20)
            assert(map[20][30] == wmEMPTY, "it's still there")
            map[20][30] = 900011
        end, ONE, 0, 0)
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
                local problem = empty and own and own.ground and (checkStraight(brush, own.below or 0)
                    or own.ground ~= level.spans and checkBeside(brushes, brush, own) or own.isEnd and checkShips(brushes, brush, own))
                if problem then
                    failed = failed + 1
                    print(name .. ", " .. problem)
                end
            end
            local problem = empty and (checkLoose(brushes[#brushes]) or checkUnknown(brushes))
            if problem then
                failed = failed + 1
                print(name .. ", " .. problem)
            end
            map = nil
            map = copy()
            for step = 1, STEPS do
                if empty then map = nil map = copy() end
                local brush = brushes[random(1, #brushes)]
                if random(1, 3) == 1 then brush = brushes[1] end
                size = random(1, 4) == 1 and random(2, 8) or 1
                where = random(1, 12) == 1 and random(1, 2) or 0
                local x, y = random(0, WIDTH - 1), random(0, HEIGHT - 1)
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
print(string.format("ok, %d of %d uses changed something, %d after selecting", changed, uses, reshaped))
