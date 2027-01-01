-- Things that fill an area: rock, walls, caves, water. What is remembered are the corners of tiles: every corner lies
-- inside of one material, or in the air. A tile follows from its four corners, and its variant from the corners around
-- them, so the same shape always looks the same, no matter in what order it was painted, and it's finished on every side.
--
-- Corners of a tile are written as four letters: top left, top right, bottom left, bottom right. "." is the air.
-- See brush/README.md for the description of a level. Works in Lua 5.1 and 5.4.

local terrain = {}

local EMPTY = -2
local OUTSIDE = -3
local FAR = 100 -- how many rows down a condition looks
local RAW = 2 -- so many repairs one after another may go into a place that wasn't finished before
local LONGEST = 10 -- so many repairs one after another at most, in the original maps up to 7 are needed
local ROUNDS = 14 -- how many times a shape is finished anew when finishing it changes something else
local WIDEST = 40 -- how far away the end of a sea may be that has no banks
local LONG = 200 -- so many columns of the lower edge of a rock are changed at once
local LOWER = 3 -- how many rows it may go down there
local EDGES = 9 -- after so many rounds only one step after another is changed
local AIR = "."
local floor, min, max = math.floor, math.min, math.max

-- Places as numbers, also a little outside of the map.
local function key(x, y) return (y + 16) * 65536 + x + 16 end
local function split(k) return k % 65536 - 16, floor(k / 65536) - 16 end
terrain.key, terrain.split = key, split

-- Always the same number from 1 to n for a place, so that painting again doesn't shuffle tiles.
local function chance(x, y, n)
    local value = (x * 374761 + y * 668265) % 1000003
    value = (value * 7919 + 104729) % 1000003
    return floor(value / 1000003 * n) + 1
end
terrain.chance = chance

local AROUND = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } }
local STRAIGHT = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }

-- Corners next to those of the tile, by side.
local SIDES = {
    ["<"] = { { -1, 0 }, { -1, 1 } },
    [">"] = { { 2, 0 }, { 2, 1 } },
    ["^"] = { { 0, -1 }, { 1, -1 } },
    ["_"] = { { 0, 2 }, { 1, 2 } },
    ["="] = { { 0, 0 }, { 1, 0 } },
    ["/"] = { { -1, -1 }, { 2, -1 } },
    ["|"] = { { -1, 2 }, { 2, 2 } },
}

-- "<.r^**" is true when the two corners to the left are "." and "r". ">" is for the right side, "^" for what is above and "_" for
-- what is below, "/" for those above on the left and on the right, "|" for those below on the left and on the right, "=" for the
-- upper corners of the tile itself. "*" stands
-- for anything and "!" for anything but the main material of the level. "vrc" looks further: below the tile, the first two corners
-- that differ from its own lower ones are "r" and "c".
local function readCondition(text, main)
    local tests = {}
    for side, first, second in text:gmatch("([<>^_=/|v])(.)(.)") do
        for i, letter in ipairs({ first, second }) do
            if side == "v" then
                if i == 1 then tests[#tests + 1] = { down = { first, second } } end
                letter = "*"
            end
            if letter ~= "*" then
                local at = SIDES[side][i]
                tests[#tests + 1] = { at[1], at[2], letter ~= "!" and letter, main }
            end
        end
    end
    return tests
end

-- `level.tiles` lists tiles by corners. Plain numbers are to choose from; a table is a rule, { condition, tiles... }, and the
-- first one that's true goes before the numbers.
-- `level.also` lists tiles that have such corners, but are placed only by hand or by other brushes: a window in a wall. Those from
-- { condition, tiles... } go when a change makes the condition false.
-- `level.like` says which corners to use when there's no tile for some. With `level.complete` such shapes are there only until it
-- changes them.
-- `level.floors` lists letters for the top of the main material: grass, spikes.
-- `level.open` lists letters of what's in the background, so that one can stand in front of it. "*" in corners stands for any of
-- them, or for the air.
-- `level.flat` lists letters of what has a flat top, such as water, so that anything can be right above it.
-- `level.whole` lists letters of what the eraser takes as a whole, such as a river that has to reach from rock to rock.
function terrain.learn(level)
    local model = {
        choices = {}, plain = {}, valid = {}, list = {}, corners = {}, at = { {}, {}, {}, {} },
        maybe = { {}, {}, {}, {} }, base = {}, tips = {}, needs = {},
        whole = level.whole or "", costs = level.costs or {}, single = level.single, main = level.main or "r", names = {}, floors = level.floors or {},
        open = { [AIR] = true }, hasBack = level.open ~= nil and not level.keepsGaps, cost = level.cost, least = level.least, complete = level.complete, flat = {},
        cover = level.cover, hasBehind = level.open ~= nil, flatBottom = level.flatBottom or "", inside = level.inside or "",
    }
    for letter in (level.open or ""):gmatch(".") do model.open[letter] = true end
    for letter in (level.flat or ""):gmatch(".") do model.flat[letter] = true end
    -- Calls `use` with every meaning of corners that have "*" in them.
    local function expand(corners, use)
        local place = corners:find("*", 1, true)
        if not place then return use(corners) end
        for letter in (AIR .. (level.open or "")):gmatch(".") do
            expand(corners:sub(1, place - 1) .. letter .. corners:sub(place + 1), use)
        end
    end
    local function toBase(corners)
        return (corners:gsub(".", function(letter) return model.floors[letter] and model.main end))
    end
    model.toBase = toBase
    -- Is there no tile for such corners, only one to put there until `complete` of the level changes the shape?
    local unfinished = {}
    function model.isUnfinished(corners)
        local lower = toBase(corners:sub(1, 2)) .. corners:sub(3, 4)
        return unfinished[model.choices[corners] and corners or model.choices[lower] and lower or toBase(corners)] ~= nil
    end
    local meanings = {} -- [tile] = every shape that it's used for
    local function label(tile, corners)
        local known = model.corners[tile]
        meanings[tile] = meanings[tile] or {}
        table.insert(meanings[tile], corners)
        if known then
            -- A tile used for more than one shape says nothing about corners that differ.
            local result = {}
            for i = 1, 4 do
                local one, other = known:sub(i, i), corners:sub(i, i)
                result[i] = toBase(one) ~= toBase(other) and "?" or model.floors[one] and one or other
            end
            corners = table.concat(result)
        end
        model.corners[tile] = corners
        for i = 1, 4 do
            local letter = corners:sub(i, i)
            model.at[i][tile] = letter ~= "?" and letter or nil
            if letter == "?" then
                local known = {}
                for _, own in ipairs(meanings[tile]) do
                    if own:sub(i, i) ~= "?" then known[toBase(own:sub(i, i))] = true end
                end
                model.maybe[i][tile] = next(known) and known
            end
        end
    end
    label(EMPTY, "....")
    local function add(corners, list)
        local choice = { rules = {}, tiles = {}, set = {} }
        for _, entry in ipairs(list) do
            local rule, first = choice, 1
            if type(entry) == "table" then
                rule, first = { when = readCondition(entry[1], model.main), tiles = {}, set = {} }, 2
                if entry[1]:find("v", 1, true) then model.looksDown = true end
                choice.rules[#choice.rules + 1] = rule
            else
                entry = { entry }
            end
            local isTip = false -- does it belong to something that lies below, such as tips of spikes?
            for _, test in ipairs(rule.when or {}) do isTip = isTip or test[2] == 2 and model.floors[test[3]] ~= nil end
            for i = first, #entry do
                local tile = entry[i]
                rule.tiles[#rule.tiles + 1] = tile
                rule.set[tile] = true
                if isTip then model.tips[tile] = true end
                if tile ~= EMPTY and model.plain[tile] ~= corners then label(tile, corners) end
                model.plain[tile] = corners
            end
        end
        model.choices[corners] = choice
        model.valid[toBase(corners)] = true
    end
    local order = {}
    for corners in pairs(level.tiles) do order[#order + 1] = corners end
    table.sort(order)
    for _, corners in ipairs(order) do
        expand(corners, function(one)
            if one == corners or not level.tiles[one] and not (level.like and level.like[one]) then add(one, level.tiles[corners]) end
        end)
    end
    if not model.choices["...."] then
        model.choices["...."] = { rules = {}, tiles = { EMPTY }, set = { [EMPTY] = true } }
        model.valid["...."] = true
    end
    for corners, list in pairs(level.also or {}) do
        for _, entry in ipairs(list) do
            local isRule = type(entry) == "table"
            for i = isRule and 2 or 1, isRule and #entry or 1 do
                local tile = isRule and entry[i] or entry
                label(tile, (corners:gsub("*", "?")))
                if isRule then model.needs[tile] = readCondition(entry[1], model.main) end
            end
        end
    end
    for corners, other in pairs(level.like or {}) do
        expand(corners, function(one)
            if one == corners or not level.tiles[one] and not level.like[one] then
                model.choices[one] = assert(model.choices[other], other)
                model.valid[toBase(one)] = true
                if level.complete then unfinished[one] = true end
            end
        end)
    end
    for corners in pairs(model.valid) do model.list[#model.list + 1] = corners end
    table.sort(model.list)
    for i, corners in ipairs(model.list) do
        model.names[i] = { corners:sub(1, 1), corners:sub(2, 2), corners:sub(3, 3), corners:sub(4, 4) }
    end
    setmetatable(model.base, { __index = function(base, letter)
        base[letter] = letter
        return letter
    end })
    -- Can something that isn't a part of the terrain, like a window, be in a place with such corners?
    function model.fits(tile, corners)
        for _, own in ipairs(meanings[tile] or {}) do
            local same = true
            for i = 1, 4 do
                local letter = own:sub(i, i)
                same = same and (letter == "?" or letter == corners:sub(i, i))
            end
            if same then return true end
        end
        return false
    end
    model.firm = 1 -- how many rows below a floor matter for it
    for letter, kind in pairs(model.floors) do
        model.base[letter] = model.main
        model.firm, model.behind = max(model.firm, kind.firm or 0), model.behind or kind.behind
    end
    -- Can these two materials be right next to each other, side by side or the first one above the second one?
    function model.canMeet(first, second, isAbove)
        local corners = toBase(isAbove and first .. first .. second .. second or first .. second .. first .. second)
        return model.valid[corners] ~= nil and not unfinished[corners]
    end
    -- Can a tile have these corners? Those that aren't known are nil. Any other tile can be anywhere.
    function model.canBe(tile, first, second, third, fourth)
        local list, base = meanings[tile], model.base
        if not list then return true end
        for _, own in ipairs(list) do
            local one, two, three, four = own:sub(1, 1), own:sub(2, 2), own:sub(3, 3), own:sub(4, 4)
            if (not first or one == "?" or base[one] == first) and (not second or two == "?" or base[two] == second)
                and (not third or three == "?" or base[three] == third) and (not fourth or four == "?" or base[four] == fourth) then
                return true
            end
        end
        return false
    end
    return model
end

-- Tells how big the map is, in tiles. Corners outside of it repeat the nearest ones.
function terrain.setSize(model, width, height)
    model.width, model.height = width, height
    model.right, model.bottom = model.single and width - 1 or width, model.single and height - 1 or height
end

-- Reads corners of the map; `get(x, y)` returns a tile. A corner is what most of the tiles around it say. An empty tile
-- counts less, because it may be a place where a map isn't finished. Also returns a table with corners that are known already.
function terrain.reader(model, get)
    local known, at, maybe, base, floors, main, open = {}, model.at, model.maybe, model.base, model.floors, model.main, model.open
    local flat = next(model.flat) and model.flat
    local right, bottom = model.right, model.bottom
    local read
    function read(x, y)
        -- Far outside there's nothing, so that who looks for the end of something always finds it.
        if x < -FAR or y < -FAR or x > right + FAR or y > bottom + FAR then return AIR end
        if x < 0 then x = 0 elseif x > right then x = right end
        if y < 0 then y = 0 elseif y > bottom then y = bottom end
        local k = (y + 16) * 65536 + x + 16 -- as in `key`
        local material = known[k]
        if material then return material end
        local best, most, votes, possible = AIR, 0, {}, nil
        local isEdge = x == 0 or y == 0 or x == right or y == bottom -- where only two tiles meet
        local top, under, bare -- what lies there: by tiles above, by tiles below, and if tiles above show nothing
        for i = 1, 4 do
            local tile = get(x - AROUND[i][1], y - AROUND[i][2])
            local letter = at[i][tile]
            if flat and i < 3 and flat[letter] then
                known[k] = letter
                return letter
            end
            if not letter and maybe[i][tile] then
                -- A tile that fits more than one shape counts only when the others say nothing.
                possible = possible or {}
                for one in pairs(maybe[i][tile]) do possible[one] = (possible[one] or 0) + 1 end
            elseif letter then
                if floors[letter] then
                    if i > 2 then top = letter else under = letter end
                elseif i > 2 and letter == main then
                    bare = true
                end
                letter = base[letter]
                local count = (votes[letter] or 0) + (tile == EMPTY and 0.4 or 1)
                votes[letter] = count
                if count > most or count == most and ((best == AIR) ~= isEdge or letter == main and best ~= AIR and open[best]) then
                    best, most = letter, count -- a rock is in front of what's behind it
                end
            end
        end
        if most == 0 and possible then
            -- Out of what fits the most tiles take what goes together with the corners above and on the left, then what is above, and
            -- then what is on the left.
            for _, count in pairs(possible) do most = max(most, count) end
            local above, left = y > 0 and base[read(x, y - 1)] or nil, x > 0 and base[read(x - 1, y)] or nil
            local first = above and left and base[read(x - 1, y - 1)] or nil
            local next = above and x < right and base[read(x + 1, y - 1)] or nil
            local aboveLeft, aboveRight, belowLeft = get(x - 1, y - 1), get(x, y - 1), get(x - 1, y)
            local score
            for letter, count in pairs(possible) do
                if count == most then
                    local own = (model.canBe(aboveLeft, first, above, left, letter) and 8 or 0)
                        + (model.canBe(aboveRight, above, next, letter) and 8 or 0) + (model.canBe(belowLeft, left, letter) and 8 or 0)
                        + (letter == above and 2 or letter == left and 1 or 0)
                    if not score or own > score or own == score and letter < best then best, score = letter, own end
                end
            end
        end
        top = top or not bare and under
        if top and best == main then best = top end
        known[k] = best
        return best
    end
    return read, known
end

local function cornersOf(at, x, y) return at(x, y) .. at(x + 1, y) .. at(x, y + 1) .. at(x + 1, y + 1) end
terrain.cornersOf = cornersOf

-- Goes down from a tile to the first corners that differ from its lower ones.
local function endsWith(base, at, x, y, wanted)
    local left, right = base[at(x, y + 1)], base[at(x + 1, y + 1)]
    for row = y + 2, y + FAR do
        local one, other = base[at(x, row)], base[at(x + 1, row)]
        if one ~= left or other ~= right then return one == wanted[1] and other == wanted[2] end
    end
    return false
end

-- Is a condition true in a place?
local function isTrue(base, at, x, y, tests)
    for _, test in ipairs(tests) do
        if test.down then
            if not endsWith(base, at, x, y, test.down) then return false end
        else
            local letter = at(x + test[1], y + test[2])
            if test[3] and letter ~= test[3] and base[letter] ~= test[3] or not test[3] and base[letter] == test[4] then return false end
        end
    end
    return true
end

-- Can an unusual tile from `also` be in this place?
function terrain.isPossible(model, at, tile, x, y) return not model.needs[tile] or isTrue(model.base, at, x, y, model.needs[tile]) end

-- Tiles that fit in a place: a table with `tiles` and `set`, or nil.
function terrain.choose(model, at, x, y)
    local corners, base, choices = cornersOf(at, x, y), model.base, model.choices
    local choice = choices[corners] or choices[model.toBase(corners:sub(1, 2)) .. corners:sub(3, 4)]
        or choices[model.toBase(corners)]
    if not choice then return nil, corners end
    for _, rule in ipairs(choice.rules) do
        if isTrue(base, at, x, y, rule.when) then return rule, corners end
    end
    return choice, corners
end

-- Changes corners that weren't asked for until there's a tile for every place. `chain` says for each corner how many changes one after
-- another led to it, so that repairs that find no end don't go on along the whole map. What had no tile before the change either,
-- as `first` tells, only counts right next to it: original maps have such places at their ends and where nobody can see them.
local function repair(model, now, set, locked, cells, erasing, material, chain, first)
    local changed = {} -- how many times each corner was changed
    local costs, valid, base = model.costs, model.valid, model.base
    local function solid(x, y) return base[now(x, y)] end
    local function cost(from, to, k)
        local extra = locked(k) + (changed[k] or 0) * 30
        local x, y = split(k)
        local own = model.cost and model.cost(from, to, x, y, now, erasing) or costs[(erasing and "-" or "+") .. from .. to] or costs[from .. to]
        if own then return own + extra end
        if erasing then return (to == AIR and 1 or from == AIR and 5 or 2) + extra end
        return (from == AIR and (to == material and 1 or 1.4) or to == AIR and 20 or to == material and 2 or 2.4) + extra
    end
    local list, queued = {}, {}
    local function add(k)
        if not queued[k] then
            queued[k] = true
            list[#list + 1] = k
        end
    end
    for _, k in ipairs(cells) do add(k) end
    local i, steps = 1, 0
    while list[i] and steps < 20000 do
        local x, y = split(list[i])
        queued[list[i]] = nil
        list[i] = false
        i = i + 1
        local own = { solid(x, y), solid(x + 1, y), solid(x, y + 1), solid(x + 1, y + 1) }
        if not valid[table.concat(own)] and x >= 0 and y >= 0 and x < model.width and y < model.height then
            steps = steps + 1
            local full = { now(x, y), now(x + 1, y), now(x, y + 1), now(x + 1, y + 1) }
            local length
            for n = 1, 4 do
                local other = chain[key(x + AROUND[n][1], y + AROUND[n][2])]
                if other and (not length or other < length) then length = other end
            end
            length = length or 0
            local isRaw = length >= RAW and first and not valid[cornersOf(function(i, j) return base[first(i, j)] end, x, y)]
            local found = {}
            for number, letters in ipairs(isRaw and {} or model.names) do
                local total = 0
                for n = 1, 4 do
                    if own[n] ~= letters[n] then
                        local k = key(x + AROUND[n][1], y + AROUND[n][2])
                        total = total + cost(own[n], letters[n], k) + (length + 1 >= LONGEST and not chain[k] and 1000 or 0)
                        if total >= 1000 then break end
                    end
                end
                if total < 1000 then found[#found + 1] = { total, number } end
            end
            table.sort(found, function(a, b) return a[1] ~= b[1] and a[1] < b[1] or a[1] == b[1] and a[2] < b[2] end)
            -- Out of those that cost about the same take the one that spoils the least around.
            local best, least
            for _, candidate in ipairs(found) do
                if candidate[1] > found[1][1] + 1.5 then break end
                local letters, total = model.names[candidate[2]], candidate[1]
                for n = 1, 4 do set(x + AROUND[n][1], y + AROUND[n][2], letters[n]) end
                for dy = -1, 1 do
                    for dx = -1, 1 do
                        if not valid[cornersOf(solid, x + dx, y + dy)] then total = total + 0.6 end
                    end
                end
                if not least or total < least then best, least = letters, total end
            end
            for n = 1, 4 do set(x + AROUND[n][1], y + AROUND[n][2], full[n]) end
            for n = 1, 4 do
                if best and best[n] ~= own[n] then
                    local cornerX, cornerY = x + AROUND[n][1], y + AROUND[n][2]
                    local k = key(cornerX, cornerY)
                    set(cornerX, cornerY, best[n])
                    changed[k] = (changed[k] or 0) + 1
                    chain[k] = min(chain[k] or length + 1, length + 1)
                    for dy = -1, 0 do
                        for dx = -1, 0 do add(key(cornerX + dx, cornerY + dy)) end
                    end
                end
            end
        end
    end
end

-- Some rocks have no tiles for certain narrow shapes. Such a place grows a little when it's painted, and goes away when something
-- next to it was erased. `level.least` tells which shapes there are no tiles for:
--   thin: a platform one row of corners high,
--   steps: stairs with steps one tile wide (seen from above) or one tile high (seen from below),
--   narrow: a pillar two columns of corners wide; wider ones and those of one column are fine.
local function smooth(model, now, set, changes, wanted, locked, before, material, round)
    local rules, main, base, again = model.least, model.main, model.base, false
    local isBack = not material or model.open[material] -- something is being erased or put in the background
    local isDug = isBack or model.whole:find(material, 1, true) ~= nil -- or it's a river
    local trialX, trialY -- a place that isn't filled yet
    local function solid(x, y) return x == trialX and y == trialY or base[now(x, y)] == main end
    -- What was like that before stays: original maps have some of these shapes under their rivers and in front of their walls.
    local function isNew(...)
        local list = { ... }
        for i = 1, #list, 2 do
            local letter = changes[key(list[i], list[i + 1])]
            if letter and (base[letter] == main) ~= (base[before(list[i], list[i + 1])] == main) then return true end
        end
        return false
    end
    local function change(fills, x, y)
        if x < 0 or y < 0 or x > model.right or y > model.bottom or locked(key(x, y)) >= 100 or solid(x, y) == fills then
            return false
        end
        local letter = fills and main
        if not fills then
            for _, side in ipairs(STRAIGHT) do
                local other = now(x + side[1], y + side[2])
                if model.base[other] ~= main and (not letter or other == material) then letter = other end
            end
        end
        if not letter then return false end
        set(x, y, letter)
        again = true
        return true
    end
    -- How many steps one tile high there would be under the rock around a place that gets filled.
    local function countSteps(way)
        local number = 0
        trialX, trialY = way[2], way[3]
        for y = trialY - 1, trialY + 2 do
            for x = trialX - 1, trialX + 1 do
                if solid(x, y) and not solid(x, y + 1) then
                    for side = -1, 1, 2 do
                        if solid(x + side, y - 1) and not solid(x + side, y) then number = number + 1 end
                    end
                end
            end
        end
        trialX, trialY = nil, nil
        return number
    end
    -- Makes the first of changes that can be made: { fills, x, y }. When it doesn't help, because something else undoes it, the
    -- next rounds begin with others. A river isn't filled when there's anything else to do, at least in the first rounds.
    local function fix(ways)
        local first = floor((round - 1) / 3)
        for part = 1, 2 do
            for i = 0, #ways - 1 do
                local way = ways[(first + i) % #ways + 1]
                local isRiver = first < 2 and way[1] and model.whole:find(now(way[2], way[3]), 1, true) ~= nil
                if isRiver == (part == 2) and change(way[1], way[2], way[3]) then return end
            end
        end
    end
    -- The lower edge of a rock that is being painted, with a step one tile high in this corner. All of it is changed at once: it goes
    -- down by as few corners as possible, so that there are only higher steps, and nothing narrow hangs from it.
    local function smoothEdge(x, y)
        local function isPainted(i, row)
            return base[wanted[key(i, row)] or AIR] == main or base[changes[key(i, row)] or AIR] == main and base[before(i, row)] ~= main
        end
        -- The row of the edge in the next column, or nothing where the rock ends.
        local function follow(i, row, side)
            if i + side < 0 or i + side > model.right then return end
            if solid(i + side, row) then
                while row < model.bottom and solid(i + side, row + 1) do row = row + 1 end
                return row
            end
            while row > 0 and solid(i, row) do
                if solid(i + side, row) then return row end
                row = row - 1
            end
        end
        local edge = { { x = x, y = y, isFixed = not isPainted(x, y) } }
        for side = -1, 1, 2 do
            local last = side < 0 and edge[1] or edge[#edge]
            while last and not last.isFixed do
                local row = follow(last.x, last.y, side)
                last = row and { x = last.x + side, y = row, isFixed = #edge > LONG or not isPainted(last.x + side, row) }
                if last then table.insert(edge, side < 0 and 1 or #edge + 1, last) end
            end
        end
        -- The cheapest way to each state: how much lower it is there, `kind`: 0 after the end of the rock, 1 after a step down, -1 after
        -- a step up, and how many columns it has been so, up to 3.
        local states = {}
        local function isFree(i, row)
            local x = edge[i].x
            for side = -1, 1, 2 do
                -- Another rock next to it would become one with it.
                for j = row, row + 1 do
                    if solid(x + side, j) and not (edge[i + side] and edge[i + side].y >= j) then return false end
                end
            end
            return row < model.bottom and locked(key(x, row)) < 100 and not model.whole:find(now(x, row), 1, true)
                and not solid(x, row) and not solid(x, row + 1)
        end
        for i, place in ipairs(edge) do
            local nextStates, was = {}, i > 1 and place.y - edge[i - 1].y or 0 -- the step that was painted
            for lower = 0, place.isFixed and 0 or LOWER do
                local row = place.y + lower
                if lower > 0 and not isFree(i, row) then break end
                local function add(kind, width, cost, from)
                    local id = lower * 100 + (kind + 1) * 10 + width
                    cost = cost + lower + row % 2 * 0.1 -- it's always the same one of two that are as good
                    if not nextStates[id] or cost < nextStates[id].cost then
                        nextStates[id] = { row = row, x = place.x, top = place.y, kind = kind, width = width, cost = cost, from = from }
                    end
                end
                if i == 1 then
                    add((place.isFixed or place.x == 0) and -1 or 0, place.isFixed and 3 or 1, 0)
                end
                for _, state in pairs(states) do
                    local d, cost = row - state.row, state.cost
                    if d == 1 or d == -1 then cost = cost + 1000 end
                    if d < 0 and state.kind >= 0 and state.width < 3 then cost = cost + (state.width == 1 and 200 or 1000) end
                    if d ~= 0 then cost = cost + (d * was > 0 and 0.2 or 200) end
                    add(d == 0 and state.kind or d > 0 and 1 or -1, d == 0 and min(3, state.width + 1) or 1, cost, state)
                end
            end
            states = nextStates
        end
        local best, isEnd = nil, not edge[#edge].isFixed and edge[#edge].x < model.right
        for _, state in pairs(states) do
            if isEnd and state.kind == 1 and state.width < 3 then state.cost = state.cost + (state.width == 1 and 200 or 1000) end
            if not best or state.cost < best.cost then best = state end
        end
        while best do
            for row = best.top + 1, best.row do change(true, best.x, row) end
            best = best.from
        end
    end
    -- A step one tile high under a rock, from a corner up to the next column.
    local function isLowStep(x, y, side)
        return solid(x, y) and not solid(x, y + 1) and solid(x + side, y - 1) and not solid(x + side, y)
            and isNew(x, y, x, y + 1, x + side, y - 1, x + side, y)
    end
    local list, seen = {}, {}
    for k in pairs(changes) do
        local x, y = split(k)
        for dy = -1, 1 do
            for dx = -2, 1 do
                local near = key(x + dx, y + dy)
                if not seen[near] and x + dx >= 0 and y + dy >= 0 and x + dx <= model.right and y + dy <= model.bottom then
                    seen[near] = true
                    list[#list + 1] = near
                end
            end
        end
    end
    table.sort(list)
    for _, k in ipairs(list) do
        local x, y = split(k)
        if rules.thin and solid(x, y) and not solid(x, y - 1) and not solid(x, y + 1) and isNew(x, y, x, y - 1, x, y + 1) then
            local less, below, above = { false, x, y }, { true, x, y + 1 }, { true, x, y - 1 }
            fix(isBack and { less, below, above } or { below, above, less })
        end
        if rules.steps then
            -- The part that has just been painted is the one that changes. Otherwise a long line of steps would fill up.
            for side = -1, 1, 2 do
                if solid(x, y) and not solid(x, y - 1) and solid(x - side, y - 1) and not solid(x + side, y)
                    and isNew(x, y, x, y - 1, x - side, y - 1, x + side, y) then
                    local less, wider, higher = { false, x, y }, { true, x + side, y }, { true, x, y - 1 }
                    fix(isDug and { less, wider, higher }
                        or wanted[key(x - side, y - 1)] and not wanted[k] and { higher, wider, less } or { wider, higher, less })
                end
                if (isBack or round > EDGES) and isLowStep(x, y, side) then
                    local less, deeper = { false, x, y }, { false, x + side, y - 1 }
                    local wider, lower = { true, x + side, y }, { true, x, y + 1 }
                    local isLower = wanted[k] and not wanted[key(x + side, y - 1)]
                    local number = not isBack and countSteps(lower) - countSteps(wider) or 0
                    if number ~= 0 then isLower = number < 0 end
                    fix(isBack and (wanted[key(x + side, y)] and { deeper, less, wider } or { less, deeper, wider })
                        or isLower and { lower, wider, less } or { wider, lower, less })
                end
            end
        end
        if rules.narrow and solid(x, y) and solid(x + 1, y) and not solid(x - 1, y) and not solid(x + 2, y)
            and isNew(x, y, x + 1, y, x - 1, y, x + 2, y) then
            local less, wider, other = { false, x + 1, y }, { true, x + 2, y }, { true, x - 1, y }
            fix(isDug and { less, { false, x, y }, wider, other } or { wider, other, less })
        end
    end
    -- When the rest is done.
    for _, k in ipairs(rules.steps and not isBack and not again and round <= EDGES and list or {}) do
        local x, y = split(k)
        for side = -1, 1, 2 do
            if isLowStep(x, y, side) then
                smoothEdge(x, y)
                if isLowStep(x, y, side) then smoothEdge(x + side, y - 1) end
            end
        end
    end
    return again
end

-- Which corners of a floor from x1 to x2 grass can cover: it never touches a wall, there's a step down in front of one. Nothing when
-- that leaves less than two corners.
local function findCovered(model, at, x1, x2, y)
    local function isWall(x) return x >= 0 and x <= model.right and model.base[at(x, y)] == model.main end
    local first, last = isWall(x1 - 1) and x1 + 1 or x1, isWall(x2 + 1) and x2 - 1 or x2
    if (first > x1 or last < x2) and (last <= first or y >= model.bottom) then return end
    return first, last
end

-- Can grass be under all corners from x1 to x2 in a row, now or after it's painted there? It never takes the place of spikes.
function terrain.canCover(model, at, x1, x2, y)
    local function isFloor(x)
        local kind = model.floors[at(x, y)]
        return x >= 0 and x <= model.right and model.base[at(x, y)] == model.main and model.open[at(x, y - 1)] and not (kind and kind.walls)
    end
    local from, to = x1, x2
    for x = x1, x2 do if not isFloor(x) then return false end end
    while isFloor(from - 1) do from = from - 1 end
    while isFloor(to + 1) do to = to + 1 end
    local first, last = findCovered(model, at, from, to, y)
    return first ~= nil and first <= x1 and last >= x2
end

-- What lies on the top of the main material. Grass covers a hill from one end to the other, or not at all. Spikes fill a
-- pit from wall to wall; where a wall is missing, they get one. Only where original maps have none or a thin ledge under the spikes,
-- which `first` tells, it stays so. `needs(x, y)` tells which of them something above a corner can't be without, and `told(k)` which
-- one is a part of something else there: lava that falls into a lake. `taken(x, y)` is true for tiles of something else.
local function coverFloors(model, now, set, changes, wanted, locked, before, needs, first, told, taken)
    local floors, main, base, open = model.floors, model.main, model.base, model.open
    local again = false
    local function isFloor(x, y) return base[now(x, y)] == main and open[now(x, y - 1)] end
    -- Makes a step down at one end of a floor, next to a wall. Below it there has to be the material.
    local function makeStep(x, y, side)
        if locked(key(x, y)) >= 1000 then return false end
        for column = min(x, x - side), max(x, x - side) do
            if base[now(column, y + 1)] ~= main and locked(key(column, y + 1)) > 0 then return false end
        end
        return true, function()
            set(x, y, now(x, y - 1))
            for column = min(x, x - side), max(x, x - side) do
                if base[now(column, y + 1)] ~= main then set(column, y + 1, main) end
            end
            again = true
        end
    end
    -- What sticks out above the floor takes a whole row of tiles: there has to be the same background behind it, and no ceiling.
    local function makeSpace(x1, x2, y, cover, isOpen)
        local count, back = {}, nil
        for x = x1, x2 do
            local letter = now(x, y - 1)
            count[letter] = (count[letter] or 0) + 1
            if not back or count[letter] > count[back] then back = letter end
        end
        for x = x1, x2 do
            for row = y - 2, y - 1 do
                local letter, k = now(x, row), key(x, row)
                if letter ~= back and row >= 0 then
                    if locked(k) >= 1000 or not open[letter] and (wanted[k] or wanted[key(x, y)] ~= cover) then return false end
                    set(x, row, back)
                    again = true
                end
            end
        end
        -- They also lean on the wall to the right.
        if not isOpen and x2 < model.right and y > 1 and base[now(x2 + 1, y - 2)] ~= main then
            if locked(key(x2 + 1, y - 2)) >= 100 then return false end
            set(x2 + 1, y - 2, main)
            again = true
        end
        return true
    end
    local list, seen = {}, {}
    for k in pairs(changes) do list[#list + 1] = k end
    table.sort(list)
    for _, k in ipairs(list) do
        local cornerX, cornerY = split(k)
        for dy = -model.firm, 2 do
            for dx = model.behind and -2 or -1, 1 do
                local x, y = cornerX + dx, cornerY + dy
                if x >= 0 and y >= 0 and not seen[key(x, y)] then
                    local letter = now(x, y)
                    if not isFloor(x, y) then
                        seen[key(x, y)] = true
                        if floors[letter] then set(x, y, main) end
                    elseif not (floors[letter] and floors[letter].own) then
                        local x1, x2 = x, x
                        local function goesOn(i)
                            local kind = floors[now(i, y)]
                            return isFloor(i, y) and not (kind and kind.own)
                        end
                        while x1 > 0 and goesOn(x1 - 1) do x1 = x1 - 1 end
                        while x2 < model.right and goesOn(x2 + 1) do x2 = x2 + 1 end
                        local painted, present, needed = nil, nil, nil
                        local count, over, fresh = {}, 0, 0
                        for i = x1, x2 do
                            seen[key(i, y)] = true
                            local here, asked = now(i, y), wanted[key(i, y)]
                            if asked and floors[asked] and floors[asked].own then asked = main end
                            if asked and base[asked] == main then
                                painted = painted ~= nil and floors[painted] and painted or asked
                                if floors[before(i, y)] then over = over + 1 else fresh = fresh + 1 end
                            end
                            if floors[here] then
                                count[here] = (count[here] or 0) + 1
                                if not present or count[here] > count[present] then present = here end
                            end
                            needed = needed or needs and needs(i, y)
                        end
                        local cover = needed or painted or present
                        -- Rock that makes a floor longer gets what lies on the rest of it. It has to be painted over that to replace it.
                        if not needed and painted and not floors[painted] and present and (floors[present].walls or fresh >= over) then
                            cover = present
                        end
                        local kind = cover and floors[cover]
                        local wallLeft = x1 > 0 and base[now(x1 - 1, y)] == main
                        local wallRight = x2 < model.right and base[now(x2 + 1, y)] == main
                        local function isOld(i, j) return now(i, j) == first(i, j) end
                        local function isOpen(i, side) return now(i, y) == cover and isOld(i, y) and isOld(i + side, y) end
                        local openRight, isThin = kind and kind.walls and not wallRight and isOpen(x2, 1), false
                        if kind and kind.walls then
                            wallLeft, wallRight = wallLeft or isOpen(x1, -1), wallRight or openRight
                            for i = x1, x2 do
                                isThin = isThin or now(i, y) == cover and isOld(i, y) and isOld(i, y + 1) and base[now(i, y + 1)] ~= main
                            end
                        end
                        if not kind then
                            for i = x1, x2 do if floors[now(i, y)] then set(i, y, main) end end
                        elseif not kind.walls then
                            local first, last = findCovered(model, now, x1, x2, y)
                            local left, right = true, true
                            local makeLeft, makeRight
                            if first and first > x1 then left, makeLeft = makeStep(x1, y, -1) end
                            if first and last < x2 then right, makeRight = makeStep(x2, y, 1) end
                            if first and left and right then
                                if makeLeft then makeLeft() end
                                if makeRight then makeRight() end
                            else
                                first, last = x2 + 1, x2
                            end
                            for i = x1, x2 do
                                local new = i >= first and i <= last and cover or main
                                local isStep = first <= last and (i < first or i > last)
                                if not isStep and now(i, y) ~= new then set(i, y, new) end
                            end
                        else
                            local deep, firm = true, kind.firm or 0
                            -- What kills are tiles of the ground below, also next to a wall. Spikes can go on behind its edge.
                            local function isWall(i) return base[now(i, y - 1)] == main and base[now(i, y)] == main end
                            local from, to = x1, x2
                            if firm > 0 and wallLeft then from = max(x1 - 1, 0) end
                            if firm > 0 and wallRight then to = min(x2 + (kind.behind and isWall(x2 + 2) and 2 or 1), model.right) end
                            for i = from, to do
                                for depth = 1, (i < x1 or i > x2) and firm or kind.depth or 1 do
                                    if base[now(i, y + depth)] ~= main and not (isThin and isOld(i, y + depth)) then
                                        if locked(key(i, y + depth)) == 0 then
                                            set(i, y + depth, main)
                                            again = true
                                        else
                                            deep = false
                                        end
                                    end
                                end
                            end
                            if deep and kind.tall and (wallLeft or x1 == 0) and (wallRight or x2 == model.right)
                                and not makeSpace(x1, x2, y, cover, openRight) then
                                for i = x1, x2 do if floors[now(i, y)] then set(i, y, main) end end
                            elseif deep and (wallLeft or x1 == 0) and (wallRight or x2 == model.right) then
                                for i = x1, x2 do if now(i, y) ~= cover then set(i, y, cover) end end
                            else
                                local function isFirm(column)
                                    for depth = 1, firm do
                                        if base[now(column, y + depth)] ~= main and not (isThin and isOld(column, y + depth)) then return false end
                                    end
                                    -- Something else can't be in its place, such as lava that comes out of the rock there.
                                    local isNew = firm > 0 and column >= x1 and column <= x2 and first(column, y) ~= cover
                                    return not isNew or not taken(column - 1, y + firm - 1) and not taken(column, y + firm - 1)
                                end
                                local function isHeld(column) return told(key(column, y)) == now(column, y) end
                                -- Lava that falls into a lake gets narrower when there has to be a wall.
                                local function supported(column)
                                    for depth = 1, kind.depth or 1 do
                                        if base[now(column, y + depth)] ~= main then return false end
                                    end
                                    return locked(key(column, y - 1)) == 0 or isHeld(column)
                                end
                                local closedLeft = x1 == 0 or wallLeft and isFirm(x1 - 1)
                                local closedRight = x2 == model.right or wallRight and isFirm(x2 + 1) and isFirm(to)
                                -- Runs of spikes that touch something else than a wall, or have no ground.
                                local i = x1
                                while i <= x2 do
                                    if not floors[now(i, y)] then
                                        i = i + 1
                                    elseif not isFirm(i) then
                                        set(i, y, main)
                                        i = i + 1
                                    else
                                        local first, last = i, i
                                        while last < x2 and floors[now(last + 1, y)] and isFirm(last + 1) do last = last + 1 end
                                        i = last + 1
                                        local from, to = first, last
                                        -- Without a wall it ends right where the lava falls.
                                        local endsLeft = first == x1 and (closedLeft or not wallLeft and isHeld(first))
                                        local endsRight = last == x2 and (closedRight or not wallRight and isHeld(last))
                                        while not endsLeft and from <= to and not supported(from) do from = from + 1 end
                                        while not endsRight and to >= from and not supported(to) do to = to - 1 end
                                        local openLeft, openRight = not (from == x1 and endsLeft), not (to == x2 and endsRight)
                                        local length = to - from + 1 - (openLeft and 1 or 0) - (openRight and 1 or 0)
                                        for column = first, last do
                                            if column < from or column > to or length < 2 then set(column, y, main) end
                                        end
                                        if length >= 2 then
                                            for _, column in ipairs({ openLeft and from or -1, openRight and to or -1 }) do
                                                if column >= 0 then
                                                    for row = y - (kind.tall and 2 or 1), y do set(column, row, main) end
                                                    again = true
                                                end
                                            end
                                        end
                                    end
                                end
                            end
                        end
                    end
                end
            end
        end
    end
    return again
end

-- Lets the level finish shapes for which there are more rules than a list of tiles can tell, such as water at the bottom of
-- a cave. `complete` gets a table with functions and the changed corners. It's called again until it changes nothing.
-- Says if the water (or other background) at a corner ends in the air: "under" it, "beside" it, or false. The original maps have such seas
-- where nobody can see them, and there's nothing to finish in them.
function terrain.bare(model, at)
    local known = {}
    return function(x, y)
        if known[key(x, y)] == nil then
            local letter, found = at(x, y), {}
            for _, side in ipairs(STRAIGHT) do
                local column, row, far = x, y, 0
                while side[2] >= 0 and far < WIDEST and at(column, row) == letter do
                    column, row, far = column + side[1], row + side[2], far + 1
                end
                found[side[2]] = found[side[2]] or at(column, row) == AIR
            end
            known[key(x, y)] = found[1] and "under" or found[0] and "beside" or false
        end
        return known[key(x, y)]
    end
end

local function completeShapes(model, now, set, changes, wanted, locked, material, round, notes, before, erasing, allows)
    local base, again, list = model.base, false, {}
    for k in pairs(changes) do list[#list + 1] = k end
    table.sort(list)
    -- `material` is what is being painted. `notes` is a table for the level, the same one in every round.
    local shape = {
        right = model.right, bottom = model.bottom, key = key, split = split, material = material, round = round, notes = notes,
        before = before, erasing = erasing, -- a function that reads corners as they were, and whether it's the eraser
    }
    notes.bare = notes.bare or terrain.bare(model, before)
    shape.bare = notes.bare -- was it a sea without banks or a bottom?
    -- The material of a corner, without what lies on its top.
    function shape.at(x, y) return base[now(x, y)] end
    shape.now = now
    function shape.wanted(x, y) return wanted[key(x, y)] end
    function shape.can(x, y, letter)
        return x >= 0 and y >= 0 and x <= model.right and y <= model.bottom and allows(key(x, y), letter)
    end
    function shape.put(x, y, letter)
        if not shape.can(x, y, letter) or now(x, y) == letter then return false end
        set(x, y, letter)
        again = true
        return true
    end
    model.complete(shape, list)
    return again
end

-- Changes corners of a map.
-- `wanted`: { [key of a corner] = letter }.
-- `painted`: { [key of a tile] = true } for tiles that are drawn anew even if they fit, windows and all.
-- `blocked(x, y)`: true for tiles that belong to something else and have to stay.
-- `needs(x, y)`: the letter of what has to lie on the ground in a corner, such as grass under a hill, or nothing.
-- `keepsGaps`: true when the air stays between a rock and a wall next to it.
-- Returns { { x, y, tile }, ... }, a function that reads corners after the change, and those of `wanted` that weren't possible,
-- because something stands in the way.
function terrain.edit(model, get, wanted, painted, blocked, erasing, needs, chain, first, keepsGaps)
    local before, known = terrain.reader(model, get)
    local right, bottom = model.right, model.bottom
    local changes = {}
    local function now(x, y) -- it's called more often than anything else
        if x < 0 then x = 0 elseif x > right then x = right end
        if y < 0 then y = 0 elseif y > bottom then y = bottom end
        local k = (y + 16) * 65536 + x + 16 -- as in `key`
        return changes[k] or known[k] or before(x, y)
    end
    local function set(x, y, letter)
        if x >= 0 and y >= 0 and x <= right and y <= bottom then changes[key(x, y)] = letter end
    end
    local free, loose, isAbove, says = {}, {}, {}, {}
    local function isFree(k)
        if free[k] == nil then
            local x, y = split(k)
            free[k], loose[k], isAbove[k] = true, true, true
            for i = 1, 4 do
                local tileX, tileY = x - AROUND[i][1], y - AROUND[i][2]
                if not painted[key(tileX, tileY)] and blocked(tileX, tileY) then
                    free[k] = false
                    if i < 3 then isAbove[k] = false end
                    local tile = get(tileX, tileY)
                    local own = model.at[i][tile]
                    if own or model.maybe[i][tile] then loose[k] = false end
                    if own then says[k] = (says[k] == nil or says[k] == own) and own end
                end
            end
        end
        return free[k]
    end
    -- Can a corner have this letter? What covers everything, such as a waterfall, can have any background, and water can be right
    -- below anything.
    local function allows(k, letter)
        return isFree(k) or loose[k] and model.open[letter] or isAbove[k] and model.flat[letter] or says[k] == letter
    end
    local corners, cells = {}, {}
    for k in pairs(wanted) do corners[#corners + 1] = k end
    table.sort(corners)
    local function addCells(x, y)
        for i = 1, 4 do cells[#cells + 1] = key(x - AROUND[i][1], y - AROUND[i][2]) end
    end
    local refused = {}
    for _, k in ipairs(corners) do
        local x, y = split(k)
        if allows(k, wanted[k]) then set(x, y, wanted[k]) else refused[k] = wanted[k] end
        addCells(x, y)
    end
    -- A cave that ends just before a rock reaches it.
    if model.hasBack and not erasing and not keepsGaps then
        local open, base, main = model.open, model.base, model.main
        local filled = {}
        local function fill(x, y, back)
            set(x, y, back)
            addCells(x, y)
            filled[#filled + 1] = { x, y, back }
        end
        for _, k in ipairs(corners) do
            local x, y = split(k)
            for _, side in ipairs(STRAIGHT) do
                local own, gap, far = now(x, y), key(x + side[1], y + side[2]), now(x + 2 * side[1], y + 2 * side[2])
                if now(x + side[1], y + side[2]) == AIR and not wanted[gap] and isFree(gap) then
                    local back = base[own] == main and far or base[far] == main and own
                    if back and back ~= AIR and open[back] then fill(x + side[1], y + side[2], back) end
                end
            end
        end
        -- The same in a corner of a room.
        for i = 1, #filled do
            local one = filled[i]
            for _, side in ipairs(STRAIGHT) do
                local x, y = one[1] + side[1], one[2] + side[2]
                if now(x, y) == AIR and not wanted[key(x, y)] and isFree(key(x, y)) then
                    local rocks, isClosed = 0, true
                    for _, other in ipairs(STRAIGHT) do
                        local letter = now(x + other[1], y + other[2])
                        if base[letter] == main then rocks = rocks + 1 elseif letter ~= one[3] then isClosed = false end
                    end
                    if isClosed and rocks > 0 then fill(x, y, one[3]) end
                end
            end
        end
    end
    -- What was painted gives way only when there's no other way out, and what belongs to something else never does.
    local function locked(k)
        return not isFree(k) and 1000 or wanted[k] and 100 or 0
    end
    local function told(k) return not isFree(k) and says[k] end
    local function taken(x, y) return not painted[key(x, y)] and blocked(x, y) end
    -- What is painted grows more easily than the rest.
    local count, material = {}, nil
    for _, k in ipairs(corners) do
        local letter = model.base[wanted[k]]
        if letter ~= AIR then
            count[letter] = (count[letter] or 0) + 1
            if not material or count[letter] > count[material] then material = letter end
        end
    end
    -- Without any corners to change it's a look at what doesn't fit together in painted places.
    if #corners == 0 then
        for k in pairs(painted) do
            local x, y = split(k)
            cells[#cells + 1] = k
            for i = 1, 4 do set(x + AROUND[i][1], y + AROUND[i][2], now(x + AROUND[i][1], y + AROUND[i][2])) end
        end
        table.sort(cells)
    end
    local notes = {}
    -- What the level knows about its shapes goes before a search for any that fit.
    if #corners == 0 and model.complete then
        completeShapes(model, now, set, changes, wanted, locked, material, 1, notes, before, erasing, allows)
    end
    -- Chains of repairs begin with what was painted, and with water that flows. What else is changed because of a repair next to it
    -- belongs to the same chain.
    chain = chain or {}
    local function link()
        local rest, list = {}, {}
        for k, letter in pairs(changes) do
            if not chain[k] and model.open[letter] and letter ~= AIR then
                chain[k] = 0
            elseif not chain[k] then
                rest[k], list[#list + 1] = true, k
            end
        end
        while #list > 0 do
            local found = {}
            for _, k in ipairs(list) do
                local x, y = split(k)
                local length
                for dy = -1, 1 do
                    for dx = -1, 1 do
                        local other = chain[key(x + dx, y + dy)]
                        if other and (not length or other < length) then length = other end
                    end
                end
                if length then found[k] = length + 1 end
            end
            for k, length in pairs(found) do chain[k], rest[k] = length, nil end
            list = {}
            for k in pairs(found) do
                local x, y = split(k)
                for dy = -1, 1 do
                    for dx = -1, 1 do
                        local other = key(x + dx, y + dy)
                        if rest[other] then rest[other], list[#list + 1] = false, other end
                    end
                end
            end
            for _, k in ipairs(list) do rest[k] = true end
        end
        for k in pairs(rest) do chain[k] = 0 end
    end
    for k in pairs(wanted) do chain[k] = 0 end
    link()
    repair(model, now, set, locked, cells, erasing, material, chain, first)
    if next(model.floors) or model.least or model.complete then
        for round = 1, ROUNDS do
            local again = model.least and smooth(model, now, set, changes, wanted, locked, before, material, round)
            again = coverFloors(model, now, set, changes, wanted, locked, before, needs, first or before, told,
                taken) or again
            again = model.complete and completeShapes(model, now, set, changes, wanted, locked, material, round, notes,
                before, erasing, allows) or again
            if not again then break end
            cells = {}
            for k in pairs(changes) do
                local x, y = split(k)
                for i = 1, 4 do cells[#cells + 1] = key(x - AROUND[i][1], y - AROUND[i][2]) end
            end
            table.sort(cells)
            link()
            repair(model, now, set, locked, cells, erasing, material, chain, first)
        end
    end

    -- What lies on a lake, such as the end of lava that falls into it, goes with the lake.
    local function hasLostLake(tile, x, y)
        local own = model.corners[tile]
        for i = 3, own and 4 or 0 do
            local letter = own:sub(i, i)
            local kind = model.floors[letter]
            if kind and kind.walls and now(x + AROUND[i][1], y + AROUND[i][2]) ~= letter then return true end
        end
        return false
    end
    local result, done = {}, {}
    local function draw(x, y)
        local k = key(x, y)
        if done[k] then return end
        done[k] = true
        local tile = get(x, y)
        if tile == OUTSIDE or not painted[k] and blocked(x, y) and not hasLostLake(tile, x, y) then return end
        local after, own = terrain.choose(model, now, x, y)
        if not after or after.set[tile] then return end
        if not painted[k] then
            local touched = false
            for i = 1, 4 do touched = touched or wanted[key(x + AROUND[i][1], y + AROUND[i][2])] ~= nil end
            if not touched and after == terrain.choose(model, before, x, y) then return end
            -- A window or a hole that someone put there stays as long as there's a wall around it, and a grate in a floor as long as
            -- nothing else lies on it.
            local isPossible = terrain.isPossible(model, now, tile, x, y) or not terrain.isPossible(model, before, tile, x, y)
            if not model.plain[tile] and isPossible and model.fits(tile, model.toBase(own:sub(1, 2)) .. own:sub(3)) then return end
        end
        result[#result + 1] = { x, y, after.tiles[chance(x, y, #after.tiles)] }
    end
    -- Tiles of a side that depend on how it ends far below.
    if model.looksDown then
        for k in pairs(changes) do
            local x, y = split(k)
            for column = x - 1, x do
                draw(column, y - 1)
                local row = y - 2
                while row >= 0 and row > y - FAR do
                    draw(column, row)
                    if now(column, row) ~= now(column, row + 1) or now(column + 1, row) ~= now(column + 1, row + 1) then break end
                    row = row - 1
                end
            end
        end
    end
    local all = {}
    for k in pairs(changes) do all[#all + 1] = k end
    for k in pairs(painted) do all[#all + 1] = k end
    table.sort(all)
    for _, k in ipairs(all) do
        local x, y = split(k)
        for dy = -2, 1 do
            for dx = -2, 1 do draw(x + dx, y + dy) end
        end
    end
    return result, now, refused
end

return terrain
