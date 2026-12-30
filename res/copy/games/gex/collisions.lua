-- Kinds of blocks. Where the ground is has a place of its own in the map, which the editor keeps without showing it.
local solid, climbable, slope, belt, hurts, kills, tube, other =
    0xFF0000FF, 0xFFFFFF00, 0xFF00FF00, 0xFF60E0FF, 0xFFFF8000, 0xFFFF0000, 0xFFA060FF, 0xFFC0C0C0

local text = function(key) return "EditObj_Gex." .. key end

-- By number: name, color, height at the left and right edge. Others only have their number.
local known = {
    [3] = { "Hurts", hurts }, [16] = { "Hurts", hurts }, [83] = { "Hurts", hurts },
    [4] = { "Kills", kills }, [27] = { "Kills", kills }, [30] = { "Kills", kills }, [32] = { "Kills", kills },
    [59] = { "Kills", kills }, [115] = { "KillsBelow", kills, 50, 50 },
    [6] = { "SlidesLeft", slope }, [17] = { "SlidesLeft", slope }, [25] = { "SlidesLeft", slope },
    [33] = { "SlidesLeft", slope }, [49] = { "SlidesLeft", slope },
    [7] = { "SlidesRight", slope }, [18] = { "SlidesRight", slope }, [24] = { "SlidesRight", slope },
    [34] = { "SlidesRight", slope }, [50] = { "SlidesRight", slope },
    [22] = { "Ceiling", solid }, [23] = { "Ceiling", solid }, [124] = { "Solid", solid },
    [45] = { "BeltLeft", belt }, [78] = { "BeltLeft", belt }, [46] = { "BeltRight", belt }, [79] = { "BeltRight", belt },
    [82] = { "Dense", belt },
}
for _, number in ipairs({ 1, 8, 9, 21, 26, 28, 29, 31, 58, 60 }) do known[number] = { "Solid", solid } end
for _, number in ipairs({ 5, 12, 15, 19, 44, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 120, 121, 122 }) do
    known[number] = { "Climbable", climbable }
end
for _, number in ipairs({ 97, 98, 99, 100, 101, 105, 106, 109, 110 }) do known[number] = { "Bumper", solid } end
for _, number in ipairs({ 88, 89, 90, 91, 92, 93, 94, 95, 96, 116, 117, 118, 119 }) do known[number] = { "Tube", tube } end

local result = { { value = 0, label = text("Empty"), color = 0, left = 0, right = 0 } }
for number = 1, 124 do
    local kind = known[number] or { "OtherKind", other, 20, 20 }
    result[#result + 1] = {
        value = number, label = text(kind[1]), color = kind[2], left = kind[3] or 100, right = kind[4] or 100
    }
end
return result
