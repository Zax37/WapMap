-- Brushes of level 12. brush/README.md describes the fields.
return include("brushes") {
    tiles = include("level12tiles"),
    shapes = include("level12shapes"),
    edges = { { ".1.100.0.", 10 }, { ".1.001.0.", 13 }, { ".0.100.1.", 29 }, { ".0.001.1.", 30 } },
    groups = {
        rock = { { 1, 3 }, { 6, 10 }, { 12, 22 }, { 24, 39 }, { 41, 46 }, 48, 49, 51, 52, 56, 57, 58, 59, 60, 61, 62, 63, 64, 66, 67,
            { 69, 73 } },
        wall = { { 74, 86 }, { 173, 180 } },
        river = { { 145, 149 }, 151 },
    },
    brushes = {
        { name = "Rock", name_PL = "Skała", icon = 18, paint = 18, use = { "rock" }, sizes = true },
        { name = "Wall in the background", name_PL = "Ściana w tle", icon = 80, paint = 80, use = { "wall", "rock" },
            sizes = true },
        { name = "Remove", name_PL = "Usuwanie", icon = 39, paint = wmEMPTY, use = { "rock", "wall" }, sizes = true },
        { name = "River", name_PL = "Rzeka", icon = 151, shape = { { 76 }, { 151 }, { 152 } }, use = { "wall" },
            reach = { 1, 0, 1, 0 } },
        { name = "Ground on the river", name_PL = "Ziemia na rzece", icon = 147, paint = { 145, 146, 147, 148, 149 },
            use = { "river" }, reach = { 2, 0, 2, 0 } },
        { name = "Deadly bottom", name_PL = "Śmiertelne dno", icon = 68, paint = 68, reach = 0 },
        { name = "Ladder", name_PL = "Drabina", icon = 91, paint = { 88, 91 }, use = { 88, 91, 94 },
            reach = { 0, 2, 0, 2 } },
        { name = "Ladder on the wall", name_PL = "Drabina na ścianie", icon = 90, paint = { 87, 90 },
            use = { 87, 90, 93 }, reach = { 0, 2, 0, 2 } },
    },
}
