-- Uses all brushes of Lomax at random places. After each step the map has to be made only of pieces that follow each other and of
-- things that fit on them, with both ends everywhere.
--
--     lua tests/brushes/lomax.lua res/copy [tile set] [seed] [steps]
local root = assert(arg[1], "path of res/copy expected")
local ONLY, SEED, STEPS = arg[2], tonumber(arg[3]) or 1, tonumber(arg[4]) or 60
local SETS = { "village-tiles-1", "ed-tiles-1", "bonus-tiles-1", "medieval-tiles-1", "haunted-tiles-1", "west-tiles-1" }

wmEMPTY, wmFILLED, wmOUTOFBOUND, wmDropDown, wmSlider = -2, -1, -3, 3, 5
local WIDTH, HEIGHT = 90, 44
local floor, min, max = math.floor, math.min, math.max
local map, before, loaded, size, where, pieces, level

-- The same numbers in every version of Lua.
local state
local function random(from, to)
    state = (state * 16807) % 2147483647
    return from + floor(state / 7) % (to - from + 1)
end

function wmGetTile(_, x, y) return map[y] and map[y][x] or wmOUTOFBOUND end
function wmGetTileBefore(_, x, y) return before[y] and before[y][x] or wmOUTOFBOUND end
function wmGetPaintOn() return where end
function wmPlaceTile(_, x, y, tile)
    assert(map[y] and map[y][x], "a tile outside the map")
    assert(type(tile) == "number" and tile >= wmEMPTY and tile ~= wmFILLED, "not a tile: " .. tostring(tile))
    map[y][x] = tile
end
function wmGetLangCode() return "EN" end
function wmAddSetting() return "size" end
function wmGetSettingValue() return size end

function include(name)
    if loaded[name] == nil then
        local path = root .. "/games/lomax/brushes/" .. name .. ".lua"
        local file = io.open(path)
        if file then file:close() else path = root .. "/brush/lib/" .. name .. ".lua" end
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

-- Is everything on the map something whole?
local function check()
    local s = pieces.open(0)
    s.look(0, 0, WIDTH - 1, HEIGHT - 1)
    local cells = pieces.draw(s, s.chains, s.things, true)
    for y = 0, HEIGHT - 1 do
        for x = 0, WIDTH - 1 do
            local wanted = cells[(y + 16) * 65536 + x + 16] or wmEMPTY
            if picture(map[y][x]) ~= picture(wanted) then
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

local uses, changed = 0, 0
local function use(brush, points, removing, area)
    before = copy()
    local text = string.format("%s%s", removing and "right button, " or "", brush.name)
    local ok, message = pcall(function()
        if area then
            brush.placed(0, area[1], area[2], area[3], area[4], removing)
            text = string.format("%s, area %d,%d - %d,%d", text, area[1], area[2], area[3], area[4])
        else
            local lastX, lastY
            for _, point in ipairs(points) do
                local far = lastX and max(math.abs(point[1] - lastX), math.abs(point[2] - lastY)) or 1
                for i = 1, far do
                    local x = floor((lastX or point[1]) + (point[1] - (lastX or point[1])) * i / far + 0.5)
                    local y = floor((lastY or point[2]) + (point[2] - (lastY or point[2])) * i / far + 0.5)
                    brush.placed(0, x, y, nil, nil, removing)
                end
                lastX, lastY = point[1], point[2]
                text = text .. string.format(" %d,%d", lastX, lastY)
            end
        end
    end)
    uses = uses + 1
    local isChanged = false
    for y = 0, HEIGHT - 1 do for x = 0, WIDTH - 1 do isChanged = isChanged or map[y][x] ~= before[y][x] end end
    if isChanged then changed = changed + 1 end
    local problem = not ok and message or check()
    return problem and string.format("%s (size %d, where %d): %s", text, size, where, problem), isChanged
end

local failed = 0
for _, name in ipairs(SETS) do
    if not ONLY or name:find(ONLY, 1, true) then
        for _, empty in ipairs({ false, true }) do
            loaded, map, size, where = {}, nil, 1, 0
            map = copy()
            state = SEED * 7919 + #name + (empty and 1 or 0)
            random(1, 2)
            local brushes = include(name)
            for _, brush in ipairs(brushes) do if brush.settings then brush.settings() end end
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
print(string.format("ok, %d of %d uses changed something", changed, uses))
