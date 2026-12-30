-- Brushes of level 1. brush/README.md describes the fields.
return include("brushes") {
    tiles = include("level1tiles"),
    shapes = include("level1shapes"),
    groups = {
        wall = { 12, 74, 302, 303, 304, 305, 307, 308, 309, 920 },
        spikes = { { 319, 323 }, { 326, 328 }, 925 },
    },
    brushes = {
        { name = "Wall", name_PL = "Ściana", icon = 12, paint = 12, use = { "wall", "spikes" }, sizes = true },
        { name = "Wall with a window", name_PL = "Ściana z oknem", icon = 926, paint = 926, use = { "wall" } },
        { name = "Remove", name_PL = "Usuwanie", icon = 308, paint = wmEMPTY, use = { "wall" }, sizes = true },
        { name = "Spikes in a floor", name_PL = "Kolce w podłodze", icon = 323,
            shape = { { { 319, 320, 321, 326 } }, { { 322, 323, 327, 328, 925 } } }, use = { "spikes", "wall" },
            reach = { 2, 1, 2, 1 } },
        { name = "Platform", name_PL = "Platforma", icon = 332, paint = { 331, 332, 334 }, use = { 331, 332, 334 },
            reach = { 2, 0, 2, 0 } },
        { name = "Block", name_PL = "Klocek", icon = 313, paint = 313, reach = 0 },
        { name = "Ladder", name_PL = "Drabina", icon = 311, paint = { 310, 311 }, use = { { 310, 312 } },
            reach = { 0, 2, 0, 2 } },
        { name = "Column", name_PL = "Kolumna", icon = 934, paint = { 933, 934, 935 }, use = { { 933, 935 } },
            reach = { 0, 2, 0, 2 } },
        { name = "Door on the left", name_PL = "Drzwi po lewej", icon = 402, stamp = "doorLeft" },
        { name = "Door on the right", name_PL = "Drzwi po prawej", icon = 405, stamp = "doorRight" },
    },
}
