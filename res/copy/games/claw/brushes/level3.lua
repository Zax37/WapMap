-- Brushes of level 3. brush/README.md describes the fields.

-- Trees: T is a trunk, F the upper row of leaves, B the lower one, K the lower one with a trunk below, G with a ladder below,
-- H a ladder.
local LEAVES = "BKG"
local function has(letters, letter) return letters:find(letter, 1, true) ~= nil end

local draw = {}
-- When leaves on one side of a trunk that goes through them are gone, the others are a branch of it.
function draw.F(near)
    local below, left, right = near(0, 1), near(-1, 0), near(1, 0)
    if near(0, -1) == "T" and has("TK", below) and (left == "F") ~= (right == "F") then return right == "F" and 659 or 663 end
    if not has(LEAVES, below) then return end
    if left ~= "F" and right ~= "F" then return end
    if below == "G" then return 660 end
    if below == "K" then return near(0, -1) == "T" and 647 or 644 end
    if left == "T" then return 648 end
    if left ~= "F" then return 645 end
    if right == "T" and near(2, 0) ~= "F" then return 646 end
    if right ~= "F" then return 649 end
    return { 646, 648 }
end
function draw.B(near)
    local left, right = near(-1, 0), near(1, 0)
    if near(0, -1) ~= "F" then return end
    if near(0, 1) == "H" and has(LEAVES, left) and has(LEAVES, right) then return 667 end
    if near(0, 1) == "T" and has(LEAVES, left) and has(LEAVES, right) then return 653 end
    if left == "T" then return 662 end
    if not has(LEAVES, left) then return 650 end
    if right == "T" and near(2, 0) ~= "B" then return 664 end
    if not has(LEAVES, right) then return 656 end
    if left == "K" then return right == "K" and 662 or 654 end
    if right == "K" then return 652 end
    return { 651, 655 }
end
function draw.K(near)
    local above, left, right = near(0, -1), has(LEAVES, near(-1, 0)), has(LEAVES, near(1, 0))
    if near(0, 1) == "T" and above == "F" and left and right then return 653 end
    if near(0, 1) == "T" and (above == "T" or above == "F" and near(0, -2) == "T") and left ~= right then return right and 661 or 665 end
    return draw.B(near)
end
function draw.G(near)
    if near(0, -1) == "F" and near(0, 1) == "H" and has(LEAVES, near(-1, 0)) and has(LEAVES, near(1, 0)) then return 667 end
    return draw.B(near)
end
-- A trunk hangs on leaves and stands on the ground or on other leaves.
function draw.T(near)
    local above, below = near(0, -1), near(0, 1)
    if not has("TK?", above) or not has("TF#g?", below) then return end
    if near(1, 0) == "F" then return 659 end
    if near(1, 0) == "B" then return 661 end
    if near(-1, 0) == "F" then return 663 end
    if near(-1, 0) == "B" then return 665 end
    return 657
end
function draw.g(near) return near(0, -1) == "T" and 666 or 606 end
function draw.H(near)
    local above, below = near(0, -1), near(0, 1)
    if above ~= "H" and above ~= "G" then return below == "H" and 668 or nil end
    return below == "H" and 669 or 670
end

-- Is there room for leaves? They can take the place of other leaves.
local function isFree(tools, map, x1, y1, x2, y2)
    for y = y1, y2 do
        for x = x1, x2 do
            if not has(".FBKG?", tools.letter(map, x, y)) then return false end
        end
    end
    return true
end

-- Leaves from x1 to x2, in rows y and y + 1. Next to a trunk they grow out of it.
local function putLeaves(tools, map, x1, x2, y)
    local wanted, painted = {}, {}
    for j = y, y + 1 do
        for x = x1, x2 do
            if not has("TFBKG", tools.letter(map, x, j)) then painted[tools.key(x, j)] = true end
        end
    end
    tools.clear(map, wanted, painted)
    for x = x1, x2 do
        if tools.letter(map, x, y + 1) == "T" or tools.letter(map, x, y + 1) == "K" then
            tools.put(map, x, y + 1, "K")
        elseif tools.letter(map, x, y + 1) ~= "G" then
            tools.put(map, x, y + 1, "B")
        end
        tools.put(map, x, y, "F")
    end
end

local function leaves(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then return tools.remove(map, x1, y1, x2, y2, "FBKG") end
    local letter = function(x, y) return tools.letter(map, x, y) end
    local y = y1
    if has("BKG", letter(map.press and map.press[1] or x1, y)) then y = y - 1 end
    -- One tile of leaves is too little.
    if x1 == x2 and letter(x1 - 1, y) ~= "F" and letter(x1 + 1, y) ~= "F" then
        if letter(x1 + 1, y) == "T" then x1 = x1 - 1 else x2 = x2 + 1 end
    end
    -- Leaves that a trunk goes through reach two tiles to both sides of it.
    for x = x1 - 1, x2 + 1 do
        if letter(x, y) == "T" and (x > x1 or x < x2) then
            local left, right = x > x1 or letter(x - 1, y) == "F", x < x2 or letter(x + 1, y) == "F"
            if left and right then x1, x2 = math.min(x1, x - 2), math.max(x2, x + 2) end
        end
    end
    local function fits(x)
        return has(".FBKGT", letter(x, y)) and has(".FBKGT", letter(x, y + 1)) and letter(x, y) ~= "B" and letter(x, y + 1) ~= "F"
            and tools.isAllowed(map.plane, x, y)
    end
    local from
    for x = x1, x2 + 1 do
        local isFree, last = x <= x2 and fits(x), x - 1
        if isFree and not from then from = x end
        if not isFree and from then
            local isNext = letter(from - 1, y) == "F" or letter(x, y) == "F"
            -- Where the button went down there are some, too, when there's only room on the other side.
            if last == from and not isNext and map.press and map.press[1] == from then
                if fits(from - 1) then from = from - 1 elseif fits(x) then last = x end
            end
            if last > from or isNext then putLeaves(tools, map, from, last, y) end
            from = nil
        end
    end
    tools.finishLines(map)
end

-- A trunk always stands on grass. Where there's bare rock, grass grows on it, as far as there's room for it.
local function isSoil(tools, map, x, y)
    return tools.isGround(map, tools.reader(map), x, y) and tools.canCover(map, x, y)
end
local function putFoot(tools, map, x, y)
    if tools.cornersOf(tools.reader(map), x, y) ~= "..gg" then
        tools.change(map, { [tools.key(x, y + 1)] = "g", [tools.key(x + 1, y + 1)] = "g" }, {})
    end
    if tools.cornersOf(tools.reader(map), x, y) == "..gg" then tools.put(map, x, y, "g") end
end
-- What is under a trunk has changed: grass gets its foot, and without grass it goes away.
local function finish(tools, map, x, y)
    if tools.letter(map, x, y) ~= "T" then y = y - 1 end
    if tools.letter(map, x, y) ~= "T" or tools.letter(map, x, y + 1) ~= "#" then return end
    if tools.cornersOf(tools.reader(map), x, y + 1) == "..gg" then
        tools.put(map, x, y + 1, "g")
    elseif map.get(x, y) ~= map.original(x, y) or map.get(x, y + 1) ~= map.original(x, y + 1) then
        tools.plain(map, x, y)
    end
end

-- A trunk always has leaves at the top. It stands on the ground; when there's none nearby, it gets a small piece of it, and in spikes
-- a small island. Between two trunks there's some room.
local REACH, ROOM = 12, 3 -- how far down it looks for the ground, how much room there is
local function tree(tools, map, x1, y1, x2, y2, removing, isArea)
    if removing then return tools.remove(map, x1, y1, x2, y2, "T") end
    local letter = function(x, y) return tools.letter(map, x, y) end
    -- The first and last row of a trunk that begins in this place, and what it stands on: "ground", "island" or "air".
    local function findFoot(x, top)
        local bottom, ground = top, false
        while bottom - y2 < REACH do
            local below = letter(x, bottom + 1)
            ground = has("Tg", below) or isSoil(tools, map, x, bottom + 1)
            if ground or not has(".FBKG", below) then break end
            bottom = bottom + 1
        end
        if ground then return top, bottom, "ground" end
        local corners = tools.cornersOf(tools.reader(map), x, bottom + 1)
        if corners == "..ss" or corners == "..dd" then
            bottom = bottom - 2
            for y = bottom, top - 1 do if letter(x, y) ~= "." then return end end
            return math.min(top, bottom), bottom, "island"
        end
        if has("#g|x", letter(x, bottom + 1)) and bottom - y2 < REACH then return end
        return top, y2, "air"
    end
    local function isRoom(x, top, bottom)
        if letter(x, top - 1) ~= "T" and not isFree(tools, map, x - 2, top - 2, x + 2, top - 1) then return false end
        for y = top, letter(x, top - 1) ~= "T" and letter(x, bottom + 1) ~= "T" and bottom or top - 1 do
            for column = x - ROOM, x + ROOM do if has("TK", letter(column, y)) then return false end end
        end
        return true
    end

    local x, isClick = math.floor((x1 + x2) / 2), not isArea
    if isArea and y2 - y1 >= 2 then y1 = y1 + 2 end
    if not tools.isAllowed(map.plane, x, y1) then return end
    local top, bottom, stands
    if letter(x, y1) == "K" and letter(x, y1 + 1) == "T" then
        -- The top moves up together with the trunk.
        local crown = letter(x - 3, y1) ~= "B" and letter(x + 3, y1) ~= "B" and letter(x - 2, y1) == "B" and letter(x + 2, y1) == "B"
            and letter(x, y1 - 2) ~= "T"
        if not crown or not isFree(tools, map, x - 2, y1 - 2, x + 2, y1 - 1) then return end
        for i = x - 2, x + 2 do
            for j = y1 - 1, y1 do map.set(i, j, wmEMPTY) end
        end
        top, bottom, stands = y1, y1, "ground"
    elseif letter(x, y1) == "." then
        for _, step in ipairs(isClick and { 0, 1, -1, 2, -2 } or { 0 }) do
            if letter(x + step, y1) == "." then
                top, bottom, stands = findFoot(x + step, y1)
                if top and isRoom(x + step, top, bottom) then
                    x = x + step
                    break
                end
                top = nil
            elseif has("TK", letter(x + step, y1)) then
                return true -- the one beside is already here
            end
        end
    end
    if not top then return end
    while has("FBKG", letter(x, bottom)) do bottom = bottom + 1 end
    local up = letter(x, top - 1)
    -- Where the trunk goes through leaves, they have to be wide enough.
    for y = top, bottom do
        if letter(x, y) == "F" then putLeaves(tools, map, x - 2, x + 2, y) end
    end
    local painted = {}
    for y = top, bottom do if letter(x, y) == "." then painted[tools.key(x, y)] = true end end
    tools.clear(map, {}, painted)
    for y = top, bottom do
        if letter(x, y) == "." then tools.put(map, x, y, "T") end
        if has("BG", letter(x, y)) then tools.put(map, x, y, "K") end
    end
    if up ~= "T" and up ~= "K" then
        if up == "F" then return end
        putLeaves(tools, map, x - 2, x + 2, top - 2)
    end
    if stands ~= "ground" and letter(x, bottom + 1) ~= "?" then
        local wanted, soil = {}, {}
        for i = x, x + 1 do
            wanted[tools.key(i, bottom + 2)] = "g"
            for j = bottom + 3, stands == "island" and bottom + 4 or 0 do wanted[tools.key(i, j)] = "r" end
        end
        for i = x - 1, x + 1 do
            for j = bottom + 1, bottom + 2 do soil[tools.key(i, j)] = true end
        end
        tools.change(map, wanted, soil)
    end
    if has("#x", letter(x, bottom + 1)) and isSoil(tools, map, x, bottom + 1) then putFoot(tools, map, x, bottom + 1) end
    tools.finishLines(map)
    if not has("TK", letter(x, bottom)) then return false end
end

-- A ladder begins at leaves or in the air.
local function ladder(tools, map, x1, y1, x2, y2, removing)
    if removing then return tools.remove(map, x1, y1, x2, y2, "HG") end
    local letter = function(x, y) return tools.letter(map, x, y) end
    for x = x1, x2 do
        local painted = {}
        for y = y1, y2 do
            if letter(x, y) == "." and tools.isAllowed(map.plane, x, y) then painted[tools.key(x, y)] = true end
        end
        tools.clear(map, {}, painted)
        for y = y1, y2 do
            if painted[tools.key(x, y)] then
                tools.put(map, x, y, "H")
                if not has("HB", letter(x, y - 1)) and letter(x, y + 1) ~= "H" then
                    -- A ladder has at least two rungs.
                    if letter(x, y + 1) == "." then
                        tools.put(map, x, y + 1, "H")
                    elseif letter(x, y - 1) == "." then
                        tools.put(map, x, y - 1, "H")
                    end
                end
            end
        end
    end
    tools.finishLines(map)
end

-- What can be selected: leaves with their ladders, and a trunk with everything on it.
local function addLeaves(parts, map, x, y, list, others)
    local letter = parts.tools.letter
    local x1, x2 = parts.row(map, x, y, LEAVES)
    for column = x1, x2 do
        list[#list + 1] = { column, y }
        if letter(map, column, y - 1) == "F" then list[#list + 1] = { column, y - 1 } end
        if letter(map, column, y) == "G" then
            for row = y + 1, select(2, parts.column(map, column, y + 1, "H")) do others[#others + 1] = { column, row } end
        end
    end
    return x1, x2
end
local function wholeLeaves(parts, map, x, y)
    local letter, list, others = parts.tools.letter, {}, {}
    if letter(map, x, y) == "F" then y = y + 1 end
    if not has(LEAVES, letter(map, x, y)) then return end
    local x1, x2 = addLeaves(parts, map, x, y, list, others)
    local isOnTrunk = false
    for column = x1, x2 do isOnTrunk = isOnTrunk or letter(map, column, y) == "K" end
    return list, others, isOnTrunk and { moves = "y" } or nil
end
-- Leaves on its sides belong to it too, and trees that share leaves go together.
local function wholeTree(parts, map, x, y)
    local letter, list, others, trunks, seen = parts.tools.letter, {}, {}, { { x, y } }, { [x] = true }
    for i, one in ipairs(trunks) do -- it grows on the way
        local column = one[1]
        local function isTrunk(row)
            return has("TK", letter(map, column, row)) or letter(map, column, row) == "F" and letter(map, column, row + 1) == "K"
        end
        local y1, y2 = one[2], one[2]
        while isTrunk(y1 - 1) do y1 = y1 - 1 end
        while isTrunk(y2 + 1) do y2 = y2 + 1 end
        for row = y1, y2 do
            local own = i == 1 and list or others
            own[#own + 1] = { column, row }
            local isCrown = letter(map, column, row) == "K"
            for side = -1, 1, isCrown and 3 or 2 do
                local start = isCrown and column or column + side
                local x1, x2 = 1, 0
                if has(LEAVES, letter(map, start, row)) then x1, x2 = addLeaves(parts, map, start, row, others, others) end
                for other = x1, x2 do
                    if letter(map, other, row) == "K" and not seen[other] then
                        seen[other] = true
                        trunks[#trunks + 1] = { other, row }
                    end
                end
            end
        end
    end
    return list, others
end
-- The first row of the ground for a trunk that stands in these rows. It gets longer or shorter to reach it.
local function findGround(parts, map, x, first, last)
    local tools = parts.tools
    for row = first, last + REACH do
        if has("Tg", tools.letter(map, x, row)) or isSoil(tools, map, x, row) then return row end
        if tools.letter(map, x, row) ~= "." then return end
    end
end
-- The trunks of a tree by columns: the first and the last row below the lowest leaves.
local function feet(found)
    local list = {}
    for _, cell in ipairs(found.all) do
        local x, y = cell[1], cell[2]
        if cell[4] == "T" then
            local rows = list[x]
            if not rows then list[x] = { y, y } else rows[1], rows[2] = math.min(rows[1], y), math.max(rows[2], y) end
        end
    end
    for _, cell in ipairs(found.all) do
        local rows = list[cell[1]]
        if rows and cell[4] == "K" and cell[2] < rows[2] then rows[1] = math.max(rows[1], cell[2] + 1) end
    end
    return list
end

local structures = {
    { brush = "Ladder", letters = "H", over = "", adapts = true, cells = function(parts, map, x, y)
        local y1, y2 = parts.column(map, x, y, "H")
        local list = {}
        for row = y1, y2 do list[#list + 1] = { x, row } end
        return list, nil, { sides = parts.tools.letter(map, x, y1 - 1) == "G" and "b" or "tb" }
    end },
    { brush = "Leaves", letters = "FBKG", sides = "lr", over = "T", loses = "g", cells = wholeLeaves, behind = { y = { T = "T", K = "T" } },
        base = function(_, row) return row == 0 and "F" or "B" end,
        leaves = function(map, x, y, letter)
            local isTrunk = letter == "K" or letter == "F" and map.get(x, y) == 647
            return isTrunk and "T" or nil
        end },
    { brush = "Tree trunk", letters = "T", sides = "", loses = "g", adapts = true, cells = wholeTree,
        shortens = "T",
        fits = function(parts, map, left, top, found)
            local dx, dy = left - found.x1, top - found.y1
            for x, rows in pairs(feet(found)) do
                local ground = findGround(parts, map, x + dx, rows[1] + dy, rows[2] + dy)
                if not ground or ground == rows[1] + dy then return false end
            end
            return true
        end,
        after = function(parts, map, found, dx, dy)
            local tools = parts.tools
            for column, rows in pairs(feet(found)) do
                local x, below = column + dx, rows[2] + dy + 1
                local ground = below
                while tools.letter(map, x, ground - 1) ~= "T" do ground = ground - 1 end
                if ground == below then ground = findGround(parts, map, x, below, below) end
                for row = below, ground - 1 do tools.put(map, x, row, "T") end
                if has("#x", tools.letter(map, x, ground)) then putFoot(tools, map, x, ground) end
            end
        end },
}

return include("brushes") {
    terrain = {
        -- g: grass, s: light spikes, d: dark ones
        floors = { g = {}, s = { walls = true, firm = 1, behind = true }, d = { walls = true, firm = 1, behind = true } },
        tiles = {
            ["...r"] = { 620 },
            ["..rr"] = { { "<..", 621 }, 622 },
            ["..r."] = { 623 },
            [".r.r"] = { { "^.g", 612 }, 624, 628 },
            ["r.r."] = { { "^g.", 710 }, 631 },
            ["rrrr"] = {
                { "<.s", 690 }, { "<s*", 696 }, { "<.d", 702 }, { "<d*", 709 },
                { "<.r", 643 }, { "<r.", 619 }, { "=gg<..", 613 }, { "<..", 625, 629 }, 630,
            },
            [".rrr"] = { 642 },
            ["r.rr"] = { { "^g.", 626 }, 638 }, ["g.rr"] = { 626 },
            ["rrr."] = { 617 },
            ["rr.r"] = { 618 },
            [".r.."] = { 632 },
            ["rr.."] = { { "<..", 633 }, 634 },
            ["r..."] = { 635 },
            ["...g"] = { 603 },
            ["..gg"] = { { "<..", 604 }, { ">..", 605 }, 606 },
            ["..g."] = { 607 },
            [".g.r"] = { 608 },
            ["g.r."] = { { "_..", 710 }, 611 },
            ["r.rs"] = { 685 }, ["..ss"] = { 686 }, [".rsr"] = { 689 },
            ["rsrr"] = { 691 }, ["ssrr"] = { 692 }, ["srrr"] = { 692 },
            ["r.rd"] = { 712 }, ["..dd"] = { 698 }, [".rdr"] = { 701 },
            ["rdrr"] = { 713 }, ["ddrr"] = { 704 }, ["drrr"] = { 704 },
        },
        also = { ["..rr"] = { 639, 640, 641 }, ["r.r."] = { 615, 711 }, [".r.r"] = { 609 }, ["r.rr"] = { 626 }, ["..r."] = { 627 } },
    },
    things = {
        letters = {
            T = { 657, 659, 661, 663, 665 }, F = { 646, 644, 645, 647, 648, 649, 660 }, K = { 653 }, G = { 667 },
            B = { 651, 650, 652, 654, 655, 656, 662, 664 }, H = { 669, 668, 670 }, g = { 666 },
        },
        corners = { g = "..gg" },
        draw = draw, complete = finish, needs = { T = "g" }, lines = "HT",
        structures = structures,
    },
    brushes = {
        { name = "Rock", name_PL = "Skała", icon = 630, fill = "r",
            decorations = { "LEVEL_BUSH", "LEVEL_HAMMER", "LEVEL_ROPE", "LEVEL_SPIKE", "LEVEL_STARTSKULLPOST", "LEVEL_TORCH", "LEVEL_TREASUREMAP" } },
        { name = "Rock with grass", name_PL = "Skała z trawą", icon = 606, fill = "g" },
        { name = "Light spikes", name_PL = "Jasne kolce", icon = 686, pit = "s" },
        { name = "Dark spikes", name_PL = "Ciemne kolce", icon = 698, pit = "d" },
        { name = "Tree trunk", name_PL = "Pień drzewa", icon = 657, drag = "column", place = tree },
        { name = "Leaves", name_PL = "Liście", icon = 646, drag = "row", place = leaves },
        { name = "Ladder", name_PL = "Drabina", icon = 669, drag = "column", place = ladder, letters = "H" },
        { name = "Hill", ground = "g", name_PL = "Pagórek", icon = 9, stamp = { { 8, 9 } },
            decorations = { "LEVEL_SKULLSIGN", "LEVEL_STARTSKULLPOST" } },
        { name = "Hill with grass", ground = "g", name_PL = "Pagórek z trawą", icon = 601,
            decorations = { "LEVEL_SKULLSIGN", "LEVEL_STARTSKULLPOST" },
            stamp = { { { 8, 601, 9 } }, { { 8, 602, 9 } } } },
        { name = "Hill with tall grass", ground = "g", name_PL = "Pagórek z wysoką trawą", icon = 10, stamp = { { -9, 1, 2, -9 }, { 8, 10, 11, 9 } },
            decorations = { "LEVEL_SKULLSIGN", "LEVEL_STARTSKULLPOST" } },
        { name = "Hill with stones", ground = "g", name_PL = "Pagórek z kamieniami", icon = 14, stamp = { { -9, 5, 6, -9 }, { 8, 14, 15, 9 } },
            decorations = { "LEVEL_SKULLSIGN", "LEVEL_STARTSKULLPOST" } },
        { name = "Large tree", ground = "g", name_PL = "Duże drzewo", icon = 119, stamp = {
            { 102, 103, 104, 105, -9 },
            { 106, 107, 108, 109, 110 },
            { 112, 113, 114, 115, 116 },
            { 117, 118, 119, 120, 121 },
            { 8, 123, 124, 125, 9 },
        } },
    },
}
