-- Planks that break under one's feet, in levels 5 and 11: a row of invisible tiles to stand on, what holds them at both ends, and an
-- object that shows the planks and breaks them. `level` says which tiles these are:
--
--     gap = 509                the invisible tile
--     left, right              tiles that take the place of the ground at the ends, by corners of the ground next to the planks:
--                              { ["..r."] = { { x, y, tile }, ... } }, counted from the first or the last invisible tile
--     plank = 500              planks that don't break, before and after those that do when there's much room, next to those ends that
--                              have `planks`; may be missing
--     edge = 502               the first one of them on the right
--     from, to                 ends in the air, lists of tiles; empty when nothing is there
--     x, y, z                  where the object is, counted from the corner of the first invisible tile
--     examples                 more pictures, as in lib/varied.lua
local floor, min, max, abs = math.floor, math.min, math.max, math.abs
local LONGEST, FURTHEST = 10, 16 -- the most planks that break, and how far from the mouse the ground is looked for
local FEWEST = 3
local NAME, IMAGE = "Breaking planks", "LEVEL_BREAKPLANK"

return function(level)
    local isFixed = { [level.gap] = true, [level.plank or level.gap] = true, [level.edge or level.gap] = true }

    -- A picture from the tile x1 to x2, without what holds it. `left` and `right` are ends in the ground, if there are any. `isHeld`
    -- tells if there's ground on both sides.
    local function draw(row, x1, x2, left, right, isHeld)
        local list = {}
        local function add(x, tile) list[#list + 1] = { x, row, tile } end
        local from, to = left and {} or level.from, right and {} or level.to
        for i, tile in ipairs(from) do add(x1 + i - 1, tile) end
        for i, tile in ipairs(to) do add(x2 - #to + i, tile) end
        x1, x2 = x1 + #from, x2 - #to
        local count = x2 - x1 + 1
        if count < 1 then return end
        local more = isHeld and count > LONGEST and count - 5 or 0 -- planks that don't break
        local after = right and right.planks and (left and left.planks and more - floor(more / 2) or more) or 0
        local before = left and left.planks and more - after or 0
        for i = 0, before - 1 do add(x1 + i, level.plank) end
        for i = 0, after - 1 do add(x2 - i, i == after - 1 and level.edge or level.plank) end
        x1, x2 = x1 + before, x2 - after
        for x = x1, x2 do add(x, level.gap) end
        return list, x1, x2
    end

    local function planks(tools, map, x1, y1, x2, y2, removing, isArea)
        if removing then
            local painted = {}
            for y = y1, y2 do
                for x = x1, x2 do
                    for _, k in ipairs(tools.findStamp(map, x, y, level.brush) or {}) do painted[k] = true end
                end
            end
            tools.change(map, {}, painted, true)
            return tools.finishLines(map)
        end
        local model, at = tools.model(), tools.reader(map)
        local function isFree(x, y)
            return tools.isEmpty(map, x, y) and tools.cornersOf(at, x, y) == "...." and tools.isAllowed(map.plane, x, y)
        end
        -- The first tile in this direction that isn't free, and what would hold planks there.
        local function findEnd(x, y, side, ends)
            for i = x, x + side * FURTHEST, side do
                if not isFree(i, y) then
                    local corners = tools.cornersOf(at, i, y)
                    return i, tools.isEmpty(map, i, y) and ends[(corners:gsub("[^r]", "."))] or nil
                end
            end
        end
        local x, y = floor((x1 + x2) / 2), isArea and y1 or y2
        -- It goes on with planks that are next to where the button went down, or in its way.
        local old, press = {}, map.press
        for column = press and min(x1, press[1] - 1) or 1, press and max(x2, press[1] + 1) or 0 do
            for _, k in ipairs(tools.findStamp(map, column, y, level.brush) or {}) do
                local cellX, cellY = tools.split(k)
                old[k] = true
                if cellY == y then x1, x2 = min(x1, cellX), max(x2, cellX) end
            end
        end
        if next(old) then
            tools.change(map, {}, old, true)
            tools.finishLines(map)
        end
        local isWide = x2 > x1
        local left, right, from, to, row
        for _, dy in ipairs({ 0, 1, -1, 2 }) do
            if not row and isFree(x, y + dy) then
                local first, leftEnd = findEnd(x, y + dy, -1, level.left)
                local last, rightEnd = findEnd(x, y + dy, 1, level.right)
                -- What is marked with the mouse is the length, unless there's ground on both sides.
                if leftEnd and rightEnd and last - first - 1 <= FURTHEST then
                    left, right, from, to, row = leftEnd, rightEnd, first + 1, last - 1, y + dy
                elseif dy == 0 and isWide then
                    if leftEnd and first >= x1 - 1 then left, from = leftEnd, first + 1 end
                    if rightEnd and last <= x2 + 1 then right, to = rightEnd, last - 1 end
                end
            end
        end
        if not row then
            if not isFree(x, y) then return false end
            local shortest = FEWEST + (left and 0 or #level.from) + (right and 0 or #level.to)
            row = y
            from = from or to and min(x1, to - shortest + 1) or isWide and x1 or x - floor((shortest - 1) / 2)
            to = to or max(isWide and x2 or from, from + shortest - 1)
        end
        for i = from, to do if not isFree(i, row) then return false end end
        -- The ground gets its ends where all of their tiles fit.
        local isHeld, ends = left and right and true, {}
        local function fits(tiles, column)
            local own = {}
            for i, cell in ipairs(tiles or {}) do
                local x, y = column + cell[1], row + cell[2]
                if not tools.isEmpty(map, x, y) or not model.fits(cell[3], tools.cornersOf(at, x, y)) then return end
                own[i] = { x, y, cell[3] }
            end
            for _, cell in ipairs(own) do ends[#ends + 1] = cell end
            return tiles
        end
        left, right = fits(left, from), fits(right, to)
        local list, first, last = draw(row, from, to, left, right, isHeld)
        if not list then return false end
        for _, cell in ipairs(ends) do list[#list + 1] = cell end
        local stamp, top, bottom = {}, row, row
        for _, cell in ipairs(list) do
            from, to, top, bottom = min(from, cell[1]), max(to, cell[1]), min(top, cell[2]), max(bottom, cell[2])
        end
        for i, cell in ipairs(list) do stamp[i] = { cell[1] - from, cell[2] - top, cell[3] } end
        stamp.width, stamp.height = to - from + 1, bottom - top + 1
        tools.placeStamp(map, stamp, from, top)
        return first + floor((last - first) / 2), row
    end

    -- How many invisible tiles there are from here to the right, when these are planks: they begin here and something holds them.
    local function measure(get, x, y)
        if get(x, y) ~= level.gap or get(x - 1, y) == level.gap then return end
        local count = 1
        while get(x + count, y) == level.gap do count = count + 1 end
        if not level.plank then return count end
        local holds = level.holds
        return (holds[get(x - 1, y)] or holds[get(x + count, y)]) and count or nil
    end

    level.brush = {
        name = NAME, name_PL = "Łamiące się deski", icon = level.icon, place = planks, refit = planks, drag = "row",
        own = function(tools, map, x, y) return tools.findStamp(map, x, y, level.brush) ~= nil end,
    }
    return {
        brush = level.brush,
        varied = { brushes = { NAME }, examples = level.examples, strict = true, free = level.plank and { [level.gap] = true } or nil },
        objects = {
            logic = "BreakPlank", x = level.x, y = level.y, z = level.z, near = 14, wide = LONGEST + FURTHEST,
            imageSets = function(get, x, y) return measure(get, x, y) and IMAGE or nil end,
            params = function(get, x, y) return { [wmobjWidth] = measure(get, x, y) } end, usual = { [wmobjCounter] = 500 },
        },
    }
end
