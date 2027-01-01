-- Constructions that are kept as objects: a ship, a mast, a sail. They are read from tiles, changed, and drawn anew by rules
-- together with everything that goes with them, so a brush puts something whole on the map or does nothing.
--
--     local scene = include("scene")(kinds, options)
--
-- kinds[name] = {
--     tiles = { ... },                 what it's built of
--     order = 1,                       those with a lower number are behind
--     covers = "deck",                 classes of places that it can stand in front of, `put` can get others for one place
--     read = function(get, x, y),      returns the object that this tile belongs to, { kind =, id =, ... }, or nothing; `cells` are
--                                      its places { x, y } if they can be others than the ones that `draw` gives, `seen` are keys of
--                                      places where it needn't be read again
--     link = function(s, object),      finds others that go with it by s.find(x, y)
--     check = function(s, object),     returns false when it can't be there
--     draw = function(s, object, put), calls put(x, y, tile, class, covers) for all its places
--     cut = function(s, object, lost), returns a list of what is left of it without places `lost`: { { x, y, tile }, ... }
-- }
-- options.isBehind(get, x, y) tells if what is there gives way to objects, for example water, options.background(get, x, y) what is
-- left when an object goes away, and options.goesWith(now, tile) if what is there can stay where an object needs `tile`.

local terrain = include("terrain")
local key, split = terrain.key, terrain.split

return function(kinds, options)
    local scene, kindOf, orders = {}, {}, {}
    scene.kindOf = kindOf
    for name, kind in pairs(kinds) do
        for _, tile in ipairs(kind.tiles) do kindOf[tile] = name end
        if kind.order then orders[#orders + 1] = kind.order end
    end
    table.sort(orders)
    for i = #orders, 2, -1 do if orders[i] == orders[i - 1] then table.remove(orders, i) end end

    -- Objects around a place, for one use of a brush. `get` tells what is on the map.
    function scene.open(tools, map, get)
        local s = { tools = tools, map = map, get = get or map.get, objects = {}, weak = {} }
        local ids, old, places = {}, {}, {}
        local found = {} -- one place of each object that was on the map

        -- Draws an object as if nothing else was there.
        local function drawAlone(object, put)
            local cells = s.cells
            s.cells = {}
            kinds[object.kind].draw(s, object, put)
            s.cells = cells
        end

        -- The object that a tile belongs to. It will be drawn anew, together with all that goes with it.
        function s.find(x, y)
            local name = kindOf[s.get(x, y)]
            if not name then return end
            local known = places[name] and places[name][key(x, y)]
            if known then return known end
            local object = kinds[name].read(s.get, x, y)
            if not object then return end
            local id = object.kind .. " " .. object.id
            if not ids[id] then
                ids[id] = object
                s.objects[#s.objects + 1] = object
                found[#found + 1] = { x, y }
                places[name] = places[name] or {}
                for k in pairs(object.seen or {}) do places[name][k] = object end
                object.seen = nil
                if kinds[object.kind].link then kinds[object.kind].link(s, object) end
                if kinds[object.kind].check then kinds[object.kind].check(s, object) end
                for _, cell in ipairs(object.cells or {}) do old[key(cell[1], cell[2])] = true end
                object.cells = nil
                drawAlone(object, function(i, j)
                    local own = kindOf[s.get(i, j)]
                    if own then
                        old[key(i, j)] = true
                        places[own] = places[own] or {}
                        if own == name then places[own][key(i, j)] = object end
                    end
                end)
            end
            return ids[id]
        end

        -- Finds all objects of a kind that have a tile there.
        function s.findAll(x1, y1, x2, y2, name)
            local list, seen = {}, {}
            for y = y1, y2 do
                for x = x1, x2 do
                    if kindOf[s.get(x, y)] == name then
                        local object = s.find(x, y)
                        if object and not seen[object] then
                            seen[object] = true
                            list[#list + 1] = object
                        end
                    end
                end
            end
            return list
        end

        -- All objects that are in this place, the one in front first.
        function s.at(x, y)
            local list = {}
            s.find(x, y)
            for i = #orders, 1, -1 do
                for _, object in ipairs(s.objects) do
                    local isHere = false
                    if kinds[object.kind].order == orders[i] then
                        drawAlone(object, function(column, row) isHere = isHere or column == x and row == y end)
                    end
                    if isHere then list[#list + 1] = object end
                end
            end
            return list
        end

        function s.add(object)
            s.objects[#s.objects + 1] = object
            return object
        end
        function s.remove(object)
            for i, other in ipairs(s.objects) do
                if other == object then return table.remove(s.objects, i) end
            end
        end
        function s.each(name)
            local i = 0
            return function()
                repeat i = i + 1 until not s.objects[i] or s.objects[i].kind == name
                return s.objects[i]
            end
        end

        -- What all objects look like: tiles, owners of places, and two objects that are in each other's way.
        local function draw()
            local cells, owners, classes, clash = {}, {}, {}, nil
            s.cells, s.weak = cells, {}
            for _, order in ipairs(orders) do
                local layer = {} -- what is drawn can only depend on what is behind it
                for _, object in ipairs(s.objects) do
                    local kind = kinds[object.kind]
                    if kind.order == order then
                        kind.draw(s, object, function(x, y, tile, class, covers)
                            if x < 0 or y < 0 or x >= map.width or y >= map.height then
                                clash = clash or { object }
                                return
                            end
                            local k = key(x, y)
                            local owner = owners[k]
                            covers = covers or kind.covers or ""
                            if owner and owner ~= object and not (classes[k] and covers:find(classes[k], 1, true)) then
                                clash = clash or { owner, object }
                            end
                            layer[k], owners[k], classes[k] = tile, object, class
                        end)
                    end
                end
                for k, tile in pairs(layer) do cells[k] = tile end
            end
            return cells, owners, clash
        end
        -- What the objects that were on the map would look like without any change.
        local function drawBefore()
            local before = scene.open(tools, map, s.get)
            for _, place in ipairs(found) do before.find(place[1], place[2]) end
            return before.look()
        end
        function s.look() return (draw()) end
        -- For `draw`: what an object needs around it, a list of { x, y, tile }, for example the water that a ship floats on. Places
        -- that already have something of it stay as they are. Without `owner` it's only put there when there's room for all of it.
        -- `fits(get)` can tell that it doesn't go with what is around it.
        function s.need(list, owner, fits) s.weak[#s.weak + 1] = { list = list, owner = owner, fits = fits } end
        -- Does an object need something here?
        function s.isNeeded(x, y)
            for _, one in ipairs(s.weak) do
                for _, place in ipairs(one.owner and one.list or {}) do
                    if place[1] == x and place[2] == y then return true end
                end
            end
            return false
        end
        local function addNeeded(cells, isTried)
            local function at(x, y) return cells[key(x, y)] or s.get(x, y) end
            for _, one in ipairs(s.weak) do
                local fits = not one.fits or one.fits(at)
                for _, place in ipairs(one.list) do
                    local x, y, tile = place[1], place[2], place[3]
                    local now = at(x, y)
                    fits = fits and (now == tile or now == wmEMPTY and tools.isAllowed(map.plane, x, y) or options.goesWith(now, tile))
                end
                if fits and not isTried then
                    for _, place in ipairs(one.list) do
                        if at(place[1], place[2]) == wmEMPTY then cells[key(place[1], place[2])] = place[3] end
                    end
                elseif not fits and isTried and one.owner and one.owner.isNew then
                    return false
                end
            end
            return true
        end

        -- Removes what can't be there any more, for example a sail without a mast. Returns false when it would be something that a
        -- brush is just putting there.
        local function settle()
            repeat
                local again = false
                for _, order in ipairs(orders) do
                    for i = #s.objects, 1, -1 do
                        local object = s.objects[i]
                        local kind = kinds[object.kind]
                        if kind.order == order and kind.check and kind.check(s, object) == false then
                            if object.isNew or s.isStrict then return false end
                            table.remove(s.objects, i)
                            again = true
                        end
                    end
                end
            until not again
            return true
        end

        -- Can all objects be read from the map afterwards, too? One may hide too much of another, such as a pier the end of a ship.
        local function isReadable(cells, owners)
            local function at(x, y) return cells[key(x, y)] or s.get(x, y) end
            local first = {} -- one visible place of each
            for k, object in pairs(owners) do
                if kindOf[cells[k]] == object.kind and k < (first[object] or k + 1) then first[object] = k end
            end
            for object, k in pairs(first) do
                if not kinds[object.kind].read(at, split(k)) then return false end
            end
            return true
        end

        -- Puts all objects on the map. Returns false and changes nothing when there's no room for them, or when s.isRight(), if
        -- there's such a function, returns false.
        function s.commit()
            local cells, owners, clash
            for _ = 1, 100 do
                if not settle() then return false end
                cells, owners, clash = draw()
                if clash then
                    -- What is new wins, of others the one that is in front goes away.
                    local loser = clash[2] and not clash[2].isNew and clash[2] or clash[1]
                    if s.isStrict or loser.isNew then return false end
                    s.remove(loser)
                else
                    local loser
                    for k, order in pairs(s.lost or {}) do
                        local owner = owners[k]
                        if owner and (order == true or kinds[owner.kind].order >= order) then loser = owner end
                    end
                    if not loser then break end
                    s.remove(loser)
                end
            end
            if clash then return false end
            for k in pairs(cells) do
                local x, y = split(k)
                local now = s.get(x, y)
                if not old[k] and now ~= wmEMPTY and not options.isBehind(s.get, x, y) then return false end
            end
            for k in pairs(old) do
                if not cells[k] then
                    local x, y = split(k)
                    cells[k] = s.lost and s.lost[k] == true and wmEMPTY or options.background(s.get, x, y)
                end
            end
            for k, tile in pairs(cells) do
                local x, y = split(k)
                if not s.lost and tile ~= s.get(x, y) and not tools.isAllowed(map.plane, x, y) then return false end
            end
            if not addNeeded(cells, true) or s.isRight and not s.isRight() then return false end
            addNeeded(cells)
            if s.isStrict and not isReadable(cells, owners) then return false end
            local before = drawBefore()
            for k, tile in pairs(cells) do
                local x, y = split(k)
                -- Only next to what has changed, because in some places original maps have tiles that these rules wouldn't choose.
                local isNear = false
                for row = y - 1, y + 1 do
                    for column = x - 1, x + 1 do isNear = isNear or cells[key(column, row)] ~= before[key(column, row)] end
                end
                map.set(x, y, isNear and tile or s.get(x, y))
            end
            return true
        end

        -- Changes objects by a function and puts them on the map. If it isn't possible, everything stays as it was.
        function s.try(change)
            local list, copies = {}, {}
            for i, object in ipairs(s.objects) do
                local copy = {}
                for name, value in pairs(object) do
                    if type(value) == "table" and not value.kind then
                        local inner = {}
                        for a, b in pairs(value) do inner[a] = b end
                        value = inner
                    end
                    copy[name] = value
                end
                list[i], copies[i] = object, copy
            end
            if change() ~= false and s.commit() then return true end
            s.objects = list
            for i, object in ipairs(list) do
                for name in pairs(object) do object[name] = nil end
                for name, value in pairs(copies[i]) do object[name] = value end
            end
            return false
        end

        -- Takes places away: `lost` is a list of { x, y }. With `isArea` they become empty, otherwise only what is in front goes,
        -- and what is behind it can be seen. `only` is the kind that is to be removed.
        function s.erase(lost, isArea, only)
            local own, list = {}, {}
            s.lost = {}
            local function add(object, x, y)
                if not own[object] then
                    own[object] = {}
                    list[#list + 1] = object
                end
                table.insert(own[object], { x, y, s.get(x, y) })
            end
            for _, place in ipairs(lost) do
                local x, y = place[1], place[2]
                local object = s.find(x, y)
                if object and (not only or object.kind == only) then
                    s.lost[key(x, y)] = isArea or kinds[object.kind].order
                    if not isArea then add(object, x, y) end
                elseif isArea then
                    s.lost[key(x, y)] = true
                end
            end
            if isArea then
                for _, object in ipairs(s.objects) do
                    if not only or object.kind == only then
                        drawAlone(object, function(x, y) if s.lost[key(x, y)] then add(object, x, y) end end)
                    end
                end
            end
            for _, object in ipairs(list) do
                s.remove(object)
                for _, part in ipairs(kinds[object.kind].cut(s, object, own[object]) or {}) do s.add(part) end
            end
            return s.commit()
        end
        return s
    end

    return scene
end
