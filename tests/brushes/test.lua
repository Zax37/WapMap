-- Runs all brushes of Claw without the editor: lua tests/brushes/test.lua res/copy
local root = assert(arg[1], "path of res/copy expected")

wmEMPTY, wmFILLED, wmOUTOFBOUND, wmDropDown, wmSlider = -2, -1, -3, 3, 4
local WIDTH, HEIGHT = 24, 18
local unpack = table.unpack or unpack
local map, objects, known, size

function wmGetTile(_, x, y) return map[y] and map[y][x] or wmOUTOFBOUND end
function wmPlaceTile(_, x, y, tile)
    assert(map[y] and map[y][x], "a tile outside the map")
    assert(tile == wmEMPTY or known[tile], "unknown tile " .. tile)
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
function wmGetObjectLogic(object) return object.logic end
function wmGetObjectImageSet(object) return object.imageSet end
function wmDeleteObject(object) objects[object] = nil end
function wmCreateObject(logic, imageSet, x, y) objects[{ logic = logic, imageSet = imageSet, x = x, y = y }] = true end

local loaded = {}
function include(name)
    if loaded[name] == nil then
        local path = root .. "/games/claw/brushes/" .. name .. ".lua"
        local file = io.open(path)
        if not file and name:match("shapes$") then return end
        if file then file:close() else path = root .. "/brush/lib/" .. name .. ".lua" end
        loaded[name] = dofile(path)
    end
    return loaded[name]
end

local function clear()
    map, objects = {}, {}
    for y = 0, HEIGHT - 1 do
        map[y] = {}
        for x = 0, WIDTH - 1 do map[y][x] = wmEMPTY end
    end
end

local function rectangle(brush, x1, y1, x2, y2)
    for y = y1, y2 do
        for x = x1, x2 do brush.placed(nil, x, y) end
    end
end

local function text()
    local rows = {}
    for y = 0, HEIGHT - 1 do rows[y + 1] = table.concat(map[y], " ", 0, WIDTH - 1) end
    return table.concat(rows, "\n")
end

-- Neighbours that aren't next to each other anywhere in the original map.
local function strange(tiles)
    local function has(list, a, b)
        for i = 1, #(list[a] or {}), 2 do
            if list[a][i] == b then return true end
        end
        return a == wmEMPTY and b == wmEMPTY
    end
    local count = 0
    for y = 0, HEIGHT - 2 do
        for x = 0, WIDTH - 2 do
            if not has(tiles.right, map[y][x], map[y][x + 1]) then count = count + 1 end
            if not has(tiles.below, map[y][x], map[y + 1][x]) then count = count + 1 end
        end
    end
    return count
end

-- The first brush of these levels has edges for every side of a rectangle.
local complete = { [1] = true, [2] = true, [3] = true, [10] = true, [14] = true }

-- Only levels that are still drawn by oldBrushes.lua.
for _, level in ipairs({ 2, 4, 6, 8 }) do
    local brushes, tiles = include("level" .. level), include("level" .. level .. "tiles")
    known, size = {}, 1
    local kinds = { [wmEMPTY] = "empty" }
    for kind, list in pairs(tiles.kinds) do
        for _, tile in ipairs(list) do known[tile], kinds[tile] = true, kind end
    end
    local names = {}
    for _, brush in ipairs(brushes) do
        local where = "level " .. level .. ", " .. brush.name
        assert(brush.name_PL and known[brush.icon], where .. ": no Polish name or icon")
        assert(not names[brush.name], where .. ": used twice")
        names[brush.name] = brush
        for n = 1, brush.settings and 10 or 1, 9 do
            size = n
            if brush.settings then brush.settings() end
            clear()
            local ok, message = pcall(function()
                rectangle(brush, 0, 0, 1, 0) -- corners of the map
                rectangle(brush, WIDTH - 1, HEIGHT - 1, WIDTH - 1, HEIGHT - 1)
                rectangle(brush, 8, 8, 10, 9)
            end)
            assert(ok, where .. ": " .. tostring(message))
        end
        -- The same place on the same map has to look the same, or the preview would lie.
        size = 1
        clear()
        rectangle(brush, 8, 8, 10, 9)
        local first = text()
        clear()
        rectangle(brush, 8, 8, 10, 9)
        assert(first == text(), where .. ": a different result the second time")
    end

    -- Removing where nothing is changes nothing, and removing everything leaves nothing.
    if names.Remove then
        for n = 1, 5 do
            size = n
            clear()
            local nothing = text()
            names.Remove.placed(nil, 12, 9)
            assert(text() == nothing, "level " .. level .. ": removing nothing added tiles, size " .. n)
        end
    end

    -- Painted tile by tile, in both directions, on an empty map and inside of the first brush: all of it has to stay.
    size = 1
    for _, brush in ipairs(brushes) do
        if brush.settings then
            brush.settings()
            local painted = {}
            for _, background in ipairs({ false, true }) do
                for _, way in ipairs({ 1, -1 }) do
                    clear()
                    if background then
                        size = 3
                        for y = 4, 14, 3 do
                            for x = 5, 17, 3 do brushes[1].placed(nil, x, y) end
                        end
                        size = 1
                    end
                    for i = 0, 14 do
                        local n = way == 1 and i or 14 - i
                        local x, y = 8 + n % 5, 7 + math.floor(n / 5)
                        brush.placed(nil, x, y)
                        painted[kinds[map[y][x]]] = true
                    end
                    for i = 0, 14 do
                        local tile = map[7 + math.floor(i / 5)][8 + i % 5]
                        assert(painted[kinds[tile]], ("level %d, %s: %d instead of what was painted"):format(level, brush.name, tile))
                    end
                end
            end
        end
    end

    -- A shape looks the same no matter in what order it was painted.
    local shapes = {
        { "######", "######", "######" }, { "#.....", "##....", "###...", "####.." }, { "..##", ".###", "###.", "##.." },
        { "#", "#", "#", "#" }, { "#######" }, { "####", "#..#", "#..#", "####" }, { "##.##", "##.##" }, { "#..#", ".##.", "#..#" },
    }
    size = 1
    for number, brush in ipairs(brushes) do
        if brush.settings and brush.name ~= "Remove" and include("level" .. level .. "shapes") then
            for i, shape in ipairs(shapes) do
                local cells, first = {}, nil
                for y, row in ipairs(shape) do
                    for x = 1, #row do
                        if row:sub(x, x) == "#" then cells[#cells + 1] = { x + 7, y + 6 } end
                    end
                end
                for step = 1, #cells do
                    if step == 1 or step == 5 or step == #cells - 1 then
                        clear()
                        local n = 0
                        local done = {}
                        for _ = 1, #cells do
                            while done[n % #cells + 1] do n = n + 1 end
                            local cell = cells[n % #cells + 1]
                            done[n % #cells + 1] = true
                            brush.placed(nil, cell[1], cell[2])
                            n = n + step
                        end
                        first = first or text()
                        assert(text() == first, ("level %d, %s: shape %d depends on the order"):format(level, brush.name, i))
                    end
                end
            end
        end
    end

    -- Removing empties what was chosen, never adds anything where it was empty, and doesn't reach far.
    if names.Remove then
        for number, brush in ipairs(brushes) do
            if brush ~= names.Remove then
                clear()
                size = 3
                for x = 4, 19, 3 do brushes[1].placed(nil, x, 12) end
                size = 1
                rectangle(brush, 8, 7, 12, 11)
                for i = 0, 11 do
                    size = i % 3 + 1
                    local x, y = 4 + (i * 7) % 16, 4 + (i * 5) % 10
                    local before = {}
                    for j = 0, HEIGHT - 1 do before[j] = {} for k = 0, WIDTH - 1 do before[j][k] = map[j][k] end end
                    names.Remove.placed(nil, x, y)
                    local left, top = x - math.floor((size - 1) / 2), y - math.floor((size - 1) / 2)
                    local where = ("level %d, removing %s at %d, %d"):format(level, brush.name, x, y)
                    for j = 0, HEIGHT - 1 do
                        for k = 0, WIDTH - 1 do
                            local inside = k >= left and k < left + size and j >= top and j < top + size
                            assert(not inside or map[j][k] == wmEMPTY or level == 4, where .. ": something is left")
                            assert(before[j][k] ~= wmEMPTY or map[j][k] == wmEMPTY, where .. ": something was added")
                            assert(before[j][k] == map[j][k] or k >= left - 5 and k < left + size + 5 and j >= top - 5
                                and j < top + size + 5, where .. ": a change far away")
                        end
                    end
                end
            end
        end
    end

    -- Things painted inside of a rock or a wall don't make holes around them.
    local material
    for _, brush in ipairs(brushes) do
        if brush.settings and brush.name ~= "Remove" then material = material or brush end
    end
    for _, brush in ipairs(brushes) do
        if material and not brush.settings and not brush.step then
            clear()
            size = 5
            for y = 2, WIDTH, 5 do
                for x = 2, WIDTH, 5 do
                    if map[y] and map[y][x] then material.placed(nil, x, y) end
                end
            end
            size = 1
            local before = {}
            for y = 0, HEIGHT - 1 do before[y] = { [0] = map[y][0], unpack(map[y]) } end
            for x = 8, 12 do brush.placed(nil, x, 9) end
            for y = 0, HEIGHT - 1 do
                for x = 0, WIDTH - 1 do
                    assert(map[y][x] ~= wmEMPTY or before[y][x] == wmEMPTY or y >= 9 and x >= 8,
                        ("level %d, %s: a hole at %d, %d"):format(level, brush.name, x, y))
                end
            end
        end
    end

    -- A block with a hole. Nothing inside may disappear, and the hole has to stay empty.
    clear()
    rectangle(brushes[1], 4, 4, 18, 13)
    if level ~= 4 and level ~= 8 and level ~= 9 then
        for y = 4, 13 do
            for x = 4, 18 do assert(map[y][x] ~= wmEMPTY, "level " .. level .. ": a hole in a block") end
        end
        if complete[level] then
            assert(strange(tiles) == 0, "level " .. level .. ": " .. strange(tiles) .. " strange neighbours")
        end
        local remove = names.Remove
        if remove then
            remove.placed(nil, 10, 8)
            assert(map[8][10] == wmEMPTY, "level " .. level .. ": the hole didn't stay")
        end
    end
end

-- Tar has its surface, and only one.
known = {}
for _, list in pairs(include("level2tiles").kinds) do
    for _, tile in ipairs(list) do known[tile] = true end
end
clear()
local byName = {}
for _, brush in ipairs(include("level2")) do byName[brush.name] = brush end
rectangle(byName.Palisade, 3, 3, 16, 12)
rectangle(byName.Floor, 4, 7, 15, 7)
rectangle(byName["Tar pit"], 7, 7, 11, 7)
rectangle(byName["Tar pit"], 7, 7, 11, 7)
local surfaces = {}
for object in pairs(objects) do
    surfaces[object.imageSet] = (surfaces[object.imageSet] or 0) + 1
end
assert(surfaces.LEVEL_GOOLEFT == 1 and surfaces.LEVEL_GOOCENTER == 3 and surfaces.LEVEL_GOORIGHT == 1, "surface of tar")

print("brushes: ok, " .. _VERSION)
