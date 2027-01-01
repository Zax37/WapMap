-- Uses all brushes of Claw at random places, with clicks, strokes and areas, and moves, stretches and removes what they have built.
-- After each step everything on the map has to be finished: edges fit, pictures are whole, ladders and posts have both ends.
--
--     lua tests/brushes/claw.lua res/copy [level] [seed] [steps]
local root = assert(arg[1], "path of res/copy expected")
local ONLY, SEED, STEPS = tonumber(arg[2]), tonumber(arg[3]) or 1, tonumber(arg[4]) or 60

wmEMPTY, wmFILLED, wmOUTOFBOUND, wmDropDown, wmSlider = -2, -1, -3, 3, 5
for id, name in ipairs({ "PosX", "PosY", "PosZ", "PosI", "Score", "Points", "Powerup", "Damage", "Smarts", "Health", "MinX", "MinY", "MaxX",
    "MaxY", "SpeedX", "SpeedY", "TweakX", "TweakY", "Counter", "Speed", "Width", "Height", "Direction", "FaceDir", "TimeDelay", "FrameDelay",
    "MoveResX", "MoveResY" }) do
    _G["wmobj" .. name] = id
end
local WIDTH, HEIGHT = 56, 40
local WATER = 184 -- the surface on level 8
local EVERYWHERE, ON_EMPTY, ON_TILES = 0, 1, 2 -- where a brush paints
local function set(...)
    local result = {}
    for _, tile in ipairs({ ... }) do result[tile] = true end
    return result
end
-- Tiles of spikes, lava, waste and water that don't kill by themselves, how many rows below them is one that does, and which ones do.
local DEADLY = {
    [3] = set(685, 686, 689, 690, 698, 701, 702, 712), [6] = set(148, 149, 150, 197, 198, 199), [13] = set(109, 110, 114),
    [14] = set(43, 44, 46, 47, 60, 61),
}
DEADLY[3].kills, DEADLY[6].kills, DEADLY[13].kills, DEADLY[14].kills = set(691, 692, 696, 704, 709, 713), set(145), set(62), set(9)
DEADLY[3].depth, DEADLY[6].depth, DEADLY[13].depth, DEADLY[14].depth = 1, 1, 1, 2
local RIVER, STEPS_IN_RIVERS = set(151, 152), set(37, 43) -- on level 12
local abs, ceil, floor, min, max = math.abs, math.ceil, math.floor, math.min, math.max
local map, before, objects, loaded, size, where, tools, level
local strokeNumber, usesLeft = 0, 0 -- how many places of the same stroke come right after this one
local rides = 0 -- how many coins went along with what they were over

-- The same numbers in every version of Lua.
local state
local function random(from, to)
    state = (state * 16807) % 2147483647
    return from + floor(state / 7) % (to - from + 1)
end

function wmGetTile(_, x, y) return map[y] and map[y][x] or wmOUTOFBOUND end
function wmGetTileBefore(_, x, y) return before[y] and before[y][x] or wmOUTOFBOUND end
function wmGetPaintOn() return where end
function wmGetStroke() return strokeNumber end
function wmGetUsesLeft() return usesLeft end
function wmPlaceTile(_, x, y, tile)
    assert(map[y] and map[y][x], "a tile outside the map")
    assert(type(tile) == "number" and tile >= wmEMPTY, "not a tile: " .. tostring(tile))
    map[y][x] = tile
end
function wmGetLangCode() return "EN" end
function wmAddSetting() return "size" end
function wmAddDropDownOption() end
function wmGetSettingValue() return size end
function wmGetObjectsInArea(x1, y1, x2, y2)
    local result, count = {}, 0 -- like in the editor: numbered from 0, nothing when there are none
    for object in pairs(objects) do
        if object.x >= x1 and object.x <= x2 and object.y >= y1 and object.y <= y2 then
            result[count] = object
            count = count + 1
        end
    end
    if count > 0 then return result end
end
function wmCanStandOn(tile) return tile >= 0 end
function wmGetObjectLogic(object) return object.logic end
function wmGetObjectImageSet(object) return object.imageSet end
function wmGetObjectParam(object, id) return id == wmobjPosX and object.x or id == wmobjPosY and object.y or object.params[id] or 0 end
function wmMoveObject(object, x, y) object.x, object.y = x, y end
function wmDeleteObject(object) objects[object] = nil end
function wmCreateObject(logic, imageSet, x, y, _, _, params)
    local own = {}
    for id, value in pairs(params or {}) do own[id] = value end
    objects[{ logic = logic, imageSet = imageSet, x = x, y = y, params = own }] = true
end

function include(name)
    if loaded[name] == nil then
        local path = root .. "/brush/lib/" .. name .. ".lua"
        local file = io.open(path)
        if file then file:close() else path = root .. "/games/claw/brushes/" .. name .. ".lua" end
        local result = dofile(path)
        if name == "structures" then
            loaded[name] = function(own)
                tools = own
                return result(own)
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
        for x = 0, WIDTH - 1 do result[y][x] = map[y][x] end
    end
    return result
end
local function clear()
    map, objects = {}, {}
    for y = 0, HEIGHT - 1 do
        map[y] = {}
        for x = 0, WIDTH - 1 do map[y][x] = wmEMPTY end
    end
end
-- The area where the map is different now, or nothing.
local function difference(old)
    local x1, y1, x2, y2
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            if map[y][x] ~= old[y][x] then
                x1, y1, x2, y2 = min(x1 or x, x), min(y1 or y, y), max(x2 or x, x), max(y2 or y, y)
            end
        end
    end
    return x1, y1, x2, y2
end

-- What isn't finished on the map, as text, or nothing.
local function findFault()
    local terrain = include("terrain")
    local own = tools.open(nil)
    local model, at = tools.model(), tools.reader(own)
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            local tile = map[y][x]
            if tile == wmEMPTY then
                local choice, corners = terrain.choose(model, at, x, y)
                if corners ~= "...." and not (choice and choice.set[wmEMPTY]) then return ("a hole at %d, %d"):format(x, y) end
            elseif model.plain[tile] then
                local choice, corners = terrain.choose(model, at, x, y)
                if not choice or not choice.set[tile] then return ("%d at %d, %d doesn't fit %s"):format(tile, x, y, corners) end
            else
                local cells, stamp = tools.findStamp(own, x, y)
                local isWhole = not cells or #cells == stamp.count and (not stamp.varied or tools.varied.isWhole(stamp))
                if not isWhole then return ("%d at %d, %d belongs to a picture that isn't whole"):format(tile, x, y) end
                -- Hills grow only on grass, and a house has rock under at least half of it.
                local ground = stamp and stamp.brush and stamp.brush.ground
                if ground and cells[1] == terrain.key(x, y) then
                    local bottom, count, all = 0, 0, 0
                    for _, k in ipairs(cells) do bottom = max(bottom, select(2, terrain.split(k))) end
                    for _, k in ipairs(cells) do
                        local column, row = terrain.split(k)
                        for i = column, row == bottom and column + 1 or -1 do
                            local letter = at(i, bottom + 1)
                            if model.open[letter] then letter = at(i, bottom + 2) end
                            all = all + 1
                            if letter == ground or ground == model.main and model.base[letter] == ground then count = count + 1 end
                        end
                    end
                    if count < all and (ground ~= model.main or count * 2 < all) then
                        return ("%s at %d, %d isn't on the ground"):format(stamp.brush.name, x, y)
                    end
                end
            end
        end
    end
    -- Where spikes, lava, waste and water are only a picture, what kills is in the ground below them.
    local deadly = DEADLY[level]
    for y = 0, deadly and HEIGHT - 1 - deadly.depth or -1 do
        for x = 0, WIDTH - 1 do
            if deadly[map[y][x]] and not deadly.kills[map[y + deadly.depth][x]] then
                return ("%d at %d, %d doesn't kill"):format(map[y][x], x, y)
            end
        end
    end
    -- Only the flat bottom of a river kills.
    for y = 1, level == 12 and HEIGHT - 1 or 0 do
        for x = 0, WIDTH - 1 do
            if STEPS_IN_RIVERS[map[y][x]] and RIVER[map[y - 1][x]] then return ("a step at the bottom of a river at %d, %d"):format(x, y) end
        end
    end
    -- Drawing all of it anew changes nothing.
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            local tile = map[y][x]
            if tile ~= wmEMPTY then
                own.set(x, y, wmEMPTY)
                own.set(x, y, tile)
            end
        end
    end
    tools.finishLines(own)
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            if own.get(x, y) ~= map[y][x] then return ("%d at %d, %d should be %d"):format(map[y][x], x, y, own.get(x, y)) end
        end
    end
    -- A column reaches from a ceiling to a floor.
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            local line = tools.lineOf[map[y][x]]
            if line and line.line.spans and y < HEIGHT - 1 then
                local below = map[y + 1][x]
                local isSame = tools.lineOf[below] and tools.lineOf[below].line == line.line
                if not isSame and not (tools.footOf[below] and tools.footOf[below].line == line.line) then
                    return ("a column without its foot at %d, %d"):format(x, y)
                end
            end
        end
    end
end

-- Objects that belong to tiles are there, each once, and there are no others.
local function findFaultOfObjects()
    local count = 0
    for _, rule in ipairs(tools.objects or {}) do
        for y = 0, HEIGHT - 1 do
            for x = 0, WIDTH - 1 do
                local function get(i, j) return wmGetTile(nil, i, j) end
                local imageSet = type(rule.imageSets) == "table" and rule.imageSets[map[y][x]]
                    or type(rule.imageSets) == "function" and rule.imageSets(get, x, y)
                if imageSet then
                    count = count + 1
                    local found = 0
                    for object in pairs(objects) do
                        local isHere = object.imageSet == imageSet and object.x == x * 64 + rule.x and object.y == y * 64 + rule.y
                        for id, value in pairs(isHere and rule.params and rule.params(get, x, y) or {}) do
                            isHere = isHere and object.params[id] == value
                        end
                        if isHere then found = found + 1 end
                    end
                    if found ~= 1 then return ("%d objects %s at %d, %d"):format(found, imageSet, x, y) end
                end
            end
        end
    end
    for object in pairs(objects) do
        count = count - 1
        if count < 0 then return ("an object %s too much, maybe at %d, %d"):format(object.imageSet, floor(object.x / 64), floor(object.y / 64)) end
    end
end

-- On level 8 each tile belongs to a ship, a mast or something else that can be read from the map and drawn anew.
local function findFaultOnShips()
    local objectsOf = include("level8objects")
    local own = tools.open(nil)
    local scene = objectsOf.scene.open(tools, own)
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            if objectsOf.scene.kindOf[map[y][x]] and not scene.find(x, y) then
                return ("%d at %d, %d belongs to nothing"):format(map[y][x], x, y)
            end
        end
    end
    if not scene.commit() then return "something can't be where it is" end
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            local now, drawn = map[y][x], own.get(x, y)
            -- Ships bring some water with them, but it can be erased.
            local isWater = now == wmEMPTY and (drawn == wmFILLED or drawn == WATER)
            if now ~= drawn and not isWater then return ("%d at %d, %d should be %d"):format(now, x, y, drawn) end
        end
    end
end

local function check(what)
    local fault = findFault() or level == 8 and findFaultOnShips() or level ~= 8 and findFaultOfObjects()
    if fault then error(("level %d, seed %d, after %s: %s"):format(level, SEED, what, fault), 0) end
end

local function testLevel()
    local brushes, names, used, eraser = include("level" .. level), {}, {}, nil
    for _, brush in ipairs(brushes) do
        if brush.settings then brush.settings() end
        assert(brush.name and brush.name_PL and not names[brush.name], "level " .. level .. ": a brush without a name of its own")
        names[brush.name] = brush
        if brush.eraser then eraser = brush end
    end
    assert(eraser and eraser.pick and eraser.reshape, "level " .. level .. ": no eraser")

    local function use(brush, x, y, x2, y2, removing)
        strokeNumber, before = strokeNumber + 1, copy()
        brush.placed(nil, x + 0.0, y + 0.0, x2 and x2 + 0.0, y2 and y2 + 0.0, removing or false) -- the editor passes floats
    end
    -- The mouse with its button down goes from one place to the next, `places` are { x, y, x, y, ... }. When it's fast, several tiles
    -- of its way come at once.
    local function stroke(brush, places, isFast)
        local x, y = places[1], places[2]
        local way = { { x, y } }
        for i = 3, #places, 2 do
            while x ~= places[i] or y ~= places[i + 1] do
                local right, down = places[i] - x, places[i + 1] - y
                if abs(right) >= abs(down) then x = x + (right > 0 and 1 or -1) else y = y + (down > 0 and 1 or -1) end
                way[#way + 1] = { x, y }
            end
        end
        strokeNumber, before = strokeNumber + 1, copy()
        local from, to = 1, 1
        while from <= #way do
            for i = from, to do
                usesLeft = to - i
                brush.placed(nil, way[i][1] + 0.0, way[i][2] + 0.0)
            end
            from, to = to + 1, min(#way, to + (isFast and random(1, 7) or 1))
        end
    end
    -- One click of a brush that changes something has to change it in the same way each time, or the preview would lie.
    local function useTwice(brush, x, y, x2, y2, removing)
        local old, oldObjects = copy(), objects
        objects = {}
        use(brush, x, y, x2, y2, removing)
        local result = copy()
        map, objects = old, oldObjects
        use(brush, x, y, x2, y2, removing)
        assert(not difference(result), "level " .. level .. ", " .. brush.name .. ": a different result the second time")
    end

    local function erase(x, y, x2, y2)
        size = random(1, 3)
        local left, top = x2 and x or x - floor((size - 1) / 2), y2 and y or y - floor((size - 1) / 2)
        local old = copy()
        useTwice(eraser, x, y, x2, y2)
        for j = max(0, top), min(HEIGHT - 1, y2 or top + size - 1) do
            for i = max(0, left), min(WIDTH - 1, x2 or left + size - 1) do
                local letter = tools.letter({ get = function(a, b) return wmGetTile(nil, a, b) end }, i, j)
                -- Edges of what is left can be there, and water around a ship.
                assert(map[j][i] == wmEMPTY or map[j][i] ~= old[j][i] or letter == "#" or level == 8 and letter == "w",
                    ("level %d: %d at %d, %d wasn't erased by %d, %d%s, size %d"):format(level, map[j][i], i, j, x, y,
                        x2 and (" to %d, %d"):format(x2, y2) or "", size))
            end
        end
    end

    local function reshape(x, y)
        -- What is behind something else can be selected too.
        local x1, y1, x2, y2, sides, moves, name, isEdge, _, _, depth = eraser.pick(nil, x, y, random(1, 2) == 1 and random(1, 3) or 0)
        if not x1 then return end
        if isEdge then name = "an edge of " .. name end
        local a, b, c, d, what = x1, y1, x2, y2, "moving "
        if not isEdge and random(1, 6) == 1 then
            local old = copy()
            eraser.reshape(nil, x, y, nil, nil, nil, nil, depth)
            what = ("removing %s from %d, %d..%d, %d"):format(name, x1, y1, x2, y2)
            -- A deck at the end of a ship can't always get lower.
            local canStay = sides == "" and moves == "" or name == "Deck"
            assert(canStay or difference(old), "level " .. level .. ", " .. what .. ": nothing has changed")
            return what
        elseif sides == "" or moves ~= "" and random(1, 2) == 1 then
            local dx, dy = moves:find("x") and random(-6, 6) or 0, moves:find("y") and random(-5, 5) or 0
            a, b, c, d = a + dx, b + dy, c + dx, d + dy
        else
            local number, far = random(1, #sides), random(-5, 5)
            local side = sides:sub(number, number)
            what = "stretching "
            if side == "l" then a = min(a + far, c) elseif side == "r" then c = max(c + far, a) end
            if side == "t" then b = min(b + far, d) elseif side == "b" then d = max(d + far, b) end
        end
        if a == x1 and b == y1 and c == x2 and d == y2 then
            local old = copy()
            assert(eraser.reshape(nil, x, y, a, b, c, d, depth) and not difference(old),
                "level " .. level .. ", " .. name .. ": it was put back where it was, but the map has changed")
            return
        end
        what = ("%s%s from %d, %d..%d, %d to %d, %d..%d, %d"):format(what, name, x1, y1, x2, y2, a, b, c, d)
        local coin = { logic = "TreasurePowerup", imageSet = "GAME_TREASURE_COINS", x = random(x1, x2) * 64 + 32, y = y1 * 64 - 32, params = {} }
        local coinX, coinY, old = coin.x, coin.y, copy()
        -- How far under the coin the first tile is.
        local function findGround()
            local column, row = floor(coin.x / 64), floor(coin.y / 64)
            for far = 0, 8 do
                if wmGetTile(nil, column, row + far) >= 0 then return far end
            end
            return 9
        end
        local far = findGround()
        objects[coin] = true
        local new = { eraser.reshape(nil, x, y, a, b, c, d, depth) }
        objects[coin] = nil
        local hasMoved = coin.x ~= coinX or coin.y ~= coinY
        if not new[1] then
            assert(not hasMoved and not difference(old), "level " .. level .. ", " .. what .. ": it was refused, but the map has changed")
            return
        end
        if hasMoved then
            -- The end of a pavement can have another shape in another place, one tile higher.
            assert(findGround() <= far + 1, "level " .. level .. ", " .. what .. ": the coin over it has lost its ground")
            rides = rides + 1
        end
        local again = { eraser.pick(nil, new[9], new[10], new[11]) }
        for i = 1, 11 do assert(new[i] == again[i], "level " .. level .. ", " .. what .. ": the result isn't what can be picked there") end
        return what
    end

    -- On an empty map there's no difference between painting everywhere and only where it's empty, only on tiles there's nothing
    -- to paint on, and nothing to remove.
    for _, brush in ipairs(brushes) do
        for _, x2 in ipairs({ false, 24 }) do
            local label = "level " .. level .. ", " .. brush.name
            clear()
            local nothing = copy()
            use(brush, 8, 10, x2 or nil, x2 and 22 or nil, true)
            assert(not difference(nothing), label .. ": removing painted something")
            use(brush, 8, 10, x2 or nil, x2 and 22 or nil)
            local all = copy()
            clear()
            where = ON_TILES
            use(brush, 8, 10, x2 or nil, x2 and 22 or nil)
            assert(not difference(nothing), label .. ": painted in the air")
            where = ON_EMPTY
            use(brush, 8, 10, x2 or nil, x2 and 22 or nil)
            assert(not difference(all), label .. ": only where it's empty isn't the same on an empty map")
            where = EVERYWHERE
        end
    end

    -- A rock in front of a background, such as the inside of a cave, leaves the background when it's erased, and a river is erased
    -- only next to the cursor.
    local function strokeOfEraser(x1, y1, x2, y2)
        before = copy()
        for y = y1, y2 do for x = x1, x2 do eraser.placed(nil, x, y) end end
        check("the eraser over a background")
    end
    local background = names["Sewer"] or names["Cave"] or names["Rock in the background"] or names["Wall in the background"]
    if background then
        clear()
        use(brushes[1], 3, 6, WIDTH - 4, HEIGHT - 4)
        use(background, 10, 12, 44, 30)
        local empty = copy()
        use(brushes[1], 22, 17, 30, 23)
        assert(difference(empty), "level " .. level .. ": no rock in the background")
        size = 3
        strokeOfEraser(21, 16, 31, 24)
        assert(not difference(empty), "level " .. level .. ": a rock in the background hasn't left it as it was")
    end
    -- The air between a rock and a wall stays there when the rock comes nearer.
    if names["Wall in the background"] then
        clear()
        use(names["Wall in the background"], 8, 24, 46, 34)
        local wall = copy()
        use(brushes[1], 20, 10, 32, 15)
        local x1, y1, x2, y2 = eraser.pick(nil, 26, 13, 0)
        for down = 6, 8 do
            local with = copy()
            assert(eraser.reshape(nil, 26, 13, x1, y1 + down, x2, y2 + down, 0), "level " .. level .. ": a rock can't come near a wall")
            check("a rock moved to a wall")
            for y = 24, HEIGHT - 1 do
                for x = 0, WIDTH - 1 do
                    assert(map[y][x] == wall[y][x], "level " .. level .. ": a wall has changed under a rock that came nearer")
                end
            end
            map = with
        end
    end
    -- Water that goes away together with the bushes in front of it leaves the cave that it goes through.
    if names["Bushes"] and names["Cave"] and names["Water"] then
        clear()
        use(brushes[1], 0, 10, WIDTH - 1, HEIGHT - 1)
        use(names["Cave"], 8, 20, 46, 32)
        local cave = copy()
        use(names["Water"], 24, 10, 30, 24)
        check("water that goes through a cave")
        assert(difference(cave), "level " .. level .. ": no water in the cave")
        eraser.reshape(nil, 27, 9, nil, nil, nil, nil, 0)
        assert(not difference(cave), "level " .. level .. ": a cave isn't as it was when the water in it has gone")
    end
    -- Something that is built across a yard only makes it shorter, and a mast stands on a belt that is built across it.
    if names["Mast with sails"] and names["Conveyor belt"] then
        clear()
        use(names["Mast with sails"], 25, 14, 25, 28)
        use(names["Conveyor belt"], 28, 16, 34, 16)
        check("a belt across a yard")
        assert(map[14][25] ~= wmEMPTY and map[28][25] ~= wmEMPTY, "level " .. level .. ": a mast has gone because of its yard")
        use(names["Conveyor belt"], 20, 22, 30, 22)
        check("a belt across a mast")
        assert(map[14][25] ~= wmEMPTY and map[21][25] ~= wmEMPTY and map[23][25] == wmEMPTY, "level " .. level .. ": a mast doesn't stand on a belt")
    end
    if names["Deadly river"] then
        clear()
        use(brushes[1], 0, 20, WIDTH - 1, HEIGHT - 1)
        use(names["Deadly river"], 6, 20, WIDTH - 7, 24)
        local river = copy()
        size = 1
        strokeOfEraser(28, 22, 28, 22)
        local left, _, right = difference(river)
        assert(left and right - left < 12, "level " .. level .. ": too much of a river was erased")
    end
    -- A lake goes with the lava that falls into it.
    if names["Falling lava"] then
        clear()
        use(brushes[1], 3, 26, WIDTH - 4, HEIGHT - 3)
        local rock = copy()
        use(names["Falling lava"], 24, 20)
        local left, _, _, bottom = difference(rock)
        assert(left, "level " .. level .. ": no falling lava")
        size = 1
        strokeOfEraser(left + 1, bottom - 1, left + 1, bottom - 1)
        for y = 0, HEIGHT - 1 do
            for x = 0, WIDTH - 1 do
                assert(tools.letter({ get = function(i, j) return wmGetTile(nil, i, j) end }, x, y) ~= "W",
                    "level " .. level .. ": lava is still falling where its lake was erased")
            end
        end
    end
    -- Moves what stands in this place; `down` and `right` are how far.
    local function move(x, y, right, down, what)
        before = copy()
        local x1, y1, x2, y2 = eraser.pick(nil, x, y, 0)
        assert(x1 and eraser.reshape(nil, x, y, x1 + right, y1 + down, x2 + right, y2 + down, 0),
            "level " .. level .. ": " .. what .. " can't be moved")
    end
    -- In original maps the inside of a lake is on its surface too where lava falls into it, and a wall next to it can be moved.
    if names["Falling lava"] then
        clear()
        use(brushes[1], 3, 10, WIDTH - 4, HEIGHT - 3)
        size = 1
        before = copy()
        eraser.placed(nil, 23, 12, 28, 24)
        for x = 24, 27 do use(names["Falling lava"], x, 20) end
        check("a lake in a cave")
        for x = 25, 26 do map[25][x] = 45 end
        local old = copy()
        move(22, 20, -1, 0, "a wall next to a lake with falling lava")
        local _, _, right = difference(old)
        assert(right < 24, "level " .. level .. ": the falling lava has changed with a wall")
    end
    -- Falling lava painted in a stroke is as wide as the stroke, together with its lake. It stays whole and the ceiling stays as it is
    -- when something beside it changes, also where it comes out of the lower edge of a rock and falls inside of a lake.
    if names["Falling lava"] then
        local function paintLava(isStroke)
            clear()
            size = 1
            use(brushes[1], 3, 2, WIDTH - 4, 6)
            use(brushes[1], 3, 24, WIDTH - 4, HEIGHT - 3)
            if isStroke then stroke(names["Falling lava"], { 20, 14, 27, 14 }) else use(names["Falling lava"], 20, 14, 27, 14) end
        end
        paintLava(true)
        local painted = copy()
        paintLava()
        assert(not difference(painted), "level " .. level .. ": falling lava painted in a stroke isn't as wide as the stroke")
        for _, one in ipairs({ { brushes[1], 25, 14, 26, 17 }, { eraser, 17, 25 }, { eraser, 23, 14 }, { eraser, 28, 6 } }) do
            paintLava()
            for x = 20, 27 do
                map[5][x], map[6][x], map[7][x] = 10, x == 20 and 48 or x == 27 and 50 or 49, x == 20 and 40 or x == 27 and 42 or 41
                if x > 20 and x < 27 then map[25][x] = 45 end
            end
            use(one[1], one[2], one[3], one[4], one[5])
            for x = 20, 27 do
                if map[25][x] == 45 then map[25][x] = 41 end
            end
            check("something beside falling lava")
            for x = 0, WIDTH - 1 do
                local letter = tools.letter({ get = function(i, j) return wmGetTile(nil, i, j) end }, x, 7)
                assert(letter == "." or letter == "W", "level " .. level .. ": a ceiling has changed beside falling lava")
            end
        end
    end
    -- The ground below spikes and lakes stays thick enough to kill when it's dragged, erased, or when a pit is dug under it.
    local pit = names["Lava"] or names["Light spikes"] or names["Toxic waste"] or names["Water"]
    if DEADLY[level] then
        for up = 0, 6 do
            clear()
            use(brushes[1], 10, 20, 40, 27)
            use(pit, 20, 20, 30, 20)
            check("a pit in a rock")
            local _, y1, _, y2 = eraser.pick(nil, 25, 27, 0)
            if y1 == y2 then eraser.reshape(nil, 25, 27, 10, y1 - up, 40, y2 - up, 0) end
            check("the lower edge of a rock with a pit dragged up")
            use(eraser, 24, 27 - up, 26, 27)
            check("a hole under a pit")
        end
        clear()
        use(brushes[1], 10, 18, 40, 32)
        for down = 0, 6 do
            use(pit, 14, 18, 30, 18)
            use(pit, 20, 20 + down, 36, 21 + down)
            check("a pit under another one")
        end
    end
    if names["Grating"] then
        clear()
        use(brushes[1], 10, 20, 40, 32)
        for y = 21, 24 do use(names["Grating"], 25, y) end
        use(names["Toxic waste"], 20, 20, 30, 20)
        check("waste over a grating")
    end
    -- A thin ledge with spikes that ends without a wall, as in original maps, neither holds the rock next to it nor turns into
    -- a thick one.
    if level == 10 then
        clear()
        use(names["Cave"], 6, 5, 40, 30)
        use(names["Rock"], 26, 8, 36, 20)
        for x = 20, 37 do map[20][x] = x == 20 and 213 or x == 37 and 219 or 214 end
        for x = 20, 26 do map[19][x] = x == 20 and 206 or x == 26 and 152 or 144 end
        local ledge = copy()
        for right = -1, 1, 2 do
            move(26, 14, right, 0, "a rock with a thin ledge")
            for x = 21, 25 do
                assert(tools.letter({ get = function(i, j) return wmGetTile(nil, i, j) end }, x + right, 21) == "#" and map[21][x + right] == ledge[21][x],
                    "level 10: something has grown under a thin ledge")
            end
            map = ledge
            ledge = copy()
        end
        size = 1
        use(names["Rock"], 22, 19)
        local _, _, _, bottom = difference(ledge)
        assert(bottom and bottom <= 19, "level 10: something has grown under a thin ledge with a rock on it")
    end
    -- A tree gets shorter when it comes nearer to its ground, when a platform comes down on it, and when its own platform goes up.
    local tree = names["Tree trunk"] or names["Tree"]
    if tree then
        clear()
        use(brushes[1], 8, 30, 44, level == 4 and 30 or 35)
        local ground = copy()
        use(tree, 25, 14, 25, 20)
        move(25, 18, 0, 6, "a tree")
        check("a tree moved down")
        local moved = copy()
        map = ground
        use(tree, 25, 20, 25, 26)
        assert(not difference(moved), "level " .. level .. ": a tree that was moved down isn't like one painted there")
        if level == 4 then
            use(brushes[1], 18, 10, 34, 10)
            move(20, 10, 0, 11, "a platform over a tree")
            check("a platform moved down on a tree")
            assert(map[10][20] == wmEMPTY and map[22][25] ~= wmEMPTY and map[29][25] == moved[29][25],
                "level 4: a tree under a platform hasn't become shorter")
            local over = copy()
            move(20, 20, 0, 5, "a platform that stands on a tree")
            check("a platform moved down along a tree")
            assert(map[20][20] == wmEMPTY and map[24][25] == wmEMPTY and map[25][25] ~= wmEMPTY and map[29][25] == moved[29][25],
                "level 4: a platform hasn't gone down along the tree under it")
            map = over
            use(tree, 30, 14, 30, 19)
            use(brushes[1], 18, 8, 40, 8)
            local old = copy()
            move(20, 20, 0, -6, "a platform with a tree under another one")
            check("a platform with a tree moved up")
            assert(map[14][20] ~= wmEMPTY and map[13][30] ~= wmEMPTY and map[8][30] == old[8][30],
                "level 4: a tree on a platform that went up hasn't become shorter")
        end
    end
    -- Trunks that are made of objects go with the island that they stand on, and their leaves with them.
    if level == 13 then
        clear()
        use(brushes[1], 14, 20, 30, 24)
        local places = { { "LEVEL_TREETRUNKLEFT", 1440, 1240 }, { "LEVEL_TREETRUNKLEFT", 1452, 1140 }, { "LEVEL_PALMLEFT", 1400, 1030 } }
        for _, one in ipairs(places) do wmCreateObject("DoNothingNormal", one[1], one[2], one[3]) end
        local function isThere(right, down)
            local count = 0
            for object in pairs(objects) do
                for _, one in ipairs(places) do
                    if object.imageSet == one[1] and object.x == one[2] + right and object.y == one[3] + down then count = count + 1 end
                end
            end
            return count == #places
        end
        move(20, 22, 5, 3, "an island with a palm")
        assert(isThere(320, 192), "level 13: a palm hasn't gone with its island")
        eraser.reshape(nil, 25, 25, nil, nil, nil, nil, 0)
        assert(next(objects) == nil, "level 13: a palm is left without its island")
    end
    -- A sea goes as a whole, but not when the eraser only slides off a rock.
    if names["Water"] and level == 7 then
        clear()
        use(names["Water"], 10, 30)
        local sea = copy()
        use(brushes[1], 20, 12, 28, 32)
        size = 1
        before = copy()
        for y = 12, 31 do eraser.placed(nil, 28, y) end
        check("the eraser along a rock in the sea")
        assert(map[30][2] == sea[30][2] and map[30][2] ~= wmEMPTY, "level 7: the sea has gone with a rock")
        strokeOfEraser(4, 31, 4, 31)
        assert(map[31][2] == wmEMPTY and map[31][WIDTH - 2] == wmEMPTY, "level 7: a part of the sea is left")
    end

    -- Strokes between a ceiling and a floor.
    local empty, emptyObjects
    local function goTo(old, oldObjects)
        map, objects = old, {}
        map = copy()
        for object in pairs(oldObjects) do objects[object] = true end
    end
    local function beginStrokes()
        clear()
        size = 1
        use(brushes[1], 3, 2, WIDTH - 4, 6)
        use(brushes[1], 3, 28, WIDTH - 4, HEIGHT - 3)
        empty, emptyObjects = map, objects
    end
    -- One stroke builds one thing, which is finished, and a fast mouse builds the same.
    local function testStroke(brush)
        local places, isNearEdge = { random(8, 47), random(8, 27) }, false
        for _ = 1, random(0, 2) do
            local x, y = places[#places - 1], places[#places]
            places[#places + 1], places[#places + 2] = max(4, min(51, x + random(-14, 14))), max(7, min(28, y + random(-8, 8)))
        end
        for i = 1, #places, 2 do isNearEdge = isNearEdge or places[i] < 8 or places[i] > 46 or places[i + 1] < 11 end
        size = random(1, 2)
        local what = ("a stroke of %s from %s, size %d"):format(brush.name, table.concat(places, ", "), size)
        goTo(empty, emptyObjects)
        stroke(brush, places)
        check(what)
        local result, resultObjects = map, objects
        goTo(empty, emptyObjects)
        stroke(brush, places, true)
        assert(not difference(result), "level " .. level .. ", " .. what .. ": a fast mouse builds something else")
        -- The same stroke again changes nothing when the thing is where it began. What goes with the mouse is in the end where a click
        -- puts it. Rocks may get a better shape, and next to the ceiling and to the ends of the floor there can be more room after the
        -- first one. On level 8 there's room for one more crate on the first one, and for another post in the water around a post.
        local isMoved = brush.drag == "move"
        goTo(empty, emptyObjects)
        use(brush, places[isMoved and #places - 1 or 1], places[isMoved and #places or 2])
        if isNearEdge or not difference(empty) or isMoved and difference(result) or brush.drag == "paint" or brush.name == "Crate"
            or brush.name == "Post" then
            return
        end
        goTo(result, resultObjects)
        stroke(brush, places)
        assert(not difference(result), "level " .. level .. ", " .. what .. ": the same one again has changed something")
    end
    -- A stroke that begins at the end of a thing makes it longer, as if all of it were one stroke.
    local function testLonger(brush)
        local isHouse = brush.name:lower():find("house") or brush.name:find("tower") or brush.name == "Hut"
        -- Bushes are always in pairs, so they may be longer.
        if brush.drag == "move" or brush.drag == "column" or isHouse or brush.name == "Bushes" then return end
        local side = random(1, 2) == 1 and 1 or -1
        local first, y = side > 0 and random(8, 20) or random(35, 47), random(12, 27)
        local middle = first + side * random(6, 12) -- nothing is shorter than 7 tiles
        local last = middle + side * random(3, 12)
        size = random(1, 2)
        -- Tiles can look different, but they have to be of the same kinds.
        local function kinds()
            local own, list = tools.open(nil), {}
            local at = tools.reader(own)
            for row = 0, HEIGHT - 1 do
                for x = 0, WIDTH - 1 do list[#list + 1] = tools.letter(own, x, row) .. at(x, row) end
                list[#list + 1] = "\n"
            end
            local all = table.concat(list)
            return brush.name == "Water" and level == 13 and all:gsub("[LBMSs]", ".") or all -- without bushes
        end
        local what = ("strokes of %s from %d to %d and on to %d, row %d, size %d"):format(brush.name, first, middle, last, y, size)
        goTo(empty, emptyObjects)
        stroke(brush, { first, y, last, y })
        local whole = kinds()
        goTo(empty, emptyObjects)
        stroke(brush, { first, y, middle, y })
        stroke(brush, { middle + (random(1, 2) == 1 and side or 0), y, last, y })
        check(what)
        assert(kinds() == whole, "level " .. level .. ", " .. what .. ": not the same as in one stroke")
    end
    -- A stroke near a thing of the same kind goes on with it or builds another one, and then the same stroke again changes nothing.
    -- Where nothing was possible when the button went down, there can be room afterwards. A pool or a sewer that another one was in the
    -- way of can get nearer to it.
    local function testBeside(brush)
        if brush.drag == "paint" or brush.name == "Crate" or brush.name == "Post" or brush.name == "Water" or brush.name:find("^Sewer") then
            return
        end
        local x, y = random(20, 34), random(12, 22)
        local first = { x, y, x + random(0, 5), y + random(0, 6) }
        local places = { x + random(-9, 9), y + random(-3, 3) }
        places[3], places[4] = places[1] + random(-5, 5), places[2] + random(0, 5)
        -- Or it goes from one side of the other one to the opposite one, and makes it longer at both ends.
        local way = random(0, 3)
        if way == 2 then places = { x - random(1, 4), y + random(-1, 2), first[3] + random(1, 4), y + random(-1, 2) } end
        if way == 3 then places = { x + random(-1, 1), y - random(1, 5), x + random(-1, 1), first[4] + random(1, 5) } end
        if way > 1 and random(0, 1) == 1 then places = { places[3], places[4], places[1], places[2] } end
        size = 1
        goTo(empty, emptyObjects)
        stroke(brush, first)
        local old, oldObjects = map, objects
        goTo(old, oldObjects)
        use(brush, places[1], places[2])
        local isPossible = difference(old)
        goTo(old, oldObjects)
        stroke(brush, places)
        local what = ("a stroke of %s from %s after one from %s"):format(brush.name, table.concat(places, ", "), table.concat(first, ", "))
        check(what)
        local result, resultObjects = map, objects
        goTo(result, resultObjects)
        stroke(brush, places)
        assert(not isPossible or not difference(result), "level " .. level .. ", " .. what .. ": the same one again has changed something")
    end
    beginStrokes()
    -- On a plane that repeats the mouse comes from one side to the other, and there another thing begins.
    if level == 1 then
        use(names["Platform"], WIDTH - 8, 18)
        for i = WIDTH - 7, WIDTH - 1 do names["Platform"].placed(nil, i + 0.0, 18.0) end
        for i = 0, 6 do names["Platform"].placed(nil, i + 0.0, 18.0) end
        check("a platform over the seam")
        for _, i in ipairs({ 1, 5, 20, WIDTH - 20, WIDTH - 6, WIDTH - 2 }) do
            assert((map[18][i] ~= wmEMPTY) == (i < 7 or i > WIDTH - 9), "level 1: a stroke over the seam has gone back through the map")
        end
    end
    for _, brush in ipairs(brushes) do
        for _ = 1, brush.eraser and 0 or ceil(STEPS / 60) do
            testStroke(brush)
            testLonger(brush)
            testBeside(brush)
        end
    end

    for step = 0, STEPS - 1 do
        if step % 30 == 0 then
            clear()
            size = 1
            local ground = brushes[1]
            use(ground, 3, HEIGHT - 11, WIDTH - 4, HEIGHT - 3)
            check(ground.name)
        end
        local brush = brushes[step % 2 == 0 and floor(step / 2) % #brushes + 1 or random(1, #brushes)]
        local x, y, old, what = random(0, WIDTH - 1), random(0, HEIGHT - 1), copy(), nil
        local isArea, removing = random(1, 5) <= 2, not brush.eraser and random(1, 8) == 1
        local x2, y2 = isArea and min(WIDTH - 1, x + random(0, 18)), isArea and min(HEIGHT - 1, y + random(0, 13))
        local route
        size = random(1, 3)
        if random(1, 4) == 1 then
            -- The button stays down on the way from there.
            local places, oldObjects = { x, y }, objects
            for _ = 1, random(1, 2) do
                local lastX, lastY = places[#places - 1], places[#places]
                places[#places + 1] = max(0, min(WIDTH - 1, lastX + random(-14, 14)))
                places[#places + 1] = max(0, min(HEIGHT - 1, lastY + random(-10, 10)))
            end
            isArea, removing, x2, y2, route = false, false, nil, nil, table.concat(places, ", ")
            goTo(old, oldObjects)
            stroke(brush, places)
            local result, resultObjects = map, objects
            goTo(old, oldObjects)
            stroke(brush, places, true)
            assert(not difference(result), ("level %d, a stroke of %s from %s, size %d: a fast mouse builds something else"):format(level,
                brush.name, route, size))
            map, objects = result, resultObjects
        elseif brush.eraser then
            erase(x, y, x2 or nil, y2 or nil)
        else
            useTwice(brush, x, y, x2 or nil, y2 or nil, removing)
        end
        local left, top, right, bottom = difference(old)
        if left then
            used[brush.name] = true
            what = ("%s%s at %s%s, size %d"):format(removing and "removing " or "", brush.name, route or x .. ", " .. y,
                isArea and (" to %d, %d"):format(x2, y2) or "", size)
            check(what)
            -- Something of what has been built is moved, stretched or removed.
            local reshaped = reshape(random(left, right), random(top, bottom))
            if reshaped then check(what .. ", " .. reshaped) end
        end
    end
    return used
end

local count = 0
for number = 1, 14 do
    if not ONLY or ONLY == number then
        level, loaded, where, state, size = number, {}, EVERYWHERE, SEED * 7919 + number, 1
        testLevel()
        count = count + 1
    end
end
assert(ONLY or rides > 0, "no coin went along")
print(("brushes of Claw: ok on %d levels, %d coins went along, %s"):format(count, rides, _VERSION))
