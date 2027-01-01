-- Brushes of level 5. brush/README.md describes the fields.

local min, max = math.min, math.max

-- R is the upper row of a roof and U the lower one, one tile to the right.
local draw = {}
local function has(list, letter) return list:find(letter, 1, true) ~= nil end
function draw.R(near)
    local left, right = 0, 0
    while left < 3 and near(-left - 1, 0) == "R" do left = left + 1 end
    while right < 3 and near(right + 1, 0) == "R" do right = right + 1 end
    if left + right < 3 then return end
    if left == 0 then return 201 end
    if left == 1 then return 202 end
    if right == 0 then return 206 end
    if right == 1 then return 205 end
    return near(0, 1) == "U" and near(0, 2) == "|" and 204 or 203
end
function draw.U(near)
    if near(0, -1) ~= "R" or near(-1, -1) ~= "R" then return end
    if near(-2, -1) ~= "R" then return 207 end
    if near(1, -1) ~= "R" then return 222 end
    return near(0, 1) == "|" and near(2, -1) == "R" and 221 or 219
end

local function roof(tools, map, x1, y1, x2, y2, removing)
    if removing then return tools.remove(map, x1, y1, x2, y2, "RU") end
    local function letter(x, y) return tools.letter(map, x, y) end
    local y = letter(map.press and map.press[1] or x1, y1) == "U" and y1 - 1 or y1
    local function fits(x)
        return (letter(x, y) == "." or letter(x, y) == "R") and (letter(x, y + 1) == "." or letter(x, y + 1) == "U")
            and tools.isAllowed(map.plane, x, y)
    end
    for _, part in ipairs(tools.rows(map, x1, x2, y, "R", 4, fits)) do
        local painted = {}
        for x = part[1], part[2] do
            for j = y, y + 1 do if letter(x, j) == "." then painted[tools.key(x, j)] = true end end
        end
        tools.clear(map, {}, painted)
        for x = part[1], part[2] do tools.put(map, x, y, "R") end
        local x = part[1]
        while letter(x - 1, y) == "R" do x = x - 1 end
        while letter(x + 1, y) == "R" do
            x = x + 1
            if letter(x, y + 1) == "." then tools.put(map, x, y + 1, "U") end
        end
    end
    tools.finishLines(map)
end

-- A clay bridge from bank to bank: D are its arches, K the tops of posts between them and P the rest of the posts. Its ends are
-- the same as those of a clay fence.
local FIRST, MIDDLE, LAST = 233, 234, 244
local function isDeck(letter) return letter == "D" or letter == "K" or letter == "|" end
function draw.D(near)
    local left, right = near(-1, 0), near(1, 0)
    if not isDeck(left) then return isDeck(right) and FIRST or nil end
    if not isDeck(right) then return LAST end
    if left ~= "D" then return right == "D" and 526 or MIDDLE end
    return right == "D" and 527 or 524
end
function draw.K(near)
    if near(0, 1) == "P" and near(-1, 0) == "D" and near(1, 0) == "D" then return 525 end
    return draw.D(near)
end
function draw.P(near, tile, corner)
    local above, below = near(0, -1), near(0, 1)
    if above ~= "K" and above ~= "P" then return end
    if corner(0, 2) == "s" and corner(1, 2) == "s" then return 529 end -- between spikes
    return (below == "P" or corner(0, 2) ~= "." and corner(1, 2) ~= ".") and 528 or nil
end

local LONGEST, DEEPEST = 40, 14
-- Is there room for a tile of a bridge?
local function isRoom(tools, map, at, x, y)
    return tools.cornersOf(at, x, y) == "...." and has(".#DK", tools.letter(map, x, y))
end

-- Draws a bridge with its ends in two columns. Its posts go down to the bottom, if it isn't too far.
local function drawBridge(tools, map, left, right, row)
    local at = tools.reader(map)
    -- How many tiles there are down to the bottom.
    local function measure(x)
        for depth = 0, DEEPEST do
            local bottom = tools.cornersOf(at, x, row + 1 + depth)
            if bottom ~= "...." then return bottom:sub(3, 3) ~= "." and bottom:sub(4, 4) ~= "." and depth or 0 end
            if not has(".#P", tools.letter(map, x, row + 1 + depth)) then return 0 end
        end
        return 0
    end
    local inside = right - left - 1
    local arches = max(1, math.floor((inside + 1) / 4 + 0.5))
    local isPost, x = {}, left
    for i = 1, arches - 1 do
        x = x + math.floor((inside - (arches - 1)) * i / arches) - math.floor((inside - (arches - 1)) * (i - 1) / arches) + 1
        isPost[x] = measure(x)
    end
    -- Posts of a bridge that was there go away.
    for i = left, right do
        local j = row + 1
        while tools.letter(map, i, j) == "P" do
            map.set(i, j, wmEMPTY)
            j = j + 1
        end
    end
    map.set(left, row, FIRST)
    map.set(right, row, LAST)
    for i = left + 1, right - 1 do
        local depth = isPost[i] or 0
        tools.put(map, i, row, depth > 0 and "K" or "D")
        for j = 1, depth do tools.put(map, i, row + j, "P") end
    end
    tools.finishLines(map)
end

-- Columns of both ends of a bridge that is next to this place.
local function findBridge(tools, map, x, y)
    for _, i in ipairs({ x, x - 1, x + 1, x - 2, x + 2 }) do
        if has("DK", tools.letter(map, i, y)) then
            local left, right = i, i
            while map.get(left, y) ~= FIRST and isDeck(tools.letter(map, left, y)) do left = left - 1 end
            while map.get(right, y) ~= LAST and isDeck(tools.letter(map, right, y)) do right = right + 1 end
            return left, right
        end
    end
end

local function bridge(tools, map, x1, y1, x2, y2, removing)
    if removing then return tools.remove(map, x1, y1, x2, y2, "DKP") end
    -- It goes on with those that it touches.
    local isFound, columns = false, { x1, x2 }
    for x = x1 + 1, x2 - 1 do columns[#columns + 1] = x end
    for _, dy in ipairs({ 0, 1, -1 }) do
        for _, x in ipairs(columns) do
            local first, last = findBridge(tools, map, x, y1 + dy)
            if first then
                x1, x2, isFound = min(x1, first), max(x2, last), true
                map.set(first, y1 + dy, wmEMPTY)
                map.set(last, y1 + dy, wmEMPTY)
            end
        end
        if isFound then
            y1 = y1 + dy
            break
        end
    end
    local at = tools.reader(map)
    local function isFree(x, y) return isRoom(tools, map, at, x, y) end
    local function findBank(x, y, side)
        for i = x, x + side * LONGEST, side do
            if not isFree(i, y) then return end
            if tools.isGround(map, at, i, y + 1) then return i end
        end
    end
    local middle, left, right, row = math.floor((x1 + x2) / 2), nil, nil, nil
    for _, dy in ipairs({ 0, 1, -1, 2, -2, 3, 4, 5, 6 }) do
        if not tools.isGround(map, at, middle, y1 + dy + 1) then
            left, right = findBank(middle, y1 + dy, -1), findBank(middle, y1 + dy, 1)
            if left and right then
                row = y1 + dy
                break
            end
        end
    end
    if not row then
        if tools.isGround(map, at, middle, y1 + 1) then return false end
        left, right, row = x1, max(x2, x1 + 4), y1
        for x = left, right do if not isFree(x, row) then return false end end
    end
    if right - left < 3 or not tools.isAllowed(map.plane, middle, row) then return false end
    drawBridge(tools, map, left, right, row)
end

-- For selecting: a bridge with its ends and posts, and a roof with the ladder that hangs from it.
local function wholeBridge(parts, map, x, y)
    local function letter(i, j) return parts.tools.letter(map, i, j) end
    while letter(x, y) == "P" do y = y - 1 end
    if letter(x, y) == "|" then x = has("DK", letter(x + 1, y)) and x + 1 or x - 1 end
    if not has("DK", letter(x, y)) then return end
    local list, x1, x2 = {}, parts.row(map, x, y, "DK")
    for column = x1 - 1, x2 + 1 do
        if has("DK|", letter(column, y)) then list[#list + 1] = { column, y } end
        for row = y + 1, select(2, parts.column(map, column, y, "KP")) do list[#list + 1] = { column, row } end
    end
    return list
end
local function wholeRoof(parts, map, x, y)
    local function letter(i, j) return parts.tools.letter(map, i, j) end
    if letter(x, y) == "U" then y = y - 1 end
    local list, ladders, x1, x2 = {}, {}, parts.row(map, x, y, "R")
    for column = x1, x2 do
        list[#list + 1] = { column, y }
        if letter(column, y + 1) == "U" then
            list[#list + 1] = { column, y + 1 }
            for row = y + 2, select(2, parts.column(map, column, y + 2, "|")) do
                if letter(column, row) == "|" then ladders[#ladders + 1] = { column, row } end
            end
        end
    end
    return list, ladders
end
local structures = {
    { brush = "Clay bridge", letters = "DKP|", sides = "lr", cells = wholeBridge, always = true,
        build = function(parts, map, left, top, right)
            local tools, at = parts.tools, parts.tools.reader(map)
            for x = left, right do if not isRoom(tools, map, at, x, top) then return end end
            drawBridge(tools, map, left, right, top)
        end },
    { brush = "Roof to walk on", letters = "RU", sides = "lr", cells = wholeRoof,
        base = function(column, row) return row == 0 and "R" or column > 0 and "U" or nil end },
}

-- 500 are planks that don't break, 502 begins them on the right, 506 and 505 are their ends in the air.
local planks = include("planks") {
    icon = 500, gap = 509, plank = 500, edge = 502, from = { 506, 500 }, to = { 502, 505 }, x = 40, y = 88, z = 1010,
    holds = { [518] = true, [519] = true, [500] = true, [502] = true, [503] = true, [507] = true },
    left = { ["r.r."] = { { -1, 0, 518 } }, ["..r."] = { { -1, 0, 503 }, planks = true } },
    right = { [".r.r"] = { { 1, 0, 519 } }, ["...r"] = { { 1, 0, 507 }, { 2, 0, 508 }, planks = true } },
    examples = {
        { { 518, 509, 509, 519 } }, { { 503, 509, 507, 508 } }, { { 506, 500, 509, 502, 505 } }, { { 503, 500, 500, 509 } },
        { { 509, 502, 500, 500, 507, 508 } }, { { 502, 507 } },
    },
}

-- Houses have more or fewer floors, wider or narrower walls. Examples are a house that stands in spikes and one with a ladder in front
-- of it, then clay houses with a wide door, with many windows, without a ladder and the smallest one.
local varied = {
    { brushes = { "Wooden house", "Wooden house with a door" }, strict = true, alike = { [255] = 259, [261] = 266, [283] = 289, [296] = 295 }, examples = {
        { { 264, 265, 266, 266, 266, 281 }, { 264, 265, 266, 266, 266, 281 }, { 520, 521, 522, 522, 522, 523 } },
        { { 264, 265, 266, 266, 266, 281 } }, -- the same when the spikes are gone
        { { 284, 285, 517, 287, 277, 279, 291, 283, 282, 290 } },
    } },
    planks.varied,
    { brushes = { "Clay house", "Clay tower", "Clay tower with an arch" }, strict = true, alike = { [245] = 225, [252] = 237, [242] = 237 }, examples = {
        {
            { -9, 201, 202, 203, 203, 203, 203, 203, 203, 204, 205, 206, -9 },
            { -9, -9, 208, 209, 209, 210, 211, 212, 213, 215, 219, 222, -9 },
            { -9, 223, 224, 246, 245, 226, 227, 227, 228, 229, -9, -9, -9 },
            { 233, 234, 236, 253, 252, 238, 239, 239, 240, 241, 243, 244, -9 },
            { -9, -9, -9, -9, -9, 247, 248, 248, 249, 303, -9, -9, -9 },
        }, {
            { 201, 202, 203, 203, 203, 203, 203, 203, 203, 203, 204, 205, 206 },
            { -9, 208, 209, 209, 209, 209, 209, 210, 212, 213, 215, 219, 222 },
            { -9, 224, 245, 246, 245, 246, 245, 226, 227, 228, 229, -9, -9 },
            { 235, 236, 237, 253, 252, 253, 252, 238, 239, 240, 241, -9, -9 },
        }, {
            { -9, 201, 202, 203, 203, 203, 205, 206, -9 },
            { -9, -9, 208, 209, 210, 211, 538, 222, -9 },
            { -9, 223, 224, 246, 226, 227, 250, -9, -9 },
            { 233, 235, 236, 253, 238, 239, 254, 243, 244 },
            { -9, -9, -9, -9, 247, 248, 249, -9, -9 },
        }, {
            { -9, 201, 202, 203, 203, 203, 204, 205, 206 },
            { -9, -9, 208, 210, 212, 213, 215, 219, 222 },
            { -9, 223, 224, 226, 227, 228, 229, -9, -9 },
            { 233, 235, 236, 238, 239, 240, 241, 243, 244 },
            { -9, -9, -9, 247, 248, 249, 303, -9, -9 },
        }, {
            { -9, 224, 245, 245, 245, -9 },
            { 233, 236, 252, 252, 252, 244 },
        },
        { { 233, 234, 234, 235, 236 } }, { { 240, 241, 243, 234, 234, 244 } }, { { 237, 243, 234 } },
        { { 201, 202, 204, 203, 204, 205, 206 }, { -9, 207, 221, 219, 219, 219, 222 } }, { { 201, 202, 205, 206 }, { -9, 207, 219, 222 } },
        { { 203, 204, 203 }, { 219, 221, 219 } },
    } },
}

-- A wooden house in spikes has their tips in front of it. When the spikes are gone, there's its wall.
local IN_SPIKES = { [520] = 264, [521] = 265, [522] = 266, [523] = 281 }
local function leaveSpikes(tools, map, stamp, left, top)
    local at, row = tools.reader(map), top + stamp.height - 1
    for _, isDone in ipairs({ false, true }) do
        for x = left, left + stamp.width - 1 do
            local tile = IN_SPIKES[map.get(x, row)]
            if tile and at(x, row + 2) == "s" then return end
            if tile and isDone then map.set(x, row, tile) end
        end
    end
end

-- What hangs or stands on houses and goes with them.
local ON_HOUSES = { "LEVEL_MOSS", "LEVEL_POSTBOTTOM", "LEVEL_SIGN", "LEVEL_VINE", "LEVEL_WANTED" }

return include("brushes") {
    terrain = {
        floors = { s = { walls = true } }, -- spikes
        tiles = {
            ["...."] = { { "_ss", 402 }, -2 },
            ["...r"] = { { "_s*", 403 }, 299 },
            ["..rr"] = { { "<..", 300 }, 309, 310, 301 },
            ["..r."] = { 311, 302 },
            [".r.r"] = { { "_s*", 497 }, 312 },
            ["r.r."] = { 314 },
            [".r.."] = { 315 },
            ["rr.."] = { { "<..", 316 }, 535 },
            ["r..."] = { 322 },
            [".rrr"] = { 305 },
            ["r.rr"] = { 308 },
            ["rrrr"] = { { "<.s", 407 }, { "<.r", 306 }, { "<..", 313 }, 307 },
            ["r.rs"] = { 404 }, ["..ss"] = { 405 }, [".rsr"] = { 406 },
        },
        like = { ["rrr."] = "rrrr", ["rr.r"] = "rrrr" },
        also = {
            ["..rr"] = { 247, 248, 249, 293, 294, 295, 296, 297, 298, 508 }, ["..r."] = { 503 }, ["...r"] = { 507 },
            ["r.r."] = { 518 }, [".r.r"] = { 519 },
        },
    },
    things = {
        letters = {
            R = { 203, 201, 202, 204, 205, 206 }, U = { 219, 207, 221, 222 },
            D = { 527, 526, 524 }, K = { 525 }, P = { 528, 529 },
        },
        draw = draw, structures = structures,
    },
    varied = varied,
    objects = { planks.objects },
    brushes = {
        { name = "Stones", name_PL = "Kamienie", icon = 307, fill = "r", decorations = { "LEVEL_BUSH", "LEVEL_SIGNPOST" } },
        { name = "Spikes in the ground", name_PL = "Kolce w ziemi", icon = 405, pit = "s" },
        { name = "Roof to walk on", name_PL = "Dach do chodzenia", icon = 203, drag = "row", place = roof, letters = "R" },
        { name = "Ladder", name_PL = "Drabina", icon = 231,
            line = { 516, 231, 498, from = "U", foot = { [300] = 303, [301] = 303, [309] = 303, [310] = 303 } } },
        planks.brush,
        { name = "Clay fence", name_PL = "Gliniany mur", icon = 234, line = { FIRST, MIDDLE, LAST, across = true, joins = "DK" } },
        { name = "Clay bridge", name_PL = "Gliniany most", icon = 526, drag = "row", place = bridge, letters = "D" },
        { name = "Clay house", name_PL = "Gliniany dom", icon = 246,
            ground = "r", sink = 1, decorations = ON_HOUSES, stamp = {
            { -9, -9, -9, 201, 202, 203, 203, 203, 203, 203, 204, 205, 206 },
            { -9, -9, -9, -9, 208, 209, 209, 210, 212, 213, 215, 219, 222 },
            { -9, -9, -9, 223, 224, 246, 225, 226, 227, 228, 229, -9, -9 },
            { 233, 234, 234, 235, 236, 253, 237, 238, 239, 240, 241, 243, 244 },
            { -9, -9, -9, -9, -9, -9, -9, 247, 248, 249, 303, -9, -9 },
        } },
        { name = "Clay tower", name_PL = "Gliniana wieża", icon = 511,
            ground = "r", decorations = ON_HOUSES, stamp = {
            { -9, 201, 202, 203, 203, 205, 206, -9 },
            { -9, -9, 208, 209, 209, 209, 222, -9 },
            { -9, -9, 224, 225, 225, 225, -9, -9 },
            { -9, -9, 224, 225, 225, 225, -9, -9 },
            { -9, -9, 224, 510, 511, 225, -9, -9 },
            { -9, -9, 224, 512, 513, 225, -9, -9 },
            { -9, -9, 224, 514, 515, 225, -9, -9 },
            { -9, -9, 224, 225, 225, 225, -9, -9 },
            { -9, 223, 224, 246, 246, 225, -9, -9 },
            { 233, 235, 236, 253, 253, 237, 243, 244 },
        } },
        { name = "Clay tower with an arch", name_PL = "Gliniana wieża z łukiem", icon = 532,
            ground = "r", decorations = ON_HOUSES, stamp = {
            { -9, -9, 217, 218, 218, 220, -9, -9 },
            { -9, -9, 224, 532, 533, 245, -9, -9 },
            { -9, -9, 224, 537, 534, 245, -9, -9 },
            { -9, -9, 224, 245, 245, 245, -9, -9 },
            { -9, -9, 224, 245, 245, 245, -9, -9 },
            { -9, -9, 224, 510, 511, 245, -9, -9 },
            { -9, -9, 224, 512, 513, 245, -9, -9 },
            { -9, -9, 224, 514, 515, 245, -9, -9 },
            { -9, -9, 224, 245, 245, 245, -9, -9 },
            { -9, 223, 224, 246, 246, 245, -9, -9 },
            { 233, 235, 236, 253, 253, 252, 243, 244 },
        } },
        { name = "Wooden house", name_PL = "Drewniany dom", icon = 261,
            ground = "r", sink = 1, settle = leaveSpikes, decorations = ON_HOUSES, stamp = {
            { -9, -9, -9, -9, 259, 256, 257, -9, -9, -9 },
            { -9, -9, -9, 259, 401, 266, 258, 257, -9, -9 },
            { -9, -9, 259, 260, 266, 261, 266, 262, 263, -9 },
            { -9, -9, 264, 265, 266, 266, 266, 281, -9, -9 },
            { -9, -9, 264, 267, 268, 268, 268, 269, 270, -9 },
            { -9, -9, 264, 400, 275, 275, 275, 276, -9, -9 },
            { -9, -9, 264, 265, 266, 261, 266, 281, -9, -9 },
            { -9, -9, 264, 265, 266, 266, 266, 281, -9, -9 },
            { -9, -9, 264, 265, 266, 261, 266, 281, -9, -9 },
            { -9, -9, 264, 265, 266, 266, 266, 281, -9, -9 },
            { 284, 285, 287, 288, 289, 289, 289, 282, 290, -9 },
            { 293, 294, 295, 296, 295, 296, 295, 296, 297, 298 },
        } },
        { name = "Wooden house with a door", name_PL = "Drewniany dom z drzwiami", icon = 279,
            ground = "r", sink = 1, settle = leaveSpikes, decorations = ON_HOUSES, stamp = {
            { -9, -9, -9, -9, 259, 256, 257, -9, -9, -9 },
            { -9, -9, -9, 259, 401, 266, 258, 257, -9, -9 },
            { -9, -9, 259, 260, 266, 261, 266, 262, 263, -9 },
            { -9, -9, 264, 265, 266, 266, 266, 281, -9, -9 },
            { -9, -9, 264, 267, 268, 268, 268, 269, 270, -9 },
            { -9, -9, 264, 400, 275, 275, 275, 276, -9, -9 },
            { -9, -9, 264, 265, 266, 261, 266, 281, -9, -9 },
            { -9, -9, 264, 265, 266, 266, 266, 281, -9, -9 },
            { -9, -9, 264, 267, 268, 268, 268, 269, 270, -9 },
            { -9, -9, 264, 271, 273, 274, 275, 276, -9, -9 },
            { 284, 285, 287, 277, 279, 291, 289, 282, 290, -9 },
            { 293, 294, 295, 296, 295, 296, 295, 296, 297, 298 },
        } },
        { name = "Invisible ground", name_PL = "Niewidzialne podłoże", icon = 509, drag = "paint", stamp = { { 509 } },
            decorations = { "LEVEL_WALKENDCAP" } },
    },
}
