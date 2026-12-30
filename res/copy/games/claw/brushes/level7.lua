-- Brushes of level 7. brush/README.md describes the fields.
return include("brushes") {
    tiles = include("level7tiles"),
    shapes = include("level7shapes"),
    edges = {
        { "111000000", 349 }, { "001000000", 352 }, { "100000000", 351 }, { "001001000", 342 }, { "100100000", 341 },
        { "011000000", 353 }, { "110000000", 350 },
    },
    groups = {
        rock = { { 316, 328 }, { 331, 335 }, { 338, 343 }, 344, { 347, 354 }, 367, 372, 389, 390, 392, 393 },
        shore = { 345, 346, { 355, 363 } },
        back = { { 303, 315 } },
        pier = { 42, 43, 44, 47, 48, 49, 50, 56, 58, 64 },
    },
    brushes = {
        { name = "Rock", name_PL = "Skała", icon = 317, paint = { 392, 393 }, use = { "rock", "shore" }, sizes = true },
        { name = "Rock in the background", name_PL = "Skała w tle", icon = 309, paint = 309, use = { "back" },
            sizes = true },
        { name = "Remove", name_PL = "Usuwanie", icon = 320, paint = wmEMPTY, use = { "rock", "back" }, sizes = true },
        { name = "Water", name_PL = "Woda", icon = 363, paint = 363, use = { "shore", "rock" }, reach = 1 },
        { name = "Deep water", name_PL = "Głęboka woda", icon = 337, shape = { { 363 }, { 337 }, { 118 } }, reach = 0 },
        { name = "Pier", name_PL = "Pomost", icon = 43, paint = { 42, 43, 44 }, use = { "pier" },
            reach = { 3, 0, 2, 2 } },
        { name = "Post", name_PL = "Pal", icon = 56, paint = 56, use = { 47, 48, 50, 56, 64 }, reach = { 0, 1, 0, 0 } },
        { name = "Ladder", name_PL = "Drabina", icon = 114, paint = { 113, 114 }, use = { 113, 114, 115 },
            reach = { 0, 2, 0, 2 } },
        { name = "Ladder on rocks", name_PL = "Drabina na skale", icon = 120, paint = { 119, 120 },
            use = { 119, 120, 121 }, reach = { 0, 2, 0, 2 } },
        { name = "Hut", name_PL = "Chata", icon = 13, stamp = "hut" },
        { name = "Hut on a pier", name_PL = "Chata na pomoście", icon = 23, stamp = "hutPier" },
    },
}
