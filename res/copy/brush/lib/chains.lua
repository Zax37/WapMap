-- Brushes for games whose ground is made of pieces that follow each other, as in Lomax. See lib/pieces.lua and brush/README.md.
--
--     return include("chains") { tiles = include("villagetiles"), brushes = { ... } }
--
-- Fields of the level are those of lib/pieces.lua and:
--     layer         name of the set of tiles
--     brushes       { name =, name_PL =, icon =, ground = kind } paints ground, { ..., thing = name or list of names } puts a thing on it,
--                   { ..., thing = name of one of tiles.tall } one that goes from ground up to the mouse. `below` of a kind of ground
--                   that nothing stands on is how many rows below its floor one sees it, so that the mouse paints its upper edge
--     drop          how far down a thing looks for ground

local SIZES = 10
local MARGIN = 3 -- columns beside earth of other ground where ends of what it stands on are
local BESIDE = 3 -- how far from the mouse a thing stands without changing the ground
local ASIDE = 0.6 -- how bad it is when something tall is a column away from the mouse, against a row for its end
local TRIES = 12 -- places that are tried for something tall
local LONG = 48 -- columns that are painted anew when the mouse moves on
local EVERYWHERE, ON_EMPTY = 0, 1 -- what wmGetPaintOn returns, 2 is for only on tiles
local floor, min, max, abs, huge = math.floor, math.min, math.max, math.abs, math.huge

local terrain = include("terrain")
local key, split = terrain.key, terrain.split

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

    -- What the mouse has painted since its button went down: { plane, kind, rows = { [column] = row of the mouse }, old = tiles that were
    -- there before, new = tiles that are there now }, both by place. After a preview it's the one before.
    local stroke, strokeBefore
    local waiting = {} -- where the mouse has already been in the move that isn't painted yet
    local move = {} -- the last tall thing that the mouse has made, while its button is down

    -- Does it go on in these columns? What it has painted has to be on the map, and to be from this move of the mouse.
    local function goesOn(one, plane, kind, x1, y, x2)
        local isNear, isNow = false, false
        for column = x1 - 1, one and one.plane == plane and one.kind == kind and x2 + 1 or -huge do
            local row = one.rows[column]
            isNear = isNear or row and abs(row - y) <= pieces.near
        end
        for k, tile in pairs(isNear and one.new or {}) do
            local x, row = split(k)
            if wmGetTile(plane, x, row) ~= tile then return false end
            isNow = isNow or wmGetTileBefore(plane, x, row) ~= tile
        end
        return isNear and (isNow or next(one.new) == nil)
    end

    -- Ground is painted anew each time the mouse moves: from what was there before, through all places where the mouse has been. So it
    -- doesn't matter what it looked like on the way, or that there was no room for it yet. `uses` = { { x1, y, x2 }, ... } are the new
    -- places, the mouse is at the last one.
    local function paintGround(plane, brush, uses)
        local all, kind, places = pieces.open(plane), brush.ground, {}
        for _, use in ipairs(uses) do
            local x1, y, x2 = use[1], use[2], use[3]
            while x1 <= x2 and not isAllowed(all, x1, y) do x1 = x1 + 1 end
            while x1 <= x2 and not isAllowed(all, x2, y) do x2 = x2 - 1 end
            x1, x2 = max(0, x1), min(all.map.width - 1, x2)
            if x1 <= x2 then places[#places + 1] = { x1, y - (brush.below or 0), x2 } end
        end
        if #places == 0 then return end
        local function isMore(one) return goesOn(one, plane, kind, places[1][1], places[1][2], places[1][3]) end
        local last = wmGetTileBefore and (isMore(stroke) and stroke or isMore(strokeBefore) and strokeBefore)
            or { rows = {}, old = {}, new = {} }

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
            local s, first, final = pieces.open(plane), x1, x2
            for k, tile in pairs(old) do
                local x, row = split(k)
                s.map.set(x, row, tile)
            end
            local new = { plane = plane, kind = kind, rows = {}, old = {}, new = {} }
            for column, row in pairs(rows) do new.rows[column], first, final = row, min(first, column), max(final, column) end
            for column = x1, x2 do new.rows[column] = y end
            -- Where it may not paint between them, it's not one stroke.
            for column = first, final do if not new.rows[column] then return false end end
            local list = pieces.paint(s, kind, first, final, new.rows, { from = x1, to = x2 })
            if not list or not commit(s, list, s.things) then return false end
            for k in pairs(s.map.touched) do
                local x, row = split(k)
                local before, now = old[k] or s.map.original(x, row), s.map.get(x, row)
                if before ~= now then new.old[k], new.new[k] = before, now end
            end
            s.map.place()
            stroke, strokeBefore = new, last
            return true
        end

        local isOnlyNew = next(rows) == nil and #places == 1
        for _, place in ipairs(places) do for column = place[1], place[3] do rows[column] = place[2] end end
        if not isOnlyNew and try(isLong and {} or last.old, rows) then return end
        if #places > 1 then
            -- There's no room for all of it at once, but maybe for a part.
            local halves = { {}, {} }
            for i, use in ipairs(uses) do table.insert(halves[2 * i > #uses and 2 or 1], use) end
            for _, half in ipairs(halves) do paintGround(plane, brush, half) end
        elseif not try({}, {}) then
            stroke, strokeBefore = { plane = plane, kind = kind, rows = rows, old = last.old, new = last.new }, last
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
            for _, name in ipairs(names) do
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
        -- Something that was there already goes to other ground without changing it, if there's a place for it.
        local most = old and period + 2 or BESIDE
        local place = put(s, names, x, y, most, old)
        if place then return place end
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
        local thing = s.find(x, y)
        if thing and thing.variant then
            for _, name in ipairs(names) do if thing.variant.name == name then return end end
        end
        if bring(s, names, x, y) then s.map.place() end
    end

    local function middleOf(left, on) return left + (#on - 1) / 2 end

    -- Something tall gets a new place, `old` is where it was. Returns the best of these places that there is room for: lists of
    -- { variant =, x =, y =, chain =, far = }, less is better.
    local function putTall(s, chains, places, old)
        local talls = pieces.talls
        table.sort(places, function(a, b)
            if a.far ~= b.far then return a.far < b.far end
            if a.x ~= b.x then return a.x < b.x end
            if a.y ~= b.y then return a.y < b.y end
            return a.variant.index < b.variant.index
        end)
        local function isFree(place)
            local ceiling, from = talls.ceiling(chains, place), place.chain.from or {}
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
        local count = 0
        for _, place in ipairs(places) do
            if isSamePlace(place, old) then return old end
            if count < TRIES and isFree(place) then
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

    -- Something tall stands on the first ground below the mouse and ends at the mouse, or at other ground near it. The one that is there
    -- already gets taller. Where there's no ground below, it hangs down to the edge of the map.
    local function placeTall(plane, tall, x, y)
        local s = pieces.open(plane)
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
        local function isMadeNow(thing)
            for _, cell in ipairs(wmGetTileBefore and thing.variant.cells or {}) do
                local cellX, cellY = thing.x + cell[1], thing.y + cell[2]
                local tile = map.get(cellX, cellY)
                if tile ~= wmOUTOFBOUND and tile ~= wmGetTileBefore(plane, cellX, cellY) then return true end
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
        if made and made.variant and made.variant.tall == tall and isMadeNow(made) then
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
        -- The ground changes a bit to make room, and with no ground it brings its own.
        local list, own = pieces.found(s, { tall.name }, x, under and under[2] or y, under and under[1])
        if list and finish(putTall(s, list, addHeights({}, list, own.chain, tall, own.variant.stands, own.x, own.y, y, 0))) then return end
        around(side)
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
                    local parts = pieces.cut(s, chain, first, last, true)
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

    -- Removes things and ground that have a tile in the area. A click takes only what is in front, also something unknown as a whole. In an
    -- area, or when there's a lot of it, that goes tile by tile. Ground that went on there gets an end.
    local function erase(plane, x1, y1, x2, y2, isArea, brush)
        local s, gone, hit = pieces.open(plane), {}, {} -- hit = { { ground, first and last column }, ... }
        local unknown = {}
        local function add(ground, x)
            local range
            for _, one in ipairs(hit) do if one[1] == ground then range = one end end
            if not range then
                range = { ground, x, x }
                hit[#hit + 1] = range
            end
            range[2], range[3] = min(range[2], x), max(range[3], x)
        end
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
                local column = ground and (not brush or brush.ground) and s.columnAt(x, y)
                if column then add(ground, column) end
                local loose = not brush and s.looseAt(x, y)
                if loose and not isArea and #loose.variant.cells <= pieces.BIG then
                    for _, cell in ipairs(loose.variant.cells) do unknown[#unknown + 1] = { loose.x + cell[1], loose.y + cell[2] } end
                elseif loose then
                    unknown[#unknown + 1] = { x, y }
                end
            end
        end
        if isAny and not isArea then hit, unknown = {}, {} end
        for _, place in ipairs(unknown) do -- some of them can be there twice
            for _, one in ipairs(s.restAt(place[1], place[2])) do add(one[1], one[2]) end
            s.map.set(place[1], place[2], wmEMPTY)
        end
        if (isAny or #hit > 0) and take(s, gone, hit, isArea) or #unknown > 0 then s.map.place() end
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
    local function findWhole(s, x, y)
        local object, ground = s.find(x, y)
        if object and object.variant then return object end
        if not object and not ground then return s.looseAt(x, y) or nil end
        if spans and ground then
            local column, isMixed = s.columnAt(x, y), false
            for _, one in pairs(columnsOf(ground)) do isMixed = isMixed or one[2] == spans end
            for _, island in ipairs(isMixed and islandsOf(ground) or {}) do
                if column and column >= island.x1 and column <= island.x2 then return island end
            end
            if isMixed then return end
        end
        return ground and (ground.first ~= "rest" or ground.last ~= "rest") and ground or nil
    end

    -- Its place: { x1, y1, x2, y2 }.
    local function boxOf(s, object)
        local variant, box = object.variant, { huge, huge, -huge, -huge }
        local function add(x, y)
            if s.map.get(x, y) ~= wmOUTOFBOUND then
                box[1], box[2], box[3], box[4] = min(box[1], x), min(box[2], y), max(box[3], x), max(box[4], y)
            end
        end
        for _, cell in ipairs(variant and variant.cells or {}) do
            -- What is below the floor belongs to the ground, unless it hangs from there.
            if cell[2] <= 0 or variant.join and not variant.stands or variant.isStrange then add(object.x + cell[1], object.y + cell[2]) end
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

    -- A thing that isn't in the tiles of the level can't be moved away from the edge of the map, because nobody knows what is behind it,
    -- nor from other ground that it touches.
    local function isStuck(s, thing, dx, dy)
        for _, cell in ipairs(thing.variant.isStrange and thing.variant.cells or {}) do
            local x, y = thing.x + cell[1], thing.y + cell[2]
            if dx > 0 and x <= 0 or dx < 0 and x >= s.map.width - 1 or dy > 0 and y <= 0 or dy < 0 and y >= s.map.height - 1 then
                return true
            end
        end
        return thing.links ~= nil and (dx ~= 0 or dy ~= 0)
    end

    -- Does ground go on below the lower edge of the map (1) or above the upper one (-1) on this side, like an island whose clouds are too
    -- low to be seen?
    local function isHidden(s, ground, isLeft)
        local part = isLeft and ground[1] or ground[#ground]
        if (isLeft and ground.first or not isLeft and ground.last) ~= "edge" then return end
        if isLeft and part[2] <= 0 or not isLeft and part[2] + part[1].width >= s.map.width then return end
        return part[3] > s.map.height / 2 and 1 or -1
    end

    -- What the editor has to know about a thing or ground: its place, sides that can be dragged, ways in which all of it can be moved,
    -- its name, that it isn't only an edge, and one of its tiles.
    local function describe(s, object)
        local variant, box, sides, moves, name, x, y = object.variant, boxOf(s, object), "", "", "", nil, nil
        local kinds = {}
        for _, column in pairs(variant and {} or columnsOf(object)) do kinds[column[2]] = (kinds[column[2]] or 0) + 1 end
        local most = 0
        for _, brush in ipairs(level.brushes) do
            local count = kinds[brush.ground] or 0
            for _, one in ipairs(variant and brush.names or {}) do if one == variant.name then count = 1 end end
            if count > most then name, most = wmGetLangCode() == "PL" and brush.name_PL or brush.name, count end
        end
        local function try(tileX, tileY)
            if not x and s.map.get(tileX, tileY) ~= wmOUTOFBOUND and findWhole(s, tileX, tileY) == object then x, y = tileX, tileY end
        end
        if variant then
            sides = variant.tall and variant.stands and "t" or ""
            local canX, canY = not isStuck(s, object, 1, 0) or not isStuck(s, object, -1, 0), not (variant.join and not variant.stands)
            canY = canY and (not isStuck(s, object, 0, 1) or not isStuck(s, object, 0, -1))
            moves = not object.isBelow and (canX and "x" or "") .. (canY and "y" or "") or ""
            for _, cell in ipairs(variant.cells) do try(object.x + cell[1], object.y + cell[2]) end
        else
            sides = (object.first == "end" and "l" or "") .. (object.last == "end" and "r" or "")
            -- Nobody knows what is behind the left and the right edge of the map, so ground that goes on there can only move up and down.
            local isWhole = object.first ~= "rest" and object.last ~= "rest" and not object.isClosed
            local isFree = object.first == "end" or isHidden(s, object, true)
            isFree = isFree and (object.last == "end" or isHidden(s, object, false))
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
        s.look(floor(middle) - 2 * period - 12, row - pieces.highest, floor(middle) + 2 * period + 12, row + 4)
        local places, stands = {}, thing.variant.stands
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

    -- Something unknown goes to where nothing is. It doesn't come right beside something else that isn't known, because then nobody could
    -- tell them apart any more.
    local function moveLoose(s, loose, dx, dy)
        local map, cells, isOwn, isSeen = s.map, loose.variant.cells, {}, false
        if isStuck(s, loose, dx, dy) then return end
        for _, cell in ipairs(cells) do isOwn[key(loose.x + cell[1], loose.y + cell[2])] = true end
        for _, cell in ipairs(cells) do
            local x, y = loose.x + cell[1] + dx, loose.y + cell[2] + dy
            local tile = map.get(x, y)
            if tile ~= wmOUTOFBOUND then
                if tile ~= wmEMPTY and not isOwn[key(x, y)] then return end
                for _, side in ipairs(pieces.AROUND) do
                    local nextX, nextY = x + side[1], y + side[2]
                    if not isOwn[key(nextX, nextY)] and s.looseAt(nextX, nextY) then return end
                end
                isSeen = true
            end
        end
        if not isSeen then return end
        for _, cell in ipairs(cells) do map.set(loose.x + cell[1], loose.y + cell[2], wmEMPTY) end
        for _, cell in ipairs(cells) do
            local x, y = loose.x + cell[1] + dx, loose.y + cell[2] + dy
            if map.get(x, y) ~= wmOUTOFBOUND then map.set(x, y, cell[3]) end
        end
        return { variant = loose.variant, x = loose.x + dx, y = loose.y + dy, isLoose = true }
    end

    local function moveGround(s, chain, dx, dy)
        local talls, map = pieces.talls, s.map
        local left, right = isHidden(s, chain, true), isHidden(s, chain, false)
        if dx ~= 0 and (chain.first ~= "end" and not left or chain.last ~= "end" and not right) then return end
        local new = { from = { [chain] = true }, shift = { dx, dy }, isNew = true, first = chain.first, last = chain.last }
        for i, part in ipairs(chain) do new[i] = { part[1], part[2] + dx, part[3] + dy } end
        -- What was hidden there comes on the map: clouds, or something that nobody knows.
        local isShown = (left or right or 0) * dy < 0
        if isShown and not (spans and pieces.goOn(map, new, left, right)) then return end
        -- At the upper and the lower edge of the map enough of it has to stay to be recognized.
        for x, column in pairs(columnsOf(new)) do
            local row = x >= 0 and x < map.width and column[1]
            if row and (row < 0 and dy < 0 or row > map.height - pieces.least and dy > 0) then return end
        end
        local box = boxOf(s, chain)
        s.look(isShown and 0 or box[1] + dx - 1, box[2] + dy - 1, isShown and map.width - 1 or box[3] + dx + 1, box[4] + dy + 1)
        lookFor(s, chain)
        local list, things = pieces.replace(s, { chain }, { new }), { known = #s.things }
        -- Everything on it goes with it. Tall things keep their upper end, if it's at other ground, and those from below reach for it.
        for i, thing in ipairs(s.things) do
            local variant, isOn = thing.variant, thing.chain == chain
            local isUnder = not isOn and talls.ceiling(s.chains, thing) == chain
            things[i] = thing
            if isOn and (isStuck(s, thing, dx, dy) or not pieces.isInside(map, variant, thing.x + dx, thing.y + dy, thing)) then return end
            if isOn then
                things[i] = {
                    variant = variant, x = thing.x + dx, y = thing.y + dy, chain = new, isMoved = true, isNew = not variant.tall, was = thing,
                }
            elseif isUnder then
                things[i] = { variant = variant, x = thing.x, y = thing.y, chain = thing.chain, isMoved = true, came = thing }
            end
            local top = variant.tall and thing.y + variant.first
            if variant.stands and (isUnder or isOn and variant.join) then
                top = isUnder and top + dy or top
                things[i].variant = talls.heights(list, variant.tall, variant.stands, things[i].x, things[i].y, top)[1].variant
            elseif isOn and variant.tall and not variant.stands then
                things[i].variant = talls.hang(map, variant.tall, variant.join, things[i].y)
                if not things[i].variant then return end
            end
        end
        if not commit(s, list, things, true) then return end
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
        if (to - from) * side < 0 then
            local best
            for step = 0, 2 * BESIDE do
                -- A few columns from there it can have the same end as before.
                local at = to + (step % 2 == 0 and 1 or -1) * floor((step + 1) / 2)
                local parts = (at - from) * side < 0 and pieces.cut(s, chain, isRight and at + 1 or from, isRight and from or at - 1) or {}
                local part = parts[1] or { { {} }, { {} } }
                local isSame = (isRight and part[#part] or part[1])[1] == (isRight and chain[#chain] or chain[1])[1]
                if parts[1] and (step == 0 or isSame) then best = parts end
                if isSame then break end
            end
            if not best then return end
            list = pieces.replace(s, { chain }, best)
        else
            local last, rows = from, {} -- the column of its end may have no floor
            while columns[last] and not columns[last][1] do last = last - side end
            to = to - (from - last)
            for x = min(last, to), max(last, to) do rows[x] = columns[last][1] end
            if to == last then return end
            list = pieces.paint(s, columns[last][2], isRight and last + 1 or to, isRight and to or last - 1, rows, { isJoined = true })
        end
        -- The other end stays where it is.
        local own = isRight and chain[1] or chain[#chain]
        for _, new in ipairs(list or {}) do
            local other = new.from and new.from[chain] and (isRight and new[1] or new[#new])
            if other and other[1] == own[1] and other[2] == own[2] and other[3] == own[3] then
                return commit(s, list, s.things, true) and new or nil
            end
        end
    end

    -- Finds on the changed map what should be there now.
    local function findAgain(s, object)
        local parts = object.variant and { { object.variant, object.x, object.y } } or object
        for _, part in ipairs(parts) do
            for _, cell in ipairs(part[1].cells) do
                local found = findWhole(s, part[2] + cell[1], part[3] + cell[2])
                if found and object.variant then
                    if found.variant == object.variant and found.x == object.x and found.y == object.y then return found end
                elseif found and not found.variant and columnsOf(found) and columnsOf(object) then
                    if found.x1 == object.x1 and found.x2 == object.x2 then return found end
                end
            end
        end
    end

    -- The same for something unknown, as long as it's still something of its own. It can stand on ground now.
    local function findLoose(s, object)
        local found, count = nil, 0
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

    local function reshape(plane, x, y, x1, y1, x2, y2)
        local s = pieces.open(plane)
        local object = findWhole(s, whole(x), whole(y))
        if not object then return end
        if not x1 and object.isLoose then
            for _, cell in ipairs(object.variant.cells) do s.map.set(object.x + cell[1], object.y + cell[2], wmEMPTY) end
            s.map.place()
            return
        end
        if not x1 then
            local gone, hit = object.variant and { [object] = true } or {}, object.variant and {} or { { object, -huge, huge } }
            if object.chain and not object.variant then hit = { { object.chain, object.x1, object.x2 } } end
            if take(s, gone, hit) then s.map.place() end
            return
        end
        x1, y1, x2, y2 = whole(x1), whole(y1), whole(x2), whole(y2)
        local box, new = boxOf(s, object), nil
        local dx, dy = x1 - box[1], y1 - box[2]
        local isMoved = dx == x2 - box[3] and dy == y2 - box[4]
        if isMoved and dx == 0 and dy == 0 then return describe(s, object) end
        if isMoved then
            local move = object.isLoose and moveLoose or object.variant and moveThing or object.chain and moveIsland or moveGround
            new = move(s, object, dx, dy)
        elseif not object.variant and object.chain then
            new = stretchIsland(s, object, x1, x2)
        elseif not object.variant then
            new = stretchGround(s, object, x1, x2)
        elseif object.variant.tall and object.variant.stands then
            local variant = object.variant
            local places = addHeights({}, s.chains, object.chain, variant.tall, variant.stands, object.x, object.y, y1, 0)
            new = putTall(s, s.chains, places, object)
        end
        local after = new and pieces.open(plane, s.map)
        local found = after and (new.isLoose and findLoose or findAgain)(after, new)
        if not found then return end
        s.map.place()
        return describe(after, found)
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
                -- When the mouse goes on at once, it's enough to paint there.
                waiting[#waiting + 1] = { x, y, x2 }
                if not wmGetUsesLeft or wmGetUsesLeft() == 0 then
                    local uses = waiting
                    waiting = {}
                    paintGround(plane, brush, uses)
                end
            else
                local tall = pieces.tall[brush.names[1]]
                x = isArea and floor((x + x2) / 2) or x
                if tall then placeTall(plane, tall, x, y) else placeThing(plane, brush.names, x, y2) end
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
            local object = findWhole(s, whole(x), whole(y))
            if object then return describe(s, object) end
        end
        eraser.reshape = reshape
    end
    result[#result + 1] = eraser
    return result
end
