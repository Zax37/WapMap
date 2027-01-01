-- Things that are built of letters, such as a tower, a floor or a tree, for selecting.lua: what belongs to one, and how to draw it
-- in another place. A level describes them in `things.structures`, a list of tables; the first one that fits the place is taken.
--
--     brush = "Floor"          the brush that builds it, or { name =, name_PL = } when no brush does it alone
--     letters = "F"            what it consists of
--     along = "x" or "y"       only one row or one column, otherwise everything that is joined
--     cells = function(parts, map, x, y)   for others: returns a list of places { x, y }, maybe a second list of what goes with it,
--                              and maybe a table with `brush`, `sides`, `moves` and others that are different for this one; or
--                              nothing when it isn't such a thing. A place can also have a letter for when it's outside the map
--     sides, moves             as in selecting.lua, "lrtb" and "xy" when they are missing
--     largest = 40             the most tiles in a row or a column, when `along` is missing
--     edges = true             what isn't a rectangle can be stretched by its straight edges
--     base = "F"               the letter of new places when it's stretched, or a function(column, row, columns, rows), which returns
--                              nothing where there's no tile
--     middle = true            its middle is repeated when it's stretched, both ends stay as they are
--     avoids = "P"             what a repeated column shouldn't have, if there's another one
--     shape = function(parts, map, left, top, right, bottom, found)   returns { { x, y, tile }, ... } for another size
--     build = function(parts, map, left, top, right, bottom, found)   draws it anew in another size, `always` also when it's moved
--     over = "R"               letters that give way to it
--     mix = { P = "H" }        what becomes of other letters where it's put
--     leaves = { H = "P" }     what stays when it goes away, or a function(map, x, y, letter)
--     behind = { x = { W = "W" }, y = { P = "P" } }   what goes on in its old place when it's there on both sides
--     near = 3                 how far from the place it was moved to it looks for one that fits
--     fits = function(parts, map, left, top, found)   tells if it can stand there
--     adapts = true            it can have another size in another place
--     cuts = "T"               letters that can go out of the map, what is outside is cut
--     digs = "b"               letters of the terrain that are cut where it's put
--     room = function(parts, map, at, x, y, letter)   tells if a tile with this letter can go there, instead of the usual rule: only where
--                              there's nothing but the terrain, with the same corners
--     shortens = "|"           letters of what gets shorter when it meets something below
--     lowers = "T"             letters of what gets shorter when it meets something above
--     canStretch = function(parts, map, left, top, right, bottom, found)   tells if it can have another size
--     reach = 2                objects from `decorations` of its brush stand up to so many tiles over it
--     loses = "R"              letters that may go away because of it, everything else has to stay
--     heals = true             when it's removed, what is left is finished as after painting, not as after erasing
--     after = function(parts, map, found, dx, dy, left, right)   called before everything around is finished: how far it was moved and
--                              its new sides
--     stands = true            nothing holds it from above, even if it reaches up to something there
--     pieces = true            every column stands on its own, so when a part of the ground goes up or down, only those above it go along
local floor, min, max, abs = math.floor, math.min, math.max, math.abs
local LARGEST, LONGEST, NEAR = 40, 1000, 3
local STEPS = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }
local ITSELF = "!" -- the thing that was moved, for `behind`

return function(tools, things)
    local key, split, letterAt, brushes = tools.key, tools.split, tools.letter, {}
    local kinds, letters, parts = things.structures or {}, things.letters, { tools = tools }
    for _, brush in ipairs(tools.brushes) do brushes[brush.name] = brush end
    local function has(list, letter) return list:find(letter, 1, true) ~= nil end
    parts.has = has
    local all = "" -- letters of all things
    for letter in pairs(letters) do all = all .. letter end
    -- What was in a place before the thing was touched.
    function parts.before(map, x, y) return letterAt({ get = map.original }, x, y) end

    -- Everything that is joined with a place by letters from `set`: a list and its area. Nothing when it's too big.
    function parts.joined(map, x, y, set, along, largest)
        if not has(set, letterAt(map, x, y)) then return end
        largest = largest or along and LONGEST or LARGEST
        local list, seen, x1, y1, x2, y2 = { { x, y } }, { [key(x, y)] = true }, x, y, x, y
        for _, place in ipairs(list) do -- it grows on the way
            for i = along == "y" and 3 or 1, along == "x" and 2 or 4 do
                local column, row = place[1] + STEPS[i][1], place[2] + STEPS[i][2]
                local k = key(column, row)
                if not seen[k] and has(set, letterAt(map, column, row)) then
                    seen[k] = true
                    list[#list + 1] = { column, row }
                    x1, y1, x2, y2 = min(x1, column), min(y1, row), max(x2, column), max(y2, row)
                    if x2 - x1 >= largest or y2 - y1 >= largest then return end
                end
            end
        end
        return list, x1, y1, x2, y2
    end

    -- Everything joined by letters of things, for what isn't in `things.structures`: { x1 =, ... } and a list of { x, y, tile }.
    function parts.anything(map, x, y)
        local list, x1, y1, x2, y2 = parts.joined(map, x, y, all)
        if not list then return end
        for _, cell in ipairs(list) do cell[3] = map.get(cell[1], cell[2]) end
        return { x1 = x1, y1 = y1, x2 = x2, y2 = y2, all = list }, list
    end

    -- The first and the last place of a row or a column of the same letters.
    function parts.row(map, x, y, set)
        local x1, x2 = x, x
        while has(set, letterAt(map, x1 - 1, y)) do x1 = x1 - 1 end
        while has(set, letterAt(map, x2 + 1, y)) do x2 = x2 + 1 end
        return x1, x2
    end
    function parts.column(map, x, y, set)
        local y1, y2 = y, y
        while has(set, letterAt(map, x, y1 - 1)) do y1 = y1 - 1 end
        while has(set, letterAt(map, x, y2 + 1)) do y2 = y2 + 1 end
        return y1, y2
    end
    -- Are there only such letters in this row?
    function parts.isRow(map, x1, x2, y, set)
        for x = x1, x2 do if not has(set, letterAt(map, x, y)) then return false end end
        return true
    end

    -- Empties places { x, y, tile, letter }, but for what `leaves` tells to stay there.
    local function take(map, cells, leaves)
        local painted, stays = {}, {}
        for _, cell in ipairs(cells) do
            local letter
            if type(leaves) == "function" then letter = leaves(map, cell[1], cell[2], cell[4]) elseif leaves then letter = leaves[cell[4]] end
            painted[key(cell[1], cell[2])] = true
            if letter then stays[#stays + 1] = { cell[1], cell[2], letter } end
        end
        tools.change(map, {}, painted, map.erasing)
        for _, cell in ipairs(stays) do tools.put(map, cell[1], cell[2], cell[3]) end
    end
    parts.take = take

    -- What was behind goes on where the thing stood: from the left to the right, or from above to below.
    local function fillBehind(map, kind, cells, isNew)
        if not kind.behind then return end
        local isOld, list, at = {}, {}, tools.reader(map)
        for _, cell in ipairs(cells) do isOld[key(cell[1], cell[2])] = tools.isEmpty(map, cell[1], cell[2]) or nil end
        -- At an edge of the terrain only a tile that has this edge can stand.
        local function fits(x, y, letter)
            local corners = tools.cornersOf(at, x, y)
            if corners == "...." then return true end
            for _, tile in ipairs(letters[letter]) do if tools.model().corners[tile] == corners then return true end end
            return false
        end
        local function look(x, y, dx, dy, along)
            while isOld[key(x, y)] and not isNew[key(x, y)] do x, y = x + dx, y + dy end
            return isNew[key(x, y)] and ITSELF or along[letterAt(map, x, y)]
        end
        for _, cell in ipairs(cells) do
            local x, y = cell[1], cell[2]
            if isOld[key(x, y)] and not isNew[key(x, y)] then
                for way = 1, 2 do
                    local dx, dy, along = way == 1 and 1 or 0, way == 1 and 0 or 1, kind.behind[way == 1 and "x" or "y"] or {}
                    local one, other = look(x, y, -dx, -dy, along), look(x, y, dx, dy, along)
                    local letter = one == ITSELF and other or one
                    if one and other and letter ~= ITSELF and (one == other or one == ITSELF or other == ITSELF) and fits(x, y, letter) then
                        list[#list + 1] = { x, y, letter }
                        break
                    end
                end
            end
        end
        for _, one in ipairs(list) do tools.put(map, one[1], one[2], one[3]) end
    end

    -- The tile that a cell { x, y, tile, letter } becomes in another place, false when it's cut there, and nothing when it can't be there.
    local function joined(map, at, kind, cell, x, y)
        local now, tile, model = letterAt(map, x, y), cell[3], tools.model()
        if now == "?" then return kind.cuts and cell[4] and has(kind.cuts, cell[4]) and false or nil end
        if kind.room then return kind.room(parts, map, at, x, y, cell[4]) and tile or nil end
        if kind.mix and kind.mix[now] then
            tile = letters[kind.mix[now]][1]
        elseif not tools.isEmpty(map, x, y) and not (kind.over and has(kind.over, now)) then
            return
        end
        local corners = model.corners[tile] or "...."
        for n = 1, 4 do
            local letter, own = corners:sub(n, n), at(x + tools.AROUND[n][1], y + tools.AROUND[n][2])
            local isCut = letter == "." and kind.digs and has(kind.digs, own)
            if letter ~= "?" and model.base[letter] ~= model.base[own] and not isCut then return end
        end
        return tile
    end
    -- Can { x, y, tile, letter } be put on the map, `dx` and `dy` further? Returns tiles for all of them, because some are different when
    -- they join with what is there. A column that gets shorter has to keep something, and only loses letters that may be cut.
    local function join(map, at, kind, cells, dx, dy)
        local result, isShort, last, isLeft = {}, {}, {}, {}
        local function isCut(letters, cell) return letters ~= nil and cell[4] ~= nil and has(letters, cell[4]) end
        for i, cell in ipairs(cells) do
            local x, tile = cell[1], nil
            if not isShort[x] then tile = joined(map, at, kind, cell, x + dx, cell[2] + dy) end
            if tile == nil then
                if isCut(kind.lowers, cell) then
                    last[x] = max(last[x] or cell[2], cell[2])
                elseif isCut(kind.shortens, cell) then
                    isShort[x] = true
                else
                    return
                end
                tile = false
            end
            result[i] = tile
        end
        for i, cell in ipairs(next(last) and cells or {}) do
            local row = last[cell[1]]
            if row and cell[2] <= row then
                if not isCut(kind.lowers, cell) then return end
                result[i] = false
            elseif row and isCut(kind.lowers, cell) then
                isLeft[cell[1]] = true
            end
        end
        for x in pairs(last) do
            if not isLeft[x] then return end
        end
        return result
    end
    local function put(map, kind, cells, dx, dy, isNew)
        local at = tools.reader(map)
        local tiles = join(map, at, kind, cells, dx, dy)
        if not tiles then return false end
        local old, isAny, wanted = {}, false, {}
        for i, cell in ipairs(cells) do
            local x, y = cell[1] + dx, cell[2] + dy
            if letterAt(map, x, y) == "x" then old[key(x, y)], isAny = true, true end
            for n = 1, kind.digs and tiles[i] and 4 or 0 do
                local column, row = x + tools.AROUND[n][1], y + tools.AROUND[n][2]
                if has(kind.digs, at(column, row)) then
                    wanted[key(column, row)], old[key(x, y)], isAny = ".", true, true
                end
            end
        end
        if isAny then tools.change(map, wanted, old) end
        for i, cell in ipairs(cells) do
            local x, y = cell[1] + dx, cell[2] + dy
            if tiles[i] then
                map.set(x, y, tiles[i])
                isNew[key(x, y)] = letterAt(map, x, y)
            end
        end
        return true
    end

    -- Which column or row of the old size a new one is like: both ends stay, and the one in the middle, or `own`, is repeated.
    local function source(i, old, new, own)
        if new > old and own then return i <= own and i or i > own + new - old and i - new + old or own end
        local half = floor(min(old, new) / 2)
        if i < half then return i end
        return i >= new - half and i - new + old or floor(old / 2)
    end

    local function brushOf(kind) return type(kind.brush) == "table" and kind.brush or brushes[kind.brush] end

    local function describe(map, kind, cells, others, options)
        options = options or kind
        local found = {
            brush = brushOf(options.brush and options or kind), kind = kind, sides = options.sides or kind.sides or "lrtb", moves = options.moves or kind.moves or "xy",
            adapts = kind.adapts, stands = kind.stands, cells = {}, options = options,
        }
        local own, all, isMine, isNew = found.cells, {}, {}, {}
        local function add(cell, list)
            local x, y, tile, letter = cell[1], cell[2], map.get(cell[1], cell[2]), letterAt(map, cell[1], cell[2])
            if letter == "?" and cell[3] then tile, letter = letters[cell[3]][1], cell[3] end
            if isMine[key(x, y)] or letter == "?" then return end
            isMine[key(x, y)] = true
            local new = { x, y, tile, letter }
            all[#all + 1] = new
            if list then list[#list + 1] = new end
        end
        for _, cell in ipairs(cells) do
            local x, y = cell[1], cell[2]
            add(cell, own)
            found.x1, found.y1 = min(found.x1 or x, x), min(found.y1 or y, y)
            found.x2, found.y2 = max(found.x2 or x, x), max(found.y2 or y, y)
        end
        for _, cell in ipairs(others or {}) do add(cell) end
        found.all = all -- together with what goes with it
        local x1, y1, x2, y2 = found.x1, found.y1, found.x2, found.y2
        function found.has(x, y) return isMine[key(x, y)] == true end
        -- Takes something else away on purpose.
        function found.clear(x, y)
            isMine[key(x, y)] = true
            map.set(x, y, wmEMPTY)
        end
        function found.holds(x, y)
            for row = y, y + (kind.reach or 0) do
                if isMine[key(x, row)] then return true end
            end
            return false
        end
        local function prepare() if things.prepare then things.prepare(tools, map, x1, y1, x2, y2, true) end end
        function found.remove()
            prepare()
            map.erasing = not kind.heals or nil
            take(map, kind.heals and all or own, kind.leaves)
            fillBehind(map, kind, kind.heals and all or own, {})
            tools.finishLines(map)
        end

        -- Moves all of it to the nearest place where it fits.
        local function moveTo(left, top)
            local at, list, far = tools.reader(map), {}, kind.near or NEAR
            local furthest = abs(left - x1) + abs(top - y1)
            local farX, farY = has(found.moves, "x") and far or 0, has(found.moves, "y") and far or 0
            for dy = -farY, farY do
                for dx = -farX, farX do
                    local newX, newY = left - x1 + dx, top - y1 + dy
                    local away = abs(dx) + abs(dy) + (dx ~= 0 and 0.5 or 0) + (dy < 0 and 0.1 or 0)
                    if away < furthest or away == 0 then list[#list + 1] = { newX, newY, away } end
                end
            end
            table.sort(list, function(a, b) return a[3] < b[3] or a[3] == b[3] and a[1] < b[1] end)
            for _, one in ipairs(list) do
                local dx, dy = one[1], one[2]
                if (not kind.fits or kind.fits(parts, map, x1 + dx, y1 + dy, found)) and join(map, at, kind, all, dx, dy) then
                    put(map, kind, all, dx, dy, isNew)
                    return dx, dy
                end
            end
        end

        -- Draws it by its own rules and looks where it is then.
        local function build(left, top, right, bottom)
            local changed, set, list = {}, map.set, {}
            map.set = function(x, y, tile)
                changed[key(x, y)] = true
                return set(x, y, tile)
            end
            kind.build(parts, map, left, top, right, bottom, found)
            map.set = set
            for k in pairs(changed) do list[#list + 1] = k end
            table.sort(list)
            local bestX, bestY, least
            for _, k in ipairs(list) do
                local x, y = split(k)
                if has(kind.letters, letterAt(map, x, y)) then
                    local far = abs(2 * x - left - right) + abs(2 * y - top - bottom)
                    if not least or far < least then bestX, bestY, least = x, y, far end
                    isNew[k] = letterAt(map, x, y)
                end
            end
            local new = bestX and parts.find(map, bestX, bestY)
            if new then return bestX, bestY, new.x1, new.y1 end
        end

        -- Only what is different: places that it loses and gets.
        local function stretch(left, top, right, bottom)
            local lost, added, isOwn = {}, {}, {}
            local base = kind.base or kind.letters:sub(1, 1)
            local function letterFor(x, y)
                if x < left or x > right or y < top or y > bottom then return end
                return type(base) == "string" and base or base(x - left, y - top, right - left + 1, bottom - top + 1)
            end
            for _, cell in ipairs(own) do
                local k = key(cell[1], cell[2])
                if letterFor(cell[1], cell[2]) then isNew[k] = cell[4] else lost[#lost + 1] = cell end
                isOwn[k] = true
            end
            take(map, lost, kind.leaves)
            fillBehind(map, kind, lost, isNew)
            for y = top, bottom do
                for x = left, right do
                    local isInside = x >= x1 and x <= x2 and y >= y1 and y <= y2
                    local letter = not isOwn[key(x, y)] and (not isInside or type(base) ~= "string") and letterFor(x, y)
                    if letter then added[#added + 1] = { x, y, letters[letter][1], letter } end
                end
            end
            return put(map, kind, added, 0, 0, isNew)
        end

        -- The same with a middle that is repeated.
        local function repeatMiddle(_, _, left, top, right, bottom)
            local at, list, isOwn, isDone, isBad = {}, {}, {}, {}, {}
            for _, cell in ipairs(own) do
                at[key(cell[1], cell[2])] = cell[3]
                isOwn[key(cell[1], cell[2])] = true
                if kind.avoids and has(kind.avoids, cell[4]) then isBad[cell[1]] = true end
            end
            local best -- the nearest good column to the middle
            for x = x1 + 1, x2 - 1 do
                if not isBad[x] and (not best or abs(2 * x - x1 - x2) < abs(2 * best - x1 - x2)) then best = x end
            end
            for y = top, bottom do
                for x = left, right do
                    local oldX = x1 + source(x - left, x2 - x1 + 1, right - left + 1, best and best - x1)
                    local oldY = y1 + source(y - top, y2 - y1 + 1, bottom - top + 1)
                    local tile = at[key(oldX, oldY)]
                    if tile then
                        list[#list + 1] = { x, y, tile }
                        isDone[key(x, y)] = true
                    end
                end
            end
            -- What goes with it stays where it was.
            for _, cell in ipairs(all) do
                local k = key(cell[1], cell[2])
                if not isOwn[k] and not isDone[k] and cell[1] >= left and cell[1] <= right then list[#list + 1] = cell end
            end
            return list
        end

        -- A place from which the same kind is found again.
        local function anchor(list, dx, dy)
            for _, cell in ipairs(list) do
                local x, y = cell[1] + dx, cell[2] + dy
                if has(kind.letters, letterAt(map, x, y)) then
                    local new = parts.find(map, x, y)
                    if new and new.kind == kind then return x, y end
                end
            end
        end

        function found.place(left, top, right, bottom)
            local isMoved = right - left == x2 - x1 and bottom - top == y2 - y1
            if not isMoved and kind.canStretch and not kind.canStretch(parts, map, left, top, right, bottom, found) then return end
            prepare()
            if isMoved and not (kind.build and kind.always) then
                take(map, all, kind.leaves)
                local dx, dy = moveTo(left, top)
                if not dx then return end
                fillBehind(map, kind, all, isNew)
                if kind.after then kind.after(parts, map, found, dx, dy, x1 + dx, x2 + dx) end
                tools.finishLines(map)
                local x, y = anchor(own, dx, dy)
                return x, y, x1 + dx, y1 + dy
            elseif kind.build then
                take(map, all, kind.leaves)
                local x, y, newLeft, newTop = build(left, top, right, bottom)
                if not x then return end
                fillBehind(map, kind, all, isNew)
                tools.finishLines(map)
                return x, y, newLeft, newTop
            elseif kind.shape or kind.middle then
                local list = (kind.shape or repeatMiddle)(parts, map, left, top, right, bottom, found)
                take(map, all, kind.leaves)
                if not list or not put(map, kind, list, 0, 0, isNew) then return end
                fillBehind(map, kind, all, isNew)
            elseif not stretch(left, top, right, bottom) then
                return
            end
            if kind.after then kind.after(parts, map, found, 0, 0, left, right) end
            tools.finishLines(map)
            local list = {}
            for y = top, bottom do
                for x = left, right do list[#list + 1] = { x, y } end
            end
            local x, y = anchor(list, 0, 0)
            return x, y, left, top
        end
        -- All of it has to stay where it was put, and nothing else may go away because of it.
        function found.check()
            local function canGo(letter) return kind.loses ~= nil and has(kind.loses, letter) end
            for k, letter in pairs(isNew) do
                local x, y = split(k)
                if tools.isEmpty(map, x, y) and not canGo(letter) then return false end
            end
            for k in pairs(map.touched) do
                if not isMine[k] and not isNew[k] then
                    local x, y = split(k)
                    local before, now = map.original(x, y), map.get(x, y)
                    if before ~= now and tools.isEmpty(map, x, y) and not tools.isPlain(before) and not canGo(parts.before(map, x, y)) then
                        return false
                    end
                end
            end
            return true
        end
        return found
    end

    -- A straight edge of something that isn't a rectangle.
    local function findEdge(map, kind, x, y)
        local set = kind.letters
        for i = 4, 1, -1 do -- first from above and below
            local dx, dy = STEPS[i][1], STEPS[i][2]
            local function isEdge(column, row)
                return has(set, letterAt(map, column, row)) and letterAt(map, column + dx, row + dy) == "."
            end
            if isEdge(x, y) then
                local alongX, alongY = abs(dy), abs(dx)
                local x1, y1, x2, y2 = x, y, x, y
                while isEdge(x1 - alongX, y1 - alongY) do x1, y1 = x1 - alongX, y1 - alongY end
                while isEdge(x2 + alongX, y2 + alongY) do x2, y2 = x2 + alongX, y2 + alongY end
                local found = {
                    brush = brushOf(kind), sides = "", edge = true, moves = dx == 0 and "y" or "x", x1 = x1, y1 = y1, x2 = x2, y2 = y2,
                }
                function found.place(left, top)
                    local far, cells = (left - x1) * dx + (top - y1) * dy, {}
                    for step = far > 0 and 1 or far + 1, far > 0 and far or 0 do
                        for along = 0, x2 - x1 + y2 - y1 do
                            local column, row = x1 + along * alongX + step * dx, y1 + along * alongY + step * dy
                            if far < 0 and not has(set, letterAt(map, column, row)) then return end
                            cells[#cells + 1] = { column, row, letters[kind.base or set:sub(1, 1)][1], letterAt(map, column, row) }
                        end
                    end
                    if far < 0 then take(map, cells, kind.leaves) elseif not put(map, kind, cells, 0, 0, {}) then return end
                    tools.finishLines(map)
                    return left + floor((x2 - x1) / 2), top + floor((y2 - y1) / 2)
                end
                return found
            end
        end
    end

    -- What this place is a part of. With `onLines` it's only something that begins or ends with a line, such as a bridge.
    function parts.find(map, x, y, onLines)
        local letter = letterAt(map, x, y)
        for _, kind in ipairs(kinds) do
            if has(kind.letters, letter) and (not onLines or letter == "|") then
                if kind.cells then
                    local cells, others, options = kind.cells(parts, map, x, y)
                    if cells then return describe(map, kind, cells, others, options) end
                else
                    local list, x1, y1, x2, y2 = parts.joined(map, x, y, kind.letters, kind.along, kind.largest)
                    local isWhole = list and #list == (x2 - x1 + 1) * (y2 - y1 + 1)
                    local found = not isWhole and kind.edges and findEdge(map, kind, x, y)
                    if found then return found end
                    if list then
                        found = describe(map, kind, list)
                        if not isWhole and not kind.middle then found.sides = "" end
                        return found
                    end
                end
            end
        end
    end
    return parts
end
