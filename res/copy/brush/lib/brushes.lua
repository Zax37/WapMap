-- Turns the description of a level into brushes of the editor. See brush/README.md.

local autotile = include("autotile")
local material = include("material")

local KEEP = -9 -- a place in a stamp that leaves what's on the map
local SIZES = 5
local PIECE = SIZES -- how many times a brush is used at once in a large area
local EVERYWHERE, ON_EMPTY, ON_TILES = 0, 1, 2 -- what wmGetPaintOn returns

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

    -- Edges that a material draws around itself; they follow it, so they aren't in its way.
    local function isEdge(tile)
        return materials and materials.edges[tile] and not materials.class[tile]
    end

    -- Tiles from the inside of a rock or a wall.
    local inside
    local function isInside(tile)
        if not materials then return false end
        if not inside then
            inside = {}
            for _, list in ipairs(materials.inside) do
                for _, other in ipairs(list) do inside[other] = true end
            end
        end
        return inside[tile]
    end

    local remover -- the brush that removes things, its edges are used by the right button as well
    for _, brush in ipairs(level.brushes) do
        if brush.paint == wmEMPTY then remover = brush end
    end

    -- What's on the map, with changes that aren't placed yet.
    local function open(plane)
        local map = { cache = {} }
        function map.get(x, y)
            local key = y * 65536 + x
            if not map.cache[key] then map.cache[key] = wmGetTile(plane, x, y) end
            return map.cache[key]
        end
        function map.apply(changes)
            for _, change in ipairs(changes) do map.cache[change[2] * 65536 + change[1]] = change[3] end
        end
        function map.place()
            for key, tile in pairs(map.cache) do
                local x, y = key % 65536, math.floor(key / 65536)
                if tile ~= wmOUTOFBOUND and tile ~= wmGetTile(plane, x, y) then wmPlaceTile(plane, x, y, tile) end
            end
        end
        return map
    end

    local function learn()
        if model then return end
        model = autotile.learn(level.tiles)
        model.keep = keep
        if level.shapes then materials = material.learn(level) end
    end

    local function objectsAround(map, cells, reach)
        if not level.objects then return end
        local x1, y1, x2, y2
        for key in pairs(cells) do
            local x, y = key % 65536, math.floor(key / 65536)
            x1, y1 = math.min(x1 or x, x), math.min(y1 or y, y)
            x2, y2 = math.max(x2 or x, x), math.max(y2 or y, y)
        end
        if x1 then
            updateObjects(level.objects, map.get, x1 - reach[1], y1 - reach[2], x2 + reach[3], y2 + reach[4])
        end
    end

    -- Empties tiles, the keys of `fixed`, and finishes what's left around them. With `edges` a wall behind a door gets its
    -- edges where the door was.
    local function remove(map, fixed, use, reach, loose, edges)
        local get = map.get
        local cells, others = {}, nil
        for key in pairs(fixed) do
            local cell = { key % 65536, math.floor(key / 65536) }
            local tile = get(cell[1], cell[2])
            if materials then cells[key] = cell end
            cell.edges = edges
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
            for _, change in ipairs(autotile.solve(model, get, others, ends, reach, loose, { [wmEMPTY] = true })) do
                if get(change[1], change[2]) ~= wmEMPTY then map.apply({ change }) end
            end
        end
        for key in pairs(others or {}) do map.cache[key] = wmEMPTY end
        if materials then map.apply(material.paint(materials, get, cells, 0)) end
    end

    for _, brush in ipairs(level.brushes) do
        local entry = { name = brush.name, name_PL = brush.name_PL, icon = brush.icon, layer = level.layer or "ACTION" }
        local isStamp, removes = brush.stamp ~= nil, brush.paint == wmEMPTY
        local rows = brush.stamp or brush.shape or { { brush.paint } }
        if type(rows) == "string" then rows = stamps[rows] end
        if type(rows) ~= "table" then error("unknown stamp: " .. tostring(brush.stamp)) end

        -- What the brush places at once: sets of tiles, or nothing where the map stays as it is.
        local shape, own = {}, {}
        for j, row in ipairs(rows) do
            shape[j] = {}
            for i, tiles in ipairs(row) do
                if tiles ~= KEEP then
                    shape[j][i] = toSet(toList(tiles), groups)
                    for tile in pairs(shape[j][i]) do
                        own[tile] = true
                        if not isStamp then keep[tile] = true end
                    end
                end
            end
        end
        local unitWidth, unitHeight = #rows[1], #rows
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
        if isStamp then entry.step = { unitWidth, unitHeight } end -- so that dragging puts them side by side

        -- May the brush paint here? A door that doesn't fit whole isn't painted at all.
        local function allowed(plane, get, left, top)
            local where = not removes and wmGetPaintOn and wmGetPaintOn() or EVERYWHERE
            if where == EVERYWHERE then return true end
            for j = 1, unitHeight do
                for i = 1, unitWidth do
                    local x, y = left + i - 1, top + j - 1
                    if shape[j][i] and get(x, y) ~= wmOUTOFBOUND then
                        local tile = wmGetTileBefore(plane, x, y)
                        local empty = tile == wmEMPTY or brush.sizes and isEdge(tile)
                        if (where == ON_EMPTY) ~= (empty and true or false) then return false end
                    end
                end
            end
            return true
        end

        -- The right button takes away what this brush paints: all of a door, wherever it was clicked, but not a wall
        -- around it.
        local function find(get, x, y, fixed)
            local tile = get(x, y)
            if tile == wmEMPTY or tile == wmOUTOFBOUND or fixed[y * 65536 + x] then return end
            local function matches(left, top)
                for j = 1, unitHeight do
                    for i = 1, unitWidth do
                        local there = shape[j][i] and get(left + i - 1, top + j - 1)
                        if there and there ~= wmOUTOFBOUND and not shape[j][i][there] then return false end
                    end
                end
                return true
            end
            for j = 1, unitHeight do
                for i = 1, unitWidth do
                    if own[tile] and shape[j][i] and shape[j][i][tile] and matches(x - i + 1, y - j + 1) then
                        for n = 1, unitHeight do
                            for m = 1, unitWidth do
                                if shape[n][m] and get(x - i + m, y - j + n) ~= wmOUTOFBOUND then
                                    fixed[(y - j + n) * 65536 + x - i + m] = { [wmEMPTY] = true }
                                end
                            end
                        end
                        return
                    end
                end
            end
            local mine
            local number = materials and materials.of[brush]
            if number then
                mine = materials.class[tile] == number or isEdge(tile) and materials.own[number][tile]
            elseif own[tile] then
                mine = not isInside(tile)
            else
                mine = use[tile] and not keep[tile] and not isInside(tile) and not (materials and materials.edges[tile])
            end
            if mine then fixed[y * 65536 + x] = { [wmEMPTY] = true } end
        end

        -- Ends that this brush took from a wall, such as tips of a post, go together with what they finished.
        local function findEnds(get, fixed)
            local list = {}
            for key in pairs(fixed) do list[#list + 1] = key end
            while list[1] do
                local key = table.remove(list)
                for i = 0, 8 do
                    local x, y = key % 65536 + i % 3 - 1, math.floor(key / 65536) + math.floor(i / 3) - 1
                    local tile, near = get(x, y), y * 65536 + x
                    if not fixed[near] and use[tile] and isEdge(tile) then
                        local needed = false
                        for j = 0, 8 do
                            local otherX, otherY = x + j % 3 - 1, y + math.floor(j / 3) - 1
                            local other = get(otherX, otherY)
                            needed = needed or (materials.class[other] or own[other]) and not fixed[otherY * 65536 + otherX]
                        end
                        if not needed then
                            fixed[near] = { [wmEMPTY] = true }
                            list[#list + 1] = near
                        end
                    end
                end
            end
        end

        -- With x2 and y2 fills an area, otherwise paints under the cursor. See brush/README.md.
        function entry.placed(plane, x, y, x2, y2, removing)
            learn()
            local map = open(plane)
            local get = map.get
            local n = not x2 and size and math.max(0, wmGetSettingValue(size)) + 1 or 1
            local columns, lines
            if x2 then
                columns = math.max(1, math.floor((x2 - x + 1) / unitWidth))
                lines = math.max(1, math.floor((y2 - y + 1) / unitHeight))
                if isStamp and not brush.hangs then y = y2 + 1 - lines * unitHeight end
            else
                columns, lines = n, n
                if isStamp then
                    if not removing then
                        -- The middle of the bottom row is under the cursor, because most of them stand on something.
                        x = x - math.floor((unitWidth - 1) / 2)
                        y = y - (brush.hangs and 0 or unitHeight - 1)
                    end
                else
                    x, y = x - math.floor((n - 1) / 2), y - math.floor((n - 1) / 2)
                end
            end
            local fixed = {}

            if removing and not removes then
                for j = y, x2 and y2 or y + n - 1 do
                    for i = x, x2 or x + n - 1 do find(get, i, j, fixed) end
                end
                if next(fixed) == nil then return end
                if not (materials and materials.of[brush]) then findEnds(get, fixed) end
                local around = remover and toSet(remover.use, groups) or use
                remove(map, fixed, around, { 2, 2, 2, 2 }, false, not (materials and materials.of[brush]))
                map.place()
                objectsAround(map, fixed, { 2, 2, 2, 2 })
                return
            end

            local something = false
            for line = 0, lines - 1 do
                for column = 0, columns - 1 do
                    local left, top = x + column * unitWidth, y + line * unitHeight
                    if allowed(plane, get, left, top) then
                        for j = 1, unitHeight do
                            for i = 1, unitWidth do
                                local tile = get(left + i - 1, top + j - 1)
                                if shape[j][i] and tile ~= wmOUTOFBOUND then
                                    something = something or tile ~= wmEMPTY
                                    fixed[(top + j - 1) * 65536 + left + i - 1] = shape[j][i]
                                end
                            end
                        end
                    end
                end
            end
            if next(fixed) == nil or removes and not something then return end

            if isStamp then
                for key, tiles in pairs(fixed) do map.cache[key] = next(tiles) end
            elseif removes then
                remove(map, fixed, use, reach, n > 1 or x2 ~= nil)
            elseif brush.sizes and materials then
                local cells = {}
                for key in pairs(fixed) do cells[key] = { key % 65536, math.floor(key / 65536) } end
                map.apply(material.paint(materials, get, cells, materials.of[brush]))
            else
                -- The search takes much longer in wide areas, so they are painted piece by piece.
                local pieces, order = {}, {}
                for key, tiles in pairs(fixed) do
                    local column = math.floor((key % 65536 - x) / unitWidth / PIECE)
                    local line = math.floor((math.floor(key / 65536) - y) / unitHeight / PIECE)
                    local piece = line * 65536 + column
                    if not pieces[piece] then
                        pieces[piece] = {}
                        order[#order + 1] = piece
                    end
                    pieces[piece][key] = tiles
                end
                table.sort(order)
                for _, piece in ipairs(order) do
                    map.apply(autotile.solve(model, get, pieces[piece], use, reach, brush.sizes and (n > 1 or x2 ~= nil),
                        own, materials and stays))
                end
            end
            map.place()
            if not isStamp then objectsAround(map, fixed, reach) end
        end
        result[#result + 1] = entry
    end
    return result
end
