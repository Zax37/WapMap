-- Brushes for games whose ground is made of pieces that follow each other, as in Lomax. See lib/pieces.lua and brush/README.md.
--
--     return include("chains") { tiles = include("villagetiles"), brushes = { ... } }
--
-- Fields of the level are those of lib/pieces.lua and:
--     layer         name of the set of tiles
--     brushes       { name =, name_PL =, icon =, ground = kind } paints ground, { ..., thing = name or list of names } puts a thing on it
--     drop          how far down a thing looks for ground

local SIZES = 10
local MARGIN = 3 -- columns beside earth of other ground where ends of what it stands on are
local BESIDE = 3 -- how far from the mouse a thing stands without changing the ground
local EVERYWHERE, ON_EMPTY = 0, 1 -- what wmGetPaintOn returns, 2 is for only on tiles
local floor, min, max, abs, huge = math.floor, math.min, math.max, math.abs, math.huge

return function(level)
    local pieces = include("pieces")(level)
    local spans, period, columnsOf, commit = level.spans, pieces.period, pieces.columnsOf, pieces.commit
    local drop = level.drop or 12
    local main -- the brush that paints ground
    for _, brush in ipairs(level.brushes) do if brush.ground and brush.ground ~= spans then main = main or brush end end

    local function whole(value) return floor(value + 0.5) end -- the editor gives numbers with a fraction

    local function isAllowed(s, x, y)
        local where = wmGetPaintOn and wmGetPaintOn() or EVERYWHERE
        if where == EVERYWHERE then return true end
        local tile = (wmGetTileBefore or wmGetTile)(s.map.plane, x, y)
        return tile == wmOUTOFBOUND or (where == ON_EMPTY) == (tile == wmEMPTY)
    end

    -- Where the mouse has already been in the same move: { plane, kind, rows = { [column] = place } }. A place has the row of the `mouse`
    -- and that of the ground: before the last use of the brush, and after it if that wasn't only a preview.
    local move = { rows = {} }

    -- Is there ground made by the same move? Its row then becomes the first one of the place.
    local function isMade(map, column, place)
        for i = wmGetTileBefore and 2 or 0, 1, -1 do
            local isThere, isChanged = false, false
            for y = (place[i] or -10) - 1, (place[i] or -10) + 1 do
                local tile = map.get(column, y)
                isThere = isThere or tile ~= wmEMPTY and tile ~= wmOUTOFBOUND
                isChanged = isChanged or tile ~= wmGetTileBefore(map.plane, column, y)
            end
            if isThere and isChanged then
                place[1] = place[i]
                return true
            end
        end
    end

    local function paintGround(plane, kind, x1, y, x2)
        local s, rows, keep = pieces.open(plane), {}, {}
        if move.plane ~= plane or move.kind ~= kind then move = { plane = plane, kind = kind, rows = {} } end
        for column, place in pairs(move.rows) do
            -- After an undo it isn't there, and with another move it was there before.
            if isMade(s.map, column, place) then keep[column] = place.mouse else move.rows[column] = nil end
        end
        while x1 <= x2 and not isAllowed(s, x1, y) do x1 = x1 + 1 end
        while x1 <= x2 and not isAllowed(s, x2, y) do x2 = x2 - 1 end
        for column = x1, x2 do rows[column] = y end
        local list, chain = pieces.paint(s, kind, x1, x2, rows, keep)
        if not list or not commit(s, list, s.things) then return end
        s.map.place()
        for column = x1, x2 do
            move.rows[column] = move.rows[column] or {}
            move.rows[column].mouse = y
        end
        for column, place in pairs(move.rows) do
            local under = columnsOf(chain)[column]
            place[2] = under and under[1] or place[1]
        end
    end

    -- Other things without some of them.
    local function without(s, gone)
        local list = {}
        for _, thing in ipairs(s.things) do if not gone[thing] then list[#list + 1] = thing end end
        return list
    end

    -- Puts a thing on ground as near as possible to a place under which it was asked for. Returns it.
    local function put(s, chains, things, names, x, y, most, isNear)
        local places = {}
        for _, chain in ipairs(chains) do
            local columns = columnsOf(chain)
            for _, name in ipairs(names) do
                for left = x - 2 * period, x + 2 * period do
                    local under = columns[left]
                    if under and under[1] and under[1] >= y - 2 and under[1] <= y + (isNear and 2 or drop) then
                        local variant = pieces.findVariant(s.map, name, columns, left)
                        if variant then
                            local far = abs(left + (#variant.on - 1) / 2 - x) + abs(under[1] - y) * (isNear and 1 or 0.3)
                            if far <= most then
                                local allowed = true
                                for _, cell in ipairs(variant.cells) do
                                    allowed = allowed and isAllowed(s, left + cell[1], under[1] + cell[2])
                                end
                                if allowed then
                                    places[#places + 1] = {
                                        variant = variant, x = left, y = under[1], chain = chain, isNew = true, isMoved = true, far = far,
                                    }
                                end
                            end
                        end
                    end
                end
            end
        end
        table.sort(places, function(a, b)
            if a.far ~= b.far then return a.far < b.far end
            return a.x < b.x
        end)
        for _, place in ipairs(places) do
            local isFree = true
            for _, one in ipairs(s.obstacles(place.variant, place.x, place.y) or { {} }) do
                isFree = isFree and (one[1] == place.chain or place.chain.from and place.chain.from[one[1]])
            end
            local all = { place }
            for _, thing in ipairs(isFree and things or {}) do all[#all + 1] = thing end
            if isFree and commit(s, chains, all) then return place end
        end
    end

    local function placeThing(plane, names, x, y)
        local s = pieces.open(plane)
        s.look(x - 2 * period - 12, y - 2, x + 2 * period + 12, y + drop + 2)
        s.look(x - 2 * period - 12, y - 2 - pieces.highest, x + 2 * period + 12, y - 3)
        local thing = s.find(x, y)
        if thing and thing.variant then
            for _, name in ipairs(names) do if thing.variant.name == name then return end end
        end
        if put(s, s.chains, s.things, names, x, y, BESIDE) then return s.map.place() end
        local ground, row
        for _, chain in ipairs(s.chains) do
            local under = columnsOf(chain)[x]
            if under and under[1] and under[2] ~= spans and under[1] >= y - 2 and under[1] <= min(y + drop, (row or huge) - 1) then
                ground, row = chain, under[1]
            end
        end
        -- The ground changes a bit to make room, and with no ground the thing brings its own.
        local list, own = pieces.found(s, names, x, row or y, ground)
        if list then
            local all = { own }
            for _, other in ipairs(s.things) do all[#all + 1] = other end
            if commit(s, list, all) then return s.map.place() end
        end
        if put(s, s.chains, s.things, names, x, y, period + 2) then s.map.place() end
    end

    -- Removes things and ground that have a tile in the area. A click takes only what is in front.
    local function erase(plane, x1, y1, x2, y2, isArea, brush)
        local s, gone, hit = pieces.open(plane), {}, {} -- hit = { { ground, first and last column }, ... }
        local names = {}
        for _, name in ipairs(brush and brush.names or {}) do names[name] = true end
        local isAny = false
        for y = y1, y2 do
            for x = x1, x2 do
                local object, ground = s.find(x, y)
                if object and object.variant and (not brush or names[object.variant.name]) then
                    gone[object], isAny = true, true
                    if not isArea then object, ground = nil, nil end
                end
                if ground and (not brush or brush.ground) then
                    local range
                    for _, one in ipairs(hit) do if one[1] == ground then range = one end end
                    if not range then
                        range = { ground, x, x }
                        hit[#hit + 1] = range
                    end
                    range[2], range[3] = min(range[2], x), max(range[3], x)
                end
            end
        end
        if isAny and not isArea then hit = {} end
        if not isAny and #hit == 0 then return end
        for _ = 1, 6 do
            local list = s.chains
            for _, range in ipairs(hit) do
                local chain = range[1]
                local columns = columnsOf(chain)
                local first, last = max(range[2], chain.x1), min(range[3], chain.x2)
                if not spans then
                    list = pieces.replace({ chains = list }, { chain }, pieces.cut(s, chain, first, last))
                else
                    local isBare, rows = true, {}
                    for _, column in pairs(columns) do isBare = isBare and column[2] == spans end
                    if isBare or isArea and first <= 0 and last >= s.map.width - 1 then
                        list = pieces.replace({ chains = list }, { chain }, {})
                    else
                        for x = first, last do rows[x] = columns[x][1] end
                        local others = pieces.paint(s, spans, first, last, rows)
                        if others then list = others end
                    end
                end
            end
            local isDone, from, to = commit(s, list, without(s, gone))
            if isDone then return s.map.place() end
            -- Earth of other ground would lose a part of what it stands on, so everything under it goes.
            if not from then return end
            for _, range in ipairs(hit) do range[2], range[3] = min(range[2], from - MARGIN), max(range[3], to + MARGIN) end
        end
    end

    local result = {}
    for _, brush in ipairs(level.brushes) do
        brush.names = type(brush.thing) == "string" and { brush.thing } or brush.thing or {}
        local entry = {
            name = brush.name, name_PL = brush.name_PL, icon = brush.icon, layer = level.layer,
            picture = pieces.show(brush.names[1] or brush.ground),
        }
        local size
        if brush.ground then
            function entry.settings()
                size = wmAddSetting(wmSlider, wmGetLangCode() == "PL" and "Rozmiar" or "Size", 1, SIZES)
            end
        end
        function entry.placed(plane, x, y, x2, y2, removing)
            local isArea = x2 ~= nil
            x, y, x2, y2 = whole(x), whole(y), whole(x2 or x), whole(y2 or y)
            if not isArea and brush.ground then
                local n = size and wmGetSettingValue(size) or 1
                x = x - floor((n - 1) / 2)
                x2 = x + n - 1
            end
            if removing then
                erase(plane, x, y, x2, y2, isArea, brush)
            elseif brush.ground then
                paintGround(plane, brush.ground, x, y, x2)
            else
                placeThing(plane, brush.names, isArea and floor((x + x2) / 2) or x, y2)
            end
        end
        result[#result + 1] = entry
    end

    local eraser = { name = "Eraser", name_PL = "Gumka", icon = main.icon, layer = level.layer, eraser = true }
    do
        local size
        function eraser.settings()
            size = wmAddSetting(wmSlider, wmGetLangCode() == "PL" and "Rozmiar" or "Size", 1, SIZES)
        end
        function eraser.placed(plane, x, y, x2, y2)
            local isArea = x2 ~= nil
            x, y, x2, y2 = whole(x), whole(y), whole(x2 or x), whole(y2 or y)
            if not isArea then
                local n = size and wmGetSettingValue(size) or 1
                x, y = x - floor((n - 1) / 2), y - floor((n - 1) / 2)
                x2, y2 = x + n - 1, y + n - 1
            end
            erase(plane, x, y, x2, y2, isArea)
        end
    end
    result[#result + 1] = eraser
    return result
end
