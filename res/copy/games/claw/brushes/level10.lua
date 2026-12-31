-- Brushes of level 10. brush/README.md describes the fields.

return include("brushes") {
    terrain = {
        open = "c", -- the inside of a cave
        floors = { s = { walls = true, tall = true } }, -- spikes
        tiles = {
            ["...."] = { { "_ss", 142 }, -2 },
            ["rrrr"] = { 51 },
            ["...r"] = { 45 }, [".c.r"] = { 45 }, ["cccr"] = { 44 }, ["c.cr"] = { 44 },
            ["**rr"] = { 46 },
            ["*.r."] = { 47 }, ["**rc"] = { 42 }, ["*cr."] = { 42 },
            [".r.r"] = { { "_s*", 149 }, 50 }, ["*r*r"] = { { "_s*", 150 }, 49 },
            ["r.r."] = { 52 }, ["r*r*"] = { 53 },
            [".r.."] = { 29 }, ["crcc"] = { 34 }, ["crc."] = { 34 },
            ["rr.."] = { 30 }, ["rr.c"] = { 216 }, ["rrc."] = { 217 }, ["rrcc"] = { 35 },
            ["r..."] = { 33 }, ["rccc"] = { 39 }, ["rcc."] = { 39 }, ["rc.c"] = { 39 }, ["r.cc"] = { 39 },
            ["*rrr"] = { 159 }, ["r*rr"] = { 224 }, ["rrr*"] = { 218 }, ["rr*r"] = { 219 },
            ["**ss"] = { 144 }, ["*rsr"] = { 152 },
            -- the cave, with ragged edges against the air
            ["cccc"] = { { "_ss", 143 }, 19 },
            ["...c"] = { 12 }, ["..cc"] = { 15 }, ["..c."] = { 16 },
            [".c.c"] = { 10, 10, 10, 26, 17 }, ["c.c."] = { 11, 11, 11, 27, 20 },
            [".c.."] = { 21 }, ["cc.."] = { 24 }, ["c..."] = { 25 },
            [".ccc"] = { 13 }, ["c.cc"] = { 14 }, ["ccc."] = { 23 }, ["cc.c"] = { 22 },
        },
        also = { rrrr = { 223, { ">!!", 225 } }, cccc = { 18 }, [".r.r"] = { 173 }, ["*rrr"] = { 193 }, rrcc = { 214 }, crcc = { 213 },
            rccc = { 215 } },
    },
    brushes = {
        { name = "Rock", name_PL = "Skała", icon = 51, fill = "r", decorations = { "LEVEL_LITTLEPUDDLE", "LEVEL_TUBE" } },
        { name = "Hole in a rock", name_PL = "Dziura w skale", icon = 223, stamp = { { 223 } }, inside = true, exact = true },
        { name = "Cave", name_PL = "Jaskinia", icon = 19, fill = "c" },
        { name = "Dark place in a cave", name_PL = "Ciemne miejsce w jaskini", icon = 18, stamp = { { 18 } }, inside = true, exact = true },
        { name = "Crack in a cave", name_PL = "Szczelina w jaskini", icon = 221, line = { on = { c = { 220, 221, 222 } } } },
        { name = "Spikes", name_PL = "Kolce", icon = 142, pit = "s" },
        { name = "Ladder", name_PL = "Drabina", icon = 154, line = { 153, 154, 155, on = { c = { 156, 157, 158 } } } },
        { name = "Boards on rocks", name_PL = "Deski na skałach", icon = 125,
            decorations = { "LEVEL_ARROWSIGN", "LEVEL_SKULLCANDLE" },
            line = { first = { 163, 124 }, middle = 125, last = { 126, 164 }, across = true, ground = true, byWall = true } },
        { name = "Ship's wheel", name_PL = "Ster", icon = 120, ground = "r", stamp = { { 120, 121 } } },
        { name = "Upper part of a skull", name_PL = "Górna część czaszki", icon = 83, hangs = true,
            decorations = { "LEVEL_VINES" }, stamp = {
            { 67, 68, 69, 70, 71, 72, 73 },
            { 80, 81, 82, 83, 84, 85, 86 },
            { 88, 89, 89, 89, 89, 89, 90 },
        } },
        { name = "Lower part of a skull", name_PL = "Dolna część czaszki", icon = 106,
            decorations = { "LEVEL_SKULLCANDLE" }, stamp = {
            { -9, 98, 100, 101, 99, 100, 101, 102 },
            { 103, 104, 106, 107, 105, 106, 107, 108 },
            { 109, 110, 111, 112, 112, 112, 113, 114 },
            { 115, 116, 117, -9, -9, -9, 118, 119 },
        } },
    },
}
