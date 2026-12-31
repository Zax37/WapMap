-- Brushes of level 12. brush/README.md describes the fields.

-- There are no tiles for a river one corner wide. A painted one gets wider, and what is left of another one gets filled.
local function complete(shape, list)
    for _, k in ipairs(list) do
        local x, y = shape.split(k)
        for i = x - 1, x + 1 do
            if shape.now(i, y) == "v" and (i == 0 or shape.at(i - 1, y) == "r") and (i == shape.right or shape.at(i + 1, y) == "r") then
                local isDone = false
                for side = 1, -1, -2 do
                    if not isDone and shape.wanted(i, y) == "v" and shape.put(i + side, y, "v") then
                        isDone = true
                        if shape.now(i + 2 * side, y) ~= "v" then shape.put(i + 2 * side, y, "r") end
                    end
                end
                if not isDone then shape.put(i, y, "r") end
            end
        end
    end
end

return include("brushes") {
    terrain = {
        open = "w", -- the wall in the background
        whole = "v", -- the river
        complete = complete,
        least = { thin = true, steps = true, narrow = true },
        tiles = {
            ["...."] = { -2 },
            ["rrrr"] = {
                { "<!!_!!", 21 }, { ">!!_!!", 22 }, { "<!!", 17 }, { ">!!", 19 },
                { "<r!", 28 }, { ">r!", 31 }, { "<!r", 60 }, { ">!r", 26 }, 18,
            },
            ["...r"] = { 1 }, [".w.r"] = { 1 }, ["..wr"] = { 37 }, ["*w*r"] = { 37 }, ["w**r"] = { 37 }, ["vvvr"] = { 37 },
            ["*.r."] = { 7 }, ["**r*"] = { 43 }, ["vvrv"] = { 43 },
            ["..rr"] = { { "<!!", 2 }, { ">!!", 6 }, 3 },
            ["**rr"] = { { "<!!", 38 }, { ">!!", 42 }, 39, 41 },
            [".r.r"] = { { "_!!", 27 }, { "_rr", 25 }, 16 },
            ["*r*r"] = { { "_!!", 64 }, { "_rr", 62 }, 52 }, ["vrvr"] = { { "_rr", 62 }, 52 }, ["wrvr"] = { 52 },
            ["r.r."] = { { "_!!", 32 }, { "_rr", 24 }, 20 },
            ["r*r*"] = { { "_!!", 69 }, { "_rr", 61 }, 51 }, ["rvrv"] = { { "_rr", 61 }, 51 }, ["rwrv"] = { 51 },
            [".r.."] = { 33 }, ["wrww"] = { 70 },
            ["rr.."] = { { "<..", 34 }, { ">..", 35 }, 12 },
            ["rrww"] = { { "<!!", 71 }, { ">!!", 72 }, 48 },
            ["r..."] = { 36 }, ["rwww"] = { 73 },
            [".rrr"] = { 30 }, ["wrrr"] = { 67 }, ["vrrr"] = { 67 },
            ["r.rr"] = { 29 }, ["rwrr"] = { 66 }, ["rvrr"] = { 66 },
            ["rrr."] = { 10 }, ["rrrw"] = { 46 }, ["rr.r"] = { 13 }, ["rrwr"] = { 49 },
            -- the wall against the air
            ["wwww"] = { 80 },
            ["...w"] = { 75 }, ["..ww"] = { { "<rr", 174 }, { ">rr", 173 }, 76 }, ["..w."] = { 78 },
            [".w.w"] = { { "_*r", 177 }, 79 }, ["w.w."] = { { "_r*", 178 }, 81 },
            [".w.."] = { 82 }, ["ww.."] = { { "<*r", 180 }, { ">*r", 179 }, 86 }, ["w..."] = { 85 },
            [".www"] = { 74 }, ["w.ww"] = { 77 }, ["ww.w"] = { { "<rr", 175 }, 83 }, ["www."] = { { ">rr", 176 }, 84 },
            -- the end of the wall under a rock
            ["rrw."] = { 81 }, ["rr.w"] = { 79 }, [".r.w"] = { 79 }, [".rww"] = { 74 }, ["wrw."] = { 81 }, ["wr.."] = { 85 },
            ["wr.w"] = { 83 }, ["r.w."] = { 81 }, ["r.ww"] = { 77 }, ["rw.w"] = { 79 }, ["rw.."] = { 82 }, ["rww."] = { 84 },
            -- the river: always with the wall above, in a trough of rock
            ["vvvv"] = { 152 }, ["wwvv"] = { 151 }, ["vvrr"] = { 68 },
        },
        also = {
            rrrr = { { "<!!", 9, 45 }, { ">!!", 14, 56 }, { "<!!_!!", 58 }, { ">!!_!!", 59 }, { ">!r", 63 }, { "<r!", 65 } }, [".r.r"] = { 8 }, ["r.r."] = { 15 }, ["?r?r"] = { 44 }, ["r?r?"] = { 57 },
            wrvr = { 181 },
        },
    },
    -- It hides the deadly row at the bottom of the river.
    objects = { { logic = "GooCoverup", x = 32, y = 96, z = 0, imageSets = { [68] = "LEVEL_WATERCOVER" } } },
    brushes = {
        { name = "Rock", name_PL = "Skała", icon = 18, fill = "r", decorations = { "LEVEL_STALAG" } },
        { name = "Wall in the background", name_PL = "Ściana w tle", icon = 80, fill = "w" },
        { name = "Deadly river", name_PL = "Śmiertelna rzeka", icon = 151, fill = "v" },
        { name = "Ground on the river", name_PL = "Ziemia na rzece", icon = 147,
            -- Original maps also have it under the river, so what's above doesn't have to be the wall.
            line = { across = true, on = { wwvv = { first = { 145, 146 }, middle = 147, last = { 148, 149 }, corners = "??vv" } } } },
        { name = "Ladder", name_PL = "Drabina", icon = 91, line = { 88, 91, 94, on = { w = { 87, 90, 93 } } } },
    },
}
