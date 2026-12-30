-- Turns the description of a level into brushes of the editor. See brush/README.md.

local autotile = include("autotile")
local material = include("material")

local KEEP = -9 -- a place in a stamp that leaves what's on the map
local SIZES = 5

local function toSet(list, groups)
    local result = {}
    for _, tile in ipairs(autotile.expand(list, groups)) do result[tile] = true end
    return result
end

local function toList(value)
    return type(value) == "table" and value or { value }
end

-- Keeps objects that belong to tiles, such as the surface of tar over a pit, in step with the tiles.
local function updateObjects(objects, get, x1, y1, x2, y2)
    for y = y1, y2 do
        for x = x1, x2 do
            local imageSet = objects.imageSets[get(x, y)]
            local objectX, objectY = x * 64 + objects.x, y * 64 + objects.y
            local present
            local found = wmGetObjectsInArea(objectX - 1, objectY - 1, objectX + 1, objectY + 1)
            for _, object in pairs(found or {}) do
                if wmGetObjectLogic(object) == objects.logic then
                    if imageSet and not present and wmGetObjectImageSet(object) == imageSet then
                        present = true
                    else
                        wmDeleteObject(object)
                    end
                end
            end
            if imageSet and not present then
                wmCreateObject(objects.logic, imageSet, objectX, objectY, objects.z)
            end
        end
    end
end

return function(level)
    local model, materials
    local keep = {} -- what brushes paint, as opposed to what they add around
    local groups = level.groups or {}
    local stamps = level.tiles.stamps or {}
    local result = {}

    -- Things painted on a rock or a wall don't make holes in it, and things in the air don't add any rock around them,
    -- unless they are a part of a wall, like a window that uses only tiles of the wall.
    local function stays(here, tile, use)
        if here == wmEMPTY and materials.edges[tile] then
            for other in pairs(use) do
                if not materials.edges[other] then return true end
            end
            return false
        end
        return materials.class[here] and materials.class[tile] ~= materials.class[here]
    end

    for _, brush in ipairs(level.brushes) do
        local entry = { name = brush.name, name_PL = brush.name_PL, icon = brush.icon, layer = level.layer or "ACTION" }

        if brush.stamp then
            local rows = type(brush.stamp) == "string" and stamps[brush.stamp] or brush.stamp
            if type(rows) ~= "table" then error("unknown stamp: " .. tostring(brush.stamp)) end
            -- The middle of the bottom row is under the cursor, because most of them stand on something.
            local left = math.floor((#rows[1] - 1) / 2)
            local up = brush.hangs and 0 or #rows - 1
            entry.step = { #rows[1], #rows } -- so that dragging puts them side by side
            function entry.placed(plane, x, y)
                for j, row in ipairs(rows) do
                    for i, tile in ipairs(row) do
                        local tileX, tileY = x - left + i - 1, y - up + j - 1
                        if tile ~= KEEP and wmGetTile(plane, tileX, tileY) ~= wmOUTOFBOUND then
                            wmPlaceTile(plane, tileX, tileY, tile)
                        end
                    end
                end
            end
        else
            local shape, own = {}, {}
            for j, row in ipairs(brush.shape or { { brush.paint } }) do
                shape[j] = {}
                for i, tiles in ipairs(row) do
                    shape[j][i] = toSet(toList(tiles), groups)
                    for tile in pairs(shape[j][i]) do keep[tile], own[tile] = true, true end
                end
            end
            local use = toSet(brush.use, groups)
            local reach = brush.reach or 2
            if type(reach) == "number" then reach = { reach, reach, reach, reach } end
            local size

            if brush.sizes then
                function entry.settings()
                    size = wmAddSetting(wmDropDown, wmGetLangCode() == "PL" and "Rozmiar" or "Size")
                    for n = 1, SIZES do wmAddDropDownOption(size, n .. " x " .. n) end
                end
            end

            function entry.placed(plane, x, y)
                if not model then
                    model = autotile.learn(level.tiles)
                    model.keep = keep
                end
                local cache = {}
                local function get(tileX, tileY)
                    local key = tileY * 65536 + tileX
                    if not cache[key] then cache[key] = wmGetTile(plane, tileX, tileY) end
                    return cache[key]
                end
                local n = size and math.max(0, wmGetSettingValue(size)) + 1 or 1
                x, y = x - math.floor((n - 1) / 2), y - math.floor((n - 1) / 2)
                local width, height = n * #shape[1], n * #shape
                local fixed, something = {}, false
                for j = 0, height - 1 do
                    for i = 0, width - 1 do
                        if get(x + i, y + j) ~= wmOUTOFBOUND then
                            something = something or get(x + i, y + j) ~= wmEMPTY
                            fixed[(y + j) * 65536 + x + i] = shape[j % #shape + 1][i % #shape[1] + 1]
                        end
                    end
                end
                if own[wmEMPTY] and not something then return end -- nothing to remove
                local function apply(changes)
                    for _, change in ipairs(changes) do
                        cache[change[2] * 65536 + change[1]] = change[3]
                    end
                end
                if level.shapes and not materials then materials = material.learn(level) end
                if own[wmEMPTY] then
                    local cells, others = {}, nil
                    for key in pairs(fixed) do
                        local cell = { key % 65536, math.floor(key / 65536) }
                        local tile = get(cell[1], cell[2])
                        if materials then cells[key] = cell end
                        if tile ~= wmEMPTY and not (materials and (materials.class[tile] or materials.edges[tile])) then
                            others = others or {}
                            others[key] = fixed[key]
                        end
                    end
                    if others then
                        -- What isn't a material, for example a plank, gets a new end. Nothing appears where it was empty.
                        local ends = {}
                        for tile in pairs(use) do
                            if not (materials and (materials.class[tile] or materials.edges[tile])) then ends[tile] = true end
                        end
                        for _, change in ipairs(autotile.solve(model, get, others, ends, reach, n > 1, own)) do
                            if get(change[1], change[2]) ~= wmEMPTY then apply({ change }) end
                        end
                    end
                    if materials then apply(material.paint(materials, get, cells, 0)) end
                elseif brush.sizes and materials then
                    local cells = {}
                    for key in pairs(fixed) do cells[key] = { key % 65536, math.floor(key / 65536) } end
                    apply(material.paint(materials, get, cells, materials.of[brush]))
                else
                    apply(autotile.solve(model, get, fixed, use, reach, n > 1, own, materials and stays))
                end
                for key, tile in pairs(cache) do
                    local tileX, tileY = key % 65536, math.floor(key / 65536)
                    if tile ~= wmOUTOFBOUND and tile ~= wmGetTile(plane, tileX, tileY) then
                        wmPlaceTile(plane, tileX, tileY, tile)
                    end
                end
                if level.objects then
                    updateObjects(level.objects, get, x - reach[1], y - reach[2], x + width - 1 + reach[3],
                        y + height - 1 + reach[4])
                end
            end
        end
        result[#result + 1] = entry
    end
    return result
end
