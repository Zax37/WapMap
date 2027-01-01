-- Brushes of level 13. brush/README.md describes the fields.

local terrain, own = include("terrain"), include("level13things")
local split, max, min = terrain.split, math.max, math.min

-- Letters of the terrain: r is the rock, w the wall in the background, c the inside of a cave, a the water.
local tiles = {
    ["...."] = { -2 },
    ["rrrr"] = {
        { "^a*", 62 }, { "^*a", 62 }, { "/a*<r*", 62 }, { "/*a>r*", 62 }, -- the deadly row under water
        { "^!!", 41 }, { "^!r", 71 }, { "^r!", 82 }, 52,
    },
    ["**rr"] = { 32 },
    ["...r"] = { 31 }, ["..r."] = { 37 }, [".r.r"] = { { "^..", 40 }, 51 }, ["r.r."] = { { "^..", 47 }, 59 },
    [".r.."] = { 105 }, ["rr.."] = { 106 }, ["r..."] = { 118 },
    [".rrr"] = { 61 }, ["r.rr"] = { 70 }, ["rrr."] = { 225 }, ["rr.r"] = { 226 },
    -- the wall in the background
    ["wwww"] = { 125 },
    ["...w"] = { 195 }, ["..ww"] = { 196 }, ["..w."] = { 197 }, [".w.w"] = { 206 }, ["w.w."] = { 207 },
    [".w.."] = { 208 }, ["ww.."] = { 209 }, ["w..."] = { 213 },
    [".www"] = { 202 }, ["w.ww"] = { 203 }, ["www."] = { 211 }, ["ww.w"] = { 210 },
    ["wwwr"] = { 167 }, ["wwrw"] = { 171 }, ["wrwr"] = { { "^!!", 173 }, 180 }, ["rwrw"] = { { "^!!", 175 }, 187 },
    ["wrww"] = { 188 }, ["rrww"] = { 189 }, ["rwww"] = { 191 },
    ["wrrr"] = { 182 }, ["rwrr"] = { 181 }, ["rrrw"] = { 228 }, ["rrwr"] = { 227 },
    -- caves; their walls look different when they go down to the water
    ["cccc"] = { 87 },
    ["cccr"] = { 222 }, ["ccrc"] = { 221 }, ["rcrr"] = { 181 }, ["crrr"] = { 182 }, ["crcr"] = { { "var", 89 }, 68 }, ["rcrc"] = { { "vra", 84 }, 64 },
    ["crcc"] = { 78 }, ["rrcc"] = { 79 }, ["rccc"] = { 75 }, ["rrrc"] = { { "vra", 73 }, 223 }, ["rrcr"] = { { "var", 80 }, 224 },
    -- water under the sky, in front of the wall, in a cave
    ["aaaa"] = { { "^..", 56 }, { "^ww", 56 }, 66 },
    ["..ra"] = { 33 }, ["..aa"] = { 34 }, ["..ar"] = { 36 }, ["wwra"] = { 192 }, ["wwaa"] = { 193 }, ["wwar"] = { 194 },
    ["rara"] = { { "^..", 54 }, { "^ww", 54 }, 65 }, ["arar"] = { { "^..", 57 }, { "^ww", 57 }, 67 },
    ["raca"] = { 63 }, ["arac"] = { 69 }, ["caca"] = { 76 }, ["acac"] = { 77 },
    ["ccaa"] = { 99 }, ["acaa"] = { 98 }, ["caaa"] = { 97 }, ["rcra"] = { { "^cc", 42 }, 94 }, ["crar"] = { 101 },
    ["rarr"] = { 109 }, ["aarr"] = { 110 }, ["arrr"] = { 114 },
}

-- Where the wall ends behind a rock, the rock is drawn as if the wall went on.
for _, corners in ipairs({
    ".wwr", "w.wr", "..wr", ".w.r", "w..r", ".wrw", "w.rw", "wwr.", "..rw", ".wr.", "w.r.", ".rw.", ".r.w", ".rww", "wrw.", "wr.w",
    "wr..", "r.w.", "r..w", "r.ww", "rw..", "rw.w", "rww.", ".rwr", "wr.r", "r.rw", "rwr.", "rr.w", "rrw.",
}) do
    tiles[corners] = tiles[corners:gsub("%.", "w")]
end

-- Shapes of caves and water that have no tiles. They are there only until `complete` below changes them.
local like = {}
for one in ("rca"):gmatch(".") do
    for two in ("rca"):gmatch(".") do
        for three in ("rca"):gmatch(".") do
            for four in ("rca"):gmatch(".") do
                local corners = one .. two .. three .. four
                local dry = corners:gsub("a", "c")
                if not tiles[corners] and dry ~= corners and dry ~= "rccr" and dry ~= "crrc" then like[corners] = dry end
            end
        end
    end
end

-- The rest of the rules. Water fills a cave or a pit from wall to wall, down to its deadly bottom, and a new cave has always some
-- water at the bottom. Rocks stick out of the water. Water under the sky is level with the ground.
local BUSHES = 3 -- how many rows of corners have to be free above water
local STUCK = 8 -- after so many rounds only rocks grow
local function complete(shape, list)
    local at, put, wanted, key, right, bottom = shape.at, shape.put, shape.wanted, shape.key, shape.right, shape.bottom
    local notes = shape.notes -- corners that were water, or have to be
    -- When there's no room for what the rules make, a rock takes the place, so that they always come to an end.
    local isStuck = shape.round > STUCK
    local seen = {}
    local function isInside(letter) return letter == "c" or letter == "a" end

    -- A row of corners around (x, y) for which `test` is true.
    local function findRow(x, y, test)
        local x1, x2 = x, x
        while x1 > 0 and test(x1 - 1, y) do x1 = x1 - 1 end
        while x2 < right and test(x2 + 1, y) do x2 = x2 + 1 end
        return x1, x2
    end

    -- Has anything changed next to a surface or a floor in row y? What was there before stays as it is, also in raw parts of the maps.
    local function isTouched(x, y)
        for row = max(0, y - BUSHES), min(bottom, y + 1) do
            for column = max(0, x - 1), min(right, x + 1) do
                if at(column, row) ~= shape.before(column, row) then return true end
            end
        end
        return false
    end
    local function isAnyTouched(x1, x2, y)
        for x = x1, x2 do if isTouched(x, y) then return true end end
        return false
    end

    -- The sea at the end of the original map has neither banks nor a bottom. There's nothing to finish in it.
    local function isSea(x, y) return shape.before(x, y) == "a" and shape.bare(x, y) end
    local function hasSea(x1, x2, y)
        for x = x1, x2 do if isSea(x, y) then return true end end
        return false
    end

    local function isPuddle(x, y) return at(x, y) == "a" and at(x, y - 1) == "c" and at(x, y + 1) ~= "a" end
    -- A cave that was dug deeper: what was at its old bottom goes to the new one.
    local function drain(x, y)
        if x < 0 or y < 1 or x > right or not isPuddle(x, y) then return end
        local x1, x2 = findRow(x, y, isPuddle)
        for i = x1, x2 do
            put(i, y, "c")
            notes[key(i, y)] = true
        end
    end

    -- Water goes down, and sideways on the bottom and at its surface.
    local function flow(x, y)
        local stack = { { x, y } }
        while #stack > 0 do
            local place = table.remove(stack)
            local column, line = place[1], place[2]
            local isWide = line == bottom or at(column, line + 1) == "r" or line > 0 and at(column, line - 1) == "c"
            for _, side in ipairs({ { 0, 1 }, isWide and { -1, 0 } or nil, isWide and { 1, 0 } or nil }) do
                local i, row = column + side[1], line + side[2]
                if i >= 0 and i <= right and row <= bottom and at(i, row) == "c" and put(i, row, "a") then
                    stack[#stack + 1] = { i, row }
                end
            end
        end
    end

    local function isWater(x, y) return at(x, y) == "a" end
    -- From water to a rock, down to its bottom. In a cave that the water goes through there's a cave again.
    local function fill(x, y)
        local isInCave = false
        while y <= bottom and at(x, y) == "a" do
            local x1, x2 = findRow(x, y, isWater)
            local isCave = x1 > 0 and x2 < right and at(x1 - 1, y) == "c" and at(x2 + 1, y) == "c"
            if isInCave and not isCave then return end
            put(x, y, isCave and "c" or "r")
            y, isInCave = y + 1, isCave
        end
    end

    local function isSurface(x, y) return at(x, y) == "a" and at(x, y - 1) ~= "a" end
    local function finishSurface(x, y)
        local x1, x2 = findRow(x, y, isSurface)
        local top, isPainted = "r", false
        for i = x1, x2 do
            seen[key(i, y)] = true
            local above = at(i, y - 1)
            if above == "." or above == "w" and top ~= "." or above == "c" and top == "r" then top = above end
            isPainted = isPainted or wanted(i, y) == "a"
        end
        if not isAnyTouched(x1, x2, y) or hasSea(x1, x2, y) then return end
        -- Only the part next to what was painted.
        local function fillTouched()
            local list = {}
            for i = x1, x2 do if isTouched(i, y) then list[#list + 1] = i end end
            for _, i in ipairs(list) do fill(i, y) end
        end
        if top == "r" then
            local side = at(x1 - 1, y) == "a" and x1 > 0 and x1 - 1 or at(x2 + 1, y) == "a" and x2 < right and x2 + 1
            if isStuck then return fillTouched() end
            for i = x1, x2 do
                if not side then
                    put(i, y, "c")
                elseif isPainted then
                    -- Under a bank of higher water: the bank goes away.
                    local row = y - 1
                    while row > 0 and at(side, row) == "a" do
                        put(i, row, "a")
                        row = row - 1
                    end
                    if at(side, row) == "c" then put(i, row, "c") end
                else
                    fill(i, y)
                end
            end
        elseif top == "c" then
            for i = x1, x2 do
                if at(i, y - 1) ~= "r" then
                    flow(i, y)
                elseif isStuck or wanted(i, y - 1) == "r" or at(i, y - 2) ~= "r" then
                    fill(i, y)
                else
                    put(i, y - 1, "c")
                end
            end
        elseif isStuck then
            local isFine = x1 < x2
            for i = max(0, x1 - 1), min(right, x2 + 1) do
                for row = max(0, y - (top == "." and BUSHES or 1)), y - 1 do isFine = isFine and at(i, row) == top end
            end
            if not isFine then fillTouched() end
        else
            -- Next to a higher wall there's a ledge.
            if x1 > 0 and at(x1 - 1, y - 1) == "r" then
                fill(x1, y)
                x1 = x1 + 1
            end
            if x2 < right and x2 >= x1 and at(x2 + 1, y - 1) == "r" then
                fill(x2, y)
                x2 = x2 - 1
            end
            if x2 < x1 then return end
            for i = x1 - 1, x2 + 1 do
                for row = y - (top == "." and BUSHES or 1), y - 1 do put(i, row, top) end
            end
            for i = x1, x2 do flow(i, y) end
            if x1 == x2 then
                -- Too narrow.
                if shape.erasing or shape.material == "r" then
                    fill(x1, y)
                elseif x2 + 1 < right and at(x2 + 1, y - 1) == top and at(x2 + 2, y - 1) == top then
                    put(x2 + 1, y, "a")
                elseif x1 > 1 and at(x1 - 1, y - 1) == top and at(x1 - 2, y - 1) == top then
                    put(x1 - 1, y, "a")
                else
                    fill(x1, y)
                end
            end
        end
    end

    local function finishWidth(x, y)
        local x1, x2 = findRow(x, y, isWater)
        if x1 == x2 and x > 0 and x < right and at(x - 1, y) == "r" and at(x + 1, y) == "r" then
            local side = at(x + 2, y) == "r" and 1 or -1
            if isStuck or shape.erasing or shape.material == "r" then
                fill(x, y)
            elseif not put(x + side, y, "a") then put(x - side, y, "a") end
        end
    end

    -- What is left of a cave between two rocks that came too close to each other: it's never that narrow.
    local function closeGap(x, y)
        if wanted(x, y) == "c" or shape.before(x, y) == "c" and not isTouched(x, y) then return end
        local isNarrow = x > 0 and x < right and at(x - 1, y) == "r" and at(x + 1, y) == "r"
        if isNarrow or y > 0 and y < bottom and at(x, y - 1) == "r" and at(x, y + 1) == "r" then put(x, y, "r") end
    end

    -- What is left of a wall that was dug through, on the floor or on the ceiling.
    local function cutRest(x, y)
        if x == 0 or x == right or y == 0 or y == bottom or wanted(x, y) or shape.before(x, y) ~= "r" or isStuck then return end
        if not isInside(at(x - 1, y)) or not isInside(at(x + 1, y)) then return end
        for _, side in ipairs({ -1, 1 }) do
            if isInside(at(x, y + side)) and shape.before(x, y + side) == "r" and at(x, y - side) == "r" then
                put(x, y, at(x - 1, y) == at(x + 1, y) and at(x - 1, y) or "c")
            end
        end
    end

    -- New water that is level with the floor of a cave next to it goes one row down when a higher floor would leave too little of
    -- that cave.
    local function lower(x, x1, x2, y)
        local isTooLow, from, to = false, findRow(x, y, isWater)
        for i = x1, x2 do
            local row = y - 1
            while row > 0 and at(i, row) == "a" do row = row - 1 end
            isTooLow = isTooLow or at(i, row) == "c" and (at(i, row - 1) == "r" or at(i, row - 1) == "c" and at(i, row - 2) == "r")
        end
        for i = from, to do
            if not isTooLow or isStuck or shape.before(i, y) == "a" or not shape.can(i, y, "c") or not shape.can(i, y + 1, "a") then
                return false
            end
        end
        for i = from, to do
            put(i, y, "c")
            put(i, y + 1, "a")
        end
        for i = from - 1, to + 1 do
            if not isInside(at(i, y + 2)) then put(i, y + 2, "r") end
        end
        return true
    end

    local function isFloor(x, y) return at(x, y) == "r" and isInside(at(x, y - 1)) end
    local function finishFloor(x, y)
        local x1, x2 = findRow(x, y, isFloor)
        local isWet, isDry, isLow, isNew, isOld = false, false, false, false, false
        for i = x1, x2 do
            seen[key(i, y)] = true
            if at(i, y - 1) == "c" then
                isDry = true
                isLow = isLow or at(i, y - 2) == "r"
            else
                isWet = true
            end
            isNew = isNew or wanted(i, y - 1) == "c" or notes[key(i, y - 1)]
            isOld = isOld or shape.before(i, y - 1) == "c" and shape.before(i, y) == "r"
        end
        if hasSea(x1, x2, y - 1) then return end
        -- Water that stands next to it covers all of it.
        if isDry and (x1 > 0 and at(x1 - 1, y - 1) == "a" or x2 < right and at(x2 + 1, y - 1) == "a") then
            for i = x1, x2 do if at(i, y - 1) == "c" then put(i, y - 1, "a") end end
            return
        end
        -- Without a wall it flows down.
        if isWet and not isDry then
            local isLeft, isRight = x1 > 0 and at(x1 - 1, y - 1) == "c", x2 < right and at(x2 + 1, y - 1) == "c"
            if isLeft then flow(x1, y - 1) end
            if isRight then flow(x2, y - 1) end
            if isLeft or isRight then return end
        end
        if (x1 == 0 or at(x1 - 1, y - 1) == "r") and (x2 == right or at(x2 + 1, y - 1) == "r") then
            -- The bottom of a cave or of a pit.
            if isDry and (isWet or isNew and not isStuck and not isOld) then
                for i = x1, x2 do
                    if isStuck and at(i, y - 2) == "r" then
                        put(i, y - 1, "r")
                    elseif isLow and not isStuck then
                        put(i, y, "a")
                    elseif at(i, y - 1) == "c" then
                        put(i, y - 1, "a")
                    end
                end
            elseif isWet then
                -- What kills is the row of rock below its lowest one. When there's no room for it, the water gets less deep.
                local isFirm = true
                for i = max(0, x1 - 1), min(right, x2 + 1) do
                    isFirm = isFirm and (y == bottom or at(i, y + 1) == "r" or shape.can(i, y + 1, "r"))
                end
                for i = x1 - 1, x2 + 1 do
                    if isFirm then
                        put(i, y + 1, "r")
                    elseif i >= x1 and i <= x2 and put(i, y - 1, "r") then
                        notes[key(i, y - 2)] = true
                    end
                end
            end
            return
        end
        for _, open in ipairs({ x1 - 1, x2 + 1 }) do
            if open >= 0 and open <= right and at(open, y) == "a" then
                if isWet and shape.material and shape.material ~= "r" and not isStuck then
                    -- Water or a cave was painted over it.
                    for i = x1, x2 do
                        local row = y
                        while row <= bottom and at(i, row) == "r" and at(open, row) == "a" do
                            put(i, row, "a")
                            row = row + 1
                        end
                    end
                elseif isWet or at(open, y - 1) == "c" then
                    if lower(open, x1, x2, y) then return end
                    -- It grows to stick out of the water.
                    for i = x1, x2 do
                        local row = y - 1
                        while row >= 0 and at(i, row) == "a" do
                            put(i, row, "r")
                            row = row - 1
                        end
                        if at(i, row) == "c" then put(i, row, "r") end
                    end
                end
                return
            end
        end
    end

    if shape.round == 1 and shape.material == "c" then
        for _, k in ipairs(list) do
            local x, y = split(k)
            if wanted(x, y) == "c" then
                drain(x - 1, y)
                drain(x + 1, y)
                drain(x, y - 1)
            end
        end
    end
    for _, k in ipairs(list) do
        local cornerX, cornerY = split(k)
        for y = max(1, cornerY - 1), min(bottom, cornerY + 1) do
            for x = max(0, cornerX - 1), min(right, cornerX + 1) do
                if not seen[key(x, y)] then
                    if isSurface(x, y) then
                        finishSurface(x, y)
                    elseif isFloor(x, y) then
                        finishFloor(x, y)
                    end
                    if at(x, y) == "r" and (shape.material == "c" or shape.material == "a") then cutRest(x, y) end
                    if at(x, y) == "a" and not isSea(x, y) then
                        finishWidth(x, y)
                        if at(x, y + 1) == "c" then flow(x, y) end
                    elseif at(x, y) == "c" then
                        closeGap(x, y)
                    end
                end
            end
        end
    end
end

-- Without water there's what is above it.
local function findTop(at, x, y)
    while y > 0 and at(x, y) == "a" do y = y - 1 end
    local above = at(x, y)
    return (above == "." or above == "w") and above or "c"
end

-- Caves and water have a background of their own, so the wall ends before the rock around them.
local function isOutside(at, x, y)
    for row = max(0, y - 2), y + 2 do
        for column = max(0, x - 2), x + 2 do
            local letter = at(column, row)
            if letter == "c" or letter == "a" then return false end
        end
    end
    return true
end

return include("brushes") {
    terrain = {
        open = "wca", inside = "c", whole = "a", flatBottom = "a",
        costs = { ["+.c"] = 50, ["+.a"] = 50, ["-a."] = 50, ["-c."] = 50, ["-ar"] = 1, ["-cr"] = 1 },
        tiles = tiles,
        like = like,
        also = { ["..aa"] = { 35 }, cccc = { 86 } },
        complete = complete,
    },
    things = own.things,
    objects = {
        { logic = "GooCoverup", x = 33, y = 96, z = 8000,
            imageSets = { [109] = "LEVEL_WATERCOVERLEFT", [110] = "LEVEL_WATERCOVERMIDDLE", [114] = "LEVEL_WATERCOVERRIGHT" } },
        { logic = "DoNothingNormal", x = -80, y = 50, z = 990, near = 60, imageSets = own.crown("LEVEL_PALMLEFT") },
        { logic = "DoNothingNormal", x = 142, y = 50, z = 990, near = 60, imageSets = own.crown("LEVEL_PALMRIGHT") },
    },
    brushes = {
        { name = "Rock with grass", name_PL = "Skała z trawą", icon = 32, fill = "r",
            decorations = { "LEVEL_FIRESTONE", "LEVEL_SMALLBUSH", "LEVEL_TUBE" } },
        { name = "Wall in the background", name_PL = "Ściana w tle", icon = 125, fill = "w", limit = isOutside },
        { name = "Cave", name_PL = "Jaskinia", icon = 87, fill = "c", leaves = "r" },
        { name = "Water", name_PL = "Woda", icon = 66, drag = "area", fill = "a", digs = ".w", leaves = findTop },
        { name = "Bushes", name_PL = "Krzaki", icon = 20, drag = "row", place = own.bushes, letters = "B" },
        { name = "Palm", name_PL = "Palma", icon = 3, drag = "move", place = own.palm, letters = "P" },
        { name = "Logs", name_PL = "Kłody", icon = 231, line = { 229, 231, 234, across = true } },
        { name = "Sand", name_PL = "Piasek", icon = 241, drag = "row", place = own.sand, letters = "I" },
        { name = "Sea", name_PL = "Morze", icon = 254, place = own.sea, letters = "O" },
    },
}
