-- Brushes for games whose ground is made of pieces that follow each other, as in Lomax. See lib/pieces.lua and brush/README.md.
--
--     return include("chains") { tiles = include("villagetiles"), brushes = { ... } }
--
-- Fields of the level are those of lib/pieces.lua and:
--     layer         name of the set of tiles
--     brushes       { name =, name_PL =, icon =, ground = kind } paints ground, { ..., thing = name or list of names } puts a thing on it,
--                   { ..., thing = name of one of tiles.tall } one that goes from ground up to the mouse, or when it has no end in
--                   the air, down from the ground above the mouse. `below` of a kind of ground that nothing stands on is how many rows
--                   below its floor one sees it, so that the mouse paints its upper edge, and `ends` has names of the pieces that such
--                   ground should end with, when it has others too. With `flat` a stroke stays in the row where it began, for ground
--                   without slopes. { ..., rope = true, picture = { width =, tiles... } } ties ropes to poles, see lib/ropes.lua, and
--                   with twig = true it adds branches to tall things, see lib/twigs.lua
--     drop          how far down a thing looks for ground

local SIZES = 10
local MARGIN = 3 -- columns beside earth of other ground where ends of what it stands on are
local BESIDE = 3 -- how far from the mouse a thing stands without changing the ground
local ASIDE = 0.6 -- how bad it is when something tall is a column away from the mouse, against a row for its end
local TRIES = 12 -- places that are tried for something tall
local LESS = 0.01 -- how bad it is to take another one of those that look alike
local LONG = 48 -- columns that are painted anew when the mouse moves on
local SEEN = 3 -- rows that one has to see at least of something behind the lower edge of the map that is always as tall
local UNDER = 10 -- how far below ground the mouse can be for something to hang there that could also stand behind the lower edge
local NEXT = 4 -- how far from what was painted a thing may have to go, because it stands on an end of ground that isn't one any more
local FAR, FARTHER = 6, 18 -- how far from it the end of ground can change, and when it can't be done otherwise
-- How far below and above the floor of ground the mouse can go down for a stroke to go on with that ground, and how far from the level of a
-- ship in the air under its bow.
local DEEP, HIGH, LINE = 6, 2, 2
local ROUND = 2 -- how many columns at the end of ground can be lower than the rest
local WORTH = 5 -- how much worse the ground can be for each tile of the things that can stay on it then
local ROPE = { -- for the brush that makes ropes
    short = 4, half = 6, -- when the mouse moves less than so many columns it's a click, and how far on both sides of it a rope goes then
    reach = 60, off = 2, -- how far away poles can be for a click between them, and how many rows from the mouse the rope
    near = 4, far = 8, -- how far from the mouse a pole can be, and when there's no place for one there
    rows = 10, below = 4, -- how many rows from the mouse a knot can be, and how far below it the middle of the rope
    new = 9, higher = 4, -- how bad it is to make a new pole, and to make one higher, in rows
    first = 2, last = 0.5, -- how bad a row is where the mouse went down, and where it is now. A column is 2 and 1.
    unlike = 0.5, -- and when the rope goes down so many rows more or less than the mouse
    tries = 8, -- so many ways are tried
}
local RIDERS = { aside = 14, above = 48, below = 24 } -- how many tiles from something dragged objects can be that hold on to it
local EVERYWHERE, ON_EMPTY = 0, 1 -- what wmGetPaintOn returns, 2 is for only on tiles
local floor, ceil, min, max, abs, huge = math.floor, math.ceil, math.min, math.max, math.abs, math.huge

local terrain = include("terrain")
local key, split = terrain.key, terrain.split

return function(level)
    local pieces = include("pieces")(level)
    local ropes = pieces.ropes
    local spans, period, columnsOf, commit = level.spans, pieces.period, pieces.columnsOf, pieces.commit
    local drop = level.drop or 12
    local main -- the brush that paints ground
    for _, brush in ipairs(level.brushes) do
        if brush.ground and brush.ground ~= spans then main = main or brush end
        for name in (brush.ends or ""):gmatch("%S+") do
            brush.isEnd = brush.isEnd or {}
            brush.isEnd[name] = true
        end
    end

    local function whole(value) return floor(value + 0.5) end -- the editor gives numbers with a fraction

    local function isAllowed(s, x, y)
        local where = wmGetPaintOn and wmGetPaintOn() or EVERYWHERE
        if where == EVERYWHERE then return true end
        local tile = (wmGetTileBefore or wmGetTile)(s.map.plane, x, y)
        return tile == wmOUTOFBOUND or (where == ON_EMPTY) == (tile == wmEMPTY)
    end

    local twigs -- for things that can have branches
    for _, tall in ipairs(pieces.talls) do twigs = twigs or tall.twigs[1] and include("twigs")(pieces, isAllowed) or nil end

    -- What the mouse has painted since its button went down:
    --     number, plane, kind   which stroke it is, where and of what ground
    --     from, isNew           the place { x, y } where the button went down, and whether there was no ground
    --     rows, row, shift      { [column] = row of the floor there }, the first of these rows, and how far below it the mouse is
    --     old, new              tiles that were there before and that are there now, both by place
    --     isStill               the mouse has only been on the ground where the button went down
    local stroke
    local function numberOf() return wmGetStroke and wmGetStroke() or {} end -- without it each use is a stroke of its own
    local waiting = {} -- where the mouse has already been in the move that isn't painted yet
    local move = {} -- the last tall thing that the mouse has made, while its button is down
    -- Ends that the eraser has made where ground can't get any shorter: { variant = piece, x =, y = }. It leaves them until its button
    -- goes down again, because then everything up to the other end goes.
    local spared = {}

    -- Does it go on in these columns? What it has painted has to be on the map.
    local function goesOn(number, plane, brush, x1, y, x2)
        local isNear, isSame = false, stroke and stroke.number == number and stroke.plane == plane and stroke.kind == brush.ground
        for column = x1 - 1, isSame and x2 + 1 or -huge do
            local row = stroke.rows[column]
            isNear = isNear or row and (brush.flat or abs(row - y + stroke.shift) <= pieces.near)
        end
        for k, tile in pairs(isNear and stroke.new or {}) do
            local x, row = split(k)
            if wmGetTile(plane, x, row) ~= tile then return false end
        end
        return isNear
    end

    -- The same as s.depthAt, also right above the floor and under an end of flat ground that goes up, such as the bow of a ship.
    local function depthNear(s, x, y, isFlat)
        local depth, kind = s.depthAt(x, y)
        for up = 1, depth and 0 or HIGH do
            local own, other = s.depthAt(x, y + up)
            if own == 0 then return -up, other end
        end
        if depth or not isFlat then return depth, kind end
        s.look(x, y - 2 * DEEP, x, y)
        for _, chain in ipairs(s.chains) do
            local column = columnsOf(chain)[x]
            if column and column[7] and column[1] and column[1] < y and abs(y - column[7]) <= LINE then return y - column[7], column[2] end
        end
    end

    -- When the mouse goes down on the side of ground, a stroke goes on with that one, so its floor is the floor and not the row of the
    -- mouse. Returns how many rows are between them, nothing when that's too far to see it, because then the stroke begins where the mouse
    -- leaves that ground, and whether any ground is there, other than clouds. `below` is for ground that nothing stands on, one paints its
    -- upper edge.
    local function shiftAt(s, brush, x1, y, x2)
        local kind, instead, middle = brush.ground, level.instead or {}, floor((x1 + x2) / 2)
        for _, x in ipairs(brush.below and {} or { middle, x1, x2 }) do
            local depth, other = depthNear(s, x, y, brush.flat)
            if depth and (other == kind or other == instead[kind] or instead[other] == kind) then
                return depth <= DEEP and depth or nil, true
            end
        end
        local depth, other = s.depthAt(middle, y)
        return brush.below or 0, depth ~= nil and (other ~= spans or kind == spans)
    end

    -- The floor of an area that is filled with ground: { [column] = row }. Where the upper edge of the area is in ground already or all of it
    -- is right above its floor, that one goes on, otherwise it's this edge, except for flat ground. Returns nothing when there's ground
    -- already in each column, and whether there's none in any of them.
    local function levelsOf(s, brush, x1, y1, x2, y2)
        local kind, instead, floors, levels, isNew, isInside = brush.ground, level.instead or {}, {}, {}, true, not brush.below
        for x = x1 - ROUND, x2 + ROUND do
            local depth, other = depthNear(s, x, y1, brush.flat)
            if depth and depth < 0 and y1 - depth <= y2 then depth = nil end
            local isSame = depth and not brush.below and (other == kind or other == instead[kind] or instead[other] == kind)
            local isBeside = x < x1 or x > x2
            floors[x], isInside = isSame and depth <= DEEP and y1 - depth or nil, isInside and (isBeside or isSame)
            isNew = isNew and (isBeside or not depth or other == spans and kind ~= spans)
        end
        s.look(x1, y1, x2, y2)
        for _, chain in ipairs(s.chains) do
            for x = x1, x2 do
                local column = columnsOf(chain)[x]
                local row = column and column[2] ~= spans and column[1]
                if row and row >= y1 and row <= y2 then
                    isNew = false
                    if brush.flat and column[2] == kind then floors[x] = floors[x] or column[7] or row end
                end
            end
        end
        -- How high ground goes on beyond its last column.
        local function beyond(x, side)
            local row = x >= x1 and x <= x2 and floors[x] or nil
            for column = x, row and x + side * ROUND or x - side, side do row = min(row, floors[column] or huge) end
            return row
        end
        for x = x1, x2 do
            levels[x] = floors[x]
            for far = 1, levels[x] and 0 or x2 - x1 do levels[x] = levels[x] or beyond(x - far, -1) or beyond(x + far, 1) end
        end
        return not isInside and levels or nil, isNew
    end

    -- Is the mouse still on the ground where its button went down, as far below its floor as there?
    local function isStill(s, from, shift, brush, places)
        local up = max(0, -shift)
        local _, ground = s.find(from[1], from[2] + up)
        for _, place in ipairs(ground and places or {}) do
            local y = place[2] + up
            for x = place[1], place[3] do if not s.depthAt(x, y) or select(2, s.find(x, y)) ~= ground then return false end end
            if not brush.flat and s.depthAt(floor((place[1] + place[3]) / 2), y) ~= shift + up then return false end
        end
        return ground ~= nil and not brush.below
    end

    -- Ends of ground, or islands between clouds, that aren't where they were, although they are this far from these columns: a list of
    -- columns.
    local function farEnds(s, list, first, final, far)
        local isThere, isFloor, result = {}, {}, {}
        for _, chain in ipairs(list) do
            isThere[chain] = true
            for x, column in pairs(columnsOf(chain)) do if column[1] then isFloor[key(x, column[1])] = true end end
        end
        for _, chain in ipairs(s.chains) do
            local columns, ends = columnsOf(chain), {}
            for x = spans and not isThere[chain] and chain.x1 or huge, chain.x2 do
                if columns[x] and columns[x][2] ~= spans then ends[#ends + 1] = { x, 1 } end
            end
            if not spans and not isThere[chain] then ends = { { chain.x1, 1 }, { chain.x2, -1 } } end
            for _, one in ipairs(ends) do
                local x, step = one[1], one[2]
                while columns[x] and not columns[x][1] do x = x + step end -- the last column of an end may have no floor
                local isFar = columns[x] and (x < first - far or x > final + far)
                if isFar and not isFloor[key(x, columns[x][1])] then result[#result + 1] = x end
            end
        end
        return result
    end

    -- Ground is painted anew each time the mouse moves: from what was there before, through all places where the mouse has been. So it
    -- doesn't matter what it looked like on the way, or that there was no room for it yet. `uses` = { { x1, y, x2 }, ... } are the new
    -- places, the mouse is at the last one. An area { x1, y, x2, y2 } is filled at once, what is ground in it already stays.
    local function paintGround(plane, brush, uses)
        local all, kind, places, bottom, levels = pieces.open(plane), brush.ground, {}, uses[1][4], {}
        for _, use in ipairs(uses) do
            local x1, y, x2 = use[1], use[2], use[3]
            while x1 <= x2 and not isAllowed(all, x1, y) do x1 = x1 + 1 end
            while x1 <= x2 and not isAllowed(all, x2, y) do x2 = x2 - 1 end
            x1, x2 = max(0, x1), min(all.map.width - 1, x2)
            if x1 <= x2 then places[#places + 1] = { x1, y, x2 } end
        end
        local number, last = numberOf(), nil
        while places[1] and not last do
            local x1, y, x2 = places[1][1], places[1][2], places[1][3]
            last = not bottom and goesOn(number, plane, brush, x1, y, x2) and stroke
            if not last then
                local shift, isOnGround = shiftAt(all, brush, x1, y, x2)
                if bottom then
                    levels, isOnGround = levelsOf(all, brush, x1, y, x2, bottom)
                    shift, isOnGround = levels and (brush.below or 0), not isOnGround
                end
                local from = { floor((x1 + x2) / 2), y }
                last = shift and { rows = {}, old = {}, new = {}, shift = shift, from = from, isNew = not isOnGround, isStill = not bottom }
                if not last then table.remove(places, 1) end
            end
        end
        if not last then return end
        local from, shift, row = last.from, last.shift, last.row or places[1][2] - last.shift
        local isNew, isOnIt = last.isNew, last.isStill and isStill(all, from, shift, brush, places)
        local function strokeWith(rows, old, new)
            return {
                number = number, plane = plane, kind = kind, from = from, isNew = isNew, rows = rows, row = row, shift = shift, old = old,
                new = new, isStill = isOnIt,
            }
        end
        for _, place in ipairs(places) do place[2] = brush.flat and row or place[2] - shift end

        -- What is far behind stays as it is.
        local isLong, rows, first, final = false, {}, huge, -huge
        for _, place in ipairs(places) do first, final = min(first, place[1]), max(final, place[3]) end
        for column in pairs(last.rows) do isLong = isLong or column < final - LONG or column > first + LONG end
        for column, row in pairs(last.rows) do
            if not isLong or column >= first - 3 * period and column <= final + 3 * period then rows[column] = row end
        end

        -- Paints from the map without `old`, through `rows` and the columns where the mouse is.
        local x1, y, x2 = places[#places][1], places[#places][2], places[#places][3]
        local function try(old, rows)
            local new, first, final = strokeWith({}, {}, {}), x1, x2
            for column, row in pairs(rows) do new.rows[column], first, final = row, min(first, column), max(final, column) end
            for column = x1, x2 do new.rows[column] = levels[column] or y end
            -- Where it may not paint between them, it's not one stroke.
            for column = first, final do if not new.rows[column] then return false end end
            -- The floor of ground changes only when the button went down on ground. Otherwise it can only get longer, also when the
            -- mouse has already been elsewhere, because it would push other ground away bit by bit.
            local isKept = isNew or next(rows) == nil and next(last.rows) ~= nil
            -- Was the mouse there, or is it in the area?
            local function isHit(column, row)
                if bottom then return column >= x1 and column <= x2 and row >= y + shift and row <= bottom end
                return new.rows[column] == row - shift
            end
            -- Changes the ground. Things can go when the mouse was on them, or when they were on ground that is changed, right where it
            -- was painted. Where others would go, the ground stays as it is. With a limit, which is how bad the ground can be, the second
            -- kind stays too. Returns the scene with the new ground, how bad it is, how much the things are worth that have gone, and the
            -- columns that had to stay, with those of these things. `fixed` are such columns that are known already.
            local found, begun -- what was found at first, when ends of ground are too far away, and the same when it goes on from there
            local function change(far, limit, fixed)
                local s, isFirst, isMore, isDone, cost, worth = begun and begun.s, not fixed, true, false, 0, 0
                if not s then
                    s = pieces.open(plane)
                    s.map.undo(old)
                    for column, row in pairs(new.rows) do
                        for i = row + shift, bottom and column >= x1 and column <= x2 and bottom or row + shift do s.map.allow(column, i) end
                    end
                end
                fixed = fixed or {}
                local function keep(x) isMore, fixed[x] = isMore or not fixed[x], true end
                local gone = {}
                while isMore and not isDone do
                    isMore, worth = false, 0
                    local list, price, _ = begun and begun.list, begun and begun.price, nil
                    if not list then
                        list, _, price = pieces.paint(s, kind, first, final, new.rows, {
                            from = x1, to = x2, ends = brush.isEnd, isKept = isKept, isNew = isNew, isJoined = not isNew, canStay = true,
                            fixed = next(fixed) and fixed, limit = limit,
                        })
                    end
                    begun = nil
                    local isThere = {}
                    for _, chain in ipairs(list or {}) do isThere[chain] = true end
                    local function mayGo(thing)
                        local isOnChanged = thing.chain ~= nil and not isThere[thing.chain]
                        for _, cell in ipairs((isKept or not isOnChanged) and thing.variant.cells or {}) do
                            if isHit(thing.x + cell[1], thing.y + cell[2]) then return true end
                        end
                        if not isKept and isOnChanged and thing.x <= final + NEXT and thing.x + #thing.variant.on > first - NEXT then
                            worth = worth + WORTH * #thing.variant.cells
                            gone[#gone + 1] = thing
                            if not limit then return true end
                        end
                        for x = thing.x, thing.x + #thing.variant.on - 1 do keep(x) end
                    end
                    local ends = list and farEnds(s, list, first, final, far) or {}
                    if #ends > 0 then found = found or isFirst and { s = s, list = list, price = price } or {} end
                    for _, x in ipairs(ends) do keep(x) end
                    isDone, cost, isFirst = list and #ends == 0 and commit(s, list, s.things, false, mayGo), price, false
                end
                for _, thing in ipairs(gone) do for x = thing.x, thing.x + #thing.variant.on - 1 do fixed[x] = true end end
                return isDone and s, cost, worth, fixed
            end
            local far = FAR
            local s, cost, worth, fixed = change(far)
            if not s and found then
                far, begun = FARTHER, found
                s, cost, worth, fixed = change(far)
            end
            s = s and worth > 0 and change(far, cost + worth, fixed) or s
            if not s then return false end
            if ropes then ropes.follow(s.map, 0, 0, true) end
            s.map.settle()
            for k in pairs(s.map.touched) do
                local x, row = split(k)
                local before, now = old[k] or s.map.original(x, row), s.map.get(x, row)
                if before ~= now then new.old[k], new.new[k] = before, now end
            end
            s.map.place()
            stroke = new
            return true
        end

        local isOnlyNew = next(rows) == nil and #places == 1
        for _, place in ipairs(places) do for column = place[1], place[3] do rows[column] = place[2] end end
        local function stay() stroke = strokeWith(rows, last.old, last.new) end
        if isOnIt then return stay() end
        if not isOnlyNew and try(isLong and {} or last.old, rows) then return end
        if #places > 1 then
            -- There's no room for all of it at once, but maybe for a part.
            local halves = { {}, {} }
            for i, use in ipairs(uses) do table.insert(halves[2 * i > #uses and 2 or 1], use) end
            for _, half in ipairs(halves) do paintGround(plane, brush, half) end
        elseif not try({}, {}) then
            stay()
        end
    end

    -- Other things without some of them, and maybe with a new one. `known` as in pieces.replace.
    local function without(s, gone, new)
        local list = { new, known = #s.things }
        for _, thing in ipairs(s.things) do if not gone[thing] then list[#list + 1] = thing end end
        return list
    end

    -- When the best place of a thing is where it is already, it stays there.
    local function isSamePlace(place, old)
        return old and place.variant == old.variant and place.x == old.x and place.y == old.y
    end

    -- Puts a thing on ground as near as possible to a place under which it was asked for. `old` is where it was. Returns it.
    local function put(s, names, x, y, most, old)
        local places = {}
        for _, chain in ipairs(s.chains) do
            local columns = columnsOf(chain)
            for index, name in ipairs(names) do
                for left = floor(x) - 2 * period, floor(x) + 2 * period do
                    local under = columns[left]
                    if under and under[1] and under[1] >= y - 2 and under[1] <= y + drop then
                        local variant = pieces.findVariant(s.map, name, columns, left)
                        if variant then
                            local far = abs(left + (#variant.on - 1) / 2 - x) + abs(under[1] - y) * 0.3
                            if far <= most then
                                local allowed = true
                                for _, cell in ipairs(variant.cells) do
                                    allowed = allowed and isAllowed(s, left + cell[1], under[1] + cell[2])
                                end
                                if allowed then
                                    places[#places + 1] = {
                                        variant = variant, x = left, y = under[1], chain = chain, isNew = true, isMoved = true, far = far,
                                        index = index,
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
            if a.x ~= b.x then return a.x < b.x end
            return a.index < b.index
        end)
        for _, place in ipairs(places) do
            if isSamePlace(place, old) then return old end
            local isFree = true
            for _, one in ipairs(s.obstacles(place.variant, place.x, place.y) or { {} }) do
                isFree = isFree and (one[1] == place.chain or one[1] == old)
            end
            place.came, place.canBeCut = old, true
            if isFree and commit(s, s.chains, without(s, { [old or 0] = true }, place), old ~= nil) then return place end
        end
    end

    -- Puts a thing on the first ground below a place. The ground can change a bit to make room for it, and where there's none a new
    -- thing brings its own. Returns the thing.
    local function bring(s, names, x, y, old)
        local column, ground, row = floor(x), nil, nil
        s.look(column - 2 * period - 12, y - 2, column + 2 * period + 12, y + drop + 2)
        s.look(column - 2 * period - 12, y - 2 - pieces.highest, column + 2 * period + 12, y - 3)
        -- Something that was there already goes to other ground without changing it, if there's a place for it. What is only on the side
        -- of ground doesn't change that either.
        local isLow = pieces.isLow(names[1])
        local most = old and period + 2 or isLow and BESIDE + 1 or BESIDE
        local place = put(s, names, x, y, most, old)
        if place or isLow then return place end
        for _, chain in ipairs(s.chains) do
            local under = columnsOf(chain)[column]
            if under and under[1] and under[2] ~= spans and under[1] >= y - 2 and under[1] <= min(y + drop, (row or huge) - 1) then
                ground, row = chain, under[1]
            end
        end
        if ground or not old then
            local list, own = pieces.found(s, names, column, row or y, ground)
            if own then own.came, own.canBeCut = old, true end
            if list and commit(s, list, without(s, { [old or 0] = true }, own), old ~= nil) then return own end
        end
        return most < period + 2 and put(s, names, x, y, period + 2, old) or nil
    end

    local function placeThing(plane, names, x, y)
        local s = pieces.open(plane)
        s.map.allow(x, y)
        local thing, ground = s.find(x, y)
        if thing and thing.variant then
            for _, name in ipairs(names) do if thing.variant.name == name then return end end
        end
        -- What is only on the side of the ground goes there when the mouse is on it.
        local under = ground and pieces.isLow(names[1]) and columnsOf(ground)[x]
        if bring(s, names, x, under and under[1] or y) then s.map.place() end
    end

    local function middleOf(left, on) return left + (#on - 1) / 2 end

    -- Is there room for something tall in a place, { variant =, x =, y =, chain = }? `old` is where it was.
    local function hasRoom(s, chains, place, old)
        local ceiling, from = pieces.talls.ceiling(chains, place), place.chain.from or {}
        local function isOwn(object) return object == place.chain or object == ceiling or object == old or from[object] end
        for _, one in ipairs(s.obstacles(place.variant, place.x, place.y) or { {} }) do
            if not isOwn(one[1]) then return false end
        end
        for _, cell in ipairs(place.variant.cells) do
            local x, y = place.x + cell[1], place.y + cell[2]
            local object, ground = s.find(x, y)
            if cell.isSoft and object and not isOwn(object) and not isOwn(ground) then return false end
            if not cell.isSoft and not isAllowed(s, x, y) then return false end
        end
        return true
    end
    -- Something tall gets a new place, `old` is where it was. Returns the best of these places that there is room for: lists of
    -- { variant =, x =, y =, chain =, far = }, less is better.
    local function putTall(s, chains, places, old)
        table.sort(places, function(a, b)
            if a.far ~= b.far then return a.far < b.far end
            if a.x ~= b.x then return a.x < b.x end
            if a.y ~= b.y then return a.y < b.y end
            return a.variant.index < b.variant.index
        end)
        local count = 0
        for _, place in ipairs(places) do
            if isSamePlace(place, old) then return old end
            if count < TRIES and hasRoom(s, chains, place, old) then
                place.isNew, place.isMoved, place.came, place.canBeCut, count = true, true, old, true, count + 1
                if commit(s, chains, without(s, { [old or 0] = true }, place), true) then return place end
            end
        end
    end
    -- Adds all heights that it can have in a place to a list of places. `top` is where it should end.
    local function addHeights(places, chains, chain, tall, foot, x, y, top, far)
        for _, one in ipairs(pieces.talls.heights(chains, tall, foot, x, y, top)) do
            places[#places + 1] = { variant = one.variant, x = x, y = y, chain = chain, far = far + one.far, top = one.top }
        end
        return places
    end

    -- Adds all ways in which something without an end in the air can go down from ground: to other ground, or behind the lower edge of the
    -- map. `left` is the column where its lists begin, and `floorRow` is where the floor of that ground should be, or nothing.
    local function addUnder(places, s, ground, tall, left, far, floorRow)
        local talls, columns = pieces.talls, columnsOf(ground)
        for i, one in ipairs(talls.kinOf(tall)) do
            for _, join in ipairs(one.joins) do
                local y = talls.rowOn(columns, join.on, left + join.x)
                local off = y and floorRow and abs(y - floorRow) or 0
                if y and off <= BESIDE then
                    local variant = talls.hang(s.map, one, join, y)
                    places[#places + 1] = variant and {
                        variant = variant, x = left + join.x, y = y, chain = ground, far = far + off + i * LESS,
                    }
                    for _, foot in ipairs(one.feet) do
                        local x = left + foot.x
                        for _, chain in ipairs(s.chains) do
                            local row = talls.rowOn(columnsOf(chain), foot.on, x)
                            for _, height in ipairs(row and row > y and talls.heights({ ground }, one, foot, x, row, y) or {}) do
                                places[#places + 1] = height.variant.join == join and {
                                    variant = height.variant, x = x, y = row, chain = chain, far = far + off,
                                } or nil
                            end
                        end
                    end
                end
            end
        end
    end
    -- The column where the lists of such a thing begin, and the floor of the ground above it there.
    local function startOf(thing)
        local variant = thing.variant
        return thing.x - (variant.stands or variant.join).x, thing.y + variant.first - variant.join.y
    end

    -- Has the mouse made a thing since its button went down?
    local function isMadeNow(s, thing)
        for _, cell in ipairs(wmGetTileBefore and thing.variant.cells or {}) do
            local x, y = thing.x + cell[1], thing.y + cell[2]
            local tile, isTied = s.map.get(x, y), ropes and s.map.ropeAt(x, y, true)
            if not isTied and tile ~= wmOUTOFBOUND and tile ~= wmGetTileBefore(s.map.plane, x, y) then return true end
        end
        return false
    end

    -- All tiles of something without ground, those that aren't as usual come last.
    local function cellsOf(loose)
        local list = {}
        for _, cells in ipairs { loose.variant.cells, loose.more or {} } do
            for _, cell in ipairs(cells) do list[#list + 1] = cell end
        end
        return list
    end
    -- Puts something tall that needs no ground in a place, with its first row there: { variant =, x =, y =, isLoose = true }, or nothing
    -- when it isn't empty. It can't be beside something unknown, and what the edges of the map leave of it has to be in one piece.
    -- `isOwn` are places as { [key] = true } that don't matter, and `more` its tiles that aren't as usual.
    local function putFree(s, tall, x, y, isOwn, more)
        local map, variant, left, count = s.map, pieces.talls.free(s.map, tall, y), {}, 0
        if not variant or map.get(x + variant.tip, y) == wmOUTOFBOUND then return end
        local loose = { variant = variant, x = x, y = y, more = more, isLoose = true }
        for _, cell in ipairs(cellsOf(loose)) do
            local cellX, cellY = x + cell[1], y + cell[2]
            local tile = map.get(cellX, cellY)
            if tile ~= wmOUTOFBOUND then
                if tile ~= wmEMPTY and not isOwn[key(cellX, cellY)] or not isAllowed(s, cellX, cellY) then return end
                if map.isInWay(cellX, cellY) then return end
                for _, side in ipairs(pieces.AROUND) do
                    local nextX, nextY = cellX + side[1], cellY + side[2]
                    if not isOwn[key(nextX, nextY)] and s.isUnknown(nextX, nextY) then return end
                end
                count = count + (left[key(cellX, cellY)] and 0 or 1)
                left[key(cellX, cellY)] = true
            end
        end
        local next = { { x + variant.tip, y } }
        for _, place in ipairs(next) do -- which gets longer
            local k = key(place[1], place[2])
            for _, side in ipairs(left[k] and pieces.AROUND or {}) do next[#next + 1] = { place[1] + side[1], place[2] + side[2] } end
            left[k], count = nil, left[k] and count - 1 or count
        end
        return count == 0 and loose or nil
    end
    local function drawLoose(map, loose)
        for _, cell in ipairs(cellsOf(loose)) do
            local x, y = loose.x + cell[1], loose.y + cell[2]
            if map.get(x, y) ~= wmOUTOFBOUND then map.set(x, y, cell[3]) end
        end
    end
    -- Takes some of them from the map, others that they are in front of are whole then.
    local function clearLoose(map, list)
        local isGone = {}
        for _, loose in ipairs(list) do
            isGone[loose] = true
            for _, cell in ipairs(cellsOf(loose)) do
                local x, y = loose.x + cell[1], loose.y + cell[2]
                if map.get(x, y) ~= wmOUTOFBOUND then map.set(x, y, wmEMPTY) end
            end
        end
        for _, loose in ipairs(list) do
            for _, cell in ipairs(loose.under or {}) do
                if not isGone[cell[4]] then map.set(loose.x + cell[1], loose.y + cell[2], cell[3]) end
            end
        end
    end

    local function placesOf(object)
        local list = {}
        for _, cell in ipairs(cellsOf(object)) do list[#list + 1] = { object.x + cell[1], object.y + cell[2] } end
        return list
    end
    -- When something unknown has been taken from places of the map, { { x, y }, ... }, what it was in front of is whole there, and what
    -- is beside them isn't cut off. Returns places where something still is, see pieces.commit, or nil when nothing could be changed.
    local function heal(map, places)
        local s = pieces.open(map.plane, map)
        for _, place in ipairs(places) do
            s.look(place[1] - 1, place[2] - 1, place[1] + 1, place[2] + 1)
            if map.get(place[1], place[2]) == wmEMPTY then s.cleared[key(place[1], place[2])] = true end
        end
        return #places > 0 and commit(s, s.chains, s.things) and s.cuts or nil
    end
    -- The same, and a few other unknown tiles go too when they are cut off, `cuts` has more places where that can be.
    local function restore(map, places, cuts)
        for _ = 1, 5 do
            cuts = heal(map, places) or cuts
            local s = pieces.open(map.plane, map)
            places = {}
            local isDone = {}
            for _, cut in ipairs(cuts or {}) do
                local object, ground = s.find(cut[1], cut[2])
                if not object and not ground and map.get(cut[1], cut[2]) ~= wmEMPTY then object = s.looseAt(cut[1], cut[2]) end
                if object and object.variant and object.variant.isStrange and not isDone[object] then
                    isDone[object] = true
                    local isFew = #object.variant.cells <= pieces.STRANGE.few
                    for _, place in ipairs(isFew and placesOf(object) or {}) do places[#places + 1] = place end
                end
            end
            if #places == 0 then return end
            for _, place in ipairs(places) do
                if map.get(place[1], place[2]) ~= wmOUTOFBOUND then map.set(place[1], place[2], wmEMPTY) end
            end
            cuts = nil
        end
    end
    -- A few unknown tiles can be only an unusual look of ground. Returns the ground behind them, with its column nearest to a place.
    local function groundBehind(s, object, x, y)
        local places, count, best, least = placesOf(object), 0, nil, huge
        local cells, owners = pieces.behind(s, object)
        for _, place in ipairs(#places <= pieces.STRANGE.few and places or {}) do
            local k = key(place[1], place[2])
            local owner, far = owners[k], abs(place[1] - x) + abs(place[2] - y)
            count = count + (cells[k] and 1 or 0)
            if owner and not owner.variant and far < least then best, least = { owner, place[1] }, far end
        end
        if best and count * 2 >= #places and best[1][1][1].kind ~= spans then return best[1], best[2] end
    end

    -- Something tall without ground gets higher, its rows that repeat do so `count` times more. Returns it when there's room.
    local function raiseLoose(s, loose, count)
        local tall, own, more = loose.variant.tall, {}, {}
        local aside, higher = count * tall.lean, count * #tall.again
        local isOwn, isTwig = {}, {}
        for _, cell in ipairs(loose.variant.cells) do isOwn[key(cell[1], cell[2])] = true end
        -- Branches stay where they are, but one that began in its end can look otherwise now.
        local places = twigs and pieces.talls.twigPlaces(pieces.talls.free(s.map, tall, loose.y - higher)) or {}
        for _, twig in ipairs(twigs and pieces.talls.twigsOn(s.map, loose) or {}) do
            for _, place in ipairs(places) do
                local isIt = place.twig == twig.twig and place[1][2] == twig[1][2] + higher
                for _, cell in ipairs(isIt and place or {}) do more[#more + 1] = { cell[1], cell[2], cell[3] } end
            end
            for _, cell in ipairs(twig) do isTwig[key(cell[1], cell[2])] = true end
        end
        for _, cell in ipairs(loose.more) do
            -- Its old end goes, and what is unusual in it.
            if not isTwig[key(cell[1], cell[2])] and (cell[2] >= #tall.top or not isOwn[key(cell[1], cell[2])]) then
                more[#more + 1] = { cell[1] - aside, cell[2] + higher, cell[3] }
            end
        end
        for _, place in ipairs(placesOf(loose)) do own[key(place[1], place[2])] = true end
        clearLoose(s.map, { loose })
        local place = putFree(pieces.open(s.map.plane, s.map), tall, loose.x + aside, loose.y - higher, own, more)
        if place then drawLoose(s.map, place) end
        return place
    end

    -- Something tall that can stand without ground ends at the mouse, and goes with it as long as its button is down. It stands on ground
    -- further down when there's some for it there, and otherwise behind the lower edge of the map.
    local function placeFree(plane, tall, x, y)
        local s, made, old = pieces.open(plane), move.tall, nil
        local talls, tip = pieces.talls, tall.tip
        if #tall.again == 0 then y, tip = max(s.map.height - #tall.top, min(y, s.map.height - SEEN)), floor(tall.width / 2) end
        local function look()
            local reach = period + tall.width + abs(tall.lean) * ceil((s.map.height - y) / max(1, #tall.again))
            s.look(max(0, x - reach), y - 2, min(s.map.width - 1, x + reach), s.map.height - 1)
        end
        look()
        made = made and made.plane == plane and made.variant and made.variant.tall == tall and made
        for _, thing in ipairs(made and (made.isLoose and { s.looseAt(made.x + made.variant.tip, made.y) or nil } or s.things) or {}) do
            if talls.isAlike(s.map, thing, made) and isMadeNow(s, thing) then old = thing end
        end
        local function finish(place)
            if not place then return false end
            move.tall = { plane = plane, variant = place.variant, x = place.x, y = place.y, isLoose = place.isLoose }
            s.map.place()
            return true
        end

        -- The one that is there already gets taller.
        local mine
        for _, thing in ipairs(old and {} or s.things) do
            if thing.variant.tall == tall and thing.variant.stands then
                local far = abs(thing.x + talls.columnAt(thing.variant, y - thing.y) - x)
                if y <= thing.y and far <= BESIDE and (not mine or far < mine.far) then mine = { thing = thing, far = far } end
            end
        end
        if mine then
            local places, higher, thing = {}, {}, mine.thing
            addHeights(places, s.chains, thing.chain, tall, thing.variant.stands, thing.x, thing.y, y, 0)
            for _, place in ipairs(places) do if place.top < thing.y + thing.variant.first then higher[#higher + 1] = place end end
            if y < thing.y + thing.variant.first then finish(putTall(s, s.chains, higher, thing)) end
            return
        end
        local own = {}
        for step = 0, old and -1 or 2 * BESIDE do
            local column, row = x + (step % 2 == 0 and 1 or -1) * floor((step + 1) / 2), y
            while s.map.get(column, row) == wmEMPTY do row = row + 1 end
            local loose = s.map.get(column, row) ~= wmOUTOFBOUND and s.looseAt(column, row)
            if loose and loose.variant.tall == tall then
                local count = #tall.again > 0 and floor((loose.y - y) / #tall.again + 0.5) or 0
                if count > 0 then finish(raiseLoose(s, loose, count)) end
                return
            end
        end
        if old and old.isLoose then
            for _, place in ipairs(placesOf(old)) do own[key(place[1], place[2])] = true end
            clearLoose(s.map, { old })
            s = pieces.open(plane, s.map)
            look()
        end
        local before = old and not old.isLoose and old or nil
        local function around(least, most)
            local places = {}
            for _, chain in ipairs(s.chains) do
                for left = chain.x1, chain.x2 do
                    for _, foot in ipairs(tall.feet) do
                        local row = talls.rowOn(columnsOf(chain), foot.on, left)
                        for _, one in ipairs(row and row >= y - 2 and talls.heights(s.chains, tall, foot, left, row, y) or {}) do
                            local aside, isNear = abs(left + one.variant.tip - x), one.far <= #tall.again or one.variant.count == 0
                            if aside >= least and aside <= most and isNear then
                                places[#places + 1] = {
                                    variant = one.variant, x = left, y = row, chain = chain, far = one.far + aside * ASIDE + (foot.cost or 0),
                                }
                            end
                        end
                    end
                end
            end
            return finish(putTall(s, s.chains, places, before))
        end
        if around(0, BESIDE) then return end
        if before then
            for _, cell in ipairs(before.variant.cells) do own[key(before.x + cell[1], before.y + cell[2])] = true end
        end
        for step = 0, 2 * BESIDE do
            local place = putFree(s, tall, x + (step % 2 == 0 and 1 or -1) * floor((step + 1) / 2) - tip, y, own)
            if place then
                if before and not commit(s, s.chains, without(s, { [before] = true }), true) then return end
                drawLoose(s.map, place)
                finish(place)
                return
            end
        end
        around(BESIDE + 1, 2 * BESIDE + 1)
    end

    -- Something tall stands on the first ground below the mouse and ends at the mouse, or at other ground near it. The one that is there
    -- already gets taller. Where there's no ground below, it hangs down to the edge of the map. When it can stand behind this edge, it
    -- only hangs from ground that is right above the mouse.
    local function placeTall(plane, tall, x, y)
        local s = pieces.open(plane)
        -- One that the mouse has just made there goes as soon as there's ground for it.
        local last = move.tall
        local loose = last and last.isLoose and last.plane == plane and s.looseAt(last.x + last.variant.tip, last.y)
        if loose and loose.variant.tall == tall and pieces.talls.isAlike(s.map, loose, last) and isMadeNow(s, loose) then
            clearLoose(s.map, { loose })
            s = pieces.open(plane, s.map)
        end
        local map, talls, on, side = s.map, pieces.talls, tall.feet[1].on, period + 2
        local first, last = max(0, x - side - #on), min(map.width - 1, x + side + #on)
        local deepest = #tall.again > 0 and map.height or y + drop
        -- The floor of the first ground on the way from a row down or up, as { ground, row }.
        local function floorFrom(column, row, step)
            while row >= 0 and row < map.height and row <= deepest do
                local _, ground = s.find(column, row)
                local under = ground and columnsOf(ground)[column]
                if under and under[1] and (step < 0 or under[1] >= y - 2) then return { ground, under[1] } end
                row = row + step
            end
        end
        local function finish(place)
            if not place then return false end
            move.tall = { plane = plane, x = place.x, y = place.y }
            map.place()
            return true
        end

        s.look(first, y - pieces.highest, last, y + 2)
        local below, old = {}, nil
        for column = first, last do below[column] = floorFrom(column, max(0, y - 2), 1) end
        local made = move.tall
        made = made and made.plane == plane and abs(middleOf(made.x, on) - x) <= BESIDE + 1 and s.find(made.x + tall.middle, made.y - 1)
        if made and made.variant and made.variant.tall == tall and isMadeNow(s, made) then
            local above = floorFrom(made.x + tall.middle, made.y + made.variant.first - 1, -1)
            -- In the ground above it the mouse still belongs to this one.
            if not above or y >= above[2] then old = made end
        end
        for _, thing in ipairs(old and {} or s.things) do
            local under = thing.variant.tall == tall and thing.variant.stands and below[thing.x + tall.middle]
            local far = abs(middleOf(thing.x, on) - x)
            if under and under[2] == thing.y and under[1] == thing.chain and far <= BESIDE then
                if not old or far < abs(middleOf(old.x, on) - x) then old = thing end
            end
        end
        if old then
            local places, higher = addHeights({}, s.chains, old.chain, tall, old.variant.stands, old.x, old.y, y, 0), {}
            for _, place in ipairs(places) do if place.top < old.y + old.variant.first then higher[#higher + 1] = place end end
            if y < old.y + old.variant.first then finish(putTall(s, s.chains, higher, old)) end
            return
        end
        local thing = s.find(x, y)
        if thing and thing.variant and thing.variant.tall == tall then return end

        local under = below[x]
        local function around(most)
            local places = {}
            for left = max(0, first), last - #on + 1 do
                local far = abs(middleOf(left, on) - x)
                local one = far <= most and (under and below[left] or not under and floorFrom(left, y, -1))
                if one and not under and tall.free and y - one[2] > UNDER then one = nil end
                for _, rows in ipairs(one and (under and tall.feet or tall.joins) or {}) do
                    if talls.rowOn(columnsOf(one[1]), rows.on, left) == one[2] then
                        if under then
                            addHeights(places, s.chains, one[1], tall, rows, left, one[2], y, far * ASIDE + (rows.cost or 0))
                        else
                            local variant = talls.hang(map, tall, rows, one[2])
                            places[#places + 1] = variant and { variant = variant, x = left, y = one[2], chain = one[1], far = far }
                        end
                    end
                end
            end
            return finish(putTall(s, s.chains, places))
        end
        if around(BESIDE) then return end
        if tall.free and not under then return placeFree(plane, tall, x, y) end
        -- The ground changes a bit to make room, and with no ground it brings its own.
        local list, own = pieces.found(s, { tall.name }, x, under and under[2] or y, under and under[1])
        if list and finish(putTall(s, list, addHeights({}, list, own.chain, tall, own.variant.stands, own.x, own.y, y, 0))) then return end
        around(side)
    end

    -- Something tall without an end in the air goes down from the first ground above the mouse, or from the one right below it. The one
    -- that the mouse has just made goes with it as long as its button is down.
    local function placeUnder(plane, tall, x, y)
        local s, talls, made, old, isKin = pieces.open(plane), pieces.talls, move.tall, nil, {}
        for _, one in ipairs(talls.kinOf(tall)) do isKin[one] = true end
        local map, side = s.map, FAR + tall.width
        s.look(max(0, x - side), max(0, y), min(map.width - 1, x + side), map.height - 1)
        local ground, least, highest = nil, huge, y -- the nearest one
        local function try(column, first, last, step)
            for row = first, last, step do
                local _, one = s.find(column, row)
                local under = one and columnsOf(one)[column]
                if under and under[1] then
                    local far = abs(row - y) + abs(column - x)
                    if far < least then ground, least, highest = one, far, under[1] end
                    return
                end
            end
        end
        for column = max(0, x - BESIDE), min(map.width - 1, x + BESIDE) do try(column, min(y, map.height - 1), 0, -1) end
        if not ground then
            for column = max(0, x - BESIDE), min(map.width - 1, x + BESIDE) do try(column, y + 1, min(y + HIGH, map.height - 1), 1) end
        end
        if not ground then return end
        s.look(max(0, x - side), max(0, min(highest, y)), min(map.width - 1, x + side), map.height - 1)
        made = made and made.plane == plane and made.variant and isKin[made.variant.tall] and made
        for _, thing in ipairs(made and s.things or {}) do
            if talls.isAlike(map, thing, made) and isMadeNow(s, thing) then old = thing end
        end
        local there = s.find(x, y)
        if not old and there and there.variant and isKin[there.variant.tall] then return end
        local places, middle = {}, floor(tall.width / 2)
        for left = x - middle - FAR, x - middle + FAR do
            addUnder(places, s, ground, tall, left, abs(left + middle - x) * ASIDE)
        end
        local place = putTall(s, s.chains, places, old)
        if not place then return end
        move.tall = { plane = plane, variant = place.variant, x = place.x, y = place.y }
        map.place()
    end

    -- Something tall that ends in row `top`, `left` is the first column of its lists: the one that is there gets higher, or a new one
    -- stands on the ground below it or behind the lower edge of the map. Returns how bad that is, or nothing when it can't be, and a
    -- function that draws it and returns whether there was room. With `isTest` it only tells whether there seems to be room.
    local function wayToRaise(s, tall, left, top)
        local map, talls, x, period = s.map, pieces.talls, left + tall.tip, max(1, #tall.again)
        if top < 0 then return end
        local y = s.nextFilled(x, top)
        if map.get(x, y) == wmEMPTY then return end -- it's a rope
        if y == map.height then
            return y > top and tall.free and ROPE.new or nil, function(isTest)
                local loose = putFree(s, tall, left, top, {})
                if loose and not isTest then drawLoose(map, loose) end
                return loose ~= nil
            end
        end
        local object, ground = s.find(x, y)
        local loose = not object and not ground and s.looseAt(x, y)
        if loose and loose.variant.tall == tall then
            local rows = loose.y - top
            return loose.x == left and rows > 0 and rows % period == 0 and ROPE.higher or nil, function(isTest)
                return isTest or raiseLoose(s, loose, rows / period) ~= nil
            end
        end
        local isSame = object and object.variant and object.variant.tall == tall and object.variant.stands
        for _, chain in ipairs(isSame and { object.chain } or ground and { ground } or object and { object.chain } or {}) do
            for _, foot in ipairs(tall.feet) do
                local row = talls.rowOn(columnsOf(chain), foot.on, left)
                local isStep = row and row >= y and (row + foot.y - #tall.top - top) % period == 0
                for _, one in ipairs(isStep and talls.heights(s.chains, tall, foot, left, row, top) or {}) do
                    if one.top == top and not one.variant.join then
                        local place = { variant = one.variant, x = left, y = row, chain = chain, far = 0 }
                        local old = isSame and object or nil
                        return isSame and ROPE.higher or ROPE.new, function(isTest)
                            return isTest and hasRoom(s, s.chains, place, old) or not isTest and putTall(s, s.chains, { place }, old) ~= nil
                        end
                    end
                end
            end
        end
    end

    -- Something that is drawn anew each time the mouse goes on: { number =, plane =, old = { [key] = tile that was there } }. It's the
    -- last one as long as the button is down, and a new one after that. `save` places the map with it.
    local function goOn(last, plane)
        local number = numberOf()
        return last and last.number == number and last.plane == plane and last or { number = number, plane = plane, old = {} }
    end
    local function save(last, map)
        local old = {}
        map.settle()
        for k in pairs(map.touched) do
            local before = last.old[k] or map.original(split(k))
            if before ~= map.get(split(k)) then old[k] = before end
        end
        last.old = old
        map.place()
    end

    -- A branch grows in the nearest place where there can be one, and goes with the mouse as long as its button is down.
    local grown
    local function placeTwig(plane, x, y)
        local s = pieces.open(plane)
        grown = goOn(grown, plane)
        s.map.undo(grown.old)
        if not twigs.at(s, x, y) and twigs.add(s, x, y) then save(grown, s.map) end
    end

    -- A rope goes from where the mouse went down to where it is now. It's tied to poles that are there, also when they have to get higher
    -- for that, and where there are none it makes them. A click between two poles ties it to both. In an area it goes from corner to corner.
    local tie -- what the mouse has made since its button went down in the place `from`
    local function placeRope(plane, x, y, x2, y2, isArea)
        tie = goOn(tie, plane)
        tie.from = tie.from or { x, y }
        if wmGetUsesLeft and wmGetUsesLeft() > 0 or wmGetPaintOn and wmGetPaintOn() > ON_EMPTY then return end
        local s
        local function open()
            s = pieces.open(plane)
            s.map.undo(tie.old)
        end
        local function finish(way)
            if way then ropes.add(s.map, way) end
            save(tie, s.map)
        end
        open()
        local from, to = tie.from, { x2, y2 }
        if abs(to[1] - from[1]) < ROPE.short then
            x = to[1]
            if s.map.ropeAt(x, y2, true) then return finish() end
            local rows, best, least = ceil(ROPE.reach / 2) + ROPE.off, nil, huge
            local function length(x1, _, x2) return x2 - x1 end
            local ways = ropes.ways(s.map, ropes.kinds, { x - ROPE.reach, x, y2 - rows, y2 + rows }, { x, x + ROPE.reach }, length)
            for _, way in ipairs(ways) do
                local top, bottom = ropes.rowsAt(way, x)
                local far = max(top - y2, y2 - bottom, 0)
                if far <= ROPE.off and far + way.price < least then best, least = way, far + way.price end
            end
            if best then return finish(best) end
            from, to = { x - ROPE.half, y2 }, { x + ROPE.half, y2 }
        end
        local isBack = from[1] > to[1]
        local left, right, first, last = from, to, { 2, ROPE.first }, { 1, ROPE.last } -- how bad a column and a row is there
        if isArea then first, last = { 1, 1 }, { 1, 1 } end
        if isBack then left, right, first, last = to, from, last, first end
        local middle, steepest = (left[1] + right[1]) / 2, 0
        for _, kind in ipairs(ropes.kinds) do steepest = max(steepest, abs(kind.rise) / #kind.columns) end
        local most = steepest * abs(to[1] - from[1])
        local goal = from[2] + max(-most, min(to[2] - from[2], most)) -- no rope goes down or up any steeper
        local function rate(x1, y1, x2, y2)
            if x1 >= middle or x2 <= middle then return end -- that's elsewhere
            local price = abs(x1 - left[1]) * first[1] + abs(x2 - right[1]) * last[1]
            local down = abs(y1 - left[2]) * first[2] + abs(y2 - right[2]) * last[2]
            if isArea then return price + min(down, abs(y1 - right[2]) + abs(y2 - left[2])) end
            local start, now = isBack and y2 or y1, isBack and y1 or y2
            if (start - from[2] + now - goal) / 2 > ROPE.below or abs(now - goal) > ROPE.rows then return end
            return price + down + abs(now - start - goal + from[2]) * ROPE.unlike
        end
        local known = {}
        -- How bad it is to have a pole for a knot there, and { thing, column, row of its upper end } when there's none yet.
        local function poleAt(one, x, y, isLeft)
            local id = key(x, y)
            known[one] = known[one] or {}
            if known[one][id] == nil then
                local price, make = ropes.isPole(s.map, one, x, y) and 0 or nil, nil
                for _, tall in ipairs(price and {} or pieces.talls) do
                    local depth = ropes.depthOn(tall, one)
                    local own = depth and wayToRaise(s, tall, x - tall.x, y - depth)
                    own = own and own * (own == ROPE.higher and (isLeft and first or last)[2] or 1)
                    if own and own < (price or huge) then price, make = own, { tall, x - tall.x, y - depth } end
                end
                known[one][id] = { price, make }
            end
            return known[one][id][1], known[one][id][2]
        end
        for _, near in ipairs { ROPE.near, ROPE.far } do
            s.look(left[1] - near, 0, left[1] + near, s.map.height - 1)
            s.look(right[1] - near, 0, right[1] + near, s.map.height - 1)
            local areas, count = {}, 0
            for i, one in ipairs { left, right } do
                local isFirst = (i == 1) ~= isBack
                local y1, y2 = one[2], isArea and to[2] or one[2] -- in an area it can also go from the lower left corner to the upper right one
                areas[i] = { one[1] - near, one[1] + near, isFirst and y1 - ROPE.rows or nil, isFirst and y2 + ROPE.rows or nil }
            end
            for _, way in ipairs(ropes.ways(s.map, ropes.kinds, areas[1], areas[2], rate, poleAt)) do
                local poles, isDone = {}, count < ROPE.tries
                for side, one in ipairs(isDone and { way[4], way[5] } or {}) do
                    local _, pole = poleAt(one[1], one[2], one[3], side == 1)
                    if pole and pole.hasRoom == nil then pole.hasRoom = select(2, wayToRaise(s, pole[1], pole[2], pole[3]))(true) end
                    isDone, poles[#poles + 1] = isDone and (not pole or pole.hasRoom), pole
                end
                poles = isDone and poles or {}
                for i, pole in ipairs(poles) do
                    if i > 1 then s = pieces.open(plane, s.map) end
                    local _, raise = wayToRaise(s, pole[1], pole[2], pole[3])
                    isDone = isDone and raise ~= nil and raise()
                end
                if isDone and ropes.isReady(s.map, way) then return finish(way) end
                if poles[1] then
                    count = count + 1
                    open()
                end
            end
        end
    end

    -- Takes things and columns of ground from the map: hit = { { ground, first and last column }, ... }. Returns true if that's possible.
    local function take(s, gone, hit, isArea)
        for _ = 1, 6 do
            local list = s.chains
            for _, range in ipairs(hit) do
                local chain = range[1]
                local columns = columnsOf(chain)
                -- Tiles between two halves of ground can be beside its columns.
                local first, last = max(min(range[2], chain.x2), chain.x1), min(max(range[3], chain.x1), chain.x2)
                if not spans then
                    local parts, _, short = pieces.cut(s, chain, first, last, true)
                    for _, one in ipairs(short) do spared[#spared + 1] = { variant = one[1], x = one[2], y = one[3] } end
                    list = pieces.replace({ chains = list }, { chain }, parts)
                    -- The other half of this ground gets an end too.
                    for side = -1, 1, 2 do
                        local other = not pieces.hasRest(chain, parts, side) and pieces.otherHalf(s, chain, side)
                        for _, one in ipairs(other and hit or {}) do if one[1] == other then other = nil end end
                        local column = other and (side > 0 and other.x1 or other.x2)
                        hit[#hit + 1] = other and { other, column, column } or nil -- the loop gets longer
                    end
                else
                    local isBare, rows = true, {}
                    for _, column in pairs(columns) do isBare = isBare and column[2] == spans end
                    if isBare or isArea and first <= 0 and last >= s.map.width - 1 then
                        list = pieces.replace({ chains = list }, { chain }, {})
                    else
                        for x = first, last do rows[x] = columns[x][1] end
                        local others = pieces.paint(s, spans, first, last, rows, { isErasing = true })
                        if others then list = others end
                    end
                end
            end
            local isDone, from, to = commit(s, list, without(s, gone))
            if isDone then return true end
            -- Earth of other ground would lose a part of what it stands on, so everything under it goes.
            if not from then return end
            for _, range in ipairs(hit) do range[2], range[3] = min(range[2], from - MARGIN), max(range[3], to + MARGIN) end
        end
    end

    -- Takes things and ground that have a tile in the area from a map, and returns the map, or nil when nothing changes. A click takes only
    -- what is in front. Something unknown goes as a whole too, but when there's a lot of it, only its tiles in the area do, unless it's
    -- something tall that is known to go on behind the edge of the map. Ground that went on there gets an end. The second value is true
    -- when it's only a few unknown tiles, withGround takes the ground behind them too.
    local function withoutArea(plane, x1, y1, x2, y2, isArea, brush, withGround)
        local s, gone, hit = pieces.open(plane), {}, {} -- hit = { { ground, first and last column }, ... }
        local unknown, free = {}, {}
        for i = #spared, 1, -1 do if isArea or not isMadeNow(s, spared[i]) then table.remove(spared, i) end end
        local function isSpared(ground, x)
            for _, one in ipairs(spared) do
                for _, part in ipairs(ground) do
                    if part[1] == one.variant and part[2] == one.x and part[3] == one.y and x >= part[2] and x < part[2] + part[1].width then
                        return true
                    end
                end
            end
            return false
        end
        local function add(ground, x)
            local range
            for _, one in ipairs(hit) do if one[1] == ground then range = one end end
            if not range then
                range = { ground, x, x }
                hit[#hit + 1] = range
            end
            range[2], range[3] = min(range[2], x), max(range[3], x)
        end
        -- Branches go without the thing that they belong to.
        local bare = {} -- where they were
        for _, twig in ipairs(twigs and (not brush or brush.twig) and twigs.find(s, x1, y1, x2, y2, brush ~= nil) or {}) do
            for _, place in ipairs(twigs.take(s.map, twig)) do bare[#bare + 1] = place end
        end
        if bare[1] then s = pieces.open(plane, s.map) end
        local names = {}
        for _, name in ipairs(brush and brush.names or {}) do names[name] = true end
        local isAny, isRope = false, false
        for y = y1, y2 do
            for x = x1, x2 do
                local rope = ropes and (not brush or brush.rope) and s.map.ropeAt(x, y)
                if rope then
                    rope.isGone, isRope = true, true
                    if not isArea then return s.map, false end
                end
                local object, ground = s.find(x, y)
                if object and object.variant and (not brush or names[object.variant.name]) then
                    gone[object], isAny = true, true
                    if not isArea then object, ground = nil, nil end
                end
                local column = ground and (not brush or brush.ground) and s.columnAt(x, y)
                if column and not isSpared(ground, column) then add(ground, column) end
                local loose = s.looseAt(x, y)
                if brush and loose and not names[loose.variant.name] then loose = nil end
                if loose and (loose.variant.tall or #loose.variant.cells <= pieces.STRANGE.most) then
                    for _, place in ipairs(free[loose] and {} or placesOf(loose)) do unknown[#unknown + 1] = place end
                    if not free[loose] then free[loose], free[#free + 1] = true, loose end
                elseif loose then
                    unknown[#unknown + 1] = { x, y }
                end
            end
        end
        if (isAny or bare[1]) and not isArea then hit, unknown, free = {}, {}, {} end
        local only = not isArea and #hit == 0 and (next(gone) or free[1])
        if only and (not only.variant.isStrange or next(gone, next(gone)) or #free > 1) then only = nil end
        local ground, column
        if only then ground, column = groundBehind(s, only, x1, y1) end
        if ground and withGround then add(ground, column) end
        for _, place in ipairs(unknown) do -- some of them can be there twice, others are behind the edge of the map
            for _, one in ipairs(s.restAt(place[1], place[2])) do add(one[1], one[2]) end
            if s.map.get(place[1], place[2]) ~= wmOUTOFBOUND then s.map.set(place[1], place[2], wmEMPTY) end
        end
        clearLoose(s.map, free)
        local isDone = (isAny or #hit > 0) and take(s, gone, hit, isArea)
        for _, place in ipairs(bare) do unknown[#unknown + 1] = place end
        restore(s.map, unknown, isDone and s.cuts)
        return (isDone or isRope or #unknown > 0) and s.map or nil, ground ~= nil
    end
    local function erase(plane, x1, y1, x2, y2, isArea, brush)
        local map, isFew = withoutArea(plane, x1, y1, x2, y2, isArea, brush)
        -- When the ground looks cut off without a few of its tiles, it goes there too if that looks better.
        local cuts = map and isFew and pieces.countCuts(map) or 0
        local other = cuts > 0 and withoutArea(plane, x1, y1, x2, y2, isArea, brush, true)
        if other and pieces.countCuts(other) < cuts then map = other end
        if map then map.place() end
    end

    -- What lies in ground that goes from edge to edge of the map, such as islands between clouds: lists of its parts, like ground of their
    -- own, with the whole ground in `chain`.
    local function islandsOf(chain)
        if chain.islands then return chain.islands end
        local list, own = {}, nil
        for i, part in ipairs(chain) do
            if part[1].kind == spans then
                if own then own.last = "end" end
                own = nil
            else
                if not own then
                    own = { chain = chain, first = i > 1 and "end" or chain.first, last = chain.last }
                    list[#list + 1] = own
                end
                own[#own + 1] = part
            end
        end
        for _, island in ipairs(list) do columnsOf(island) end
        chain.islands = list
        return list
    end

    -- Columns of all other islands. They stay as they are when one is moved or stretched.
    local function othersOf(island)
        local fixed = {}
        for _, other in ipairs(islandsOf(island.chain)) do
            for x in pairs(other ~= island and other.columns or {}) do fixed[x] = true end
        end
        return fixed
    end

    -- Selecting: a thing, an island between clouds, ground that stops with an end or at the edge of the map, or something unknown.
    -- With `isBehind` it's the ground also where a thing stands in front of it.
    local function findWhole(s, x, y, isBehind)
        local object, ground = s.find(x, y)
        if object and object.variant and not isBehind then return object end
        if not object and not ground then return s.looseAt(x, y) or nil end
        if spans and ground then
            local column, isMixed = s.columnAt(x, y), false
            for _, one in pairs(columnsOf(ground)) do isMixed = isMixed or one[2] == spans end
            for _, island in ipairs(isMixed and islandsOf(ground) or {}) do
                if column and column >= island.x1 and column <= island.x2 then return island end
            end
            if isMixed then return end
        end
        return ground or nil
    end

    local riders = level.scenery and include("riders")(level, pieces, findWhole)

    -- Its place: { x1, y1, x2, y2 }.
    local function boxOf(s, object)
        local variant, box = object.variant, { huge, huge, -huge, -huge }
        local function add(x, y)
            if s.map.get(x, y) ~= wmOUTOFBOUND then
                box[1], box[2], box[3], box[4] = min(box[1], x), min(box[2], y), max(box[3], x), max(box[4], y)
            end
        end
        for _, cell in ipairs(variant and variant.cells or {}) do
            -- What is below the floor belongs to the ground, unless it's all of the thing.
            local isAll = variant.isStrange or variant.isLow or variant.tall and not variant.stands
            if cell[2] <= 0 or isAll then add(object.x + cell[1], object.y + cell[2]) end
        end
        for _, part in ipairs(variant and {} or object) do
            for _, cell in ipairs(part[1].cells) do add(part[2] + cell[1], part[3] + cell[2]) end
            for _, down in ipairs(part[1].downs) do
                local x, y = part[2] + down.x, part[3] + down.y
                while down.tip and select(2, s.find(x, y)) == object do
                    add(x, y)
                    y = y + 1
                end
            end
        end
        return box
    end
    -- The same for everything that moves with ground.
    local function boxOfAll(s, object)
        local box, group = boxOf(s, object), not object.variant and not object.chain and pieces.groupOf(s, object) or { unknown = {} }
        for _, list in ipairs { group, group.unknown } do
            for _, one in ipairs(list) do
                local other = boxOf(s, one)
                box = { min(box[1], other[1]), min(box[2], other[2]), max(box[3], other[3]), max(box[4], other[4]) }
            end
        end
        return box, group
    end

    -- A thing that isn't in the tiles of the level can't be moved away from the edge of the map, because nobody knows what is behind it,
    -- nor from other ground that it touches.
    local function isStuck(s, thing, dx, dy)
        for _, cell in ipairs(thing.variant.isStrange and thing.variant.cells or {}) do
            local x, y = thing.x + cell[1], thing.y + cell[2]
            if dx > 0 and x <= 0 or dx < 0 and x >= s.map.width - 1 or dy > 0 and y <= 0 or dy < 0 and y >= s.map.height - 1 then
                return true
            end
        end
        return thing.variant.isStrange and thing.links ~= nil and (dx ~= 0 or dy ~= 0)
    end

    -- Does ground go on below the lower edge of the map (1) or above the upper one (-1) on this side, like an island whose clouds are too
    -- low to be seen?
    local function isHidden(s, ground, isLeft)
        local part = isLeft and ground[1] or ground[#ground]
        if (isLeft and ground.first or not isLeft and ground.last) ~= "edge" then return end
        if isLeft and part[2] <= 0 or not isLeft and part[2] + part[1].width >= s.map.width then return end
        return part[3] > s.map.height / 2 and 1 or -1
    end

    local function nameOf(brush) return wmGetLangCode() == "PL" and brush.name_PL or brush.name end

    -- What the editor has to know about a thing or ground: its place, sides that can be dragged, ways in which all of it can be moved,
    -- its name, that it isn't only an edge, and one of its tiles.
    local function describe(s, object)
        local variant, sides, moves, name, x, y = object.variant, "", "", "", nil, nil
        local box, group = boxOfAll(s, object)
        local kinds = {}
        for _, column in pairs(variant and {} or columnsOf(object)) do kinds[column[2]] = (kinds[column[2]] or 0) + 1 end
        local most = 0
        for _, brush in ipairs(level.brushes) do
            local count = kinds[brush.ground] or 0
            for _, one in ipairs(variant and brush.names or {}) do if one == variant.name then count = 1 end end
            if count > most then name, most = nameOf(brush), count end
        end
        local function try(tileX, tileY)
            if not x and s.map.get(tileX, tileY) ~= wmOUTOFBOUND and findWhole(s, tileX, tileY) == object then x, y = tileX, tileY end
        end
        if variant then
            local isShort = variant.tall and #variant.tall.top == 0 -- it has no end in the air
            sides = variant.tall and variant.stands and not isShort and "t" or ""
            local canX, canY = not isStuck(s, object, 1, 0) or not isStuck(s, object, -1, 0), isShort or not variant.join or variant.stands
            canY = canY and (not isStuck(s, object, 0, 1) or not isStuck(s, object, 0, -1))
            moves = not object.isBelow and (canX and "x" or "") .. (canY and "y" or "") or ""
            for _, cell in ipairs(variant.cells) do try(object.x + cell[1], object.y + cell[2]) end
        else
            local own = boxOf(s, object)
            sides = (object.first == "end" and own[1] == box[1] and "l" or "") .. (object.last == "end" and own[3] == box[3] and "r" or "")
            -- Nobody knows what is behind the left and the right edge of the map, so ground that goes on there can only move up and down.
            local isWhole, isFree = true, true
            for _, one in ipairs(object.chain and { object } or group) do
                isWhole = isWhole and not one.isClosed
                isFree = isFree and (one.first ~= "edge" or isHidden(s, one, true)) and (one.last ~= "edge" or isHidden(s, one, false))
            end
            moves = isWhole and (isFree and "xy" or not object.chain and "y") or ""
            for _, part in ipairs(object) do
                for _, cell in ipairs(part[1].cells) do try(part[2] + cell[1], part[3] + cell[2]) end
            end
        end
        return box[1], box[2], box[3], box[4], sides, moves, name, false, x, y
    end

    -- These draw a thing or ground in another place and return what is there now, or nothing when there's no room.
    local function moveThing(s, thing, dx, dy)
        local on, tall, talls = thing.variant.on, thing.variant.tall, pieces.talls
        local middle, row = middleOf(thing.x, on) + dx, thing.y + dy
        if not tall then return bring(s, { thing.variant.isStrange and thing.variant or thing.variant.name }, middle, row, thing) end
        local places, stands = {}, thing.variant.stands
        if #tall.top == 0 then
            local first, floorRow = startOf(thing)
            first, floorRow = first + dx, floorRow + dy
            s.look(max(0, first - BESIDE), max(0, floorRow - BESIDE), min(s.map.width - 1, first + BESIDE + tall.width), s.map.height - 1)
            for _, chain in ipairs(s.chains) do
                for left = first - BESIDE, first + BESIDE do
                    addUnder(places, s, chain, tall, left, abs(left - first) * ASIDE, floorRow)
                end
            end
            return putTall(s, s.chains, places, thing)
        end
        s.look(floor(middle) - 2 * period - 12, row - pieces.highest, floor(middle) + 2 * period + 12, row + 4)
        for _, chain in ipairs(s.chains) do
            local columns = columnsOf(chain)
            for left = thing.x + dx - BESIDE, thing.x + dx + BESIDE do
                for _, rows in ipairs(stands and tall.feet or tall.joins) do
                    local y = talls.rowOn(columns, rows.on, left)
                    local far = y and abs(left - thing.x - dx) * ASIDE + abs(y - row) + (rows.cost or 0)
                    if y and abs(y - row) <= BESIDE and stands then
                        addHeights(places, s.chains, chain, tall, rows, left, y, thing.y + thing.variant.first + dy, far)
                    elseif y and abs(y - row) <= BESIDE then
                        local variant = talls.hang(s.map, tall, rows, y)
                        places[#places + 1] = variant and { variant = variant, x = left, y = y, chain = chain, far = far }
                    end
                end
            end
        end
        return putTall(s, s.chains, places, thing)
    end

    -- Finds everything that has to go with ground.
    local function lookFor(s, chain)
        s.lookOn(chain)
        s.lookAround({})
    end

    -- Something unknown goes to where nothing is, and not right beside something else that isn't known. What is known to go on behind the
    -- edge of the map can also come out from there.
    local function moveLoose(s, loose, dx, dy)
        local map, cells, isOwn, isSeen = s.map, cellsOf(loose), {}, false
        if isStuck(s, loose, dx, dy) then return end
        for _, cell in ipairs(cells) do isOwn[key(loose.x + cell[1], loose.y + cell[2])] = true end
        local new = { variant = loose.variant, x = loose.x + dx, y = loose.y + dy, isLoose = true }
        local tall = loose.variant.tall
        if tall then
            if #tall.again == 0 then new.y = max(new.y, map.height - #tall.top) end -- it can't be any higher
            for _, cell in ipairs(loose.under) do isOwn[key(loose.x + cell[1], loose.y + cell[2])] = nil end
            new = putFree(s, tall, new.x, new.y, isOwn, loose.more)
            isSeen = new ~= nil
        end
        for _, cell in ipairs(tall and {} or cells) do
            local x, y = new.x + cell[1], new.y + cell[2]
            local tile = map.get(x, y)
            if tile ~= wmOUTOFBOUND then
                if tile ~= wmEMPTY and not isOwn[key(x, y)] then return end
                for _, side in ipairs(pieces.AROUND) do
                    local nextX, nextY = x + side[1], y + side[2]
                    if not isOwn[key(nextX, nextY)] and (s.isUnknown(nextX, nextY) or s.looseAt(nextX, nextY)) then return end
                end
                isSeen = true
            end
        end
        if not isSeen then return end
        clearLoose(map, { loose })
        heal(map, placesOf(loose))
        -- What it was in front of is there again.
        for _, cell in ipairs(tall and {} or cells) do
            local tile = map.get(new.x + cell[1], new.y + cell[2])
            if tile ~= wmEMPTY and tile ~= wmOUTOFBOUND then return end
        end
        drawLoose(map, new)
        return new
    end

    local function moveGround(s, chain, dx, dy)
        local talls, map, group, all, isShown = pieces.talls, s.map, pieces.groupOf(s, chain), {}, false
        group.new = {} -- [ground] = what it becomes
        for i, one in ipairs(group) do
            local left, right = isHidden(s, one, true), isHidden(s, one, false)
            if dx ~= 0 and (one.first == "edge" and not left or one.last == "edge" and not right) then return end
            local new = { from = { [one] = true }, shift = { dx, dy }, isNew = true, first = one.first, last = one.last, group = group }
            for j, part in ipairs(one) do new[j] = { part[1], part[2] + dx, part[3] + dy } end
            all[i], group.new[one] = new, new
            -- What was hidden there comes on the map: clouds, or something that nobody knows.
            local isOut = (left or right or 0) * dy < 0
            if isOut and not (spans and pieces.goOn(map, new, left, right)) then return end
            isShown = isShown or isOut
            -- At the upper and the lower edge of the map enough of it has to stay to be recognized.
            for x, column in pairs(columnsOf(new)) do
                local row = x >= 0 and x < map.width and column[1]
                if row and (row < 0 and dy < 0 or row > map.height - pieces.least and dy > 0) then return end
            end
            local box = boxOf(s, one)
            s.look(isOut and 0 or box[1] + dx - 1, box[2] + dy - 1, isOut and map.width - 1 or box[3] + dx + 1, box[4] + dy + 1)
            lookFor(s, one)
        end
        for _, one in ipairs(group.unknown) do if isStuck(s, one, dx, dy) then return end end
        local list, things = pieces.replace(s, group, all), { known = #s.things }
        -- Everything on it goes with it. Tall things keep their upper end, if it's at other ground, and those from below reach for it.
        for i, thing in ipairs(s.things) do
            local variant, new, ceiling = thing.variant, group.new[thing.chain], talls.ceiling(s.chains, thing)
            local isOn, isHeld = new ~= nil, ceiling ~= nil and group.new[ceiling] ~= nil
            local isUnder = isHeld and not isOn
            things[i] = thing
            for _, link in ipairs(thing.links or {}) do if (group.new[link[1]] ~= nil) ~= isOn then return end end
            if isOn and not thing.links and isStuck(s, thing, dx, dy) then return end
            if isOn and not pieces.isInside(map, variant, thing.x + dx, thing.y + dy, thing) then return end
            if isOn then
                things[i] = {
                    variant = variant, x = thing.x + dx, y = thing.y + dy, chain = new, isMoved = true, isNew = not variant.tall, was = thing,
                }
            elseif isUnder then
                things[i] = { variant = variant, x = thing.x, y = thing.y, chain = thing.chain, isMoved = true, came = thing }
            end
            local top = variant.tall and thing.y + variant.first
            if variant.stands and (isUnder or isOn and variant.join and not isHeld) then
                top = isUnder and top + dy or top
                local best = talls.heights(list, variant.tall, variant.stands, things[i].x, things[i].y, top)[1]
                if not best then return end
                things[i].variant = best.variant
            elseif isOn and variant.tall and not variant.stands then
                things[i].variant = talls.hang(map, variant.tall, variant.join, things[i].y)
                if not things[i].variant then return end
            end
        end
        if not commit(s, list, things, true) then return end
        local new = group.new[chain]
        new = new.mended and new.mended.mended or new.mended or new
        for _, one in ipairs(isShown and islandsOf(new) or {}) do if one.x1 == chain.x1 + dx then return one end end
        return new
    end

    local function moveIsland(s, island, dx, dy)
        local list, new, farX, farY = pieces.carry(s, island.chain, island, dx, dy, othersOf(island))
        if not list or abs(farX - dx) > BESIDE or abs(farY - dy) > BESIDE or farX == 0 and farY == 0 then return end
        lookFor(s, island.chain)
        local things = { known = #s.things }
        for i, thing in ipairs(s.things) do
            local isOn = thing.chain == island.chain and thing.x >= island.x1 and thing.x <= island.x2
            things[i] = thing
            if isOn then
                local x, y = thing.x + farX, thing.y + farY
                if thing.variant.tall or isStuck(s, thing, farX, farY) or not pieces.isInside(s.map, thing.variant, x, y, thing) then return end
                things[i] = {
                    variant = thing.variant, x = x, y = y, chain = new, isMoved = true, isNew = true, was = thing, shift = { farX, farY },
                }
            end
        end
        if not commit(s, list, things, true) then return end
        for _, one in ipairs(islandsOf(new)) do if one.x1 == island.x1 + farX then return one end end
    end

    -- Puts an end of an island in another column.
    local function stretchIsland(s, island, x1, x2)
        local columns, box = island.columns, boxOf(s, island)
        local isRight = x2 ~= box[3]
        local from, to, side = isRight and box[3] or box[1], isRight and x2 or x1, isRight and 1 or -1
        local last, rows, more = from, {}, { fixed = othersOf(island) }
        while columns[last] == nil or not columns[last][1] do last = last - side end
        to = to - (from - last)
        if to == last then return end
        for x = min(last, to), max(last, to) do rows[x] = columns[x] and columns[x][1] or columns[last][1] end
        local isLess = (to - last) * side < 0
        more[isLess and "isErasing" or "isJoined"] = true
        local first, final = isLess and to + side or last + side, isLess and last or to
        local list, new = pieces.paint(s, isLess and spans or columns[last][2], min(first, final), max(first, final), rows, more)
        -- The other end stays where it is.
        local own = isRight and island[1] or island[#island]
        for _, one in ipairs(new and islandsOf(new) or {}) do
            local other = isRight and one[1] or one[#one]
            if other[1] == own[1] and other[2] == own[2] and other[3] == own[3] then
                return commit(s, list, s.things, true) and one or nil
            end
        end
    end

    -- Puts an end of ground in another column. Returns the new ground.
    local function stretchGround(s, chain, x1, x2)
        local columns, box = columnsOf(chain), boxOf(s, chain)
        local isRight = x2 ~= box[3]
        local from, to, side = isRight and box[3] or box[1], isRight and x2 or x1, isRight and 1 or -1
        local list
        local part = isRight and chain[#chain] or chain[1]
        local piece = part[1]
        local ends = piece.chosen and { [piece.name] = true } or nil
        if (to - from) * side < 0 then
            local best
            for step = 0, 2 * BESIDE do
                -- A few columns from there it can have the same end as before.
                local at = to + (step % 2 == 0 and 1 or -1) * floor((step + 1) / 2)
                local first, final = isRight and at + 1 or from, isRight and from or at - 1
                local parts = (at - from) * side < 0 and pieces.cut(s, chain, first, final, false, ends) or {}
                local part = parts[1] or { { {} }, { {} } }
                local isSame = (isRight and part[#part] or part[1])[1] == piece
                if parts[1] and (step == 0 or isSame) then best = parts end
                if isSame then break end
            end
            if not best then return end
            list = pieces.replace(s, { chain }, best)
        else
            local last, rows = from, {} -- the column of its end may have no floor
            while columns[last] and not columns[last][1] do last = last - side end
            to = to - (from - last)
            if to == last then return end
            local row, kind = piece.level and part[3] or columns[last][1], columns[last][2]
            -- An end that goes up or down is painted anew, with the ground instead of it, up to the edge of the map when it's there.
            if piece.level then last = isRight and max(-1, part[2] - 1) or min(s.map.width, part[2] + piece.width) end
            for x = min(last, to), max(last, to) do rows[x] = row end
            list = pieces.paint(s, kind, isRight and last + 1 or to, isRight and to or last - 1, rows, {
                isJoined = true, ends = ends,
            })
        end
        -- The other end stays where it is, or behind the edge of the map.
        local own, edge = isRight and chain[1] or chain[#chain], isRight and "first" or "last"
        for _, new in ipairs(list or {}) do
            local other = new.from and new.from[chain] and (isRight and new[1] or new[#new])
            local isSame = other and other[1] == own[1] and other[2] == own[2] and other[3] == own[3]
            if isSame or other and piece.level and chain[edge] == "edge" and new[edge] == "edge" then
                return commit(s, list, s.things, true) and new or nil
            end
        end
    end

    -- Finds on the changed map what should be there now.
    local function findAgain(s, object)
        local parts = object.variant and { { object.variant, object.x, object.y } } or object
        local x1, x2 = huge, -huge -- two halves of ground that moved together can look like one there
        for _, one in pairs(object.group and object.group.new or {}) do
            columnsOf(one)
            x1, x2 = min(x1, one.x1), max(x2, one.x2)
        end
        for _, part in ipairs(parts) do
            for _, cell in ipairs(part[1].cells) do
                local found = findWhole(s, part[2] + cell[1], part[3] + cell[2])
                if found and object.variant then
                    if found.variant and pieces.talls.isAlike(s.map, found, object) then return found end
                elseif found and not found.variant and columnsOf(found) and columnsOf(object) then
                    local isBoth = found.x1 == x1 and found.x2 == x2
                    if isBoth or found.x1 == object.x1 and found.x2 == object.x2 then return found end
                end
            end
        end
    end

    -- The same for something unknown, as long as it's still something of its own. It can stand on ground now.
    local function findLoose(s, object)
        local found, count = nil, 0
        if object.variant.tall then
            found = s.looseAt(object.x + object.variant.tip, object.y)
            return found and pieces.talls.isAlike(s.map, found, object) and found or nil
        end
        for _, cell in ipairs(object.variant.cells) do
            local x, y = object.x + cell[1], object.y + cell[2]
            if s.map.get(x, y) ~= wmOUTOFBOUND then
                local one = findWhole(s, x, y)
                if not one or found and one ~= found then return end
                found, count = one, count + 1
            end
        end
        return found and found.variant and found.variant.isStrange and #found.variant.cells == count and found or nil
    end

    -- Objects that go along, { { object =, dx =, dy = }, ... }: what they hold on to is looked for on the map as it was before. Then
    -- `shiftOf` tells how many columns and rows it has moved, or nothing. Ropes know by themselves what has become of them.
    local function findRiders(map, box, shiftOf)
        local list, isKnown = {}, {}
        if not riders then return list end
        local s = pieces.open(map.plane)
        -- On a rope something stays as far from the nearer pole as it was, and right on the rope, which can be half a tile.
        local function shiftOn(rope, x)
            local function rowOf(one, column) return one.y0 + (column - one.x0) * one.kind.rise / #one.kind.columns end
            local function isSamePole(one, other) return one[2] == other[2] and one[3] == other[3] end
            for _, old in ipairs(map.ropes) do
                local left, right, new = old.left, old.right, old.became
                if new and isSamePole(rope.left, left) and isSamePole(rope.right, right) then
                    local dx = x - left[2] < right[2] - x and new.left[2] - left[2] or new.right[2] - right[2]
                    return dx, rowOf(new, x + dx) - rowOf(old, x)
                end
            end
        end
        local function look(x1, y1, x2, y2)
            for _, one in ipairs(riders.find(s, x1, y1, x2, y2)) do
                if one.owner.looks then one.dx, one.dy = shiftOn(one.owner, one.column)
                elseif shiftOf then one.dx, one.dy = shiftOf(one.owner, one.row) end
                if one.dx and not isKnown[one.object] then isKnown[one.object], list[#list + 1] = true, one end
            end
        end
        if box then look(box[1] - RIDERS.aside, box[2] - RIDERS.above, box[3] + RIDERS.aside, box[4] + RIDERS.below) end
        for _, rope in ipairs(map.ropes or {}) do if rope.became then look(rope.x1, rope.y1 - 1, rope.x2, rope.y2 + 1) end end
        return list
    end

    -- From another place ground can be read a bit differently, for example when it goes down to the edge of the map, but most of its floor
    -- is where it was.
    local function isSameGround(one, other)
        local columns, others, count, most = pieces.columnsOf(one), pieces.columnsOf(other), 0, { 0, 0 }
        for i, list in ipairs { columns, others } do for _, under in pairs(list) do most[i] = most[i] + (under[1] and 1 or 0) end end
        for x, under in pairs(columns) do count = count + (under[1] and others[x] and others[x][1] == under[1] and 1 or 0) end
        return count > 0 and 2 * count >= min(most[1], most[2])
    end

    -- How far something from the map as it was has moved when `object` has become `new`, for findRiders. Ground has moved dx columns and
    -- dy rows together with its group. When it's only higher or lower than before, what is at its upper end goes along.
    local function shiftsOf(object, new, group, isMoved, dx, dy)
        -- What isn't known can begin with any of its tiles.
        local function placeOf(one)
            local x, y = one.isLoose and huge or one.x, one.isLoose and huge or one.y
            for _, cell in ipairs(one.isLoose and one.variant.cells or {}) do x, y = min(x, one.x + cell[1]), min(y, one.y + cell[2]) end
            return x, y, one.isLoose and #one.variant.cells or one.variant.name
        end
        local function isSame(one, other)
            if not one.variant or not other.variant then return one.variant == other.variant and isSameGround(one, other) end
            local x, y, name = placeOf(one)
            local otherX, otherY, otherName = placeOf(other)
            return x == otherX and y == otherY and name == otherName
        end
        return function(owner, row)
            local ground = owner.chain or not owner.variant and owner or nil
            if object.isLoose and isSame(object, owner) then
                local x, y = placeOf(object)
                local newX, newY = placeOf(new)
                return newX - x, newY - y
            elseif object.variant then
                local old, now = object.variant, new.variant
                if isSame(object, owner) and (isMoved or row < object.y + pieces.talls.below(old)) then
                    return new.x - object.x + (now.tip or 0) - (old.tip or 0), new.y - object.y + (now.first or 0) - (old.first or 0)
                end
            elseif object.chain then
                local x = owner.variant and owner.x or owner.x1
                local isOn = ground and isSame(object.chain, ground) and x >= object.x1 and x <= object.x2
                if isOn then return new[1][2] - object[1][2], new[1][3] - object[1][3] end
            else
                for _, one in ipairs(group) do if ground and isSame(one, ground) then return dx, dy end end
                for _, one in ipairs(group.unknown) do if isSame(one, owner) then return dx, dy end end
            end
        end
    end

    -- The same as describe for a rope. It can go up and down on its poles, and be tied to other ones.
    local function describeRope(rope)
        local name = ""
        for _, brush in ipairs(level.brushes) do if brush.rope then name = nameOf(brush) end end
        local cell = rope[1]
        return rope.x1, rope.y1, rope.x2, rope.y2, "lr", "y", name, false, cell[1], cell[2]
    end
    -- And for a branch, which can go to other places on its thing or to another one.
    local function describeTwig(map, twig)
        local name = ""
        for _, brush in ipairs(level.brushes) do if brush.twig then name = nameOf(brush) end end
        local x, y = twig.x, twig.y
        for _, cell in ipairs(twig.place) do
            local i, j = twig.owner.x + cell[1], twig.owner.y + cell[2]
            if not cell[4] and map.get(i, j) ~= wmOUTOFBOUND then x, y = i, j end
        end
        return twig.x1, twig.y1, twig.x2, twig.y2, "", "xy", name, false, x, y
    end
    local function reshapeTwig(map, twig, x1, y1, x2, y2)
        restore(map, twigs.take(map, twig))
        local new = x1 and twigs.add(pieces.open(map.plane, map), (x1 + x2) / 2, (y1 + y2) / 2, twig)
        if x1 and not new then return end
        map.place()
        if new then return describeTwig(map, new) end
    end
    local function placeAnd(map, list, ...)
        map.place()
        for _, one in ipairs(list) do riders.move(one, one.dx, one.dy) end
        return ...
    end
    local function reshapeRope(map, rope, x1, y1, x2, y2)
        rope.isGone = true
        if not x1 then return placeAnd(map, {}) end
        local left, right, dy = rope.left, rope.right, y1 - rope.y1
        local first, last = left[2] + x1 - rope.x1, right[2] + x2 - rope.x2
        local isMoved, near = x2 - x1 == rope.x2 - rope.x1, BESIDE
        if isMoved then first, last, near = left[2], right[2], 0 else dy = 0 end
        local new = ropes.ways(map, { rope.kind }, { first - near, first + near }, { last - near, last + near }, function(x, y, x2, y2)
            -- The side that isn't dragged stays where it is.
            local own = isMoved and 0 or x1 ~= rope.x1 and abs(x2 - right[2]) + abs(y2 - right[3]) or abs(x - left[2]) + abs(y - left[3])
            return own == 0 and abs(x - first) + abs(x2 - last) + (isMoved and abs(y - left[3] - dy) or 0) or nil
        end)[1]
        if not new then return end
        rope.became = ropes.add(map, new, rope)
        return placeAnd(map, findRiders(map), describeRope(rope.became))
    end

    local function reshape(plane, x, y, x1, y1, x2, y2)
        local s = pieces.open(plane)
        x, y = whole(x), whole(y)
        local rope = ropes and s.map.ropeAt(x, y)
        if rope then return reshapeRope(s.map, rope, x1 and whole(x1), y1 and whole(y1), x2 and whole(x2), y2 and whole(y2)) end
        local twig = twigs and twigs.at(s, x, y)
        if twig then return reshapeTwig(s.map, twig, x1 and whole(x1), y1 and whole(y1), x2 and whole(x2), y2 and whole(y2)) end
        s.map.allow() -- what it does to ropes is looked at afterwards
        local object = findWhole(s, x, y)
        if not object then return end
        if not x1 and object.isLoose then
            clearLoose(s.map, { object })
            restore(s.map, placesOf(object))
            s.map.place()
            return
        end
        local box, group = boxOfAll(s, object)
        if not x1 then
            local gone, hit = object.variant and { [object] = true } or {}, {}
            if object.chain and not object.variant then hit = { { object.chain, object.x1, object.x2 } } end
            for _, one in ipairs(group) do hit[#hit + 1] = { one, -huge, huge } end
            local unknown, places = group.unknown, {}
            if take(s, gone, hit) then
                clearLoose(s.map, unknown)
                for _, loose in ipairs(unknown) do for _, place in ipairs(placesOf(loose)) do places[#places + 1] = place end end
                restore(s.map, places, s.cuts)
                s.map.place()
            end
            return
        end
        x1, y1, x2, y2 = whole(x1), whole(y1), whole(x2), whole(y2)
        local new
        local dx, dy = x1 - box[1], y1 - box[2]
        local isMoved = dx == x2 - box[3] and dy == y2 - box[4]
        if isMoved and dx == 0 and dy == 0 then return describe(s, object) end
        if isMoved then
            local move = object.isLoose and moveLoose or object.variant and moveThing or object.chain and moveIsland or moveGround
            new = move(s, object, dx, dy)
        elseif not object.variant and object.chain then
            new = stretchIsland(s, object, x1, x2)
        elseif not object.variant then
            local own = boxOf(s, object)
            new = stretchGround(s, object, x1 == box[1] and own[1] or x1, x2 == box[3] and own[3] or x2)
        elseif object.variant.tall and object.variant.stands then
            local variant = object.variant
            local places = addHeights({}, s.chains, object.chain, variant.tall, variant.stands, object.x, object.y, y1, 0)
            new = putTall(s, s.chains, places, object)
        end
        if new and ropes and not ropes.follow(s.map, isMoved and dx or 0, isMoved and dy or 0) then return end
        local after = new and pieces.open(plane, s.map)
        local found = after and (new.isLoose and findLoose or findAgain)(after, new)
        if not found then return end
        local list = (isMoved or object.variant) and findRiders(s.map, box, shiftsOf(object, found, group, isMoved, dx, dy)) or {}
        return placeAnd(s.map, list, describe(after, found))
    end

    local result = {}
    for _, brush in ipairs(level.brushes) do
        brush.names = type(brush.thing) == "string" and { brush.thing } or brush.thing or {}
        local entry = {
            name = brush.name, name_PL = brush.name_PL, icon = brush.icon, layer = level.layer,
            picture = brush.picture or pieces.show(brush.names[1] or brush.ground, brush.isEnd),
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
            elseif brush.rope then
                placeRope(plane, x, y, x2, y2, isArea)
            elseif brush.twig then
                placeTwig(plane, floor((x + x2) / 2), floor((y + y2) / 2))
            elseif brush.ground then
                -- When the mouse goes on at once, it's enough to paint there.
                waiting[#waiting + 1] = { x, y, x2, isArea and y2 or nil }
                if not wmGetUsesLeft or wmGetUsesLeft() == 0 then
                    local uses = waiting
                    waiting = {}
                    paintGround(plane, brush, uses)
                end
            else
                local tall = pieces.tall[brush.names[1]]
                x = isArea and floor((x + x2) / 2) or x
                local place = tall and (#tall.top == 0 and placeUnder or tall.free and #tall.joins == 0 and placeFree or placeTall)
                if tall then place(plane, tall, x, y) else placeThing(plane, brush.names, x, y2) end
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
        function eraser.pick(plane, x, y)
            local s = pieces.open(plane)
            x, y = whole(x), whole(y)
            local rope, twig, object = ropes and s.map.ropeAt(x, y), twigs and twigs.at(s, x, y), findWhole(s, x, y)
            if rope then return describeRope(rope) end
            if twig then return describeTwig(s.map, twig) end
            if object then return describe(s, object) end
        end
        eraser.reshape = reshape
    end
    result[#result + 1] = eraser
    return result
end
