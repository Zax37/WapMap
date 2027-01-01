-- Branches on the sides of tall things, such as trunks in Lomax, see `twigs` in lib/tall.lua. They belong to the thing and go wherever it
-- goes. A brush adds one near the mouse, and the eraser and the select button take only the branch when they are on it.
--
-- A branch is { owner = the thing, place = one of talls.twigPlaces, x1 =, y1 =, x2 =, y2 =, x =, y = }: the box of its tiles beside the
-- thing, and the place of one of them.

local ASIDE, HIGH = 6, 2.5 -- how many columns and rows from the mouse the middle of a new branch can be
local UNLIKE = 1.5 -- how many tiles further away another place can be when a dragged branch looks the same there
local TRIES = 4
local floor, ceil, min, max, abs, huge = math.floor, math.ceil, math.min, math.max, math.abs, math.huge

-- Can a brush change this place? isAllowed(s, x, y) tells that.
return function(pieces, isAllowed)
    local talls, twigs = pieces.talls, {}

    -- The thing in a place, when it can have branches.
    local function ownerAt(s, x, y)
        local object, ground = s.find(x, y)
        if not object and not ground then object = s.looseAt(x, y) end
        return object and object.variant and object.variant.tall and object.variant.tall.twigs[1] and object or nil
    end

    local function make(owner, place)
        local twig = { owner = owner, place = place, x1 = huge, y1 = huge, x2 = -huge, y2 = -huge }
        for _, cell in ipairs(place) do
            local x, y = owner.x + cell[1], owner.y + cell[2]
            if not cell[4] then
                twig.x1, twig.y1, twig.x2, twig.y2 = min(twig.x1, x), min(twig.y1, y), max(twig.x2, x), max(twig.y2, y)
                twig.x, twig.y = x, y
            end
        end
        return twig
    end

    -- The branch in a place. With `isWhole` that's also where it begins, in front of its thing.
    function twigs.at(s, x, y, isWhole)
        local owner = ownerAt(s, x, y)
        for _, place in ipairs(owner and talls.twigsOn(s.map, owner) or {}) do
            for _, cell in ipairs(place) do
                if owner.x + cell[1] == x and owner.y + cell[2] == y and (isWhole or not cell[4]) then return make(owner, place) end
            end
        end
    end
    function twigs.find(s, x1, y1, x2, y2, isWhole)
        local list, isKnown = {}, {}
        for y = y1, y2 do
            for x = x1, x2 do
                local twig = twigs.at(s, x, y, isWhole)
                if twig and not (isKnown[twig.owner] and isKnown[twig.owner][twig.place]) then
                    isKnown[twig.owner] = isKnown[twig.owner] or {}
                    isKnown[twig.owner][twig.place], list[#list + 1] = true, twig
                end
            end
        end
        return list
    end

    -- Takes one from a map. Returns the places where nothing is then: { { x, y }, ... }.
    function twigs.take(map, twig)
        local list = {}
        for _, cell in ipairs(twig.place) do
            local x, y = twig.owner.x + cell[1], twig.owner.y + cell[2]
            if not cell[4] and map.get(x, y) ~= wmOUTOFBOUND then list[#list + 1] = { x, y } end
            map.set(x, y, cell[4] or wmEMPTY)
        end
        return list
    end

    -- It needs empty places, and nothing unknown beside it, because nobody could tell then what belongs to what.
    local function hasRoom(s, twig)
        for _, cell in ipairs(twig.place) do
            local x, y = twig.owner.x + cell[1], twig.owner.y + cell[2]
            if s.map.get(x, y) ~= (cell[4] or wmEMPTY) or s.map.isInWay(x, y) then return false end
            if not cell[4] and not isAllowed(s, x, y) then return false end
            for _, side in ipairs(cell[4] and {} or pieces.AROUND) do
                local nextX, nextY = x + side[1], y + side[2]
                if s.isUnknown(nextX, nextY) and ownerAt(s, nextX, nextY) ~= twig.owner and not twigs.at(s, nextX, nextY) then return false end
            end
        end
        return true
    end

    -- Adds the one whose middle is nearest to a place, of all that there's room for. `twig` is what it was before, when it's dragged.
    function twigs.add(s, x, y, twig)
        local map, list, isSeen = s.map, {}, {}
        for row = floor(y - HIGH), ceil(y + HIGH) do
            for column = floor(x - ASIDE), ceil(x + ASIDE) do
                local owner = ownerAt(s, column, row)
                for _, place in ipairs(owner and not isSeen[owner] and talls.twigPlaces(owner.variant) or {}) do
                    local one = make(owner, place)
                    local aside, up = abs((one.x1 + one.x2) / 2 - x), abs((one.y1 + one.y2) / 2 - y)
                    one.far = aside + up + (twig and twig.place.twig ~= place.twig and UNLIKE or 0)
                    list[#list + 1] = aside <= ASIDE and up <= HIGH and one or nil
                end
                isSeen[owner or 0] = true
            end
        end
        table.sort(list, function(a, b)
            if a.far ~= b.far then return a.far < b.far end
            if a.y1 ~= b.y1 then return a.y1 < b.y1 end
            return a.x1 < b.x1
        end)
        local count = 0
        for _, one in ipairs(list) do
            if count < TRIES and hasRoom(s, one) then
                local old = {}
                count = count + 1
                for i, cell in ipairs(one.place) do
                    local x, y = one.owner.x + cell[1], one.owner.y + cell[2]
                    old[i] = { x, y, map.get(x, y) }
                    map.set(x, y, cell[3])
                end
                local new = twigs.at(pieces.open(map.plane, map), one.x, one.y)
                if new and new.place == one.place then return new end
                for _, place in ipairs(old) do map.set(place[1], place[2], place[3]) end
            end
        end
    end
    return twigs
end
