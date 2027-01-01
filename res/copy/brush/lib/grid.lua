-- The map seen as letters, for constructions that are built of whole tiles by rules of their own: towers and palisades of
-- level 2 of Claw, platforms and trees of level 4, ships of level 8.
--
--     local grid = include("grid")(letters)
--
-- `letters` is the table from `things` of a level: { [letter] = { tiles } }. Other letters: "." for nothing, "?" outside of the
-- map, "x" for a picture such as a cloud, "|" for a line such as a ladder, "#" for the terrain.

local max = math.max
local unpack = table.unpack or unpack

return function(letters)
    local grid = {}

    local kindOf = {} -- [tile] = letter
    for letter, tiles in pairs(letters) do
        for _, tile in ipairs(tiles) do kindOf[tile] = letter end
    end
    grid.kindOf = kindOf

    local function has(list, letter) return list:find(letter, 1, true) ~= nil end
    grid.has = has

    -- Is any of these letters in one of the places { { x, y }, ... }? A brush returns this in the end, because when nothing of what it
    -- was to draw is there, the map should stay as it was.
    function grid.isAny(m, places, set)
        for _, place in ipairs(places) do
            if has(set, m.at(place[1], place[2])) then return true end
        end
        return false
    end

    -- Pictures that are parts of constructions: tiles by rows, where -9 is a place that doesn't belong to it.
    local partOf = {} -- [tile] = { picture, column, row }
    grid.partOf = partOf
    function grid.picture(picture)
        for j, row in ipairs(picture) do
            for i, tile in ipairs(row) do
                if tile ~= -9 then partOf[tile] = { picture, i, j } end
            end
        end
        return picture
    end

    -- The same tile, or the one that is there in another picture of the same thing: original maps mix them.
    local function isLike(tile, picture, column, line)
        if tile == picture[line][column] then return true end
        local part = partOf[tile]
        if not part or part[2] ~= column or part[3] ~= line then return false end
        local other = part[1]
        return #other == #picture and #other[line] == #picture[line] and other.own == picture.own
    end
    -- Are all parts of the picture still there? `tile` gives tiles around the place, as in `draw` of a thing.
    function grid.isWhole(tile)
        local picture, column, line = unpack(partOf[tile(0, 0)])
        for j, row in ipairs(picture) do
            for i, one in ipairs(row) do
                if one ~= -9 and not isLike(tile(i - column, j - line), picture, i, j) then return false end
            end
        end
        return true
    end

    -- Places of a whole picture that has a part in this place: { { x, y }, ... }, the picture, and where it begins. Nothing when
    -- there's none, or when a part of it is missing.
    function grid.placesOf(get, x, y)
        local part = partOf[get(x, y)]
        if not part then return end
        local list, left, top = {}, x - part[2] + 1, y - part[3] + 1
        for j, row in ipairs(part[1]) do
            for i, tile in ipairs(row) do
                if tile ~= -9 then
                    if not isLike(get(left + i - 1, top + j - 1), part[1], i, j) then return end
                    list[#list + 1] = { left + i - 1, top + j - 1 }
                end
            end
        end
        return list, part[1], left, top
    end

    -- The map in one use of a brush.
    function grid.open(tools, map)
        if map.grid then return map.grid end
        local m = { map = map, tools = tools }
        map.grid = m

        function m.at(x, y) return tools.letter(map, x, y) end
        function m.near(x, y) return function(dx, dy) return m.at(x + dx, y + dy) end end

        -- Puts a letter in a place. Which tile of it belongs there is decided later. A picture goes away whole.
        function m.put(x, y, letter)
            local now = m.at(x, y)
            if now == letter then return end
            if now == "x" then
                for _, k in ipairs(tools.findStamp(map, x, y) or {}) do
                    local cellX, cellY = tools.split(k)
                    map.set(cellX, cellY, wmEMPTY)
                end
            end
            map.set(x, y, letter == "." and wmEMPTY or letters[letter][1])
        end
        function m.fill(x, y1, y2, letter) for y = y1, y2 do m.put(x, y, letter) end end

        -- What a brush that removes has taken away from this place, or "-".
        function m.erased(x, y) return map.erasing and m.at(x, y) == "." and kindOf[map.original(x, y)] or "-" end
        -- The same, but only where it was used, not what went away because of that.
        m.lost = {}
        function m.isLost(x, y) return m.lost[tools.key(x, y)] and m.at(x, y) == "." end

        -- Columns near places in these rows where something else is now than before. The rest of a long construction can stay as it is,
        -- also when it isn't quite right in an old map.
        function m.changedColumns(y1, y2, reach)
            local near = {}
            for k in pairs(map.touched) do
                local x, y = tools.split(k)
                local now, was = map.get(x, y), map.original(x, y)
                if y >= y1 and y <= y2 and (kindOf[now] or now) ~= (kindOf[was] or was) then
                    for column = x - reach, x + reach do near[column] = true end
                end
            end
            return near
        end

        -- The first and the last place of a row or a column of the same letters.
        function m.row(x, y, set)
            local x1, x2 = x, x
            while has(set, m.at(x1 - 1, y)) do x1 = x1 - 1 end
            while has(set, m.at(x2 + 1, y)) do x2 = x2 + 1 end
            return x1, x2
        end
        function m.column(x, y, set)
            local y1, y2 = y, y
            while has(set, m.at(x, y1 - 1)) do y1 = y1 - 1 end
            while has(set, m.at(x, y2 + 1)) do y2 = y2 + 1 end
            return y1, y2
        end

        -- Makes a column longer, or removes it when there's no room or something was erased.
        function m.grow(x, y1, y2, letter, shortest)
            local first, last = y1, y2
            while last - first + 1 < shortest and not map.erasing do
                if m.at(x, last + 1) == "." then
                    last = last + 1
                elseif m.at(x, first - 1) == "." then
                    first = first - 1
                else
                    break
                end
            end
            if last - first + 1 < shortest then letter, first, last = ".", y1, y2 end
            m.fill(x, first, last, letter)
        end

        -- Before something is put in these places: { { x, y }, ... }. Pictures go away from there.
        function m.clear(places)
            local painted, isAny = {}, false
            for _, place in ipairs(places) do
                if m.at(place[1], place[2]) == "x" then painted[tools.key(place[1], place[2])], isAny = true, true end
            end
            if isAny then tools.change(map, {}, painted) end
        end

        -- What is drawn by hand goes on in the row of what is next to where it begins: returns how far from this one it is, or nothing.
        function m.findNear(x1, x2, y, set, reach)
            if map.press then x1, x2 = map.press[1], map.press[1] end
            for step = 0, reach do
                for side = 1, step == 0 and 1 or 2 do
                    local dy = side == 1 and step or -step
                    for x = x1 - 1, x2 + 1 do
                        if has(set, m.at(x, y + dy)) then return dy end
                    end
                end
            end
        end
        return m
    end

    -- Makes `complete` for `things` of a level. `rules` has a function(m, x, y) for each letter that can be unfinished. They are
    -- called for all places around those that have changed, until nothing changes any more. `start(m, places)` is called once,
    -- with what a brush that removes has taken away; `before(m, x, y)` before the rules.
    function grid.finish(rules, start, before)
        return function(tools, map, x, y)
            local m = grid.open(tools, map)
            if map.erasing and not m.isStarted then
                m.isStarted = true
                local list = {}
                for k in pairs(map.touched) do
                    local cellX, cellY = tools.split(k)
                    if m.at(cellX, cellY) == "." and map.original(cellX, cellY) ~= wmEMPTY then
                        m.lost[k] = true
                        list[#list + 1] = { cellX, cellY }
                    end
                end
                if start then start(m, list) end
            end
            if tools.isAsBefore(map, x, y) then return end
            if before then before(m, x, y) end
            for row = max(y - 1, 0), y + 1 do
                for column = max(x - 1, 0), x + 1 do
                    local rule = rules[m.at(column, row)]
                    if rule then rule(m, column, row) end
                end
            end
        end
    end

    return grid
end
