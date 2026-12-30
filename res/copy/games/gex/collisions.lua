-- Kinds of blocks, as the game's program treats them. Where the ground is has a place of its own in the map, which the editor
-- keeps without showing it: one stands on it whatever the kind is, so a kind only tells what else happens in the tile.
local text = function(key) return "EditObj_Gex." .. key end

-- In the order of the list. The legend has a line for each of them.
local groups = {
    solid = { "GroupSolid", 0xFF0000FF }, wall = { "GroupWall", 0xFFFFFF00 }, back = { "GroupBack", 0xFFFF9FD0 },
    slide = { "GroupSlide", 0xFF00FF00 }, belt = { "GroupBelt", 0xFF60E0FF }, water = { "GroupWater", 0xFF008080 },
    hurts = { "GroupHurts", 0xFFFF8000 }, kills = { "GroupKills", 0xFFFF0000 }, tube = { "GroupTube", 0xFFA060FF },
    bumper = { "GroupBumper", 0xFFFF40FF }, switch = { "GroupSwitch", 0xFFE8E8E8 }, other = { "GroupOther", 0xFF202020 },
}

local result = {}
-- "more" has: also (numbers that work the same, not offered), hint, and the shape.
local function add(group, value, label, more)
    more = more or {}
    local name, color = groups[group][1], groups[group][2]
    local function entry(number, offered)
        result[#result + 1] = {
            value = number, label = label, group = text(name), color = color, offered = offered, hint = more.hint and text(more.hint),
            left = more.left or 100, right = more.right or 100, hangs = more.hangs, parts = more.parts,
        }
    end
    entry(value, more.offered ~= false)
    for _, number in ipairs(more.also or {}) do entry(number, false) end
end
local function named(key) return "{EditObj_Gex." .. key .. "}" end
local function switched(key, color) return named(key) .. ", " .. named("Switched") .. " " .. color end

result[1] = { value = 0, label = text("Empty"), hint = text("EmptyHint"), color = 0, left = 0, right = 0 }

add("solid", 1, text("Solid"), { also = { 21, 99, 124 } })
add("solid", 26, switched("Solid", 1), { also = { 28 }, hint = "SwitchedHint" })
add("solid", 29, switched("Solid", 2), { also = { 31 }, hint = "SwitchedHint" })
add("solid", 58, switched("Solid", 3), { also = { 60 }, hint = "SwitchedHint" })
add("solid", 22, named("Ceiling") .. " \\", { left = 0, hangs = true })
add("solid", 23, named("Ceiling") .. " /", { right = 0, hangs = true })
add("solid", 9, named("BesideCeiling") .. " \\")
add("solid", 8, named("BesideCeiling") .. " /")

add("wall", 5, text("Climbable"), { also = { 19 }, hint = "ClimbableHint" })
add("wall", 12, switched("Climbable", 1), { hint = "SwitchedHint" })
add("wall", 15, switched("Climbable", 2), { hint = "SwitchedHint" })
add("wall", 44, switched("Climbable", 3), { hint = "SwitchedHint" })
add("wall", 113, text("ClimbableThin"), { also = { 114 }, offered = false })
-- A wall of 3 x 3 tiles that breaks when struck.
for i, piece in ipairs({ "UpperLeft", "Upper", "UpperRight", "MiddleLeft", "MiddleRight", "LowerLeft", "Lower", "LowerRight" }) do
    add("wall", 63 + i, named("Breakable") .. ": " .. named(piece), { hint = "BreakableHint" })
end
add("wall", 72, named("Breakable") .. ": " .. named("Middle"), { also = { 73, 74, 75, 120, 121, 122 }, hint = "BreakableHint" })

-- What one can climb in front of may take a part of the tile.
local function part(x1, y1, x2, y2) return { x1 = x1, y1 = y1, x2 = x2, y2 = y2 } end
local upperLeft, upperRight = part(0, 0, 50, 50), part(50, 0, 100, 50)
local lowerLeft, lowerRight = part(0, 50, 50, 100), part(50, 50, 100, 100)
add("back", 2, text("Background"), { also = { 86 }, hint = "BackgroundHint" })
add("back", 11, switched("Background", 1), { hint = "SwitchedHint" })
add("back", 14, switched("Background", 2), { hint = "SwitchedHint" })
add("back", 43, switched("Background", 3), { hint = "SwitchedHint" })
for _, piece in ipairs({
    { 35, "HalfLeft", part(0, 0, 50, 100) }, { 36, "HalfRight", part(50, 0, 100, 100) },
    { 52, "HalfUpper", part(0, 0, 100, 50) }, { 51, "HalfLower", part(0, 50, 100, 100) },
    { 54, "UpperLeft", upperLeft }, { 53, "UpperRight", upperRight }, { 38, "LowerLeft", lowerLeft }, { 37, "LowerRight", lowerRight },
    { 56, "NoUpperLeft", part(0, 50, 100, 100), upperRight }, { 55, "NoUpperRight", part(0, 50, 100, 100), upperLeft },
    { 40, "NoLowerLeft", part(0, 0, 100, 50), lowerRight }, { 39, "NoLowerRight", part(0, 0, 100, 50), lowerLeft },
    { 57, "TwoCorners", upperLeft, lowerRight }, { 41, "TwoCorners", upperRight, lowerLeft },
}) do
    add("back", piece[1], named("Background") .. ": " .. named(piece[2]), { parts = { piece[3], piece[4] }, hint = "BackgroundHint" })
end

add("slide", 6, text("SlidesLeft"), { also = { 17, 25, 33 }, hint = "SlidesHint" })
add("slide", 7, text("SlidesRight"), { also = { 18, 24, 34 }, hint = "SlidesHint" })
add("slide", 49, text("SlidesLeftOpen"), { hint = "SlidesOpenHint" })
add("slide", 50, text("SlidesRightOpen"), { hint = "SlidesOpenHint" })

add("belt", 45, text("BeltLeft"), { also = { 78 }, hint = "BeltHint" })
add("belt", 46, text("BeltRight"), { also = { 79 }, hint = "BeltHint" })
add("belt", 84, text("SlowBeltLeft"), { offered = false, hint = "SlowBeltHint" })
add("belt", 85, text("SlowBeltRight"), { offered = false, hint = "SlowBeltHint" })

add("water", 80, text("Water"), { hint = "WaterHint" })
add("water", 81, switched("Water", 1), { hint = "SwitchedHint" })
add("water", 82, text("Mud"), { hint = "MudHint" })

add("hurts", 16, text("Hurts"))
add("hurts", 3, text("HurtsSolid"))
add("hurts", 83, text("HurtsWater"))

add("kills", 32, text("Kills"))
add("kills", 4, text("KillsSolid"))
add("kills", 115, text("KillsBelow"), { left = 50, right = 50 })
add("kills", 27, switched("KillsSolid", 1), { hint = "SwitchedHint" })
add("kills", 30, switched("KillsSolid", 2), { hint = "SwitchedHint" })
add("kills", 59, switched("KillsSolid", 3), { hint = "SwitchedHint" })

for i, way in ipairs({ "ToLeft", "ToRight", "ToUp", "ToDown" }) do
    add("tube", 87 + i, named("Tube") .. " " .. named(way), { hint = "TubeHint" })
end
for i, way in ipairs({ "ToLeft", "ToRight", "ToUp", "ToDown" }) do
    add("tube", 91 + i, named("TubeFork") .. " " .. named(way), { hint = "TubeForkHint" })
end
add("tube", 96, text("TubeCrossing"), { hint = "TubeCrossingHint" })
for i, way in ipairs({ "ToLeft", "ToRight", "ToUp", "ToDown" }) do
    add("tube", 115 + i, named("TubeWall") .. " " .. named(way), { hint = "TubeWallHint" })
end

-- Two rows of tiles lie one behind the other; the picture of the second one also moves.
for _, bumper in ipairs({
    { 105, "ToLeft" }, { 109, "ToLeft", 2 }, { 106, "ToRight" }, { 110, "ToRight", 2 }, { 97, "ToUp" }, { 98, "ToUp", 2 },
    { 100, "ToDown" }, { 101, "ToDown", 2 },
}) do
    add("bumper", bumper[1], named("Bumper") .. " " .. named(bumper[2]) .. (bumper[3] and ", " .. named("SecondRow") or ""),
        { hint = "BumperHint" })
end

local low = 20
for color, number in ipairs({ 10, 13, 42 }) do
    add("switch", number, switched("Empty", color), { left = low, right = low, hint = "SwitchedHint" })
end
for color, number in ipairs({ 47, 61, 62 }) do
    add("switch", number, switched("EndsClimbing", color), { left = low, right = low, hint = "SwitchedHint" })
end

add("other", 20, text("EndsClimbing"), { left = low, right = low, hint = "EndsClimbingHint" })
add("other", 87, text("NoLeap"), { left = low, right = low, hint = "NoLeapHint" })
add("other", 123, text("NextLane"), { left = low, right = low, hint = "NextLaneHint" })
add("other", 48, text("NoEffect"), {
    also = { 63, 76, 77, 102, 103, 104, 107, 108, 111, 112 }, offered = false, left = low, right = low, hint = "NoEffectHint"
})

return result
